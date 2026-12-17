/**
 * @file cvglobalaccountant.h
 * @brief Global Accountant: every account's L$ balance and transactions, from the money logs.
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

#ifndef CV_GLOBALACCOUNTANT_H
#define CV_GLOBALACCOUNTANT_H

#include "llsd.h"
#include "lluuid.h"

#include <map>
#include <string>
#include <vector>

// Reading the money logs the viewer writes, one per account: <user data folder>/<account>/money_log.txt
// (fsmoneylog.cpp), newest line last:
//
//   # Every change of the L$ balance, written by the viewer. Tab-separated:
//   # time (UTC)<TAB>change<TAB>balance after<TAB>from or to<TAB>object or item<TAB>kind<TAB>key of from or to
//   2026-11-20T18:04:11.52Z<TAB>+250<TAB>1250<TAB>Some Name (some.name)<TAB><TAB>payment<TAB><uuid>
//
// "balance at login" lines have a change of 0 and only record the balance. Everything here works on text and
// values, not files, so it can be tested; the floater (cvfloaterglobalaccountant.cpp) reads the files.
// Ported from the Global Accountant app's ledger.js.
namespace CVGlobalAccountant
{
    struct Entry
    {
        F64 time = 0.0;     // seconds since the epoch, UTC
        S64 change = 0;
        S64 balance = 0;
        std::string name;   // from or to
        std::string object; // object or item
        std::string kind;
        std::string key;    // of from or to
    };

    struct Log
    {
        std::string currency = "L$";
        std::vector<Entry> entries; // oldest first
    };

    // A row of the Avatars list
    struct Row
    {
        std::string folder;
        std::string name;
        std::string currency = "L$";
        bool has_balance = false;   // false: no money log ("L$-", below L$0)
        S64 balance = 0;
        F64 as_of = 0.0;
        LLUUID avatar_id;           // a known Second Life account, for its picture
    };

    // Transactions with one sender or receiver
    struct Group
    {
        std::string id;
        std::string name;
        S64 total = 0;
        S32 count = 0;
        F64 last = 0.0;
        std::vector<Entry> entries; // newest first
    };

    // A known Second Life account, from the viewer's name cache
    struct Known
    {
        LLUUID id;
        std::string display_name;
    };

    // Account folders are "first_last" on Second Life ("name_resident" for single names) and "first_last.grid" on
    // other grids, in lower case. The viewer's other folders (cache, logs, data...) have no underscore.
    bool isAccountFolder(const std::string& name);

    // "luna_witch" -> "luna.witch", "pixelfern_resident" -> "pixelfern" (Second Life user names);
    // "corvid_velvetyne.harbor_light" -> "Corvid Velvetyne (harbor light)"
    std::string displayName(const std::string& folder);

    // A money log; comments, short and malformed lines are skipped. The header names the grid's currency.
    Log parseLog(const std::string& text);

    // The Avatars list's row for an account
    Row summarize(const std::string& folder, const Log& log);

    // Largest balance first; accounts without a log last; then by name
    bool rowBefore(const Row& a, const Row& b);

    // Income and expenses, newest first; logins and balance-only lines (change 0) left out
    void splitLedger(const Log& log, std::vector<Entry>& income, std::vector<Entry>& expenses);

    // Transactions grouped by who sent or received them, largest total (by size) first. Grouped by the other
    // side's key, so a changed display name stays one group (labelled with the newest name); entries without a key
    // by name, then by object or kind (system payments). Expects entries newest first, as splitLedger gives.
    std::vector<Group> groupByCounterparty(const std::vector<Entry>& newest_first);

    // The viewer's name cache (avatar_name_cache.xml, parsed): user name -> key and display name
    std::map<std::string, Known> parseNameCache(const LLSD& cache);

    // The Second Life user name an account folder belongs to; empty for other grids
    std::string slUsername(const std::string& folder);

    // "Display Name (user.name)", or just the user name when the display name adds nothing
    std::string fullName(const std::string& username, const std::string& display_name);

    // The profile picture's ID from a world.secondlife.com/resident/<key> page; null if none
    LLUUID profileImageId(const std::string& html);

    // "L$1,250", "-L$100", "L$-" (no balance)
    std::string amountText(const std::string& currency, bool has_amount, S64 amount);
}

#endif // CV_GLOBALACCOUNTANT_H
