/**
 * @file cvwindowedgedock.cpp
 * @brief Docks floaters to the edges of the viewer window, taking the space from the world view.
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

#include "cvwindowedgedock.h"

#include "llapp.h"
#include "llcontrol.h"
#include "lldraghandle.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llmenugl.h"
#include "llrender2dutils.h"
#include "llresizebar.h"
#include "llresizehandle.h"
#include "llui.h"
#include "lluicolortable.h"
#include "lluictrlfactory.h"

#include <algorithm>
#include <sstream>

namespace
{
    // An area may take at most this share of the window across its edge, and a floater
    // whose minimum size across the edge is larger can't dock there.
    constexpr F32 MAX_AREA_SHARE = 0.4f;

    // How close to the window edge the mouse must be while dragging a title bar to dock there.
    constexpr S32 DROP_ZONE = 16;

    const char* const EDGE_NAMES[CVWindowEdgeDock::EDGE_COUNT] = { "top", "left", "right", "bottom" };

    LLControlGroup* settings()
    {
        return LLUI::getInstance()->mSettingGroups["config"];
    }

    // Whether a floater is on a list setting, by the name it is registered under or the name in its XUI file
    bool isListed(const char* setting, LLFloater* floater)
    {
        LLControlGroup* group = settings();
        if (!group || !group->controlExists(setting))
        {
            return false;
        }
        const LLSD listed = group->getLLSD(setting);
        const std::string& name = floater->getInstanceName();
        const std::string& xui_name = floater->getName();
        for (LLSD::array_const_iterator it = listed.beginArray(); it != listed.endArray(); ++it)
        {
            const std::string listed_name = it->asString();
            if (listed_name == name || listed_name == xui_name)
            {
                return true;
            }
        }
        return false;
    }
}

CVWindowEdgeDock::CVWindowEdgeDock()
{
    for (S32 edge = 0; edge < EDGE_COUNT; ++edge)
    {
        mDepths[edge] = 0;
        mAppliedInsets[edge] = 0;
        mUse[edge] = USE_NOT_USED;
    }
}

CVWindowEdgeDock::~CVWindowEdgeDock()
{
}

// static
CVWindowEdgeDock::EEdge CVWindowEdgeDock::edgeFromName(const std::string& name)
{
    for (S32 edge = 0; edge < EDGE_COUNT; ++edge)
    {
        if (name == EDGE_NAMES[edge])
        {
            return (EEdge)edge;
        }
    }
    return EDGE_NONE;
}

// static
std::string CVWindowEdgeDock::edgeName(EEdge edge)
{
    return (edge > EDGE_NONE && edge < EDGE_COUNT) ? EDGE_NAMES[edge] : "";
}

void CVWindowEdgeDock::setUp(LLView* main_view, LLView* world_view, LLView* toolbar_holder)
{
    addInsetView(world_view);
    addInsetView(toolbar_holder);
    if (LLView* navigation_bar = main_view ? main_view->findChild<LLView>("navigation_bar") : nullptr)
    {
        setNavigationBar(navigation_bar->findChild<LLView>("navigation_bar_visibility_panel"),
                         navigation_bar->findChild<LLView>("favorites_bar_visibility_panel"),
                         navigation_bar->findChild<LLView>("favorite"));
    }
}

// static
void CVWindowEdgeDock::firstLogin()
{
    LLControlGroup* group = settings();
    if (group && group->controlExists("CVWindowEdgeDockOpenAtFirstLogin") && group->getBOOL("CVWindowEdgeDockOpenAtFirstLogin"))
    {
        group->setBOOL("CVWindowEdgeDockOpenAtFirstLogin", false);
        LLFloaterReg::showInstance("people", LLSD(), false);
        LLFloaterReg::showInstance("fs_im_container", LLSD(), false);
    }
}

void CVWindowEdgeDock::addInsetView(LLView* view)
{
    if (view)
    {
        mInsetViews.push_back(view->getHandle());
        mInsetsDirty = true;
    }
}

void CVWindowEdgeDock::setNavigationBar(LLView* location_row, LLView* favorites_row, LLView* favorites)
{
    mLocationRow = location_row ? location_row->getHandle() : LLHandle<LLView>();
    mFavoritesRow = favorites_row ? favorites_row->getHandle() : LLHandle<LLView>();
    mFavorites = favorites ? favorites->getHandle() : LLHandle<LLView>();
    if (favorites && favorites->getParent())
    {
        mFavoritesMarginLeft = favorites->getRect().mLeft;
        mFavoritesMarginRight = favorites->getParent()->getRect().getWidth() - favorites->getRect().mRight;
    }
    measureNavigationBar();
    mLayoutDirty = true;
}

bool CVWindowEdgeDock::measureNavigationBar()
{
    // The bottom of each row in the floater view, if shown
    auto bottom_of = [](const LLHandle<LLView>& handle)
    {
        LLView* row = handle.get();
        if (!row || !gFloaterView || !row->isInVisibleChain() || row->getRect().getHeight() <= 0)
        {
            return S32_MAX;
        }
        LLRect in_floater_view;
        row->localRectToOtherView(row->getLocalRect(), &in_floater_view, gFloaterView);
        return in_floater_view.mBottom;
    };
    const S32 dock_top = bottom_of(mLocationRow);
    S32 favorites_bottom = bottom_of(mFavoritesRow);
    if (favorites_bottom == S32_MAX)
    {
        favorites_bottom = dock_top;
    }
    const bool changed = dock_top != mDockTop || favorites_bottom != mFavoritesBottom;
    mDockTop = dock_top;
    mFavoritesBottom = favorites_bottom;
    return changed;
}

void CVWindowEdgeDock::fitFavorites(const LLRect rects[EDGE_COUNT])
{
    LLView* favorites = mFavorites.get();
    LLView* parent = favorites ? favorites->getParent() : nullptr;
    if (!parent || !gFloaterView)
    {
        return;
    }

    // Side areas that reach up beside the favorites row narrow it
    const LLRect frame = getFrame();
    S32 left = frame.mLeft;
    S32 right = frame.mRight;
    if (rects[EDGE_LEFT].notEmpty() && rects[EDGE_LEFT].mTop > mFavoritesBottom)
    {
        left = rects[EDGE_LEFT].mRight;
    }
    if (rects[EDGE_RIGHT].notEmpty() && rects[EDGE_RIGHT].mTop > mFavoritesBottom)
    {
        right = rects[EDGE_RIGHT].mLeft;
    }
    S32 parent_left = 0;
    S32 parent_right = 0;
    S32 unused = 0;
    gFloaterView->localPointToOtherView(left, 0, &parent_left, &unused, parent);
    gFloaterView->localPointToOtherView(right, 0, &parent_right, &unused, parent);

    const S32 width = parent->getRect().getWidth();
    LLRect rect = favorites->getRect();
    rect.mLeft = llmax(mFavoritesMarginLeft, parent_left + mFavoritesMarginLeft);
    rect.mRight = llmax(rect.mLeft + 1, llmin(width - mFavoritesMarginRight, parent_right - mFavoritesMarginRight));
    if (rect != favorites->getRect())
    {
        favorites->setShape(rect);
    }
}

//-----------------------------------------------------------------------------
// Saved layout
//-----------------------------------------------------------------------------

void CVWindowEdgeDock::loadLayout()
{
    mLoaded = true;

    LLControlGroup* group = settings();
    if (!group || !group->controlExists("CVWindowEdgeDockLayout"))
    {
        return;
    }

    const LLSD layout = group->getLLSD("CVWindowEdgeDockLayout");
    if (!layout.isMap())
    {
        return;
    }

    const LLSD& depths = layout["depths"];
    for (LLSD::map_const_iterator it = depths.beginMap(); it != depths.endMap(); ++it)
    {
        EEdge edge = edgeFromName(it->first);
        if (edge != EDGE_NONE)
        {
            mAreas[edge].mDepth = it->second.asInteger();
        }
    }

    const LLSD& order = layout["order"];
    for (LLSD::array_const_iterator it = order.beginArray(); it != order.endArray(); ++it)
    {
        EEdge edge = edgeFromName(it->asString());
        if (edge != EDGE_NONE && std::find(mOrder.begin(), mOrder.end(), edge) == mOrder.end())
        {
            mOrder.push_back(edge);
        }
    }

    // Areas that showed a floater keep their place until it shows again. Layouts saved before
    // "in_use" was written count every area in the order as showing.
    const bool has_use = layout.has("in_use");
    const LLSD& in_use = layout["in_use"];
    for (EEdge edge : mOrder)
    {
        bool used = !has_use;
        for (LLSD::array_const_iterator it = in_use.beginArray(); it != in_use.endArray() && !used; ++it)
        {
            used = edgeFromName(it->asString()) == edge;
        }
        mUse[edge] = used ? USE_PENDING : USE_NOT_USED;
    }

    const LLSD& floaters = layout["floaters"];
    for (LLSD::array_const_iterator it = floaters.beginArray(); it != floaters.endArray(); ++it)
    {
        const LLSD& saved = *it;
        EEdge edge = edgeFromName(saved["edge"].asString());
        if (edge == EDGE_NONE || saved["name"].asString().empty())
        {
            continue;
        }

        Entry entry;
        entry.mName = saved["name"].asString();
        entry.mKey = saved["key"];
        entry.mLength = (F32)saved["length"].asReal();
        if (saved.has("free_rect"))
        {
            entry.mFreeRect.setValue(saved["free_rect"]);
        }
        mAreas[edge].mEntries.push_back(entry);
    }
    updateOrder();
}

void CVWindowEdgeDock::saveLayout()
{
    LLControlGroup* group = settings();
    if (!group || !group->controlExists("CVWindowEdgeDockLayout"))
    {
        return;
    }

    LLSD layout = LLSD::emptyMap();
    LLSD depths = LLSD::emptyMap();
    LLSD floaters = LLSD::emptyArray();
    for (S32 edge = 0; edge < EDGE_COUNT; ++edge)
    {
        depths[EDGE_NAMES[edge]] = mAreas[edge].mDepth;
        for (const Entry& entry : mAreas[edge].mEntries)
        {
            LLSD saved;
            saved["name"] = entry.mName;
            saved["key"] = entry.mKey;
            saved["edge"] = EDGE_NAMES[edge];
            saved["length"] = entry.mLength;
            saved["free_rect"] = entry.mFreeRect.getValue();
            floaters.append(saved);
        }
    }
    LLSD order = LLSD::emptyArray();
    LLSD in_use = LLSD::emptyArray();
    for (EEdge edge : mOrder)
    {
        order.append(EDGE_NAMES[edge]);
        if (mUse[edge] != USE_NOT_USED)
        {
            in_use.append(EDGE_NAMES[edge]);
        }
    }
    layout["depths"] = depths;
    layout["order"] = order;
    layout["in_use"] = in_use;
    layout["floaters"] = floaters;
    group->setLLSD("CVWindowEdgeDockLayout", layout);
}

//-----------------------------------------------------------------------------
// Entries
//-----------------------------------------------------------------------------

CVWindowEdgeDock::Entry* CVWindowEdgeDock::findEntry(const LLFloater* floater, EEdge* edge_out, size_t* index_out)
{
    if (!floater)
    {
        return nullptr;
    }

    for (S32 edge = 0; edge < EDGE_COUNT; ++edge)
    {
        std::vector<Entry>& entries = mAreas[edge].mEntries;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].mFloater.get() == floater)
            {
                if (edge_out)
                {
                    *edge_out = (EEdge)edge;
                }
                if (index_out)
                {
                    *index_out = i;
                }
                return &entries[i];
            }
        }
    }
    return nullptr;
}

// A saved entry with no live floater that this floater should take over
CVWindowEdgeDock::Entry* CVWindowEdgeDock::findSavedEntry(LLFloater* floater, EEdge* edge_out)
{
    const std::string& name = floater->getInstanceName();
    if (name.empty())
    {
        return nullptr;
    }

    for (S32 edge = 0; edge < EDGE_COUNT; ++edge)
    {
        for (Entry& entry : mAreas[edge].mEntries)
        {
            if (entry.mName == name
                && !entry.mFloater.get()
                && LLFloater::KeyCompare::equate(entry.mKey, floater->getKey()))
            {
                *edge_out = (EEdge)edge;
                return &entry;
            }
        }
    }
    return nullptr;
}

void CVWindowEdgeDock::removeEntry(EEdge edge, size_t index, bool restore_free_rect)
{
    std::vector<Entry>& entries = mAreas[edge].mEntries;
    if (index >= entries.size())
    {
        return;
    }

    LLFloater* floater = entries[index].mFloater.get();
    LLRect free_rect = entries[index].mFreeRect;
    if (diagnosticsEnabled())
    {
        LL_INFOS("WindowEdgeDock") << "Undocked " << entries[index].mName << " from the " << edgeName(edge) << " edge" << LL_ENDL;
    }
    entries.erase(entries.begin() + index);
    updateOrder();

    if (floater)
    {
        setDockedState(floater, false);
        if (restore_free_rect)
        {
            restoreFloater(floater, free_rect);
        }
    }
    arrange();
}

bool CVWindowEdgeDock::isActive(const Entry& entry) const
{
    LLFloater* floater = entry.mFloater.get();
    return floater
        && !floater->isDead()
        && floater->isEdgeDocked()
        && floater->getVisible()
        && !floater->isMinimized()
        && floater->getParent() == gFloaterView;
}

void CVWindowEdgeDock::setDockedState(LLFloater* floater, bool docked)
{
    EEdge edge = EDGE_NONE;
    if (docked)
    {
        findEntry(floater, &edge);
    }
    setResizeControls(floater, docked, edge);
}

void CVWindowEdgeDock::setResizeControls(LLFloater* floater, bool docked, EEdge edge)
{
    auto controls = std::find_if(mResizeControls.begin(), mResizeControls.end(),
                                 [floater](const ResizeControls& c) { return c.mFloater.get() == floater; });
    if (docked && !floater->mEdgeDocked)
    {
        std::erase_if(mResizeControls, [](const ResizeControls& c) { return c.mFloater.isDead(); });
        ResizeControls shown;
        shown.mFloater = floater->getHandle();
        for (S32 i = 0; i < 4; ++i)
        {
            shown.mBarVisible[i] = floater->mResizeBar[i] && floater->mResizeBar[i]->getVisible();
            shown.mHandleVisible[i] = floater->mResizeHandle[i] && floater->mResizeHandle[i]->getVisible();
        }
        mResizeControls.push_back(shown);
        controls = std::prev(mResizeControls.end());
    }
    if (!docked && !floater->mEdgeDocked)
    {
        return;
    }
    floater->mEdgeDocked = docked;
    if (controls == mResizeControls.end())
    {
        return;
    }

    S32 outer_side = -1;
    switch (edge)
    {
    case EDGE_TOP:    outer_side = LLResizeBar::TOP; break;
    case EDGE_LEFT:   outer_side = LLResizeBar::LEFT; break;
    case EDGE_RIGHT:  outer_side = LLResizeBar::RIGHT; break;
    case EDGE_BOTTOM: outer_side = LLResizeBar::BOTTOM; break;
    default: break;
    }
    for (S32 i = 0; i < 4; ++i)
    {
        if (floater->mResizeBar[i])
        {
            floater->mResizeBar[i]->setVisible(controls->mBarVisible[i] && !(docked && i == outer_side));
        }
        if (floater->mResizeHandle[i])
        {
            floater->mResizeHandle[i]->setVisible(controls->mHandleVisible[i] && !docked);
        }
    }
    if (!docked)
    {
        mResizeControls.erase(controls);
    }
}

void CVWindowEdgeDock::restoreFloater(LLFloater* floater, const LLRect& free_rect)
{
    LLRect rect = free_rect;
    if (rect.isEmpty())
    {
        rect = floater->getRect();
    }
    // As the user's own move: the floater is kept on screen and remembers where it is.
    floater->setShape(rect, true);
    if (gFloaterView)
    {
        gFloaterView->adjustToFitScreen(floater, false);
    }
}

//-----------------------------------------------------------------------------
// Docking
//-----------------------------------------------------------------------------

LLRect CVWindowEdgeDock::getFrame() const
{
    return gFloaterView ? gFloaterView->getLocalRect() : LLRect();
}

S32 CVWindowEdgeDock::acrossSize(LLFloater* floater, EEdge edge) const
{
    if (isHorizontal(edge))
    {
        return floater->isResizable() ? floater->getMinHeight() : floater->getRect().getHeight();
    }
    return floater->isResizable() ? floater->getMinWidth() : floater->getRect().getWidth();
}

S32 CVWindowEdgeDock::alongMinimum(LLFloater* floater, EEdge edge) const
{
    if (!floater->isResizable())
    {
        return isHorizontal(edge) ? floater->getRect().getWidth() : floater->getRect().getHeight();
    }
    return isHorizontal(edge) ? floater->getMinWidth() : floater->getMinHeight();
}

S32 CVWindowEdgeDock::maxDepth(EEdge edge, const LLRect& frame) const
{
    return (S32)((isHorizontal(edge) ? frame.getHeight() : frame.getWidth()) * MAX_AREA_SHARE);
}

bool CVWindowEdgeDock::canDock(LLFloater* floater, EEdge edge)
{
    if (!floater || edge <= EDGE_NONE || edge >= EDGE_COUNT || !gFloaterView)
    {
        return false;
    }

    // Only free, movable floaters that can be found again by name
    if (floater->getParent() != gFloaterView
        || floater->getHost()
        || floater->isDocked()          // attached to a button (LLDockableFloater), a different thing
        || !floater->getCanDrag()
        || floater->getInstanceName().empty())
    {
        return false;
    }

    if (isListed("CVWindowEdgeDockExcluded", floater))
    {
        return false;
    }

    // Too big for this edge
    const LLRect frame = getFrame();
    if (acrossSize(floater, edge) > maxDepth(edge, frame))
    {
        return false;
    }
    if (alongMinimum(floater, edge) > (isHorizontal(edge) ? frame.getWidth() : frame.getHeight()))
    {
        return false;
    }

    return true;
}

bool CVWindowEdgeDock::keepsInside(LLFloater* floater) const
{
    LLControlGroup* group = settings();
    if (!floater || !group || !group->controlExists("CVKeepFloatersInside") || !group->getBOOL("CVKeepFloatersInside"))
    {
        return false;
    }
    if (floater->isDocked())
    {
        // Attached to a toolbar button (LLDockableFloater), which places it
        return false;
    }
    return !isListed("CVKeepFloatersInsideExcluded", floater);
}

CVWindowEdgeDock::EEdge CVWindowEdgeDock::getEdge(const LLFloater* floater) const
{
    EEdge edge = EDGE_NONE;
    if (floater && floater->isEdgeDocked())
    {
        const_cast<CVWindowEdgeDock*>(this)->findEntry(floater, &edge);
    }
    return edge;
}

void CVWindowEdgeDock::dock(LLFloater* floater, EEdge edge, S32 position)
{
    if (!mLoaded)
    {
        loadLayout();
    }

    if (floater && floater->isMinimized())
    {
        floater->setMinimized(false);
    }
    if (!canDock(floater, edge))
    {
        return;
    }

    Entry entry;
    entry.mName = floater->getInstanceName();
    entry.mKey = floater->getKey();
    entry.mFloater = floater->getHandle();
    entry.mFreeRect = floater->getRect();
    entry.mLength = (F32)(isHorizontal(edge) ? floater->getRect().getWidth() : floater->getRect().getHeight());

    // Already docked somewhere: keep where it was before that
    EEdge old_edge = EDGE_NONE;
    size_t old_index = 0;
    if (Entry* old_entry = findEntry(floater, &old_edge, &old_index))
    {
        entry.mFreeRect = old_entry->mFreeRect;
        if (old_edge == edge)
        {
            entry.mLength = old_entry->mLength;
            if (position > (S32)old_index)
            {
                --position;     // the entries after it move up once it is taken out
            }
        }
        mAreas[old_edge].mEntries.erase(mAreas[old_edge].mEntries.begin() + old_index);
    }

    // The first floater in an area keeps its size across the edge
    Area& area = mAreas[edge];
    bool area_in_use = false;
    for (const Entry& other : area.mEntries)
    {
        area_in_use = area_in_use || isActive(other);
    }
    if (!area_in_use)
    {
        area.mDepth = isHorizontal(edge) ? floater->getRect().getHeight() : floater->getRect().getWidth();
    }

    if (position < 0 || position > (S32)area.mEntries.size())
    {
        position = (S32)area.mEntries.size();
    }
    area.mEntries.insert(area.mEntries.begin() + position, entry);
    updateOrder();

    if (diagnosticsEnabled())
    {
        LL_INFOS("WindowEdgeDock") << "Docked floater " << entry.mName << " (" << floater->getName() << ") to the "
                                   << edgeName(edge) << " edge" << LL_ENDL;
    }

    setDockedState(floater, true);
    arrange();
    saveLayout();
    floater->setFrontmost(false);
}

void CVWindowEdgeDock::undock(LLFloater* floater)
{
    EEdge edge = EDGE_NONE;
    size_t index = 0;
    if (findEntry(floater, &edge, &index))
    {
        removeEntry(edge, index, true);
        saveLayout();
    }
}

//-----------------------------------------------------------------------------
// Hooks
//-----------------------------------------------------------------------------

// static
void CVWindowEdgeDock::visibilityChanged(LLFloater* floater, bool visible)
{
    // Showing a floater that was docked to a window edge docks it again; hiding one frees its space
    if (visible || (floater->isEdgeDocked() && instanceExists()))
    {
        instance().onFloaterVisibilityChanged(floater, visible);
    }
}

// static
void CVWindowEdgeDock::closing(LLFloater* floater, bool app_quitting)
{
    if (floater->isEdgeDocked())
    {
        instance().onFloaterClosed(floater, app_quitting);
    }
}

// static
void CVWindowEdgeDock::minimizedChanged(LLFloater* floater)
{
    if (floater->isEdgeDocked())
    {
        instance().onFloaterMinimized(floater);
    }
}

// static
void CVWindowEdgeDock::reshaped(LLFloater* floater, const LLRect& old_rect, bool by_user)
{
    // Resizing a floater docked to a window edge resizes its area or moves the divider beside it
    if (by_user && placesFloater(floater))
    {
        instance().onFloaterReshapedByUser(floater, old_rect);
    }
}

// static
void CVWindowEdgeDock::attachedElsewhere(LLFloater* floater)
{
    if (floater->isEdgeDocked())
    {
        instance().onFloaterAttachedElsewhere(floater);
    }
}

// static
void CVWindowEdgeDock::undockIfDocked(LLFloater* floater)
{
    if (floater->isEdgeDocked())
    {
        instance().undock(floater);
    }
}

// static
bool CVWindowEdgeDock::placesFloater(const LLFloater* floater)
{
    return floater->isEdgeDocked() && !floater->isMinimized();
}

// static
bool CVWindowEdgeDock::fitInside(LLFloaterView* floater_view, LLFloater* floater)
{
    // Keep free floaters entirely inside the space the docked areas and toolbars leave (the snap rect).
    // Linden Lab's rule keeps only 16 pixels of a floater on the whole window, so one can sit over a docked
    // area or mostly off screen. Its relative position (LL_COORD_FLOATER) is measured from the snap rect and
    // then falls outside -1..1, and each time the window or the docked areas change size it lands further
    // out (the Appearance floater ended up 709 pixels left of the window). Not while its title bar or edges
    // are being dragged: stopInsideWhileDragged() stops a dragged one at the edge of this area, and a resize
    // is fitted when it ends. Minimized floaters keep Linden Lab's rule.
    if (floater->isMinimized() || !instance().keepsInside(floater))
    {
        return false;
    }
    LLView* mouse_captor = dynamic_cast<LLView*>(gFocusMgr.getMouseCapture());
    if (mouse_captor && mouse_captor->getParent() == floater)
    {
        return false;
    }

    const LLRect free_area = floater_view->getSnapRect();
    const LLRect old_rect = floater->getRect();
    if (old_rect.getWidth() <= free_area.getWidth() && old_rect.getHeight() <= free_area.getHeight())
    {
        floater->fitWithDependentsOnScreen(floater_view->mToolbarLeftRect, floater_view->mToolbarBottomRect,
                                           floater_view->mToolbarRightRect, floater_view->mMainChatbarRect,
                                           floater_view->mUtilityBarRect, free_area, S32_MAX);
    }
    else
    {
        // Too big even after shrinking: inside where it fits, else aligned with the top and left, where the title bar is
        S32 delta_x = 0;
        if (old_rect.getWidth() > free_area.getWidth() || old_rect.mLeft < free_area.mLeft)
        {
            delta_x = free_area.mLeft - old_rect.mLeft;
        }
        else if (old_rect.mRight > free_area.mRight)
        {
            delta_x = free_area.mRight - old_rect.mRight;
        }
        S32 delta_y = 0;
        if (old_rect.getHeight() > free_area.getHeight() || old_rect.mTop > free_area.mTop)
        {
            delta_y = free_area.mTop - old_rect.mTop;
        }
        else if (old_rect.mBottom < free_area.mBottom)
        {
            delta_y = free_area.mBottom - old_rect.mBottom;
        }
        if (delta_x != 0 || delta_y != 0)
        {
            floater->translate(delta_x, delta_y);
        }
    }

    // Moved: remember where it is now, so the next reshape doesn't put it back out
    if (floater->getRect() != old_rect && floater->mPositioning == LLFloaterEnums::POSITIONING_RELATIVE)
    {
        LLRect screen_rect = floater->calcScreenRect();
        floater->mPosition = LLCoordGL(screen_rect.getCenterX(), screen_rect.getCenterY()).convert();
        floater->storeRectControl();
    }
    return true;
}

// static
void CVWindowEdgeDock::leaveOutDockedAreas(LLRect& snap_rect)
{
    if (instanceExists())
    {
        const CVWindowEdgeDock& dock = instance();
        snap_rect.mTop -= dock.getInset(EDGE_TOP);
        snap_rect.mBottom += dock.getInset(EDGE_BOTTOM);
        snap_rect.mLeft += dock.getInset(EDGE_LEFT);
        snap_rect.mRight -= dock.getInset(EDGE_RIGHT);
    }
}

// static
bool CVWindowEdgeDock::dragFromEdge(LLFloater* floater, S32 screen_x, S32 screen_y, S32& drag_last_x, S32& drag_last_y,
                                    S32& mouse_last_x, S32& mouse_last_y)
{
    if (!floater || !placesFloater(floater))
    {
        return false;
    }
    if (llabs(screen_x - drag_last_x) < UNDOCK_SLOP && llabs(screen_y - drag_last_y) < UNDOCK_SLOP)
    {
        return true;
    }
    instance().undockForDrag(floater, screen_x, screen_y);
    drag_last_x = mouse_last_x = screen_x;
    drag_last_y = mouse_last_y = screen_y;
    return true;
}

// static
void CVWindowEdgeDock::stopInsideWhileDragged(LLFloater* floater, LLRect& translated_rect, S32& delta_x, S32& delta_y)
{
    // Docking by dragging goes by the mouse, which can still go on to a window edge. The stop is added to the
    // move like a snap, so the floater only comes back once the mouse is back where it holds the title bar.
    if (!floater || !gFloaterView || floater->isMinimized() || floater->getParent() != gFloaterView
        || !instance().keepsInside(floater))
    {
        return;
    }
    const LLRect free_area = gFloaterView->getSnapRect();
    if (translated_rect.getWidth() > free_area.getWidth() || translated_rect.getHeight() > free_area.getHeight())
    {
        return;
    }
    S32 stop_x = 0;
    if (translated_rect.mLeft < free_area.mLeft)
    {
        stop_x = free_area.mLeft - translated_rect.mLeft;
    }
    else if (translated_rect.mRight > free_area.mRight)
    {
        stop_x = free_area.mRight - translated_rect.mRight;
    }
    S32 stop_y = 0;
    if (translated_rect.mBottom < free_area.mBottom)
    {
        stop_y = free_area.mBottom - translated_rect.mBottom;
    }
    else if (translated_rect.mTop > free_area.mTop)
    {
        stop_y = free_area.mTop - translated_rect.mTop;
    }
    translated_rect.translate(stop_x, stop_y);
    delta_x += stop_x;
    delta_y += stop_y;
}

// static
void CVWindowEdgeDock::dragEnded(LLView* drag_handle_parent)
{
    if (LLFloater* floater = dynamic_cast<LLFloater*>(drag_handle_parent))
    {
        instance().endDrag(floater);
    }
}

// static
bool CVWindowEdgeDock::titleBarRightClick(LLDragHandle* drag_handle, S32 x, S32 y)
{
    LLFloater* floater = dynamic_cast<LLFloater*>(drag_handle->getParent());
    return floater
        && dynamic_cast<LLDragHandleTop*>(drag_handle)
        && y >= drag_handle->getRect().getHeight() - floater->getHeaderHeight()
        && instance().showMenu(floater, drag_handle, x, y);
}

void CVWindowEdgeDock::onFloaterVisibilityChanged(LLFloater* floater, bool visible)
{
    if (!floater || (!visible && !floater->isEdgeDocked()) || floater->getInstanceName().empty())
    {
        return;
    }
    if (floater->isEdgeDocked())
    {
        logEvent(visible ? "shown" : "hidden", floater);
    }

    if (!mLoaded)
    {
        loadLayout();
    }

    if (visible && !floater->isEdgeDocked())
    {
        // Docked when it was last open: dock it again
        EEdge edge = EDGE_NONE;
        Entry* entry = findSavedEntry(floater, &edge);
        if (!entry)
        {
            return;
        }

        if (!canDock(floater, edge))
        {
            // Excluded since, or too big for the window now
            mAreas[edge].mEntries.erase(mAreas[edge].mEntries.begin() + (entry - &mAreas[edge].mEntries[0]));
            updateOrder();
            saveLayout();
            return;
        }

        entry->mFloater = floater->getHandle();
        if (!floater->getRect().isEmpty())
        {
            entry->mFreeRect = floater->getRect();
        }
        setDockedState(floater, true);
    }

    arrange();
}

void CVWindowEdgeDock::onFloaterMinimized(LLFloater* floater)
{
    if (floater && floater->isEdgeDocked())
    {
        logEvent(floater->isMinimized() ? "minimized" : "unminimized", floater);
        arrange();
    }
}

void CVWindowEdgeDock::onFloaterClosed(LLFloater* floater, bool app_quitting)
{
    if (!app_quitting)
    {
        logEvent("closed", floater);
    }
    // A closed single-instance floater docks again when it is next opened. Other floaters
    // (several inventories, profiles and so on) come and go, so they forget it.
    if (!app_quitting && floater && floater->isEdgeDocked() && !floater->getIsSingleInstance())
    {
        undock(floater);
    }
}

void CVWindowEdgeDock::onFloaterAttachedElsewhere(LLFloater* floater)
{
    EEdge edge = EDGE_NONE;
    size_t index = 0;
    if (floater && floater->isEdgeDocked() && findEntry(floater, &edge, &index))
    {
        logEvent("attached elsewhere", floater);
        removeEntry(edge, index, false);
        saveLayout();
    }
}

void CVWindowEdgeDock::onFloaterReshapedByUser(LLFloater* floater, const LLRect& old_rect)
{
    if (mArranging)
    {
        return;
    }

    EEdge edge = EDGE_NONE;
    size_t index = 0;
    if (!findEntry(floater, &edge, &index))
    {
        return;
    }

    Area& area = mAreas[edge];
    const LLRect frame = getFrame();
    const LLRect new_rect = floater->getRect();

    // The inner edge sets the area's depth
    S32 depth = -1;
    switch (edge)
    {
    case EDGE_LEFT:
        if (new_rect.mRight != old_rect.mRight)
            depth = new_rect.mRight - frame.mLeft;
        break;
    case EDGE_RIGHT:
        if (new_rect.mLeft != old_rect.mLeft)
            depth = frame.mRight - new_rect.mLeft;
        break;
    case EDGE_TOP:
        if (new_rect.mBottom != old_rect.mBottom)
            depth = frame.mTop - new_rect.mBottom;
        break;
    case EDGE_BOTTOM:
        if (new_rect.mTop != old_rect.mTop)
            depth = new_rect.mTop - frame.mBottom;
        break;
    default:
        break;
    }
    if (depth >= 0)
    {
        S32 min_depth = 0;
        for (const Entry& entry : area.mEntries)
        {
            if (isActive(entry))
            {
                min_depth = llmax(min_depth, acrossSize(entry.mFloater.get(), edge));
            }
        }
        area.mDepth = llclamp(depth, min_depth, llmax(min_depth, maxDepth(edge, frame)));
    }

    // The edges between floaters move the divider with the neighbour
    if (floater->isResizable())
    {
        const bool horizontal = isHorizontal(edge);
        auto along = [horizontal](const LLRect& rect) { return horizontal ? rect.getWidth() : rect.getHeight(); };

        // Neighbours: the one before (above, or to the left) and after
        S32 before = -1;
        S32 after = -1;
        for (S32 i = (S32)index - 1; i >= 0 && before < 0; --i)
        {
            if (isActive(area.mEntries[i]))
                before = i;
        }
        for (S32 i = (S32)index + 1; i < (S32)area.mEntries.size() && after < 0; ++i)
        {
            if (isActive(area.mEntries[i]))
                after = i;
        }

        // How much this floater grew at its start (top, or left) and its end
        S32 grow_start = horizontal ? old_rect.mLeft - new_rect.mLeft : new_rect.mTop - old_rect.mTop;
        S32 grow_end = horizontal ? new_rect.mRight - old_rect.mRight : old_rect.mBottom - new_rect.mBottom;

        // Every flexible floater's length becomes its actual size, so the shares are exact
        for (Entry& entry : area.mEntries)
        {
            if (isActive(entry) && entry.mFloater.get()->isResizable())
            {
                entry.mLength = (F32)along(entry.mFloater.get()->getRect());
            }
        }
        Entry& self = area.mEntries[index];
        self.mLength = (F32)along(old_rect);

        auto move_divider = [&](S32 neighbour, S32 grow)
        {
            if (neighbour < 0 || grow == 0)
                return;
            Entry& other = area.mEntries[neighbour];
            LLFloater* other_floater = other.mFloater.get();
            if (!other_floater->isResizable())
                return;
            const S32 self_min = alongMinimum(floater, edge);
            const S32 other_min = alongMinimum(other_floater, edge);
            grow = llclamp(grow, self_min - (S32)self.mLength, (S32)other.mLength - other_min);
            self.mLength += grow;
            other.mLength -= grow;
        };
        move_divider(before, grow_start);
        move_divider(after, grow_end);
    }

    arrange();
    saveLayout();
}

//-----------------------------------------------------------------------------
// Layout
//-----------------------------------------------------------------------------

void CVWindowEdgeDock::updateOrder()
{
    // Edges no longer docked to drop out; newly docked ones go last
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const EEdge edge = (EEdge)e;
        auto it = std::find(mOrder.begin(), mOrder.end(), edge);
        if (mAreas[edge].mEntries.empty() && it != mOrder.end())
        {
            mOrder.erase(it);
        }
    }
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const EEdge edge = (EEdge)e;
        if (!mAreas[edge].mEntries.empty() && std::find(mOrder.begin(), mOrder.end(), edge) == mOrder.end())
        {
            mOrder.push_back(edge);
        }
    }
}

void CVWindowEdgeDock::updateUse(const S32 depths[EDGE_COUNT])
{
    // An area that shows a floater again after showing none goes after the areas already showing, so the
    // area docked to first keeps the full length of its edge (an area whose floater was closed doesn't
    // keep its old place ahead of the others)
    bool changed = false;
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const EEdge edge = (EEdge)e;
        if (depths[edge] > 0)
        {
            if (mUse[edge] == USE_NOT_USED)
            {
                auto it = std::find(mOrder.begin(), mOrder.end(), edge);
                if (it != mOrder.end())
                {
                    mOrder.erase(it);
                }
                mOrder.push_back(edge);
                changed = true;
            }
            mUse[edge] = USE_SHOWING;
        }
        else if (mUse[edge] == USE_SHOWING)
        {
            mUse[edge] = USE_NOT_USED;
            changed = true;
        }
    }
    // Floaters closing while the viewer quits don't change the saved layout
    if (changed && !LLApp::isExiting())
    {
        saveLayout();
    }
}

void CVWindowEdgeDock::computeAreaRects(const LLRect& frame, const S32 depths[EDGE_COUNT], const std::vector<EEdge>& order,
                                        LLRect rects[EDGE_COUNT], LLRect* world_out) const
{
    // Each area in turn takes a strip along its edge of what the areas before it left. All of them start below the
    // navigation bar's location row; a top area starts below its favorites row too, which stays visible above it.
    LLRect remaining = frame;
    remaining.mTop = llmin(remaining.mTop, mDockTop);
    bool top_area = false;
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        rects[e] = LLRect();
    }
    for (EEdge edge : order)
    {
        const S32 depth = depths[edge];
        if (depth <= 0)
        {
            continue;
        }
        switch (edge)
        {
        case EDGE_LEFT:
            rects[edge] = LLRect(remaining.mLeft, remaining.mTop, remaining.mLeft + depth, remaining.mBottom);
            remaining.mLeft += depth;
            break;
        case EDGE_RIGHT:
            rects[edge] = LLRect(remaining.mRight - depth, remaining.mTop, remaining.mRight, remaining.mBottom);
            remaining.mRight -= depth;
            break;
        case EDGE_TOP:
        {
            const S32 top = llmin(remaining.mTop, mFavoritesBottom);
            rects[edge] = LLRect(remaining.mLeft, top, remaining.mRight, top - depth);
            remaining.mTop = top - depth;
            top_area = true;
            break;
        }
        case EDGE_BOTTOM:
            rects[edge] = LLRect(remaining.mLeft, remaining.mBottom + depth, remaining.mRight, remaining.mBottom);
            remaining.mBottom += depth;
            break;
        default:
            break;
        }
    }

    if (world_out)
    {
        // Without a top area, the world view runs up under the navigation bar, as it always has
        *world_out = remaining;
        if (!top_area)
        {
            world_out->mTop = frame.mTop;
        }
    }
}

void CVWindowEdgeDock::arrange()
{
    if (mArranging || !gFloaterView)
    {
        return;
    }
    mArranging = true;
    mLayoutDirty = false;

    const LLRect frame = getFrame();

    // Depths first: the areas docked to earlier decide where the later ones start
    S32 depths[EDGE_COUNT];
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const EEdge edge = (EEdge)e;
        Area& area = mAreas[edge];
        depths[edge] = 0;

        S32 min_depth = 0;
        bool in_use = false;
        for (const Entry& entry : area.mEntries)
        {
            if (isActive(entry))
            {
                in_use = true;
                min_depth = llmax(min_depth, acrossSize(entry.mFloater.get(), edge));
            }
        }
        if (in_use)
        {
            S32 depth = area.mDepth > 0 ? area.mDepth : min_depth;
            depths[edge] = llclamp(depth, min_depth, llmax(min_depth, maxDepth(edge, frame)));
        }
    }

    updateUse(depths);

    LLRect rects[EDGE_COUNT];
    computeAreaRects(frame, depths, mOrder, rects);

    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const EEdge edge = (EEdge)e;
        if (depths[edge] <= 0)
        {
            continue;
        }

        const bool horizontal = isHorizontal(edge);
        const LLRect& area_rect = rects[edge];
        const S32 length = horizontal ? area_rect.getWidth() : area_rect.getHeight();

        // Floaters that can't be resized keep their size; the others share what is left
        struct Slot
        {
            LLFloater*  mFloater;
            bool        mFixed;
            F32         mPreference;
            S32         mMinimum;
            S32         mSize;
        };
        std::vector<Slot> slots;
        S32 fixed_total = 0;
        for (Entry& entry : mAreas[edge].mEntries)
        {
            if (!isActive(entry))
            {
                continue;
            }
            LLFloater* floater = entry.mFloater.get();
            Slot slot;
            slot.mFloater = floater;
            slot.mFixed = !floater->isResizable();
            slot.mMinimum = alongMinimum(floater, edge);
            if (slot.mFixed)
            {
                slot.mSize = slot.mMinimum;
                fixed_total += slot.mSize;
            }
            else
            {
                if (entry.mLength <= 0.f)
                {
                    entry.mLength = (F32)(horizontal ? floater->getRect().getWidth() : floater->getRect().getHeight());
                }
                slot.mPreference = llmax(entry.mLength, 1.f);
                slot.mSize = 0;
            }
            slots.push_back(slot);
        }

        // Share the space by preference, giving any floater that would fall below its minimum
        // the minimum and sharing the rest again
        S32 flexible_space = llmax(length - fixed_total, 0);
        std::vector<bool> settled(slots.size(), false);
        for (size_t i = 0; i < slots.size(); ++i)
        {
            settled[i] = slots[i].mFixed;
        }
        bool changed = true;
        while (changed)
        {
            changed = false;
            F32 preference_total = 0.f;
            S32 space = flexible_space;
            for (size_t i = 0; i < slots.size(); ++i)
            {
                if (!slots[i].mFixed && settled[i])
                    space -= slots[i].mSize;
                else if (!settled[i])
                    preference_total += slots[i].mPreference;
            }
            for (size_t i = 0; i < slots.size(); ++i)
            {
                if (settled[i])
                    continue;
                S32 size = preference_total > 0.f ? (S32)(space * slots[i].mPreference / preference_total) : 0;
                if (size < slots[i].mMinimum)
                {
                    slots[i].mSize = slots[i].mMinimum;
                    settled[i] = true;
                    changed = true;
                    break;
                }
                slots[i].mSize = size;
            }
        }
        // The last flexible floater takes what rounding left over
        S32 used = 0;
        S32 last_flexible = -1;
        for (size_t i = 0; i < slots.size(); ++i)
        {
            used += slots[i].mSize;
            if (!slots[i].mFixed)
                last_flexible = (S32)i;
        }
        if (last_flexible >= 0 && used < length)
        {
            slots[last_flexible].mSize += length - used;
        }

        // Place them: from the top at the sides, from the left at the top and bottom
        S32 cursor = horizontal ? area_rect.mLeft : area_rect.mTop;
        for (const Slot& slot : slots)
        {
            LLFloater* floater = slot.mFloater;
            const S32 across = slot.mFixed
                ? (horizontal ? floater->getRect().getHeight() : floater->getRect().getWidth())
                : depths[edge];

            LLRect rect;
            if (horizontal)
            {
                const S32 bottom = edge == EDGE_TOP ? area_rect.mTop - across : area_rect.mBottom;
                rect.setLeftTopAndSize(cursor, bottom + across, slot.mSize, across);
                cursor += slot.mSize;
            }
            else
            {
                const S32 left = edge == EDGE_LEFT ? area_rect.mLeft : area_rect.mRight - across;
                rect.setLeftTopAndSize(left, cursor, across, slot.mSize);
                cursor -= slot.mSize;
            }

            if (rect != floater->getRect() || mForcePlacement)
            {
                floater->setShape(rect, false);
            }
        }
    }

    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        mDepths[e] = depths[e];
    }
    mInsetsDirty = true;
    mArranging = false;

    logStateIfChanged("arranged");
}

bool CVWindowEdgeDock::resizeInProgress() const
{
    // While an area or a divider is being dragged, the world view keeps its size: changing it
    // rebuilds the render targets. It catches up when the mouse is let go.
    LLView* captor = dynamic_cast<LLView*>(gFocusMgr.getMouseCapture());
    if (captor && dynamic_cast<LLResizeBar*>(captor))
    {
        LLFloater* floater = dynamic_cast<LLFloater*>(captor->getParent());
        return floater && floater->isEdgeDocked();
    }
    return false;
}

void CVWindowEdgeDock::applyInsets()
{
    mInsetsDirty = false;

    if (!gFloaterView)
    {
        return;
    }

    // What is left for the world view, in the floater view; the inset views share its parent
    const LLRect frame = getFrame();
    LLRect rects[EDGE_COUNT];
    LLRect world;
    computeAreaRects(frame, mDepths, mOrder, rects, &world);

    for (const LLHandle<LLView>& handle : mInsetViews)
    {
        LLView* view = handle.get();
        if (!view || !view->getParent())
        {
            continue;
        }
        LLRect rect;
        gFloaterView->localRectToOtherView(world, &rect, view->getParent());
        if (rect != view->getRect())
        {
            view->setShape(rect);
        }
    }

    fitFavorites(rects);

    mAppliedInsets[EDGE_LEFT] = world.mLeft - frame.mLeft;
    mAppliedInsets[EDGE_RIGHT] = frame.mRight - world.mRight;
    mAppliedInsets[EDGE_TOP] = frame.mTop - world.mTop;
    mAppliedInsets[EDGE_BOTTOM] = world.mBottom - frame.mBottom;
}

void CVWindowEdgeDock::update()
{
    // The navigation bar's rows can be shown and hidden at any time (Preferences, Hide UI)
    if (measureNavigationBar())
    {
        mLayoutDirty = true;
    }
    if (mLayoutDirty)
    {
        arrange();
    }
    if (mCheckTimer.getElapsedTimeF32() > 2.f)
    {
        mCheckTimer.reset();
        checkAreas();
    }
    if (mInsetsDirty && !resizeInProgress())
    {
        applyInsets();
    }
}

void CVWindowEdgeDock::drawBackgrounds()
{
    LLRect rects[EDGE_COUNT];
    computeAreaRects(getFrame(), mDepths, mOrder, rects);

    static LLUIColor background = LLUIColorTable::instance().getColor("CVWindowEdgeDockBackgroundColor", LLColor4(0.1f, 0.1f, 0.1f, 1.f));
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        if (mDepths[e] > 0)
        {
            gl_rect_2d(rects[e], background.get(), true);
        }
    }
}

//-----------------------------------------------------------------------------
// Dragging
//-----------------------------------------------------------------------------

bool CVWindowEdgeDock::undockForDrag(LLFloater* floater, S32 screen_x, S32 screen_y)
{
    EEdge edge = EDGE_NONE;
    size_t index = 0;
    Entry* entry = findEntry(floater, &edge, &index);
    if (!entry || !gFloaterView)
    {
        return false;
    }

    // Keep the grabbed point of the title bar under the mouse, at the same share of the width
    const LLRect docked = floater->getRect();
    LLRect free_rect = entry->mFreeRect;
    if (free_rect.isEmpty())
    {
        free_rect = docked;
    }

    S32 x = 0;
    S32 y = 0;
    gFloaterView->screenPointToLocal(screen_x, screen_y, &x, &y);
    const F32 share = docked.getWidth() > 0 ? llclamp((F32)(x - docked.mLeft) / (F32)docked.getWidth(), 0.f, 1.f) : 0.5f;
    const S32 below_top = llmax(docked.mTop - y, 0);
    const S32 width = free_rect.getWidth();
    const S32 height = free_rect.getHeight();
    free_rect.setLeftTopAndSize(x - (S32)(share * width), y + below_top, width, height);
    entry->mFreeRect = free_rect;

    removeEntry(edge, index, true);
    saveLayout();
    return true;
}

void CVWindowEdgeDock::updateDrag(LLFloater* floater, S32 screen_x, S32 screen_y)
{
    mDropEdge = EDGE_NONE;
    mDropPosition = -1;

    LLControlGroup* group = settings();
    if (!gFloaterView || !floater || floater->isEdgeDocked()
        || (group && group->controlExists("CVWindowEdgeDockByDragging") && !group->getBOOL("CVWindowEdgeDockByDragging")))
    {
        return;
    }

    if (!mLoaded)
    {
        loadLayout();
    }

    S32 x = 0;
    S32 y = 0;
    gFloaterView->screenPointToLocal(screen_x, screen_y, &x, &y);
    const LLRect frame = getFrame();

    // Over an area already in use: join it, beside the docked floater under the mouse
    LLRect areas[EDGE_COUNT];
    computeAreaRects(frame, mDepths, mOrder, areas);
    EEdge edge = EDGE_NONE;
    for (S32 e = 0; e < EDGE_COUNT && edge == EDGE_NONE; ++e)
    {
        if (mDepths[e] > 0 && areas[e].pointInRect(x, y))
        {
            edge = (EEdge)e;
        }
    }

    // Otherwise the nearest edge, if the mouse is close enough to it
    if (edge == EDGE_NONE)
    {
        const S32 distances[EDGE_COUNT] = { frame.mTop - y, x - frame.mLeft, frame.mRight - x, y - frame.mBottom };
        for (S32 e = 0; e < EDGE_COUNT; ++e)
        {
            if (distances[e] < DROP_ZONE && (edge == EDGE_NONE || distances[e] < distances[edge]))
            {
                edge = (EEdge)e;
            }
        }
    }
    if (edge == EDGE_NONE || !canDock(floater, edge))
    {
        return;
    }

    const std::vector<Entry>& entries = mAreas[edge].mEntries;
    const bool horizontal = isHorizontal(edge);

    if (mDepths[edge] > 0)
    {
        // The docked floater under the mouse (or the nearest one along the edge): the new one takes
        // the half of it nearer the mouse, before it (above, or to the left) or after it
        S32 target = -1;
        S32 best_distance = S32_MAX;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (!isActive(entries[i]))
                continue;
            const LLRect rect = entries[i].mFloater.get()->getRect();
            const S32 along = horizontal ? x : y;
            const S32 start = horizontal ? rect.mLeft : rect.mBottom;
            const S32 end = horizontal ? rect.mRight : rect.mTop;
            const S32 distance = along < start ? start - along : (along > end ? along - end : 0);
            if (distance < best_distance)
            {
                best_distance = distance;
                target = (S32)i;
            }
        }
        if (target < 0)
        {
            return;
        }

        const LLRect rect = entries[target].mFloater.get()->getRect();
        LLRect half = areas[edge];
        bool before;
        if (horizontal)
        {
            before = x < rect.getCenterX();
            half.mLeft = before ? rect.mLeft : rect.getCenterX();
            half.mRight = before ? rect.getCenterX() : rect.mRight;
        }
        else
        {
            before = y > rect.getCenterY();
            half.mTop = before ? rect.mTop : rect.getCenterY();
            half.mBottom = before ? rect.getCenterY() : rect.mBottom;
        }
        mDropRect = half;
        mDropPosition = before ? target : target + 1;
        mDropEdge = edge;
        return;
    }

    // An empty edge: the whole area it would get
    S32 depths[EDGE_COUNT];
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        depths[e] = mDepths[e];
    }
    const S32 size = horizontal ? floater->getRect().getHeight() : floater->getRect().getWidth();
    depths[edge] = llclamp(size, acrossSize(floater, edge), llmax(acrossSize(floater, edge), maxDepth(edge, frame)));
    // It would be docked to after the edges in use
    std::vector<EEdge> order;
    for (EEdge other : mOrder)
    {
        if (other != edge)
            order.push_back(other);
    }
    order.push_back(edge);
    LLRect rects[EDGE_COUNT];
    computeAreaRects(frame, depths, order, rects);
    mDropRect = rects[edge];
    mDropPosition = (S32)entries.size();
    mDropEdge = edge;
}

void CVWindowEdgeDock::endDrag(LLFloater* floater)
{
    const EEdge edge = mDropEdge;
    const S32 position = mDropPosition;
    mDropEdge = EDGE_NONE;
    mDropPosition = -1;

    if (edge != EDGE_NONE && floater && !floater->isDead())
    {
        dock(floater, edge, position);
    }
}

void CVWindowEdgeDock::drawDropPreview()
{
    // The drag ended some other way (the mouse capture was taken away)
    if (mDropEdge != EDGE_NONE && !dynamic_cast<LLDragHandle*>(gFocusMgr.getMouseCapture()))
    {
        mDropEdge = EDGE_NONE;
    }
    if (mDropEdge == EDGE_NONE)
    {
        return;
    }

    static LLUIColor preview = LLUIColorTable::instance().getColor("CVWindowEdgeDockPreviewColor", LLColor4(0.3f, 0.6f, 1.f, 1.f));
    LLColor4 fill = preview.get();
    fill.mV[VALPHA] *= 0.3f;
    gl_rect_2d(mDropRect, fill, true);
    gl_rect_2d(mDropRect, preview.get(), false);
}

//-----------------------------------------------------------------------------
// Title bar menu
//-----------------------------------------------------------------------------

bool CVWindowEdgeDock::showMenu(LLFloater* floater, LLView* spawning_view, S32 x, S32 y)
{
    if (!floater || !spawning_view || !LLMenuGL::sMenuContainer)
    {
        return false;
    }

    bool offer = floater->isEdgeDocked();
    for (S32 e = 0; e < EDGE_COUNT && !offer; ++e)
    {
        offer = canDock(floater, (EEdge)e);
    }
    if (!offer)
    {
        return false;
    }

    LLContextMenu* menu = mMenuHandle.get();
    if (!menu)
    {
        LLUICtrl::CommitCallbackRegistry::ScopedRegistrar commit_registrar;
        commit_registrar.add("WindowEdgeDock.Dock", boost::bind(&CVWindowEdgeDock::onMenuDock, this, _2));
        commit_registrar.add("WindowEdgeDock.Undock", boost::bind(&CVWindowEdgeDock::onMenuUndock, this));
        commit_registrar.add("WindowEdgeDock.Exclude", boost::bind(&CVWindowEdgeDock::onMenuExclude, this));

        LLUICtrl::EnableCallbackRegistry::ScopedRegistrar enable_registrar;
        enable_registrar.add("WindowEdgeDock.CanDock", boost::bind(&CVWindowEdgeDock::onMenuCanDock, this, _2));
        enable_registrar.add("WindowEdgeDock.IsDocked", boost::bind(&CVWindowEdgeDock::onMenuIsDocked, this));

        menu = LLUICtrlFactory::getInstance()->createFromFile<LLContextMenu>(
            "menu_cv_window_edge_dock.xml", LLMenuGL::sMenuContainer, LLMenuHolderGL::child_registry_t::instance());
        if (!menu)
        {
            LL_WARNS() << "Unable to load the window edge dock menu" << LL_ENDL;
            return false;
        }
        mMenuHandle = menu->getHandle();
    }

    mMenuFloater = floater->getHandle();
    menu->show(x, y);
    LLMenuGL::showPopup(spawning_view, menu, x, y);
    return true;
}

void CVWindowEdgeDock::onMenuDock(const LLSD& param)
{
    LLFloater* floater = mMenuFloater.get();
    EEdge edge = edgeFromName(param.asString());
    if (floater && edge != EDGE_NONE && getEdge(floater) != edge)
    {
        dock(floater, edge);
    }
}

void CVWindowEdgeDock::onMenuUndock()
{
    if (LLFloater* floater = mMenuFloater.get())
    {
        undock(floater);
    }
}

void CVWindowEdgeDock::onMenuExclude()
{
    // Adds the window to CVWindowEdgeDockExcluded, by the name it is registered under, and frees it if docked
    LLFloater* floater = mMenuFloater.get();
    LLControlGroup* group = settings();
    if (!floater || floater->getInstanceName().empty() || !group || !group->controlExists("CVWindowEdgeDockExcluded"))
    {
        return;
    }

    const std::string& name = floater->getInstanceName();
    LLSD excluded = group->getLLSD("CVWindowEdgeDockExcluded");
    if (!excluded.isArray())
    {
        excluded = LLSD::emptyArray();
    }
    bool listed = false;
    for (LLSD::array_const_iterator it = excluded.beginArray(); it != excluded.endArray() && !listed; ++it)
    {
        listed = it->asString() == name;
    }
    if (!listed)
    {
        excluded.append(name);
        group->setLLSD("CVWindowEdgeDockExcluded", excluded);
        if (diagnosticsEnabled())
        {
            LL_INFOS("WindowEdgeDock") << "Excluded floater " << name << " (" << floater->getName() << ") from docking" << LL_ENDL;
        }
    }

    if (floater->isEdgeDocked())
    {
        undock(floater);
    }
}

bool CVWindowEdgeDock::onMenuCanDock(const LLSD& param)
{
    LLFloater* floater = mMenuFloater.get();
    EEdge edge = edgeFromName(param.asString());
    return floater && edge != EDGE_NONE && getEdge(floater) != edge && canDock(floater, edge);
}

bool CVWindowEdgeDock::onMenuIsDocked()
{
    LLFloater* floater = mMenuFloater.get();
    return floater && floater->isEdgeDocked();
}

//-----------------------------------------------------------------------------
// Diagnostics
//-----------------------------------------------------------------------------
bool CVWindowEdgeDock::diagnosticsEnabled() const
{
    LLControlGroup* group = settings();
    return group && group->controlExists("CVWindowEdgeDockDiagnostics") && group->getBOOL("CVWindowEdgeDockDiagnostics");
}

std::string CVWindowEdgeDock::describeState() const
{
    std::ostringstream out;
    const LLRect frame = getFrame();
    out << "frame " << frame << " dock_top " << mDockTop << " favorites_bottom " << mFavoritesBottom << " order";
    for (EEdge edge : mOrder)
    {
        out << " " << edgeName(edge);
    }
    LLRect rects[EDGE_COUNT];
    computeAreaRects(frame, mDepths, mOrder, rects);
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        const Area& area = mAreas[e];
        if (area.mEntries.empty() && mDepths[e] <= 0)
        {
            continue;
        }
        out << " | " << EDGE_NAMES[e] << ": depth " << mDepths[e] << " (preferred " << area.mDepth << ") rect " << rects[e];
        for (const Entry& entry : area.mEntries)
        {
            out << " ; " << entry.mName << " length " << entry.mLength;
            LLFloater* floater = entry.mFloater.get();
            if (!floater)
            {
                out << " [not open]";
                continue;
            }
            out << " [" << (isActive(entry) ? "active" : "inactive")
                << (floater->isDead() ? " dead" : "")
                << (floater->isEdgeDocked() ? "" : " not-docked")
                << (floater->getVisible() ? " visible" : " hidden")
                << (floater->isMinimized() ? " minimized" : "")
                << (floater->isInVisibleChain() ? "" : " parent-hidden")
                << (floater->getParent() == gFloaterView ? "" : " hosted-elsewhere")
                << "] rect " << floater->getRect();
        }
    }
    return out.str();
}

void CVWindowEdgeDock::logEvent(const char* event, LLFloater* floater) const
{
    if (floater && diagnosticsEnabled())
    {
        LL_INFOS("WindowEdgeDock") << "Docked floater " << floater->getInstanceName() << " (" << floater->getName() << ") "
                                   << event << LL_ENDL;
    }
}

void CVWindowEdgeDock::logStateIfChanged(const char* reason)
{
    if (!diagnosticsEnabled())
    {
        return;
    }
    std::string state = describeState();
    if (state != mLastLoggedState)
    {
        LL_INFOS("WindowEdgeDock") << "Layout " << reason << ": " << state << LL_ENDL;
        mLastLoggedState = state;
    }
}

void CVWindowEdgeDock::checkAreas()
{
    if (!gFloaterView || resizeInProgress())
    {
        return;
    }

    // An area with space should show at least one of its floaters inside it
    const LLRect frame = getFrame();
    if (frame.getWidth() <= 0 || frame.getHeight() <= 0)
    {
        return;     // the window is minimized
    }
    LLRect rects[EDGE_COUNT];
    computeAreaRects(frame, mDepths, mOrder, rects);
    bool place_again = false;
    for (S32 e = 0; e < EDGE_COUNT; ++e)
    {
        bool empty = false;
        if (mDepths[e] > 0)
        {
            empty = true;
            for (const Entry& entry : mAreas[e].mEntries)
            {
                LLFloater* floater = entry.mFloater.get();
                if (isActive(entry) && floater->isInVisibleChain() && floater->getRect().notEmpty()
                    && floater->getRect().overlaps(rects[e]))
                {
                    empty = false;
                    break;
                }
            }
        }
        if (empty && !mReportedEmpty[e] && diagnosticsEnabled())
        {
            LL_WARNS("WindowEdgeDock") << "The " << EDGE_NAMES[e] << " area takes " << mDepths[e]
                                       << " pixels but shows no floater. " << describeState() << LL_ENDL;
        }
        mReportedEmpty[e] = empty;

        mEmptyChecks[e] = empty ? mEmptyChecks[e] + 1 : 0;
        if (mEmptyChecks[e] == 2)
        {
            // Empty for a while, not just in passing: place its floaters again
            place_again = true;
        }
        else if (mEmptyChecks[e] >= 3)
        {
            // Placing them again didn't bring any back: undock them, so the space goes back to the world
            // view and the floaters to where they were before docking, kept on screen
            LL_WARNS("WindowEdgeDock") << "The " << EDGE_NAMES[e] << " area takes " << mDepths[e]
                                       << " pixels but shows none of its floaters; undocking them. "
                                       << describeState() << LL_ENDL;
            mEmptyChecks[e] = 0;
            std::vector<LLFloater*> floaters;
            for (const Entry& entry : mAreas[e].mEntries)
            {
                if (isActive(entry))
                {
                    floaters.push_back(entry.mFloater.get());
                }
            }
            for (LLFloater* floater : floaters)
            {
                undock(floater);
                gFloaterView->bringToFront(floater, false);
            }
        }
    }

    if (place_again)
    {
        mForcePlacement = true;
        arrange();
        mForcePlacement = false;
    }
}
