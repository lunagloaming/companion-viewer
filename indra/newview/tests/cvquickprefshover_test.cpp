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
        ensure_equals("default", CVQuickPrefsHover::step(0.2f), 0.2f);
        ensure_equals("too small", CVQuickPrefsHover::step(0.f), CVQuickPrefsHover::MIN_STEP);
        ensure_equals("too large", CVQuickPrefsHover::step(5.f), CVQuickPrefsHover::MAX_STEP);
        ensure_equals("not a number", CVQuickPrefsHover::step(NAN), 0.2f);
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

    // Dragging across the slider: every change is exactly one step, at the usual width of about 90 pixels,
    // as LLSlider maps a pixel to a value (t * range + min) before the value is snapped
    template<> template<>
    void quickprefshover_object::test<3>()
    {
        const F32 step = 0.2f;
        const S32 pixels = 90;
        F32 last = CVQuickPrefsHover::snap(-2.f, step, -2.f, 2.f);
        S32 changes = 0;
        for (S32 x = 1; x <= pixels; ++x)
        {
            const F32 raw = (F32)x / pixels * 4.f - 2.f;
            const F32 now = CVQuickPrefsHover::snap(raw, step, -2.f, 2.f);
            if (now != last)
            {
                ensure("one step at pixel " + std::to_string(x), fabsf(fabsf(now - last) - step) < 0.0001f);
                last = now;
                ++changes;
            }
        }
        ensure_equals("all steps, -2 to +2", changes, 20);
        ensure_equals("ends at +2", last, 2.f);
    }
}
