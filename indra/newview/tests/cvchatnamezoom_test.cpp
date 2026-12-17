/**
 * @file cvchatnamezoom_test.cpp
 * @brief Tests for when double-clicking a name in chat zooms to the avatar (cvchatnamezoom.h).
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

#include "../cvchatnamezoom.h"
#include "../llavataractions.h"
#include "llcontrol.h"
#include "llnotificationsutil.h"
#include "lltrans.h"

#include <string>
#include <vector>

namespace
{
    const LLUUID SELF("50000000-0000-0000-0000-000000000001");
    const LLUUID OTHER("50000000-0000-0000-0000-000000000002");
    const LLUUID FAR_AWAY("50000000-0000-0000-0000-000000000003");

    std::vector<std::string> sCalls;
}

// Stand-ins for the viewer: we are SELF; FAR_AWAY can't be zoomed to; the calls are recorded
LLUUID gAgentID = SELF;
LLControlGroup gSavedSettings("Global");

bool LLAvatarActions::canZoomIn(const LLUUID& id) { return id != FAR_AWAY; }
void LLAvatarActions::zoomIn(const LLUUID& id) { sCalls.push_back("zoom " + id.asString()); }
std::string LLTrans::getString(std::string_view xml_desc, const LLStringUtil::format_map_t& args, bool)
{
    return std::string(xml_desc) + " " + static_cast<std::string>(args.at("AVATARNAME"));
}
LLNotificationPtr LLNotificationsUtil::add(const std::string& name, const LLSD& substitutions)
{
    sCalls.push_back(name + ": " + substitutions["MESSAGE"].asString());
    return {};
}

namespace tut
{
    struct chatnamezoom_data
    {
    };
    typedef test_group<chatnamezoom_data> chatnamezoom_group;
    typedef chatnamezoom_group::object chatnamezoom_object;
    tut::chatnamezoom_group chatnamezoom_testgroup("CVChatNameZoom");

    // Another avatar's name zooms; everything else opens the inspector
    template<> template<>
    void chatnamezoom_object::test<1>()
    {
        ensure("another avatar", CVChatNameZoom::zooms(true, true, true, OTHER, SELF));
        ensure("setting off", !CVChatNameZoom::zooms(false, true, true, OTHER, SELF));
        ensure("(i) hidden, as RLVa may", !CVChatNameZoom::zooms(true, false, true, OTHER, SELF));
        ensure("an object or system message", !CVChatNameZoom::zooms(true, true, false, OTHER, SELF));
        ensure("no avatar", !CVChatNameZoom::zooms(true, true, true, LLUUID::null, SELF));
        ensure("our own name", !CVChatNameZoom::zooms(true, true, true, SELF, SELF));
    }

    // From the chat header: zooms, or says the avatar is out of range in a tip; otherwise leaves it to the
    // inspector; CVChatNameDoubleClickZoom off leaves everything to the inspector
    template<> template<>
    void chatnamezoom_object::test<2>()
    {
        gSavedSettings.declareBOOL("CVChatNameDoubleClickZoom", true, "test");
        sCalls.clear();
        ensure("zoomed", CVChatNameZoom::doubleClicked(OTHER, "Wren Ashdown", true, true));
        ensure("out of range: taken", CVChatNameZoom::doubleClicked(FAR_AWAY, "Pebble", true, true));
        ensure("our own name: the inspector", !CVChatNameZoom::doubleClicked(SELF, "Me", true, true));
        ensure_equals("two calls", sCalls.size(), (size_t)2);
        ensure_equals(sCalls[0], "zoom " + OTHER.asString());
        ensure_equals(sCalls[1], std::string("SystemMessageTip: camera_no_focus Pebble"));

        gSavedSettings.setBOOL("CVChatNameDoubleClickZoom", false);
        ensure("off: the inspector", !CVChatNameZoom::doubleClicked(OTHER, "Wren Ashdown", true, true));
        ensure_equals("no more calls", sCalls.size(), (size_t)2);
    }
}
