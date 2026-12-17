/**
 * @file cvradarhooks_test.cpp
 * @brief Tests for the registry our nearby people features hook into Firestorm's radar through (cvradarhooks.h).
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

#include "../cvradarhooks.h"
#include "llchat.h"

#include <string>
#include <vector>

// The registry is shared by every test in this file, as by every feature in the viewer: each test registers
// its own callbacks and tells its calls apart by its own avatar keys.
namespace
{
    const LLUUID WREN("10000000-0000-0000-0000-000000000001");
    const LLUUID PEBBLE("10000000-0000-0000-0000-000000000002");
    const LLUUID THISTLE("10000000-0000-0000-0000-000000000003");
}

namespace tut
{
    struct radarhooks_data
    {
    };
    typedef test_group<radarhooks_data> radarhooks_group;
    typedef radarhooks_group::object radarhooks_object;
    tut::radarhooks_group radarhooks_testgroup("CVRadarHooks");

    // No highlights registered: everyone is in the normal list group and keeps Firestorm's colour
    template<> template<>
    void radarhooks_object::test<1>()
    {
        ensure("no highlights yet", !CVRadarHooks::hasHighlights());
        ensure_equals("normal group", CVRadarHooks::listGroup(WREN), CVRadarHooks::LIST_GROUP_NORMAL);
        LLColor4 colour = LLColor4::white;
        CVRadarHooks::nameColour(WREN, colour);
        ensure("colour kept", colour == LLColor4::white);
    }

    // Highlights are asked lowest precedence first; the first that applies gives both colour and list group,
    // whatever order they were registered in
    template<> template<>
    void radarhooks_object::test<2>()
    {
        // Registered first, asked second: applies to Wren and Pebble
        CVRadarHooks::addHighlight(200, 100, [](const LLUUID& id, LLColor4& colour)
        {
            if (id != WREN && id != PEBBLE)
            {
                return false;
            }
            colour = LLColor4::cyan;
            return true;
        });
        // Asked first: applies to Pebble only. It writes its colour even where it doesn't apply, which must
        // not show.
        CVRadarHooks::addHighlight(100, 200, [](const LLUUID& id, LLColor4& colour)
        {
            colour = LLColor4::green;
            return id == PEBBLE;
        });
        ensure("has highlights", CVRadarHooks::hasHighlights());

        LLColor4 colour = LLColor4::white;
        CVRadarHooks::nameColour(WREN, colour);
        ensure("Wren: the only highlight that applies", colour == LLColor4::cyan);
        ensure_equals("Wren's group", CVRadarHooks::listGroup(WREN), 100);

        colour = LLColor4::white;
        CVRadarHooks::nameColour(PEBBLE, colour);
        ensure("Pebble: the lower precedence wins", colour == LLColor4::green);
        ensure_equals("Pebble's group comes with it", CVRadarHooks::listGroup(PEBBLE), 200);

        colour = LLColor4::white;
        CVRadarHooks::nameColour(THISTLE, colour);
        ensure("Thistle: no highlight, no stray colour", colour == LLColor4::white);
        ensure_equals("Thistle's group", CVRadarHooks::listGroup(THISTLE), CVRadarHooks::LIST_GROUP_NORMAL);
    }

    // Updates: every callback, in the order registered; an avatar's first seen time can be changed
    template<> template<>
    void radarhooks_object::test<3>()
    {
        std::vector<std::string> calls;
        bool record = true;
        CVRadarHooks::onUpdateStarted([&](time_t now) { if (record) calls.push_back("started " + std::to_string(now)); });
        CVRadarHooks::onAvatarSeen([&](const LLUUID& id, F32 range, F32 chat_range, time_t, time_t& first_seen)
        {
            if (!record)
            {
                return;
            }
            calls.push_back(llformat("seen %s %.0f/%.0f", id == WREN ? "Wren" : "other", range, chat_range));
            first_seen = 5;
        });
        CVRadarHooks::onAvatarSeen([&](const LLUUID&, F32, F32, time_t, time_t& first_seen)
        {
            if (record)
            {
                calls.push_back("second sees first seen " + std::to_string(first_seen));
            }
        });
        CVRadarHooks::onUpdateEnded([&](time_t now) { if (record) calls.push_back("ended " + std::to_string(now)); });

        time_t first_seen = 1;
        CVRadarHooks::updateStarted(100);
        CVRadarHooks::avatarSeen(WREN, 12.f, 20.f, 100, first_seen);
        CVRadarHooks::updateEnded(101);
        record = false;

        ensure_equals("four calls", calls.size(), (size_t)4);
        ensure_equals(calls[0], std::string("started 100"));
        ensure_equals(calls[1], std::string("seen Wren 12/20"));
        ensure_equals(calls[2], std::string("second sees first seen 5"));
        ensure_equals(calls[3], std::string("ended 101"));
        ensure_equals("first seen changed", first_seen, (time_t)5);
    }

    // Columns: their bits for FSRadarColumnConfig, and their cells appended in the order registered
    template<> template<>
    void radarhooks_object::test<4>()
    {
        CVRadarHooks::addColumn("test_one", 1 << 20, [](const LLUUID& id, LLSD& columns)
        {
            LLSD cell;
            cell["column"] = "test_one";
            cell["value"] = id == WREN ? "wren" : "other";
            columns.append(cell);
        });
        CVRadarHooks::addColumn("test_two", 1 << 21, [](const LLUUID&, LLSD& columns)
        {
            LLSD cell;
            cell["column"] = "test_two";
            columns.append(cell);
        });

        std::map<std::string, U32> bits = { { "name", 1 } };
        CVRadarHooks::addColumnBits(bits);
        ensure_equals("Firestorm's kept", bits["name"], (U32)1);
        ensure_equals("first", bits["test_one"], (U32)(1 << 20));
        ensure_equals("second", bits["test_two"], (U32)(1 << 21));

        LLSD columns = LLSD::emptyArray();
        columns.append(LLSD().with("column", "name"));
        CVRadarHooks::addCells(WREN, columns);
        ensure_equals("appended", columns.size(), 3);
        ensure_equals(columns[1]["column"].asString(), std::string("test_one"));
        ensure_equals(columns[1]["value"].asString(), std::string("wren"));
        ensure_equals(columns[2]["column"].asString(), std::string("test_two"));
    }

    // Chat: nearby chat and object IMs reach every callback with their text
    template<> template<>
    void radarhooks_object::test<5>()
    {
        std::vector<std::string> heard;
        CVRadarHooks::onNearbyChat([&](const LLChat& chat, std::string_view text)
        {
            heard.push_back((chat.mFromID == WREN ? "Wren: " : "other: ") + std::string(text));
        });
        CVRadarHooks::onObjectIM([&](std::string_view text, std::string_view object_name)
        {
            heard.push_back(std::string(object_name) + ": " + std::string(text));
        });

        LLChat chat("Hello");
        chat.mFromID = WREN;
        CVRadarHooks::nearbyChat(chat, "Hello");
        CVRadarHooks::objectIM("Thank you for the tip", "Tip jar");
        ensure_equals("two heard", heard.size(), (size_t)2);
        ensure_equals(heard[0], std::string("Wren: Hello"));
        ensure_equals(heard[1], std::string("Tip jar: Thank you for the tip"));
    }

    // Rows: each row added reaches every callback, with its avatar
    template<> template<>
    void radarhooks_object::test<6>()
    {
        std::vector<LLUUID> rows;
        CVRadarHooks::onRowAdded([&](const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list)
        {
            ensure("no list in the test", !row && !list);
            rows.push_back(id);
        });
        CVRadarHooks::rowAdded(PEBBLE, nullptr, nullptr);
        ensure_equals("one row", rows.size(), (size_t)1);
        ensure("its avatar", rows[0] == PEBBLE);
    }
}
