/**
 * @file cvradarheight.cpp
 * @brief The Height column of Nearby People.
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

#include "cvradarheight.h"

#include "cvavatarheight.h"
#include "llviewercontrol.h"
#include "llvoavatar.h"

LLSD CVRadarHeight::text(const LLVOAvatar* avatar)
{
    if (!avatar || !avatar->isFullyLoaded())
    {
        return std::string();
    }
    static LLCachedControl<bool> in_metres(gSavedSettings, "HeightUnits");
    return CVAvatarHeight::text(avatar->mBodySize.mV[VZ], in_metres);
}

void CVRadarHeight::addCell(const LLSD& entry, LLSD& columns)
{
    LLSD cell;
    cell["column"] = "height";
    cell["value"] = entry["height"];
    cell["halign"] = "right";
    cell["font"] = "Tabnum";
    columns.append(cell);
}
