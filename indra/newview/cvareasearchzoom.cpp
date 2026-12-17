/**
 * @file cvareasearchzoom.cpp
 * @brief Area Search: whether a side of an object is blocked, for the zoom.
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

#include "llbbox.h"
#include "llviewerobject.h"
#include "pipeline.h"

namespace
{
    // Whether something solid stands in front of the object in this direction, close enough that a camera there
    // would be behind it (a wall a display hangs on, say)
    bool sideBlocked(LLViewerObject* objectp, const LLBBox& bbox, const LLVector3d& dir)
    {
        // From just outside the bounding box, as far out as a camera looking at it would typically be
        const LLVector3 extents = bbox.getExtentLocal();
        const LLVector3 dir_f(dir);
        const LLVector3 axes[3] = { LLVector3::x_axis * bbox.getRotation(), LLVector3::y_axis * bbox.getRotation(),
                                    LLVector3::z_axis * bbox.getRotation() };
        F32 half_depth = 0.f;
        for (S32 i = 0; i < 3; ++i)
        {
            half_depth += 0.5f * extents.mV[i] * fabsf(dir_f * axes[i]);
        }
        const F32 reach = llclamp(1.5f * extents.length(), 1.5f, 10.f);
        const LLVector3 center = bbox.getCenterAgent();
        LLVector4a start;
        LLVector4a end;
        start.load3((center + dir_f * (half_depth + 0.05f)).mV);
        end.load3((center + dir_f * (half_depth + reach)).mV);

        S32 face = -1;
        LLViewerObject* hit = gPipeline.lineSegmentIntersectInWorld(start, end, false, false, true, false, &face);
        // Avatars and the object's own linkset don't count
        return hit && !hit->isAvatar() && !hit->isAttachment() && hit->getRootEdit() != objectp->getRootEdit();
    }
}

LLVector3d CVAreaSearch::zoomSide(LLViewerObject* objectp, const LLBBox& bbox, const LLVector3d& camera_dir)
{
    return chooseSide(camera_dir, bbox.getExtentLocal(), bbox.getRotation(),
                      [&](const LLVector3d& dir) { return sideBlocked(objectp, bbox, dir); });
}
