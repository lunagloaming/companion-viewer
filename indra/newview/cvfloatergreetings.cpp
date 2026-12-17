/**
 * @file cvfloatergreetings.cpp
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

#include "llviewerprecompiledheaders.h"

#include "cvfloatergreetings.h"

#include "cvchatpatterns.h"
#include "lllineeditor.h"
#include "llpanel.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "lluictrlfactory.h"
#include "lltexteditor.h"

CVFloaterGreetings::CVFloaterGreetings(const LLSD& key)
    : LLFloater(key)
{
}

bool CVFloaterGreetings::postBuild()
{
    LLTabContainer* container = getChild<LLTabContainer>("greetings_tabs");
    const auto& registered_tabs = tabs();
    mTabs.reserve(registered_tabs.size()); // the callbacks hold indexes into it
    for (const CVGreetingsTab& registered_tab : registered_tabs)
    {
        LLPanel::Params params;
        LLPanel* panel = LLUICtrlFactory::create<LLPanel>(params);
        if (!panel->buildFromFile(registered_tab.mPanelFile))
        {
            LL_WARNS("Greetings") << "Can't build " << registered_tab.mPanelFile << LL_ENDL;
            delete panel;
            continue;
        }
        container->addTabPanel(LLTabContainer::TabPanelParams().panel(panel).label(panel->getLabel()));

        const size_t index = mTabs.size();
        Tab& tab = mTabs.emplace_back();
        tab.mPanel = panel;
        for (const auto& [control, setting] : registered_tab.mLists)
        {
            List list;
            list.mEditor = panel->getChild<LLTextEditor>(control);
            list.mSetting = setting;
            list.mEditor->setKeystrokeCallback([this, index](LLTextEditor*) { onEdited(index); });
            tab.mLists.push_back(list);
        }
        tab.mErrors = panel->getChild<LLTextBox>("errors");
        tab.mTest = panel->getChild<LLLineEditor>("test");
        tab.mResult = panel->getChild<LLTextBox>("result");
        tab.mTry = registered_tab.mTry;
        tab.mTest->setKeystrokeCallback([this, index](LLLineEditor*, void*) { refreshTab(index); }, nullptr);
    }
    if (!mTabs.empty())
    {
        container->selectFirstTab();
    }
    return true;
}

void CVFloaterGreetings::onOpen(const LLSD& key)
{
    for (size_t i = 0; i < mTabs.size(); ++i)
    {
        for (List& list : mTabs[i].mLists)
        {
            list.mEditor->setText(joinLines(CVChatPatterns::getPatterns(list.mSetting)));
        }
        refreshTab(i);
    }
}

void CVFloaterGreetings::onEdited(size_t index)
{
    for (List& list : mTabs[index].mLists)
    {
        CVChatPatterns::setPatterns(list.mSetting, splitLines(list.mEditor->getText()));
    }
    refreshTab(index);
}

void CVFloaterGreetings::refreshTab(size_t index)
{
    Tab& tab = mTabs[index];
    std::string errors;
    for (const List& list : tab.mLists)
    {
        for (const std::string& error : CVChatPatterns::compile(splitLines(list.mEditor->getText())).mErrors)
        {
            errors += (errors.empty() ? "" : "\n") + error;
        }
    }
    if (!errors.empty())
    {
        LLStringUtil::format_map_t args;
        args["[ERRORS]"] = errors;
        errors = getString("bad_patterns", args);
    }
    tab.mErrors->setText(errors);

    const std::string line = tab.mTest->getText();
    tab.mResult->setText(line.empty() || !tab.mTry ? std::string() : tab.mTry(*tab.mPanel, line));
}
