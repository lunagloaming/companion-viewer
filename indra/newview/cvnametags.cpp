/**
 * @file cvnametags.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvnametags.h"

#include "llviewercontrol.h"
#include "llvoavatar.h"

namespace
{
    bool enabled()
    {
        static LLCachedControl<bool> always(gSavedSettings, "CVNameTagsAlways", true);
        return always;
    }

    // Linden Lab's LOD at which a tag is hidden altogether (LLHUDNameTag::updateVisibility).
    constexpr S32 HIDDEN_LOD = 3;

    // Height of a tag above the avatar object's centre, beyond half its height: about where the drawn
    // skeleton puts it.
    F32 aboveHead()
    {
        static LLCachedControl<F32> above_head(gSavedSettings, "CVDebugNameTagAboveHead", 0.3f);
        return above_head;
    }
}

S32 CVNameTags::limitLOD(S32 lod)
{
    return enabled() ? llmin(lod, HIDDEN_LOD - 1) : lod;
}

LLVector3 CVNameTags::tagPosition(const LLVOAvatar* avatar, const LLVector3& skeleton_position)
{
    if (!enabled() || !avatar || avatar->isSelf() || avatar->mDrawable.isNull() || avatar->isVisible())
    {
        return skeleton_position;
    }
    // Not drawn: its skeleton isn't updated, but the object is moved by every update and interpolation.
    LLVector3 position = avatar->getPositionAgent();
    position.mV[VZ] += avatar->getScale().mV[VZ] * 0.5f + aboveHead();
    return position;
}
