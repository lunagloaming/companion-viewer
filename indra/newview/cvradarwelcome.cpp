/**
 * @file cvradarwelcome.cpp
 * @brief Welcomes on the nearby people list: newcomers highlighted, and ticked when welcomed in chat.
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

#include "cvradarwelcome.h"

#include "cvchatnames.h"
#include "cvchatpatterns.h"
#include "cvfloatergreetings.h"
#include "cvradarchecks.h"
#include "cvradarhooks.h"
#include "cvradarlog.h"
#include "cvradarwelcomeline.h"
#include "fscommon.h"
#include "lfsimfeaturehandler.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llchat.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llpanel.h"
#include "llparcel.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "lluicolortable.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    // People within chat range this soon (seconds) after we arrive were already there and need no greeting.
    F64 arrivalSettleSeconds()
    {
        static LLCachedControl<F32> settle(gSavedSettings, "CVDebugRadarArrivalSettleSecs", 30.f);
        return settle;
    }

    // The saved state is written when it changes, and at least this often while it holds anything, so its
    // time says when the viewer closed.
    constexpr F64 SAVE_SECONDS = 60.0;
    const char* const STATE_FILE = "radar_arrivals.xml";

    // Before tippers waiting for thanks in the list (their feature uses a lower group), after them for the
    // colour (a lower precedence)
    constexpr S32 HIGHLIGHT_PRECEDENCE = 200;
    constexpr S32 LIST_GROUP = 100;

    const char* const WELCOME_PATTERNS = "CVGreetingWelcomePatterns";
    const char* const NOT_WELCOME_PATTERNS = "CVGreetingNotWelcomePatterns";

    // Who is on the list, from one radar update
    struct Nearby
    {
        F32 mRange;
        time_t mFirstSeen;
    };

    std::unordered_set<LLUUID> sArrived;        // came within chat range after we arrived
    std::unordered_set<LLUUID> sAlreadyHere;    // within chat range when we arrived
    LLUUID sArrivalRegion;
    time_t sArrivalTime = 0;
    bool sArrivalLogged = true;

    std::unordered_map<LLUUID, Nearby> sNearby;     // the last update's
    std::unordered_map<LLUUID, Nearby> sUpdating;   // the update under way

    bool sLoaded = false;
    bool sDirty = false;
    time_t sSaved = 0;

    // From the saved state: who was on the list and who was within chat range when it was saved, to tell
    // them apart from people who came while we were logged out
    LLUUID sSavedRegion;
    std::unordered_map<LLUUID, time_t> sSavedFirstSeen;
    std::unordered_set<LLUUID> sSavedInChatRange;
    bool sReturning = false;   // back in the saved region after logging in again

    std::string statePath()
    {
        return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, STATE_FILE);
    }

    bool inChatRange(F32 range, F32 chat_range)
    {
        return range > AVATAR_UNKNOWN_RANGE && range <= chat_range;
    }

    std::string joinWords(const std::vector<LLWString>& words)
    {
        std::string joined;
        for (const LLWString& word : words)
        {
            joined += (joined.empty() ? "" : " ") + wstring_to_utf8str(word);
        }
        return joined;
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
            CVRadarLog::write("earlier arrivals forgotten", LLUUID::null, {}, llformat("saved %.1f hours ago", age / 3600.0));
            return;
        }
        for (const LLSD& id : llsd::inArray(state["arrived"]))
        {
            sArrived.insert(id.asUUID());
        }
        sSavedRegion = state["region"].asUUID();
        const LLSD& first_seen = state["first_seen"];
        for (LLSD::map_const_iterator it = first_seen.beginMap(); it != first_seen.endMap(); ++it)
        {
            sSavedFirstSeen[LLUUID(it->first)] = (time_t)it->second.asDate().secondsSinceEpoch();
        }
        for (const LLSD& id : llsd::inArray(state["in_chat_range"]))
        {
            sSavedInChatRange.insert(id.asUUID());
        }
        CVRadarLog::write("earlier arrivals brought back", LLUUID::null, {},
                          llformat("saved %.1f hours ago; %d arrivals; %d were nearby, %d within chat range", age / 3600.0,
                                   (S32)sArrived.size(), (S32)sSavedFirstSeen.size(), (S32)sSavedInChatRange.size()));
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
        LLSD& arrived = state["arrived"] = LLSD::emptyArray();
        for (const LLUUID& id : sArrived)
        {
            arrived.append(id);
        }
        // Who is here now, for telling them apart from newcomers if we log out and come back
        state["region"] = sArrivalRegion;
        LLSD& first_seen = state["first_seen"] = LLSD::emptyMap();
        LLSD& in_chat_range = state["in_chat_range"] = LLSD::emptyArray();
        const F32 chat_range = (F32)LFSimFeatureHandler::instance().sayRange();
        for (const auto& [id, nearby] : sNearby)
        {
            first_seen[id.asString()] = LLDate((F64)nearby.mFirstSeen);
            if (inChatRange(nearby.mRange, chat_range))
            {
                in_chat_range.append(id);
            }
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

    void onUpdateStarted(time_t now)
    {
        if (!sLoaded && !gDirUtilp->getLindenUserDir().empty())
        {
            load();
        }
        sUpdating.clear();

        LLViewerRegion* region = gAgent.getRegion();
        const LLUUID region_id = region ? region->getRegionID() : LLUUID::null;
        // We arrive somewhere when we log in, change region or teleport. Until things settle, whoever is
        // within chat range was already there.
        if (region_id.notNull() && (region_id != sArrivalRegion || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE))
        {
            // The first arrival after logging in, in the region the saved state comes from, is a return:
            // people on the saved list keep the time they were first seen, and anyone else within chat
            // range came while we were away. Any other arrival starts afresh.
            sReturning = sArrivalRegion.isNull() && region_id == sSavedRegion && !sSavedFirstSeen.empty();
            if (!sReturning)
            {
                sSavedFirstSeen.clear();
                sSavedInChatRange.clear();
            }
            sArrivalRegion = region_id;
            sArrivalTime = now;
            sAlreadyHere.clear();
            sArrivalLogged = false;
        }
        else if (!sArrivalLogged && region && difftime(now, sArrivalTime) > arrivalSettleSeconds())
        {
            sArrivalLogged = true;
            std::string place = region->getName();
            if (LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel(); parcel && !parcel->getName().empty())
            {
                place += " / " + parcel->getName();
            }
            CVRadarLog::write(sReturning ? "I came back" : "I arrived", LLUUID::null, {},
                              llformat("%s; %d already within chat range", place.c_str(), (S32)sAlreadyHere.size()));
            sReturning = false;
            sSavedFirstSeen.clear();
            sSavedInChatRange.clear();
            for (const LLUUID& id : sAlreadyHere)
            {
                CVRadarLog::writeAbout("already here", id);
            }
        }
    }

    void onAvatarSeen(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen)
    {
        if (sReturning)
        {
            if (auto saved = sSavedFirstSeen.find(id); saved != sSavedFirstSeen.end())
            {
                first_seen = saved->second;
            }
        }
        sUpdating[id] = { range, first_seen };

        if (!inChatRange(range, chat_range))
        {
            return;
        }
        if (difftime(now, sArrivalTime) <= arrivalSettleSeconds())
        {
            // Back after logging out: whoever wasn't within chat range then came while we were away
            if (sReturning && !sSavedInChatRange.contains(id))
            {
                if (sArrived.insert(id).second)
                {
                    sDirty = true;
                    CVRadarLog::writeAbout(CVRadarChecks::isTicked(id) ? "came into chat range while I was away, already ticked"
                                                                       : "came into chat range while I was away",
                                           id, llformat("%.1f m", range));
                }
                return;
            }
            sAlreadyHere.insert(id);
            return;
        }
        if (sAlreadyHere.contains(id) || !sArrived.insert(id).second)
        {
            return;
        }
        sDirty = true;
        CVRadarLog::writeAbout(CVRadarChecks::isTicked(id) ? "came into chat range, already ticked" : "came into chat range", id,
                               llformat("%.1f m", range));
    }

    void onUpdateEnded(time_t now)
    {
        for (const auto& [id, nearby] : sNearby)
        {
            if (!sUpdating.contains(id) && CVRadarWelcome::needsGreeting(id))
            {
                CVRadarLog::writeAbout("left before greeting", id);
            }
        }
        sNearby.swap(sUpdating);

        if (sLoaded && (sDirty || ((!sArrived.empty() || !sNearby.empty()) && difftime(now, sSaved) > SAVE_SECONDS)))
        {
            save();
        }
    }

    bool highlight(const LLUUID& id, LLColor4& colour)
    {
        static LLCachedControl<bool> highlight_arrivals(gSavedSettings, "CVRadarHighlightArrivals", true);
        if (!highlight_arrivals || !CVRadarWelcome::needsGreeting(id))
        {
            return false;
        }
        colour = LLUIColorTable::instance().getColor("CVRadarNeedsGreetingColor", LLColor4::cyan).get();
        return true;
    }

    // A line we said: ticks the people a welcome names (read and settled by CVRadarWelcomeLine)
    void onOwnChat(std::string_view said)
    {
        const std::string text(said);
        std::string rest;
        if (!CVRadarWelcomeLine::read(text, CVChatPatterns::get(WELCOME_PATTERNS), CVChatPatterns::get(NOT_WELCOME_PATTERNS), rest))
        {
            return;
        }
        const std::vector<LLWString> words = CVChatNames::chatWords(rest);

        static LLCachedControl<bool> tick_welcomed(gSavedSettings, "CVRadarTickWelcomed", true);
        if (!tick_welcomed)
        {
            CVRadarLog::write("said welcome, ticking is off", LLUUID::null, {}, text);
            return;
        }

        // Words of the region and parcel names are not names of people: "Welcome to Bluebell Bay" must not
        // tick an avatar called BluebellBay.
        std::vector<LLWString> place_words;
        if (LLViewerRegion* region = gAgent.getRegion())
        {
            place_words = CVChatNames::chatWords(region->getName());
        }
        if (LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel())
        {
            const std::vector<LLWString> parcel_words = CVChatNames::chatWords(parcel->getName());
            place_words.insert(place_words.end(), parcel_words.begin(), parcel_words.end());
        }

        // Whoever is within chat range can be greeted, and so can anyone still waiting for a greeting who has
        // wandered a little further away.
        std::vector<LLUUID> ids;
        std::vector<std::string> names;
        std::vector<std::vector<LLWString>> keys;
        const F32 chat_range = (F32)LFSimFeatureHandler::instance().sayRange();
        for (const auto& [id, nearby] : sNearby)
        {
            if (!inChatRange(nearby.mRange, chat_range) && !CVRadarWelcome::needsGreeting(id))
            {
                continue;
            }
            LLAvatarName av_name;
            if (!LLAvatarNameCache::get(id, &av_name))
            {
                continue;
            }
            ids.push_back(id);
            names.push_back(av_name.getCompleteName());
            keys.push_back(CVChatNames::nameKeys(av_name.getDisplayName(true), av_name.getAccountName()));
        }

        CVRadarLog::write("said welcome", LLUUID::null, {},
                          llformat("\"%s\"; read as: %s; %d people to match", text.c_str(), joinWords(words).c_str(), (S32)ids.size()));

        const std::vector<CVChatNames::WordMatch> matches = CVChatNames::matchWords(words, keys, place_words);
        const CVRadarWelcomeLine::Result result =
            CVRadarWelcomeLine::settle(matches, [&](size_t person) { return CVRadarChecks::isTicked(ids[person]); });

        for (const CVRadarWelcomeLine::Tick& tick : result.mTicks)
        {
            const CVChatNames::WordMatch& word = matches[tick.mWord];
            const auto key = std::find_if(word.mPeople.begin(), word.mPeople.end(), [&](const auto& match) { return match.first == tick.mPerson; });
            const std::string how = word.mWhole ? std::string("whole word") : "start of \"" + wstring_to_utf8str(key->second) + "\"";
            CVRadarChecks::setTicked(ids[tick.mPerson], true, false);
            CVRadarLog::write(tick.mAlreadyTicked ? "welcomed again, already ticked" : "ticked by welcome", ids[tick.mPerson], names[tick.mPerson],
                              llformat("\"%s\" matched by %s%s", wstring_to_utf8str(word.mWord).c_str(), how.c_str(), tick.mWhy.c_str()));
        }
        for (size_t index : result.mUnsettled)
        {
            const CVChatNames::WordMatch& word = matches[index];
            if (word.mPeople.empty())
            {
                CVRadarLog::write("no one matched", LLUUID::null, {}, llformat("\"%s\"", wstring_to_utf8str(word.mWord).c_str()));
                continue;
            }
            std::string fits;
            for (const auto& [person, key] : word.mPeople)
            {
                fits += (fits.empty() ? "" : ", ") + names[person];
            }
            CVRadarLog::write("more than one matched, all already ticked", LLUUID::null, {},
                              llformat("\"%s\": %s", wstring_to_utf8str(word.mWord).c_str(), fits.c_str()));
        }
    }

    void onNearbyChat(const LLChat& chat, std::string_view text)
    {
        if (chat.mSourceType == CHAT_SOURCE_AGENT && chat.mFromID == gAgentID &&
            (chat.mChatType == CHAT_TYPE_NORMAL || chat.mChatType == CHAT_TYPE_SHOUT || chat.mChatType == CHAT_TYPE_WHISPER))
        {
            onOwnChat(text);
        }
    }

    // The Greetings floater's Welcome tab: what a line typed there would do, read as onOwnChat reads it
    std::string tryLine(const LLPanel& panel, const std::string& line)
    {
        std::string rest;
        if (!CVRadarWelcomeLine::read(line, CVChatPatterns::get(WELCOME_PATTERNS), CVChatPatterns::get(NOT_WELCOME_PATTERNS), rest))
        {
            return panel.getString("not_a_welcome");
        }
        const std::string names = CVFloaterGreetings::nameWords(rest);
        if (names.empty())
        {
            return panel.getString("welcome_no_names");
        }
        LLStringUtil::format_map_t args;
        args["[NAMES]"] = names;
        return panel.getString("welcome_names", args);
    }

    const bool sRegistered = []()
    {
        CVRadarHooks::onUpdateStarted(onUpdateStarted);
        CVRadarHooks::onAvatarSeen(onAvatarSeen);
        CVRadarHooks::onUpdateEnded(onUpdateEnded);
        CVRadarHooks::addHighlight(HIGHLIGHT_PRECEDENCE, LIST_GROUP, highlight);
        CVRadarHooks::onNearbyChat(onNearbyChat);

        CVGreetingsTab tab;
        tab.mOrder = 10;
        tab.mPanelFile = "panel_cv_greetings_welcome.xml";
        tab.mLists = { { "welcome_patterns", WELCOME_PATTERNS }, { "not_welcome_patterns", NOT_WELCOME_PATTERNS } };
        tab.mTry = tryLine;
        CVFloaterGreetings::addTab(std::move(tab));
        return true;
    }();
}

bool CVRadarWelcome::needsGreeting(const LLUUID& avatar_id)
{
    return sArrived.contains(avatar_id) && !CVRadarChecks::isTicked(avatar_id);
}
