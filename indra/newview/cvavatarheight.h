/**
 * @file cvavatarheight.h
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

#ifndef CV_AVATARHEIGHT_H
#define CV_AVATARHEIGHT_H

#include "stdtypes.h"

#include <string>

// Apart from the viewer so it can be tested: cvradarheight.cpp gives it the avatar's body size.
namespace CVAvatarHeight
{
    // Edit Shape adds this to the body size (LLPanelEditWearable::updateTypeSpecificControls): a correction
    // measured against prims in world
    constexpr F32 EDIT_SHAPE_ADJUSTMENT = 0.195f;
    constexpr F32 METRES_PER_FOOT = 0.3048f;

    // "1.85 m" or "6.07 ft" for a body size's height in metres (LLVOAvatar::mBodySize.mV[VZ]);
    // empty while the size is not known (zero or less)
    std::string text(F32 body_size_height, bool in_metres);
}

#endif // CV_AVATARHEIGHT_H
