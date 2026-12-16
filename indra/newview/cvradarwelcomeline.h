/**
 * @file cvradarwelcomeline.h
 * @brief How a line we say is read as a welcome, and whom it ticks.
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

#ifndef CV_RADARWELCOMELINE_H
#define CV_RADARWELCOMELINE_H

#include "cvchatnames.h"
#include "cvchatpatterns.h"

#include <functional>
#include <string>
#include <vector>

// The reading of a welcome, apart from the viewer so it can be tested: cvradarwelcome.cpp gives it the
// patterns, the line and the people nearby, and acts on what it says.
namespace CVRadarWelcomeLine
{
    // Whether a line is a welcome: one of the welcome patterns matches it once the parts the not-welcome
    // patterns match ("you're welcome") are left out. rest is then the line with both blanked, where the
    // names are looked for.
    bool read(const std::string& line, const CVChatPatterns::Compiled& welcome, const CVChatPatterns::Compiled& not_welcome,
              std::string& rest);

    struct Tick
    {
        size_t      mPerson;            // index into the people given to CVChatNames::matchWords
        size_t      mWord;              // index into its words
        bool        mAlreadyTicked;     // welcomed again
        std::string mWhy;               // for the log, when the word fitted several people
    };
    struct Result
    {
        std::vector<Tick>   mTicks;
        std::vector<size_t> mUnsettled;     // words that named no one, or only people already ticked
    };

    // Whom the words of a welcome tick. A word that names one person ticks them. A word that fits someone
    // another word of the line ticked is taken as more of that person's name: "Wren Ashdown", or "Pebble,
    // another Ashdown", where Ashdown must not tick the other Ashdown nearby; this is repeated until nothing
    // more settles, so the order of the words doesn't matter. A word that still fits several people then
    // ticks those of them not ticked yet: "Welcome Thistle" with one Thistle ticked ticks the other, with
    // two still waiting ticks both, and with both ticked ticks no one. is_ticked: ticked before this line.
    Result settle(const std::vector<CVChatNames::WordMatch>& words, const std::function<bool(size_t person)>& is_ticked);
}

#endif // CV_RADARWELCOMELINE_H
