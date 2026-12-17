/**
 * @file cvstreamtitle_test.cpp
 * @brief Tests for the stream titles the media plugins send (cvstreamtitle.h).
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

#include "../test/lltut.h"

#include "../cvstreamtitle.h"

namespace tut
{
    struct streamtitle_data
    {
    };
    typedef test_group<streamtitle_data> streamtitle_group;
    typedef streamtitle_group::object streamtitle_object;
    tut::streamtitle_group streamtitle_testgroup("CVStreamTitle");

    // Only a change is sent; nothing for nothing; a new stream starts afresh
    template<> template<>
    void streamtitle_object::test<1>()
    {
        CVStreamTitle stream;
        ensure("nothing", !stream.changed("", ""));
        ensure("first title", stream.changed("Wren Ashdown - Bluebell Bay", ""));
        ensure("the same again", !stream.changed("Wren Ashdown - Bluebell Bay", ""));
        ensure("an artist added", stream.changed("Wren Ashdown - Bluebell Bay", "Wren Ashdown"));
        ensure("next track", stream.changed("Pebble - Harbour Lights", ""));
        ensure("nothing doesn't clear it", !stream.changed("", "") && !stream.changed("Pebble - Harbour Lights", ""));
        stream.reset();
        ensure("a new stream: the same title is new", stream.changed("Pebble - Harbour Lights", ""));
    }

    // VLC: "now playing" alone; else the title only with an artist
    template<> template<>
    void streamtitle_object::test<2>()
    {
        std::string title = "old";
        std::string artist = "old";
        ensure("now playing", CVStreamTitle::fromVLCMeta("Pebble - Harbour Lights", "Radio Thistle", "", title, artist));
        ensure_equals(title, std::string("Pebble - Harbour Lights"));
        ensure_equals("no artist", artist, std::string());
        ensure("a station name alone", !CVStreamTitle::fromVLCMeta("", "Radio Thistle", "", title, artist));
        ensure("a file's tags", CVStreamTitle::fromVLCMeta("", "Harbour Lights", "Pebble", title, artist));
        ensure_equals(title, std::string("Harbour Lights"));
        ensure_equals(artist, std::string("Pebble"));
    }
}
