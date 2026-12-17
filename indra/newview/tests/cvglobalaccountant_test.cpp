/**
 * @file cvglobalaccountant_test.cpp
 * @brief Tests for reading the money logs (cvglobalaccountant.h), ported from the app's ledger.test.js. All names are invented.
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

#include "../cvglobalaccountant.h"
#include "lldate.h"
#include "llsdserialize.h"

#include <sstream>

using namespace CVGlobalAccountant;

namespace
{
    const std::string HEADER =
        "# Every change of the L$ balance, written by the viewer. Tab-separated:\n"
        "# time (UTC)\tchange\tbalance after\tfrom or to\tobject or item\tkind\tkey of from or to\n";

    const std::string LOG = HEADER +
        "2026-11-20T18:00:00.00Z\t0\t1000\t\t\tbalance at login\t\n"
        "2026-11-20T18:05:00.00Z\t+250\t1250\tTamsin Quillon (tamsin.quillon)\t\tpayment\t11111111-2222-3333-4444-555555555555\n"
        "2026-11-20T18:10:00.00Z\t-100\t1150\tPixelfern (pixelfern)\tTip Jar\tpaid an object\t\n"
        "not a line\n"
        "2026-11-20T18:20:00.00Z\tx\t5\t\t\t\t\n"
        "\n";

    F64 at(const std::string& iso)
    {
        return LLDate(iso).secondsSinceEpoch();
    }

    Entry entry(F64 time, S64 change, const std::string& name, const std::string& object, const std::string& kind, const std::string& key)
    {
        Entry e;
        e.time = time;
        e.change = change;
        e.name = name;
        e.object = object;
        e.kind = kind;
        e.key = key;
        return e;
    }
}

namespace tut
{
    struct accountant_data
    {
    };
    typedef test_group<accountant_data> accountant_group;
    typedef accountant_group::object accountant_object;
    tut::accountant_group accountant_testgroup("CVGlobalAccountant");

    // Account folders: names with one underscore, minus the viewer's folders; display names
    template<> template<>
    void accountant_object::test<1>()
    {
        for (const char* ok : { "luna_witch", "pixelfern_resident", "corvid_velvetyne.harbor_light" })
        {
            ensure(ok, isAccountFolder(ok));
        }
        for (const char* no : { "cache", "logs", "data", "user_settings", "browser_profile", "a_b_c", ".hidden_x", "_x", "x_", "a b_c", "a_b." })
        {
            ensure(no, !isAccountFolder(no));
        }
        ensure_equals(displayName("pixelfern_resident"), std::string("pixelfern"));
        ensure_equals(displayName("tamsin_quillon"), std::string("tamsin.quillon"));
        ensure_equals(displayName("corvid_velvetyne.harbor_light"), std::string("Corvid Velvetyne (harbor light)"));
    }

    // Parsing skips comments, short and malformed lines; the header names the currency
    template<> template<>
    void accountant_object::test<2>()
    {
        const Log log = parseLog(LOG);
        ensure_equals(log.currency, std::string("L$"));
        ensure_equals("entries", log.entries.size(), (size_t)3);
        const Entry& e = log.entries[1];
        ensure_equals(e.time, at("2026-11-20T18:05:00.00Z"));
        ensure_equals(e.change, (S64)250);
        ensure_equals(e.balance, (S64)1250);
        ensure_equals(e.name, std::string("Tamsin Quillon (tamsin.quillon)"));
        ensure_equals(e.object, std::string());
        ensure_equals(e.kind, std::string("payment"));
        ensure_equals(e.key, std::string("11111111-2222-3333-4444-555555555555"));
        ensure_equals(log.entries[2].change, (S64)-100);

        std::string other = HEADER;
        other.replace(other.find("L$"), 2, "OS$");
        ensure_equals(parseLog(other).currency, std::string("OS$"));
        ensure_equals("Windows line ends", parseLog("2026-11-20T18:00:00Z\t+5\t5\r\n").entries.size(), (size_t)1);
    }

    // Rows: largest first, no log last, then by name; an account without a log has no balance
    template<> template<>
    void accountant_object::test<3>()
    {
        std::vector<Row> rows(5);
        const char* names[] = { "b", "c", "a", "d", "e" };
        const S64 balances[] = { 0, 0, 0, 40, -3 };
        const bool has[] = { false, true, false, true, true };
        for (S32 i = 0; i < 5; ++i)
        {
            rows[i].name = names[i];
            rows[i].balance = balances[i];
            rows[i].has_balance = has[i];
        }
        std::sort(rows.begin(), rows.end(), rowBefore);
        std::string order;
        for (const Row& r : rows)
        {
            order += r.name;
        }
        ensure_equals(order, std::string("dceab"));

        const Row none = summarize("pixelfern_resident", Log());
        ensure("no balance", !none.has_balance);
        ensure_equals(none.name, std::string("pixelfern"));
        const Row luna = summarize("luna_witch", parseLog(LOG));
        ensure_equals(luna.balance, (S64)1150);
        ensure_equals(luna.as_of, at("2026-11-20T18:10:00.00Z"));
    }

    // Ledger: income and expenses newest first, logins left out
    template<> template<>
    void accountant_object::test<4>()
    {
        std::vector<Entry> income;
        std::vector<Entry> expenses;
        splitLedger(parseLog(LOG), income, expenses);
        ensure_equals(income.size(), (size_t)1);
        ensure_equals(income[0].change, (S64)250);
        ensure_equals(expenses.size(), (size_t)1);
        ensure_equals(expenses[0].object, std::string("Tip Jar"));
    }

    // Name cache: user name to key and display name, from the LLSD file
    template<> template<>
    void accountant_object::test<5>()
    {
        const std::string xml =
            "<llsd><map><key>agents</key><map>"
            "<key>11111111-2222-3333-4444-555555555555</key><map>"
            "<key>display_name</key><string>Fern &amp; Moss</string>"
            "<key>display_name_expires</key><date>2026-11-24T05:56:45.49Z</date>"
            "<key>username</key><string>pixelfern</string></map>"
            "<key>66666666-7777-8888-9999-000000000000</key><map><key>username</key><string>tamsin.quillon</string></map>"
            "<key>not-a-key</key><map><key>username</key><string>nobody</string></map>"
            "</map></map></llsd>";
        std::istringstream in(xml);
        LLSD cache;
        ensure("parsed", LLSDSerialize::fromXML(cache, in) > 0);
        const std::map<std::string, Known> names = parseNameCache(cache);
        ensure_equals(names.size(), (size_t)2);
        ensure_equals(names.at("pixelfern").id, LLUUID("11111111-2222-3333-4444-555555555555"));
        ensure_equals(names.at("pixelfern").display_name, std::string("Fern & Moss"));
        ensure_equals(names.at("tamsin.quillon").display_name, std::string());
    }

    // Second Life user names, full names, profile picture IDs, amounts
    template<> template<>
    void accountant_object::test<6>()
    {
        ensure_equals(slUsername("pixelfern_resident"), std::string("pixelfern"));
        ensure_equals(slUsername("corvid_velvetyne.harbor_light"), std::string());
        ensure_equals(fullName("pixelfern", "Fern & Moss"), std::string("Fern & Moss (pixelfern)"));
        ensure_equals(fullName("tamsin.quillon", "Tamsin Quillon"), std::string("tamsin.quillon"));
        ensure_equals(fullName("tamsin.quillon", ""), std::string("tamsin.quillon"));

        auto page = [](const std::string& id) { return "<head><meta name=\"imageid\" content=\"" + id + "\"></head>"; };
        ensure_equals(profileImageId(page("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee")), LLUUID("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"));
        ensure("no picture", profileImageId(page("00000000-0000-0000-0000-000000000000")).isNull());
        ensure("no meta", profileImageId("<html></html>").isNull());

        ensure_equals(amountText("L$", true, 1250), std::string("L$1,250"));
        ensure_equals(amountText("L$", true, -100), std::string("-L$100"));
        ensure_equals(amountText("L$", true, 1234567), std::string("L$1,234,567"));
        ensure_equals(amountText("OS$", false, 0), std::string("OS$-"));
    }

    // Grouping by counterparty: by key, newest name, largest total first; expenses by size, not sign
    template<> template<>
    void accountant_object::test<7>()
    {
        const F64 t9 = at("2026-11-29T12:00:00Z");
        const F64 t7 = at("2026-11-27T12:00:00Z");
        const std::vector<Entry> newest_first = {
            entry(t9, 50, "Fern Moss (pixelfern)", "", "payment", "k1"),
            entry(at("2026-11-28T12:00:00Z"), 300, "Tamsin Quillon", "Tip Jar", "paid an object", "k2"),
            entry(t7, 100, "Pixelfern (pixelfern)", "", "payment", "k1"),
            entry(at("2026-11-26T12:00:00Z"), 5, "", "", "stipend", ""),
            entry(at("2026-11-25T12:00:00Z"), 5, "", "", "stipend", ""),
        };
        const std::vector<Group> groups = groupByCounterparty(newest_first);
        ensure_equals(groups.size(), (size_t)3);
        ensure_equals(groups[0].name, std::string("Tamsin Quillon"));
        ensure_equals(groups[0].total, (S64)300);
        ensure_equals(groups[1].name, std::string("Fern Moss (pixelfern)"));
        ensure_equals(groups[1].total, (S64)150);
        ensure_equals(groups[1].count, 2);
        ensure_equals(groups[1].last, t9);
        ensure_equals(groups[1].entries[1].time, t7);
        ensure_equals(groups[2].name, std::string("stipend"));
        ensure_equals(groups[2].total, (S64)10);

        const std::vector<Group> spent = groupByCounterparty({ entry(0, -5, "a", "", "", "a"), entry(0, -50, "b", "", "", "b") });
        ensure_equals(spent[0].id, std::string("b"));
    }
}
