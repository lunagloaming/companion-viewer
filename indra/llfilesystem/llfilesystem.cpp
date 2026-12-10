/**
 * @file filesystem.h
 * @brief Simulate local file system operations.
 * @Note The initial implementation does actually use standard C++
 *       file operations but eventually, there will be another
 *       layer that caches and manages file meta data too.
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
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
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "linden_common.h"

#include "lldir.h"
#include "llfilesystem.h"
#include "llfasttimer.h"
#include "lldiskcache.h"
#include "llapr.h" // <FS:Luna Witch/> LLAPRFile, apr_file_lock()

#include <chrono> // <FS:Luna Witch/>
#include <mutex> // <FS:Luna Witch/>
#include <thread> // <FS:Luna Witch/>

constexpr S32 LLFileSystem::READ        = 0x00000001;
constexpr S32 LLFileSystem::WRITE       = 0x00000002;
constexpr S32 LLFileSystem::READ_WRITE  = 0x00000003;  // LLFileSystem::READ & LLFileSystem::WRITE
constexpr S32 LLFileSystem::APPEND      = 0x00000006;  // 0x00000004 & LLFileSystem::WRITE

static LLTrace::BlockTimerStatHandle FTM_VFILE_WAIT("VFile Wait");

LLFileSystem::LLFileSystem(const LLUUID& file_id, const LLAssetType::EType file_type, S32 mode)
{
    mFileType = file_type;
    mFileID = file_id;
    mPosition = 0;
    mBytesRead = 0;
    mMode = mode;

    // build the filepath
    mPath = fsyspath(LLDiskCache::metaDataToFilepath(mFileID, mFileType));

    // This block of code was originally called in the read() method but after comments here:
    // https://bitbucket.org/lindenlab/viewer/commits/e28c1b46e9944f0215a13cab8ee7dded88d7fc90#comment-10537114
    // we decided to follow Henri's suggestion and move the code to update the last access time here.
    if (mode == LLFileSystem::READ)
    {
        // update the last access time for the file if it exists - this is required
        // even though we are reading and not writing because this is the
        // way the cache works - it relies on a valid "last accessed time" for
        // each file so it knows how to remove the oldest, unused files
        if (LLFile::exists(mPath))
        {
            updateFileAccessTime();
        }
    }
}

// static
bool LLFileSystem::getExists(const LLUUID& file_id, const LLAssetType::EType file_type)
{
    LL_PROFILE_ZONE_SCOPED;
    const std::string filename = LLDiskCache::metaDataToFilepath(file_id, file_type);

    // not only test for existence but for the file to be not empty
    S64 size =  LLFile::size(filename);
    return size > 0;
}

// static
bool LLFileSystem::removeFile(const LLUUID& file_id, const LLAssetType::EType file_type, int suppress_warning /*= 0*/)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    const std::string filename = LLDiskCache::metaDataToFilepath(file_id, file_type);

    LLFile::remove(filename.c_str(), suppress_warning);

    return true;
}

// static
bool LLFileSystem::renameFile(const LLUUID& old_file_id, const LLAssetType::EType old_file_type,
                              const LLUUID& new_file_id, const LLAssetType::EType new_file_type)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    const std::string old_filename = LLDiskCache::metaDataToFilepath(old_file_id, old_file_type);
    const std::string new_filename = LLDiskCache::metaDataToFilepath(new_file_id, new_file_type);

    if (LLFile::rename(old_filename, new_filename) != 0)
    {
        // We would like to return false here indicating the operation
        // failed but the original code does not and doing so seems to
        // break a lot of things so we go with the flow...
        //return false;
        LL_WARNS() << "Failed to rename " << old_file_id << " to " << new_file_id << " reason: " << strerror(errno) << LL_ENDL;
    }

    return true;
}

