/**
 * @file cvnewrelease.h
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

#ifndef CV_NEWRELEASE_H
#define CV_NEWRELEASE_H

#include "llfloater.h"

#include <vector>

class LLCheckBoxCtrl;

namespace CVNewRelease
{
    // The kind of build, from its channel (CompanionViewer-Nightly, CompanionViewer-Beta, CompanionViewer):
    // "nightly", "beta" or "release"; each only hears about newer builds of its own kind
    std::string kind(const std::string& channel);

    // The tag prefix of releases of that kind (Companion_Release_, Companion_Beta_, Companion_Nightly_)
    std::string tagPrefix(const std::string& kind);

    // "7.2.5.82111" as numbers; empty if any part isn't one
    std::vector<U64> versionParts(const std::string& version);

    // The newest published release with the prefix in GitHub's answer (a list, or one release), with "tag",
    // "version", "notes", "url" and "newer" (than current); undefined if there is none
    LLSD newestRelease(const LLSD& releases, const std::string& prefix, const std::vector<U64>& current);

    // Once per session, before login: asks GitHub's public API for the newest release of the same
    // kind (release, beta or nightly) and, when it is newer than this viewer, opens the notice. Nothing
    // is sent but the request itself. When the notice is turned off (its "don't show again" box,
    // or the CVNewRelease entry in Preferences > Notifications > Alerts), no request is made at all.
    void checkAtStartup();
}

// The notice: the new version, its release notes, a link to its download page, and "don't show
// this notice again", which is the CVNewRelease alert's own ignore setting.
class CVFloaterNewRelease : public LLFloater
{
public:
    CVFloaterNewRelease(const LLSD& key);

    bool postBuild() override;
    void onOpen(const LLSD& key) override;

private:
    LLCheckBoxCtrl* mDontShow = nullptr;
    std::string     mURL;
};

#endif // CV_NEWRELEASE_H
