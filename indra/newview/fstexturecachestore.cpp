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

#if LL_WINDOWS
#include "llwin32headers.h"
#include <fcntl.h>
#include <io.h>
#endif

namespace
{
    constexpr char MAGIC[4] = { 'C', 'V', 'T', 'C' };
    constexpr char BC7_MAGIC[4] = { 'C', 'V', 'B', '7' };
    constexpr S32 MAX_BC7_LEVELS = 16; // 32768 pixels across
    // Trimming starts above the limit and stops at this share of it, so it doesn't run for every write
    constexpr F64 TRIM_LOW_WATER = 0.8;
    // A file read is marked as used again at most this often (each mark is a write to the file system)
    constexpr auto TOUCH_INTERVAL = std::chrono::hours(1);
    // A temporary file this old was left by a viewer that stopped mid-write
    constexpr auto STALE_TEMP_AGE = std::chrono::hours(1);
    const char* const HEX = "0123456789abcdef";
    // The background thread recounts the folder at least this often, and trims at most this often
    constexpr F64 RECOUNT_SECS = 600.0;
    constexpr F64 MIN_SCAN_INTERVAL_SECS = 60.0;

    // Opens a cached file for reading. On Windows a file opened with fopen() can't be replaced or deleted
    // while it is open, so another viewer's rename of a newer copy over it would fail: open it sharing
    // delete access, as POSIX systems always do.
    LLFILE* open_for_reading(const std::string& file_name)
    {
#if LL_WINDOWS
        const std::wstring wide = ll_convert_string_to_wide(file_name);
        HANDLE handle = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
        {
            return nullptr;
        }
        const int fd = _open_osfhandle((intptr_t)handle, _O_RDONLY | _O_BINARY);
        if (fd < 0)
        {
            CloseHandle(handle);
            return nullptr;
        }
        LLFILE* fp = _fdopen(fd, "rb");
        if (!fp)
        {
            _close(fd);
        }
        return fp;
#else
        return LLFile::fopen(file_name, LLFILE_MODE("rb"));
#endif
    }

    // Renames a finished temporary file over the cached one. On Windows a reader that opened the file
    // without sharing delete access (another program, or a viewer without this change) makes it fail for a
    // moment: try a few times.
    bool rename_into_place(const std::string& from, const std::string& to)
    {
        for (S32 attempt = 0; attempt < 5; ++attempt)
        {
            if (LLFile::rename(from, to, attempt < 4 ? EACCES : 0) == 0)
            {
                return true;
            }
#if LL_WINDOWS
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
#else
            break; // POSIX renames over open files: a failure won't go away
#endif
        }
        return false;
    }

    // A directory entry's file name as UTF-8 (std::filesystem::path::string() can throw on Windows for names
    // outside the ANSI code page)
    std::string utf8_file_name(const std::filesystem::path& path)
    {
        return fsyspath(path.filename()).string();
    }