bool LLFileSystem::read(U8* buffer, S32 bytes)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    bool success = false;

    // <FS:Ansariel> IO-streams replacement
    //llifstream file(mPath, std::ios::binary);
    //if (file.is_open())
    //{
    //    file.seekg(mPosition, std::ios::beg);

    //    file.read((char*)buffer, bytes);

    //    if (file)
    //    {
    //        mBytesRead = bytes;
    //    }
    //    else
    //    {
    //        mBytesRead = (S32)file.gcount();
    //    }

    //    file.close();

    //    mPosition += mBytesRead;
    //    if (mBytesRead)
    //    {
    //        success = true;
    //    }
    //}
    LLFILE* file = LLFile::fopen(mPath, LLFILE_MODE("rb"));
    if (file)
    {
        if (fseek(file, mPosition, SEEK_SET) == 0)
        {
            mBytesRead = static_cast<S32>(fread(buffer, 1, bytes, file));
            fclose(file);

            mPosition += mBytesRead;
            // It probably would be correct to check for mBytesRead == bytes,
            // but that will break avatar rezzing...
            if (mBytesRead)
            {
                success = true;
            }
        }
    }
    // </FS:Ansariel>

    return success;
}

S32 LLFileSystem::getLastBytesRead() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    return mBytesRead;
}

bool LLFileSystem::eof() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    return mPosition >= getSize();
}

// <FS:Luna Witch> Viewers sharing the cache change a file one at a time: a patch reads the file and renames in a new copy,
// and doing that together with another patch or a whole write would lose one of them. An exclusive lock on a patch.lock
// file in the file's folder (APR file lock, as the instance slots use) keeps viewers apart while a file is changed; the
// mutex keeps this viewer's threads apart, which POSIX file locks don't. The lock file is opened in a pool of its own:
// LLAPRFile's shared pool is only emptied when no file is open, and the viewer keeps files open all session, so a lock
// on every cache write would make it grow without end (and fail its reference count assert in debug builds).
namespace
{
    class CacheFileLock
    {
    public:
        explicit CacheFileLock(const std::filesystem::path& file_path)
            : mGuard(mutex())
        {
            const std::string lock_name = fsyspath(file_path.parent_path() / "patch.lock").string();
            mLocked = mFile.open(lock_name, LL_APR_AB, &pool()) == APR_SUCCESS && mFile.getFileHandle()
                      && apr_file_lock(mFile.getFileHandle(), APR_FLOCK_EXCLUSIVE) == APR_SUCCESS;
            if (!mLocked)
            {
                LL_WARNS_ONCE("LLFileSystem") << "Could not lock " << lock_name << "; changing cache files unlocked" << LL_ENDL;
            }
        }
        ~CacheFileLock()
        {
            if (mLocked)
            {
                apr_file_unlock(mFile.getFileHandle());
            }
            mFile.close();
        }

    private:
        static std::mutex& mutex()
        {
            static std::mutex& m = *new std::mutex; // never destroyed: caches may be written during exit
            return m;
        }
        static LLVolatileAPRPool& pool()
        {
            static LLVolatileAPRPool& p = *new LLVolatileAPRPool(); // used under mutex(), one file at a time; never destroyed, as above
            return p;
        }
        std::lock_guard<std::mutex> mGuard;
        LLAPRFile mFile;
        bool mLocked = false;
    };

    // Renames a finished temporary file over the cached one. On Windows a reader holding the file open makes this
    // fail for a moment: try a few times.
    bool rename_into_place(const std::filesystem::path& from, const std::filesystem::path& to)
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
}
// </FS:Luna Witch>

