/**
 * @file cvquickprefshover_test.cpp
 * @brief Tests for the Quick Preferences hover height slider's steps (cvquickprefshover.h).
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

#include "../cvquickprefshover.h"
#include "cvsliderstep.h"
#include "llcontrol.h"

#include <cmath>

// The viewer's settings, which setUp and value read (not used by these tests)
LLControlGroup gSavedSettings("Global");

namespace tut
{
    struct quickprefshover_data
    {
    };
    typedef test_group<quickprefshover_data> quickprefshover_group;
    typedef quickprefshover_group::object quickprefshover_object;
    tut::quickprefshover_group quickprefshover_testgroup("CVQuickPrefsHover");

    // The step stays within its limits; a broken setting gives the default
    template<> template<>
    void quickprefshover_object::test<1>()
    {
        ensure_equals("default", CVQuickPrefsHover::step(0.02f), 0.02f);
        ensure_equals("too small", CVQuickPrefsHover::step(0.f), CVQuickPrefsHover::MIN_STEP);
        ensure_equals("too large", CVQuickPrefsHover::step(5.f), CVQuickPrefsHover::MAX_STEP);
        ensure_equals("not a number", CVQuickPrefsHover::step(NAN), 0.02f);
        ensure_equals("0.2: one digit", CVQuickPrefsHover::digits(0.2f), 1);
        ensure_equals("0.02: two", CVQuickPrefsHover::digits(0.02f), 2);
        ensure_equals("0.25: two", CVQuickPrefsHover::digits(0.25f), 2);
        ensure_equals("1: none", CVQuickPrefsHover::digits(1.f), 0);
    }

    // Values land on whole steps from 0, written cleanly, within the range
    template<> template<>
    void quickprefshover_object::test<2>()
    {
        ensure_equals("rounds down", CVQuickPrefsHover::snap(0.29f, 0.2f, -2.f, 2.f), 0.2f);
        ensure_equals("rounds up", CVQuickPrefsHover::snap(0.31f, 0.2f, -2.f, 2.f), 0.4f);
        ensure_equals("drift cleaned", CVQuickPrefsHover::snap(0.39999998f, 0.2f, -2.f, 2.f), 0.4f);
        ensure_equals("zero reachable", CVQuickPrefsHover::snap(0.07f, 0.2f, -2.f, 2.f), 0.f);
        ensure_equals("negative", CVQuickPrefsHover::snap(-1.13f, 0.2f, -2.f, 2.f), -1.2f);
        ensure_equals("above the range", CVQuickPrefsHover::snap(2.9f, 0.2f, -2.f, 2.f), 2.f);
        ensure_equals("an end that is no whole step", CVQuickPrefsHover::snap(-2.f, 0.3f, -2.f, 2.f), -1.8f);
    }

    // Dragging, from 0: every pixel is exactly one step of 0.02 either way, at any slider width, stopping at +-2;
    // a wheel tick is one step too
    template<> template<>
    void quickprefshover_object::test<3>()
    {
        const F32 step = 0.02f;
        CVSliderStep drag;
        drag.setEnabled(true);
        drag.start(500, 0.f);
        F32 last = 0.f;
        for (S32 x = 501; x <= 650; ++x)
        {
            const F32 now = CVQuickPrefsHover::snap(drag.dragged(x, step), step, -2.f, 2.f);
            if (x <= 600)
            {
                ensure("one step at pixel " + std::to_string(x), fabsf(now - last - step) < 0.0001f);
            }
            last = now;
        }
        ensure_equals("stops at +2", last, 2.f);
        for (S32 x = 499; x >= 400; --x)
        {
            last = CVQuickPrefsHover::snap(drag.dragged(x, step), step, -2.f, 2.f);
        }
        ensure_equals("100 pixels left of the start: -2", last, -2.f);
        drag.start(10, 0.4f);
        ensure_equals("pressed again: from where it is", CVQuickPrefsHover::snap(drag.dragged(11, step), step, -2.f, 2.f), 0.42f);
        ensure_equals("wheel up", CVQuickPrefsHover::snap(CVSliderStep::wheeled(0.4f, -1, step), step, -2.f, 2.f), 0.42f);
        ensure_equals("wheel down twice", CVQuickPrefsHover::snap(CVSliderStep::wheeled(0.4f, 2, step), step, -2.f, 2.f), 0.36f);
    }
}
