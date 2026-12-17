/**
 * @file cvradararrivals_test.cpp
 * @brief Tests for who came within chat range after we arrived, and its saved state (cvradararrivals.h).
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

#include "../cvradararrivals.h"
#include "../cvradarchecks.h"
#include "../cvradarhooks.h"
#include "../cvradarlog.h"
#include "cvtestaccount.h"
#include "llcontrol.h"
#include "lldate.h"
#include "llsdserialize.h"
#include "llsdutil.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

// The viewer's settings group (CVRadarMemoryHours, CVDebugRadarArrivalSettleSecs); the viewer's own in the viewer
LLControlGroup gSavedSettings("Global");

// Stand-ins for the parts that need the viewer: the log records its lines; the list and its checkbox column
// (registered by the ticks) do nothing.
namespace
{
    std::vector<std::string> sLog;

    size_t logged(const std::string& start)
    {
        return std::count_if(sLog.begin(), sLog.end(), [&](const std::string& line) { return line.starts_with(start); });
    }
}

void CVRadarLog::write(std::string_view event, const LLUUID& avatar_id, std::string_view, std::string_view details)
{
    sLog.push_back(std::string(event) + "|" + (avatar_id.notNull() ? avatar_id.asString() : std::string()) + "|" + std::string(details));
}

void CVRadarLog::writeAbout(std::string_view event, const LLUUID& avatar_id, std::string_view details)
{
    write(event, avatar_id, {}, details);
}

void CVRadarHooks::refreshSoon()
{
}

void CVRadarHooks::addCheckboxColumn(const std::string&, U32, std::function<bool(const LLUUID&)>, std::function<void(const LLUUID&, bool)>)
{
}

namespace
{
    const LLUUID REGION("40000000-0000-0000-0000-0000000000a1");
    const LLUUID OTHER_REGION("40000000-0000-0000-0000-0000000000a2");
    const LLUUID ARRIVED_EARLIER("40000000-0000-0000-0000-000000000001");  // saved as arrived
    const LLUUID STAYED("40000000-0000-0000-0000-000000000002");           // saved within chat range, still here
    const LLUUID CAME_WHILE_AWAY("40000000-0000-0000-0000-000000000003");  // not in the saved state
    const LLUUID FAR("40000000-0000-0000-0000-000000000004");              // out of chat range, comes closer later
    const LLUUID STRANGER("40000000-0000-0000-0000-000000000005");
    const LLUUID LATECOMER("40000000-0000-0000-0000-000000000006");
    const LLUUID UNKNOWN("40000000-0000-0000-0000-000000000007");
    const char* const STATE_FILE = "radar_arrivals.xml";
    constexpr F32 CHAT_RANGE = 20.f;
    const time_t T = time(nullptr);

    const std::function<std::string()> PLACE = []() { return std::string("Bluebell Bay / Harbour"); };

    time_t seen(const LLUUID& id, F32 range, time_t now, time_t first_seen = 0)
    {
        if (!first_seen)
        {
            first_seen = now;
        }
        CVRadarArrivals::avatarSeen(id, range, CHAT_RANGE, now, first_seen);
        return first_seen;
    }

    LLSD savedState(const CVTestAccount& account)
    {
        LLSD state;
        std::istringstream in(account.read(STATE_FILE));
        LLSDSerialize::fromXML(state, in);
        return state;
    }

    bool holds(const LLSD& array, const LLUUID& id)
    {
        for (const LLSD& entry : llsd::inArray(array))
        {
            if (entry.asUUID() == id)
            {
                return true;
            }
        }
        return false;
    }
}

namespace tut
{
    // One account and one session for the whole file, as in the viewer: each test goes on from the last
    struct radararrivals_data
    {
        static CVTestAccount& account()
        {
            static CVTestAccount sAccount;
            return sAccount;
        }
        radararrivals_data()
        {
            sLog.clear();
            if (!gSavedSettings.controlExists("CVRadarMemoryHours"))
            {
                gSavedSettings.declareF32("CVRadarMemoryHours", 3.f, "test");
                gSavedSettings.declareF32("CVDebugRadarArrivalSettleSecs", 30.f, "test");
            }
        }
    };
    typedef test_group<radararrivals_data> radararrivals_group;
    typedef radararrivals_group::object radararrivals_object;
    tut::radararrivals_group radararrivals_testgroup("CVRadarArrivals");

    // Logging back in to the saved region: the saved arrivals come back, people saved on the list keep the
    // time they were first seen, and whoever is within chat range but wasn't then came while we were away
    template<> template<>
    void radararrivals_object::test<1>()
    {
        LLSD state;
        state["saved"] = LLDate(LLDate::now().secondsSinceEpoch() - 600.0);
        state["arrived"] = llsd::array(ARRIVED_EARLIER);
        state["region"] = REGION;
        state["first_seen"][STAYED.asString()] = LLDate((F64)(T - 1000));
        state["first_seen"][FAR.asString()] = LLDate((F64)(T - 900));
        state["in_chat_range"] = llsd::array(STAYED);
        std::ostringstream out;
        LLSDSerialize::toPrettyXML(state, out);
        account().write(STATE_FILE, out.str());

        CVRadarArrivals::updateStarted(T, REGION, false, PLACE);
        ensure("brought back", logged("earlier arrivals brought back||saved 0.2 hours ago; 1 arrivals; 2 were nearby, 1 within chat range") == 1);
        ensure("saved arrival", CVRadarArrivals::arrived(ARRIVED_EARLIER));

        ensure_equals("saved first seen kept", seen(STAYED, 5.f, T), T - 1000);
        ensure("still here: not an arrival", !CVRadarArrivals::arrived(STAYED));
        seen(CAME_WHILE_AWAY, 8.f, T);
        ensure("came while away", CVRadarArrivals::arrived(CAME_WHILE_AWAY));
        ensure("logged", logged("came into chat range while I was away|" + CAME_WHILE_AWAY.asString() + "|8.0 m") == 1);
        ensure_equals("out of range: saved first seen kept too", seen(FAR, 50.f, T), T - 900);
        ensure("out of range: not an arrival", !CVRadarArrivals::arrived(FAR));
        CVRadarArrivals::updateEnded(T);
        ensure_equals("nearby", CVRadarArrivals::nearby().size(), (size_t)3);
    }

    // Once settled: the arrival is logged once, with who was already here; then whoever comes within chat
    // range has arrived, and is waiting for a greeting until ticked
    template<> template<>
    void radararrivals_object::test<2>()
    {
        CVRadarArrivals::updateStarted(T + 31, REGION, false, PLACE);
        ensure("came back", logged("I came back||Bluebell Bay / Harbour; 1 already within chat range") == 1);
        ensure("already here", logged("already here|" + STAYED.asString()) == 1);
        CVRadarArrivals::updateStarted(T + 32, REGION, false, PLACE);
        ensure("logged once", logged("I came back") == 1);

        ensure_equals("settled: first seen no longer replaced", seen(STAYED, 3.f, T + 32, T + 5), T + 5);
        ensure("already here stays so", !CVRadarArrivals::arrived(STAYED));
        seen(FAR, 10.f, T + 32);
        ensure("came closer: arrived", CVRadarArrivals::arrived(FAR));
        ensure("logged", logged("came into chat range|" + FAR.asString() + "|10.0 m") == 1);
        ensure("needs greeting", CVRadarArrivals::needsGreeting(FAR));
        CVRadarChecks::setTicked(FAR, true, false);
        ensure("ticked: greeted", !CVRadarArrivals::needsGreeting(FAR));
        ensure("still an arrival", CVRadarArrivals::arrived(FAR));
        seen(UNKNOWN, -1.f, T + 32);
        ensure("unknown range: not an arrival", !CVRadarArrivals::arrived(UNKNOWN));
    }

    // Leaving before a greeting is logged; the state is saved as it changes: arrivals, the region, who is
    // on the list since when, and who is within chat range
    template<> template<>
    void radararrivals_object::test<3>()
    {
        CVRadarArrivals::updateEnded(T + 32);
        ensure("left before greeting", logged("left before greeting|" + CAME_WHILE_AWAY.asString()) == 1);
        ensure("a ticked one leaving isn't", logged("left before greeting|" + FAR.asString()) == 0);

        const LLSD state = savedState(account());
        ensure("arrivals", holds(state["arrived"], ARRIVED_EARLIER) && holds(state["arrived"], CAME_WHILE_AWAY) &&
                               holds(state["arrived"], FAR) && state["arrived"].size() == 3);
        ensure("region", state["region"].asUUID() == REGION);
        ensure_equals("first seen", (time_t)state["first_seen"][STAYED.asString()].asDate().secondsSinceEpoch(), T + 5);
        ensure("on the list", state["first_seen"].has(FAR.asString()) && state["first_seen"].has(UNKNOWN.asString()));
        ensure("within chat range", holds(state["in_chat_range"], STAYED) && holds(state["in_chat_range"], FAR) &&
                                        state["in_chat_range"].size() == 2);
    }

    // A teleport within the region is an arrival too, and not a return: whoever is near when we land was
    // already there
    template<> template<>
    void radararrivals_object::test<4>()
    {
        CVRadarArrivals::updateStarted(T + 40, REGION, true, PLACE);
        seen(STRANGER, 5.f, T + 40);
        ensure("near on landing: not an arrival", !CVRadarArrivals::arrived(STRANGER));
        CVRadarArrivals::updateStarted(T + 71, REGION, false, PLACE);
        ensure("arrived, not came back", logged("I arrived||Bluebell Bay / Harbour; 1 already within chat range") == 1);
        seen(LATECOMER, 5.f, T + 71);
        ensure("after settling: an arrival", CVRadarArrivals::arrived(LATECOMER));
    }

    // Another region: a new arrival; earlier arrivals are kept. Saving once a minute while there is anything,
    // and nothing saved when nothing is remembered
    template<> template<>
    void radararrivals_object::test<5>()
    {
        CVRadarArrivals::updateStarted(T + 100, OTHER_REGION, false, PLACE);
        seen(STRANGER, 3.f, T + 100);
        ensure("near on arrival", !CVRadarArrivals::arrived(STRANGER));
        ensure("earlier arrivals kept", CVRadarArrivals::arrived(LATECOMER));
        CVRadarArrivals::updateEnded(T + 100);
        ensure("saved for the new region", savedState(account())["region"].asUUID() == OTHER_REGION);

        // The minute counts from the real time of the last save, as the radar's updates do
        account().remove(STATE_FILE);
        const time_t now = time(nullptr);
        CVRadarArrivals::updateStarted(now + 1, OTHER_REGION, false, PLACE);
        CVRadarArrivals::updateEnded(now + 1);
        ensure("nothing changed: not saved again yet", !account().has(STATE_FILE));
        CVRadarArrivals::updateStarted(now + 61, OTHER_REGION, false, PLACE);
        CVRadarArrivals::updateEnded(now + 61);
        ensure("saved after a minute", account().has(STATE_FILE));

        account().remove(STATE_FILE);
        gSavedSettings.setF32("CVRadarMemoryHours", 0.f);
        CVRadarArrivals::updateStarted(T + 300, OTHER_REGION, false, PLACE);
        seen(UNKNOWN, 4.f, T + 300);
        CVRadarArrivals::updateEnded(T + 300);
        ensure("arrived", CVRadarArrivals::arrived(UNKNOWN));
        ensure("memory off: not saved", !account().has(STATE_FILE));
        gSavedSettings.setF32("CVRadarMemoryHours", 3.f);
    }
}
