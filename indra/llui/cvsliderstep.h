/**
 * @file cvsliderstep.h
 * @brief Sliders that move one increment per pixel dragged and per wheel tick.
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

#ifndef CV_SLIDERSTEP_H
#define CV_SLIDERSTEP_H

#include "stdtypes.h"

// A slider maps the mouse's position onto its range, so when the range holds more increments than the slider has
// pixels, each pixel dragged moves it by several increments, unevenly (the Quick Preferences hover height slider:
// 200 steps of 0.02 in about 90 pixels). With step per pixel on (LLSlider::setStepPerPixel), dragging moves it by
// exactly one increment per pixel the mouse moves, from where it was pressed (the thumb doesn't jump to the click),
// and each wheel tick moves it by one increment, which horizontal sliders otherwise ignore.
class CVSliderStep
{
public:
    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool enabled() const { return mEnabled; }

    // The mouse was pressed at this position (x, or y for a vertical slider) with the slider at this value
    void start(S32 position, F32 value)
    {
        mStartPosition = position;
        mStartValue = value;
    }

    // The value with the mouse at this position
    F32 dragged(S32 position, F32 increment) const
    {
        return mStartValue + (F32)(position - mStartPosition) * increment;
    }

    // The value after wheel clicks (positive: towards the user, down)
    static F32 wheeled(F32 value, S32 clicks, F32 increment)
    {
        return value - (F32)clicks * increment;
    }

private:
    bool mEnabled = false;
    S32 mStartPosition = 0;
    F32 mStartValue = 0.f;
};

#endif // CV_SLIDERSTEP_H
