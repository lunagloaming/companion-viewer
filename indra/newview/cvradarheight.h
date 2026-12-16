/**
 * @file cvradarheight.h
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

#ifndef CV_RADARHEIGHT_H
#define CV_RADARHEIGHT_H

#include "llsd.h"
#include "stdtypes.h"

class LLVOAvatar;

namespace CVRadarHeight
{
    // The column's bit in FSRadarColumnConfig (Firestorm's own columns use 1 to 512)
    constexpr U32 COLUMN_BIT = 2048;

    // The avatar's height in the units Edit Shape uses (HeightUnits), once its appearance has loaded; else empty
    LLSD text(const LLVOAvatar* avatar);

    // Adds the Height cell for a radar entry (its "height", from text()) to a row's columns
    void addCell(const LLSD& entry, LLSD& columns);
}

#endif // CV_RADARHEIGHT_H
