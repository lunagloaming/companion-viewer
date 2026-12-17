/**
 * @file cvaddnotwear.h
 * @brief Add, not Wear: where both are offered, only Add (put on beside what is worn) is shown.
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

#ifndef CV_ADDNOTWEAR_H
#define CV_ADDNOTWEAR_H

#include <string>
#include <vector>

// Wear puts a thing on in place of what is worn there; Add puts it on beside it, which is what is wanted now that
// an attachment point holds several things. Wherever both are offered, only Add is shown:
// - inventory and inventory gallery menus for clothing and attachments (body parts, which only replace, keep Wear)
// - folder menus: Add To Outfit, without Replace Outfit or Wear Items (an outfit folder still has Replace Outfit)
// - the outfit editor's wearable lists
// - an object's right-click Put On menu, the object inspector, and the pie menu (its Wear slice is now Add)
// Clothing and attachments dropped onto the avatar are added; Ctrl puts them on in place (it was the other way
// round). CVShowWearWhereAddExists (off) brings back Wear and the old drop behaviour.
namespace CVAddNotWear
{
    typedef std::vector<std::string> entries_t;     // the same as llinventorybridge.h's menuentry_vec_t

    // Whether Wear is hidden where Add is offered (CVShowWearWhereAddExists off)
    bool hideWear();

    // For hide_context_entries: an item menu's entries without Wear where Add is among them
    entries_t itemEntries(const entries_t& entries, bool hide_wear);
    inline entries_t itemEntries(const entries_t& entries) { return itemEntries(entries, hideWear()); }

    // For folder menus: without Replace Outfit and Wear Items where Add To Outfit is among them; not for an outfit,
    // which is still put on in place of the current one
    void folderEntries(entries_t& items, bool is_outfit, bool hide_wear);
    inline void folderEntries(entries_t& items, bool is_outfit) { folderEntries(items, is_outfit, hideWear()); }

    // Dropped onto the avatar: whether it goes on in place of what is worn there (true) or beside it
    inline bool dropReplaces(bool control_held, bool hide_wear) { return control_held == hide_wear; }
    inline bool dropReplaces(bool control_held) { return dropReplaces(control_held, hideWear()); }

    // The outfit editor's wearable lists: whether Wear shows beside an Add that is (or isn't) offered
    inline bool showWear(bool add_offered, bool hide_wear) { return !(add_offered && hide_wear); }
    inline bool showWear(bool add_offered) { return showWear(add_offered, hideWear()); }
}

#endif // CV_ADDNOTWEAR_H
