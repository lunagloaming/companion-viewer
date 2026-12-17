/**
 * @file cvmissingasset.cpp
 * @brief Missing texture and material placeholders: the parts apart from the viewer.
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

#include "cvmissingasset.h"

bool CVMissingAsset::NoImageWait::update(F64 now, bool waiting, F32 timeout)
{
    // Not waiting, or a gap since the last update (the texture was not wanted meanwhile): start counting again
    if (!waiting || now - mLast > WANTED_GAP)
    {
        mSince = now;
    }
    mLast = now;
    return waiting && timeout > 0.f && now - mSince > timeout;
}

void CVMissingAsset::copyPixels(const U8* src, S32 src_components, U8* dst, S32 dst_components, S32 pixels)
{
    for (S32 i = 0; i < pixels; ++i)
    {
        for (S32 c = 0; c < dst_components; ++c)
        {
            dst[i * dst_components + c] = c < src_components ? src[i * src_components + c] : 255;
        }
    }
}
