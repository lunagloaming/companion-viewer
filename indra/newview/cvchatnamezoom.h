/**
 * @file cvchatnamezoom.h
 * @brief Double-clicking an avatar's name in a chat header zooms the camera to them.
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

#ifndef CV_CHATNAMEZOOM_H
#define CV_CHATNAMEZOOM_H

#include "lluuid.h"

#include <string>

// In v2-style chat headers, double-clicking an avatar's name opened the inspector, the same as the (i) button
// beside it. With CVChatNameDoubleClickZoom (on by default) it zooms the camera to the avatar, as double-clicking
// in the radar does; out of range, a notification tip says so. Objects, system messages and our own name still
// open the inspector, and so does a hidden (i) button (RLVa).
namespace CVChatNameZoom
{
    // Whether a double-click zooms (true) or opens the inspector (false); apart from the viewer, for the tests
    inline bool zooms(bool enabled, bool info_shown, bool from_agent, const LLUUID& avatar_id, const LLUUID& self_id)
    {
        return enabled && info_shown && from_agent && avatar_id.notNull() && avatar_id != self_id;
    }

    // From the chat header: true if the double-click was taken (zoomed, or told the avatar is out of range);
    // false to open the inspector
    bool doubleClicked(const LLUUID& avatar_id, const std::string& name, bool info_shown, bool from_agent);
}

#endif // CV_CHATNAMEZOOM_H
