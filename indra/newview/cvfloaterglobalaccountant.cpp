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
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llpanel.h"
#include "llscrolllistctrl.h"
#include "llsdserialize.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "lluictrlfactory.h"
#include "fsyspath.h"

#include <filesystem>

using namespace CVGlobalAccountant;

namespace
{
    const std::string LOG_NAME = "money_log.txt";
    const std::string NAME_CACHE = "avatar_name_cache.xml";
    constexpr F32 SCAN_SECONDS = 2.f;                         // how often the open floater looks for changes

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

    return true;
}

// An account's row, with its display name when it is a known Second Life account
Row CVFloaterGlobalAccountant::row(const std::string& folder) const
{
    auto account = mAccounts.find(folder);
    Row result = summarize(folder, account != mAccounts.end() ? account->second : Log());
    const std::string username = slUsername(folder);
    auto known = username.empty() ? mNames.end() : mNames.find(username);
    if (known != mNames.end())
    {
        result.name = fullName(username, known->second.display_name);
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