    bool has_suffix(const std::string& name, const std::string& suffix)
    {
        return name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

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

std::string FSTextureCacheStore::getBC7FileName(const LLUUID& id) const
{
    const std::string name = id.asString();
    return gDirUtilp->add(gDirUtilp->add(mDir, name.substr(0, 2)), name + ".bc7");
}

bool FSTextureCacheStore::readBC7Header(LLFILE* fp, S64 file_size, BC7Header& header, std::vector<BC7LevelInfo>& levels)
{
    if (file_size < (S64)sizeof(BC7Header) || fread(&header, sizeof(BC7Header), 1, fp) != 1
        || memcmp(header.magic, BC7_MAGIC, sizeof(BC7_MAGIC)) != 0 || header.version != BC7_FORMAT_VERSION
        || header.discard < 0 || (header.source_components != 3 && header.source_components != 4)
        || header.level_count < 0 || header.level_count > MAX_BC7_LEVELS)
    {
        return false;
    }
    levels.resize(header.level_count);
    if (fread(levels.data(), sizeof(BC7LevelInfo), levels.size(), fp) != levels.size())
    {
        return false;
    }
    S64 total = (S64)sizeof(BC7Header) + (S64)sizeof(BC7LevelInfo) * header.level_count;
    for (const BC7LevelInfo& level : levels)
    {
        if (level.width == 0 || level.height == 0
            || (S64)level.bytes != (S64)((level.width + 3) / 4) * ((level.height + 3) / 4) * 16)
        {
            return false;
        }
        total += level.bytes;
    }
    return total == file_size;
}

LLPointer<FSImageBC7> FSTextureCacheStore::readBC7(const LLUUID& id, S32 discard_level)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    if (!isInitialized() || discard_level < 0)
    {
        return nullptr;
    }
    const std::string file_name = getBC7FileName(id);
    LLFILE* fp = open_for_reading(file_name);
    if (!fp)
    {
        return nullptr;
    }
    BC7Header header{};
    std::vector<BC7LevelInfo> table;
    const S64 file_size = file_size_of(fp);
    if (!readBC7Header(fp, file_size, header, table))
    {
        fclose(fp);
        // Removed only when it is this format and damaged: a viewer with another format version shares the folder
        if (!mReadOnly && file_size >= (S64)sizeof(BC7Header) && memcmp(header.magic, BC7_MAGIC, sizeof(BC7_MAGIC)) == 0
            && header.version == BC7_FORMAT_VERSION)
        {
            const S64 size = (S64)LLFile::size(file_name);
            if (LLFile::remove(file_name, ENOENT) == 0)
            {
                mUsage -= llmax(size, (S64)0);
            }
        }
        return nullptr;
    }
    // The levels from discard_level down, which are the first ones in the file
    const S32 skip = discard_level - header.discard;
    const S32 needed = header.level_count - skip;
    if (skip < 0 || needed <= 0)
    {
        fclose(fp);
        return nullptr;
    }
    std::vector<FSImageBC7::Level> levels(needed);
    bool ok = true;
    for (S32 i = 0; i < needed && ok; ++i)
    {
        FSImageBC7::Level& level = levels[needed - 1 - i]; // largest first in memory
        level.width = table[i].width;
        level.height = table[i].height;
        level.blocks.resize(table[i].bytes);
        ok = fread(level.blocks.data(), 1, level.blocks.size(), fp) == level.blocks.size();
    }
    fclose(fp);
    if (!ok)
    {
        return nullptr;
    }
    if (!mReadOnly)
    {
        touch_if_old(fsyspath(file_name));
    }
    return FSImageBC7::fromLevels(std::move(levels), header.source_components, header.opaque != 0);
}

void FSTextureCacheStore::writeBC7(const LLUUID& id, S32 discard_level, const LLPointer<FSImageBC7>& bc7)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    const bool rejection = bc7.isNull();
    if (!isInitialized() || mReadOnly || discard_level < 0
        || (!rejection && (bc7->getLevels().empty() || (S32)bc7->getLevels().size() > MAX_BC7_LEVELS)))
    {
        return;
    }
    const std::string file_name = getBC7FileName(id);

    // A copy is kept when what is cached is a copy at least as sharp. A rejection is noted only where there
    // is no copy, and replaces only a note at a sharper level: a note covers its level and every sharper one.
    S64 old_size = 0;
    if (LLFILE* fp = open_for_reading(file_name))
    {
        old_size = file_size_of(fp);
        BC7Header old{};
        std::vector<BC7LevelInfo> old_table;
        const bool valid = readBC7Header(fp, old_size, old, old_table);
        fclose(fp);
        const bool old_is_copy = valid && old.level_count > 0;
        if (valid && (rejection ? (old_is_copy || old.discard >= discard_level) : (old_is_copy && old.discard <= discard_level)))
        {
            touch_if_old(fsyspath(file_name));
            return;
        }
    }

    static const std::vector<FSImageBC7::Level> NO_LEVELS;
    const std::vector<FSImageBC7::Level>& levels = rejection ? NO_LEVELS : bc7->getLevels();
    BC7Header header{};
    memcpy(header.magic, BC7_MAGIC, sizeof(BC7_MAGIC));
    header.version = BC7_FORMAT_VERSION;
    header.discard = discard_level;
    header.source_components = rejection ? 4 : bc7->getSourceComponents();
    header.opaque = !rejection && bc7->isOpaque() ? 1 : 0;
    header.level_count = (S32)levels.size();
    std::vector<BC7LevelInfo> table;
    S64 new_size = (S64)sizeof(BC7Header);
    for (auto it = levels.rbegin(); it != levels.rend(); ++it) // smallest first
    {
        table.push_back({ it->width, it->height, (U32)it->blocks.size() });
        new_size += (S64)sizeof(BC7LevelInfo) + (S64)it->blocks.size();
    }

