/**
 * @file cvradarwelcome.cpp
 * @brief Welcomes on the nearby people list: newcomers highlighted, and ticked when welcomed in chat.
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

#include "cvradarwelcome.h"

#include "cvchatnames.h"
#include "cvchatpatterns.h"
#include "cvfloatergreetings.h"
#include "cvradararrivals.h"
#include "cvradarchecks.h"
#include "cvradarhooks.h"
#include "cvradarlog.h"
#include "cvradarwelcomeline.h"
#include "lfsimfeaturehandler.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llchat.h"
#include "llpanel.h"
#include "llparcel.h"
#include "lluicolortable.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"

#include <algorithm>
#include <vector>

namespace
{
    // Before tippers waiting for thanks in the list (their feature uses a lower group), after them for the
    // colour (a lower precedence)
    constexpr S32 HIGHLIGHT_PRECEDENCE = 200;
    constexpr S32 LIST_GROUP = 100;

    const char* const WELCOME_PATTERNS = "CVGreetingWelcomePatterns";
    const char* const NOT_WELCOME_PATTERNS = "CVGreetingNotWelcomePatterns";

    std::string joinWords(const std::vector<LLWString>& words)
    {
        std::string joined;
        for (const LLWString& word : words)
        {
            joined += (joined.empty() ? "" : " ") + wstring_to_utf8str(word);
        }
        return joined;
    }

    void onUpdateStarted(time_t now)
    {
        LLViewerRegion* region = gAgent.getRegion();
        CVRadarArrivals::updateStarted(now, region ? region->getRegionID() : LLUUID::null,
                                       gAgent.getTeleportState() != LLAgent::TELEPORT_NONE, [region]()
        {
            std::string place = region ? region->getName() : std::string();
            if (LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel(); parcel && !parcel->getName().empty())
            {
                place += " / " + parcel->getName();
            }
            return place;
        });
    }

    bool highlight(const LLUUID& id, LLColor4& colour)
    {
        static LLCachedControl<bool> highlight_arrivals(gSavedSettings, "CVRadarHighlightArrivals", true);
        if (!highlight_arrivals || !CVRadarWelcome::needsGreeting(id))
        {
            return false;
        }
        colour = LLUIColorTable::instance().getColor("CVRadarNeedsGreetingColor", LLColor4::cyan).get();
        return true;
    }

    // A line we said: ticks the people a welcome names (read and settled by CVRadarWelcomeLine)
    void onOwnChat(std::string_view said)
    {
        const std::string text(said);
        std::string rest;
        if (!CVRadarWelcomeLine::read(text, CVChatPatterns::get(WELCOME_PATTERNS), CVChatPatterns::get(NOT_WELCOME_PATTERNS), rest))
        {
            return;
        }
        const std::vector<LLWString> words = CVChatNames::chatWords(rest);

        static LLCachedControl<bool> tick_welcomed(gSavedSettings, "CVRadarTickWelcomed", true);
        if (!tick_welcomed)
        {
            CVRadarLog::write("said welcome, ticking is off", LLUUID::null, {}, text);
            return;
        }

        // Words of the region and parcel names are not names of people: "Welcome to Bluebell Bay" must not
        // tick an avatar called BluebellBay.
        std::vector<LLWString> place_words;
        if (LLViewerRegion* region = gAgent.getRegion())
        {
            place_words = CVChatNames::chatWords(region->getName());
        }
        if (LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel())
        {
            const std::vector<LLWString> parcel_words = CVChatNames::chatWords(parcel->getName());
            place_words.insert(place_words.end(), parcel_words.begin(), parcel_words.end());
        }

        // Whoever is within chat range can be greeted, and so can anyone still waiting for a greeting who has
        // wandered a little further away.
        std::vector<LLUUID> ids;
        std::vector<std::string> names;
        std::vector<std::vector<LLWString>> keys;
        const F32 chat_range = (F32)LFSimFeatureHandler::instance().sayRange();
        for (const auto& [id, nearby] : CVRadarArrivals::nearby())
        {
            if (!CVRadarArrivals::inChatRange(nearby.mRange, chat_range) && !CVRadarWelcome::needsGreeting(id))
            {
                continue;
            }
            LLAvatarName av_name;
            if (!LLAvatarNameCache::get(id, &av_name))
            {
                continue;
            }
            ids.push_back(id);
            names.push_back(av_name.getCompleteName());
            keys.push_back(CVChatNames::nameKeys(av_name.getDisplayName(true), av_name.getAccountName()));
        }

        CVRadarLog::write("said welcome", LLUUID::null, {},
                          llformat("\"%s\"; read as: %s; %d people to match", text.c_str(), joinWords(words).c_str(), (S32)ids.size()));

        const std::vector<CVChatNames::WordMatch> matches = CVChatNames::matchWords(words, keys, place_words);
        const CVRadarWelcomeLine::Result result =
            CVRadarWelcomeLine::settle(matches, [&](size_t person) { return CVRadarChecks::isTicked(ids[person]); });

        for (const CVRadarWelcomeLine::Tick& tick : result.mTicks)
        {
            const CVChatNames::WordMatch& word = matches[tick.mWord];
            const auto key = std::find_if(word.mPeople.begin(), word.mPeople.end(), [&](const auto& match) { return match.first == tick.mPerson; });
            const std::string how = word.mWhole ? std::string("whole word") : "start of \"" + wstring_to_utf8str(key->second) + "\"";
            CVRadarChecks::setTicked(ids[tick.mPerson], true, false);
            CVRadarLog::write(tick.mAlreadyTicked ? "welcomed again, already ticked" : "ticked by welcome", ids[tick.mPerson], names[tick.mPerson],
                              llformat("\"%s\" matched by %s%s", wstring_to_utf8str(word.mWord).c_str(), how.c_str(), tick.mWhy.c_str()));
        }
        for (size_t index : result.mUnsettled)
        {
            const CVChatNames::WordMatch& word = matches[index];
            if (word.mPeople.empty())
            {
                CVRadarLog::write("no one matched", LLUUID::null, {}, llformat("\"%s\"", wstring_to_utf8str(word.mWord).c_str()));
                continue;
            }
            std::string fits;
            for (const auto& [person, key] : word.mPeople)
            {
                fits += (fits.empty() ? "" : ", ") + names[person];
            }
            CVRadarLog::write("more than one matched, all already ticked", LLUUID::null, {},
                              llformat("\"%s\": %s", wstring_to_utf8str(word.mWord).c_str(), fits.c_str()));
        }
    }

    void onNearbyChat(const LLChat& chat, std::string_view text)
    {
        if (chat.mSourceType == CHAT_SOURCE_AGENT && chat.mFromID == gAgentID &&
            (chat.mChatType == CHAT_TYPE_NORMAL || chat.mChatType == CHAT_TYPE_SHOUT || chat.mChatType == CHAT_TYPE_WHISPER))
        {
            onOwnChat(text);
        }
    }

    // The Greetings floater's Welcome tab: what a line typed there would do, read as onOwnChat reads it
    std::string tryLine(const LLPanel& panel, const std::string& line)
    {
        std::string rest;
        if (!CVRadarWelcomeLine::read(line, CVChatPatterns::get(WELCOME_PATTERNS), CVChatPatterns::get(NOT_WELCOME_PATTERNS), rest))
        {
            return panel.getString("not_a_welcome");
        }
        const std::string names = CVFloaterGreetings::nameWords(rest);
        if (names.empty())
        {
            return panel.getString("welcome_no_names");
        }
        LLStringUtil::format_map_t args;
        args["[NAMES]"] = names;
        return panel.getString("welcome_names", args);
    }

    const bool sRegistered = []()
    {
        CVRadarHooks::onUpdateStarted(onUpdateStarted);
        CVRadarHooks::onAvatarSeen(CVRadarArrivals::avatarSeen);
        CVRadarHooks::onUpdateEnded(CVRadarArrivals::updateEnded);
        CVRadarHooks::addHighlight(HIGHLIGHT_PRECEDENCE, LIST_GROUP, highlight);
        CVRadarHooks::onNearbyChat(onNearbyChat);

        CVGreetingsTab tab;
        tab.mOrder = 10;
        tab.mPanelFile = "panel_cv_greetings_welcome.xml";
        tab.mLists = { { "welcome_patterns", WELCOME_PATTERNS }, { "not_welcome_patterns", NOT_WELCOME_PATTERNS } };
        tab.mTry = tryLine;
        CVFloaterGreetings::addTab(std::move(tab));
        return true;
    }();
}

bool CVRadarWelcome::needsGreeting(const LLUUID& avatar_id)
{
    return CVRadarArrivals::needsGreeting(avatar_id);
}
