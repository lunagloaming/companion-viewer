/**
 * @file cvareasearch_test.cpp
 * @brief Tests for Area Search's zoom side and kept search (cvareasearch.h).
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

#include "../cvareasearch.h"
#include "llcontrol.h"

#include <vector>

// The viewer's settings, which doubleClickZooms reads
LLControlGroup gSavedSettings("Global");

namespace
{
    // A display 2 m wide (x), 1 m high (z), 0.1 m deep (y): its largest face looks along y
    const LLVector3 DISPLAY(2.f, 0.1f, 1.f);

    bool same(const LLVector3d& a, const LLVector3d& b)
    {
        return (a - b).length() < 0.0001;
    }

    // Blocked in the given directions; remembers what was tried
    struct Walls
    {
        std::vector<LLVector3d> blocked;
        std::vector<LLVector3d> tried;
        std::function<bool(const LLVector3d&)> test()
        {
            return [this](const LLVector3d& dir)
            {
                tried.push_back(dir);
                for (const LLVector3d& b : blocked)
                {
                    if (same(b, dir))
                    {
                        return true;
                    }
                }
                return false;
            };
        }
    };
}

namespace tut
{
    struct areasearch_data
    {
        areasearch_data() { CVAreaSearch::forgetSearch(); }
    };
    typedef test_group<areasearch_data> areasearch_group;
    typedef areasearch_group::object areasearch_object;
    tut::areasearch_group areasearch_testgroup("CVAreaSearch");

    // An open camera side is kept, and it is the only direction tried
    template<> template<>
    void areasearch_object::test<1>()
    {
        Walls walls;
        const LLVector3d camera(1, 0, 0);
        ensure("camera side", same(CVAreaSearch::chooseSide(camera, DISPLAY, LLQuaternion(), walls.test()), camera));
        ensure_equals("one try", walls.tried.size(), (size_t)1);
    }

    // The camera's side blocked: the opposite side
    template<> template<>
    void areasearch_object::test<2>()
    {
        Walls walls;
        const LLVector3d camera(0, -1, 0);
        walls.blocked = { camera };
        ensure("opposite", same(CVAreaSearch::chooseSide(camera, DISPLAY, LLQuaternion(), walls.test()), -camera));
    }

    // Both blocked (a camera beside a display in a corridor): the largest face, the camera's side first
    template<> template<>
    void areasearch_object::test<3>()
    {
        Walls walls;
        LLVector3d camera(1, -0.2, 0);
        camera.normalize();
        walls.blocked = { camera, -camera };
        ensure("the face on the camera's side", same(CVAreaSearch::chooseSide(camera, DISPLAY, LLQuaternion(), walls.test()),
                                                     LLVector3d(0, -1, 0)));
        walls.tried.clear();
        walls.blocked.push_back(LLVector3d(0, -1, 0));
        ensure("its other side", same(CVAreaSearch::chooseSide(camera, DISPLAY, LLQuaternion(), walls.test()),
                                      LLVector3d(0, 1, 0)));
        walls.blocked.push_back(LLVector3d(0, 1, 0));
        ensure("all blocked: as before", same(CVAreaSearch::chooseSide(camera, DISPLAY, LLQuaternion(), walls.test()), camera));
    }

    // The face follows the object's rotation: turned 90 degrees about z, it looks along x
    template<> template<>
    void areasearch_object::test<4>()
    {
        Walls walls;
        LLVector3d camera(0.2, 1, 0);
        camera.normalize();
        walls.blocked = { camera, -camera };
        const LLQuaternion turned(F_PI_BY_TWO, LLVector3::z_axis);
        const LLVector3d side = CVAreaSearch::chooseSide(camera, DISPLAY, turned, walls.test());
        ensure("along x", fabs(fabs(side.mdV[VX]) - 1.0) < 0.0001);
        ensure("on the camera's side", side * camera > 0.0);
    }

    // The search is kept only once one was run, as its SLapp parameters, unescaped; none is the default search
    template<> template<>
    void areasearch_object::test<5>()
    {
        ensure("nothing kept", !CVAreaSearch::hasKeptSearch() && !CVAreaSearch::wasSearched());
        CVAreaSearch::searched();
        ensure("searched", CVAreaSearch::wasSearched());
        CVAreaSearch::keepSearch("secondlife:///app/openfloater/area_search?n=Lamp%20post&rx=1&fd=1&dmx=40");
        ensure("kept", CVAreaSearch::hasKeptSearch());
        const LLSD& kept = CVAreaSearch::keptSearch();
        ensure("a map", kept.isMap());
        ensure_equals(kept["n"].asString(), std::string("Lamp post"));
        ensure_equals(kept["rx"].asString(), std::string("1"));
        ensure_equals(kept["dmx"].asString(), std::string("40"));
        CVAreaSearch::keepSearch("secondlife:///app/openfloater/area_search");
        ensure("the default search", CVAreaSearch::hasKeptSearch() && CVAreaSearch::keptSearch().isMap()
                                     && CVAreaSearch::keptSearch().size() == 0);
    }

    // The double-click setting
    template<> template<>
    void areasearch_object::test<6>()
    {
        gSavedSettings.declareBOOL("CVAreaSearchDoubleClickZoom", true, "test");
        ensure("on", CVAreaSearch::doubleClickZooms());
        gSavedSettings.setBOOL("CVAreaSearchDoubleClickZoom", false);
        ensure("off", !CVAreaSearch::doubleClickZooms());
    }
}
