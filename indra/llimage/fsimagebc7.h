/**
 * @file fsimagebc7.h
 * @brief BC7 compression of decoded textures, checked block by block.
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

#ifndef FS_IMAGEBC7_H
#define FS_IMAGEBC7_H

#include "stdtypes.h"
#include "llpointer.h"
#include "llrefcount.h"

#include <vector>

class LLImageRaw;

// A decoded texture and its mipmaps compressed to BC7: 4x4 texels in 16 bytes, a quarter of RGBA8.
// Made after the texture is shown, on FSBC7Compressor's threads; LLImageGL uploads the levels as they are. A texture BC7 would visibly
// harm (fine-grained normal maps, thin alpha lattices) is left uncompressed: every block is decoded
// back and compared with its source. A fully opaque texture may decode with alpha 254 here and there,
// so LLImageGL samples its alpha as exactly 1 (isOpaque).
class FSImageBC7 : public LLThreadSafeRefCount
{
public:
    struct Level
    {
        U32 width = 0;
        U32 height = 0;
        std::vector<U8> blocks;
    };

    // Compresses an RGB or RGBA image with its whole mipmap chain, down to 1x1. Returns null when the
    // image has another number of channels, or when BC7 would harm it.
    static LLPointer<FSImageBC7> compress(const LLImageRaw* raw);

    const std::vector<Level>& getLevels() const { return mLevels; }
    U32 getWidth() const { return mLevels.empty() ? 0 : mLevels[0].width; }
    U32 getHeight() const { return mLevels.empty() ? 0 : mLevels[0].height; }
    S32 getSourceComponents() const { return mSourceComponents; }
    bool isOpaque() const { return mOpaque; } // every source texel had alpha 255 (or the source had none)
    U64 getBytes() const;

    // Counted since the last call: textures compressed and left alone (and of those, how many because a
    // fully transparent or fully opaque texel moved too far, which would show as holes or specks),
    // microseconds spent on both (encoding and checking), and bytes saved against RGBA8 or RGB8 with mipmaps.
    struct Stats
    {
        U32 compressed = 0;
        U32 rejected = 0;
        U32 rejected_alpha = 0;
        U64 microseconds = 0;
        U64 bytes_saved = 0;
        U64 decode_microseconds = 0; // JPEG 2000 decoding on the same threads, to compare
        U32 skipped_backlog = 0;     // decoded while the compressor's copies were at their limit: never compressed
        U32 dropped = 0;             // queued, then dropped to make room: left uncompressed
        U64 peak_source_bytes = 0;   // the most the copies held at once (from creation, waiting for upload too)
        U64 source_bytes = 0;        // what they hold now
    };
    static Stats takeStats();
    static void addDecodeTime(U64 microseconds);

private:
    std::vector<Level> mLevels;
    S32 mSourceComponents = 0;
    bool mOpaque = false;
};

// Compresses decoded textures to BC7 after they are shown: a texture is uploaded uncompressed first, and
// swapped for its BC7 copy once that is ready (LLImageGL). A few threads do it, at a little below normal
// priority, so compressing never holds up decoding.
namespace FSBC7Compressor
{
    // Debug settings for testers (CVDebugBC7*), from the viewer at startup and when they change: the quality
    // check's limits, the copies' memory limit in MB, and the thread count (0: automatic; read when the
    // threads start). Any thread.
    void setLimits(S32 max_channel_error, F32 max_bad_block_share, S64 max_queued_mb, U32 threads);
    // Queues a copy of a decoded image; the returned id names the job (never 0).
    U64 queue(const LLPointer<LLImageRaw>& source);
    // A copy of a decoded image to queue once its texture is uploaded, counted against the copies' memory
    // limit for as long as it lives; null when the copies already hold as much as allowed. Any thread.
    LLPointer<LLImageRaw> makeSource(const LLImageRaw* decoded);
    // What every copy alive holds, in bytes. Any thread.
    S64 sourceBytes();
    // The job isn't wanted any more: its texture was replaced or freed. Any thread.
    void cancel(U64 id);
    // A finished job, if there is one: its id and the result (null when BC7 would harm the texture,
    // or when the job was dropped). For the main thread.
    bool takeResult(U64& id, LLPointer<FSImageBC7>& result);
    // Stops the threads; jobs not done are dropped.
    void shutdown();
}

#endif // FS_IMAGEBC7_H
