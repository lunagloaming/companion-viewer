/**
 * @file cvtestaccount.h
 * @brief For our tests: a temporary account folder, for code that keeps its state there.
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

#ifndef CV_TESTACCOUNT_H
#define CV_TESTACCOUNT_H

#include "lldir.h"
#include "lldir_linux.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

// While it lives, gDirUtilp's account folder (LL_PATH_PER_SL_ACCOUNT) is a new empty folder, removed after
class CVTestAccount : public LLDir_Linux
{
public:
    CVTestAccount()
        : mFolder(std::filesystem::temp_directory_path() / ("cvtest-" + std::to_string(getpid()) + "-" + std::to_string(sCount++)))
        , mPrevious(gDirUtilp)
    {
        std::filesystem::create_directories(mFolder);
        mLindenUserDir = mFolder.string();
        gDirUtilp = this;
    }

    ~CVTestAccount()
    {
        gDirUtilp = mPrevious;
        std::error_code ignored;
        std::filesystem::remove_all(mFolder, ignored);
    }

    // As if no one were logged in, and back again
    void logOut() { mLindenUserDir.clear(); }
    void logIn() { mLindenUserDir = mFolder.string(); }

    std::string path(const std::string& file) const { return (mFolder / file).string(); }
    bool has(const std::string& file) const { return std::filesystem::exists(mFolder / file); }
    std::string read(const std::string& file) const
    {
        std::ifstream in(path(file));
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }
    void write(const std::string& file, const std::string& text) const { std::ofstream(path(file)) << text; }
    void remove(const std::string& file) const { std::filesystem::remove(mFolder / file); }

private:
    static inline int sCount = 0;
    std::filesystem::path mFolder;
    LLDir* mPrevious;
};

#endif // CV_TESTACCOUNT_H
