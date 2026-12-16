/**
 * @file cvsoundcache.cpp
 * @brief Keeps decoded sounds (.dsf) within their share of the asset cache.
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

#include "cvsoundcache.h"

#include "fsyspath.h"
#include "lldir.h"
#include "llviewercontrol.h"

#include <algorithm>
#include <filesystem>
#include <vector>

namespace
{
    constexpr F32 MAX_PERCENT = 2.f;
    uintmax_t sMaxBytes = 0;
}

uintmax_t CVSoundCache::takeShare(uintmax_t asset_cache_bytes)
{
    const F32 percent = llclamp(gSavedSettings.getF32("CVSoundCachePercent"), 0.f, MAX_PERCENT);
    sMaxBytes = (uintmax_t)((F64)asset_cache_bytes * percent / 100.0);
    LL_INFOS("SoundCache") << "Decoded sounds may use " << sMaxBytes / (1024 * 1024) << " MB (" << percent
                           << "% of the asset cache)" << LL_ENDL;
    return asset_cache_bytes - sMaxBytes;
}

void CVSoundCache::trim()
{
    const std::string sound_dir = gDirUtilp->getExpandedFilename(LL_PATH_FS_SOUND_CACHE, "");
    const std::string cache_dir = gDirUtilp->getCacheDir();
    std::error_code ec;
    if (!std::filesystem::equivalent(fsyspath(sound_dir), fsyspath(cache_dir), ec) && !ec)
    {
        gDirUtilp->deleteFilesInDir(cache_dir, "*.dsf");
    }
    ec.clear();

    typedef std::pair<std::filesystem::file_time_type, std::pair<uintmax_t, std::filesystem::path>> file_info_t;
    std::vector<file_info_t> files;
    uintmax_t total = 0;
    for (std::filesystem::directory_iterator iter(fsyspath(sound_dir), ec), end; !ec && iter != end; iter.increment(ec))
    {
        const std::filesystem::path& path = iter->path();
        if (path.extension() != ".dsf" || !iter->is_regular_file(ec))
        {
            continue;
        }
        const uintmax_t size = iter->file_size(ec);
        if (ec)
        {
            continue;
        }
        const std::filesystem::file_time_type time = iter->last_write_time(ec);
        if (ec)
        {
            continue;
        }
        total += size;
        files.push_back({ time, { size, path } });
    }

    const uintmax_t before = total;
    S32 removed = 0;
    if (total > sMaxBytes)
    {
        // oldest decoded first; a sound deleted here is decoded again from the asset cache when it next plays
        std::sort(files.begin(), files.end());
        for (const file_info_t& file : files)
        {
            if (total <= sMaxBytes)
            {
                break;
            }
            if (std::filesystem::remove(file.second.second, ec) && !ec)
            {
                total -= file.second.first;
                ++removed;
            }
        }
    }
    LL_INFOS("SoundCache") << "Decoded sounds: " << files.size() << " files, " << before / (1024 * 1024) << " MB of "
                           << sMaxBytes / (1024 * 1024) << " MB allowed; removed " << removed << LL_ENDL;
}

void CVSoundCache::clear()
{
    LL_INFOS("SoundCache") << "Deleting every decoded sound" << LL_ENDL;
    gDirUtilp->deleteFilesInDir(gDirUtilp->getExpandedFilename(LL_PATH_FS_SOUND_CACHE, ""), "*.dsf");
}
