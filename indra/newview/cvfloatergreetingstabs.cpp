/**
 * @file cvfloatergreetingstabs.cpp
 * @brief The Greetings floater's tabs and the lines of its lists, apart from its window so they can be tested.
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

#include "llviewerprecompiledheaders.h"

#include "cvfloatergreetings.h"

#include "cvchatnames.h"

#include <algorithm>

namespace
{
    // A function-local static: features add their tabs from static initialisers in their own files
    std::vector<CVGreetingsTab>& registered()
    {
        static std::vector<CVGreetingsTab> tabs;
        return tabs;
    }
}

void CVFloaterGreetings::addTab(CVGreetingsTab tab)
{
    auto& tabs = registered();
    tabs.push_back(std::move(tab));
    std::stable_sort(tabs.begin(), tabs.end(), [](const CVGreetingsTab& a, const CVGreetingsTab& b) { return a.mOrder < b.mOrder; });
}

const std::vector<CVGreetingsTab>& CVFloaterGreetings::tabs()
{
    return registered();
}

std::string CVFloaterGreetings::nameWords(const std::string& text)
{
    std::string names;
    for (const LLWString& word : CVChatNames::chatWords(text))
    {
        if (!CVChatNames::isFillerWord(word))
        {
            names += (names.empty() ? "" : ", ") + wstring_to_utf8str(word);
        }
    }
    return names;
}

std::vector<std::string> CVFloaterGreetings::splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    std::string line;
    for (char c : text)
    {
        if (c == '\n')
        {
            if (!line.empty())
            {
                lines.push_back(line);
            }
            line.clear();
        }
        else if (c != '\r')
        {
            line += c;
        }
    }
    if (!line.empty())
    {
        lines.push_back(line);
    }
    return lines;
}

std::string CVFloaterGreetings::joinLines(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        if (!text.empty())
        {
            text += '\n';
        }
        text += line;
    }
    return text;
}
