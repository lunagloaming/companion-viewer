/**
 * @file cvfloaterglobalaccountant.h
 * @brief Global Accountant: every account's L$ balance, income and expenses, from the money logs.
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

#ifndef CV_FLOATERGLOBALACCOUNTANT_H
#define CV_FLOATERGLOBALACCOUNTANT_H

#include "cvglobalaccountant.h"
#include "llfloater.h"
#include "lltimer.h"

class LLPanel;
class LLScrollListCtrl;
class LLTabContainer;

// Help > Global Accountant: an "Avatars" tab with every account of this viewer's user data folder and its balance,
// and one tab per avatar opened by double-clicking it, with its income and expenses. Read only; it follows changes
// to the logs while it is open. Works at the login screen too.
class CVFloaterGlobalAccountant : public LLFloater
{
public:
    CVFloaterGlobalAccountant(const LLSD& key);

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleKeyHere(KEY key, MASK mask) override;

    // Redraws every tab (the pictures lookup calls it when it found new pictures)
    void redraw();

private:
    // One avatar's tab
    struct Ledger
    {
        std::string folder;
        LLPanel* panel = nullptr;
        std::vector<CVGlobalAccountant::Group> income;
        std::vector<CVGlobalAccountant::Group> expenses;
    };

    // Reads the account folders, their logs and the name caches again if any of them changed (or always when
    // forced); true when something changed
    bool scan(bool force);
    CVGlobalAccountant::Row row(const std::string& folder) const;

    void drawAccounts();
    void drawLedger(Ledger& ledger);
    void drawGroups(LLScrollListCtrl* list, const std::vector<CVGlobalAccountant::Group>& groups, const std::string& currency);
    void drawEntries(Ledger& ledger, bool income);

    void openLedger(const std::string& folder);
    void closeLedger(LLPanel* panel);
    Ledger* ledgerOf(LLPanel* panel);

    std::string dateText(F64 time) const;
    std::string timeText(F64 time) const;

    LLTabContainer* mTabs = nullptr;
    LLScrollListCtrl* mAccountList = nullptr;
    std::vector<Ledger> mLedgers;

    std::map<std::string, CVGlobalAccountant::Log> mAccounts;      // account folder -> its log
    std::map<std::string, CVGlobalAccountant::Known> mNames;       // Second Life user name -> key, display name
    std::map<std::string, std::pair<std::string, CVGlobalAccountant::Log>> mParsedLogs; // file -> stamp, log
    std::string mStamp;  // what the last scan saw: every file's time and size
    LLTimer mScanTimer;
};

#endif // CV_FLOATERGLOBALACCOUNTANT_H
