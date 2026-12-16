/**
 * @file cvwindowedgedock.h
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

#ifndef CV_WINDOWEDGEDOCK_H
#define CV_WINDOWEDGEDOCK_H

#include "llframetimer.h"
#include "llhandle.h"
#include "llrect.h"
#include "llsd.h"
#include "llsingleton.h"

#include <string>
#include <vector>

class LLContextMenu;
class LLDragHandle;
class LLFloater;
class LLFloaterView;
class LLView;

// Floaters docked to an edge of the viewer window stay ordinary children of
// gFloaterView. This class lays them out in an area along each edge and
// shrinks the "inset views" (the world view placeholder and the toolbar view
// holder) so the world view and the toolbars sit between the areas instead of
// under them.
//
// The edge docked to first runs the full length of the window; the next one
// runs the length that is left, and so on. An edge whose floaters are all
// closed, hidden or minimized gives up its place: when one of them shows
// again, that edge comes after the ones already showing. Several floaters in one area share it: stacked top to bottom
// at the sides, left to right at the top and bottom. Every floater can dock
// unless it is on the exclusion list (CVWindowEdgeDockExcluded) or too big for
// the edge. The layout is saved in CVWindowEdgeDockLayout.
class CVWindowEdgeDock : public LLSingleton<CVWindowEdgeDock>
{
    LLSINGLETON(CVWindowEdgeDock);
    ~CVWindowEdgeDock();

public:
    // How far a docked floater's title bar must be dragged before it comes loose
    static constexpr S32 UNDOCK_SLOP = 12;

    enum EEdge
    {
        EDGE_NONE = -1,
        EDGE_TOP = 0,
        EDGE_LEFT,
        EDGE_RIGHT,
        EDGE_BOTTOM,
        EDGE_COUNT
    };

    static EEdge edgeFromName(const std::string& name);
    static std::string edgeName(EEdge edge);

    // Hook in LLViewerWindow::initBase: the docked areas take their space from the world view and the toolbars
    // (world_view, toolbar_holder: they must share gFloaterView's parent), and start below the navigation bar's
    // location row in main_view, whose favorites row narrows between them
    void setUp(LLView* main_view, LLView* world_view, LLView* toolbar_holder);
    // Hook in idle_startup: a new install opens People and Conversations at its first login
    // (CVWindowEdgeDockOpenAtFirstLogin); the default CVWindowEdgeDockLayout docks them to the left
    static void firstLogin();

    bool canDock(LLFloater* floater, EEdge edge);
    void dock(LLFloater* floater, EEdge edge, S32 position = -1);
    void undock(LLFloater* floater);
    EEdge getEdge(const LLFloater* floater) const;

    // Hooks in Linden Lab's floater code (llfloater.cpp, lldraghandle.cpp, llmultifloater.cpp), one line each.
    // Static, and they reach the dock only for a docked floater (or one being shown), so a floater hidden or
    // closed while the viewer shuts down doesn't bring the dock back.
    static void visibilityChanged(LLFloater* floater, bool visible);
    static void closing(LLFloater* floater, bool app_quitting);
    static void minimizedChanged(LLFloater* floater);
    static void reshaped(LLFloater* floater, const LLRect& old_rect, bool by_user);
    static void attachedElsewhere(LLFloater* floater);
    // Before a docked floater is torn off or added to a multi-floater: back at its free size and place first,
    // so the position or configuration saved next is that one (and its resize bars are back before a
    // multi-floater hides them, or undocking later shows them again inside the tab)
    static void undockIfDocked(LLFloater* floater);
    // Docked and not minimized: the dock places it, not the floater view
    static bool placesFloater(const LLFloater* floater);
    // LLFloaterView::adjustToFitScreen: true if the floater was kept inside the free area (CVKeepFloatersInside)
    static bool fitInside(LLFloaterView* floater_view, LLFloater* floater);
    // LLFloaterView::getSnapRect: leaves out the docked areas (otherwise the toolbar view, which they shrink, does)
    static void leaveOutDockedAreas(LLRect& snap_rect);
    // LLDragHandle::handleHover, the title bar of a docked floater dragged: held until it has moved UNDOCK_SLOP,
    // then loose at its free size under the mouse (the drag start is moved there). True if this handled the move.
    static bool dragFromEdge(LLFloater* floater, S32 screen_x, S32 screen_y, S32& drag_last_x, S32& drag_last_y,
                             S32& mouse_last_x, S32& mouse_last_y);
    // LLDragHandle::handleHover: a floater kept inside the free area stops at its edge while dragged too,
    // instead of sliding under the toolbars and docked areas until it is dropped
    static void stopInsideWhileDragged(LLFloater* floater, LLRect& translated_rect, S32& delta_x, S32& delta_y);
    // LLDragHandle::handleMouseUp: dropped at a window edge, it docks there
    static void dragEnded(LLView* drag_handle_parent);
    // LLDragHandle::handleRightMouseDown on a title bar: the docking menu. False if it wasn't shown.
    static bool titleBarRightClick(LLDragHandle* drag_handle, S32 x, S32 y);

    // Called by the hooks above, and by LLFloaterView
    void onFloaterVisibilityChanged(LLFloater* floater, bool visible);
    void onFloaterMinimized(LLFloater* floater);
    void onFloaterClosed(LLFloater* floater, bool app_quitting);
    void onFloaterAttachedElsewhere(LLFloater* floater);   // hosted in a multi-floater, or attached to a button
    void onFloaterReshapedByUser(LLFloater* floater, const LLRect& old_rect);
    void onFloaterViewReshaped() { mLayoutDirty = true; }
    void drawBackgrounds();
    void drawDropPreview();

    // Dragging a floater's title bar. Screen coordinates.
    // undockForDrag returns true if the floater was docked and is now free under the mouse.
    bool undockForDrag(LLFloater* floater, S32 screen_x, S32 screen_y);
    void updateDrag(LLFloater* floater, S32 screen_x, S32 screen_y);
    void endDrag(LLFloater* floater);

    // The title bar's right-click menu. x and y are local to spawning_view. False if it has nothing to offer.
    bool showMenu(LLFloater* floater, LLView* spawning_view, S32 x, S32 y);

    // Once a frame, before the world view rect is read
    void update();

    // Whether a free floater is kept entirely inside the space the docked areas and
    // toolbars leave (CVKeepFloatersInside, unless on CVKeepFloatersInsideExcluded)
    bool keepsInside(LLFloater* floater) const;

    // The space the docked areas take from each side of the floater view
    S32 getInset(EEdge edge) const { return mAppliedInsets[edge]; }

private:
    // The views that leave the docked areas out
    void addInsetView(LLView* view);
    // The navigation bar along the top of the window: docked areas start below its location row, which keeps the
    // full width, and its favorites row narrows to the space between the side areas (an area docked to the top
    // sits below it). Any of them may be null; rows that are hidden take no space.
    void setNavigationBar(LLView* location_row, LLView* favorites_row, LLView* favorites);

    struct Entry
    {
        std::string         mName;
        LLSD                mKey;
        F32                 mLength = 0.f;  // along the edge, in pixels; a preference, scaled to fit
        LLRect              mFreeRect;      // where it was before docking
        LLHandle<LLFloater> mFloater;
    };

    struct Area
    {
        std::vector<Entry>  mEntries;       // in order: top to bottom at the sides, left to right at the top and bottom
        S32                 mDepth = 0;     // across the edge: the preferred width (sides) or height (top, bottom)
    };

    void loadLayout();
    void saveLayout();

    Entry* findEntry(const LLFloater* floater, EEdge* edge_out = nullptr, size_t* index_out = nullptr);
    Entry* findSavedEntry(LLFloater* floater, EEdge* edge_out);
    void removeEntry(EEdge edge, size_t index, bool restore_free_rect);

    bool isActive(const Entry& entry) const;
    static bool isHorizontal(EEdge edge) { return edge == EDGE_TOP || edge == EDGE_BOTTOM; }

    LLRect getFrame() const;
    S32 acrossSize(LLFloater* floater, EEdge edge) const;     // the floater's minimum across the edge
    S32 alongMinimum(LLFloater* floater, EEdge edge) const;
    S32 maxDepth(EEdge edge, const LLRect& frame) const;

    void arrange();
    // world_out, if given: what is left for the world view (under the navigation bar, as ever, without a top area)
    void computeAreaRects(const LLRect& frame, const S32 depths[EDGE_COUNT], const std::vector<EEdge>& order,
                          LLRect rects[EDGE_COUNT], LLRect* world_out = nullptr) const;
    bool measureNavigationBar(); // true if the rows moved or were shown or hidden
    void fitFavorites(const LLRect rects[EDGE_COUNT]);
    void updateOrder();
    void applyInsets();
    bool resizeInProgress() const;
    void setDockedState(LLFloater* floater, bool docked);
    // Docked, only the inner edge (the area's depth) and the edges between floaters resize
    void setResizeControls(LLFloater* floater, bool docked, EEdge edge);
    void restoreFloater(LLFloater* floater, const LLRect& free_rect);

    // An area that takes space without showing any of its floaters: its floaters are placed again, and if
    // that doesn't bring one back, undocked, so they can be reached. Diagnostics (CVWindowEdgeDockDiagnostics):
    // the layout is logged whenever it changes, and such an area is reported once
    bool diagnosticsEnabled() const;
    std::string describeState() const;
    void logEvent(const char* event, LLFloater* floater) const;
    void logStateIfChanged(const char* reason);
    void checkAreas();

    void onMenuDock(const LLSD& param);
    void onMenuUndock();
    void onMenuExclude();
    bool onMenuCanDock(const LLSD& param);
    bool onMenuIsDocked();

    // Whether an area shows a floater. PENDING: it did when the layout was saved, and keeps its place
    // in the order until it shows one again. NOT_USED: it goes last when it next shows one.
    enum EUse { USE_PENDING, USE_SHOWING, USE_NOT_USED };
    void updateUse(const S32 depths[EDGE_COUNT]);

    Area                    mAreas[EDGE_COUNT];
    std::vector<EEdge>      mOrder;     // edges with docked floaters, in the order they were first docked to
    EUse                    mUse[EDGE_COUNT];
    S32                     mDepths[EDGE_COUNT];        // the depths in use after the last arrange
    S32                     mAppliedInsets[EDGE_COUNT]; // what the inset views leave out now
    std::vector<LLHandle<LLView> > mInsetViews;
    LLHandle<LLView>        mLocationRow;
    LLHandle<LLView>        mFavoritesRow;
    LLHandle<LLView>        mFavorites;
    S32                     mFavoritesMarginLeft = 0;   // its own margins in its row, without docked areas
    S32                     mFavoritesMarginRight = 0;
    S32                     mDockTop = S32_MAX;         // floater view coordinates: below the location row
    S32                     mFavoritesBottom = S32_MAX; // and the bottom of the favorites row, where a top area starts

    bool                    mLoaded = false;
    bool                    mArranging = false;
    bool                    mLayoutDirty = false;
    bool                    mInsetsDirty = false;

    EEdge                   mDropEdge = EDGE_NONE;      // where a dragged floater would dock
    S32                     mDropPosition = -1;
    LLRect                  mDropRect;                  // in floater view coordinates

    std::string             mLastLoggedState;
    LLFrameTimer            mCheckTimer;
    bool                    mReportedEmpty[EDGE_COUNT] = { false, false, false, false };
    S32                     mEmptyChecks[EDGE_COUNT] = { 0, 0, 0, 0 };  // checks in a row that found the area empty
    bool                    mForcePlacement = false;    // the next arrange sets every docked floater's shape

    struct ResizeControls
    {
        LLHandle<LLFloater> mFloater;
        bool mBarVisible[4] = {};       // as they were shown before docking
        bool mHandleVisible[4] = {};
    };
    std::vector<ResizeControls> mResizeControls;    // floaters docked now (dead ones are dropped at the next dock)

    LLHandle<LLContextMenu> mMenuHandle;
    LLHandle<LLFloater>     mMenuFloater;
};

#endif // CV_WINDOWEDGEDOCK_H
