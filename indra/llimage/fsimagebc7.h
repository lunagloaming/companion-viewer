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

#include <functional>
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
    // Made from levels read back from the texture cache (largest first), or null if they don't form a
    // mipmap chain of whole BC7 blocks.
    static LLPointer<FSImageBC7> fromLevels(std::vector<Level>&& levels, S32 source_components, bool opaque);
    // Level 0 decoded to an image with the source's channels (3 or 4), as JPEG 2000 decoding would have
    // given it, or null.
    LLPointer<LLImageRaw> decodeToRaw() const;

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
        U32 cache_hits = 0;          // textures taken from the texture cache's BC7 copies instead of decoded
        U64 cache_microseconds = 0;  // reading and decoding those
        U32 cache_writes = 0;        // BC7 copies kept in the texture cache
    };
    static Stats takeStats();
    static void addDecodeTime(U64 microseconds);
    static void addCacheHit(U64 microseconds);
    static void addCacheWrite();

private:
    std::vector<Level> mLevels;
    S32 mSourceComponents = 0;
    bool mOpaque = false;
};

// The texture cache's BC7 copies (FSTextureCacheStore), handed to a decode by the texture fetcher. load
// returns the cached copy whose level 0 is at the given discard level, or null; store keeps a copy just
// made at that discard level, or with null notes that BC7 would harm the texture there; rejected says it
// was noted at this discard level or a blurrier one, so a copy isn't worth making. All run on worker threads.
struct FSBC7CacheHooks
{
    std::function<LLPointer<FSImageBC7>(S32 discard)> load;
    std::function<void(S32 discard, const LLPointer<FSImageBC7>& bc7)> store;
    std::function<bool(S32 discard)> rejected;
};

// Compresses decoded textures to BC7 after they are shown: a texture is uploaded uncompressed first, and
// swapped for its BC7 copy once that is ready (LLImageGL). A few threads do it, at a little below normal
// priority, so compressing never holds up decoding.
namespace FSBC7Compressor
{
    // Queues a copy of a decoded image; the returned id names the job (never 0).
    U64 queue(const LLPointer<LLImageRaw>& source);
    // A copy of a decoded image to queue once its texture is uploaded, counted against the copies' memory
    // limit for as long as it lives; null when the copies already hold as much as allowed. Any thread.
    // store, if set, is called on a compression thread with the result, so it can be cached (null when BC7
    // would harm the image).
    LLPointer<LLImageRaw> makeSource(const LLImageRaw* decoded,
                                     std::function<void(const LLPointer<FSImageBC7>&)> store = nullptr);
    // A BC7 copy that is ready already (read from the texture cache): answered as a finished job, so it is
    // swapped in the same way. The returned id names the job (never 0).
    U64 queueReady(const LLPointer<FSImageBC7>& bc7);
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
