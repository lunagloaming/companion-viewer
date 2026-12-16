/**
 * @file cvobjectsnapshot.h
 * @brief Packs an object's current state as a compressed object update, the format the object cache replays.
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

#ifndef CV_OBJECTSNAPSHOT_H
#define CV_OBJECTSNAPSHOT_H

#include "llsd.h"

class LLViewerObject;

// The region sends attachments as plain full object updates, which nothing caches. This packs a volume
// object's current state the way the region packs a compressed full update (ID, local ID, PCode, State, CRC,
// ... volume parameters, texture entries), so it can later be applied with
// processUpdateMessage(NULL, ..., OUT_FULL_CACHED, dp) like an object cache entry. Particles, attached
// sounds and media URLs are left out: a remembered avatar shows its looks, not its effects.
class CVObjectSnapshot
{
public:
    // The packed update, or an undefined LLSD if the object can't be packed (not a volume, no volume yet).
    static LLSD pack(LLViewerObject* object);

    // Reads a packed update back field by field, in the order the compressed reader does, and checks that
    // it ends exactly at the end of the data.
    static bool verify(const LLSD::Binary& data);
};

#endif // CV_OBJECTSNAPSHOT_H
