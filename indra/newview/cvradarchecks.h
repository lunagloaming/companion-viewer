/**
 * @file cvradarchecks.h
 * @brief The Greeted checkbox column on the nearby people list: a personal checklist.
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

#ifndef CV_RADARCHECKS_H
#define CV_RADARCHECKS_H

#include "lluuid.h"

#include <ctime>
#include <functional>

// The Greeted column: a checkbox per person, first on the list, without header text. The ticks are kept
// apart from the radar's entries, so someone who leaves range and comes back keeps theirs, and are saved in
// the account's folder (radar_ticks.xml): logging back in within CVRadarMemoryHours of closing the viewer
// brings them back. Other features tick and untick through here (a welcome in chat, a thanked tipper) and
// hear about ticks changed by hand.
namespace CVRadarChecks
{
    bool isTicked(const LLUUID& avatar_id);
    // by_hand: clicked on the list (logged, and told to onTickedByHand's callbacks)
    void setTicked(const LLUUID& avatar_id, bool ticked, bool by_hand);
    void onTickedByHand(std::function<void(const LLUUID& avatar_id, bool ticked)> callback);

    // Whether state saved this long ago (seconds) is still remembered (CVRadarMemoryHours), for every
    // feature's saved state alike
    bool remembers(F64 age_seconds);
}

#endif // CV_RADARCHECKS_H
