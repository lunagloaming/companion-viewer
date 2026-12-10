/**
 * @file fstexturecachestore.cpp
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

#include "llviewerprecompiledheaders.h"

#include "fstexturecachestore.h"

#include "lldir.h"
#include "llfile.h"
#include "llthread.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <vector>

namespace
{
    constexpr char MAGIC[4] = { 'C', 'V', 'T', 'C' };
    // Trimming starts above the limit and stops at this share of it, so it doesn't run for every write
    constexpr F64 TRIM_LOW_WATER = 0.8;
    // A file read is marked as used again at most this often (each mark is a write to the file system)
    constexpr auto TOUCH_INTERVAL = std::chrono::hours(1);
    // A temporary file this old was left by a viewer that stopped mid-write
    constexpr auto STALE_TEMP_AGE = std::chrono::hours(1);
    const char* const HEX = "0123456789abcdef";

    S64 file_size_of(LLFILE* fp)
    {
        if (fseek(fp, 0, SEEK_END) != 0)
        {
            return -1;
        }
        const long size = ftell(fp);
        if (fseek(fp, 0, SEEK_SET) != 0)
        {
            return -1;
        }
        return (S64)size;
    }

    void touch_if_old(const std::filesystem::path& path)
    {
        std::error_code ec;
        const auto now = std::filesystem::file_time_type::clock::now();
        const auto last = std::filesystem::last_write_time(path, ec);
        if (!ec && now - last > TOUCH_INTERVAL)
        {
            std::filesystem::last_write_time(path, now, ec);
        }
    }

    // The 16x16 (or smaller) preview shown before a texture is decoded, made as Linden Lab's
    // writeToFastCache() makes it. Returns false when the image can't give one.
    bool make_preview(const LLPointer<LLImageRaw>& source, S32 discard_level, std::vector<U8>& pixels,
                      S32& width, S32& height, S32& components, S32& preview_discard, S32 max_bytes)
    {
        if (source.isNull())
        {
            return false;
        }
        LLImageDataSharedLock lock(source);
        if (source->isBufferInvalid() || !source->getData())
        {
            return false;
        }
        LLPointer<LLImageRaw> raw = source;
        width = raw->getWidth();
        height = raw->getHeight();
        components = raw->getComponents();
        preview_discard = discard_level;
        S32 i = 0;
        while (((width >> i) * (height >> i) * components) > max_bytes)
        {
            ++i;
        }
        if (i)
        {
            width >>= i;
            height >>= i;
            if (width * height * components <= 0)
            {
                return false;
            }
            raw = raw->duplicate();
            if (raw->isBufferInvalid())
            {
                return false;
            }
            raw->scale(width, height);
            preview_discard += i;
        }
        const S32 bytes = width * height * components;
        if (bytes <= 0 || bytes > max_bytes || !raw->getData())
        {
            return false;
        }
        pixels.assign(raw->getData(), raw->getData() + bytes);
        return true;
    }
}

FSTextureCacheStore::~FSTextureCacheStore()
{
    shutdown();
}

void FSTextureCacheStore::init(const std::string& dir, S64 max_bytes, bool read_only)
{
    mDir = dir;
    mMaxBytes = max_bytes;
    mReadOnly = read_only;
    if (!mReadOnly)
    {
        LLFile::mkdir(mDir);
        for (S32 i = 0; i < 256; ++i)
        {
            const char sub[3] = { HEX[i >> 4], HEX[i & 15], 0 };
            LLFile::mkdir(gDirUtilp->add(mDir, sub));
        }
    }
    LL_INFOS("TextureCache") << "Shared texture cache in " << mDir << ", " << mMaxBytes / (1024 * 1024) << " MB"
                             << (mReadOnly ? " (read-only)" : "") << LL_ENDL;
    startBackgroundWork(true);
}

void FSTextureCacheStore::shutdown()
{
    mStopping = true;
    std::thread thread;
    {
        LLMutexLock lock(&mThreadMutex);
        thread.swap(mThread); // joined outside the lock, which the thread itself takes
    }
    if (thread.joinable())
    {
        thread.join();
    }
}

std::string FSTextureCacheStore::getFileName(const LLUUID& id) const
{
    const std::string name = id.asString();
    return gDirUtilp->add(gDirUtilp->add(mDir, name.substr(0, 2)), name + ".tex");
}

bool FSTextureCacheStore::readHeader(LLFILE* fp, S64 file_size, FileHeader& header)
{
    if (file_size < (S64)sizeof(FileHeader) || fread(&header, sizeof(FileHeader), 1, fp) != 1)
    {
        return false;
    }
    const S64 preview_bytes = (S64)header.preview_width * header.preview_height * header.preview_components;
    return memcmp(header.magic, MAGIC, sizeof(MAGIC)) == 0 && header.version == FORMAT_VERSION
           && header.data_size > 0 && header.image_size >= header.data_size
           && header.preview_width >= 0 && header.preview_height >= 0 && header.preview_components >= 0
           && preview_bytes >= 0 && preview_bytes <= MAX_PREVIEW_BYTES
           && (S64)sizeof(FileHeader) + preview_bytes + header.data_size == file_size;
}

bool FSTextureCacheStore::read(const LLUUID& id, S32 offset, S32 size, U8*& data, S32& data_size, S32& image_size,
                               bool& corrupt)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    data = nullptr;
    data_size = 0;
    image_size = 0;
    corrupt = false;
    if (!isInitialized() || offset < 0)
    {
        return false;
    }
    const std::string file_name = getFileName(id);
    LLFILE* fp = LLFile::fopen(file_name, LLFILE_MODE("rb"));
    if (!fp)
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.erase(id); // gone, perhaps trimmed by another viewer
        return false;
    }
    FileHeader header;
    const S64 file_size = file_size_of(fp);
    if (!readHeader(fp, file_size, header))
    {
        fclose(fp);
        corrupt = true;
        return false;
    }
    const S32 available = header.data_size - offset;
    if (available <= 0)
    {
        fclose(fp);
        return false;
    }
    const S32 count = size > 0 ? llmin(size, available) : available;
    const long start = (long)(sizeof(FileHeader) + (S64)header.preview_width * header.preview_height * header.preview_components + offset);
    U8* buffer = (U8*)ll_aligned_malloc_16(count);
    const bool ok = buffer && fseek(fp, start, SEEK_SET) == 0 && fread(buffer, 1, count, fp) == (size_t)count;
    fclose(fp);
    if (!ok)
    {
        ll_aligned_free_16(buffer);
        corrupt = true;
        return false;
    }
    data = buffer;
    data_size = count;
    image_size = header.image_size;
    if (!mReadOnly)
    {
        touch_if_old(fsyspath(file_name));
    }
    LLMutexLock lock(&mKnownMutex);
    mKnown.insert(id);
    return true;
}

bool FSTextureCacheStore::write(const LLUUID& id, const U8* data, S32 data_size, S32 image_size,
                                const LLPointer<LLImageRaw>& raw, S32 discard_level)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    if (!isInitialized() || mReadOnly || !data || data_size <= 0 || image_size < data_size)
    {
        return false;
    }
    const std::string file_name = getFileName(id);

    // What is cached already: kept when it holds as much, and its preview reused
    FileHeader header{};
    std::vector<U8> preview;
    S64 old_size = 0;
    if (LLFILE* fp = LLFile::fopen(file_name, LLFILE_MODE("rb")))
    {
        old_size = file_size_of(fp);
        FileHeader old{};
        if (readHeader(fp, old_size, old))
        {
            if (old.image_size == image_size && old.data_size >= data_size)
            {
                fclose(fp);
                touch_if_old(fsyspath(file_name));
                LLMutexLock lock(&mKnownMutex);
                mKnown.insert(id);
                return true;
            }
            const S32 preview_bytes = old.preview_width * old.preview_height * old.preview_components;
            if (preview_bytes > 0)
            {
                preview.resize(preview_bytes);
                if (fread(preview.data(), 1, preview_bytes, fp) == (size_t)preview_bytes)
                {
                    header.preview_width = old.preview_width;
                    header.preview_height = old.preview_height;
                    header.preview_components = old.preview_components;
                    header.preview_discard = old.preview_discard;
                }
                else
                {
                    preview.clear();
                }
            }
        }
        fclose(fp);
    }
    if (preview.empty()
        && !make_preview(raw, discard_level, preview, header.preview_width, header.preview_height,
                         header.preview_components, header.preview_discard, MAX_PREVIEW_BYTES))
    {
        preview.clear();
        header.preview_width = header.preview_height = header.preview_components = 0;
        header.preview_discard = 0;
    }
    memcpy(header.magic, MAGIC, sizeof(MAGIC));
    header.version = FORMAT_VERSION;
    header.image_size = image_size;
    header.data_size = data_size;

    // Written whole under a temporary name and renamed into place: readers, in this viewer or another,
    // only ever see a complete file
    const std::string temp_name = file_name + ".tmp" + LLUUID::generateNewID().asString().substr(0, 8);
    LLFILE* out = LLFile::fopen(temp_name, LLFILE_MODE("wb"));
    if (!out)
    {
        return false;
    }
    bool ok = fwrite(&header, sizeof(FileHeader), 1, out) == 1;
    ok = ok && (preview.empty() || fwrite(preview.data(), 1, preview.size(), out) == preview.size());
    ok = ok && fwrite(data, 1, data_size, out) == (size_t)data_size;
    ok = (fclose(out) == 0) && ok;
    if (!ok || LLFile::rename(temp_name, file_name) != 0)
    {
        LLFile::remove(temp_name);
        return false;
    }
    noteStored(id, old_size, (S64)sizeof(FileHeader) + (S64)preview.size() + data_size);
    return true;
}

void FSTextureCacheStore::noteStored(const LLUUID& id, S64 old_size, S64 new_size)
{
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.insert(id);
    }
    mUsage += new_size - llmax(old_size, (S64)0);
    if (mCounted && mUsage > mMaxBytes)
    {
        startBackgroundWork(false);
    }
}

LLPointer<LLImageRaw> FSTextureCacheStore::readPreview(const LLUUID& id, S32& discard_level)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    // Called on the main thread: open only files known to exist, so a miss costs nothing
    if (!isInitialized() || !mCounted || !contains(id))
    {
        return nullptr;
    }
    LLFILE* fp = LLFile::fopen(getFileName(id), LLFILE_MODE("rb"));
    if (!fp)
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.erase(id);
        return nullptr;
    }
    FileHeader header;
    const S64 file_size = file_size_of(fp);
    const bool valid = readHeader(fp, file_size, header);
    const S32 bytes = valid ? header.preview_width * header.preview_height * header.preview_components : 0;
    if (bytes <= 0 || header.preview_discard < 0)
    {
        fclose(fp);
        return nullptr;
    }
    U8* pixels = (U8*)ll_aligned_malloc_16(bytes);
    const bool ok = pixels && fread(pixels, 1, bytes, fp) == (size_t)bytes;
    fclose(fp);
    if (!ok)
    {
        ll_aligned_free_16(pixels);
        return nullptr;
    }
    discard_level = header.preview_discard;
    return new LLImageRaw(pixels, (U16)header.preview_width, (U16)header.preview_height, (S8)header.preview_components,
                          true /*take ownership*/);
}

