/**
 * @file cvradarchecks.cpp
 * @brief The Greeted checkbox column on the nearby people list: a personal checklist.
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

#include "cvradarchecks.h"

#include "cvradarhooks.h"
#include "cvradarlog.h"
#include "llcheckboxctrl.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llscrolllistcell.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "llviewercontrol.h"

#include <unordered_set>
#include <vector>

namespace
{
    // The column's bit in FSRadarColumnConfig (Firestorm's own columns use 1 to 512)
    constexpr U32 COLUMN_BIT = 1024;
    const char* const COLUMN_NAME = "greeted";
    const char* const STATE_FILE = "radar_ticks.xml";

    // The saved ticks are written when they change, and at least this often while there are any, so the
    // file's time says when the viewer closed.
    constexpr F64 SAVE_SECONDS = 60.0;

    std::unordered_set<LLUUID> sTicked;
    // A function-local static: other features register from static initialisers in their own files
    std::vector<std::function<void(const LLUUID&, bool)>>& byHand()
    {
        static std::vector<std::function<void(const LLUUID&, bool)>> sByHand;
        return sByHand;
    }
    bool sLoaded = false;
    bool sDirty = false;
    time_t sSaved = 0;

    std::string statePath()
    {
        return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, STATE_FILE);
    }

    void load()
    {
        sLoaded = true;
        sSaved = time(nullptr);
        const std::string file = statePath();
        if (!LLFile::isfile(file))
        {
            return;
        }
        LLSD state;
        llifstream in(file.c_str(), std::ios::in | std::ios::binary);
        if (!in.is_open() || LLSDSerialize::fromXML(state, in) == LLSDParser::PARSE_FAILURE || !state.isMap())
        {
            return;
        }
        const F64 age = LLDate::now().secondsSinceEpoch() - state["saved"].asDate().secondsSinceEpoch();
        if (!CVRadarChecks::remembers(age))
        {
            CVRadarLog::write("earlier ticks forgotten", LLUUID::null, {}, llformat("saved %.1f hours ago", age / 3600.0));
            return;
        }
        for (const LLSD& id : llsd::inArray(state["ticked"]))
        {
            sTicked.insert(id.asUUID());
        }
        CVRadarLog::write("earlier ticks brought back", LLUUID::null, {},
                          llformat("saved %.1f hours ago; %d ticked", age / 3600.0, (S32)sTicked.size()));
        CVRadarHooks::refreshSoon();
    }

    void save()
    {
        sDirty = false;
        sSaved = time(nullptr);
        static LLCachedControl<F32> memory_hours(gSavedSettings, "CVRadarMemoryHours", 3.f);
        if (memory_hours <= 0.f || gDirUtilp->getLindenUserDir().empty())
        {
            return;
        }
        LLSD state;
        state["saved"] = LLDate::now();
        LLSD& ticked = state["ticked"] = LLSD::emptyArray();
        for (const LLUUID& id : sTicked)
        {
            ticked.append(id);
        }

        const std::string file = statePath();
        const std::string temp = file + ".tmp";
        {
            llofstream out(temp.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
            if (!out.is_open())
            {
                LL_WARNS("Radar") << "Cannot write " << temp << LL_ENDL;
                return;
            }
            LLSDSerialize::toPrettyXML(state, out);
        }
        if (LLFile::rename(temp, file, ENOENT) != 0)
        {
            // Windows doesn't replace a file that exists
            LLFile::remove(file, ENOENT);
            LLFile::rename(temp, file);
        }
    }

    void onUpdateStarted(time_t)
    {
        if (!sLoaded && !gDirUtilp->getLindenUserDir().empty())
        {
            load();
        }
    }

    void onUpdateEnded(time_t now)
    {
        if (sLoaded && (sDirty || (!sTicked.empty() && difftime(now, sSaved) > SAVE_SECONDS)))
        {
            save();
        }
    }

    void addCells(const LLUUID& id, LLSD& columns)
    {
        LLSD cell;
        cell["column"] = COLUMN_NAME;
        cell["type"] = "checkbox";
        cell["value"] = CVRadarChecks::isTicked(id);
        columns.append(cell);
    }

    // The list is rebuilt on every radar update, so each click goes straight here, which keeps the ticks.
    void onRowAdded(const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list)
    {
        const LLScrollListColumn* column = list->getColumn(COLUMN_NAME);
        if (!column)
        {
            return;
        }
        if (auto cell = dynamic_cast<LLScrollListCheck*>(row->getColumn(column->mIndex)))
        {
            cell->getCheckBox()->setCommitCallback([id](LLUICtrl* ctrl, const LLSD&)
            {
                CVRadarChecks::setTicked(id, ctrl->getValue().asBoolean(), true);
            });
        }
    }

    const bool sRegistered = []()
    {
        CVRadarHooks::addColumn(COLUMN_NAME, COLUMN_BIT, addCells);
        CVRadarHooks::onRowAdded(onRowAdded);
        CVRadarHooks::onUpdateStarted(onUpdateStarted);
        CVRadarHooks::onUpdateEnded(onUpdateEnded);
        return true;
    }();
}

bool CVRadarChecks::isTicked(const LLUUID& avatar_id)
{
    return sTicked.contains(avatar_id);
}

void CVRadarChecks::setTicked(const LLUUID& avatar_id, bool ticked, bool by_hand)
{
    const bool changed = ticked ? sTicked.insert(avatar_id).second : sTicked.erase(avatar_id) > 0;
    if (!changed)
    {
        return;
    }
    sDirty = true;
    if (by_hand)
    {
        CVRadarLog::writeAbout(ticked ? "ticked by hand" : "unticked by hand", avatar_id);
        for (const auto& callback : byHand())
        {
            callback(avatar_id, ticked);
        }
    }
    CVRadarHooks::refreshSoon();
}

void CVRadarChecks::onTickedByHand(std::function<void(const LLUUID&, bool)> callback)
{
    byHand().push_back(std::move(callback));
}

bool CVRadarChecks::remembers(F64 age_seconds)
{
    static LLCachedControl<F32> memory_hours(gSavedSettings, "CVRadarMemoryHours", 3.f);
    return memory_hours > 0.f && age_seconds >= 0.0 && age_seconds <= (F64)memory_hours * 3600.0;
}
