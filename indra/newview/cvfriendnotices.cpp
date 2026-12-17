/**
 * @file cvfriendnotices.cpp
 * @brief Friends' log in and log out notices: chosen apart, as toasts or in the console.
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

#include "cvfriendnotices.h"

#include "llviewercontrol.h"

bool CVFriendNotices::wanted(bool online)
{
    static LLCachedControl<bool> log_in(gSavedSettings, "CVFriendLogInNotice", true);
    static LLCachedControl<bool> log_out(gSavedSettings, "CVFriendLogOutNotice", false);
    return wanted(online, log_in, log_out);
}

S32 CVFriendNotices::where()
{
    static LLCachedControl<S32> notice_where(gSavedSettings, "CVFriendStatusNoticeWhere", IN_CONSOLE);
    return notice_where;
}

std::string CVFriendNotices::headerStatus(const std::string& text)
{
    std::string status = text;
    while (!status.empty() && (status.back() == '.' || status.back() == ' '))
    {
        status.pop_back();
    }
    const std::string japanese_full_stop = "\xE3\x80\x82"; // 。
    if (status.ends_with(japanese_full_stop))
    {
        status.resize(status.size() - japanese_full_stop.size());
    }
    return status;
}