    const std::string temp_name = file_name + ".tmp" + LLUUID::generateNewID().asString().substr(0, 8);
    LLFILE* out = LLFile::fopen(temp_name, LLFILE_MODE("wb"));
    if (!out)
    {
        return;
    }
    bool ok = fwrite(&header, sizeof(BC7Header), 1, out) == 1;
    ok = ok && (table.empty() || fwrite(table.data(), sizeof(BC7LevelInfo), table.size(), out) == table.size());
    for (auto it = levels.rbegin(); ok && it != levels.rend(); ++it)
    {
        ok = fwrite(it->blocks.data(), 1, it->blocks.size(), out) == it->blocks.size();
    }
    ok = (fclose(out) == 0) && ok;
    if (!ok || !rename_into_place(temp_name, file_name))
    {
        LLFile::remove(temp_name);
        return;
    }
    noteStored(id, old_size, new_size, false);
    if (rejection)
    {
        return;
    }
    FSImageBC7::addCacheWrite();

    const U32 width = bc7->getWidth();
    const U32 height = bc7->getHeight();
    if (discard_level == 0 && (width & (width - 1)) == 0 && (height & (height - 1)) == 0)
    {
        dropJ2CData(id);
    }
}

bool FSTextureCacheStore::isBC7Rejected(const LLUUID& id, S32 discard_level)
{
    if (!isInitialized() || discard_level < 0)
    {
        return false;
    }
    LLFILE* fp = open_for_reading(getBC7FileName(id));
    if (!fp)
    {
        return false;
    }
    BC7Header header;
    const bool rejected = fread(&header, sizeof(BC7Header), 1, fp) == 1 && memcmp(header.magic, BC7_MAGIC, sizeof(BC7_MAGIC)) == 0
                          && header.version == BC7_FORMAT_VERSION && header.level_count == 0
                          && discard_level <= header.discard;
    fclose(fp);
    return rejected;
}

bool FSTextureCacheStore::hasBC7(const LLUUID& id, S32 discard_level)
{
    if (!isInitialized() || discard_level < 0)
    {
        return false;
    }
    LLFILE* fp = open_for_reading(getBC7FileName(id));
    if (!fp)
    {
        return false;
    }
    BC7Header header;
    const bool ok = fread(&header, sizeof(BC7Header), 1, fp) == 1 && memcmp(header.magic, BC7_MAGIC, sizeof(BC7_MAGIC)) == 0
                    && header.version == BC7_FORMAT_VERSION && header.discard >= 0 && header.discard <= discard_level
                    && header.level_count > discard_level - header.discard;
    fclose(fp);
    return ok;
}

void FSTextureCacheStore::dropJ2CData(const LLUUID& id)
{
    const std::string file_name = getFileName(id);
    LLFILE* fp = open_for_reading(file_name);
    if (!fp)
    {
        return;
    }
    FileHeader header;
    const S64 old_size = file_size_of(fp);
    if (!readHeader(fp, old_size, header) || header.data_size <= J2C_HEADER_BYTES)
    {
        fclose(fp);
        return;
    }
    const S32 preview_bytes = header.preview_width * header.preview_height * header.preview_components;
    std::vector<U8> kept((size_t)preview_bytes + J2C_HEADER_BYTES);
    const bool read_ok = fread(kept.data(), 1, kept.size(), fp) == kept.size();
    fclose(fp);
    if (!read_ok)
    {
        return;
    }
    header.data_size = J2C_HEADER_BYTES; // image_size stays: the rest is in the BC7 copy

    const std::string temp_name = file_name + ".tmp" + LLUUID::generateNewID().asString().substr(0, 8);
    LLFILE* out = LLFile::fopen(temp_name, LLFILE_MODE("wb"));
    if (!out)
    {
        return;
    }
    bool ok = fwrite(&header, sizeof(FileHeader), 1, out) == 1;
    ok = ok && fwrite(kept.data(), 1, kept.size(), out) == kept.size();
    ok = (fclose(out) == 0) && ok;
    if (!ok || !rename_into_place(temp_name, file_name))
    {
        LLFile::remove(temp_name);
        return;
    }
    noteStored(id, old_size, (S64)sizeof(FileHeader) + (S64)kept.size());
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
    LLFILE* fp = open_for_reading(file_name);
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
    if (LLFILE* fp = open_for_reading(file_name))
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
    if (!ok || !rename_into_place(temp_name, file_name))
    {
        LLFile::remove(temp_name);
        return false;
    }
    noteStored(id, old_size, (S64)sizeof(FileHeader) + (S64)preview.size() + data_size);
    return true;
}

