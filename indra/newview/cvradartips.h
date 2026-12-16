/**
 * @file cvradartips.h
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

#ifndef CV_RADARTIPS_H
#define CV_RADARTIPS_H

#include "lluuid.h"

// Tips (CVRadarTrackTippers): someone a tip jar's chat or IM names (CVGreetingTipPatterns), or marked by hand
// in the nearby people menu, is a tipper, shown with a coin in the Tipped column. A new tip unticks them as
// greeted and shows them in their own colour (CVRadarAwaitingThanksColor) near the top of the list, until a
// line we say in nearby chat thanks them by name (CVGreetingThanksPatterns) or Greeted is ticked for them by
// hand, which ticks them again. Tippers are saved in the account's folder (radar_tips.xml) as long as the
// ticks are kept (CVRadarMemoryHours). Everything is written to greetings_log.txt. Registered from this file
// alone.
namespace CVRadarTips
{
    bool isTipper(const LLUUID& avatar_id);
    // Tipped, and not thanked yet
    bool awaitsThanks(const LLUUID& avatar_id);
}

#endif // CV_RADARTIPS_H
