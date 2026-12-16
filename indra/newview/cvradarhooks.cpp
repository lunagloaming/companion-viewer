/**
 * @file cvradarhooks.cpp
 * @brief The places our nearby people features hook into Firestorm's radar.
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

#include "cvradarhooks.h"

#include "fsradar.h"
#include "llcallbacklist.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"

#include <vector>

namespace
{
    struct Column
    {
        std::string mName;
        U32 mBit;
        std::function<void(const LLUUID&, LLSD&)> mCells;
    };

    // Function-local statics: features register from static initialisers in other files.
    struct Registry
    {
        std::vector<std::function<void(time_t)>> mUpdateStarted;
        std::vector<std::function<void(const LLUUID&, F32, F32, time_t, time_t&)>> mAvatarSeen;
        std::vector<std::function<void(time_t)>> mUpdateEnded;
        std::multimap<S32, std::function<bool(const LLUUID&, LLColor4&)>> mNameColours;
        std::vector<std::function<S32(const LLUUID&)>> mListGroups;
        std::vector<Column> mColumns;
        std::vector<std::function<void(const LLUUID&, LLScrollListItem*, LLScrollListCtrl*)>> mRowAdded;
        std::vector<CVRadarHooks::MenuCallback> mMenus;
        std::vector<std::function<void(const LLChat&, std::string_view)>> mNearbyChat;
        std::vector<std::function<void(std::string_view, std::string_view)>> mObjectIM;
        bool mRefreshQueued = false;
    };

    Registry& registry()
    {
        static Registry sRegistry;
        return sRegistry;
    }

    S32 listGroup(const LLUUID& id)
    {
        S32 group = CVRadarHooks::LIST_GROUP_NORMAL;
        for (const auto& callback : registry().mListGroups)
        {
            group = llmin(group, callback(id));
        }
        return group;
    }
}

// FSRadar's friend: it may call FSRadar::updateRadarList
class CVRadarRefresh
{
public:
    static void refresh()
    {
        if (FSRadar::instanceExists())
        {
            FSRadar::getInstance()->updateRadarList();
        }
    }
};

void CVRadarHooks::onUpdateStarted(std::function<void(time_t)> callback) { registry().mUpdateStarted.push_back(std::move(callback)); }
void CVRadarHooks::onAvatarSeen(std::function<void(const LLUUID&, F32, F32, time_t, time_t&)> callback) { registry().mAvatarSeen.push_back(std::move(callback)); }
void CVRadarHooks::onUpdateEnded(std::function<void(time_t)> callback) { registry().mUpdateEnded.push_back(std::move(callback)); }
void CVRadarHooks::addNameColour(S32 priority, std::function<bool(const LLUUID&, LLColor4&)> callback) { registry().mNameColours.emplace(priority, std::move(callback)); }
void CVRadarHooks::addListGroup(std::function<S32(const LLUUID&)> callback) { registry().mListGroups.push_back(std::move(callback)); }
void CVRadarHooks::addColumn(const std::string& name, U32 bit, std::function<void(const LLUUID&, LLSD&)> cells) { registry().mColumns.push_back({ name, bit, std::move(cells) }); }
void CVRadarHooks::onRowAdded(std::function<void(const LLUUID&, LLScrollListItem*, LLScrollListCtrl*)> callback) { registry().mRowAdded.push_back(std::move(callback)); }
void CVRadarHooks::onMenu(MenuCallback callback) { registry().mMenus.push_back(std::move(callback)); }
void CVRadarHooks::onNearbyChat(std::function<void(const LLChat&, std::string_view)> callback) { registry().mNearbyChat.push_back(std::move(callback)); }
void CVRadarHooks::onObjectIM(std::function<void(std::string_view, std::string_view)> callback) { registry().mObjectIM.push_back(std::move(callback)); }

void CVRadarHooks::refreshSoon()
{
    if (registry().mRefreshQueued)
    {
        return;
    }
    registry().mRefreshQueued = true;
    doOnIdleOneTime([]()
    {
        registry().mRefreshQueued = false;
        CVRadarRefresh::refresh();
    });
}

void CVRadarHooks::updateStarted(time_t now)
{
    for (const auto& callback : registry().mUpdateStarted)
    {
        callback(now);
    }
}

void CVRadarHooks::avatarSeen(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen)
{
    for (const auto& callback : registry().mAvatarSeen)
    {
        callback(id, range, chat_range, now, first_seen);
    }
}

void CVRadarHooks::updateEnded(time_t now)
{
    for (const auto& callback : registry().mUpdateEnded)
    {
        callback(now);
    }
}

void CVRadarHooks::nameColour(const LLUUID& id, LLColor4& colour)
{
    for (const auto& [priority, callback] : registry().mNameColours)
    {
        if (callback(id, colour))
        {
            return;
        }
    }
}

void CVRadarHooks::addColumnBits(std::map<std::string, U32>& bits)
{
    for (const Column& column : registry().mColumns)
    {
        bits[column.mName] = column.mBit;
    }
}

void CVRadarHooks::setUpList(LLScrollListCtrl* list)
{
    if (registry().mListGroups.empty())
    {
        return;
    }
    // Groups first, whatever the column and in either direction; within a group, the column as Linden Lab's
    // own sort compares it.
    list->setSortCallback([list](S32 column, const LLScrollListItem* item1, const LLScrollListItem* item2) -> S32
    {
        const S32 group1 = listGroup(item1->getUUID());
        const S32 group2 = listGroup(item2->getUUID());
        if (group1 != group2)
        {
            // The list multiplies the result by -1 for a descending sort.
            return list->getSortAscending() ? group1 - group2 : group2 - group1;
        }
        return LLStringUtil::compareDict(item1->getColumn(column)->getValue().asString(), item2->getColumn(column)->getValue().asString());
    });
}

void CVRadarHooks::addCells(const LLUUID& id, LLSD& columns)
{
    for (const Column& column : registry().mColumns)
    {
        column.mCells(id, columns);
    }
}

void CVRadarHooks::rowAdded(const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list)
{
    for (const auto& callback : registry().mRowAdded)
    {
        callback(id, row, list);
    }
}

void CVRadarHooks::setUpMenu(const LLUUID& id, LLUICtrl::CommitCallbackRegistry::ScopedRegistrar& commit,
                             LLUICtrl::EnableCallbackRegistry::ScopedRegistrar& enable)
{
    for (const auto& callback : registry().mMenus)
    {
        callback(id, commit, enable);
    }
}

void CVRadarHooks::nearbyChat(const LLChat& chat, std::string_view text)
{
    for (const auto& callback : registry().mNearbyChat)
    {
        callback(chat, text);
    }
}

void CVRadarHooks::objectIM(std::string_view text, std::string_view object_name)
{
    for (const auto& callback : registry().mObjectIM)
    {
        callback(text, object_name);
    }
}