bool LLFileSystem::write(const U8* buffer, S32 bytes)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance

    bool success = false;

    // <FS:Ansariel> IO-streams replacement
    //if (mMode == APPEND)
    //{
    //    llofstream ofs(mPath, std::ios::app | std::ios::binary);
    //    if (ofs)
    //    {
    //        ofs.write((const char*)buffer, bytes);

    //        mPosition = (S32)ofs.tellp();

    //        success = true;
    //    }
    //}
    //else if (mMode == READ_WRITE)
    //{
    //    // Don't truncate if file already exists
    //    llofstream ofs(mPath, std::ios::in | std::ios::binary);
    //    if (ofs)
    //    {
    //        ofs.seekp(mPosition, std::ios::beg);
    //        ofs.write((const char*)buffer, bytes);
    //        mPosition += bytes;
    //        success = true;
    //    }
    //    else
    //    {
    //        // File doesn't exist - open in write mode
    //        ofs.open(mPath, std::ios::binary);
    //        if (ofs.is_open())
    //        {
    //            ofs.write((const char*)buffer, bytes);
    //            mPosition += bytes;
    //            success = true;
    //        }
    //    }
    //}
    //else
    //{
    //    llofstream ofs(mPath, std::ios::binary);
    //    if (ofs)
    //    {
    //        ofs.write((const char*)buffer, bytes);

    //        mPosition += bytes;

    //        success = true;
    //    }
    //}
    // <FS:Luna Witch> Appending and writing at a position build the new file whole from the current one and
    // rename it into place, as whole writes do below: a mesh is filled in part by part, and another viewer
    // sharing the cache must never read one half-written. The old in-place writes:
    //if (mMode == APPEND)
    //{
    //    LLFILE* ofs = LLFile::fopen(mPath, LLFILE_MODE("a+b"));
    //    if (ofs)
    //    {
    //        S32 bytes_written = static_cast<S32>(fwrite(buffer, 1, bytes, ofs));
    //        mPosition = ftell(ofs);
    //        fclose(ofs);
    //        success = (bytes_written == bytes);
    //    }
    //}
    //else if (mMode == READ_WRITE)
    //{
    //    LLFILE* ofs = LLFile::fopen(mPath, LLFILE_MODE("r+b"));
    //    if (ofs)
    //    {
    //        if (fseek(ofs, mPosition, SEEK_SET) == 0)
    //        {
    //            S32 bytes_written = static_cast<S32>(fwrite(buffer, 1, bytes, ofs));
    //            mPosition = ftell(ofs);
    //            fclose(ofs);
    //            success = (bytes_written == bytes);
    //        }
    //    }
    //    else
    //    {
    //        ofs = LLFile::fopen(mPath, LLFILE_MODE("wb"));
    //        if (ofs)
    //        {
    //            S32 bytes_written = static_cast<S32>(fwrite(buffer, 1, bytes, ofs));
    //            mPosition = ftell(ofs);
    //            fclose(ofs);
    //            success = (bytes_written == bytes);
    //        }
    //    }
    //}
    if (mMode == APPEND || mMode == READ_WRITE)
    {
        CacheFileLock lock(mPath); // one viewer at a time changes a file

        std::vector<U8> contents;
        if (LLFILE* ifs = LLFile::fopen(mPath, LLFILE_MODE("rb")))
        {
            if (fseek(ifs, 0, SEEK_END) == 0)
            {
                const long size = ftell(ifs);
                if (size > 0 && fseek(ifs, 0, SEEK_SET) == 0)
                {
                    contents.resize((size_t)size);
                    if (fread(contents.data(), 1, contents.size(), ifs) != contents.size())
                    {
                        contents.clear();
                    }
                }
            }
            fclose(ifs);
        }
        const size_t position = mMode == APPEND ? contents.size() : (size_t)llmax(mPosition, 0);
        if (contents.size() < position + (size_t)bytes)
        {
            contents.resize(position + (size_t)bytes, 0);
        }
        memcpy(contents.data() + position, buffer, (size_t)bytes);

        std::filesystem::path tmp_path = mPath;
        tmp_path += ".tmp" + LLUUID::generateNewID().asString();
        if (LLFILE* ofs = LLFile::fopen(tmp_path, LLFILE_MODE("wb")))
        {
            const bool written = fwrite(contents.data(), 1, contents.size(), ofs) == contents.size();
            success = (fclose(ofs) == 0) && written && rename_into_place(tmp_path, mPath);
            if (success)
            {
                mPosition = (S32)(position + (size_t)bytes);
            }
            else
            {
                LLFile::remove(tmp_path);
            }
        }
    }
    // </FS:Luna Witch>
    else
    {
        // <FS:Luna Witch> Write whole files to a temporary name and rename it into place, so another viewer
        // instance sharing this cache never reads a truncated or half-written file. The temporary name keeps
        // the cache prefix so the disk cache purge still cleans up any left behind by a crash.
        //LLFILE* ofs = LLFile::fopen(mPath, LLFILE_MODE("wb"));
        std::filesystem::path tmp_path = mPath;
        tmp_path += ".tmp" + LLUUID::generateNewID().asString();
        LLFILE* ofs = LLFile::fopen(tmp_path, LLFILE_MODE("wb"));
        // </FS:Luna Witch>
        if (ofs)
        {
            S32 bytes_written = static_cast<S32>(fwrite(buffer, 1, bytes, ofs));
            mPosition = ftell(ofs);
            fclose(ofs);
            success = (bytes_written == bytes);
            // <FS:Luna Witch> under the same lock as patches, so a patch can't rename an older copy over this one
            if (success)
            {
                CacheFileLock lock(mPath);
                success = rename_into_place(tmp_path, mPath);
            }
            if (!success)
            {
                LLFile::remove(tmp_path);
            }
            // </FS:Luna Witch>
        }
    }
    // </FS:Ansariel>

    return success;
}

