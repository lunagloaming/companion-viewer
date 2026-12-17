/**
 * @file cvfloatergreetings_test.cpp
 * @brief Tests for the Greetings floater's tabs and list lines (cvfloatergreetings.h, cvfloatergreetingstabs.cpp).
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

#include "../cvfloatergreetings.h"

namespace
{
    CVGreetingsTab tab(S32 order, const std::string& panel_file)
    {
        CVGreetingsTab result;
        result.mOrder = order;
        result.mPanelFile = panel_file;
        return result;
    }

    std::vector<std::string> panelFiles()
    {
        std::vector<std::string> files;
        for (const CVGreetingsTab& registered : CVFloaterGreetings::tabs())
        {
            files.push_back(registered.mPanelFile);
        }
        return files;
    }
}

namespace tut
{
    struct floatergreetings_data
    {
    };
    typedef test_group<floatergreetings_data> floatergreetings_group;
    typedef floatergreetings_group::object floatergreetings_object;
    tut::floatergreetings_group floatergreetings_testgroup("CVFloaterGreetings");

    // Tabs: in order of mOrder, whatever order the features add them in; equal orders keep the order added
    template<> template<>
    void floatergreetings_object::test<1>()
    {
        CVFloaterGreetings::addTab(tab(20, "thanks"));
        CVFloaterGreetings::addTab(tab(10, "welcome"));
        CVFloaterGreetings::addTab(tab(20, "tips"));
        CVFloaterGreetings::addTab(tab(5, "first"));
        ensure("ordered", panelFiles() == std::vector<std::string>{ "first", "welcome", "thanks", "tips" });
    }

    // A list's lines: empty lines left out, Windows line ends and a last line without one read alike
    template<> template<>
    void floatergreetings_object::test<2>()
    {
        ensure("empty", CVFloaterGreetings::splitLines("").empty());
        ensure("only line ends", CVFloaterGreetings::splitLines("\n\r\n\n").empty());
        ensure("lines", CVFloaterGreetings::splitLines("\\bwelcome\\b\r\n\nhi (.+)\nthanks") ==
                            std::vector<std::string>{ "\\bwelcome\\b", "hi (.+)", "thanks" });
        ensure("spaces kept", CVFloaterGreetings::splitLines(" a b \n") == std::vector<std::string>{ " a b " });
        ensure_equals("joined", CVFloaterGreetings::joinLines({ "one", "two" }), std::string("one\ntwo"));
        ensure_equals("nothing to join", CVFloaterGreetings::joinLines({}), std::string());
        const std::vector<std::string> lines = { "\\bwelcome\\b", "hi (.+)" };
        ensure("round trip", CVFloaterGreetings::splitLines(CVFloaterGreetings::joinLines(lines)) == lines);
    }

    // The words of a line that could be names, as the tabs' results show them: filler words left out,
    // folded as names are matched (l and i alike)
    template<> template<>
    void floatergreetings_object::test<3>()
    {
        ensure_equals("names only", CVFloaterGreetings::nameWords("Hi and welcome Wren and Pebble!"), std::string("wren, pebbie"));
        ensure_equals("lookalike letters folded", CVFloaterGreetings::nameWords("welcome ᴘᴇʙʙʟᴇ"), std::string("pebbie"));
        ensure_equals("no names", CVFloaterGreetings::nameWords("Welcome back everyone"), std::string());
    }
}
