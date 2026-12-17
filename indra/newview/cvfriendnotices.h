/**
 * @file cvfriendnotices.h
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

#ifndef CV_FRIENDNOTICES_H
#define CV_FRIENDNOTICES_H

#include "llstyle.h"

#include <string>

class LLTextBox;

// Preferences > Notifications > People, "Notify me when my friends log in or out:" had three checkboxes: as
// toasts (ChatOnlineNotification), in nearby chat and console (OnlineOfflinetoNearbyChat), and in nearby chat only
// (OnlineOfflinetoNearbyChatHistory). They are replaced by "Log In" and "Log Out" checkboxes (CVFriendLogInNotice,
// on, and CVFriendLogOutNotice, off) and a choice of "as Toasts" or "in Console" (CVFriendStatusNoticeWhere, 0 or
// 1, in the console by default). In the console means the console and nearby chat, as before. The old settings
// are no longer read.
//
// Whether a toast shows is decided where the notice is made (llcallingcard.cpp) and passed to the toast handler
// in the notification's payload (TOAST_KEY). Contact sets keep their own toast and nearby chat settings; the two
// "for ALL friends" checkboxes in the contact set settings, which were the old settings, are gone.
//
// With V2 chat headers, a log in or out line in nearby chat is only a header: the name, "is online" in the text
// colour, the username and the time, with nothing beneath (fschathistory.cpp). It always has a header of its own,
// and the same person's next line gets a new one. V1 headers are unchanged.
namespace CVFriendNotices
{
    constexpr char TOAST_KEY[] = "cv_show_toast";      // in the FriendOnlineOffline notification's payload
    constexpr char HEADER_STATUS_KEY[] = "header_status"; // in the chat args: the status for the header
    constexpr S32 AS_TOASTS = 0;
    constexpr S32 IN_CONSOLE = 1;

    // Whether all friends' notices of this kind are wanted (log in or log out)
    inline bool wanted(bool online, bool log_in, bool log_out) { return online ? log_in : log_out; }
    bool wanted(bool online); // from the settings

    // Where they go (CVFriendStatusNoticeWhere)
    S32 where();
    inline bool asToast(bool wanted, S32 where) { return wanted && where != IN_CONSOLE; }
    inline bool inConsole(bool wanted, S32 where) { return wanted && where == IN_CONSOLE; }

    // "is online." as it goes in a header after the name: without its full stop (or the Japanese one)
    std::string headerStatus(const std::string& text);

    // Appends the status to a header's name, in the chat text colour (cvfriendnoticesheader.cpp)
    void appendHeaderStatus(LLTextBox* name_box, const std::string& status, const LLStyle::Params& name_style);
}

#endif // CV_FRIENDNOTICES_H
