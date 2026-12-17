/**
 * @file cvradarlist.cpp
 * @brief The hooks that reach into Firestorm's nearby people list: rebuilding, sorting, checkbox cells.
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

#include "llviewerprecompiledheaders.h"

#include "cvradarhooks.h"

#include "fsradar.h"
#include "llcallbacklist.h"
#include "llcheckboxctrl.h"
#include "llscrolllistcell.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"

namespace
{
    bool sRefreshQueued = false;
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

void CVRadarHooks::refreshSoon()
{
    if (sRefreshQueued)
    {
        return;
    }
    sRefreshQueued = true;
    doOnIdleOneTime([]()
    {
        sRefreshQueued = false;
        CVRadarRefresh::refresh();
    });
}

void CVRadarHooks::setUpList(LLScrollListCtrl* list)
{
    if (!hasHighlights())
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

void CVRadarHooks::addCheckboxColumn(const std::string& name, U32 bit, std::function<bool(const LLUUID&)> ticked,
                                     std::function<void(const LLUUID&, bool)> clicked)
{
    addColumn(name, bit, [name, ticked](const LLUUID& id, LLSD& columns)
    {
        LLSD cell;
        cell["column"] = name;
        cell["type"] = "checkbox";
        cell["value"] = ticked(id);
        columns.append(cell);
    });
    // The list is rebuilt on every radar update, so each click goes straight to clicked, which keeps the ticks.
    onRowAdded([name, clicked](const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list)
    {
        const LLScrollListColumn* column = list->getColumn(name);
        if (!column)
        {
            return;
        }
        if (auto cell = dynamic_cast<LLScrollListCheck*>(row->getColumn(column->mIndex)))
        {
            cell->getCheckBox()->setCommitCallback([id, clicked](LLUICtrl* ctrl, const LLSD&)
            {
                clicked(id, ctrl->getValue().asBoolean());
            });
        }
    });
}