void FSTextureCacheStore::noteStored(const LLUUID& id, S64 old_size, S64 new_size, bool texture_file)
{
    if (texture_file) // mKnown lists the texture files only (readPreview opens them)
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.insert(id);
    }
    mUsage += new_size - llmax(old_size, (S64)0);
    // This viewer only sees its own writes: recount now and then (other viewers fill the folder too), and
    // trim when over the limit, but never scan the folder more than once a minute
    const F64 since_scan = LLTimer::getTotalSeconds() - mLastScan.load();
    if (mCounted && since_scan > MIN_SCAN_INTERVAL_SECS && (mUsage > mMaxBytes || since_scan > RECOUNT_SECS))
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
    LLFILE* fp = open_for_reading(getFileName(id));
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
    // The BC7 copy goes with it: it was made from the same data
    const std::string bc7_name = getBC7FileName(id);
    const S64 bc7_size = (S64)LLFile::size(bc7_name);
    if (LLFile::remove(bc7_name, ENOENT) == 0)
    {
        mUsage -= llmax(bc7_size, (S64)0);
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
    // Nothing may be counting or trimming the folder while it goes: a scan would hold it open (Windows can't
    // move it then) or report what was in it afterwards
    stopBackgroundWork();
    const std::string parent = gDirUtilp->getDirName(mDir);
    const std::string moved = gDirUtilp->add(parent, LLUUID::generateNewID().asString() + ".old_texturecache");
    if (LLFile::rename(mDir, moved) == 0)
    {
        LLMutexLock lock(&mThreadMutex);
        mOldCacheDirs.push_back(moved);
    }
    else
    {
        // Another viewer holds a file in it open (Windows): delete what can be deleted, where it is
        LL_WARNS("TextureCache") << "Could not move " << mDir << " away to clear it; deleting its files in place" << LL_ENDL;
        std::error_code ec;
        for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(mDir), ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        {
            std::error_code file_ec;
            if (it->is_regular_file(file_ec))
            {
                std::filesystem::remove(it->path(), file_ec);
            }
        }
    }
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.clear();
    }
    mUsage = 0;
    mCounted = false;
    init(mDir, mMaxBytes, mReadOnly); // counts again, and deletes the moved folder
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
        return; // already running: it looks for queued work again before it ends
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

void FSTextureCacheStore::stopBackgroundWork()
{
    mStopping = true;
    std::thread thread;
    {
        LLMutexLock lock(&mThreadMutex);
        thread.swap(mThread);
    }
    if (thread.joinable())
    {
        thread.join();
    }
    mBusy = false;
    mStopping = false;
}

void FSTextureCacheStore::backgroundWork(bool count_first)
{
    ll_set_current_thread_name("TexCacheTrim");
    try
    {
        bool do_count = count_first || !mCounted;
        while (!mStopping)
        {
            if (do_count)
            {
                count();
                do_count = false;
            }
            std::string old_dir;
            {
                LLMutexLock lock(&mThreadMutex);
                if (!mOldCacheDirs.empty())
                {
                    old_dir = mOldCacheDirs.back();
                    mOldCacheDirs.pop_back();
                }
            }
            if (!old_dir.empty())
            {
                deleteOldDir(old_dir);
                continue;
            }
            if (!mReadOnly && mCounted && LLTimer::getTotalSeconds() - mLastScan.load() > MIN_SCAN_INTERVAL_SECS
                && (mUsage > mMaxBytes || LLTimer::getTotalSeconds() - mLastScan.load() > RECOUNT_SECS))
            {
                scanAndTrim();
            }
            // Ends only with nothing queued, checked under the lock queuing takes, so nothing is left behind
            LLMutexLock lock(&mThreadMutex);
            if (mOldCacheDirs.empty())
            {
                break;
            }
        }
    }
    catch (const std::exception& e)
    {
        LL_WARNS("TextureCache") << "Shared texture cache background work stopped: " << e.what() << LL_ENDL;
    }
    catch (...)
    {
        LL_WARNS("TextureCache") << "Shared texture cache background work stopped" << LL_ENDL;
    }
    mBusy = false;
}

