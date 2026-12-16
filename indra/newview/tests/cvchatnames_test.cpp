/**
 * @file cvchatnames_test.cpp
 * @brief Tests for matching names said in chat with avatar names (cvchatnames.h).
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

#include "../cvchatnames.h"

#include <algorithm>

// All names here are invented.
namespace
{
    // A plain word folded as a word said in chat would be
    LLWString folded(const std::string& word)
    {
        const std::vector<LLWString> words = CVChatNames::chatWords(word);
        return words.empty() ? LLWString() : words.front();
    }

    bool has_key(const std::vector<LLWString>& keys, const std::string& word)
    {
        return std::find(keys.begin(), keys.end(), folded(word)) != keys.end();
    }

    std::string joined(const std::vector<LLWString>& words)
    {
        std::string text;
        for (const LLWString& word : words)
        {
            text += (text.empty() ? "" : " ") + wstring_to_utf8str(word);
        }
        return text;
    }
}

namespace tut
{
    struct greetingnames_data
    {
    };
    typedef test_group<greetingnames_data> greetingnames_group;
    typedef greetingnames_group::object greetingnames_object;
    tut::greetingnames_group greetingnames_testgroup("CVChatNames");

    // Words of chat: case, punctuation, apostrophes, digits
    template<> template<>
    void greetingnames_object::test<1>()
    {
        ensure_equals("words, lowercase, punctuation dropped", joined(CVChatNames::chatWords("Welcome, Quorra!")),
                      joined(CVChatNames::chatWords("welcome quorra")));
        ensure_equals("an apostrophe joins", joined(CVChatNames::chatWords("D'Ambrin")), joined(CVChatNames::chatWords("dambrin")));
        ensure_equals("digits separate", CVChatNames::chatWords("Kea77").size(), (size_t)1);
        ensure("l and i are the same letter", folded("Lulla") == folded("Iuiia"));
    }

    // Lookalike letters fold to the letters they imitate
    template<> template<>
    void greetingnames_object::test<2>()
    {
        ensure("small capitals", has_key(CVChatNames::nameKeys("ᴘᴇʙʙʟᴇ", "pebble.resident"), "pebble"));
        ensure("Greek capitals look like Latin capitals", has_key(CVChatNames::nameKeys("ΤΗΙΚΑ", "x1"), "thika"));
        ensure("Greek capital mu and nu", has_key(CVChatNames::nameKeys("ΝΙΜΑ", "x1"), "nima"));
        ensure("Greek capital upsilon", has_key(CVChatNames::nameKeys("ΥΑΚΙ", "x1"), "yaki"));
        ensure("Greek lowercase by shape", has_key(CVChatNames::nameKeys("Nεℓℓιε", "x1"), "nellie"));
        ensure("Cyrillic и reads as n", has_key(CVChatNames::nameKeys("Nαиcу", "x1"), "nancy"));
        ensure("Cyrillic capital У is Y", has_key(CVChatNames::nameKeys("УАRA", "x1"), "yara"));
        ensure("mathematical script", has_key(CVChatNames::nameKeys("𝓚𝓮𝓪", "x1"), "kea"));
        ensure("fullwidth", has_key(CVChatNames::nameKeys("Ｋｅａ", "x1"), "kea"));
        ensure("circled", has_key(CVChatNames::nameKeys("ⓚⓔⓐ", "x1"), "kea"));
        ensure("negative squared", has_key(CVChatNames::nameKeys("🅺🅴🅰", "x1"), "kea"));
        ensure("regional indicators", has_key(CVChatNames::nameKeys("🇰🇪🇦", "x1"), "kea"));
        ensure("accents dropped", has_key(CVChatNames::nameKeys("Ilvë", "x1"), "ilve"));
        ensure("CJK decoration letters", has_key(CVChatNames::nameKeys("乃乇长", "x1"), "bek"));
        ensure("Thai fancy alphabet", has_key(CVChatNames::nameKeys("๏๓๒ย", "x1"), "ombu"));
        ensure("decoration around a name", has_key(CVChatNames::nameKeys("亗Wren亗", "x1"), "wren"));
        ensure("leet digits in names", has_key(CVChatNames::nameKeys("Qu1ll", "x1"), "quill"));
    }

    // Name keys: digits, CamelCase, single letters, usernames, Resident
    template<> template<>
    void greetingnames_object::test<3>()
    {
        const std::vector<LLWString> keys = CVChatNames::nameKeys("OrielVantwick", "oriel.vantwick");
        ensure("whole display name", has_key(keys, "orielvantwick"));
        ensure("CamelCase first part", has_key(keys, "oriel"));
        ensure("CamelCase second part", has_key(keys, "vantwick"));
        ensure("digits as separators", has_key(CVChatNames::nameKeys("Kea77", "x1"), "kea"));
        ensure("single letters joined", has_key(CVChatNames::nameKeys("K T", "x1"), "kt"));
        ensure("username words", has_key(CVChatNames::nameKeys("Somebody", "wren.ashdown"), "ashdown"));
        ensure("Resident is never a name", !has_key(CVChatNames::nameKeys("Wren", "wren.resident"), "resident"));

        std::vector<LLWString> sorted = keys;
        std::sort(sorted.begin(), sorted.end());
        ensure("keys sorted and unique", sorted == keys && std::adjacent_find(keys.begin(), keys.end()) == keys.end());
    }

    // Filler words are never taken for names
    template<> template<>
    void greetingnames_object::test<5>()
    {
        for (const char* word : { "welcome", "everyone", "back", "to", "the", "hun", "Hi" })
        {
            ensure(std::string("filler: ") + word, CVChatNames::isFillerWord(folded(word)));
        }
        for (const char* word : { "quorra", "thistle", "vantwick" })
        {
            ensure(std::string("not filler: ") + word, !CVChatNames::isFillerWord(folded(word)));
        }
    }

    // Matching the words of a line to people: whole keys before starts, fillers and skipped words left out
    template<> template<>
    void greetingnames_object::test<6>()
    {
        const std::vector<std::vector<LLWString>> people = { CVChatNames::nameKeys("Nek", "x1"),
                                                             CVChatNames::nameKeys("Nekira", "x2"),
                                                             CVChatNames::nameKeys("ᴘᴇʙʙʟᴇ", "x3"),
                                                             CVChatNames::nameKeys("BluebellBay", "x4") };
        const auto matches = CVChatNames::matchWords(CVChatNames::chatWords("Welcome Nek, Peb and Xoqen to Bluebell"), people,
                                                     CVChatNames::chatWords("Bluebell Bay"));
        ensure_equals("fillers and place words left out", matches.size(), (size_t)3);
        ensure("a whole word wins over a start", matches[0].mWhole && matches[0].mPeople.size() == 1 && matches[0].mPeople[0].first == 0);
        ensure("the start of a lookalike name", !matches[1].mWhole && matches[1].mPeople.size() == 1 && matches[1].mPeople[0].first == 2
               && matches[1].mPeople[0].second == folded("pebble"));
        ensure("a word that names no one is kept", matches[2].mPeople.empty());
        ensure("a start needs three letters", CVChatNames::matchWords(CVChatNames::chatWords("Ma"), people).front().mPeople.empty());
    }
}
