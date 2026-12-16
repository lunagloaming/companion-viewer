/**
 * @file cvwindowedgegeometry.h
 * @brief Where docked areas go along the window edges, and how a free floater is kept inside the rest.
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

#ifndef CV_WINDOWEDGEGEOMETRY_H
#define CV_WINDOWEDGEGEOMETRY_H

#include "llrect.h"

#include <vector>

// Rectangle arithmetic for window edge docking (cvwindowedgedock.h), apart from the views so it can be tested.
// Floater view coordinates: y grows upwards.
namespace CVWindowEdgeGeometry
{
    enum EEdge
    {
        EDGE_NONE = -1,
        EDGE_TOP = 0,
        EDGE_LEFT,
        EDGE_RIGHT,
        EDGE_BOTTOM,
        EDGE_COUNT
    };

    // Each area in turn (order: edges in the order they were first docked to) takes a strip of its depth along
    // its edge of what the areas before it left; an area of depth 0 or less takes nothing and gets an empty rect.
    // All of them start below dock_top (the navigation bar's location row); a top area starts below
    // favorites_bottom too (its favorites row, which stays visible above it). world_out, if given: what is left
    // for the world view, which without a top area runs up to the top of the frame, under the navigation bar.
    void areaRects(const LLRect& frame, S32 dock_top, S32 favorites_bottom, const S32 depths[EDGE_COUNT],
                   const std::vector<EEdge>& order, LLRect rects[EDGE_COUNT], LLRect* world_out = nullptr);

    struct Move
    {
        S32 mX = 0;
        S32 mY = 0;
    };

    // The move that stops rect at the edges of free_area, as a dragged floater stops there; none if rect is
    // wider or taller than free_area
    Move stopInside(const LLRect& rect, const LLRect& free_area);

    // For a rect wider or taller than free_area: inside it in the direction it fits, and aligned with its
    // left and top where it doesn't (where the title bar is)
    Move alignTooBig(const LLRect& rect, const LLRect& free_area);
}

#endif // CV_WINDOWEDGEGEOMETRY_H
