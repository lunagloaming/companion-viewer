/**
 * @file cvmissingasset_test.cpp
 * @brief Tests for the missing texture placeholder's waiting, retrying and pixels (cvmissingasset.h).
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

#include "../cvmissingasset.h"

#include <vector>

namespace tut
{
    struct missingasset_data
    {
    };
    typedef test_group<missingasset_data> missingasset_group;
    typedef missingasset_group::object missingasset_object;
    tut::missingasset_group missingasset_testgroup("CVMissingAsset");

    // A failed fetch is tried once more, only while the placeholder can be used
    template<> template<>
    void missingasset_object::test<1>()
    {
        ensure("first failure: once more", CVMissingAsset::retryOnce(true, 0));
        ensure("second failure: given up", !CVMissingAsset::retryOnce(true, 1));
        ensure("no placeholder: as before", !CVMissingAsset::retryOnce(false, 0));
    }

    // Waiting for a first image: given up on after the timeout, counted across gaps up to WANTED_GAP
    template<> template<>
    void missingasset_object::test<2>()
    {
        CVMissingAsset::NoImageWait wait;
        F64 now = 1000.0;
        ensure("starts", !wait.update(now, true, 240.f));
        for (S32 i = 0; i < 9; ++i)
        {
            now += 25.0; // the texture list reaches it every 25 seconds in a busy scene
            ensure("still waiting at " + std::to_string(now), !wait.update(now, true, 240.f));
        }
        now += 25.0; // 250 seconds
        ensure("given up", wait.update(now, true, 240.f));
        ensure_equals("waited", wait.waited(now), 250.0);
    }

    // A pause, an image, or no timeout starts the count again or never ends it
    template<> template<>
    void missingasset_object::test<3>()
    {
        CVMissingAsset::NoImageWait wait;
        wait.update(0.0, true, 240.f);
        wait.update(200.0, true, 240.f);        // a gap over 30 seconds: not wanted meanwhile
        ensure("counted again after a gap", !wait.update(220.0, true, 240.f) && wait.waited(220.0) < 30.0);

        // Not waiting from 100 to 120 seconds (an image came in): counted from 120, so given up only after 360
        CVMissingAsset::NoImageWait loading;
        for (F64 now = 0.0; now <= 360.0; now += 10.0)
        {
            const bool waiting = now < 100.0 || now > 120.0;
            ensure("counted again at " + std::to_string(now), !loading.update(now, waiting, 240.f));
        }
        ensure("given up after 240 seconds of waiting", loading.update(370.0, true, 240.f));

        CVMissingAsset::NoImageWait forever;
        for (F64 now = 0.0; now < 1000.0; now += 10.0)
        {
            ensure("timeout 0: never", !forever.update(now, true, 0.f));
        }
    }

    // The placeholder's pixels: channels copied, an alpha channel the image lacks is opaque
    template<> template<>
    void missingasset_object::test<4>()
    {
        const std::vector<U8> rgb = { 10, 20, 30, 40, 50, 60 };
        std::vector<U8> rgba(8, 0);
        CVMissingAsset::copyPixels(rgb.data(), 3, rgba.data(), 4, 2);
        ensure("RGBA", rgba == std::vector<U8>({ 10, 20, 30, 255, 40, 50, 60, 255 }));
        std::vector<U8> same(6, 0);
        CVMissingAsset::copyPixels(rgb.data(), 3, same.data(), 3, 2);
        ensure("RGB", same == rgb);
    }
}
