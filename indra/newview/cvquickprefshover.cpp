/**
 * @file cvquickprefshover.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvquickprefshover.h"

#include "llsliderctrl.h"
#include "llviewercontrol.h"

#include <cmath>

F32 CVQuickPrefsHover::step(F32 setting)
{
    if (!std::isfinite(setting))
    {
        return 0.02f;
    }
    return llclamp(setting, MIN_STEP, MAX_STEP);
}

S32 CVQuickPrefsHover::digits(F32 step)
{
    for (S32 digits = 0; digits < 3; ++digits)
    {
        const F32 scaled = step * powf(10.f, (F32)digits);
        if (fabsf(scaled - roundf(scaled)) < 0.001f)
        {
            return digits;
        }
    }
    return 3;
}

F32 CVQuickPrefsHover::snap(F32 value, F32 step, F32 min, F32 max)
{
    // Whole steps from 0 (not from min), so 0 is always one of them; rounded once, so no float drift builds up
    F32 snapped = roundf(value / step) * step;
    if (snapped < min)
    {
        snapped = ceilf(min / step) * step;
    }
    else if (snapped > max)
    {
        snapped = floorf(max / step) * step;
    }
    // Clean up the float: 0.4, not 0.39999998
    const F32 scale = powf(10.f, (F32)digits(step));
    return roundf(snapped * scale) / scale;
}

void CVQuickPrefsHover::setUp(LLSliderCtrl* slider, F32 server_min, F32 server_max)
{
    static LLCachedControl<F32> step_setting(gSavedSettings, "CVQuickPrefsHoverStep", 0.02f);
    const F32 the_step = step(step_setting);
    // The ends are whole steps, so LLSlider (which counts steps from its minimum) lands on the same values
    slider->setMinValue(snap(llmax(server_min, -LIMIT), the_step, server_min, server_max));
    slider->setMaxValue(snap(llmin(server_max, LIMIT), the_step, server_min, server_max));
    slider->setIncrement(the_step);
    slider->setPrecision(digits(the_step));
    slider->setStepPerPixel(true); // one step per pixel dragged and per wheel tick, whatever the slider's width
}

F32 CVQuickPrefsHover::value(const LLSliderCtrl* slider)
{
    return snap(slider->getValueF32(), step(gSavedSettings.getF32("CVQuickPrefsHoverStep")),
                slider->getMinValue(), slider->getMaxValue());
}
