/**
 * @file cvradarlog_test.cpp
 * @brief Tests for greetings_log.txt, the log of our nearby people features (cvradarlog.h).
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

#include "../cvradarlog.h"
#include "../llversioninfo.h"
#include "llevents.h"
#include "lleventfilter.h"
#include "cvtestaccount.h"
#include "llavatarname.h"
#include "llavatarnamecache.h"

#include <sstream>
#include <string>
#include <vector>

// Stand-ins for the viewer: the version, and a name cache whose answers the test gives when it chooses
namespace
{
    std::vector<std::pair<LLUUID, LLAvatarNameCache::callback_slot_t>>& waiting()
    {
        static std::vector<std::pair<LLUUID, LLAvatarNameCache::callback_slot_t>> sWaiting;
        return sWaiting;
    }

    void answer(const std::string& display_name, const std::string& user_name)
    {
        for (auto& [id, slot] : waiting())
        {
            LLSD sd;
            sd["display_name"] = display_name;
            sd["legacy_first_name"] = user_name;
            sd["legacy_last_name"] = "Resident";
            sd["username"] = user_name;
            LLAvatarName av_name;
            av_name.fromLLSD(sd);
            LLAvatarNameCache::callback_signal_t signal;
            signal.connect(slot);
            signal(id, av_name);
        }
        waiting().clear();
    }
}

LLAvatarNameCache::callback_connection_t LLAvatarNameCache::get(const LLUUID& agent_id, callback_slot_t slot)
{
    waiting().emplace_back(agent_id, slot);
    return {};
}

LLVersionInfo::LLVersionInfo() {}
LLVersionInfo::~LLVersionInfo() {}
void LLVersionInfo::initSingleton() {}
std::string LLVersionInfo::getChannelAndVersion() { return "Companion Test 7.4.0.1"; }

namespace
{
    const LLUUID WREN("30000000-0000-0000-0000-000000000001");
    const char* const LOG_FILE = "greetings_log.txt";

    std::vector<std::string> lines(const std::string& text)
    {
        std::vector<std::string> result;
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);)
        {
            result.push_back(line);
        }
        return result;
    }

    std::vector<std::string> fields(const std::string& line)
    {
        std::vector<std::string> result;
        size_t start = 0;
        for (size_t tab; (tab = line.find('\t', start)) != std::string::npos; start = tab + 1)
        {
            result.push_back(line.substr(start, tab - start));
        }
        result.push_back(line.substr(start));
        return result;
    }
}

namespace tut
{
    struct radarlog_data
    {
        static CVTestAccount& account()
        {
            static CVTestAccount sAccount;
            return sAccount;
        }
    };
    typedef test_group<radarlog_data> radarlog_group;
    typedef radarlog_group::object radarlog_object;
    tut::radarlog_group radarlog_testgroup("CVRadarLog");

    // Not logged in: nothing is written, and the session isn't counted as started
    template<> template<>
    void radarlog_object::test<1>()
    {
        account().logOut();
        CVRadarLog::write("before login");
        account().logIn();
        ensure("no file", !account().has(LOG_FILE));
    }

    // A new file starts with its two header lines; the session's first line names the version; then the event,
    // tab-separated: time, event, name, key, details, with tabs and line breaks in the text made spaces
    template<> template<>
    void radarlog_object::test<2>()
    {
        CVRadarLog::write("ticked by welcome", WREN, "Wren\tAshdown", "line one\nline two\r");
        const std::vector<std::string> written = lines(account().read(LOG_FILE));
        ensure_equals("four lines", written.size(), (size_t)4);
        ensure("header", written[0].starts_with("# "));
        ensure_equals("columns", written[1], std::string("# time (UTC)\tevent\tname\tkey\tdetails"));

        const std::vector<std::string> session = fields(written[2]);
        ensure_equals("session fields", session.size(), (size_t)5);
        ensure_equals(session[1], std::string("session started"));
        ensure_equals(session[4], std::string("Companion Test 7.4.0.1"));

        const std::vector<std::string> event = fields(written[3]);
        ensure_equals("event fields", event.size(), (size_t)5);
        ensure("UTC time", event[0].ends_with("Z"));
        ensure_equals(event[1], std::string("ticked by welcome"));
        ensure_equals(event[2], std::string("Wren Ashdown"));
        ensure_equals(event[3], WREN.asString());
        ensure_equals(event[4], std::string("line one line two "));
    }

    // Later lines: no second header or session line; no key for no one
    template<> template<>
    void radarlog_object::test<3>()
    {
        CVRadarLog::write("I arrived", LLUUID::null, {}, "Bluebell Bay");
        const std::vector<std::string> written = lines(account().read(LOG_FILE));
        ensure_equals("one more line", written.size(), (size_t)5);
        const std::vector<std::string> event = fields(written[4]);
        ensure_equals(event[1], std::string("I arrived"));
        ensure_equals("no name", event[2], std::string());
        ensure_equals("no key", event[3], std::string());
        ensure_equals(event[4], std::string("Bluebell Bay"));
    }

    // About someone whose name isn't known yet: written once the name arrives, with the event's time
    template<> template<>
    void radarlog_object::test<4>()
    {
        CVRadarLog::writeAbout("came into chat range", WREN, "12.0 m");
        ensure_equals("waits for the name", lines(account().read(LOG_FILE)).size(), (size_t)5);
        const std::string before = LLDate::now().asString();
        answer("Wren", "wrenashdown");
        const std::vector<std::string> written = lines(account().read(LOG_FILE));
        ensure_equals("written", written.size(), (size_t)6);
        const std::vector<std::string> event = fields(written[5]);
        ensure("time of the event, not later", event[0] <= before);
        ensure_equals(event[1], std::string("came into chat range"));
        ensure("complete name", event[2].starts_with("Wren"));
        ensure_equals(event[3], WREN.asString());
        ensure_equals(event[4], std::string("12.0 m"));
    }
}