bool FSTextureCacheStore::remove(const LLUUID& id)
{
    if (!isInitialized())
    {
        return false;
    }
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.erase(id);
    }
    if (mReadOnly)
    {
        return false;
    }
    const std::string file_name = getFileName(id);
    const S64 size = (S64)LLFile::size(file_name);
    if (LLFile::remove(file_name, ENOENT) != 0)
    {
        return false;
    }
    mUsage -= llmax(size, (S64)0);
    return true;
}

void FSTextureCacheStore::removeAll()
{
    if (!isInitialized() || mReadOnly)
    {
        return;
    }
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.clear();
    }
    removeOldCacheDir(mDir); // renamed away at once, deleted in the background
    mUsage = 0;
    init(mDir, mMaxBytes, mReadOnly);
}

bool FSTextureCacheStore::contains(const LLUUID& id)
{
    LLMutexLock lock(&mKnownMutex);
    return mKnown.count(id) != 0;
}

U32 FSTextureCacheStore::getEntries()
{
    LLMutexLock lock(&mKnownMutex);
    return (U32)mKnown.size();
}

void FSTextureCacheStore::removeOldCacheDir(const std::string& dir)
{
    if (!LLFile::isdir(dir))
    {
        return;
    }
    // Moved out of the way first, so the folder can be used again at once while the old files go
    const std::string parent = gDirUtilp->getDirName(dir);
    const std::string moved = gDirUtilp->add(parent, LLUUID::generateNewID().asString() + ".old_texturecache");
    if (LLFile::rename(dir, moved) != 0)
    {
        LL_WARNS("TextureCache") << "Could not move " << dir << " out of the way to delete it" << LL_ENDL;
        return;
    }
    {
        LLMutexLock lock(&mThreadMutex);
        mOldCacheDirs.push_back(moved);
    }
    startBackgroundWork(!mCounted);
}

