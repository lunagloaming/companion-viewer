/**
 * @file cvradartips.cpp
 * @brief Tips on the nearby people list: tippers marked, and shown until thanked in chat.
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

#include "cvradartips.h"

#include "cvchatnames.h"
#include "cvchatpatterns.h"
#include "cvfloatergreetings.h"
#include "cvradarchecks.h"
#include "cvradarhooks.h"
#include "cvradarlog.h"
#include "cvradartipline.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llchat.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llpanel.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "lluicolortable.h"
#include "llviewercontrol.h"

#include <unordered_set>
#include <vector>

namespace
{
    // The column's bit in FSRadarColumnConfig (Firestorm's own columns use 1 to 512, Greeted 1024)
    constexpr U32 COLUMN_BIT = 4096;
    const char* const COLUMN_NAME = "tipper";
    const char* const COIN = "\xF0\x9F\xAA\x99"; // U+1FA99 coin

    // The saved state is written when it changes, and at least this often while it holds anything, so its
    // time says when the viewer closed.
    constexpr F64 SAVE_SECONDS = 60.0;
    const char* const STATE_FILE = "radar_tips.xml";

    // A tipper waiting for thanks wins over a newcomer waiting for a greeting for the colour (a lower
    // precedence than the welcome feature's), and is listed below the newcomers (a higher list group)
    constexpr S32 HIGHLIGHT_PRECEDENCE = 100;
    constexpr S32 LIST_GROUP = 200;

    const char* const TIP_PATTERNS = "CVGreetingTipPatterns";
    const char* const THANKS_PATTERNS = "CVGreetingThanksPatterns";

    std::unordered_set<LLUUID> sTippers;
    std::unordered_set<LLUUID> sAwaitingThanks;

    std::unordered_set<LLUUID> sNearby;     // the last radar update's
    std::unordered_set<LLUUID> sUpdating;   // the update under way

    bool sLoaded = false;
    bool sDirty = false;
    time_t sSaved = 0;

    bool tracks()
    {
        static LLCachedControl<bool> track_tippers(gSavedSettings, "CVRadarTrackTippers", true);
        return track_tippers;
    }

    std::string statePath()
    {
        return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, STATE_FILE);
    }

    void changed()
    {
        sDirty = true;
        CVRadarHooks::refreshSoon();
    }

    void load()
    {
        sLoaded = true;
        sSaved = time(nullptr);
        const std::string file = statePath();
        if (!LLFile::isfile(file))
        {
            return;
        }
        LLSD state;
        llifstream in(file.c_str(), std::ios::in | std::ios::binary);
        if (!in.is_open() || LLSDSerialize::fromXML(state, in) == LLSDParser::PARSE_FAILURE || !state.isMap())
        {
            return;
        }
        const F64 age = LLDate::now().secondsSinceEpoch() - state["saved"].asDate().secondsSinceEpoch();
        if (!CVRadarChecks::remembers(age))
        {
            CVRadarLog::write("earlier tippers forgotten", LLUUID::null, {}, llformat("saved %.1f hours ago", age / 3600.0));
            return;
        }
        for (const LLSD& id : llsd::inArray(state["tippers"]))
        {
            sTippers.insert(id.asUUID());
        }
        for (const LLSD& id : llsd::inArray(state["awaiting_thanks"]))
        {
            sAwaitingThanks.insert(id.asUUID());
        }
        CVRadarLog::write("earlier tippers brought back", LLUUID::null, {},
                          llformat("saved %.1f hours ago; %d tippers, %d waiting for thanks", age / 3600.0, (S32)sTippers.size(),
                                   (S32)sAwaitingThanks.size()));
        CVRadarHooks::refreshSoon();
    }

    void save()
    {
        sDirty = false;
        sSaved = time(nullptr);
        // Saved for no time at all: nothing is kept after the viewer closes
        if (!CVRadarChecks::remembers(0.0) || gDirUtilp->getLindenUserDir().empty())
        {
            return;
        }
        LLSD state;
        state["saved"] = LLDate::now();
        LLSD& tippers = state["tippers"] = LLSD::emptyArray();
        for (const LLUUID& id : sTippers)
        {
            tippers.append(id);
        }
        LLSD& awaiting = state["awaiting_thanks"] = LLSD::emptyArray();
        for (const LLUUID& id : sAwaitingThanks)
        {
            awaiting.append(id);
        }

        const std::string file = statePath();
        const std::string temp = file + ".tmp";
        {
            llofstream out(temp.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
            if (!out.is_open())
            {
                LL_WARNS("Radar") << "Cannot write " << temp << LL_ENDL;
                return;
            }
            LLSDSerialize::toPrettyXML(state, out);
        }
        if (LLFile::rename(temp, file, ENOENT) != 0)
        {
            // Windows doesn't replace a file that exists
            LLFile::remove(file, ENOENT);
            LLFile::rename(temp, file);
        }
    }

    void onUpdateStarted(time_t)
    {
        if (!sLoaded && !gDirUtilp->getLindenUserDir().empty())
        {
            load();
        }
        sUpdating.clear();
    }

    void onAvatarSeen(const LLUUID& id, F32, F32, time_t, time_t&)
    {
        sUpdating.insert(id);
    }

    void onUpdateEnded(time_t now)
    {
        sNearby.swap(sUpdating);
        if (sLoaded && (sDirty || (!sTippers.empty() && difftime(now, sSaved) > SAVE_SECONDS)))
        {
            save();
        }
    }

    // A tip unticks the tipper, who waits for thanks
    void markTipped(const LLUUID& id)
    {
        sTippers.insert(id);
        sAwaitingThanks.insert(id);
        CVRadarChecks::setTicked(id, false, false);
        changed();
    }

    void setTipper(const LLUUID& id, bool tipper)
    {
        if (tipper)
        {
            markTipped(id);
            CVRadarLog::writeAbout("marked as tipper by hand", id);
            return;
        }
        if (sTippers.erase(id) + sAwaitingThanks.erase(id) > 0)
        {
            CVRadarLog::writeAbout("unmarked as tipper by hand", id);
            changed();
        }
    }

    // The one person on the list a tipper's name, as a tip jar wrote it, is; null if no one or several
    LLUUID findTipper(const std::string& tipper, std::string& complete_name)
    {
        if (const LLUUID linked = CVRadarTipLine::linkedAvatar(tipper); linked.notNull())
        {
            LLAvatarName av_name;
            if (!sNearby.contains(linked) || !LLAvatarNameCache::get(linked, &av_name))
            {
                return LLUUID::null;
            }
            complete_name = av_name.getCompleteName();
            return linked;
        }

        LLUUID found;
        for (const LLUUID& id : sNearby)
        {
            LLAvatarName av_name;
            if (!LLAvatarNameCache::get(id, &av_name))
            {
                continue;
            }
            std::string account = av_name.getAccountName();
            LLStringUtil::replaceChar(account, '.', ' ');
            if (!CVRadarTipLine::isNamed(tipper, { av_name.getDisplayName(true), av_name.getUserName(), account, av_name.getCompleteName() }))
            {
                continue;
            }
            if (found.notNull())
            {
                return LLUUID::null; // more than one
            }
            found = id;
            complete_name = av_name.getCompleteName();
        }
        return found;
    }

    // Chat or an IM from an object: a tip jar may be announcing a tip
    void onObjectMessage(std::string_view text, std::string_view object_name)
    {
        if (!tracks())
        {
            return;
        }
        const std::string line(text);
        std::string tipper;
        if (!CVRadarTipLine::readTip(line, CVChatPatterns::get(TIP_PATTERNS), tipper))
        {
            return;
        }
        std::string complete_name;
        const LLUUID id = findTipper(tipper, complete_name);
        if (id.isNull())
        {
            CVRadarLog::write("tip, but the tipper isn't one person nearby", LLUUID::null, {},
                              llformat("%s: \"%s\"; tipper \"%s\"", std::string(object_name).c_str(), line.c_str(), tipper.c_str()));
            return;
        }
        CVRadarLog::write(CVRadarTips::awaitsThanks(id) ? "tipped again" : "tipped", id, complete_name,
                          llformat("%s: \"%s\"", std::string(object_name).c_str(), line.c_str()));
        markTipped(id);
    }

    // A line we said: tippers waiting for thanks whom a thanks names are thanked, and ticked again
    void onOwnChat(std::string_view said)
    {
        if (!tracks() || sAwaitingThanks.empty())
        {
            return;
        }
        const std::string line(said);
        std::string rest;
        if (!CVRadarTipLine::readThanks(line, CVChatPatterns::get(THANKS_PATTERNS), rest))
        {
            return;
        }

        // Only tippers waiting for thanks can be thanked
        std::vector<LLUUID> ids;
        std::vector<std::string> names;
        std::vector<std::vector<LLWString>> keys;
        for (const LLUUID& id : sAwaitingThanks)
        {
            LLAvatarName av_name;
            if (LLAvatarNameCache::get(id, &av_name))
            {
                ids.push_back(id);
                names.push_back(av_name.getCompleteName());
                keys.push_back(CVChatNames::nameKeys(av_name.getDisplayName(true), av_name.getAccountName()));
            }
        }

        for (size_t person : CVRadarTipLine::thanked(CVChatNames::matchWords(CVChatNames::chatWords(rest), keys)))
        {
            sAwaitingThanks.erase(ids[person]);
            CVRadarChecks::setTicked(ids[person], true, false);
            CVRadarLog::write("thanked", ids[person], names[person], llformat("\"%s\"", line.c_str()));
            changed();
        }
    }

    void onNearbyChat(const LLChat& chat, std::string_view text)
    {
        if (chat.mSourceType == CHAT_SOURCE_AGENT && chat.mFromID == gAgentID &&
            (chat.mChatType == CHAT_TYPE_NORMAL || chat.mChatType == CHAT_TYPE_SHOUT || chat.mChatType == CHAT_TYPE_WHISPER))
        {
            onOwnChat(text);
        }
        else if (chat.mSourceType == CHAT_SOURCE_OBJECT)
        {
            onObjectMessage(text, chat.mFromName);
        }
    }

    // Ticking a tipper waiting for thanks by hand means they were thanked, in a way the thanks patterns missed
    void onTickedByHand(const LLUUID& id, bool ticked)
    {
        if (ticked && sAwaitingThanks.erase(id) > 0)
        {
            CVRadarLog::writeAbout("thanked, ticked by hand", id);
            changed();
        }
    }

    bool highlight(const LLUUID& id, LLColor4& colour)
    {
        if (!tracks() || !CVRadarTips::awaitsThanks(id))
        {
            return false;
        }
        colour = LLUIColorTable::instance().getColor("CVRadarAwaitingThanksColor", LLColor4::green).get();
        return true;
    }

    void addCells(const LLUUID& id, LLSD& columns)
    {
        LLSD cell;
        cell["column"] = COLUMN_NAME;
        cell["value"] = tracks() && CVRadarTips::isTipper(id) ? std::string(COIN) : std::string();
        columns.append(cell);
    }

    void setUpMenu(const LLUUID& id, LLUICtrl::CommitCallbackRegistry::ScopedRegistrar& commit,
                   LLUICtrl::EnableCallbackRegistry::ScopedRegistrar& enable)
    {
        commit.add("Nearby.People.ToggleTipper", [id](LLUICtrl*, const LLSD&) { setTipper(id, !CVRadarTips::isTipper(id)); });
        enable.add("Nearby.People.IsTipper", [id](LLUICtrl*, const LLSD&) { return CVRadarTips::isTipper(id); });
        enable.add("Nearby.People.TracksTippers", [](LLUICtrl*, const LLSD&) { return tracks(); });
    }

    // The Greetings floater's Tips tab: what a tip jar's line typed there would do, read as onObjectMessage reads it
    std::string tryTip(const LLPanel& panel, const std::string& line)
    {
        std::string tipper;
        if (!CVRadarTipLine::readTip(line, CVChatPatterns::get(TIP_PATTERNS), tipper))
        {
            return panel.getString("not_a_tip");
        }
        LLStringUtil::format_map_t args;
        args["[NAME]"] = tipper;
        return panel.getString("tip_from", args);
    }

    // The Thanks tab: what a line we say would do, read as onOwnChat reads it
    std::string tryThanks(const LLPanel& panel, const std::string& line)
    {
        std::string rest;
        if (!CVRadarTipLine::readThanks(line, CVChatPatterns::get(THANKS_PATTERNS), rest))
        {
            return panel.getString("not_thanks");
        }
        const std::string names = CVFloaterGreetings::nameWords(rest);
        if (names.empty())
        {
            return panel.getString("thanks_no_names");
        }
        LLStringUtil::format_map_t args;
        args["[NAMES]"] = names;
        return panel.getString("thanks_names", args);
    }

    const bool sRegistered = []()
    {
        CVRadarHooks::onUpdateStarted(onUpdateStarted);
        CVRadarHooks::onAvatarSeen(onAvatarSeen);
        CVRadarHooks::onUpdateEnded(onUpdateEnded);
        CVRadarHooks::addHighlight(HIGHLIGHT_PRECEDENCE, LIST_GROUP, highlight);
        CVRadarHooks::addColumn(COLUMN_NAME, COLUMN_BIT, addCells);
        CVRadarHooks::onMenu(setUpMenu);
        CVRadarHooks::onNearbyChat(onNearbyChat);
        CVRadarHooks::onObjectIM(onObjectMessage);
        CVRadarChecks::onTickedByHand(onTickedByHand);

        CVGreetingsTab tips;
        tips.mOrder = 20;
        tips.mPanelFile = "panel_cv_greetings_tips.xml";
        tips.mLists = { { "tip_patterns", TIP_PATTERNS } };
        tips.mTry = tryTip;
        CVFloaterGreetings::addTab(std::move(tips));

        CVGreetingsTab thanks;
        thanks.mOrder = 30;
        thanks.mPanelFile = "panel_cv_greetings_thanks.xml";
        thanks.mLists = { { "thanks_patterns", THANKS_PATTERNS } };
        thanks.mTry = tryThanks;
        CVFloaterGreetings::addTab(std::move(thanks));
        return true;
    }();
}

bool CVRadarTips::isTipper(const LLUUID& avatar_id)
{
    return sTippers.contains(avatar_id);
}

bool CVRadarTips::awaitsThanks(const LLUUID& avatar_id)
{
    return sAwaitingThanks.contains(avatar_id);
}
