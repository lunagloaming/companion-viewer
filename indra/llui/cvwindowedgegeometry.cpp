/**
 * @file cvwindowedgegeometry.cpp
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

#include "linden_common.h"

#include "cvwindowedgegeometry.h"

void CVWindowEdgeGeometry::areaRects(const LLRect& frame, S32 dock_top, S32 favorites_bottom, const S32 depths[EDGE_COUNT],
                                     const std::vector<EEdge>& order, LLRect rects[EDGE_COUNT], LLRect* world_out)
{
    LLRect remaining = frame;
    remaining.mTop = llmin(remaining.mTop, dock_top);
    bool top_area = false;
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        rects[e] = LLRect();
    }
    for (EEdge edge : order)
    {
        if (edge <= EDGE_NONE || edge >= EDGE_COUNT)
        {
            continue;
        }
        const S32 depth = depths[edge];
        if (depth <= 0)
        {
            continue;
        }
        switch (edge)
        {
        case EDGE_LEFT:
            rects[edge] = LLRect(remaining.mLeft, remaining.mTop, remaining.mLeft + depth, remaining.mBottom);
            remaining.mLeft += depth;
            break;
        case EDGE_RIGHT:
            rects[edge] = LLRect(remaining.mRight - depth, remaining.mTop, remaining.mRight, remaining.mBottom);
            remaining.mRight -= depth;
            break;
        case EDGE_TOP:
        {
            const S32 top = llmin(remaining.mTop, favorites_bottom);
            rects[edge] = LLRect(remaining.mLeft, top, remaining.mRight, top - depth);
            remaining.mTop = top - depth;
            top_area = true;
            break;
        }
        case EDGE_BOTTOM:
            rects[edge] = LLRect(remaining.mLeft, remaining.mBottom + depth, remaining.mRight, remaining.mBottom);
            remaining.mBottom += depth;
            break;
        default:
            break;
        }
    }

    if (world_out)
    {
        *world_out = remaining;
        if (!top_area)
        {
            world_out->mTop = frame.mTop;
        }
    }
}

CVWindowEdgeGeometry::Move CVWindowEdgeGeometry::stopInside(const LLRect& rect, const LLRect& free_area)
{
    Move stop;
    if (rect.getWidth() > free_area.getWidth() || rect.getHeight() > free_area.getHeight())
    {
        return stop;
    }
    if (rect.mLeft < free_area.mLeft)
    {
        stop.mX = free_area.mLeft - rect.mLeft;
    }
    else if (rect.mRight > free_area.mRight)
    {
        stop.mX = free_area.mRight - rect.mRight;
    }
    if (rect.mBottom < free_area.mBottom)
    {
        stop.mY = free_area.mBottom - rect.mBottom;
    }
    else if (rect.mTop > free_area.mTop)
    {
        stop.mY = free_area.mTop - rect.mTop;
    }
    return stop;
}

CVWindowEdgeGeometry::Move CVWindowEdgeGeometry::alignTooBig(const LLRect& rect, const LLRect& free_area)
{
    Move move;
    if (rect.getWidth() > free_area.getWidth() || rect.mLeft < free_area.mLeft)
    {
        move.mX = free_area.mLeft - rect.mLeft;
    }
    else if (rect.mRight > free_area.mRight)
    {
        move.mX = free_area.mRight - rect.mRight;
    }
    if (rect.getHeight() > free_area.getHeight() || rect.mTop > free_area.mTop)
    {
        move.mY = free_area.mTop - rect.mTop;
    }
    else if (rect.mBottom < free_area.mBottom)
    {
        move.mY = free_area.mBottom - rect.mBottom;
    }
    return move;
}
