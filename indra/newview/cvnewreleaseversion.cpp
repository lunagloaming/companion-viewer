/**
 * @file cvnewreleaseversion.cpp
 * @brief New release notice: which published release is newest, and whether it is newer than this viewer.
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

#include "cvnewrelease.h"

#include "llsdutil.h"

namespace
{
    constexpr char RELEASE_PREFIX[] = "Companion_Release_";
    constexpr char NIGHTLY_PREFIX[] = "Companion_Nightly_";
    constexpr char BETA_PREFIX[] = "Companion_Beta_";
}

std::string CVNewRelease::kind(const std::string& channel)
{
    if (channel.find("Nightly") != std::string::npos)
    {
        return "nightly";
    }
    if (channel.find("Beta") != std::string::npos)
    {
        return "beta";
    }
    return "release";
}

std::string CVNewRelease::tagPrefix(const std::string& kind)
{
    return kind == "release" ? RELEASE_PREFIX : kind == "beta" ? BETA_PREFIX : NIGHTLY_PREFIX;
}

std::vector<U64> CVNewRelease::versionParts(const std::string& version)
{
    std::vector<U64> parts;
    // Every dot splits, so an empty part ("7..0.1") is seen and refused
    std::string::size_type start = 0;
    while (start <= version.size())
    {
        const std::string::size_type dot = version.find('.', start);
        const std::string part = version.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        start = dot == std::string::npos ? version.size() + 1 : dot + 1;
        if (part.empty() || part.find_first_not_of("0123456789") != std::string::npos || part.size() > 18)
        {
            return {};
        }
        parts.push_back(std::stoull(part));
    }
    return parts;
}

LLSD CVNewRelease::newestRelease(const LLSD& releases, const std::string& prefix, const std::vector<U64>& current)
{
    // GitHub lists the newest first; "latest" gives a single release, not a list
    const LLSD list = releases.isArray() ? releases : LLSD::emptyArray().with(0, releases);
    for (const LLSD& release : llsd::inArray(list))
    {
        const std::string tag = release["tag_name"].asString();
        if (release["draft"].asBoolean() || !tag.starts_with(prefix))
        {
            continue;
        }
        const std::string version = tag.substr(prefix.size());
        const std::vector<U64> parts = versionParts(version);
        if (parts.size() != current.size())
        {
            continue;
        }
        return LLSD()
            .with("tag", tag)
            .with("version", version)
            .with("notes", release["body"].asString())
            .with("url", release["html_url"].asString())
            .with("newer", parts > current);
    }
    return LLSD();
}
