/**
 * @file cvavatarcache.h
 * @brief Remembers how avatars looked when last seen (avatarcache/ beside the object cache).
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

#ifndef CV_AVATARCACHE_H
#define CV_AVATARCACHE_H

#include "llsd.h"
#include "lluuid.h"

#include <cstdint>
#include <map>
#include <string>

class LLVOAvatar;

// No viewer keeps avatars or their attachments on disk: after every login the region sends each person and
// everything they wear again, at its own pace, and they show as clouds until it has. This remembers, per
// avatar, how they looked when last seen: appearance (visual parameters, bakes, outfit version), the
// region's attachment list, every prim they wear as a compressed object update (CVObjectSnapshot), and their
// animations.
//
// Recording only, so far (CVCacheAvatars): once an avatar is complete, it is written to
// avatarcache/<avatar id>.llsd, again when it changes (30 s after the last change), and a remembered avatar
// seen again is compared with what the region sends (tag AvatarCache), to learn how often the memory is
// right before anything is shown from it. Only reading avatars and prims happens on the main thread, one
// avatar snapshot a frame at most; reading, comparing, checking and writing records run on the "General"
// worker threads. The cache takes CVAvatarCachePercent of the asset cache size,
// and avatars not seen for CVAvatarCacheDays are dropped.
namespace CVAvatarCache
{
    // At cache setup: takes the avatar cache's share out of the asset cache size (bytes), returns what is left
    // for assets, trims the cache and starts watching avatars.
    uintmax_t setup(uintmax_t asset_cache_bytes);

    // Forgets every avatar (Clear Cache).
    void clear();
}

#endif // CV_AVATARCACHE_H
