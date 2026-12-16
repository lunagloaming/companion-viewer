/**
 * @file cvradartipline.h
 * @brief How a tip jar's line is read as a tip, and a line we say as thanks.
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

#ifndef CV_RADARTIPLINE_H
#define CV_RADARTIPLINE_H

#include "cvchatnames.h"
#include "cvchatpatterns.h"
#include "lluuid.h"

#include <string>
#include <vector>

// The reading of tips and thanks, apart from the viewer so it can be tested: cvradartips.cpp gives it the
// patterns, the line and the people nearby, and acts on what it says.
namespace CVRadarTipLine
{
    // Whether a tip jar's chat or IM is a tip: one of the tip patterns matches it. tipper is then the
    // pattern's first capture group (or the whole match), trimmed: the tipper's name written out in full.
    bool readTip(const std::string& line, const CVChatPatterns::Compiled& tip, std::string& tipper);

    // The avatar a tipper's name links to ("secondlife:///app/agent/<id>/about", which chat shows as the
    // name), or null when it is plain text
    LLUUID linkedAvatar(const std::string& tipper);

    // Whether a name written out in full is one of the forms of a person's name (display name, username,
    // "First Last", "Display (user.name)"): the same words, folded as chat words are. A last name Resident
    // is left out on both sides, so "Wren Resident" is the user wren.
    bool isNamed(const std::string& written, const std::vector<std::string>& forms);

    // Whether a line we say is a thanks: one of the thanks patterns matches it. rest is then the line with
    // the matches blanked, where the names are looked for.
    bool readThanks(const std::string& line, const CVChatPatterns::Compiled& thanks, std::string& rest);

    // Whom a thanks names, among the tippers waiting for it (the people given to CVChatNames::matchWords):
    // each word that fits exactly one of them, each person once, in the order of the line
    std::vector<size_t> thanked(const std::vector<CVChatNames::WordMatch>& words);
}

#endif // CV_RADARTIPLINE_H
