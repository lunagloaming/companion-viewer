/**
 * @file cvareasearch.h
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

#ifndef CV_AREASEARCH_H
#define CV_AREASEARCH_H

#include "llmath.h"
#include "llquaternion.h"
#include "llsd.h"
#include "v3dmath.h"
#include "v3math.h"

#include <functional>
#include <string>

class LLBBox;
class LLViewerObject;

// Area Search, three changes:
// - Double-clicking a result does what the context menu's Zoom does (CVAreaSearchDoubleClickZoom, on); off, it
//   sets a map marker as before. Buy, touch and sit on double-click are unchanged. The list opens sorted by
//   distance, nearest first, then by name.
// - Zoom kept the camera's direction to the object and only moved closer, so a camera on the wall side of a
//   display zoomed in from inside the wall. If something solid (not an avatar, not the object's own linkset) is
//   in the way close by, the camera looks from the opposite side; if that is blocked too, from whichever side of
//   the object's largest face is open, the camera's side first. If every side is blocked, it zooms as before.
// - Closing Area Search forgot every search field and filter. The last search is now kept for the rest of the
//   session, in the same form as its SLapp link: opened again, Area Search sets it up again and runs it at once.
namespace CVAreaSearch
{
    // Whether a double-click zooms (CVAreaSearchDoubleClickZoom)
    bool doubleClickZooms();

    // The side to look at an object from, given whether a direction is blocked: the camera's side, the opposite
    // one, then either side of the largest face (extents and rotation are the bounding box's), else the camera's
    LLVector3d chooseSide(const LLVector3d& camera_dir, const LLVector3& extents, const LLQuaternion& rotation,
                          const std::function<bool(const LLVector3d&)>& blocked);

    // The same, testing each direction in the world (cvareasearchzoom.cpp)
    LLVector3d zoomSide(LLViewerObject* objectp, const LLBBox& bbox, const LLVector3d& camera_dir);

    // The session's search: a search was run (so closing keeps it), kept as its SLapp link, given back as
    // the SLapp parameters to apply
    void searched();
    bool wasSearched();
    void keepSearch(const std::string& slapp_link);
    bool hasKeptSearch();
    const LLSD& keptSearch();
    void forgetSearch(); // for the tests
}

#endif // CV_AREASEARCH_H
