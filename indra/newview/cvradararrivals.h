/**
 * @file cvradararrivals.h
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

#ifndef CV_RADARARRIVALS_H
#define CV_RADARARRIVALS_H

#include "lluuid.h"

#include <ctime>
#include <functional>
#include <string>
#include <unordered_map>

// The bookkeeping behind CVRadarWelcome (see cvradarwelcome.h): who arrived, who was already there when we
// arrived, and the saved state (radar_arrivals.xml) that tells the two apart after logging back in. The
// welcome feature feeds it each radar update with where we are; it writes what happens to greetings_log.txt.
namespace CVRadarArrivals
{
    struct Nearby
    {
        F32     mRange;
        time_t  mFirstSeen;
    };

    // Once per radar update, before the avatars: the region we are in (null if none yet), whether a teleport
    // is under way, and the place's name for the log (asked only when it is written)
    void updateStarted(time_t now, const LLUUID& region_id, bool teleporting, const std::function<std::string()>& place);
    // For each avatar on the list; first_seen may be changed (back after logging out: the saved time)
    void avatarSeen(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen);
    void updateEnded(time_t now);

    // Came within chat range after we arrived
    bool arrived(const LLUUID& avatar_id);
    // Arrived and isn't ticked yet
    bool needsGreeting(const LLUUID& avatar_id);
    // Who was on the list in the last update
    const std::unordered_map<LLUUID, Nearby>& nearby();
    bool inChatRange(F32 range, F32 chat_range);
}

#endif // CV_RADARARRIVALS_H
