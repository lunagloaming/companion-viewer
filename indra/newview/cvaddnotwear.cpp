/**
 * @file cvaddnotwear.cpp
 * @brief Add, not Wear: where both are offered, only Add (put on beside what is worn) is shown.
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

#include "cvaddnotwear.h"

#include "llviewercontrol.h"

#include <algorithm>

namespace
{
    bool has(const CVAddNotWear::entries_t& entries, const std::string& name)
    {
        return std::find(entries.begin(), entries.end(), name) != entries.end();
    }
}

bool CVAddNotWear::hideWear()
{
    static LLCachedControl<bool> show_wear(gSavedSettings, "CVShowWearWhereAddExists", false);
    return !show_wear;
}

CVAddNotWear::entries_t CVAddNotWear::itemEntries(const entries_t& entries, bool hide_wear)
{
    entries_t result = entries;
    if (hide_wear && has(result, "Wearable Add"))
    {
        result.erase(std::remove(result.begin(), result.end(), "Wearable And Object Wear"), result.end());
    }
    return result;
}

void CVAddNotWear::folderEntries(entries_t& items, bool is_outfit, bool hide_wear)
{
    if (!hide_wear || is_outfit || !has(items, "Add To Outfit"))
    {
        return;
    }
    items.erase(std::remove_if(items.begin(), items.end(),
                               [](const std::string& item) { return item == "Replace Outfit" || item == "Wear Items"; }),
                items.end());
}
