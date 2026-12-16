/**
 * @file cvchatpatterns_test.cpp
 * @brief Tests for the pattern lists our chat features read (cvchatpatterns.h).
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

#include "../cvchatpatterns.h"
#include "llcontrol.h"

// The per-account settings the patterns are kept in; the viewer's own group in the viewer
LLControlGroup gSavedPerAccountSettings("PerAccount");

namespace
{
    const char* const SETTING = "CVTestPatterns";

    std::vector<std::pair<size_t, size_t>> spans(const std::vector<std::string>& patterns, const std::string& text)
    {
        return CVChatPatterns::findAll(CVChatPatterns::compile(patterns), text);
    }
}

namespace tut
{
    struct chatpatterns_data
    {
    };
    typedef test_group<chatpatterns_data> chatpatterns_group;
    typedef chatpatterns_group::object chatpatterns_object;
    tut::chatpatterns_group chatpatterns_testgroup("CVChatPatterns");

    // Compiling: invalid patterns are reported and left out, empty lines skipped
    template<> template<>
    void chatpatterns_object::test<1>()
    {
        const CVChatPatterns::Compiled compiled = CVChatPatterns::compile({ "\\bwelcome\\b", "", "(unclosed", "thanks" });
        ensure_equals("valid patterns kept", compiled.mRegexes.size(), (size_t)2);
        ensure_equals("one error", compiled.mErrors.size(), (size_t)1);
        ensure("the error names the pattern", compiled.mErrors.front().starts_with("(unclosed: "));
    }

    // Finding: every match of every pattern, case ignored, in byte offsets
    template<> template<>
    void chatpatterns_object::test<2>()
    {
        const auto found = spans({ "\\bwelcome\\b", "\\bhi\\b" }, "Hi Quorra, WELCOME and welcome");
        ensure_equals("three matches", found.size(), (size_t)3);
        ensure("case ignored", found[0] == std::make_pair((size_t)11, (size_t)18));
        ensure("second match of one pattern", found[1] == std::make_pair((size_t)23, (size_t)30));
        ensure("the other pattern", found[2] == std::make_pair((size_t)0, (size_t)2));
        ensure("no match", spans({ "\\bwelcome\\b" }, "welcomes").empty());
        ensure("offsets are bytes", spans({ "x" }, "\xC3\xA9x") == std::vector<std::pair<size_t, size_t>>{ { 2, 3 } });
    }

    // The first match and its capture: the first group if there is one, else the whole match
    template<> template<>
    void chatpatterns_object::test<3>()
    {
        const CVChatPatterns::Compiled compiled = CVChatPatterns::compile({ "^(.+?) tipped\\b", "\\bdonation\\b" });
        std::string capture, pattern;
        ensure("found", CVChatPatterns::findFirst(compiled, "Oriel Vantwick tipped L$50", &capture, &pattern));
        ensure_equals("first group", capture, std::string("Oriel Vantwick"));
        ensure_equals("which pattern", pattern, std::string("^(.+?) tipped\\b"));
        ensure("no group: whole match", CVChatPatterns::findFirst(compiled, "a Donation, thanks", &capture) && capture == "Donation");
        ensure("nothing", !CVChatPatterns::findFirst(compiled, "hello", &capture));
    }

    // Blanking: the parts become spaces, the length stays, spans past the end are cut
    template<> template<>
    void chatpatterns_object::test<4>()
    {
        ensure_equals(CVChatPatterns::blank("you're welcome Quorra", { { 0, 14 } }), std::string("               Quorra"));
        ensure_equals(CVChatPatterns::blank("abc", { { 1, 10 } }), std::string("a  "));
        ensure_equals(CVChatPatterns::blank("abc", {}), std::string("abc"));
    }

    // The setting: read, written, and compiled again only once it changes; a missing setting is no patterns
    template<> template<>
    void chatpatterns_object::test<5>()
    {
        ensure("missing setting", CVChatPatterns::getPatterns(SETTING).empty() && CVChatPatterns::get(SETTING).mRegexes.empty());
        CVChatPatterns::setPatterns(SETTING, { "a" });
        ensure("not set while missing", CVChatPatterns::getPatterns(SETTING).empty());

        gSavedPerAccountSettings.declareLLSD(SETTING, LLSD::emptyArray(), "test", LLControlVariable::PERSIST_NO);
        CVChatPatterns::setPatterns(SETTING, { "\\bwelcome\\b", "(bad" });
        ensure("read back", CVChatPatterns::getPatterns(SETTING) == std::vector<std::string>{ "\\bwelcome\\b", "(bad" });
        const CVChatPatterns::Compiled* first = &CVChatPatterns::get(SETTING);
        ensure("compiled", first->mRegexes.size() == 1 && first->mErrors.size() == 1);
        CVChatPatterns::setPatterns(SETTING, { "\\bhello\\b", "\\bhi\\b" });
        ensure_equals("compiled again after a change", CVChatPatterns::get(SETTING).mRegexes.size(), (size_t)2);
    }
}
