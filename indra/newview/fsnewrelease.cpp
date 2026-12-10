/**
 * @file fsnewrelease.cpp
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

#include "fsnewrelease.h"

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
    constexpr char NOTICE[] = "FSNewRelease";
    constexpr char RELEASES[] = "https://api.github.com/repos/lunagloaming/companion-viewer/releases";
    constexpr char RELEASE_PREFIX[] = "Companion_Release_";
    constexpr char NIGHTLY_PREFIX[] = "Companion_Nightly_";
    constexpr char BETA_PREFIX[] = "Companion_Beta_";

    // The kind of build this is, from its channel: CompanionViewer-Nightly, CompanionViewer-Beta
    // or CompanionViewer; a nightly or beta only hears about newer builds of its own kind
    const char* kindName()
    {
        const std::string& channel = LLVersionInfo::instance().getChannel();
        if (channel.find("Nightly") != std::string::npos)
        {
            return "nightly";
        }
        if (channel.find("Beta") != std::string::npos)
        {
            return "beta";
        }
        return "release";
    }

    // "7.2.5.82111" as numbers; empty if any part isn't one
    std::vector<U64> versionParts(const std::string& version)
    {
        std::vector<U64> parts;
        for (const std::string& part : LLStringUtil::getTokens(version, "."))
        {
            if (part.empty() || part.find_first_not_of("0123456789") != std::string::npos)
            {
                return {};
            }
            parts.push_back(std::stoull(part));
        }
        return parts;
    }

    void checkCoro()
    {
        const std::string kind = kindName();
        const bool release = kind == "release";
        const std::string prefix = release ? RELEASE_PREFIX : kind == "beta" ? BETA_PREFIX : NIGHTLY_PREFIX;
        // Nightlies and betas are prereleases, which "latest" never names; only the newest of each is kept
        const std::string url = std::string(RELEASES) + (release ? "/latest" : "?per_page=10");

        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter =
            std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("FSNewReleaseCheck", LLCore::HttpRequest::DEFAULT_POLICY_ID);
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
        for (const LLSD& release : llsd::inArray(releases))
        {
            const std::string tag = release["tag_name"].asString();
            if (release["draft"].asBoolean() || !tag.starts_with(prefix))
            {
                continue;
            }
            const std::string version = tag.substr(prefix.size());
            const std::vector<U64> newest = versionParts(version);
            if (newest.size() != current.size())
            {
                continue;
            }
            if (newest > current)
            {
                LL_INFOS("NewRelease") << "Newer: " << tag << " (this is " << info.getVersion() << ")" << LL_ENDL;
                LLFloaterReg::showInstance("fs_new_release", LLSD()
                    .with("version", version)
                    .with("notes", release["body"].asString())
                    .with("url", release["html_url"].asString()));
            }
            else
            {
                LL_INFOS("NewRelease") << "Up to date: newest is " << tag << LL_ENDL;
            }
            return;
        }
        LL_INFOS("NewRelease") << "No " << prefix << " release found" << LL_ENDL;
    }
}

void FSNewRelease::checkAtStartup()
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
    LLCoros::instance().launch("FSNewReleaseCheck", &checkCoro);
}

FSFloaterNewRelease::FSFloaterNewRelease(const LLSD& key)
:   LLFloater(key)
{
}

bool FSFloaterNewRelease::postBuild()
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

void FSFloaterNewRelease::onOpen(const LLSD& key)
{
    mURL = key["url"].asString();
    LLStringUtil::format_map_t args;
    args["[NEW]"] = key["version"].asString();
    args["[CURRENT]"] = LLVersionInfo::instance().getVersion();
    getChild<LLTextBox>("intro")->setText(getString("intro", args));
    getChild<LLTextEditor>("notes")->setText(key["notes"].asString());
    mDontShow->setValue(LLNotifications::instance().getIgnored(NOTICE));
}
