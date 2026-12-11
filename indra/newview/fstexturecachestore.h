/**
 * @file fstexturecachestore.h
 * @brief A texture cache with one file per texture, shared by every running viewer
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

#ifndef FS_TEXTURECACHESTORE_H
#define FS_TEXTURECACHESTORE_H

#include "fsimagebc7.h"
#include "llimage.h"
#include "llmutex.h"
#include "lluuid.h"

#include <atomic>
#include <thread>
#include <unordered_set>

// Linden Lab's texture cache keeps the first 600 bytes of every texture in one slotted file, an index of
// the slots, and a slotted file of 16x16 previews. Each viewer holds the index in memory, so two viewers
// sharing it overwrite each other's slots. Here each texture is one file named by its id, holding the
// preview and all the data received so far, written to a temporary name and renamed into place. Any
// number of viewers can read and write the same folder: they only ever see whole files, and two viewers
// writing the same texture write the same bytes.
//
// <folder>/<first two hex digits of the id>/<id>.tex:
//   FileHeader, then the preview (w * h * c bytes, at most 1 KB), then data_size bytes of the image as
//   received (J2C), of an image of image_size bytes in all.
//
// <folder>/<first two hex digits of the id>/<id>.bc7, beside it once the texture has been compressed to BC7:
//   BC7Header, then a BC7LevelInfo per mipmap level and the levels' blocks, both smallest level first, so
//   a blurrier copy is a prefix of the file. A decode at a discard level the copy covers takes the image
//   from here instead of decoding the J2C data (FSBC7CacheHooks).
//
// The size limit is kept by deleting the files used least recently (by modification time, refreshed when
// a file is read) on a background thread, which also counts the folder at startup. Deleting a file another
// viewer is about to read only makes it a cache miss there.
class FSTextureCacheStore
{
public:
    FSTextureCacheStore() = default;
    ~FSTextureCacheStore();

    // Main thread, before any other call. Creates the folders and starts counting what is there.
    void init(const std::string& dir, S64 max_bytes, bool read_only);
    // Main thread: stops the background thread.
    void shutdown();
    bool isInitialized() const { return !mDir.empty(); }

    // Any thread. Reads up to size bytes (all when size <= 0) of the image data from offset. Returns false
    // when the texture isn't cached or holds no data past offset; corrupt is set when the file is unusable
    // and should be removed.
    bool read(const LLUUID& id, S32 offset, S32 size, U8*& data, S32& data_size, S32& image_size, bool& corrupt);
    // Any thread. Stores the first data_size bytes of an image of image_size bytes, and a preview made
    // from raw (decoded at discard_level). Keeps what is cached when it already holds as much.
    bool write(const LLUUID& id, const U8* data, S32 data_size, S32 image_size, const LLPointer<LLImageRaw>& raw,
               S32 discard_level);
    // Main thread: the preview, or null. Only opens files known to exist, once the folder has been counted.
    LLPointer<LLImageRaw> readPreview(const LLUUID& id, S32& discard_level);
    bool remove(const LLUUID& id);
    // Any thread. The BC7 copy with its level 0 at discard_level, or null when there is none that sharp.
    LLPointer<FSImageBC7> readBC7(const LLUUID& id, S32 discard_level);
    // Any thread. Keeps a BC7 copy made at discard_level, unless one at least as sharp is cached. A copy at
    // full resolution, which a decode can always use (a power-of-two size), replaces the J2C data: the
    // texture's file keeps its preview and only the J2C header (the first J2C_HEADER_BYTES), which the
    // fetcher still reads for the image's size.
    void writeBC7(const LLUUID& id, S32 discard_level, const LLPointer<FSImageBC7>& bc7);
    // Any thread. A BC7 copy at discard_level or sharper is cached (only its header is read).
    bool hasBC7(const LLUUID& id, S32 discard_level);
    // Any thread. BC7 was found to harm the texture at discard_level or a blurrier one: writeBC7() with a
    // null copy notes that in the .bc7 file, as a header with no levels (a real copy replaces it).
    bool isBC7Rejected(const LLUUID& id, S32 discard_level);
    static constexpr S32 J2C_HEADER_BYTES = 600; // LLTextureCache's TEXTURE_CACHE_ENTRY_SIZE
    // Deletes every cached texture (Clear Cache).
    void removeAll();

    bool contains(const LLUUID& id);
    S64 getUsage() const { return mUsage; }
    S64 getMaxUsage() const { return mMaxBytes; }
    U32 getEntries();

    // Deletes a folder of Linden Lab's old texture cache in the background (renamed out of the way first).
    void removeOldCacheDir(const std::string& dir);

private:
    struct FileHeader
    {
        char magic[4];
        U32 version;
        S32 image_size;
        S32 data_size;
        S32 preview_width;
        S32 preview_height;
        S32 preview_components;
        S32 preview_discard;
    };
    static constexpr U32 FORMAT_VERSION = 1;
    struct BC7Header
    {
        char magic[4];
        U32 version;
        S32 discard;            // the discard level of the largest level
        S32 source_components;  // 3 or 4
        S32 opaque;
        S32 level_count;        // 0: BC7 harms the texture at this discard level (no copy)
    };
    struct BC7LevelInfo
    {
        U32 width;
        U32 height;
        U32 bytes;
    };
    static constexpr U32 BC7_FORMAT_VERSION = 1;
    std::string getBC7FileName(const LLUUID& id) const;
    // Reads and checks a BC7 file's header and level table (smallest level first)
    bool readBC7Header(LLFILE* fp, S64 file_size, BC7Header& header, std::vector<BC7LevelInfo>& levels);
    static constexpr S32 MAX_PREVIEW_BYTES = 16 * 16 * 4;

    std::string getFileName(const LLUUID& id) const;
    bool readHeader(LLFILE* fp, S64 file_size, FileHeader& header);
    void dropJ2CData(const LLUUID& id); // keeps the preview and the J2C header
    void noteStored(const LLUUID& id, S64 old_size, S64 new_size, bool texture_file = true);
    void startBackgroundWork(bool count_first);
    void stopBackgroundWork(); // waits for it; new work can be started again afterwards
    void backgroundWork(bool count_first);
    void count();              // background thread: what the folder holds, and stale temporary files
    void scanAndTrim();        // background thread: the real total, and the oldest files deleted if over the limit
    void deleteOldDir(const std::string& dir); // background thread: file by file, so quitting isn't held up

    std::string mDir;
    S64 mMaxBytes = 0;
    bool mReadOnly = false;

    LLMutex mKnownMutex;
    std::unordered_set<LLUUID> mKnown; // files this viewer has seen or written
    std::atomic<bool> mCounted{ false }; // the startup count has finished (mKnown is complete then)
    std::atomic<S64> mUsage{ 0 };

    LLMutex mThreadMutex;
    std::thread mThread;
    std::atomic<bool> mBusy{ false };
    std::atomic<bool> mStopping{ false };
    std::atomic<F64> mLastScan{ 0.0 }; // LLTimer::getTotalSeconds() of the last count or trim
    std::vector<std::string> mOldCacheDirs; // guarded by mThreadMutex
};

#endif // FS_TEXTURECACHESTORE_H
