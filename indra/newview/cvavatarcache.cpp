/**
 * @file cvavatarcache.cpp
 * @brief Remembers how avatars looked when last seen (avatarcache/ beside the object cache).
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

#include "cvavatarcache.h"

#include "cvobjectsnapshot.h"
#include "fsyspath.h"
#include "llcallbacklist.h"
#include "workqueue.h"
#include "llcharacter.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llsdserialize.h"
#include "llsdutil_math.h"
#include "llviewercontrol.h"
#include "llviewerjointattachment.h"
#include "llviewerregion.h"
#include "llvisualparam.h"
#include "llvoavatar.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <vector>

namespace
{
    constexpr S32 RECORD_VERSION = 1;
    constexpr F32 MAX_PERCENT = 5.f;

    // Debug settings for testers (main thread only)
    F64 checkInterval() // seconds between looks at each avatar
    {
        static LLCachedControl<F32> secs(gSavedSettings, "CVDebugAvatarCacheCheckSecs", 2.f);
        return secs;
    }

    F64 settleTime() // write this long after the last change...
    {
        static LLCachedControl<F32> secs(gSavedSettings, "CVDebugAvatarCacheSettleSecs", 30.f);
        return secs;
    }

    F64 maxDirtyTime() // ...or after this long, if it keeps changing
    {
        static LLCachedControl<F32> secs(gSavedSettings, "CVDebugAvatarCacheMaxDirtySecs", 120.f);
        return secs;
    }

    struct Watched
    {
        F64 mFirstSeen = 0.0;
        F64 mLastCheck = 0.0;
        U64 mFingerprint = 0;
        F64 mChangedAt = 0.0;   // when the fingerprint last changed, while not yet written
        F64 mDirtySince = 0.0;  // first unwritten change
        bool mShown = false;
        bool mDirty = false;
        bool mPreviousLoading = true; // the remembered record is being read on the worker thread
        LLSD mRecord;    // the latest snapshot, until it is handed to the worker thread to be written
        LLSD mPrevious;  // what was remembered at first sight this session, until compared
    };

    // The slow parts (reading, comparing, checking and writing records) run on the "General" worker threads;
    // only reading the avatars and their prims, which isn't thread safe, stays on the main thread, and at most
    // one avatar is snapshotted per frame (CVDebugAvatarCacheSnapshotsPerFrame), so a crowd finishing loading
    // at once doesn't bunch into a hitch.
    S32 snapshotsPerFrame()
    {
        static LLCachedControl<S32> per_frame(gSavedSettings, "CVDebugAvatarCacheSnapshotsPerFrame", 1);
        return llmax((S32)per_frame, 1);
    }

    // range-for over an LLSD array (an undefined LLSD reads as empty)
    struct InArray
    {
        const LLSD& mArray;
        LLSD::array_const_iterator begin() const { return mArray.beginArray(); }
        LLSD::array_const_iterator end() const { return mArray.endArray(); }
    };

    std::string sDir;
    uintmax_t sMaxBytes = 0;
    std::map<LLUUID, Watched> sWatched;
    bool sStarted = false;

    F64 now()
    {
        return LLDate::now().secondsSinceEpoch();
    }

    std::string recordPath(const LLUUID& id)
    {
        return gDirUtilp->add(sDir, id.asString() + ".llsd");
    }

    class Fingerprint
    {
    public:
        void add(U64 value)
        {
            mHash ^= value;
            mHash *= 1099511628211ULL;
        }
        void add(const LLUUID& id)
        {
            U64 halves[2];
            memcpy(halves, id.mData, sizeof(halves));
            add(halves[0]);
            add(halves[1]);
        }
        U64 get() const { return mHash; }
    private:
        U64 mHash = 1469598103934665603ULL;
    };

    template <typename F>
    void forEachAttachedPrim(LLVOAvatar* avatar, F func)
    {
        for (const auto& point : avatar->mAttachmentPoints)
        {
            for (LLViewerObject* root : point.second->mAttachedObjects)
            {
                if (!root || root->isDead() || root->isHUDAttachment())
                {
                    continue;
                }
                func(root, root);
                for (LLViewerObject* child : root->getChildren())
                {
                    if (child && !child->isDead())
                    {
                        func(root, child);
                    }
                }
            }
        }
    }

    U64 fingerprint(LLVOAvatar* avatar)
    {
        Fingerprint print;
        print.add((U64)(S64)avatar->mLastUpdateReceivedCOFVersion);
        for (U8 te = 0; te < avatar->getNumTEs(); ++te)
        {
            if (const LLTextureEntry* entry = avatar->getTE(te))
            {
                print.add(entry->getID());
            }
        }
        for (const auto& listed : avatar->mSimAttachments)
        {
            print.add(listed.first);
        }
        forEachAttachedPrim(avatar, [&print](LLViewerObject*, LLViewerObject* prim)
        {
            print.add(prim->getID());
            print.add((U64)prim->getCRC());
        });
        for (const auto& animation : avatar->mSignaledAnimations)
        {
            print.add(animation.first);
        }
        return print.get();
    }

    // Remembered once shown, attachments missing or not: what was seen is how they looked. Someone never shown
    // is never remembered. A missing attachment that arrives later changes the fingerprint and is written then.
    bool isShown(LLVOAvatar* avatar)
    {
        return avatar->isFullyLoaded();
    }

    LLSD snapshot(LLVOAvatar* avatar)
    {
        LLSD record;
        record["version"] = RECORD_VERSION;
        record["id"] = avatar->getID();
        record["seen"] = LLDate::now();
        if (LLViewerRegion* region = avatar->getRegion())
        {
            record["region"] = region->getName();
        }
        record["position"] = ll_sd_from_vector3(avatar->getPositionRegion());
        record["cof_version"] = avatar->mLastUpdateReceivedCOFVersion;
        record["hover"] = ll_sd_from_vector3(avatar->getHoverOffset());

        LLSD& params = record["visual_params"];
        for (LLVisualParam* param = avatar->getFirstVisualParam(); param; param = avatar->getNextVisualParam())
        {
            if (param->getGroup() == VISUAL_PARAM_GROUP_TWEAKABLE)
            {
                params[llformat("%d", param->getID())] = param->getWeight();
            }
        }
        LLSD& textures = record["textures"];
        for (U8 te = 0; te < avatar->getNumTEs(); ++te)
        {
            const LLTextureEntry* entry = avatar->getTE(te);
            textures.append(entry ? entry->getID() : LLUUID::null);
        }
        LLSD& listed = record["listed"];
        listed = LLSD::emptyArray();
        for (const auto& attachment : avatar->mSimAttachments)
        {
            LLSD item;
            item["id"] = attachment.first;
            item["point"] = attachment.second;
            listed.append(item);
        }

        std::map<LLViewerObject*, LLSD> attachments;
        forEachAttachedPrim(avatar, [&](LLViewerObject* root, LLViewerObject* prim)
        {
            LLSD& attachment = attachments[root];
            if (attachment.isUndefined())
            {
                attachment["object"] = root->getID();
                attachment["item"] = root->getAttachmentItemID();
                attachment["state"] = root->getAttachmentState();
                attachment["prims"] = LLSD::emptyArray();
            }
            LLSD packed = CVObjectSnapshot::pack(prim);
            if (packed.isBinary())
            {
                attachment["prims"].append(packed);
            }
        });
        LLSD& worn = record["attachments"];
        worn = LLSD::emptyArray();
        for (auto& attachment : attachments)
        {
            worn.append(attachment.second);
        }

        LLSD& animations = record["animations"];
        animations = LLSD::emptyArray();
        for (const auto& animation : avatar->mSignaledAnimations)
        {
            animations.append(animation.first);
        }
        return record;
    }

    void touch(const std::string& path)
    {
        std::error_code ec;
        std::filesystem::last_write_time(fsyspath(path), std::filesystem::file_time_type::clock::now(), ec);
    }

    LLSD readRecord(const std::string& path)
    {
        LLSD record;
        llifstream file(path.c_str(), std::ios::in | std::ios::binary);
        if (file.is_open())
        {
            if (LLSDSerialize::fromBinary(record, file, LLSDSerialize::SIZE_UNLIMITED) <= 0
                || record["version"].asInteger() != RECORD_VERSION)
            {
                record = LLSD();
            }
        }
        return record;
    }

    void writeRecord(const LLUUID& id, const LLSD& record)
    {
        const std::string path = recordPath(id);
        const std::string temp = path + ".tmp";
        {
            llofstream file(temp.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
            if (!file.is_open())
            {
                LL_WARNS("AvatarCache") << "Can't write " << temp << LL_ENDL;
                return;
            }
            LLSDSerialize::toBinary(record, file);
        }
        if (LLFile::rename(temp, path) != 0)
        {
            LLFile::remove(temp);
            LL_WARNS("AvatarCache") << "Can't move " << temp << " into place" << LL_ENDL;
        }
    }

    // How the remembered avatar compares with what the region sent this time (worker thread).
    void compare(const LLUUID& id, const LLSD& before, const LLSD& after, F64 shown_after)
    {
        if (!before.isMap())
        {
            LL_INFOS("AvatarCache") << id << " not remembered; shown after " << llformat("%.1f", shown_after)
                                    << " s" << LL_ENDL;
            return;
        }

        auto ids = [](const LLSD& list, const char* key)
        {
            std::set<LLUUID> result;
            for (const LLSD& entry : InArray(list))
            {
                result.insert(entry[key].asUUID());
            }
            return result;
        };
        auto difference = [](const std::set<LLUUID>& a, const std::set<LLUUID>& b, S32& same, S32& gone, S32& added)
        {
            same = gone = added = 0;
            for (const LLUUID& entry : a)
            {
                (b.count(entry) ? same : gone)++;
            }
            for (const LLUUID& entry : b)
            {
                if (!a.count(entry))
                {
                    ++added;
                }
            }
        };

        // listed by the region but not worn when the record was made (shown with attachments missing)
        auto missing = [&ids](const LLSD& record)
        {
            const std::set<LLUUID> worn = ids(record["attachments"], "object");
            S32 count = 0;
            for (const LLUUID& listed : ids(record["listed"], "id"))
            {
                count += (S32)!worn.contains(listed);
            }
            return count;
        };

        S32 listed_same, listed_gone, listed_new;
        difference(ids(before["listed"], "id"), ids(after["listed"], "id"), listed_same, listed_gone, listed_new);
        S32 items_same, items_gone, items_new;
        difference(ids(before["attachments"], "item"), ids(after["attachments"], "item"), items_same, items_gone,
                   items_new);
        S32 objects_same, objects_gone, objects_new;
        difference(ids(before["attachments"], "object"), ids(after["attachments"], "object"), objects_same,
                   objects_gone, objects_new);

        // what the region's attachment list holds: inventory item ids or object ids
        const std::set<LLUUID> listed_now = ids(after["listed"], "id");
        S32 listed_are_items = 0, listed_are_objects = 0;
        for (const LLSD& attachment : InArray(after["attachments"]))
        {
            listed_are_items += (S32)listed_now.count(attachment["item"].asUUID());
            listed_are_objects += (S32)listed_now.count(attachment["object"].asUUID());
        }

        std::set<LLSD::Binary> prims_before;
        for (const LLSD& attachment : InArray(before["attachments"]))
        {
            for (const LLSD& prim : InArray(attachment["prims"]))
            {
                prims_before.insert(prim.asBinary());
            }
        }
        S32 prims_now = 0, prims_identical = 0;
        for (const LLSD& attachment : InArray(after["attachments"]))
        {
            for (const LLSD& prim : InArray(attachment["prims"]))
            {
                ++prims_now;
                prims_identical += (S32)prims_before.count(prim.asBinary());
            }
        }

        const F64 days = (LLDate::now().secondsSinceEpoch() - before["seen"].asDate().secondsSinceEpoch()) / 86400.0;
        const S32 cof_before = before["cof_version"].asInteger();
        const S32 cof_after = after["cof_version"].asInteger();
        LL_INFOS("AvatarCache") << id << " remembered from " << llformat("%.1f", days) << " days ago; outfit version "
            << (cof_before == cof_after ? "same" : llformat("changed %d -> %d", cof_before, cof_after))
            << "; listed attachments " << listed_same << " same, " << listed_gone << " gone, " << listed_new << " new"
            << "; worn by item " << items_same << " same, " << items_gone << " gone, " << items_new << " new"
            << "; by object " << objects_same << " same, " << objects_gone << " gone, " << objects_new << " new"
            << "; listed ids match " << listed_are_items << " item ids and " << listed_are_objects << " object ids"
            << "; prims identical " << prims_identical << " of " << prims_now
            << "; missing " << missing(before) << " then, " << missing(after) << " now"
            << "; shown after " << llformat("%.1f", shown_after) << " s" << LL_ENDL;
    }

    // Runs work on the "General" worker threads, then followup on the main thread with its result. Records are
    // handed over inside a shared_ptr and never touched by the main thread again: copies of one LLSD share a
    // reference count that isn't thread safe, and the work queue may copy the job.
    template <typename WORK, typename FOLLOWUP>
    bool onWorker(WORK&& work, FOLLOWUP&& followup)
    {
        LL::WorkQueue::ptr_t main_queue = LL::WorkQueue::getInstance("mainloop");
        LL::WorkQueue::ptr_t general_queue = LL::WorkQueue::getInstance("General");
        if (!main_queue || !general_queue)
        {
            return false;
        }
        return main_queue->postTo(general_queue, std::forward<WORK>(work), std::forward<FOLLOWUP>(followup));
    }

    // Checks that every packed prim reads back, compares with what was remembered (if anything) and writes
    // the record (worker thread).
    void checkCompareAndWrite(const LLUUID& id, const LLSD& record, const LLSD& previous, bool compare_it,
                              F64 shown_after)
    {
        S32 prims = 0, unverified = 0;
        for (const LLSD& attachment : InArray(record["attachments"]))
        {
            for (const LLSD& prim : InArray(attachment["prims"]))
            {
                ++prims;
                if (!CVObjectSnapshot::verify(prim.asBinary()))
                {
                    ++unverified;
                }
            }
        }
        if (unverified)
        {
            LL_WARNS("AvatarCache") << id << ": " << unverified << " of " << prims
                                    << " packed prims did not read back cleanly" << LL_ENDL;
        }
        if (compare_it)
        {
            compare(id, previous, record, shown_after);
        }
        writeRecord(id, record);
    }

    // Hands the latest record to the worker thread to be written, when it has settled (or at once if forced).
    void writeIfDue(const LLUUID& id, Watched& watched, bool force)
    {
        if (!watched.mDirty || !watched.mRecord.isMap())
        {
            return;
        }
        const F64 time = now();
        if (force || time - watched.mChangedAt >= settleTime() || time - watched.mDirtySince >= maxDirtyTime())
        {
            auto record = std::make_shared<const LLSD>(std::move(watched.mRecord));
            watched.mRecord = LLSD();
            watched.mDirty = false;
            onWorker([id, record]() { checkCompareAndWrite(id, *record, LLSD(), false, 0.0); return true; },
                     [](bool) {});
        }
    }

    void onIdle(void*)
    {
        static LLCachedControl<bool> cache_avatars(gSavedSettings, "CVCacheAvatars", false);
        if (!cache_avatars || sDir.empty())
        {
            return;
        }
        const F64 time = now();
        S32 snapshots = 0;

        std::set<LLUUID> present;
        for (LLCharacter* character : LLCharacter::sInstances)
        {
            LLVOAvatar* avatar = static_cast<LLVOAvatar*>(character);
            if (!avatar || avatar->isDead() || avatar->isSelf() || avatar->isControlAvatar() || avatar->isUIAvatar()
                || avatar->mIsDummy || !avatar->getRegion())
            {
                continue;
            }
            const LLUUID& id = avatar->getID();
            present.insert(id);

            auto found = sWatched.find(id);
            if (found == sWatched.end())
            {
                Watched& watched = sWatched[id];
                watched.mFirstSeen = time;
                // first look spread over the check interval, so a crowd isn't checked all in one frame
                watched.mLastCheck = time - checkInterval() * ll_frand();
                const std::string path = recordPath(id);
                const bool posted = onWorker(
                    [path]()
                    {
                        auto record = std::make_shared<LLSD>(readRecord(path));
                        if (record->isMap())
                        {
                            touch(path); // last seen, for expiry
                        }
                        return record;
                    },
                    [id](std::shared_ptr<LLSD> record)
                    {
                        auto watched = sWatched.find(id);
                        if (watched != sWatched.end())
                        {
                            watched->second.mPrevious = std::move(*record);
                            watched->second.mPreviousLoading = false;
                        }
                    });
                if (!posted)
                {
                    watched.mPreviousLoading = false;
                }
                continue;
            }
            Watched& watched = found->second;
            if (time - watched.mLastCheck < checkInterval())
            {
                continue;
            }

            if (watched.mPreviousLoading || !isShown(avatar))
            {
                watched.mLastCheck = time;
                continue;
            }
            const U64 print = fingerprint(avatar);
            if (watched.mShown && print == watched.mFingerprint)
            {
                watched.mLastCheck = time;
                writeIfDue(id, watched, false);
                continue;
            }

            // shown for the first time, or changed since: snapshot it, at most snapshotsPerFrame() a frame
            // (the rest are looked at again next frame)
            if (snapshots >= snapshotsPerFrame())
            {
                continue;
            }
            ++snapshots;
            watched.mLastCheck = time;
            watched.mFingerprint = print;
            watched.mChangedAt = time;
            if (!watched.mDirty)
            {
                watched.mDirtySince = time;
            }
            watched.mDirty = true;
            watched.mRecord = snapshot(avatar);
            if (!watched.mShown)
            {
                // the first look once shown is compared and written at once
                watched.mShown = true;
                auto record = std::make_shared<const LLSD>(std::move(watched.mRecord));
                auto previous = std::make_shared<const LLSD>(std::move(watched.mPrevious));
                watched.mRecord = LLSD();
                watched.mPrevious = LLSD();
                watched.mDirty = false;
                const F64 shown_after = time - watched.mFirstSeen;
                onWorker([id, record, previous, shown_after]()
                         {
                             checkCompareAndWrite(id, *record, *previous, true, shown_after);
                             return true;
                         },
                         [](bool) {});
            }
        }

        // avatars gone: write what is pending and forget them
        for (auto iter = sWatched.begin(); iter != sWatched.end();)
        {
            if (present.count(iter->first))
            {
                ++iter;
                continue;
            }
            writeIfDue(iter->first, iter->second, true);
            iter = sWatched.erase(iter);
        }
    }

    // Drops avatars not seen for CVAvatarCacheDays, then the least recently seen until the cache fits its share.
    void trim()
    {
        const F64 max_age = 86400.0 * (F64)gSavedSettings.getU32("CVAvatarCacheDays");
        typedef std::pair<std::filesystem::file_time_type, std::pair<uintmax_t, std::filesystem::path>> file_info_t;
        std::vector<file_info_t> files;
        uintmax_t total = 0;
        S32 expired = 0, removed = 0;
        const auto file_now = std::filesystem::file_time_type::clock::now();
        std::error_code ec;
        for (std::filesystem::directory_iterator iter(fsyspath(sDir), ec), end; !ec && iter != end; iter.increment(ec))
        {
            const std::filesystem::path& path = iter->path();
            if (!iter->is_regular_file(ec))
            {
                continue;
            }
            if (path.extension() == ".tmp")
            {
                std::filesystem::remove(path, ec); // left by an interrupted write
                continue;
            }
            if (path.extension() != ".llsd")
            {
                continue;
            }
            const auto time = iter->last_write_time(ec);
            const uintmax_t size = iter->file_size(ec);
            if (ec)
            {
                ec.clear();
                continue;
            }
            if (std::chrono::duration<F64>(file_now - time).count() > max_age)
            {
                if (std::filesystem::remove(path, ec))
                {
                    ++expired;
                }
                continue;
            }
            total += size;
            files.push_back({ time, { size, path } });
        }
        const S32 kept_before = (S32)files.size();
        if (total > sMaxBytes)
        {
            std::sort(files.begin(), files.end());
            for (const file_info_t& file : files)
            {
                if (total <= sMaxBytes)
                {
                    break;
                }
                if (std::filesystem::remove(file.second.second, ec) && !ec)
                {
                    total -= file.second.first;
                    ++removed;
                }
            }
        }
        LL_INFOS("AvatarCache") << kept_before - removed << " avatars remembered, " << total / (1024 * 1024)
                                << " MB of " << sMaxBytes / (1024 * 1024) << " MB allowed; " << expired
                                << " expired, " << removed << " removed for space" << LL_ENDL;
    }
}

uintmax_t CVAvatarCache::setup(uintmax_t asset_cache_bytes)
{
    const F32 percent = llclamp(gSavedSettings.getF32("CVAvatarCachePercent"), 0.f, MAX_PERCENT);
    sMaxBytes = (uintmax_t)((F64)asset_cache_bytes * percent / 100.0);
    sDir = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "avatarcache");
    LLFile::mkdir(sDir);
    trim();
    if (!sStarted)
    {
        sStarted = true;
        gIdleCallbacks.addFunction(onIdle, nullptr);
    }
    return asset_cache_bytes - sMaxBytes;
}

void CVAvatarCache::clear()
{
    const std::string dir = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "avatarcache");
    LL_INFOS("AvatarCache") << "Forgetting every avatar" << LL_ENDL;
    gDirUtilp->deleteFilesInDir(dir, "*");
    sWatched.clear();
}