bool LLFileSystem::seek(S32 offset, S32 origin)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    if (-1 == origin)
    {
        origin = mPosition;
    }

    S32 new_pos = origin + offset;

    S32 size = getSize();

    if (new_pos > size)
    {
        LL_WARNS() << "Attempt to seek past end of file" << LL_ENDL;

        mPosition = size;
        return false;
    }
    else if (new_pos < 0)
    {
        LL_WARNS() << "Attempt to seek past beginning of file" << LL_ENDL;

        mPosition = 0;
        return false;
    }

    mPosition = new_pos;
    return true;
}

S32 LLFileSystem::tell() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    return mPosition;
}

S32 LLFileSystem::getSize() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    return narrow(LLFile::size(mPath));
}

S32 LLFileSystem::getMaxSize() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    // offer up a huge size since we don't care what the max is
    return INT_MAX;
}

bool LLFileSystem::rename(const LLUUID& new_id, const LLAssetType::EType new_type)
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    LLFileSystem::renameFile(mFileID, mFileType, new_id, new_type);

    mFileID = new_id;
    mFileType = new_type;
    mPath = fsyspath(LLDiskCache::metaDataToFilepath(mFileID, mFileType));

    return true;
}

bool LLFileSystem::remove() const
{
    LL_PROFILE_ZONE_COLOR(tracy::Color::Gold); // <FS:Beq> measure cache performance
    LLFile::remove(mPath);
    return true;
}

void LLFileSystem::updateFileAccessTime()
{
    /**
     * Threshold in time_t units that is used to decide if the last access time
     * time of the file is updated or not. Added as a precaution for the concern
     * outlined in SL-14582  about frequent writes on older SSDs reducing their
     * lifespan. I think this is the right place for the threshold value - rather
     * than it being a pref - do comment on that Jira if you disagree...
     *
     * Let's start with 1 hour in time_t units and see how that unfolds
     */
    constexpr std::chrono::hours time_threshold(1);

    // current time
    const std::filesystem::file_time_type cur_time = std::chrono::file_clock::now();

    std::error_code ec;
    // file last write time
    const std::filesystem::file_time_type last_write_time = std::filesystem::last_write_time(mPath, ec);
    if (ec)
    {
        // <FS:Beq> Reporting a filesystem error must preserve the UTF-8 filename.
        // LL_WARNS() << "Failed to read last write time for cache file " << mPath << ": " << ec.message() << LL_ENDL;
        LL_WARNS() << "Failed to read last write time for cache file " << fsyspath(mPath).string() << ": " << ec.message() << LL_ENDL;
        // </FS:Beq>
        return;
    }

    // delta between cur time and last time the file was written
    const auto delta_time = cur_time - last_write_time;

    // we only write the new value if the time in time_threshold has elapsed
    // before the last one
    if (delta_time > time_threshold)
    {
        std::filesystem::last_write_time(mPath, cur_time, ec);
    }

    if (ec)
    {
        // <FS:Beq> Reporting a filesystem error must preserve the UTF-8 filename.
        // LL_WARNS() << "Failed to update last write time for cache file " << mPath << ": " << ec.message() << LL_ENDL;
        LL_WARNS() << "Failed to update last write time for cache file " << fsyspath(mPath).string() << ": " << ec.message() << LL_ENDL;
        // </FS:Beq>
    }
}
