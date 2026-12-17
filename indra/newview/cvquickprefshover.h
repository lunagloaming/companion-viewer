/**
 * @file cvquickprefshover.h
 * @brief The hover height slider in Quick Preferences: a narrower range and even steps.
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

#ifndef CV_QUICKPREFSHOVER_H
#define CV_QUICKPREFSHOVER_H

#include "stdtypes.h"

class LLSliderCtrl;

// The Quick Preferences hover height slider used the server's full range (-3 to +3) with a step of 0.001 over
// about 90 pixels of travel, so each pixel dragged moved it by uneven amounts and it could not be brought back
// to exactly 0. Snapping to 0.02 over -2 to +2 (the release's attempt) still mapped 200 steps onto those pixels,
// so a pixel moved it by 0.04 or 0.06. Now the slider covers -2 to +2 in steps of CVQuickPrefsHoverStep (0.02),
// and moves one step per pixel dragged and per wheel tick (cvsliderstep.h), as the arrow keys do; the value is
// snapped to a whole number of steps. The Hover Height floater and the chat command keep the full range.
namespace CVQuickPrefsHover
{
    constexpr F32 LIMIT = 2.f;          // the slider's range is -LIMIT to +LIMIT, within the server's
    constexpr F32 MIN_STEP = 0.001f;
    constexpr F32 MAX_STEP = 1.f;

    // The step for a CVQuickPrefsHoverStep value, kept within MIN_STEP and MAX_STEP
    F32 step(F32 setting);

    // Decimal digits that show the step exactly (0.2: 1, 0.02: 2, 0.25: 2)
    S32 digits(F32 step);

    // The nearest whole number of steps from 0, within min and max
    F32 snap(F32 value, F32 step, F32 min, F32 max);

    // From FloaterQuickPrefs::postBuild: range, step and digits, given the server's limits
    void setUp(LLSliderCtrl* slider, F32 server_min, F32 server_max);

    // The slider's value snapped (from its move and commit callbacks)
    F32 value(const LLSliderCtrl* slider);
}

#endif // CV_QUICKPREFSHOVER_H
