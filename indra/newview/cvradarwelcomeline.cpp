/**
 * @file cvradarwelcomeline.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvradarwelcomeline.h"

#include <algorithm>
#include <unordered_set>

bool CVRadarWelcomeLine::read(const std::string& line, const CVChatPatterns::Compiled& welcome,
                              const CVChatPatterns::Compiled& not_welcome, std::string& rest)
{
    const std::string kept = CVChatPatterns::blank(line, CVChatPatterns::findAll(not_welcome, line));
    const std::vector<CVChatPatterns::Span> spans = CVChatPatterns::findAll(welcome, kept);
    if (spans.empty())
    {
        return false;
    }
    rest = CVChatPatterns::blank(kept, spans);
    return true;
}

CVRadarWelcomeLine::Result CVRadarWelcomeLine::settle(const std::vector<CVChatNames::WordMatch>& words,
                                                      const std::function<bool(size_t)>& is_ticked)
{
    Result result;
    std::unordered_set<size_t> ticked_now;
    auto ticked = [&](size_t person) { return ticked_now.contains(person) || is_ticked(person); };

    std::vector<size_t> pending(words.size());
    for (size_t i = 0; i < words.size(); ++i)
    {
        pending[i] = i;
    }

    for (bool progress = true; progress; )
    {
        progress = false;
        for (auto it = pending.begin(); it != pending.end(); )
        {
            const auto& people = words[*it].mPeople;
            const bool fits_someone_ticked_now = std::any_of(people.begin(), people.end(),
                [&](const auto& match) { return ticked_now.contains(match.first); });
            if (fits_someone_ticked_now)
            {
                it = pending.erase(it);
                continue;
            }
            if (people.size() != 1)
            {
                ++it;
                continue;
            }
            const size_t person = people.front().first;
            result.mTicks.push_back({ person, *it, is_ticked(person), {} });
            ticked_now.insert(person);
            it = pending.erase(it);
            progress = true;
        }
        if (progress)
        {
            continue;
        }

        // Nothing more settles by name alone: let one word that fits several people tick those of them not
        // ticked yet, then try the rest again.
        for (auto it = pending.begin(); it != pending.end(); ++it)
        {
            const auto& people = words[*it].mPeople;
            std::vector<size_t> unticked;
            for (const auto& match : people)
            {
                if (!ticked(match.first))
                {
                    unticked.push_back(match.first);
                }
            }
            if (people.size() < 2 || unticked.empty())
            {
                continue;
            }
            const std::string why = llformat("; %d of the %d it fits not greeted yet", (S32)unticked.size(), (S32)people.size());
            for (size_t person : unticked)
            {
                result.mTicks.push_back({ person, *it, false, why });
                ticked_now.insert(person);
            }
            pending.erase(it);
            progress = true;
            break;
        }
    }
    result.mUnsettled = std::move(pending);
    return result;
}
