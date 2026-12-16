/**
 * @file cvavatarheight_test.cpp
 * @brief Tests for an avatar's height as Edit Shape shows it (cvavatarheight.h).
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

#include "../cvavatarheight.h"

namespace tut
{
    struct avatar_height_data
    {
    };
    typedef test_group<avatar_height_data> avatar_height_group;
    typedef avatar_height_group::object avatar_height_object;
    tut::avatar_height_group avatar_height_tests("CVAvatarHeight");

    // Metres: the body size plus Edit Shape's correction, two decimals
    template<> template<>
    void avatar_height_object::test<1>()
    {
        ensure_equals("metres", CVAvatarHeight::text(1.655f, true), std::string("1.85 m"));
        ensure_equals("short", CVAvatarHeight::text(0.805f, true), std::string("1.00 m"));
    }

    // Feet: the same height divided by a foot
    template<> template<>
    void avatar_height_object::test<2>()
    {
        ensure_equals("feet", CVAvatarHeight::text(1.829f - 0.195f, false), std::string("6.00 ft"));
        ensure_equals("one metre", CVAvatarHeight::text(1.f - 0.195f, false), std::string("3.28 ft"));
    }

    // No size yet: nothing shown
    template<> template<>
    void avatar_height_object::test<3>()
    {
        ensure_equals("zero", CVAvatarHeight::text(0.f, true), std::string());
        ensure_equals("negative", CVAvatarHeight::text(-1.f, false), std::string());
    }
}
