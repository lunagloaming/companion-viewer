/**
 * @file cvwindowedgegeometry_test.cpp
 * @brief Tests for the window edge docking geometry (cvwindowedgegeometry.h).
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

#include "../test/lltut.h"

#include "../cvwindowedgegeometry.h"
#include "llstring.h"

using namespace CVWindowEdgeGeometry;

namespace
{
    // A 1000 x 800 floater view; the location row ends at 760 and the favorites row at 740
    const LLRect FRAME(0, 800, 1000, 0);
    constexpr S32 DOCK_TOP = 760;
    constexpr S32 FAVORITES_BOTTOM = 740;

    void ensureRect(const std::string& what, const LLRect& actual, const LLRect& expected)
    {
        const std::string message = what + ": expected " + llformat("%d %d %d %d", expected.mLeft, expected.mTop, expected.mRight, expected.mBottom)
            + ", actual " + llformat("%d %d %d %d", actual.mLeft, actual.mTop, actual.mRight, actual.mBottom);
        tut::ensure(message, actual == expected);
    }
}

namespace tut
{
    struct window_edge_geometry_data
    {
    };
    typedef test_group<window_edge_geometry_data> window_edge_geometry_group;
    typedef window_edge_geometry_group::object window_edge_geometry_object;
    tut::window_edge_geometry_group window_edge_geometry_tests("CVWindowEdgeGeometry");

    // One area on the left: below the location row, full height; the world view keeps the top of the frame
    template<> template<>
    void window_edge_geometry_object::test<1>()
    {
        const S32 depths[EDGE_COUNT] = { 0, 300, 0, 0 };
        LLRect rects[EDGE_COUNT];
        LLRect world;
        areaRects(FRAME, DOCK_TOP, FAVORITES_BOTTOM, depths, { EDGE_LEFT }, rects, &world);
        ensureRect("left", rects[EDGE_LEFT], LLRect(0, 760, 300, 0));
        ensure("right is empty", rects[EDGE_RIGHT].isEmpty());
        ensureRect("world", world, LLRect(300, 800, 1000, 0));
    }

    // The edge docked to first owns the corners: left then bottom, and bottom then left
    template<> template<>
    void window_edge_geometry_object::test<2>()
    {
        const S32 depths[EDGE_COUNT] = { 0, 300, 0, 100 };
        LLRect rects[EDGE_COUNT];
        areaRects(FRAME, DOCK_TOP, FAVORITES_BOTTOM, depths, { EDGE_LEFT, EDGE_BOTTOM }, rects);
        ensureRect("left first", rects[EDGE_LEFT], LLRect(0, 760, 300, 0));
        ensureRect("bottom second", rects[EDGE_BOTTOM], LLRect(300, 100, 1000, 0));

        areaRects(FRAME, DOCK_TOP, FAVORITES_BOTTOM, depths, { EDGE_BOTTOM, EDGE_LEFT }, rects);
        ensureRect("bottom first", rects[EDGE_BOTTOM], LLRect(0, 100, 1000, 0));
        ensureRect("left second", rects[EDGE_LEFT], LLRect(0, 760, 300, 100));
    }

    // A top area starts below the favorites row, and the world view then starts below it
    template<> template<>
    void window_edge_geometry_object::test<3>()
    {
        const S32 depths[EDGE_COUNT] = { 200, 0, 250, 0 };
        LLRect rects[EDGE_COUNT];
        LLRect world;
        areaRects(FRAME, DOCK_TOP, FAVORITES_BOTTOM, depths, { EDGE_RIGHT, EDGE_TOP }, rects, &world);
        ensureRect("right", rects[EDGE_RIGHT], LLRect(750, 760, 1000, 0));
        ensureRect("top", rects[EDGE_TOP], LLRect(0, 740, 750, 540));
        ensureRect("world", world, LLRect(0, 540, 750, 0));
    }

    // An area showing nothing (depth 0) takes no space and keeps no rect; a bad edge in the order is skipped
    template<> template<>
    void window_edge_geometry_object::test<4>()
    {
        const S32 depths[EDGE_COUNT] = { 0, 0, 200, 0 };
        LLRect rects[EDGE_COUNT];
        rects[EDGE_LEFT] = LLRect(1, 2, 3, 0);
        LLRect world;
        areaRects(FRAME, DOCK_TOP, FAVORITES_BOTTOM, depths, { EDGE_LEFT, EDGE_NONE, EDGE_RIGHT }, rects, &world);
        ensure("left cleared", rects[EDGE_LEFT].isEmpty());
        ensureRect("right", rects[EDGE_RIGHT], LLRect(800, 760, 1000, 0));
        ensureRect("world", world, LLRect(0, 800, 800, 0));
    }

    // A dragged floater stops at each edge of the free area; inside, it doesn't move
    template<> template<>
    void window_edge_geometry_object::test<5>()
    {
        const LLRect free_area(100, 700, 900, 50);
        Move stop = stopInside(LLRect(80, 400, 280, 200), free_area);
        ensure_equals("left x", stop.mX, 20);
        ensure_equals("left y", stop.mY, 0);
        stop = stopInside(LLRect(800, 720, 950, 600), free_area);
        ensure_equals("top right x", stop.mX, -50);
        ensure_equals("top right y", stop.mY, -20);
        stop = stopInside(LLRect(300, 100, 500, 20), free_area);
        ensure_equals("bottom y", stop.mY, 30);
        stop = stopInside(LLRect(300, 400, 500, 200), free_area);
        ensure_equals("inside x", stop.mX, 0);
        ensure_equals("inside y", stop.mY, 0);
    }

    // Wider or taller than the free area: a drag doesn't stop it
    template<> template<>
    void window_edge_geometry_object::test<6>()
    {
        const LLRect free_area(100, 700, 900, 50);
        const Move stop = stopInside(LLRect(0, 400, 1000, 200), free_area);
        ensure_equals("x", stop.mX, 0);
        ensure_equals("y", stop.mY, 0);
    }

    // Too big: aligned with the left and top of the free area where it doesn't fit, inside where it does
    template<> template<>
    void window_edge_geometry_object::test<7>()
    {
        const LLRect free_area(100, 700, 900, 50);
        Move move = alignTooBig(LLRect(-300, 900, 700, 100), free_area);
        ensure_equals("too wide and tall x", move.mX, 400);
        ensure_equals("too wide and tall y", move.mY, -200);
        move = alignTooBig(LLRect(850, 800, 1050, 0), free_area);
        ensure_equals("too tall, past the right x", move.mX, -150);
        ensure_equals("too tall, past the right y", move.mY, -100);
        move = alignTooBig(LLRect(0, 300, 1000, 0), free_area);
        ensure_equals("too wide, below the bottom x", move.mX, 100);
        ensure_equals("too wide, below the bottom y", move.mY, 50);
    }
}
