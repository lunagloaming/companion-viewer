/**
 * @file cvradartipline_test.cpp
 * @brief Tests for reading tips and thanks (cvradartipline.h).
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

#include "../cvradartipline.h"
#include "llcontrol.h"

#include <vector>

// cvchatpatterns.cpp reads its settings from here; these tests give it compiled patterns instead
LLControlGroup gSavedPerAccountSettings("PerAccount");

// All names here are invented.
namespace
{
    const char* const LINKED_ID = "0b6a7c1e-3d52-4f88-9a21-5e0c7d4b2f19";

    // Some of the default tip patterns (settings_per_account.xml)
    const CVChatPatterns::Compiled& tipPatterns()
    {
        static const CVChatPatterns::Compiled compiled = CVChatPatterns::compile({
            "^You received a L\\$ ?\\d+ tip from (.+?)\\s*\\.?$",
            "^(.+?) has just (tipped|donated)\\b",
            "\\bthank you,? (.+?),? for (the|your) (L\\$ ?\\d+ )?(tip|donation)\\b",
            "\\btip of L\\$ ?\\d+ from (.+?)[.!]*$" });
        return compiled;
    }

    const CVChatPatterns::Compiled& thanksPatterns()
    {
        static const CVChatPatterns::Compiled compiled = CVChatPatterns::compile({ "\\bthanks\\b", "\\bthank +you\\b", "\\bty\\b" });
        return compiled;
    }

    // Tippers waiting for thanks, by index: two Ashdowns and a Thistle
    const std::vector<std::vector<LLWString>> WAITING = { CVChatNames::nameKeys("Wren Ashdown", "wren.ashdown"),
                                                          CVChatNames::nameKeys("Pebble Ashdown", "pebble.ashdown"),
                                                          CVChatNames::nameKeys("Thistle", "thistle.vell") };

    // Whom a line we say thanks; none if it isn't a thanks
    std::vector<size_t> thanked(const std::string& line)
    {
        std::string rest;
        if (!CVRadarTipLine::readThanks(line, thanksPatterns(), rest))
        {
            return {};
        }
        return CVRadarTipLine::thanked(CVChatNames::matchWords(CVChatNames::chatWords(rest), WAITING));
    }

    std::string tipper(const std::string& line)
    {
        std::string name;
        return CVRadarTipLine::readTip(line, tipPatterns(), name) ? name : std::string("(not a tip)");
    }
}

namespace tut
{
    struct tipline_data
    {
    };
    typedef test_group<tipline_data> tipline_group;
    typedef tipline_group::object tipline_object;
    tut::tipline_group tipline_testgroup("CVRadarTipLine");

    // Reading a tip jar's line: the tipper's name is the first capture group, trimmed
    template<> template<>
    void tipline_object::test<1>()
    {
        ensure_equals("Second Life's own notice", tipper("You received a L$ 100 tip from Wren Ashdown ."), std::string("Wren Ashdown"));
        ensure_equals("a tip jar's chat", tipper("Pebble Ashdown has just tipped L$50. Thank you!"), std::string("Pebble Ashdown"));
        ensure_equals("a thanks from the jar", tipper("Thank you, Thistle, for the L$25 tip!"), std::string("Thistle"));
        ensure_equals("case is ignored", tipper("YOU RECEIVED A L$5 TIP FROM wren.ashdown"), std::string("wren.ashdown"));
        ensure_equals("not a tip", tipper("Pebble Ashdown is dancing"), std::string("(not a tip)"));
    }

    // A tipper's name may be an agent link
    template<> template<>
    void tipline_object::test<2>()
    {
        const std::string link = std::string("secondlife:///app/agent/") + LINKED_ID + "/about";
        ensure_equals("read from the line", tipper("Tip of L$10 from " + link + "!"), link);
        ensure_equals("the linked avatar", CVRadarTipLine::linkedAvatar(link), LLUUID(LINKED_ID));
        ensure("plain text links no one", CVRadarTipLine::linkedAvatar("Wren Ashdown").isNull());
    }

    // A name written out in full is one of a person's names: the same words, folded
    template<> template<>
    void tipline_object::test<3>()
    {
        const std::vector<std::string> wren = { "Wren", "wren.ashdown", "wren ashdown", "Wren (wren.ashdown)" };
        ensure("First Last", CVRadarTipLine::isNamed("Wren Ashdown", wren));
        ensure("the user name", CVRadarTipLine::isNamed("wren.ashdown", wren));
        ensure("the display name", CVRadarTipLine::isNamed("Wren", wren));
        ensure("the complete name", CVRadarTipLine::isNamed("Wren (wren.ashdown)", wren));
        ensure("lookalike letters", CVRadarTipLine::isNamed("ᴡʀᴇɴ Ashdown", wren));
        ensure("part of a name is not", !CVRadarTipLine::isNamed("Ashdown", wren));
        ensure("someone else is not", !CVRadarTipLine::isNamed("Pebble Ashdown", wren));
        ensure("nothing is no one", !CVRadarTipLine::isNamed("", wren));

        const std::vector<std::string> pebble = { "Pebble", "pebble", "pebble resident", "Pebble (pebble)" };
        ensure("Resident left out of the tip", CVRadarTipLine::isNamed("Pebble Resident", pebble));
        ensure("and of the name", CVRadarTipLine::isNamed("pebble", pebble));
    }

    // A thanks thanks each tipper waiting for it whom a word names alone
    template<> template<>
    void tipline_object::test<4>()
    {
        ensure("a first name", thanked("thanks Wren!") == std::vector<size_t>{ 0 });
        ensure("two people, in order", thanked("Thank you Thistle and Peb") == std::vector<size_t>{ 2, 1 });
        ensure("each once", thanked("ty Wren, Wren!") == std::vector<size_t>{ 0 });
        ensure("a name two tippers share is no one's", thanked("thanks Ashdown").empty());
        ensure("but more of a name settles it", thanked("thanks Wren Ashdown") == std::vector<size_t>{ 0 });
        ensure("not a thanks", thanked("hello Wren").empty());
        ensure("ty is a word, not a start", thanked("typing, Wren").empty());
    }
}