void FSTextureCacheStore::startBackgroundWork(bool count_first)
{
    if (mStopping || mBusy.exchange(true))
    {
        return; // already running; it picks up new old folders before it ends
    }
    std::thread finished;
    {
        LLMutexLock lock(&mThreadMutex);
        finished.swap(mThread);
    }
    if (finished.joinable())
    {
        finished.join(); // it has ended: mBusy was false, and it takes no lock after that
    }
    LLMutexLock lock(&mThreadMutex);
    mThread = std::thread([this, count_first] { backgroundWork(count_first); });
}

void FSTextureCacheStore::backgroundWork(bool count_first)
{
    ll_set_current_thread_name("TexCacheTrim");
    if (count_first)
    {
        // Count what is there (other viewers' files too), and drop temporary files left by a crash
        LLTimer timer;
        S64 total = 0;
        std::unordered_set<LLUUID> found;
        std::error_code ec;
        const auto now = std::filesystem::file_time_type::clock::now();
        for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(mDir), ec);
             !ec && it != std::filesystem::recursive_directory_iterator() && !mStopping; it.increment(ec))
        {
            if (!it->is_regular_file(ec))
            {
                continue;
            }
            const std::filesystem::path& path = it->path();
            const std::string ext = path.extension().string();
            if (ext == ".tex")
            {
                LLUUID id;
                if (id.set(path.stem().string(), false))
                {
                    found.insert(id);
                    total += (S64)it->file_size(ec);
                }
            }
            else if (path.string().find(".tex.tmp") != std::string::npos)
            {
                const auto written = it->last_write_time(ec);
                if (!ec && now - written > STALE_TEMP_AGE && !mReadOnly)
                {
                    std::filesystem::remove(path, ec);
                }
            }
        }
        {
            LLMutexLock lock(&mKnownMutex);
            mKnown.insert(found.begin(), found.end());
        }
        mUsage = total;
        mCounted = true;
        LL_INFOS("TextureCache") << "Shared texture cache holds " << found.size() << " textures, " << total / (1024 * 1024)
                                 << " MB (counted in " << timer.getElapsedTimeF32() << " s)" << LL_ENDL;
    }

    while (!mStopping)
    {
        std::string old_dir;
        {
            LLMutexLock lock(&mThreadMutex);
            if (mOldCacheDirs.empty())
            {
                break;
            }
            old_dir = mOldCacheDirs.back();
            mOldCacheDirs.pop_back();
        }
        std::error_code ec;
        std::filesystem::remove_all(fsyspath(old_dir), ec);
        LL_INFOS("TextureCache") << "Deleted the old texture cache " << old_dir << (ec ? " (incompletely: " + ec.message() + ")" : "")
                                 << LL_ENDL;
    }

    if (!mStopping && !mReadOnly && mUsage > mMaxBytes)
    {
        trim();
    }
    mBusy = false;
}

