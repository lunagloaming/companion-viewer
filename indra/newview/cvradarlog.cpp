/**
 * @file cvradarlog.cpp
 * @brief greetings_log.txt: what our nearby people features did, for going through a session afterwards.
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

#include "cvradarlog.h"

#include "llavatarname.h"
#include "llavatarnamecache.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llversioninfo.h"

namespace
{
    std::string cleanField(std::string_view text)
    {
        std::string clean(text);
        for (char& c : clean)
        {
            if (c == '\t' || c == '\n' || c == '\r')
            {
                c = ' ';
            }
        }
        return clean;
    }

    void writeLine(const std::string& time, std::string_view event, const LLUUID& avatar_id, std::string_view name, std::string_view details)
    {
        if (gDirUtilp->getLindenUserDir().empty())
        {
            return;
        }
        static bool session_started = false;

        const std::string file = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "greetings_log.txt");
        const bool is_new = !LLFile::isfile(file);
        llofstream out(file.c_str(), std::ios_base::app);
        if (!out.is_open())
        {
            LL_WARNS("Radar") << "Cannot open " << file << LL_ENDL;
            return;
        }

        if (is_new)
        {
            out << "# What the nearby people list's Greeted ticks, welcomes and tips did, written by the viewer. Tab-separated:\n"
                << "# time (UTC)\tevent\tname\tkey\tdetails\n";
        }
        if (!session_started)
        {
            session_started = true;
            out << time << "\tsession started\t\t\t" << cleanField(LLVersionInfo::instance().getChannelAndVersion()) << '\n';
        }
        out << time << '\t' << event << '\t' << cleanField(name) << '\t'
            << (avatar_id.notNull() ? avatar_id.asString() : std::string()) << '\t' << cleanField(details) << '\n';
    }
}

void CVRadarLog::write(std::string_view event, const LLUUID& avatar_id, std::string_view name, std::string_view details)
{
    writeLine(LLDate::now().asString(), event, avatar_id, name, details);
}

void CVRadarLog::writeAbout(std::string_view event, const LLUUID& avatar_id, std::string_view details)
{
    LLAvatarNameCache::get(avatar_id,
        [time = LLDate::now().asString(), event = std::string(event), details = std::string(details)](const LLUUID& id, const LLAvatarName& av_name)
        {
            writeLine(time, event, id, av_name.getCompleteName(), details);
        });
}
