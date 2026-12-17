/**
 * @file cvradarhooks.h
 * @brief The places our nearby people features hook into Firestorm's radar.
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

#ifndef CV_RADARHOOKS_H
#define CV_RADARHOOKS_H

#include "llsd.h"
#include "lluictrl.h"
#include "lluuid.h"
#include "v4color.h"

#include <ctime>
#include <functional>
#include <map>
#include <string>
#include <string_view>

class LLChat;
class LLScrollListCtrl;
class LLScrollListItem;

// Firestorm's radar (FSRadar, FSPanelRadar, FSRadarMenu) and the chat code call these from one marked line
// each; our features (the Greeted checkbox, welcomes, tips) register what they do here from their own files,
// so adding or removing a feature never touches Firestorm's or Linden Lab's code again.
// The registry and its calls are in cvradarhooks.cpp, which links without the viewer so it can be tested;
// what reaches into Firestorm's list (refreshSoon, setUpList, addCheckboxColumn) is in cvradarlist.cpp.
class CVRadarHooks
{
public:
    // --- Registration, by our features (once, at startup) ---

    // FSRadar::updateRadarList, once per update: before the avatars, for each avatar in range (its first
    // seen time may be changed), and after them
    static void onUpdateStarted(std::function<void(time_t now)> callback);
    static void onAvatarSeen(std::function<void(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen)> callback);
    static void onUpdateEnded(std::function<void(time_t now)> callback);

    // A highlight: a colour for the name and a place in the list, so the two always agree. For each person
    // the highlights are asked in precedence order (lowest first); the first that applies (returns true,
    // having set the colour) decides both. Its list group puts the person in the list whatever column it is
    // sorted by: groups below LIST_GROUP_NORMAL come first, lowest first; within a group the column decides.
    // Precedence and group can differ: a tipper waiting for thanks wins over a newcomer waiting for a
    // greeting (green, not cyan) but is listed below the newcomers.
    static constexpr S32 LIST_GROUP_NORMAL = 1000;
    static void addHighlight(S32 precedence, S32 list_group, std::function<bool(const LLUUID& id, LLColor4& colour)> applies);
    static bool hasHighlights();
    // The list group of the highlight that applies to someone, or LIST_GROUP_NORMAL
    static S32 listGroup(const LLUUID& id);

    // A column of our own: its bit in FSRadarColumnConfig, and the cells it adds to each row
    // (columns, Firestorm's array of cells; append to it).
    static void addColumn(const std::string& name, U32 bit, std::function<void(const LLUUID& id, LLSD& columns)> cells);
    // After a row is added to the list, for cells that do something (a checkbox)
    static void onRowAdded(std::function<void(const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list)> callback);
    // A column of checkboxes: ticked says whether one is ticked, clicked hears a click on one
    static void addCheckboxColumn(const std::string& name, U32 bit, std::function<bool(const LLUUID& id)> ticked,
                                  std::function<void(const LLUUID& id, bool ticked)> clicked);

    // The nearby people context menu, built for one person
    using MenuCallback = std::function<void(const LLUUID& id, LLUICtrl::CommitCallbackRegistry::ScopedRegistrar& commit,
                                            LLUICtrl::EnableCallbackRegistry::ScopedRegistrar& enable)>;
    static void onMenu(MenuCallback callback);

    // Nearby chat as it arrives, and IMs from objects
    static void onNearbyChat(std::function<void(const LLChat& chat, std::string_view text)> callback);
    static void onObjectIM(std::function<void(std::string_view text, std::string_view object_name)> callback);

    // Rebuild the list at once (on the next idle), so a change shows straight away
    static void refreshSoon();

    // --- Called from Firestorm's and Linden Lab's code ---

    static void updateStarted(time_t now);
    static void avatarSeen(const LLUUID& id, F32 range, F32 chat_range, time_t now, time_t& first_seen);
    static void updateEnded(time_t now);
    static void nameColour(const LLUUID& id, LLColor4& colour);
    static void addColumnBits(std::map<std::string, U32>& bits);
    static void setUpList(LLScrollListCtrl* list);
    static void addCells(const LLUUID& id, LLSD& columns);
    static void rowAdded(const LLUUID& id, LLScrollListItem* row, LLScrollListCtrl* list);
    static void setUpMenu(const LLUUID& id, LLUICtrl::CommitCallbackRegistry::ScopedRegistrar& commit,
                          LLUICtrl::EnableCallbackRegistry::ScopedRegistrar& enable);
    static void nearbyChat(const LLChat& chat, std::string_view text);
    static void objectIM(std::string_view text, std::string_view object_name);
};

#endif // CV_RADARHOOKS_H
