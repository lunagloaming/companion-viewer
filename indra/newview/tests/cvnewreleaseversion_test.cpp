/**
 * @file cvnewreleaseversion_test.cpp
 * @brief Tests for the new release notice's version check (cvnewreleaseversion.cpp).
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

#include "../cvnewrelease.h"

namespace
{
    LLSD release(const std::string& tag, bool draft = false)
    {
        return LLSD()
            .with("tag_name", tag)
            .with("draft", draft)
            .with("body", "Notes for " + tag)
            .with("html_url", "https://example.invalid/" + tag);
    }

    const std::vector<U64> THIS_BETA = { 7, 4, 0, 83300 };
}

namespace tut
{
    struct newrelease_data
    {
    };
    typedef test_group<newrelease_data> newrelease_group;
    typedef newrelease_group::object newrelease_object;
    tut::newrelease_group newrelease_testgroup("CVNewRelease");

    // The kind of build, its tags, and version numbers
    template<> template<>
    void newrelease_object::test<1>()
    {
        ensure_equals(CVNewRelease::kind("CompanionViewer-Nightly"), std::string("nightly"));
        ensure_equals(CVNewRelease::kind("CompanionViewer-Beta"), std::string("beta"));
        ensure_equals(CVNewRelease::kind("CompanionViewer"), std::string("release"));
        ensure_equals(CVNewRelease::tagPrefix("beta"), std::string("Companion_Beta_"));
        ensure_equals(CVNewRelease::tagPrefix("release"), std::string("Companion_Release_"));
        ensure_equals(CVNewRelease::tagPrefix("nightly"), std::string("Companion_Nightly_"));
        ensure("numbers", CVNewRelease::versionParts("7.4.0.83300") == std::vector<U64>({ 7, 4, 0, 83300 }));
        ensure("not a number", CVNewRelease::versionParts("7.4.0-rc1").empty());
        ensure("empty part", CVNewRelease::versionParts("7..0.1").empty());
    }

    // The first release of this kind in GitHub's list decides; drafts and other kinds are passed over
    template<> template<>
    void newrelease_object::test<2>()
    {
        const LLSD list = LLSD::emptyArray()
            .with(0, release("Companion_Nightly_7.5.0.90000"))
            .with(1, release("Companion_Beta_7.4.0.83400", true))
            .with(2, release("Companion_Beta_7.4.0.83350"))
            .with(3, release("Companion_Beta_7.4.0.83200"));
        const LLSD newest = CVNewRelease::newestRelease(list, "Companion_Beta_", THIS_BETA);
        ensure_equals(newest["tag"].asString(), std::string("Companion_Beta_7.4.0.83350"));
        ensure_equals(newest["version"].asString(), std::string("7.4.0.83350"));
        ensure_equals(newest["notes"].asString(), std::string("Notes for Companion_Beta_7.4.0.83350"));
        ensure("newer", newest["newer"].asBoolean());
    }

    // Up to date, older, a single release (GitHub's "latest"), and nothing of this kind
    template<> template<>
    void newrelease_object::test<3>()
    {
        ensure("the same: not newer", !CVNewRelease::newestRelease(LLSD::emptyArray().with(0, release("Companion_Beta_7.4.0.83300")),
                                                                    "Companion_Beta_", THIS_BETA)["newer"].asBoolean());
        ensure("older: not newer", !CVNewRelease::newestRelease(LLSD::emptyArray().with(0, release("Companion_Beta_7.3.9.99999")),
                                                                 "Companion_Beta_", THIS_BETA)["newer"].asBoolean());
        const LLSD latest = CVNewRelease::newestRelease(release("Companion_Release_7.4.1.84000"), "Companion_Release_", THIS_BETA);
        ensure("one release, newer", latest["newer"].asBoolean());
        ensure("none of this kind", CVNewRelease::newestRelease(LLSD::emptyArray().with(0, release("Companion_Nightly_7.5.0.1")),
                                                                "Companion_Beta_", THIS_BETA).isUndefined());
        ensure("a tag that isn't a version", CVNewRelease::newestRelease(LLSD::emptyArray().with(0, release("Companion_Beta_test")),
                                                                         "Companion_Beta_", THIS_BETA).isUndefined());
    }
}
