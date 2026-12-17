/**
 * @file cvnewrelease.cpp
 * @brief Tells at startup when a newer Companion Viewer is published on GitHub.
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

#include "cvnewrelease.h"

#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llfloaterreg.h"
#include "llnotifications.h"
#include "llsdutil.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "llversioninfo.h"
#include "llweb.h"

namespace
{
    // The alert that holds "don't show this notice again" (notifications.xml)
    constexpr char NOTICE[] = "CVNewRelease";
    constexpr char RELEASES[] = "https://api.github.com/repos/lunagloaming/companion-viewer/releases";

    void checkCoro()
    {
        const std::string kind = CVNewRelease::kind(LLVersionInfo::instance().getChannel());
        const bool release = kind == "release";
        const std::string prefix = CVNewRelease::tagPrefix(kind);
        // Nightlies and betas are prereleases, which "latest" never names; only the newest of each is kept
        const std::string url = std::string(RELEASES) + (release ? "/latest" : "?per_page=10");

        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter =
            std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("CVNewReleaseCheck", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        LLCore::HttpRequest::ptr_t request = std::make_shared<LLCore::HttpRequest>();
        LLCore::HttpHeaders::ptr_t headers = std::make_shared<LLCore::HttpHeaders>();
        headers->append("Accept", "application/vnd.github+json");
        // GitHub refuses requests without one; it names the program only
        headers->append("User-Agent", "CompanionViewer");

        LL_INFOS("NewRelease") << "Asking GitHub for the newest " << kind << LL_ENDL;
        LLSD result = adapter->getJsonAndSuspend(request, url, headers);
        LLCore::HttpStatus status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
            result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status)
        {
            LL_INFOS("NewRelease") << "No answer from GitHub: " << status.toString() << LL_ENDL;
            return;
        }

        LLSD releases = result.has(LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_CONTENT)
            ? result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_CONTENT]
            : LLSD::emptyArray().with(0, result);
        const LLVersionInfo& info = LLVersionInfo::instance();
        const std::vector<U64> current = { (U64)info.getMajor(), (U64)info.getMinor(), (U64)info.getPatch(), info.getBuild() };
        const LLSD newest = CVNewRelease::newestRelease(releases, prefix, current);
        if (newest.isUndefined())
        {
            LL_INFOS("NewRelease") << "No " << prefix << " release found" << LL_ENDL;
            return;
        }
        if (!newest["newer"].asBoolean())
        {
            LL_INFOS("NewRelease") << "Up to date: newest is " << newest["tag"].asString() << LL_ENDL;
            return;
        }
        LL_INFOS("NewRelease") << "Newer: " << newest["tag"].asString() << " (this is " << info.getVersion() << ")" << LL_ENDL;
        LLFloaterReg::showInstance("cv_new_release", LLSD()
            .with("version", newest["version"])
            .with("notes", newest["notes"])
            .with("url", newest["url"]));
    }
}

void CVNewRelease::checkAtStartup()
{
    static bool checked = false;
    if (checked)
    {
        return;
    }
    checked = true;
    if (LLNotifications::instance().getIgnored(NOTICE))
    {
        LL_INFOS("NewRelease") << "The new release notice is off; not asking GitHub" << LL_ENDL;
        return;
    }
    LLCoros::instance().launch("CVNewReleaseCheck", &checkCoro);
}

CVFloaterNewRelease::CVFloaterNewRelease(const LLSD& key)
:   LLFloater(key)
{
}

bool CVFloaterNewRelease::postBuild()
{
    mDontShow = getChild<LLCheckBoxCtrl>("dont_show");
    mDontShow->setCommitCallback([](LLUICtrl* ctrl, const LLSD&)
    {
        LLNotifications::instance().setIgnored(NOTICE, ctrl->getValue().asBoolean());
    });
    getChild<LLButton>("download")->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        if (!mURL.empty())
        {
            LLWeb::loadURLExternal(mURL);
        }
    });
    getChild<LLButton>("close")->setCommitCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    return true;
}

void CVFloaterNewRelease::onOpen(const LLSD& key)
{
    mURL = key["url"].asString();
    LLStringUtil::format_map_t args;
    args["[NEW]"] = key["version"].asString();
    args["[CURRENT]"] = LLVersionInfo::instance().getVersion();
    getChild<LLTextBox>("intro")->setText(getString("intro", args));
    getChild<LLTextEditor>("notes")->setText(key["notes"].asString());
    mDontShow->setValue(LLNotifications::instance().getIgnored(NOTICE));
}
