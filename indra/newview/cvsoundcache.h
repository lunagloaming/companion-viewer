/**
 * @file cvsoundcache.h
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

#ifndef CV_SOUNDCACHE_H
#define CV_SOUNDCACHE_H

#include <cstdint>

// Decoded sounds are kept in their own folder (LL_PATH_FS_SOUND_CACHE), but they don't get a cache size of
// their own: they take CVSoundCachePercent (1 by default, at most 2) percent of the asset cache size, and the
// asset cache gets the rest.
namespace CVSoundCache
{
    // Takes the sound cache's share out of the asset cache size (bytes) and returns what is left for assets.
    uintmax_t takeShare(uintmax_t asset_cache_bytes);

    // Deletes the oldest decoded sounds until they fit their share, and decoded sounds left loose in the cache
    // folder, where they went before they had a folder of their own.
    void trim();

    // Deletes every decoded sound (Clear Cache): they live in their own folder now, which clearing the files
    // in the cache folder no longer reaches.
    void clear();
}

#endif // CV_SOUNDCACHE_H
