/**
 * @file cvstreamtitle.cpp
 * @brief The playing track of a stream, from the media plugins, for the viewer's stream title display.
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

#include "cvstreamtitle.h"

void CVStreamTitle::reset()
{
    mTitle.clear();
    mArtist.clear();
}

bool CVStreamTitle::changed(const std::string& title, const std::string& artist)
{
    if ((title.empty() && artist.empty()) || (title == mTitle && artist == mArtist))
    {
        return false;
    }
    mTitle = title;
    mArtist = artist;
    return true;
}

// static
bool CVStreamTitle::fromVLCMeta(const std::string& now_playing, const std::string& meta_title, const std::string& meta_artist,
                                std::string& title, std::string& artist)
{
    if (!now_playing.empty())
    {
        title = now_playing;
        artist.clear();
        return true;
    }
    if (meta_artist.empty())
    {
        return false;
    }
    title = meta_title;
    artist = meta_artist;
    return true;
}
