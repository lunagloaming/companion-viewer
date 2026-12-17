/**
 * @file cvfloatergreetings.h
 * @brief The Greetings floater: the pattern lists our chat features use, one tab per feature's list.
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

#ifndef CV_FLOATERGREETINGS_H
#define CV_FLOATERGREETINGS_H

#include "llfloater.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

class LLLineEditor;
class LLPanel;
class LLTextBox;
class LLTextEditor;

// A tab of the Greetings floater, added by the feature whose pattern lists it edits. Its panel (built from
// mPanelFile) has a text editor per list, one regular expression per line, saved as it is typed; a text box
// "errors" listing patterns that aren't valid; a line editor "test" and a text box "result" showing what
// mTry makes of a line typed there (with the panel, for its strings).
struct CVGreetingsTab
{
    S32                                                         mOrder = 0;     // tabs left to right
    std::string                                                 mPanelFile;
    std::vector<std::pair<std::string, std::string>>            mLists;         // editor control, setting
    std::function<std::string(const LLPanel& panel, const std::string& line)> mTry;
};

class CVFloaterGreetings : public LLFloater
{
public:
    // These, the tabs and the lines of a list, are in cvfloatergreetingstabs.cpp, which links without the
    // viewer so it can be tested.

    // From a feature's own file, at startup
    static void addTab(CVGreetingsTab tab);
    // In the order they are shown
    static const std::vector<CVGreetingsTab>& tabs();

    // The words of a line that could be names, once filler words are left out, for the tabs' results
    static std::string nameWords(const std::string& text);

    // A list's text, one pattern a line: the lines that aren't empty, and back
    static std::vector<std::string> splitLines(const std::string& text);
    static std::string joinLines(const std::vector<std::string>& lines);

    CVFloaterGreetings(const LLSD& key);
    bool postBuild() override;
    void onOpen(const LLSD& key) override;

private:
    struct List
    {
        LLTextEditor*   mEditor = nullptr;
        std::string     mSetting;
    };
    struct Tab
    {
        LLPanel*                                                    mPanel = nullptr;
        std::vector<List>                                           mLists;
        LLTextBox*                                                  mErrors = nullptr;
        LLLineEditor*                                               mTest = nullptr;
        LLTextBox*                                                  mResult = nullptr;
        std::function<std::string(const LLPanel&, const std::string&)> mTry;
    };

    void onEdited(size_t tab);
    void refreshTab(size_t tab);

    std::vector<Tab> mTabs;
};

#endif // CV_FLOATERGREETINGS_H
