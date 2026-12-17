/**
 * @file cvradarchecks_test.cpp
 * @brief Tests for the Greeted checkbox column's ticks and their saved state (cvradarchecks.h).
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

#include "../cvradarchecks.h"
#include "../cvradarhooks.h"
#include "../cvradarlog.h"
#include "cvtestaccount.h"
#include "llcontrol.h"
#include "lldate.h"
#include "llsdserialize.h"
#include "llsdutil.h"

#include <sstream>
#include <string>
#include <vector>

// The viewer's settings group (CVRadarMemoryHours); the viewer's own in the viewer
LLControlGroup gSavedSettings("Global");

// Stand-ins for the parts that need the viewer: the log records its lines, the list counts its refreshes, and
// the checkbox column keeps what it was given so a test can click it.
namespace
{
    std::vector<std::string> sLog;
    int sRefreshes = 0;
    // A function-local static: the code under test registers its column from a static initialiser
    struct Column
    {
        std::string mName;
        U32 mBit = 0;
        std::function<bool(const LLUUID&)> mTicked;
        std::function<void(const LLUUID&, bool)> mClicked;
    };
    Column& column()
    {
        static Column sColumn;
        return sColumn;
    }

    bool logged(const std::string& start)
    {
        for (const std::string& line : sLog)
        {
            if (line.starts_with(start))
            {
                return true;
            }
        }
        return false;
    }
}

void CVRadarLog::write(std::string_view event, const LLUUID& avatar_id, std::string_view, std::string_view details)
{
    sLog.push_back(std::string(event) + " " + avatar_id.asString() + " " + std::string(details));
}

void CVRadarLog::writeAbout(std::string_view event, const LLUUID& avatar_id, std::string_view details)
{
    write(event, avatar_id, {}, details);
}

void CVRadarHooks::refreshSoon()
{
    ++sRefreshes;
}

void CVRadarHooks::addCheckboxColumn(const std::string& name, U32 bit, std::function<bool(const LLUUID&)> ticked,
                                     std::function<void(const LLUUID&, bool)> clicked)
{
    column() = { name, bit, std::move(ticked), std::move(clicked) };
}

namespace
{
    const LLUUID WREN("20000000-0000-0000-0000-000000000001");
    const LLUUID PEBBLE("20000000-0000-0000-0000-000000000002");
    const LLUUID THISTLE("20000000-0000-0000-0000-000000000003");
    const char* const STATE_FILE = "radar_ticks.xml";

    std::string savedState(F64 age_seconds, const std::vector<LLUUID>& ticked)
    {
        LLSD state;
        state["saved"] = LLDate(LLDate::now().secondsSinceEpoch() - age_seconds);
        state["ticked"] = LLSD::emptyArray();
        for (const LLUUID& id : ticked)
        {
            state["ticked"].append(id);
        }
        std::ostringstream out;
        LLSDSerialize::toPrettyXML(state, out);
        return out.str();
    }

    std::vector<LLUUID> savedTicks(const CVTestAccount& account)
    {
        LLSD state;
        std::istringstream in(account.read(STATE_FILE));
        LLSDSerialize::fromXML(state, in);
        std::vector<LLUUID> ticked;
        for (const LLSD& id : llsd::inArray(state["ticked"]))
        {
            ticked.push_back(id.asUUID());
        }
        std::sort(ticked.begin(), ticked.end());
        return ticked;
    }
}

namespace tut
{
    // One account for the whole file: the ticks are loaded once, on the first radar update after login
    struct radarchecks_data
    {
        static CVTestAccount& account()
        {
            static CVTestAccount sAccount;
            return sAccount;
        }
        radarchecks_data()
        {
            sLog.clear();
            sRefreshes = 0;
            if (!gSavedSettings.controlExists("CVRadarMemoryHours"))
            {
                gSavedSettings.declareF32("CVRadarMemoryHours", 3.f, "test");
            }
            gSavedSettings.setF32("CVRadarMemoryHours", 3.f);
        }
    };
    typedef test_group<radarchecks_data> radarchecks_group;
    typedef radarchecks_group::object radarchecks_object;
    tut::radarchecks_group radarchecks_testgroup("CVRadarChecks");

    // How long saved state is remembered: CVRadarMemoryHours, and never when it is 0
    template<> template<>
    void radarchecks_object::test<1>()
    {
        ensure("just saved", CVRadarChecks::remembers(0.0));
        ensure("three hours", CVRadarChecks::remembers(3 * 3600.0));
        ensure("a second more", !CVRadarChecks::remembers(3 * 3600.0 + 1.0));
        ensure("saved in the future", !CVRadarChecks::remembers(-1.0));
        gSavedSettings.setF32("CVRadarMemoryHours", 0.f);
        ensure("nothing remembered", !CVRadarChecks::remembers(0.0));
    }

    // The first radar update after login brings back ticks saved within the memory time
    template<> template<>
    void radarchecks_object::test<2>()
    {
        account().write(STATE_FILE, savedState(3600.0, { WREN, PEBBLE }));
        ensure("not loaded before the radar runs", !CVRadarChecks::isTicked(WREN));
        CVRadarHooks::updateStarted(time(nullptr));
        ensure("Wren back", CVRadarChecks::isTicked(WREN));
        ensure("Pebble back", CVRadarChecks::isTicked(PEBBLE));
        ensure("Thistle never ticked", !CVRadarChecks::isTicked(THISTLE));
        ensure("logged", logged("earlier ticks brought back 00000000-0000-0000-0000-000000000000 saved 1.0 hours ago; 2 ticked"));
        ensure_equals("list refreshed", sRefreshes, 1);

        // Loaded once only
        account().write(STATE_FILE, savedState(0.0, { THISTLE }));
        CVRadarHooks::updateStarted(time(nullptr));
        ensure("not loaded again", !CVRadarChecks::isTicked(THISTLE));
    }

    // Ticking: by hand is logged and told to the features listening; by a feature is not. A change refreshes
    // the list; the same state again changes nothing.
    template<> template<>
    void radarchecks_object::test<3>()
    {
        std::vector<std::pair<LLUUID, bool>> heard;
        CVRadarChecks::onTickedByHand([&](const LLUUID& id, bool ticked) { heard.emplace_back(id, ticked); });

        CVRadarChecks::setTicked(THISTLE, true, false);
        ensure("ticked by a feature", CVRadarChecks::isTicked(THISTLE));
        ensure("not logged", sLog.empty());
        ensure("not told", heard.empty());
        ensure_equals("refreshed", sRefreshes, 1);

        CVRadarChecks::setTicked(THISTLE, true, true);
        ensure("already ticked: nothing logged", sLog.empty());
        ensure_equals("already ticked: no refresh", sRefreshes, 1);

        CVRadarChecks::setTicked(THISTLE, false, true);
        ensure("unticked by hand", !CVRadarChecks::isTicked(THISTLE));
        ensure("logged", logged("unticked by hand " + THISTLE.asString()));
        ensure_equals("told", heard.size(), (size_t)1);
        ensure("told who and how", heard[0] == std::make_pair(THISTLE, false));
        heard.clear();
        // Later tests run without this listener's captures
        CVRadarChecks::setTicked(THISTLE, false, false);
        ensure("untick by a feature when not ticked: no change", heard.empty());
    }

    // The checkbox column: the Greeted column's bit, a box ticked as the person is, and a click ticks by hand
    template<> template<>
    void radarchecks_object::test<4>()
    {
        ensure_equals("column", column().mName, std::string("greeted"));
        ensure_equals("bit", column().mBit, (U32)1024);
        ensure("Wren's box ticked", column().mTicked(WREN));
        ensure("Thistle's box not", !column().mTicked(THISTLE));
        column().mClicked(THISTLE, true);
        ensure("click ticks", CVRadarChecks::isTicked(THISTLE));
        ensure("by hand", logged("ticked by hand " + THISTLE.asString()));
    }

    // Saving: when the ticks change, and once a minute while there are any, so the file's time says when the
    // viewer closed; nothing is saved when nothing is remembered
    template<> template<>
    void radarchecks_object::test<5>()
    {
        const time_t now = time(nullptr);
        CVRadarChecks::setTicked(PEBBLE, false, false);
        CVRadarHooks::updateEnded(now);
        std::vector<LLUUID> expected = { WREN, THISTLE };
        std::sort(expected.begin(), expected.end());
        ensure("saved on change", savedTicks(account()) == expected);

        account().remove(STATE_FILE);
        CVRadarHooks::updateEnded(now + 1);
        ensure("nothing changed: not saved again yet", !account().has(STATE_FILE));
        CVRadarHooks::updateEnded(now + 120);
        ensure("saved after a minute", savedTicks(account()) == expected);

        account().remove(STATE_FILE);
        gSavedSettings.setF32("CVRadarMemoryHours", 0.f);
        CVRadarChecks::setTicked(PEBBLE, true, false);
        CVRadarHooks::updateEnded(now + 121);
        ensure("memory off: not saved", !account().has(STATE_FILE));
    }
}