void FSTextureCacheStore::trim()
{
    LLTimer timer;
    struct CachedFile
    {
        std::filesystem::file_time_type time;
        S64 size;
        std::filesystem::path path;
    };
    std::vector<CachedFile> files;
    S64 total = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(mDir), ec);
         !ec && it != std::filesystem::recursive_directory_iterator() && !mStopping; it.increment(ec))
    {
        if (it->is_regular_file(ec) && it->path().extension() == ".tex")
        {
            const S64 size = (S64)it->file_size(ec);
            const auto time = it->last_write_time(ec);
            if (!ec)
            {
                files.push_back({ time, size, it->path() });
                total += size;
            }
        }
    }
    std::sort(files.begin(), files.end(), [](const CachedFile& a, const CachedFile& b) { return a.time < b.time; });

    const S64 target = (S64)(mMaxBytes * TRIM_LOW_WATER);
    S32 removed = 0;
    for (const CachedFile& file : files)
    {
        if (total <= target || mStopping)
        {
            break;
        }
        if (std::filesystem::remove(file.path, ec))
        {
            total -= file.size;
            ++removed;
            LLUUID id;
            if (id.set(file.path.stem().string(), false))
            {
                LLMutexLock lock(&mKnownMutex);
                mKnown.erase(id);
            }
        }
        // a file another viewer has open can't be removed on Windows: it is trimmed next time
    }
    mUsage = total;
    LL_INFOS("TextureCache") << "Shared texture cache trimmed: " << removed << " textures removed, " << total / (1024 * 1024)
                             << " MB left (" << timer.getElapsedTimeF32() << " s)" << LL_ENDL;
}
