/**
 * @file cvareasearch.cpp
 * @brief Area Search: double-click zoom, the zoom's side, and the last search kept for the session.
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

#include "cvareasearch.h"

#include "lluri.h"
#include "llviewercontrol.h"

namespace
{
    bool sSearched = false;
    bool sHasKept = false;
    LLSD sKept;
}

bool CVAreaSearch::doubleClickZooms()
{
    static LLCachedControl<bool> zooms(gSavedSettings, "CVAreaSearchDoubleClickZoom", true);
    return zooms;
}

LLVector3d CVAreaSearch::chooseSide(const LLVector3d& camera_dir, const LLVector3& extents, const LLQuaternion& rotation,
                                    const std::function<bool(const LLVector3d&)>& blocked)
{
    if (!blocked(camera_dir))
    {
        return camera_dir;
    }
    if (!blocked(-camera_dir))
    {
        return -camera_dir;
    }

    // The largest face's normal, on the camera's side first
    S32 largest = 0;
    F32 largest_area = -1.f;
    for (S32 i = 0; i < 3; ++i)
    {
        const F32 area = extents.mV[(i + 1) % 3] * extents.mV[(i + 2) % 3];
        if (area > largest_area)
        {
            largest_area = area;
            largest = i;
        }
    }
    const LLVector3 local_axes[3] = { LLVector3::x_axis, LLVector3::y_axis, LLVector3::z_axis };
    LLVector3d normal(local_axes[largest] * rotation);
    if (normal * camera_dir < 0.0)
    {
        normal = -normal;
    }
    if (!blocked(normal))
    {
        return normal;
    }
    if (!blocked(-normal))
    {
        return -normal;
    }
    return camera_dir;
}

void CVAreaSearch::searched()
{
    sSearched = true;
}

bool CVAreaSearch::wasSearched()
{
    return sSearched;
}

void CVAreaSearch::keepSearch(const std::string& slapp_link)
{
    const std::string::size_type query = slapp_link.find('?');
    LLSD params = query == std::string::npos ? LLSD() : LLURI::queryMap(slapp_link.substr(query + 1));
    // No parameters (every field empty, no filter) is still a search, the default one
    sKept = params.isMap() ? params : LLSD::emptyMap();
    sHasKept = true;
}

bool CVAreaSearch::hasKeptSearch()
{
    return sHasKept;
}

const LLSD& CVAreaSearch::keptSearch()
{
    return sKept;
}

void CVAreaSearch::forgetSearch()
{
    sSearched = false;
    sHasKept = false;
    sKept = LLSD();
}
