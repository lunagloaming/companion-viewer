/**
 * @file fsimagebc7.cpp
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

#include "linden_common.h"

#include "fsimagebc7.h"

#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_set>

#if LL_LINUX
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#elif LL_WINDOWS
#include "llwin32headers.h"
#endif

#include "llimage.h"

// bc7enc.h has no include guard and declares a global color_rgba: include it here only.
#include "bc7enc/bc7enc.h"
#include "bc7enc/bc7decomp.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <mutex>

namespace
{
    // A block is off when a channel of a texel is more than this far from its source...
    constexpr S32 MAX_CHANNEL_ERROR = 32;
    // ...or when the block's squared error is above that of 8 levels on every channel of every texel...
    constexpr U32 MAX_BLOCK_SQUARED_ERROR = 8 * 8 * 16 * 4;
    // ...or when a texel with alpha 0 or 255 moves further than this from it.
    constexpr S32 MAX_ALPHA_END_ERROR = 4;
    // A texture stays uncompressed when more than this share of its blocks (all levels) are off...
    constexpr F32 MAX_BAD_BLOCK_SHARE = 0.01f;
    // ...or when any texel with alpha 0 or 255 moves further than this: past an alpha mask's cutoff it
    // would be a hole or a speck, and in blending a visible haze where the texture is clear.
    constexpr S32 MAX_ALPHA_END_SPECK = 32;
    // Alpha weighs this much more than a colour channel in the encoder, for textures with alpha
    constexpr U32 ALPHA_WEIGHT = 4;

    std::atomic<U32> sCompressed{ 0 };
    std::atomic<U32> sRejected{ 0 };
    std::atomic<U32> sRejectedAlpha{ 0 };
    std::atomic<U64> sMicroseconds{ 0 };
    std::atomic<U64> sBytesSaved{ 0 };
    std::atomic<U64> sDecodeMicroseconds{ 0 };
    std::atomic<U32> sCacheHits{ 0 };
    std::atomic<U64> sCacheMicroseconds{ 0 };
    std::atomic<U32> sCacheWrites{ 0 };
    std::atomic<U32> sSkippedBacklog{ 0 };  // decoded while the copies were at their limit: no copy made
    std::atomic<U32> sDroppedJobs{ 0 };     // queued, then dropped to make room
    std::atomic<S64> sPeakSourceBytes{ 0 }; // the most the copies held at once
    std::once_flag sEncoderInit;

    // Halves an RGBA8 image with a 2x2 box filter; an odd edge repeats its last texel.
    void half_size(const std::vector<U8>& src, U32 width, U32 height, std::vector<U8>& dst, U32& dst_width, U32& dst_height)
    {
        dst_width = llmax(width / 2, 1U);
        dst_height = llmax(height / 2, 1U);
        dst.resize((size_t)dst_width * dst_height * 4);
        for (U32 y = 0; y < dst_height; ++y)
        {
            const U32 y0 = llmin(y * 2, height - 1);
            const U32 y1 = llmin(y * 2 + 1, height - 1);
            for (U32 x = 0; x < dst_width; ++x)
            {
                const U32 x0 = llmin(x * 2, width - 1);
                const U32 x1 = llmin(x * 2 + 1, width - 1);
                const U8* a = &src[((size_t)y0 * width + x0) * 4];
                const U8* b = &src[((size_t)y0 * width + x1) * 4];
                const U8* c = &src[((size_t)y1 * width + x0) * 4];
                const U8* d = &src[((size_t)y1 * width + x1) * 4];
                U8* out = &dst[((size_t)y * dst_width + x) * 4];
                for (S32 i = 0; i < 4; ++i)
                {
                    out[i] = (U8)((a[i] + b[i] + c[i] + d[i] + 2) / 4);
                }
            }
        }
    }

    U64 blocks_in(U32 width, U32 height)
    {
        return (U64)((width + 3) / 4) * ((height + 3) / 4);
    }

    struct BlockCheck
    {
        bool off = false;   // counts against MAX_BAD_BLOCK_SHARE
        bool speck = false; // rejects the texture
    };

    // Compares a decoded block with its source texels; texels past the level's edge are padding.
    // Colour where the source is fully transparent can't be seen and isn't compared; nor is alpha in
    // an opaque texture, which is sampled as exactly 1.
    BlockCheck check_block(const U8* block, const U8* source, U32 valid_x, U32 valid_y, bool opaque)
    {
        bc7decomp::color_rgba decoded[16];
        bc7decomp::unpack_bc7(block, decoded);

        BlockCheck check;
        S32 max_error = 0;
        U32 squared_error = 0;
        for (U32 py = 0; py < valid_y; ++py)
        {
            for (U32 px = 0; px < valid_x; ++px)
            {
                const U32 i = py * 4 + px;
                const U8 source_alpha = source[i * 4 + 3];
                const S32 first = (!opaque && source_alpha == 0) ? 3 : 0;
                const S32 last = opaque ? 3 : 4;
                for (S32 c = first; c < last; ++c)
                {
                    const S32 error = std::abs((S32)decoded[i].m_comps[c] - (S32)source[i * 4 + c]);
                    max_error = llmax(max_error, error);
                    squared_error += (U32)(error * error);
                }
                if (!opaque && (source_alpha == 0 || source_alpha == 255))
                {
                    const S32 error = std::abs((S32)decoded[i].m_comps[3] - (S32)source_alpha);
                    check.off |= error > MAX_ALPHA_END_ERROR;
                    check.speck |= error > MAX_ALPHA_END_SPECK;
                }
            }
        }
        check.off |= max_error > MAX_CHANNEL_ERROR || squared_error > MAX_BLOCK_SQUARED_ERROR;
        return check;
    }
}

U64 FSImageBC7::getBytes() const
{
    U64 bytes = 0;
    for (const Level& level : mLevels)
    {
        bytes += level.blocks.size();
    }
    return bytes;
}

LLPointer<FSImageBC7> FSImageBC7::fromLevels(std::vector<Level>&& levels, S32 source_components, bool opaque)
{
    if (levels.empty() || (source_components != 3 && source_components != 4))
    {
        return nullptr;
    }
    U32 width = levels[0].width;
    U32 height = levels[0].height;
    for (const Level& level : levels)
    {
        if (level.width != width || level.height != height || level.blocks.size() != (size_t)blocks_in(width, height) * 16)
        {
            return nullptr;
        }
        width = llmax(width / 2, 1U);
        height = llmax(height / 2, 1U);
    }
    LLPointer<FSImageBC7> image = new FSImageBC7;
    image->mLevels = std::move(levels);
    image->mSourceComponents = source_components;
    image->mOpaque = opaque;
    return image;
}

LLPointer<LLImageRaw> FSImageBC7::decodeToRaw() const
{
    if (mLevels.empty() || (mSourceComponents != 3 && mSourceComponents != 4))
    {
        return nullptr;
    }
    const Level& level = mLevels[0];
    LLPointer<LLImageRaw> raw = new LLImageRaw((U16)level.width, (U16)level.height, (S8)mSourceComponents);
    U8* out = raw->getData();
    if (!out)
    {
        return nullptr;
    }
    const U32 blocks_x = (level.width + 3) / 4;
    const U32 blocks_y = (level.height + 3) / 4;
    const S32 components = mSourceComponents;
    for (U32 by = 0; by < blocks_y; ++by)
    {
        for (U32 bx = 0; bx < blocks_x; ++bx)
        {
            bc7decomp::color_rgba decoded[16];
            bc7decomp::unpack_bc7(&level.blocks[((size_t)by * blocks_x + bx) * 16], decoded);
            const U32 valid_x = llmin(level.width - bx * 4, 4U);
            const U32 valid_y = llmin(level.height - by * 4, 4U);
            for (U32 y = 0; y < valid_y; ++y)
            {
                for (U32 x = 0; x < valid_x; ++x)
                {
                    const bc7decomp::color_rgba& texel = decoded[y * 4 + x];
                    U8* pixel = out + (((size_t)(by * 4 + y) * level.width) + bx * 4 + x) * components;
                    pixel[0] = texel.m_comps[0];
                    pixel[1] = texel.m_comps[1];
                    pixel[2] = texel.m_comps[2];
                    if (components == 4)
                    {
                        pixel[3] = mOpaque ? 255 : texel.m_comps[3]; // as sampled (GL_TEXTURE_SWIZZLE_A)
                    }
                }
            }
        }
    }
    return raw;
}

FSImageBC7::Stats FSImageBC7::takeStats()
{
    Stats stats;
    stats.compressed = sCompressed.exchange(0);
    stats.rejected = sRejected.exchange(0);
    stats.rejected_alpha = sRejectedAlpha.exchange(0);
    stats.microseconds = sMicroseconds.exchange(0);
    stats.bytes_saved = sBytesSaved.exchange(0);
    stats.decode_microseconds = sDecodeMicroseconds.exchange(0);
    stats.skipped_backlog = sSkippedBacklog.exchange(0);
    stats.cache_hits = sCacheHits.exchange(0);
    stats.cache_microseconds = sCacheMicroseconds.exchange(0);
    stats.cache_writes = sCacheWrites.exchange(0);
    stats.dropped = sDroppedJobs.exchange(0);
    stats.peak_source_bytes = (U64)llmax(sPeakSourceBytes.exchange(0), (S64)0);
    stats.source_bytes = (U64)llmax(FSBC7Compressor::sourceBytes(), (S64)0);
    return stats;
}

void FSImageBC7::addDecodeTime(U64 microseconds)
{
    sDecodeMicroseconds += microseconds;
}

void FSImageBC7::addCacheHit(U64 microseconds)
{
    ++sCacheHits;
    sCacheMicroseconds += microseconds;
}

void FSImageBC7::addCacheWrite()
{
    ++sCacheWrites;
}

LLPointer<FSImageBC7> FSImageBC7::compress(const LLImageRaw* raw)
{
    if (!raw || !raw->getData())
    {
        return nullptr;
    }
    const S32 components = raw->getComponents();
    U32 width = raw->getWidth();
    U32 height = raw->getHeight();
    if ((components != 3 && components != 4) || !width || !height)
    {
        return nullptr;
    }

    std::call_once(sEncoderInit, bc7enc_compress_block_init);
    const auto start = std::chrono::steady_clock::now();

    // Level 0 as RGBA8; RGB gets an opaque alpha
    std::vector<U8> pixels((size_t)width * height * 4);
    const U8* src = raw->getData();
    bool opaque = true;
    for (size_t i = 0, n = (size_t)width * height; i < n; ++i)
    {
        pixels[i * 4 + 0] = src[i * components + 0];
        pixels[i * 4 + 1] = src[i * components + 1];
        pixels[i * 4 + 2] = src[i * components + 2];
        pixels[i * 4 + 3] = components == 4 ? src[i * components + 3] : 255;
        opaque &= pixels[i * 4 + 3] == 255;
    }

    // Linear weights: these textures hold colours, normals and masks alike, and the check measures
    // each channel on its own. Each block is first encoded quickly, with mode 6 (and mode 5 for alpha):
    // most pass the check. Only blocks that don't are encoded again with every mode and partition.
    bc7enc_compress_block_params full;
    bc7enc_compress_block_params_init(&full);
    bc7enc_compress_block_params_init_linear_weights(&full);
    if (!opaque)
    {
        full.m_weights[3] = ALPHA_WEIGHT;
    }
    bc7enc_compress_block_params quick = full;
    quick.m_mode_mask = (1 << 6) | (1 << 5);
    quick.m_max_partitions = 0;

    U64 total_blocks = 0;
    for (U32 w = width, h = height;; w = llmax(w / 2, 1U), h = llmax(h / 2, 1U))
    {
        total_blocks += blocks_in(w, h);
        if (w == 1 && h == 1)
        {
            break;
        }
    }
    const U64 allowed_bad_blocks = (U64)(total_blocks * MAX_BAD_BLOCK_SHARE);

    LLPointer<FSImageBC7> image = new FSImageBC7;
    image->mSourceComponents = components;
    image->mOpaque = opaque;
    U64 source_bytes = 0;
    U64 bad_blocks = 0;
    bool specks = false;
    std::vector<U8> next;

    while (!specks && bad_blocks <= allowed_bad_blocks)
    {
        Level level;
        level.width = width;
        level.height = height;
        const U32 blocks_x = (width + 3) / 4;
        const U32 blocks_y = (height + 3) / 4;
        level.blocks.resize((size_t)blocks_x * blocks_y * 16);
        source_bytes += (U64)width * height * components;

        for (U32 by = 0; by < blocks_y && !specks && bad_blocks <= allowed_bad_blocks; ++by)
        {
            for (U32 bx = 0; bx < blocks_x; ++bx)
            {
                // The block's texels; past an edge of a small level, the last row or column repeats
                U8 block_pixels[16 * 4];
                for (U32 py = 0; py < 4; ++py)
                {
                    const U32 y = llmin(by * 4 + py, height - 1);
                    for (U32 px = 0; px < 4; ++px)
                    {
                        const U32 x = llmin(bx * 4 + px, width - 1);
                        memcpy(&block_pixels[(py * 4 + px) * 4], &pixels[((size_t)y * width + x) * 4], 4);
                    }
                }

                U8* block = &level.blocks[((size_t)by * blocks_x + bx) * 16];
                const U32 valid_x = llmin(width - bx * 4, 4U);
                const U32 valid_y = llmin(height - by * 4, 4U);
                bc7enc_compress_block(block, block_pixels, &quick);
                BlockCheck check = check_block(block, block_pixels, valid_x, valid_y, opaque);
                if (check.off)
                {
                    bc7enc_compress_block(block, block_pixels, &full);
                    check = check_block(block, block_pixels, valid_x, valid_y, opaque);
                }
                if (check.off)
                {
                    ++bad_blocks;
                }
                if (check.speck)
                {
                    specks = true;
                    break;
                }
            }
        }

        image->mLevels.push_back(std::move(level));
        if (width == 1 && height == 1)
        {
            break;
        }
        U32 next_width, next_height;
        half_size(pixels, width, height, next, next_width, next_height);
        pixels.swap(next);
        width = next_width;
        height = next_height;
    }

    const U64 microseconds = (U64)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    sMicroseconds += microseconds;

    if (specks || bad_blocks > allowed_bad_blocks)
    {
        ++sRejected;
        if (specks)
        {
            ++sRejectedAlpha;
        }
        return nullptr;
    }

    ++sCompressed;
    const U64 bytes = image->getBytes();
    if (source_bytes > bytes)
    {
        sBytesSaved += source_bytes - bytes;
    }
    return image;
}

//-----------------------------------------------------------------------------
// FSBC7Compressor
//-----------------------------------------------------------------------------

namespace
{
    // Jobs left waiting this long behind the others are stale: the oldest are dropped
    constexpr size_t MAX_QUEUED_JOBS = 1024;
    // Each copy is a full uncompressed image, alive from decoding until it is compressed or dropped: queued,
    // and before that waiting for its texture's upload. Past this much in all, decoding stops making copies
    // (makeSource) and the oldest queued jobs are dropped, so a backlog after a teleport can't fill memory.
    constexpr S64 MAX_SOURCE_BYTES = 256LL * 1024 * 1024;

    // Every copy alive, counted from creation to destruction; read without a lock
    std::atomic<S64> sSourceBytes{ 0 };

    // A decoded image's copy for the compressor that counts itself in sSourceBytes while it lives
    class BC7SourceImage : public LLImageRaw
    {
    public:
        BC7SourceImage(const LLImageRaw* decoded, std::function<void(const LLPointer<FSImageBC7>&)> store)
        :   LLImageRaw(decoded->getData(), decoded->getWidth(), decoded->getHeight(), decoded->getComponents()),
            mStore(std::move(store))
        {
            mCountedBytes = getData() ? (S64)getDataSize() : 0;
            const S64 now = (sSourceBytes += mCountedBytes);
            S64 peak = sPeakSourceBytes.load();
            while (now > peak && !sPeakSourceBytes.compare_exchange_weak(peak, now))
            {
            }
        }

    protected:
        ~BC7SourceImage() override
        {
            sSourceBytes -= mCountedBytes;
        }

    public:
        // Keeps the finished copy in the texture cache, if asked to
        std::function<void(const LLPointer<FSImageBC7>&)> mStore;

    private:
        S64 mCountedBytes = 0;
    };

    struct CompressJob
    {
        U64 id = 0;
        LLPointer<LLImageRaw> source;
    };

    struct CompressResult
    {
        U64 id = 0;
        LLPointer<FSImageBC7> bc7;
    };

    // Never destroyed, like LLImageGL's job list: textures held by globals are destroyed after these
    // would be, and still cancel their jobs
    std::mutex& sCompressMutex = *new std::mutex;
    std::condition_variable& sCompressWake = *new std::condition_variable;
    std::deque<CompressJob>& sCompressJobs = *new std::deque<CompressJob>;
    std::deque<CompressResult>& sCompressResults = *new std::deque<CompressResult>;
    std::unordered_set<U64>& sCompressingJobs = *new std::unordered_set<U64>; // taken by a thread, not yet in the results
    std::unordered_set<U64>& sCancelledJobs = *new std::unordered_set<U64>;   // of those, the ones whose result is to be dropped
    std::vector<std::thread>& sCompressThreads = *new std::vector<std::thread>;
    U64 sNextJobId = 1;
    bool sCompressStopping = false;

    // A little below normal: compressing gives way to decoding and the main thread, but is never starved
    void lowerThreadPriority()
    {
#if LL_LINUX
        const id_t tid = (id_t)syscall(SYS_gettid);
        errno = 0;
        const int nice_now = getpriority(PRIO_PROCESS, tid);
        if (errno == 0)
        {
            setpriority(PRIO_PROCESS, tid, llmin(nice_now + 2, 19));
        }
#elif LL_WINDOWS
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    }

    void compressThread()
    {
        lowerThreadPriority();
        std::unique_lock<std::mutex> lock(sCompressMutex);
        while (true)
        {
            sCompressWake.wait(lock, [] { return sCompressStopping || !sCompressJobs.empty(); });
            if (sCompressStopping)
            {
                return;
            }
            CompressJob job = std::move(sCompressJobs.front());
            sCompressJobs.pop_front();
            CompressResult result;
            result.id = job.id;
            sCompressingJobs.insert(job.id);
            lock.unlock();
            result.bc7 = FSImageBC7::compress(job.source);
            {
                // The result, or null when BC7 would harm the image: the cache remembers that too
                const BC7SourceImage* source = dynamic_cast<const BC7SourceImage*>(job.source.get());
                if (source && source->mStore)
                {
                    source->mStore(result.bc7);
                }
            }
            job.source = nullptr;
            lock.lock();
            sCompressingJobs.erase(job.id);
            if (sCancelledJobs.erase(job.id) != 0)
            {
                result.bc7 = nullptr;
            }
            sCompressResults.push_back(std::move(result));
        }
    }
}

U64 FSBC7Compressor::queue(const LLPointer<LLImageRaw>& source)
{
    std::lock_guard<std::mutex> lock(sCompressMutex);
    if (sCompressStopping)
    {
        return 0;
    }
    if (sCompressThreads.empty())
    {
        const U32 count = llclamp(std::thread::hardware_concurrency() / 4, 1U, 4U);
        for (U32 i = 0; i < count; ++i)
        {
            sCompressThreads.emplace_back(compressThread);
        }
    }
    // The new copy is already counted (since its decoding); dropping a job frees its copy at once
    while (!sCompressJobs.empty() && (sCompressJobs.size() >= MAX_QUEUED_JOBS || sSourceBytes > MAX_SOURCE_BYTES))
    {
        sCompressResults.push_back({ sCompressJobs.front().id, nullptr });
        sCompressJobs.pop_front();
        ++sDroppedJobs;
    }
    const U64 id = sNextJobId++;
    sCompressJobs.push_back({ id, source });
    sCompressWake.notify_one();
    return id;
}

void FSBC7Compressor::cancel(U64 id)
{
    if (id == 0)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(sCompressMutex);
    for (auto it = sCompressJobs.begin(); it != sCompressJobs.end(); ++it)
    {
        if (it->id == id)
        {
            // Not started: answered at once, so the image copy is freed now
            sCompressResults.push_back({ id, nullptr });
            sCompressJobs.erase(it);
            return;
        }
    }
    // Being compressed: its result is dropped when done. Already done (its result waiting or taken): nothing
    // to do, the caller no longer knows the id.
    if (sCompressingJobs.count(id) != 0)
    {
        sCancelledJobs.insert(id);
    }
}

LLPointer<LLImageRaw> FSBC7Compressor::makeSource(const LLImageRaw* decoded,
                                                  std::function<void(const LLPointer<FSImageBC7>&)> store)
{
    if (!decoded || !decoded->getData())
    {
        return nullptr;
    }
    const S64 bytes = (S64)decoded->getWidth() * decoded->getHeight() * decoded->getComponents();
    if (sSourceBytes + bytes > MAX_SOURCE_BYTES)
    {
        ++sSkippedBacklog;
        return nullptr;
    }
    LLPointer<LLImageRaw> copy = new BC7SourceImage(decoded, std::move(store));
    if (!copy->getData())
    {
        return nullptr;
    }
    return copy;
}

U64 FSBC7Compressor::queueReady(const LLPointer<FSImageBC7>& bc7)
{
    std::lock_guard<std::mutex> lock(sCompressMutex);
    if (sCompressStopping || bc7.isNull())
    {
        return 0;
    }
    const U64 id = sNextJobId++;
    sCompressResults.push_back({ id, bc7 });
    return id;
}

S64 FSBC7Compressor::sourceBytes()
{
    return sSourceBytes;
}

bool FSBC7Compressor::takeResult(U64& id, LLPointer<FSImageBC7>& result)
{
    std::lock_guard<std::mutex> lock(sCompressMutex);
    if (sCompressResults.empty())
    {
        return false;
    }
    id = sCompressResults.front().id;
    result = sCompressResults.front().bc7;
    sCompressResults.pop_front();
    return true;
}

void FSBC7Compressor::shutdown()
{
    std::vector<std::thread> threads;
    {
        std::lock_guard<std::mutex> lock(sCompressMutex);
        sCompressStopping = true;
        threads.swap(sCompressThreads);
    }
    sCompressWake.notify_all();
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    std::lock_guard<std::mutex> lock(sCompressMutex);
    sCompressJobs.clear();
    sCompressResults.clear();
    sCompressingJobs.clear();
    sCancelledJobs.clear();
}
