/**
 * @file cvradarwelcome.h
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

#ifndef CV_RADARWELCOME_H
#define CV_RADARWELCOME_H

#include "lluuid.h"

// Someone who comes within chat range after we arrive (log in, change region, teleport) is a newcomer.
// Until ticked as greeted, newcomers are shown in their own colour (CVRadarNeedsGreetingColor) at the top
// of the nearby people list (CVRadarHighlightArrivals). A line we say in nearby chat that the welcome
// patterns (CVGreetingWelcomePatterns, less CVGreetingNotWelcomePatterns) match ticks the people it names
// (CVRadarTickWelcomed). Who arrived is saved in the account's folder (radar_arrivals.xml) and kept as
// long as the ticks (CVRadarMemoryHours); logging back in at the same region tells apart those who came
// while we were away. Everything is written to greetings_log.txt. Registered from this file alone.
namespace CVRadarWelcome
{
    // Came within chat range after we arrived, and isn't ticked yet
    bool needsGreeting(const LLUUID& avatar_id);
}

#endif // CV_RADARWELCOME_H
