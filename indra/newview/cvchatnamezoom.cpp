/**
 * @file cvchatnamezoom.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvchatnamezoom.h"

#include "llagent.h"
#include "llavataractions.h"
#include "llnotificationsutil.h"
#include "lltrans.h"
#include "llviewercontrol.h"

bool CVChatNameZoom::doubleClicked(const LLUUID& avatar_id, const std::string& name, bool info_shown, bool from_agent)
{
    static LLCachedControl<bool> enabled(gSavedSettings, "CVChatNameDoubleClickZoom", true);
    if (!zooms(enabled, info_shown, from_agent, avatar_id, gAgentID))
    {
        return false;
    }
    if (LLAvatarActions::canZoomIn(avatar_id))
    {
        LLAvatarActions::zoomIn(avatar_id);
        return true;
    }
    // Out of range: a tip, where the radar writes the same string into nearby chat
    LLStringUtil::format_map_t string_args;
    string_args["AVATARNAME"] = name;
    LLSD args;
    args["MESSAGE"] = LLTrans::getString("camera_no_focus", string_args);
    LLNotificationsUtil::add("SystemMessageTip", args);
    return true;
}
