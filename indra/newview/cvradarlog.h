/**
 * @file cvradarlog.h
 * @brief greetings_log.txt: what our nearby people features did, for going through a session afterwards.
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

#ifndef CV_RADARLOG_H
#define CV_RADARLOG_H

#include "lluuid.h"

#include <string>
#include <string_view>

// One tab-separated line per event in greetings_log.txt in the account's folder:
// time (UTC), event, name, key, details.
namespace CVRadarLog
{
    void write(std::string_view event, const LLUUID& avatar_id = LLUUID::null, std::string_view name = {}, std::string_view details = {});

    // For someone whose name may not be known yet: the line is written once it is, with the time of the event.
    void writeAbout(std::string_view event, const LLUUID& avatar_id, std::string_view details = {});
}

#endif // CV_RADARLOG_H
