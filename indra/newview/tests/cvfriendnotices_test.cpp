/**
 * @file cvfriendnotices_test.cpp
 * @brief Tests for friends' log in and log out notices (cvfriendnotices.h).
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

#include "linden_common.h"

#include "../test/lltut.h"

#include "../cvfriendnotices.h"
#include "llcontrol.h"

// The viewer's settings, which wanted and where read
LLControlGroup gSavedSettings("Global");

namespace tut
{
    struct friendnotices_data
    {
    };
    typedef test_group<friendnotices_data> friendnotices_group;
    typedef friendnotices_group::object friendnotices_object;
    tut::friendnotices_group friendnotices_testgroup("CVFriendNotices");

    // Log in and log out are chosen apart; each goes to toasts or the console, never both
    template<> template<>
    void friendnotices_object::test<1>()
    {
        ensure("log in wanted", CVFriendNotices::wanted(true, true, false));
        ensure("log out not", !CVFriendNotices::wanted(false, true, false));
        ensure("log out wanted", CVFriendNotices::wanted(false, false, true));
        ensure("log in not", !CVFriendNotices::wanted(true, false, true));
        ensure("toast", CVFriendNotices::asToast(true, CVFriendNotices::AS_TOASTS)
                        && !CVFriendNotices::inConsole(true, CVFriendNotices::AS_TOASTS));
        ensure("console", CVFriendNotices::inConsole(true, CVFriendNotices::IN_CONSOLE)
                          && !CVFriendNotices::asToast(true, CVFriendNotices::IN_CONSOLE));
        ensure("not wanted: neither", !CVFriendNotices::asToast(false, CVFriendNotices::AS_TOASTS)
                                      && !CVFriendNotices::inConsole(false, CVFriendNotices::IN_CONSOLE));
    }

    // The settings and their defaults: log ins in the console, no log outs
    template<> template<>
    void friendnotices_object::test<2>()
    {
        gSavedSettings.declareBOOL("CVFriendLogInNotice", true, "test");
        gSavedSettings.declareBOOL("CVFriendLogOutNotice", false, "test");
        gSavedSettings.declareS32("CVFriendStatusNoticeWhere", 1, "test");
        ensure("log ins", CVFriendNotices::wanted(true));
        ensure("no log outs", !CVFriendNotices::wanted(false));
        ensure_equals("in the console", CVFriendNotices::where(), CVFriendNotices::IN_CONSOLE);
        gSavedSettings.setBOOL("CVFriendLogOutNotice", true);
        gSavedSettings.setS32("CVFriendStatusNoticeWhere", 0);
        ensure("log outs on", CVFriendNotices::wanted(false));
        ensure_equals("as toasts", CVFriendNotices::where(), CVFriendNotices::AS_TOASTS);
    }

    // The header status loses its full stop and spaces
    template<> template<>
    void friendnotices_object::test<3>()
    {
        ensure_equals(CVFriendNotices::headerStatus("is online."), std::string("is online"));
        ensure_equals(CVFriendNotices::headerStatus("is offline. "), std::string("is offline"));
        ensure_equals(CVFriendNotices::headerStatus("ist online"), std::string("ist online"));
        ensure_equals(CVFriendNotices::headerStatus("\xE3\x81\x8C\xE3\x82\xAA\xE3\x83\xB3\xE3\x83\xA9\xE3\x82\xA4\xE3\x83\xB3\xE3\x81\xA7\xE3\x81\x99\xE3\x80\x82"),
                      std::string("\xE3\x81\x8C\xE3\x82\xAA\xE3\x83\xB3\xE3\x83\xA9\xE3\x82\xA4\xE3\x83\xB3\xE3\x81\xA7\xE3\x81\x99"));
        ensure_equals("empty", CVFriendNotices::headerStatus(""), std::string());
    }
}
