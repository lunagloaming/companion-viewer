/**
 * @file cvradartipline.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvradartipline.h"

#include <boost/regex.hpp>

#include <unordered_set>

namespace
{
    // The words of a name, without a last name Resident
    std::vector<LLWString> nameWords(const std::string& name)
    {
        static const LLWString resident = utf8str_to_wstring("resident");
        std::vector<LLWString> words = CVChatNames::chatWords(name);
        if (words.size() > 1 && words.back() == resident)
        {
            words.pop_back();
        }
        return words;
    }
}

bool CVRadarTipLine::readTip(const std::string& line, const CVChatPatterns::Compiled& tip, std::string& tipper)
{
    std::string found;
    if (!CVChatPatterns::findFirst(tip, line, &found))
    {
        return false;
    }
    LLStringUtil::trim(found);
    tipper = found;
    return true;
}

LLUUID CVRadarTipLine::linkedAvatar(const std::string& tipper)
{
    static const boost::regex agent_link("secondlife:///app/agent/([0-9a-fA-F-]{36})/", boost::regex::perl);
    boost::smatch link;
    if (!boost::regex_search(tipper, link, agent_link))
    {
        return LLUUID::null;
    }
    return LLUUID(link[1].str());
}

bool CVRadarTipLine::isNamed(const std::string& written, const std::vector<std::string>& forms)
{
    const std::vector<LLWString> wanted = nameWords(written);
    if (wanted.empty())
    {
        return false;
    }
    for (const std::string& form : forms)
    {
        if (nameWords(form) == wanted)
        {
            return true;
        }
    }
    return false;
}

bool CVRadarTipLine::readThanks(const std::string& line, const CVChatPatterns::Compiled& thanks, std::string& rest)
{
    const std::vector<CVChatPatterns::Span> spans = CVChatPatterns::findAll(thanks, line);
    if (spans.empty())
    {
        return false;
    }
    rest = CVChatPatterns::blank(line, spans);
    return true;
}

std::vector<size_t> CVRadarTipLine::thanked(const std::vector<CVChatNames::WordMatch>& words)
{
    std::vector<size_t> people;
    std::unordered_set<size_t> seen;
    for (const CVChatNames::WordMatch& word : words)
    {
        if (word.mPeople.size() == 1 && seen.insert(word.mPeople.front().first).second)
        {
            people.push_back(word.mPeople.front().first);
        }
    }
    return people;
}
