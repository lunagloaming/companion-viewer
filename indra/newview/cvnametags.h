/**
 * @file cvnametags.h
 * @brief Name tags for every avatar the viewer knows of, drawn or not.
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

#ifndef CV_NAMETAGS_H
#define CV_NAMETAGS_H

#include "v3math.h"

class LLVOAvatar;

// With CVNameTagsAlways on (the default), every avatar the viewer has an object for keeps its name tag:
// - Name tags are placed nearest first; once those placed cover 40% of the screen, Linden Lab's code hides
//   every farther tag (LOD 3), so in a crowd most names vanish. Here tags stop at LOD 2, which only trims
//   the chat lines under a name.
// - An avatar whose body isn't drawn (off screen, culled, behind a wall) keeps a skeleton frozen where it
//   was last drawn, or never placed at all, and its tag was placed from that skeleton. Here its tag follows
//   the avatar object itself, which the viewer moves whether it is drawn or not.
// Fading with distance, the name tag preferences and RLV's name restrictions work as before.
namespace CVNameTags
{
    // The level of detail a name tag gets, given the one its screen coverage asks for.
    S32 limitLOD(S32 lod);

    // Where an avatar's tag goes, given where the drawn skeleton would put it.
    LLVector3 tagPosition(const LLVOAvatar* avatar, const LLVector3& skeleton_position);
}

#endif // CV_NAMETAGS_H
