/**
 * @file fsradar.h
 * @brief Firestorm radar implementation
 *
 * $LicenseInfo:firstyear=2013&license=viewerlgpl$
 * Copyright (c) 2013 Ansariel Hiller @ Second Life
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

#ifndef FS_RADAR_H
#define FS_RADAR_H

#include "llsingleton.h"

#include "fsradarentry.h"
#include <unordered_map>
#include <unordered_set>

class LLAvatarName;

constexpr U32 FSRADAR_MAX_AVATARS_PER_ALERT{ 6 };   // maximum number of UUIDs we can cram into a single channel radar alert message
constexpr S64 FSRADAR_COARSE_OFFSET_INTERVAL{ 7 };  // seconds after which we query the bridge for a coarse location adjustment
constexpr U32 FSRADAR_MAX_OFFSET_REQUESTS{ 60 };    // 2048 / UUID size, leaving overhead space
constexpr U32 FSRADAR_CHAT_MIN_SPACING{ 6 };        // minimum delay between radar chat messages

typedef enum e_radar_name_format
{
    FSRADAR_NAMEFORMAT_DISPLAYNAME,
    FSRADAR_NAMEFORMAT_USERNAME,
    FSRADAR_NAMEFORMAT_DISPLAYNAME_USERNAME,
    FSRADAR_NAMEFORMAT_USERNAME_DISPLAYNAME
} ERadarNameFormat;

typedef enum e_radar_payment_info_flag
{
    FSRADAR_PAYMENT_INFO_NONE,
    FSRADAR_PAYMENT_INFO_FILLED,
    FSRADAR_PAYMENT_INFO_USED
} ERadarPaymentInfoFlag;

class FSRadar
    : public LLSingleton<FSRadar>
{
    LOG_CLASS(FSRadar);

    LLSINGLETON(FSRadar);
    virtual ~FSRadar();

public:
    using entry_map_t = std::unordered_map<LLUUID, std::shared_ptr<FSRadarEntry>>;
    entry_map_t getRadarList() { return mEntryList; }

    void startTracking(const LLUUID& avatar_id);
    void zoomAvatar(const LLUUID& avatar_id, std::string_view name);
    void teleportToAvatar(const LLUUID& targetAv);
    void requestRadarChannelAlertSync();
    void updateNames();
    void updateName(const LLUUID& avatar_id);
    void updateNotes(const LLUUID& avatar_id, std::string_view notes);

    static void onRadarNameFmtClicked(const LLSD& userdata);
    static bool radarNameFmtCheck(const LLSD& userdata);
    static void onRadarReportToClicked(const LLSD& userdata);
    static bool radarReportToCheck(const LLSD& userdata);

    void getCurrentData(std::vector<LLSD>& entries, LLSD& stats) const { entries = mRadarEntriesData; stats = mAvatarStats; }
    std::shared_ptr<FSRadarEntry> getEntry(const LLUUID& avatar_id);

    // Greeted marks are a personal checklist. They are kept apart from the
    // radar entries so leaving range and coming back keeps the mark, and saved
    // in the account's folder: logging back in within FSRadarGreetingMemoryHours
    // of closing the viewer brings them back.
    bool isGreeted(const LLUUID& avatar_id) const { return mGreetedAvatars.contains(avatar_id); }
    void setGreeted(const LLUUID& avatar_id, bool greeted, bool by_hand = true);

    // Someone who came within chat range after we arrived and isn't ticked yet.
    // They are shown in their own colour at the top of the list.
    bool needsGreeting(const LLUUID& avatar_id) const { return mArrivedAvatars.contains(avatar_id) && !isGreeted(avatar_id); }
    // Shown so: needs a greeting, and arrivals are highlighted (FSRadarHighlightArrivals).
    bool highlightsArrival(const LLUUID& avatar_id) const;

    // Ticks the people a "welcome" in our own nearby chat names, and marks the
    // tippers our thanks name as thanked.
    void onOwnNearbyChat(std::string_view text);

    // Tips (FSRadarTrackTippers): someone a tip jar names (FSGreetingTipPatterns), or
    // marked by hand, is a tipper, shown with a T in the flags column, for as long as
    // greeted marks are kept. A new tip unticks them and shows them in green near the
    // top of the list, below arrivals waiting for a greeting, until they are thanked in
    // nearby chat (FSGreetingThanksPatterns) or Greeted is ticked for them by hand.
    bool isTipper(const LLUUID& avatar_id) const { return mTippers.contains(avatar_id); }
    bool awaitsThanks(const LLUUID& avatar_id) const { return mAwaitingThanks.contains(avatar_id); }
    void setTipper(const LLUUID& avatar_id, bool tipper);
    // Chat or an IM from an object: a tip jar may be announcing a tip
    void onObjectMessage(std::string_view text, std::string_view object_name);
    // Where the list puts someone, whatever column it is sorted by: 0 for arrivals waiting
    // for a greeting (cyan), 1 for tippers waiting for thanks (green, even if they also
    // wait for a greeting, as their colour says), 2 for everyone else
    S32 listGroup(const LLUUID& avatar_id) const;

    // internals
    class Updater
    {
    public:
        using callback_t = std::function<void()>;
        Updater(callback_t cb)
        : mCallback(cb)
        { }

        virtual ~Updater() = default;

    protected:
        void update()
        {
            mCallback();
        }

        callback_t mCallback;
    };

    using radar_update_callback_t = boost::signals2::signal<void(const std::vector<LLSD>& entries, const LLSD& stats)>;
    boost::signals2::connection setUpdateCallback(const radar_update_callback_t::slot_type& cb)
    {
        return mUpdateSignal.connect(cb);
    }

protected:
    void initSingleton() override;

private:
    void updateRadarList();
    void updateTracking();
    void checkTracking();
    void radarAlertMsg(const LLUUID& agent_id, const LLAvatarName& av_name, std::string_view postMsg);
    void updateAgeAlertCheck();

    void onRegionChanged();

    void updateArrivals(const LLUUID& avatar_id, F32 range, F32 chat_range, time_t now);
    void refreshSoon();

    // greeting_state.xml in the account's folder
    void loadGreetingState();
    void saveGreetingState();
    void greetingStateChanged() { mGreetingStateDirty = true; }

    void markTipped(const LLUUID& avatar_id);
    void onOwnThanks(const std::string& line);
    bool tracksTippers() const;
    // The one nearby person a name written out in full is ("Bella Lark", "bella.lark" or a display name), or null
    LLUUID findNamed(const std::string& name, std::string* complete_name) const;

    std::unique_ptr<Updater> mRadarListUpdater;

    struct RadarFields
    {
        F32         lastDistance;
        LLUUID      lastRegion;
        bool        lastIgnore;
    };

    using radarfields_map_t = std::unordered_map<LLUUID, RadarFields>;
    radarfields_map_t       mLastRadarSweep;
    entry_map_t             mEntryList;

    uuid_vec_t              mRadarEnterAlerts;
    uuid_vec_t              mRadarLeaveAlerts;
    uuid_vec_t              mRadarOffsetRequests;
    std::vector<LLSD>       mRadarEntriesData;

    S32                     mRadarFrameCount;
    bool                    mRadarAlertRequest;
    F32                     mRadarLastRequestTime;
    time_t                  mRadarLastBulkOffsetRequestTime;

    LLUUID                  mTrackedAvatarId;
    std::unordered_set<LLUUID> mGreetedAvatars;
    std::unordered_set<LLUUID> mArrivedAvatars;     // came within chat range after we arrived
    std::unordered_set<LLUUID> mAlreadyHere;        // within chat range when we arrived
    std::unordered_set<LLUUID> mTippers;
    std::unordered_set<LLUUID> mAwaitingThanks;
    LLUUID                  mArrivalRegion;
    time_t                  mArrivalTime{ 0 };
    bool                    mArrivalLogged{ true };
    bool                    mRefreshQueued{ false };
    bool                    mGreetingStateLoaded{ false };
    bool                    mGreetingStateDirty{ false };
    time_t                  mGreetingStateSaved{ 0 };
    // From the saved state: who was on the list and who was within chat range when it was
    // saved, to tell them apart from people who came while we were logged out
    LLUUID                  mSavedRegion;
    std::unordered_map<LLUUID, time_t> mSavedFirstSeen;
    std::unordered_set<LLUUID> mSavedInChatRange;
    bool                    mReturning{ false };    // back in the saved region after logging in again
    LLSD                    mAvatarStats;

    radar_update_callback_t mUpdateSignal;

    boost::signals2::connection mShowUsernamesCallbackConnection;
    boost::signals2::connection mNameFormatCallbackConnection;
    boost::signals2::connection mAgeAlertCallbackConnection;

    boost::signals2::connection mRegionCapabilitiesReceivedCallbackConnection;
    boost::signals2::connection mRegionChangedCallbackConnection;
};

#endif // FS_RADAR_H
