/**
 * @file cvradarwelcomeline_test.cpp
 * @brief Tests for reading a welcome and whom it ticks (cvradarwelcomeline.h).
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

#include "../cvradarwelcomeline.h"
#include "llcontrol.h"

#include <set>

// cvchatpatterns.cpp reads its settings from here; these tests give it compiled patterns instead
LLControlGroup gSavedPerAccountSettings("PerAccount");

// All names here are invented.
namespace
{
    // People nearby, by index: two Ashdowns, two Thistles
    const std::vector<std::vector<LLWString>> PEOPLE = { CVChatNames::nameKeys("Wren Ashdown", "wren.ashdown"),
                                                         CVChatNames::nameKeys("Pebble Ashdown", "pebble.ashdown"),
                                                         CVChatNames::nameKeys("Thistle", "thistle.vell"),
                                                         CVChatNames::nameKeys("Thistle", "thistle.grell") };

    // Whom a line ticks, with these people ticked before it
    std::set<size_t> ticks(const std::string& line, std::set<size_t> ticked_before = {}, CVRadarWelcomeLine::Result* result_out = nullptr)
    {
        const auto matches = CVChatNames::matchWords(CVChatNames::chatWords(line), PEOPLE);
        const CVRadarWelcomeLine::Result result =
            CVRadarWelcomeLine::settle(matches, [&](size_t person) { return ticked_before.contains(person); });
        std::set<size_t> ticked;
        for (const auto& tick : result.mTicks)
        {
            ticked.insert(tick.mPerson);
        }
        if (result_out)
        {
            *result_out = result;
        }
        return ticked;
    }
}

namespace tut
{
    struct welcomeline_data
    {
    };
    typedef test_group<welcomeline_data> welcomeline_group;
    typedef welcomeline_group::object welcomeline_object;
    tut::welcomeline_group welcomeline_testgroup("CVRadarWelcomeLine");

    // Reading a line: a welcome once the never-a-welcome parts are left out; the names are in the rest
    template<> template<>
    void welcomeline_object::test<1>()
    {
        const auto welcome = CVChatPatterns::compile({ "\\bwelcome\\b" });
        const auto not_welcome = CVChatPatterns::compile({ "\\byou['’]?re welcome\\b" });
        std::string rest;
        ensure("a welcome", CVRadarWelcomeLine::read("Welcome back, Quorra!", welcome, not_welcome, rest));
        ensure_equals("the rest", rest, std::string("        back, Quorra!"));
        ensure("you're welcome is not", !CVRadarWelcomeLine::read("you're welcome Quorra", welcome, not_welcome, rest));
        ensure("a welcome after one that isn't",
               CVRadarWelcomeLine::read("you're welcome, and welcome Quorra", welcome, not_welcome, rest) && rest.find("Quorra") != std::string::npos);
        ensure("no welcome at all", !CVRadarWelcomeLine::read("hello Quorra", welcome, not_welcome, rest));
    }

    // A word that names one person ticks them; more of the same name ticks no one else
    template<> template<>
    void welcomeline_object::test<2>()
    {
        ensure("first name", ticks("Wren") == std::set<size_t>{ 0 });
        ensure("full name: Ashdown is Wren's", ticks("Wren Ashdown") == std::set<size_t>{ 0 });
        ensure("the order doesn't matter", ticks("Ashdown Wren") == std::set<size_t>{ 0 });
        ensure("two people", ticks("Wren and Pebble") == std::set<size_t>{ 0, 1 });
        ensure("another Ashdown", ticks("Pebble, another Ashdown") == std::set<size_t>{ 1 });
        ensure("the start of a name", ticks("Peb") == std::set<size_t>{ 1 });
    }

    // A word that fits several people ticks those not ticked yet
    template<> template<>
    void welcomeline_object::test<3>()
    {
        ensure("both waiting: both", ticks("Thistle") == std::set<size_t>{ 2, 3 });
        ensure("one ticked: the other", ticks("Thistle", { 2 }) == std::set<size_t>{ 3 });
        CVRadarWelcomeLine::Result result;
        ensure("both ticked: no one", ticks("Thistle", { 2, 3 }, &result).empty());
        ensure_equals("left unsettled", result.mUnsettled.size(), (size_t)1);
        ensure("the log says why", ticks("Ashdown", {}, &result).size() == 2 && !result.mTicks.front().mWhy.empty());
    }

    // Welcomed again, and words that name no one
    template<> template<>
    void welcomeline_object::test<4>()
    {
        CVRadarWelcomeLine::Result result;
        ensure("ticked again", ticks("Wren", { 0 }, &result) == std::set<size_t>{ 0 } && result.mTicks.front().mAlreadyTicked);
        ensure("no one", ticks("Xoqen", {}, &result).empty() && result.mUnsettled.size() == 1);
        ensure("fillers are not names", ticks("welcome to you all", {}, &result).empty() && result.mUnsettled.empty());
    }
}
