/**
 * @file cvavatarheight.cpp
 * @brief An avatar's height as Edit Shape shows it.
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

#include "linden_common.h"

#include "cvavatarheight.h"

#include "llstring.h"

std::string CVAvatarHeight::text(F32 body_size_height, bool in_metres)
{
    if (!(body_size_height > 0.f))
    {
        return {};
    }
    const F32 metres = body_size_height + EDIT_SHAPE_ADJUSTMENT;
    return in_metres ? llformat("%.2f m", metres) : llformat("%.2f ft", metres / METRES_PER_FOOT);
}
