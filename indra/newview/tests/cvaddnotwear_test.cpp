/**
 * @file cvaddnotwear_test.cpp
 * @brief Tests for Add, not Wear (cvaddnotwear.h).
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

#include "linden_common.h"

#include "../test/lltut.h"

#include "../cvaddnotwear.h"
#include "llcontrol.h"

// The viewer's settings, which hideWear reads
LLControlGroup gSavedSettings("Global");

namespace tut
{
    struct addnotwear_data
    {
    };
    typedef test_group<addnotwear_data> addnotwear_group;
    typedef addnotwear_group::object addnotwear_object;
    tut::addnotwear_group addnotwear_testgroup("CVAddNotWear");

    typedef CVAddNotWear::entries_t entries_t;

    // Item menus: Wear goes where Add is offered; a body part (no Add) keeps Wear; the setting brings it back
    template<> template<>
    void addnotwear_object::test<1>()
    {
        const entries_t attachment = { "Wearable And Object Wear", "Wearable Add", "Properties" };
        ensure("attachment: Add only", CVAddNotWear::itemEntries(attachment, true) == entries_t({ "Wearable Add", "Properties" }));
        ensure("setting on: both", CVAddNotWear::itemEntries(attachment, false) == attachment);
        const entries_t body_part = { "Wearable And Object Wear", "Properties" };
        ensure("body part: Wear kept", CVAddNotWear::itemEntries(body_part, true) == body_part);
    }

    // Folder menus: Add To Outfit without Replace Outfit or Wear Items, but an outfit keeps Replace Outfit
    template<> template<>
    void addnotwear_object::test<2>()
    {
        const entries_t folder = { "Add To Outfit", "Wear Items", "Replace Outfit", "Remove From Outfit" };
        entries_t items = folder;
        CVAddNotWear::folderEntries(items, false, true);
        ensure("folder: Add only", items == entries_t({ "Add To Outfit", "Remove From Outfit" }));
        items = folder;
        CVAddNotWear::folderEntries(items, true, true);
        ensure("outfit: unchanged", items == folder);
        items = folder;
        CVAddNotWear::folderEntries(items, false, false);
        ensure("setting on: unchanged", items == folder);
        items = { "Replace Outfit", "Remove From Outfit" };
        CVAddNotWear::folderEntries(items, false, true);
        ensure("no Add To Outfit: Replace kept", items == entries_t({ "Replace Outfit", "Remove From Outfit" }));
    }

    // Drops: added, Ctrl in place; the setting swaps them back; the outfit editor's Wear follows Add
    template<> template<>
    void addnotwear_object::test<3>()
    {
        ensure("drop: added", !CVAddNotWear::dropReplaces(false, true));
        ensure("Ctrl-drop: in place", CVAddNotWear::dropReplaces(true, true));
        ensure("setting on, drop: in place", CVAddNotWear::dropReplaces(false, false));
        ensure("setting on, Ctrl-drop: added", !CVAddNotWear::dropReplaces(true, false));
        ensure("list: Add offered, Wear hidden", !CVAddNotWear::showWear(true, true));
        ensure("list: no Add, Wear shown", CVAddNotWear::showWear(false, true));
        ensure("list: setting on, Wear shown", CVAddNotWear::showWear(true, false));
    }

    // The setting: off (the default) hides Wear
    template<> template<>
    void addnotwear_object::test<4>()
    {
        gSavedSettings.declareBOOL("CVShowWearWhereAddExists", false, "test");
        ensure("default: hidden", CVAddNotWear::hideWear());
        gSavedSettings.setBOOL("CVShowWearWhereAddExists", true);
        ensure("on: shown", !CVAddNotWear::hideWear());
    }
}
