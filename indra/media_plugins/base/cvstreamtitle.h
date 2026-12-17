/**
 * @file cvstreamtitle.h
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

#ifndef CV_STREAMTITLE_H
#define CV_STREAMTITLE_H

#include "llpluginmessage.h"
#include "llpluginmessageclasses.h"

#include <string>

// The stream title display (ShowStreamMetadata, the stream title history and StreamMetadataAnnounceToChat)
// only got titles from FMOD's stream player. Builds without FMOD play internet radio through the GStreamer
// (Linux) or VLC (Windows, macOS) plugin; those now send the playing track as ndMediadata_change, which
// LLPluginClassMedia and LLStreamingAudio_MediaPlugins already handle. This holds what both plugins share:
// only a title or artist that changed is sent, since the viewer announces each one it gets and the plugins
// hear the same title again and again (tag messages repeat; several elements send the same one). A build with
// FMOD plays streams through FMOD instead, so nothing is announced twice.
class CVStreamTitle
{
public:
    // A new stream: its first title is new even if the last stream ended on the same one
    void reset();

    // The title and artist read now: true if they are to be sent (not both empty, and not the last ones sent)
    bool changed(const std::string& title, const std::string& artist);

    // VLC's media meta: internet radio (Icecast, Shoutcast) gives the track as "now playing", usually
    // "Artist - Title"; its title is often the station's name, so that is only used with an artist, as files
    // tag them. False if there is nothing to show.
    static bool fromVLCMeta(const std::string& now_playing, const std::string& meta_title, const std::string& meta_artist,
                            std::string& title, std::string& artist);

    // The message for the viewer
    static LLPluginMessage message(const std::string& title, const std::string& artist)
    {
        LLPluginMessage message_out(LLPLUGIN_MESSAGE_CLASS_MEDIA, "ndMediadata_change");
        message_out.setValue("title", title);
        message_out.setValue("artist", artist);
        return message_out;
    }

private:
    std::string mTitle;
    std::string mArtist;
};

#endif // CV_STREAMTITLE_H
