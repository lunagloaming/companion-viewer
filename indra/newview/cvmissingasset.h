/**
 * @file cvmissingasset.h
 * @brief Missing texture and material placeholders: textures and PBR materials that fail to load are shown as placeholders.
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

#ifndef CV_MISSINGASSET_H
#define CV_MISSINGASSET_H

#include "stdtypes.h"

#include <string>

class LLFetchedGLTFMaterial;
class LLUUID;

// A texture fetch that fails is tried once more after RETRY_DELAY seconds. If it fails again, or a wanted texture
// gets no image at all for CVMissingTextureTimeout seconds (240 by default), the texture shows
// skins/default/textures/missing_texture_placeholder.png and everything using it carries on as if it had loaded.
// Oversized and unusable images get the placeholder too. Map tiles are left out: empty regions have none.
// A rebake fetches a bake showing the placeholder again, and texture refresh does the same for any texture.
// CVMissingTexturePlaceholder off restores the old behaviour.
//
// A PBR material asset that cannot be fetched or decoded becomes a matte grey material (no textures, not
// metallic) and is treated as loaded, so faces, overrides and terrain carry on. CVMissingMaterialPlaceholder off
// restores the old behaviour.
//
// The log (tags MissingTexture, MissingMaterial; cvmissingassetlog.h) lists every face using what was given up on.
// The members LLViewerFetchedTexture gets for this are defined in cvmissingassetplaceholder.cpp.
namespace CVMissingAsset
{
    constexpr F32 RETRY_DELAY = 15.f;   // seconds before a failed fetch is tried again
    constexpr F64 WANTED_GAP = 30.0;    // a longer gap between fetch updates means the texture was not wanted meanwhile

    // A failed fetch: tried once more (true), or given up on
    inline bool retryOnce(bool can_use_placeholder, U32 failures)
    {
        return can_use_placeholder && failures == 0;
    }

    // How long a wanted texture has waited for its first image. In busy scenes the texture list reaches each
    // texture less often, so gaps up to WANTED_GAP between updates don't restart the count.
    class NoImageWait
    {
    public:
        // At each fetch update: true once it has waited longer than timeout seconds (0: never)
        bool update(F64 now, bool waiting, F32 timeout);
        F64 waited(F64 now) const { return now - mSince; }

    private:
        F64 mSince = 0.0;
        F64 mLast = 0.0;
    };

    // The placeholder's pixels for a texture with dst_components channels: channels the image lacks are opaque
    void copyPixels(const U8* src, S32 src_components, U8* dst, S32 dst_components, S32 pixels);

    // A PBR material that could not be loaded: made the grey placeholder and logged (true), unless
    // CVMissingMaterialPlaceholder is off (false: as before). In cvmissingassetplaceholder.cpp.
    bool materialGivenUp(const LLUUID& id, LLFetchedGLTFMaterial* material, const std::string& reason);
}

#endif // CV_MISSINGASSET_H