void FSTextureCacheStore::count()
{
    // Counts what is there (other viewers' files too), drops temporary files left by a crash, and queues old
    // caches left behind by an earlier session
    LLTimer timer;
    S64 total = 0;
    std::unordered_set<LLUUID> found;
    const auto now = std::filesystem::file_time_type::clock::now();
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(mDir), ec);
         !ec && it != std::filesystem::recursive_directory_iterator() && !mStopping; it.increment(ec))
    {
        std::error_code file_ec;
        if (!it->is_regular_file(file_ec))
        {
            continue;
        }
        const std::string name = utf8_file_name(it->path());
        if (has_suffix(name, ".tex") || has_suffix(name, ".bc7"))
        {
            LLUUID id;
            const uintmax_t size = it->file_size(file_ec);
            if (!file_ec && id.set(name.substr(0, name.size() - 4), false))
            {
                if (has_suffix(name, ".tex"))
                {
                    found.insert(id);
                }
                total += (S64)size;
            }
        }
        else if (!mReadOnly && (name.find(".tex.tmp") != std::string::npos || name.find(".bc7.tmp") != std::string::npos))
        {
            const auto written = it->last_write_time(file_ec);
            if (!file_ec && now - written > STALE_TEMP_AGE)
            {
                std::filesystem::remove(it->path(), file_ec);
            }
        }
    }
    if (mStopping)
    {
        return;
    }
    {
        LLMutexLock lock(&mKnownMutex);
        mKnown.insert(found.begin(), found.end());
    }
    mUsage = total;
    mLastScan = LLTimer::getTotalSeconds();
    mCounted = true;
    LL_INFOS("TextureCache") << "Shared texture cache holds " << found.size() << " textures, " << total / (1024 * 1024)
                             << " MB (counted in " << timer.getElapsedTimeF32() << " s)" << LL_ENDL;

    if (!mReadOnly)
    {
        // Old caches moved aside before a quit or crash ended their deletion
        std::error_code dir_ec;
        const std::string parent = gDirUtilp->getDirName(mDir);
        for (auto it = std::filesystem::directory_iterator(fsyspath(parent), dir_ec);
             !dir_ec && it != std::filesystem::directory_iterator(); it.increment(dir_ec))
        {
            std::error_code file_ec;
            if (it->is_directory(file_ec) && has_suffix(utf8_file_name(it->path()), ".old_texturecache"))
            {
                LLMutexLock lock(&mThreadMutex);
                const std::string old_dir = fsyspath(it->path()).string();
                if (std::find(mOldCacheDirs.begin(), mOldCacheDirs.end(), old_dir) == mOldCacheDirs.end())
                {
                    mOldCacheDirs.push_back(old_dir);
                }
            }
        }
    }
}

void FSTextureCacheStore::deleteOldDir(const std::string& dir)
{
    // File by file, so a quit doesn't wait for gigabytes to go; what is left is found again next time
    S32 removed = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(dir), ec);
         !ec && it != std::filesystem::recursive_directory_iterator() && !mStopping; it.increment(ec))
    {
        std::error_code file_ec;
        if (it->is_regular_file(file_ec) && std::filesystem::remove(it->path(), file_ec))
        {
            ++removed;
        }
    }
    if (!mStopping)
    {
        std::error_code dir_ec;
        std::filesystem::remove_all(fsyspath(dir), dir_ec); // the emptied folders
    }
    LL_INFOS("TextureCache") << "Deleted " << removed << " files of the old texture cache " << dir
                             << (mStopping ? " (the rest at the next start)" : "") << LL_ENDL;
}

void FSTextureCacheStore::scanAndTrim()
{
    LLTimer timer;
    struct CachedFile
    {
        std::filesystem::file_time_type time;
        S64 size;
        std::filesystem::path path;
        LLUUID id;
        bool texture_file; // .tex, not .bc7
    };
    std::vector<CachedFile> files;
    S64 total = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(fsyspath(mDir), ec);
         !ec && it != std::filesystem::recursive_directory_iterator() && !mStopping; it.increment(ec))
    {
        // Other viewers delete files meanwhile: an entry that vanished is skipped, the scan goes on
        std::error_code file_ec;
        if (!it->is_regular_file(file_ec))
        {
            continue;
        }
        const std::string name = utf8_file_name(it->path());
        LLUUID id;
        const bool texture_file = has_suffix(name, ".tex");
        if ((!texture_file && !has_suffix(name, ".bc7")) || !id.set(name.substr(0, name.size() - 4), false))
        {
            continue;
        }
        const uintmax_t size = it->file_size(file_ec);
        if (file_ec)
        {
            continue;
        }
        const auto time = it->last_write_time(file_ec);
        if (file_ec)
        {
            continue;
        }
        files.push_back({ time, (S64)size, it->path(), id, texture_file });
        total += (S64)size;
    }
    if (mStopping)
    {
        return;
    }
    mLastScan = LLTimer::getTotalSeconds();
    if (total <= mMaxBytes)
    {
        mUsage = total; // just a recount
        return;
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
        std::error_code file_ec;
        if (std::filesystem::remove(file.path, file_ec))
        {
            total -= file.size;
            ++removed;
            if (file.texture_file)
            {
                LLMutexLock lock(&mKnownMutex);
                mKnown.erase(file.id);
            }
        }
        // a file another program holds open can't be removed on Windows: it is trimmed next time
    }
    mUsage = total;
    LL_INFOS("TextureCache") << "Shared texture cache trimmed: " << removed << " files removed, " << total / (1024 * 1024)
                             << " MB left (" << timer.getElapsedTimeF32() << " s)" << LL_ENDL;
}
