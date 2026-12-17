/**
 * @file cvradararrivals.cpp
 * @brief Who came within chat range after we arrived, for the welcome feature; apart from the viewer so it can be tested.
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

#include "cvradararrivals.h"

#include "cvradarchecks.h"
#include "cvradarhooks.h"
#include "cvradarlog.h"
#include "fscommon.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "llviewercontrol.h"

#include <unordered_set>

using Nearby = CVRadarArrivals::Nearby;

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

    std::unordered_set<LLUUID> sArrived;        // came within chat range after we arrived
    std::unordered_set<LLUUID> sAlreadyHere;    // within chat range when we arrived
    LLUUID sArrivalRegion;
    time_t sArrivalTime = 0;
    bool sArrivalLogged = true;

    std::unordered_map<LLUUID, Nearby> sNearby;     // the last update's
    std::unordered_map<LLUUID, Nearby> sUpdating;   // the update under way
    F32 sChatRange = 0.f;                           // the last update's, for saving who was within it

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
        for (const auto& [id, nearby] : sNearby)
        {
            first_seen[id.asString()] = LLDate((F64)nearby.mFirstSeen);
            if (CVRadarArrivals::inChatRange(nearby.mRange, sChatRange))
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
}


void CVRadarArrivals::updateStarted(time_t now, const LLUUID& region_id, bool teleporting, const std::function<std::string()>& place)
{
    if (!sLoaded && !gDirUtilp->getLindenUserDir().empty())
    {
        load();
    }
    sUpdating.clear();

    // We arrive somewhere when we log in, change region or teleport. Until things settle, whoever is
    // within chat range was already there.
    if (region_id.notNull() && (region_id != sArrivalRegion || teleporting))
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
    else if (!sArrivalLogged && region_id.notNull() && difftime(now, sArrivalTime) > arrivalSettleSeconds())
    {
        sArrivalLogged = true;
        CVRadarLog::write(sReturning ? "I came back" : "I arrived", LLUUID::null, {},
                          llformat("%s; %d already within chat range", place().c_str(), (S32)sAlreadyHere.size()));
        sReturning = false;
        sSavedFirstSeen.clear();
        sSavedInChatRange.clear();
        for (const LLUUID& id : sAlreadyHere)
        {
            CVRadarLog::writeAbout("already here", id);
        }
    }
}

void CVRadarArrivals::avatarSeen(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen)
{
    if (sReturning)
    {
        if (auto saved = sSavedFirstSeen.find(id); saved != sSavedFirstSeen.end())
        {
            first_seen = saved->second;
        }
    }
    sUpdating[id] = { range, first_seen };
    sChatRange = chat_range;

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

void CVRadarArrivals::updateEnded(time_t now)
{
    for (const auto& [id, nearby] : sNearby)
    {
        if (!sUpdating.contains(id) && needsGreeting(id))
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

bool CVRadarArrivals::arrived(const LLUUID& avatar_id)
{
    return sArrived.contains(avatar_id);
}

bool CVRadarArrivals::needsGreeting(const LLUUID& avatar_id)
{
    return arrived(avatar_id) && !CVRadarChecks::isTicked(avatar_id);
}

const std::unordered_map<LLUUID, Nearby>& CVRadarArrivals::nearby()
{
    return sNearby;
}

bool CVRadarArrivals::inChatRange(F32 range, F32 chat_range)
{
    return range > AVATAR_UNKNOWN_RANGE && range <= chat_range;
}
