/**
 * @file cvfloaterglobalaccountant.cpp
 * @brief Global Accountant: every account's L$ balance, income and expenses, from the money logs.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026 Luna Witch
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "cvfloaterglobalaccountant.h"

#include "llbutton.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "lliconctrl.h"
#include "llpanel.h"
#include "llscrolllistctrl.h"
#include "llsdserialize.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "lluictrlfactory.h"
#include "llviewertexture.h"
#include "fsyspath.h"

#include <filesystem>
#include <set>

using namespace CVGlobalAccountant;

namespace
{
    const std::string LOG_NAME = "money_log.txt";
    const std::string NAME_CACHE = "avatar_name_cache.xml";
    const std::string PICTURES_FILE = "global_accountant_pictures.xml";
    constexpr F64 PICTURE_SECONDS = 7.0 * 24.0 * 60.0 * 60.0; // how long a profile picture lookup is trusted
    constexpr F32 SCAN_SECONDS = 2.f;                         // how often the open floater looks for changes
    const std::string NO_PICTURE_ICON = "Generic_Person";

    // Profile pictures of Second Life accounts: avatar key -> { picture: image ID (null: none), checked: date },
    // kept in user_settings. A failed lookup (offline, server trouble) is tried again at the next viewer start.
    LLSD sPictures;
    bool sPicturesLoaded = false;
    bool sLookingUp = false;
    std::set<LLUUID> sFailed;
    // The pictures downloaded this session: image ID -> texture, built from the downloaded JPEG. Downloaded here
    // rather than by the texture fetcher, which doesn't run at the login screen.
    std::map<LLUUID, LLPointer<LLViewerFetchedTexture>> sTextures;
    std::set<LLUUID> sImageFailed;

    std::string picturesFile()
    {
        return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, PICTURES_FILE);
    }

    void loadPictures()
    {
        if (sPicturesLoaded)
        {
            return;
        }
        sPicturesLoaded = true;
        llifstream in(picturesFile().c_str());
        if (in.is_open())
        {
            LLSDSerialize::fromXML(sPictures, in);
        }
    }

    void savePictures()
    {
        llofstream out(picturesFile().c_str());
        if (out.is_open())
        {
            LLSDSerialize::toPrettyXML(sPictures, out);
        }
    }

    bool needsLookUp(const LLUUID& avatar_id)
    {
        const LLSD& known = sPictures[avatar_id.asString()];
        return !sFailed.count(avatar_id) && (!known.has("checked") || LLDate::now().secondsSinceEpoch() - known["checked"].asDate().secondsSinceEpoch() >= PICTURE_SECONDS);
    }

    LLUUID pictureImage(const LLUUID& avatar_id)
    {
        return sPictures[avatar_id.asString()]["picture"].asUUID();
    }

    // A picture known but not downloaded yet this session
    bool needsDownload(const LLUUID& avatar_id)
    {
        const LLUUID image = pictureImage(avatar_id);
        return image.notNull() && !sTextures.count(image) && !sImageFailed.count(image);
    }

    // The texture showing an avatar's profile picture (icons show it by its ID); null when it has none or it isn't
    // downloaded yet. The service stretches the square pictures to 256 x 192; the square icon squeezes them back.
    LLUUID pictureTexture(const LLUUID& avatar_id)
    {
        loadPictures();
        auto texture = sTextures.find(pictureImage(avatar_id));
        return texture != sTextures.end() && texture->second.notNull() ? texture->second->getID() : LLUUID::null;
    }

    // Looks up the profile pictures not checked for a week, one at a time, on the public resident pages, then
    // downloads the pictures not downloaded yet this session from Second Life's picture service
    void lookUpPicturesCoro(std::vector<LLUUID> avatar_ids)
    {
        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("CVGlobalAccountantPictures", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        LLCore::HttpRequest::ptr_t request = std::make_shared<LLCore::HttpRequest>();
        LLCore::HttpOptions::ptr_t options = std::make_shared<LLCore::HttpOptions>();
        LLCore::HttpHeaders::ptr_t headers = std::make_shared<LLCore::HttpHeaders>();
        bool found = false;
        for (const LLUUID& avatar_id : avatar_ids)
        {
            if (!needsLookUp(avatar_id))
            {
                continue;
            }
            const LLSD result = adapter->getRawAndSuspend(request, "https://world.secondlife.com/resident/" + avatar_id.asString(), options, headers);
            const LLCore::HttpStatus status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
            if (!status && status != LLCore::HttpStatus(HTTP_NOT_FOUND))
            {
                sFailed.insert(avatar_id);
                continue;
            }
            LLUUID image;
            if (status)
            {
                const LLSD::Binary& raw = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
                image = profileImageId(std::string(raw.begin(), raw.end()));
            }
            LLSD& known = sPictures[avatar_id.asString()];
            known["picture"] = image;
            known["checked"] = LLDate::now();
            found = true;
        }
        if (found)
        {
            savePictures();
        }
        for (const LLUUID& avatar_id : avatar_ids)
        {
            if (!needsDownload(avatar_id))
            {
                continue;
            }
            const LLUUID image = pictureImage(avatar_id);
            const LLSD result = adapter->getRawAndSuspend(request, "https://picture-service.secondlife.com/" + image.asString() + "/256x192.jpg", options, headers);
            const LLCore::HttpStatus status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
            const LLSD::Binary& raw = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
            LLViewerFetchedTexture* texture = status && !raw.empty() ? LLViewerTextureManager::getFetchedTextureFromMemory(raw.data(), (U32)raw.size(), "image/jpeg") : nullptr;
            if (!texture)
            {
                LL_WARNS("GlobalAccountant") << "No profile picture from the picture service: " << status.toString() << LL_ENDL;
                sImageFailed.insert(image);
                continue;
            }
            sTextures[image] = texture;
            LL_INFOS("GlobalAccountant") << "Profile picture " << image << " downloaded: " << texture->getFullWidth() << "x"
                                         << texture->getFullHeight() << ", texture " << texture->getID() << LL_ENDL;
            found = true;
        }
        sLookingUp = false;
        if (found)
        {
            if (CVFloaterGlobalAccountant* floater = LLFloaterReg::findTypedInstance<CVFloaterGlobalAccountant>("cv_global_accountant"))
            {
                floater->redraw();
            }
        }
    }

    void lookUpPictures(const std::vector<LLUUID>& avatar_ids)
    {
        loadPictures();
        const auto wanted = [](const LLUUID& avatar_id) { return needsLookUp(avatar_id) || needsDownload(avatar_id); };
        if (sLookingUp || std::none_of(avatar_ids.begin(), avatar_ids.end(), wanted))
        {
            return;
        }
        sLookingUp = true;
        LL_INFOS("GlobalAccountant") << "Looking up " << std::count_if(avatar_ids.begin(), avatar_ids.end(), needsLookUp) << " profile pictures, downloading "
                                     << std::count_if(avatar_ids.begin(), avatar_ids.end(), needsDownload) << LL_ENDL;
        LLCoros::instance().launch("CVGlobalAccountant::lookUpPictures", [avatar_ids]() { lookUpPicturesCoro(avatar_ids); });
    }

    // A file's time and size, so a change can be seen without reading it; empty when it doesn't exist
    std::string stampOf(const std::string& file)
    {
        llstat status;
        if (LLFile::stat(file, &status) != 0)
        {
            return std::string();
        }
        return llformat("%lld:%lld", (long long)status.st_mtime, (long long)status.st_size);
    }

    // Zero-padded, so the lists' text sort puts numbers in order
    std::string sortKey(S64 value)
    {
        return llformat("%020lld", (long long)value + 1000000000000000000LL);
    }

    std::string sortKey(F64 time)
    {
        return sortKey((S64)time);
    }

    void addCell(LLScrollListItem::Params& row, const std::string& column, const LLSD& value, const std::string& type = "text")
    {
        LLScrollListCell::Params cell;
        cell.column(column);
        cell.type(type);
        cell.value(value);
        row.columns.add(cell);
    }

    LLSD pictureValue(const LLUUID& avatar_id)
    {
        const LLUUID texture_id = avatar_id.notNull() ? pictureTexture(avatar_id) : LLUUID::null;
        return texture_id.notNull() ? LLSD(texture_id) : LLSD(NO_PICTURE_ICON);
    }
}

CVFloaterGlobalAccountant::CVFloaterGlobalAccountant(const LLSD& key)
:   LLFloater(key)
{
}

bool CVFloaterGlobalAccountant::postBuild()
{
    mTabs = getChild<LLTabContainer>("tabs");
    mAccountList = getChild<LLScrollListCtrl>("accounts");
    mAccountList->setDoubleClickCallback([this]()
    {
        if (LLScrollListItem* item = mAccountList->getFirstSelected())
        {
            openLedger(item->getValue().asString());
        }
    });
    return true;
}

void CVFloaterGlobalAccountant::onOpen(const LLSD& key)
{
    scan(true);
    redraw();
}

void CVFloaterGlobalAccountant::draw()
{
    if (mScanTimer.getElapsedTimeF32() >= SCAN_SECONDS)
    {
        mScanTimer.reset();
        if (scan(false))
        {
            redraw();
        }
    }
    LLFloater::draw();
}

bool CVFloaterGlobalAccountant::handleKeyHere(KEY key, MASK mask)
{
    // Enter on an avatar opens it, as a double-click does
    if (key == KEY_RETURN && mask == MASK_NONE && mAccountList->hasFocus())
    {
        if (LLScrollListItem* item = mAccountList->getFirstSelected())
        {
            openLedger(item->getValue().asString());
            return true;
        }
    }
    return LLFloater::handleKeyHere(key, mask);
}

bool CVFloaterGlobalAccountant::scan(bool force)
{
    // The account folders of this viewer's user data folder, which release, beta and nightly share
    const std::string delimiter = gDirUtilp->getDirDelimiter();
    const std::string data_folder = gDirUtilp->getOSUserAppDir();
    std::vector<std::string> folders;
    std::error_code error;
    for (std::filesystem::directory_iterator it(fsyspath(data_folder), error), end; !error && it != end; it.increment(error))
    {
        std::error_code type_error;
        const std::string name = fsyspath(it->path().filename()).string();
        if (it->is_directory(type_error) && isAccountFolder(name))
        {
            folders.push_back(name);
        }
    }

    const std::string name_cache = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, NAME_CACHE);
    std::string stamp = name_cache + "=" + stampOf(name_cache) + "\n";
    std::vector<std::pair<std::string, std::string>> logs; // folder, file
    for (const std::string& folder : folders)
    {
        const std::string file = data_folder + delimiter + folder + delimiter + LOG_NAME;
        logs.emplace_back(folder, file);
        stamp += folder + "=" + stampOf(file) + "\n";
    }
    if (!force && stamp == mStamp)
    {
        return false;
    }
    mStamp = stamp;

    // Read only the files that changed
    std::map<std::string, std::pair<std::string, Log>> parsed;
    mAccounts.clear();
    for (const auto& [folder, file] : logs)
    {
        const std::string file_stamp = stampOf(file);
        auto cached = mParsedLogs.find(file);
        if (cached != mParsedLogs.end() && cached->second.first == file_stamp)
        {
            parsed[file] = cached->second;
        }
        else
        {
            parsed[file] = { file_stamp, file_stamp.empty() ? Log() : parseLog(LLFile::getContents(file)) };
        }
        mAccounts[folder] = parsed[file].second;
    }
    mParsedLogs.swap(parsed);

    mNames.clear();
    llifstream in(name_cache.c_str());
    if (in.is_open())
    {
        LLSD cache;
        if (LLSDSerialize::fromXML(cache, in) > 0)
        {
            mNames = parseNameCache(cache);
        }
    }

    std::vector<LLUUID> avatar_ids;
    for (const auto& [folder, log] : mAccounts)
    {
        if (const LLUUID id = row(folder).avatar_id; id.notNull())
        {
            avatar_ids.push_back(id);
        }
    }
    lookUpPictures(avatar_ids);
    return true;
}

// An account's row, with its display name and key when it is a known Second Life account
Row CVFloaterGlobalAccountant::row(const std::string& folder) const
{
    auto account = mAccounts.find(folder);
    Row result = summarize(folder, account != mAccounts.end() ? account->second : Log());
    const std::string username = slUsername(folder);
    auto known = username.empty() ? mNames.end() : mNames.find(username);
    if (known != mNames.end())
    {
        result.name = fullName(username, known->second.display_name);
        result.avatar_id = known->second.id;
    }
    return result;
}

void CVFloaterGlobalAccountant::redraw()
{
    drawAccounts();
    for (Ledger& ledger : mLedgers)
    {
        drawLedger(ledger);
    }
}

std::string CVFloaterGlobalAccountant::dateText(F64 time) const
{
    std::string text = getString("date_format");
    LLSD args;
    args["datetime"] = (S32)time;
    LLStringUtil::format(text, args);
    return text;
}

std::string CVFloaterGlobalAccountant::timeText(F64 time) const
{
    std::string text = getString("time_format");
    LLSD args;
    args["datetime"] = (S32)time;
    LLStringUtil::format(text, args);
    return text;
}

void CVFloaterGlobalAccountant::drawAccounts()
{
    std::vector<Row> rows;
    for (const auto& [folder, log] : mAccounts)
    {
        rows.push_back(row(folder));
    }
    std::stable_sort(rows.begin(), rows.end(), rowBefore);

    const std::string selected = mAccountList->getSelectedValue().asString();
    const S32 scroll = mAccountList->getScrollPos();
    mAccountList->deleteAllItems();
    mAccountList->setCommentText(getString("no_accounts"));
    for (const Row& r : rows)
    {
        LLScrollListItem::Params item;
        item.value(r.folder);
        addCell(item, "name", r.name);
        addCell(item, "balance", amountText(r.currency, r.has_balance, r.balance));
        addCell(item, "changed", r.has_balance ? dateText(r.as_of) + " " + timeText(r.as_of) : std::string());
        addCell(item, "balance_sort", r.has_balance ? sortKey(r.balance) : std::string());
        addCell(item, "changed_sort", r.has_balance ? sortKey(r.as_of) : std::string());
        mAccountList->addRow(item);
    }
    if (!selected.empty())
    {
        mAccountList->selectByValue(selected);
    }
    mAccountList->setScrollPos(scroll);
}

void CVFloaterGlobalAccountant::openLedger(const std::string& folder)
{
    for (Ledger& ledger : mLedgers)
    {
        if (ledger.folder == folder)
        {
            mTabs->selectTabPanel(ledger.panel);
            return;
        }
    }
    LLPanel* panel = LLUICtrlFactory::createFromFile<LLPanel>("panel_cv_global_accountant_avatar.xml", nullptr, LLPanel::child_registry_t::instance());
    if (!panel)
    {
        return;
    }
    mLedgers.push_back(Ledger{ folder, panel });
    panel->getChild<LLButton>("close_tab")->setClickedCallback([this, panel](LLUICtrl*, const LLSD&) { closeLedger(panel); });
    panel->getChild<LLScrollListCtrl>("income_groups")->setCommitCallback([this, panel](LLUICtrl*, const LLSD&)
    {
        if (Ledger* ledger = ledgerOf(panel))
        {
            drawEntries(*ledger, true);
        }
    });
    panel->getChild<LLScrollListCtrl>("expense_groups")->setCommitCallback([this, panel](LLUICtrl*, const LLSD&)
    {
        if (Ledger* ledger = ledgerOf(panel))
        {
            drawEntries(*ledger, false);
        }
    });
    drawLedger(mLedgers.back());
    mTabs->addTabPanel(LLTabContainer::TabPanelParams().panel(panel).label(row(folder).name).select_tab(true));
}

void CVFloaterGlobalAccountant::closeLedger(LLPanel* panel)
{
    std::erase_if(mLedgers, [panel](const Ledger& ledger) { return ledger.panel == panel; });
    mTabs->removeTabPanel(panel);
    mTabs->selectFirstTab();
    panel->die();
}

CVFloaterGlobalAccountant::Ledger* CVFloaterGlobalAccountant::ledgerOf(LLPanel* panel)
{
    for (Ledger& ledger : mLedgers)
    {
        if (ledger.panel == panel)
        {
            return &ledger;
        }
    }
    return nullptr;
}

void CVFloaterGlobalAccountant::drawLedger(Ledger& ledger)
{
    LLPanel* panel = ledger.panel;
    auto account = mAccounts.find(ledger.folder);
    if (account == mAccounts.end())
    {
        // The folder was removed
        panel->getChild<LLTextBox>("title")->setText(getString("avatar_gone"));
        ledger.income.clear();
        ledger.expenses.clear();
    }
    else
    {
        const Row r = row(ledger.folder);
        panel->getChild<LLTextBox>("title")->setText(r.name + ": " + amountText(r.currency, r.has_balance, r.balance));
        panel->getChild<LLIconCtrl>("picture")->setValue(pictureValue(r.avatar_id));
        LL_DEBUGS("GlobalAccountant") << ledger.folder << ": avatar " << r.avatar_id << ", picture " << pictureValue(r.avatar_id) << LL_ENDL;
        std::vector<Entry> income;
        std::vector<Entry> expenses;
        splitLedger(account->second, income, expenses);
        ledger.income = groupByCounterparty(income);
        ledger.expenses = groupByCounterparty(expenses);
    }
    const std::string currency = account != mAccounts.end() ? account->second.currency : "L$";
    LLScrollListCtrl* income_list = panel->getChild<LLScrollListCtrl>("income_groups");
    LLScrollListCtrl* expense_list = panel->getChild<LLScrollListCtrl>("expense_groups");
    income_list->setCommentText(getString("no_income"));
    expense_list->setCommentText(getString("no_expenses"));
    drawGroups(income_list, ledger.income, currency);
    drawGroups(expense_list, ledger.expenses, currency);
    drawEntries(ledger, true);
    drawEntries(ledger, false);
}

// One row per sending or receiving avatar with the count, total and latest date; the selection stays across redraws
void CVFloaterGlobalAccountant::drawGroups(LLScrollListCtrl* list, const std::vector<Group>& groups, const std::string& currency)
{
    const std::string selected = list->getSelectedValue().asString();
    const S32 scroll = list->getScrollPos();
    list->deleteAllItems();
    for (const Group& group : groups)
    {
        LLScrollListItem::Params item;
        item.value(group.id);
        addCell(item, "name", group.name);
        addCell(item, "count", llformat("%d", group.count));
        addCell(item, "total", amountText(currency, true, llabs(group.total)));
        addCell(item, "last", dateText(group.last));
        addCell(item, "count_sort", sortKey((S64)group.count));
        addCell(item, "total_sort", sortKey(llabs(group.total)));
        addCell(item, "last_sort", sortKey(group.last));
        list->addRow(item);
    }
    if (!selected.empty())
    {
        list->selectByValue(selected);
    }
    list->setScrollPos(scroll);
}

// The selected sender's or receiver's transactions, newest first
void CVFloaterGlobalAccountant::drawEntries(Ledger& ledger, bool income)
{
    LLScrollListCtrl* groups = ledger.panel->getChild<LLScrollListCtrl>(income ? "income_groups" : "expense_groups");
    LLScrollListCtrl* entries = ledger.panel->getChild<LLScrollListCtrl>(income ? "income_entries" : "expense_entries");
    auto account = mAccounts.find(ledger.folder);
    const std::string currency = account != mAccounts.end() ? account->second.currency : "L$";
    const std::string selected = groups->getSelectedValue().asString();
    const S32 scroll = entries->getScrollPos();
    entries->deleteAllItems();
    entries->setCommentText(getString("pick_group"));
    for (const Group& group : income ? ledger.income : ledger.expenses)
    {
        if (group.id != selected)
        {
            continue;
        }
        for (const Entry& entry : group.entries)
        {
            LLScrollListItem::Params item;
            addCell(item, "date", dateText(entry.time));
            addCell(item, "time", timeText(entry.time));
            addCell(item, "amount", amountText(currency, true, llabs(entry.change)));
            std::string what = entry.object;
            if (!entry.kind.empty())
            {
                what += (what.empty() ? "" : " - ") + entry.kind;
            }
            addCell(item, "for", what);
            addCell(item, "when_sort", sortKey(entry.time));
            addCell(item, "amount_sort", sortKey(llabs(entry.change)));
            entries->addRow(item);
        }
    }
    entries->setScrollPos(scroll);
}
