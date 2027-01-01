/*
 * ImgWindow.h
 *
 * Integration for dear imgui into X-Plane.
 *
 * Copyright (C) 2018,2020 Christopher Collins
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
*/

#ifndef IMGWINDOW_H
#define IMGWINDOW_H

// Version format: MmmPP (Major, 2-digit Minor, 2-digit Patch)
// e.g., v2.0.0 becomes 20000. v1.12.3 becomes 11203.
#define IMGWINDOW_VERSION       "2.8.0"
#define IMGWINDOW_VERSION_NUM   20800
#define IMGWINDOW_VR_RECENTER_DEFINED 1

#include "SystemGL.h"

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include <climits>
#include <cstdint>
#include <functional>
#include <string>
#include <memory>
#include <vector>
#include <algorithm>
#include <utility>

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>
#include <imgui.h>
#include <queue>

#include "ImgFontAtlas.h"

/** ImgWindow is a Window for creating dear imgui widgets within.
 *
 * There's a few traps to be aware of when using dear imgui with X-Plane:
 *
 * 1) The Dear ImGUI coordinate scheme is inverted in the Y axis vs the X-Plane 
 *    (and OpenGL default) scheme. You must be careful if you're trying to 
 *    directly manipulate positioning of widgets rather than letting imgui 
 *    self-layout.  There are (private) functions in ImgWindow to do the 
 *    coordinate mapping.
 *
 * 2) The Dear ImGUI rendering space is only as big as the window - this means
 *    popup elements cannot be larger than the parent window.  This was
 *    unavoidable on XP11 because of how popup windows work and the possibility
 *    for negative coordinates (which imgui doesn't like).
 *
 * 3) There is no way to detect if the window is hidden without a per-frame
 *    processing loop or similar.
 *
 * @note It should be possible to map globally on XP9 & XP10 letting you run
 *     popups as large as you need, or to use the ImGUI native titlebars instead
 *     of the XP10 ones - source for this may be provided later, but could also
 *     be trivially adapted from this one by adjusting the way the space is
 *     translated and mapped in the DrawWindowCB and constructor.
 */
/** WindowSanitizeMode controls how off-screen or out-of-bounds window coordinates
 * are handled when restoring saved geometry from disk.
 */
enum class WindowSanitizeMode {
    None,              // O.G. style: Do not touch coordinates, leave exactly as passed
    KeepVisibleMargin, // "Poor-Man's Docking": If partially off-screen, keep at least N boxels visible; if 100% lost, snap to center
    SnapToCenter       // Strict: If lost or off-screen, forcibly re-center on the primary monitor
};

/** Axis-aligned interactive hit rectangle in local ImGui top-left coordinates
 *  for selective click-through on immovable xplm_WindowLayerFlightOverlay windows.
 *  Coordinates are relative to the window's top-left corner (+X right, +Y down). */
struct OverlayHitRect {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

/** Padding (in boxels) for Phase-2 Transient Transparent Canvas Expansion.
 *  Temporarily enlarges an in-sim 2D XPLM window around its pixel-stationary
 *  resting rect so popups, dropdown menus, and rich tooltips can overflow past
 *  compact widgets / 1-line strips without clipping or mutating saved baselines. */
struct TransientCanvasPadding {
    int left   = 0;
    int top    = 0;
    int right  = 0;
    int bottom = 0;

    bool IsEmpty() const { return left <= 0 && top <= 0 && right <= 0 && bottom <= 0; }
    bool operator==(const TransientCanvasPadding& o) const {
        return left == o.left && top == o.top && right == o.right && bottom == o.bottom;
    }
    bool operator!=(const TransientCanvasPadding& o) const { return !(*this == o); }
};

/** Monitor-Edge Docking lifecycle state (orthogonal to WindowChromeTier; 2D in-sim only). */
enum class WindowDockState {
    Floating     = 0, // Normal free-moving 2D in-sim window
    Docked       = 1, // Collapsed to edge tab pill or invisible 4-6px auto-hide sensor strip
    PeekExpanded = 2  // Temporarily bloomed flush from docked edge; collapses back to Docked
};

/** Monitor outer bezel edge for Monitor-Edge Docking. */
enum class DockEdge {
    None   = 0,
    Left   = 1,
    Right  = 2,
    Top    = 3,
    Bottom = 4
};

/** Docked visibility mode while in WindowDockState::Docked. */
enum class DockVisibility {
    AlwaysShowTab      = 0, // Compact 24-32px edge-hugged tab pill
    AutoHideUntilHover = 1  // Transparent 4-6px edge sensor strip (0 GPU draws while idle)
};

/** Expand interaction mode for a docked window. */
enum class DockExpandMode {
    ClickToRestoreFloating = 0, // Clicking docked tab restores floating pre_dock_geom
    EdgeDrawerClickToggle  = 1, // Clicking blooms flush from edge until explicitly collapsed
    EdgeDrawerHoverPeek    = 2  // Hovering tab/strip blooms flush; unhover collapses after grace delay
};

/** Global boxel bounds of a single X-Plane monitor (+Y up: top > bottom). */
struct MonitorBounds {
    int  index  = 0;
    int  left   = 0;
    int  top    = 0;
    int  right  = 0;
    int  bottom = 0;
    bool isMain = false;

    int Width()  const { return right - left; }
    int Height() const { return top - bottom; }
};

/** Per-window Monitor-Edge Docking configuration (opt-in via dockable = true). */
struct DockConfig {
    bool           dockable                 = false;
    DockVisibility visibility               = DockVisibility::AlwaysShowTab;
    DockExpandMode expand_mode              = DockExpandMode::EdgeDrawerHoverPeek;
    int            tab_thickness            = 28;    // Perpendicular thickness in boxels (AlwaysShowTab)
    int            tab_length               = 96;    // Along-edge length in boxels (AlwaysShowTab)
    int            sensor_thickness         = 6;     // Transparent strip thickness in boxels (AutoHideUntilHover)
    int            drag_snap_margin         = 8;     // Outer-bezel snap proximity in boxels
    float          drag_dwell_sec           = 0.40f; // Pause dwell time before arming drag-dock preview
    float          hover_collapse_delay_sec = 0.25f; // Unhover grace period before collapsing PeekExpanded
};

/** WindowAnchor defines a normalized pivot point inside a window's bounding box
 *  kept stationary during programmatic resizes and zoom scaling.
 *  x: 0.0 = Left edge, 0.5 = Horizontal center, 1.0 = Right edge.
 *  y: 0.0 = Top edge,  0.5 = Vertical center,   1.0 = Bottom edge.
 *  Defaults to TopLeft (0.0, 0.0) for 100% backward compatibility.
 */
struct WindowAnchor {
    float x = 0.0f;
    float y = 0.0f;

    static constexpr WindowAnchor TopLeft()      { return { 0.0f, 0.0f }; }
    static constexpr WindowAnchor TopCenter()    { return { 0.5f, 0.0f }; }
    static constexpr WindowAnchor TopRight()     { return { 1.0f, 0.0f }; }
    static constexpr WindowAnchor CenterLeft()   { return { 0.0f, 0.5f }; }
    static constexpr WindowAnchor Center()       { return { 0.5f, 0.5f }; }
    static constexpr WindowAnchor CenterRight()  { return { 1.0f, 0.5f }; }
    static constexpr WindowAnchor BottomLeft()   { return { 0.0f, 1.0f }; }
    static constexpr WindowAnchor BottomCenter() { return { 0.5f, 1.0f }; }
    static constexpr WindowAnchor BottomRight()  { return { 1.0f, 1.0f }; }

    constexpr bool operator==(const WindowAnchor& o) const {
        return (x - o.x) > -0.0001f && (x - o.x) < 0.0001f &&
               (y - o.y) > -0.0001f && (y - o.y) < 0.0001f;
    }
    constexpr bool operator!=(const WindowAnchor& o) const {
        return !(*this == o);
    }
};

/** WindowGeometry is a lightweight parameter object for window bounds.
 * It eliminates inverted-Y boxel math and provides safe coordinate sanitization.
 */
struct WindowGeometry {
    int left   = 0;
    int top    = 0;
    int right  = 0;
    int bottom = 0;

    int Width()  const { return right - left; }
    int Height() const { return top - bottom; }

    // 1. Default (empty)
    WindowGeometry() = default;

    // 2. Direct boxels (left, top, right, bottom)
    WindowGeometry(int l, int t, int r, int b)
        : left(l), top(t), right(r), bottom(b) {}

    // 3. Top-left origin (x, y) + (width, height)
    static WindowGeometry FromTopLeft(int x, int y, int width, int height) {
        return WindowGeometry(x, y, x + width, y - height);
    }

    // 3b. Top-left offset (offsetX, offsetY) relative to the Main Monitor's usable top-left corner
    static WindowGeometry FromMainMonitorTopLeft(
        int offsetX, int offsetY, int width, int height,
        XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle);

    // 4. Auto-centered on main monitor
    static WindowGeometry Centered(int width, int height, XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle);

    // 5. Smart Auditing & Sanitization
    static WindowGeometry Sanitize(
        int l, int t, int r, int b,
        int defaultW = 640, int defaultH = 480,
        int minVisibleMargin = 40,
        WindowSanitizeMode mode = WindowSanitizeMode::KeepVisibleMargin,
        XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle);
};

/** Resolved outer-edge dock candidate returned by FindNearestOuterDockEdge(). */
struct DockTarget {
    DockEdge       edge         = DockEdge::None;
    int            monitorIndex = -1;
    float          edgeFraction = 0.5f; // [0.0..1.0] along edge (0.0 = top/left, 1.0 = bottom/right)
    WindowGeometry previewRect{};
    bool           valid        = false;
};

/** Serializable Monitor-Edge Docking snapshot (part of WindowPersistenceState). */
struct WindowDockPersistence {
    WindowDockState state        = WindowDockState::Floating; // PeekExpanded serializes as Docked
    DockEdge        edge         = DockEdge::None;
    int             monitorIndex = -1;
    float           edgeFraction = 0.5f;
    DockVisibility  visibility   = DockVisibility::AlwaysShowTab;
    DockExpandMode  expandMode   = DockExpandMode::EdgeDrawerHoverPeek;
};

/** Canonical Layer-1 window persistence snapshot (geometry, 1.0x baseline, anchor,
 *  zoom scale, VR dimensions, and edge-docking state). Always stores resting floating
 *  2D geometry rather than transient canvas or collapsed dock-tab bounds. */
struct WindowPersistenceState {
    int                   version         = 1;
    WindowGeometry        geom{};
    bool                  hasGeom         = false;
    int                   vrWidth         = 0;
    int                   vrHeight        = 0;
    int                   logicalContentW = 0;
    int                   logicalContentH = 0;
    WindowAnchor          anchor             = WindowAnchor::TopLeft();
    float                 zoomScale          = 1.0f;
    WindowDockPersistence dock{};
    bool                  vrFollowOnTeleport = false;
};

class
ImgWindow {
public:
    /** sFontAtlas is the global shared font-atlas.
     *
     * If you want to share fonts between windows, this needs to be set before
     * any dialogs are actually instantiated.  It will be automatically handed
     * over to the contexts as they're created.
     */
    static std::shared_ptr<ImgFontAtlas> sFontAtlas;

    /** Tracks the window currently executing buildInterface() so that global
     * ImGui:: extensions (like Tooltips or Markdown) can fetch plugin-specific
     * window metadata (like scale multipliers or focus state) natively without
     * polluting their API signatures.
     */
    static ImgWindow* s_CurrentBuildingWindow;
    static ImgWindow* GetCurrentBuildingWindow() { return s_CurrentBuildingWindow; }

    /** Default safety inset in boxels from the top of the X-Plane main screen to keep
     *  the window clear of the X-Plane system menu bar trigger zone. */
    static constexpr int kDefaultTopMenuBarMargin = 30;

    /** Estimated height in boxels of X-Plane's native round-rectangle window title bar
     *  which is rendered ABOVE the window's top content coordinate. */
    static constexpr int kDefaultSystemTitleBarHeight = 25;

    /** Gets the active base top menu bar margin in boxels (default: 30) */
    static int GetTopMenuBarMargin() { return sTopMenuBarMargin; }

    /** Sets the base top menu bar margin in boxels */
    static void SetTopMenuBarMargin(int margin) { sTopMenuBarMargin = margin; }

    /** Gets the estimated native system title bar height in boxels (default: 25) */
    static int GetSystemTitleBarHeight() { return sSystemTitleBarHeight; }

    /** Sets the estimated native system title bar height in boxels */
    static void SetSystemTitleBarHeight(int height) { sSystemTitleBarHeight = height; }

    /** Computes the total required top clearance for a given decoration style:
     *  - Standard decorated (xplm_WindowDecorationRoundRectangle): menu margin + title bar (~55 boxels)
     *  - Self-decorated or None: menu margin (~30 boxels)
     */
    static int GetTopMargin(XPLMWindowDecoration decoration) {
        bool hasSysDec = (decoration == xplm_WindowDecorationRoundRectangle);
        return sTopMenuBarMargin + (hasSysDec ? sSystemTitleBarHeight : 0);
    }

    static constexpr float kDefaultBaselineFontSize = 14.0f;

    /** Returns the baseline font size in pixels (e.g. 14.0f for Roboto 14px).
     * Subclasses can override this if their base typography uses a different pixel size. */
    virtual float getBaselineFontSize() const { return kDefaultBaselineFontSize; }

    /** Returns the font adjust scale factor for this window (e.g. _fontAdjust).
     * Defaults to 1.0f. Subclasses can override this to report their text zoom multiplier. */
    virtual float getFontAdjust() const { return 1.0f; }

    /** Returns the custom layout scale factor for this window.
     * Computes the scale from explicit overrides, getFontAdjust(), or the active
     * ImGui font size relative to getBaselineFontSize(). Non-virtual so the formula
     * remains canonical and protected across all derived window classes.
     */
    float GetExtensionScaleFactor() const {
        if (mCustomExtensionScale > 0.0f) return mCustomExtensionScale;
        float adj = getFontAdjust();
        if (adj != 1.0f) return adj;
        float base = getBaselineFontSize();
        if (base <= 0.0f) base = kDefaultBaselineFontSize;
        float fontSize = ImGui::GetCurrentContext() ? ImGui::GetFontSize() : base;
        return (fontSize > 0.0f) ? (fontSize / base) : 1.0f;
    }
    void SetExtensionScaleFactor(float factor) { mCustomExtensionScale = factor; }

    /** sBlankoutUntilCycle is a global XPLM cycle number until which all
     * windows will skip rendering.  This is useful for plugins that want to
     * temporarily blank out all ImGui windows for a cycle or two, e.g., to
     * avoid flicker during a plugin reload.
     */
    static int sBlankoutUntilCycle;

    virtual ~ImgWindow();
    
    /** Gets the current window geometry */
    void GetWindowGeometry (int& left, int& top, int& right, int& bottom) const
    { XPLMGetWindowGeometry(mWindowID, &left, &top, &right, &bottom); }
    
    /** Sets the current window geometry (also refreshes cached mLeft/mTop/mRight/mBottom
     *  so immediate hit-tests between SetWindowGeometry() and the next DrawWindowCB never
     *  see stale bounds after ShrinkWrapToMeasured() expands a window). */
    void SetWindowGeometry (int left, int top, int right, int bottom)
    {
        XPLMSetWindowGeometry(mWindowID, left, top, right, bottom);
        if (left < right && top > bottom) {
            mLeft   = left;
            mTop    = top;
            mRight  = right;
            mBottom = bottom;
        }
    }

    /** Gets the current window geometry of a popped out window */
    void GetWindowGeometryOS (int& left, int& top, int& right, int& bottom) const
    { XPLMGetWindowGeometryOS(mWindowID, &left, &top, &right, &bottom); }
    
    /** Sets the current window geometry of a popped out window */
    void SetWindowGeometryOS (int left, int top, int right, int bottom)
    { XPLMSetWindowGeometryOS(mWindowID, left, top, right, bottom); }

    /** Gets the current window size of window in VR */
    void GetWindowGeometryVR (int& width, int& height) const
    { XPLMGetWindowGeometryVR(mWindowID, &width, &height); }
    
    /** Sets the current window size of window in VR.
     *  Safe to call during buildInterface()/DrawWindowCB: automatically coalesces
     *  and defers XPLMSetWindowGeometryVR() onto the next flight loop tick so
     *  X-Plane's VR / Panel Graphics backing texture is never resized mid-draw. */
    void SetWindowGeometryVR (int width, int height);
    
    /** Gets the current valid geometry (free, OS, or VR
        If VR, then left=bottom=0 and right=width and top=height */
    void GetCurrentWindowGeometry (int& left, int& top, int& right, int& bottom) const;
    
    /** Set resize limits. If set this way then the window object knows.
     *  For 2D in-sim floating windows, minW/minH are automatically capped to the active
     *  monitor's usable work area (minus menu-bar margin) so dynamic high-zoom floors
     *  never override screen-fit morphing or push the window off-screen. */
    void SetWindowResizingLimits (int minW, int minH, int maxW, int maxH);

    /** Gets the current resize limits tracked by ImgWindow. */
    void GetWindowResizingLimits (int& minW, int& minH, int& maxW, int& maxH) const {
        minW = minWidth; minH = minHeight; maxW = maxWidth; maxH = maxHeight;
    }

#define IMGWINDOW_BASELINE_MIN_CONTENT_SIZE_DEFINED 1
    /** Sets an optional 1.0x minimum content footprint (excluding unscaled chrome)
     *  plus optional max limits. Whenever zoom or unscaled chrome changes -- including
     *  ScaleWindowGeometry(), ResizeToScale(), SetUnscaledChrome(), ImportWindowState(),
     *  and ImgWindowChrome Ctrl/Cmd+Wheel steps -- ImgWindow automatically updates
     *  XPLM resizing limits BEFORE applying geometry changes (and caps the effective
     *  2D floor to the active monitor's usable work area).
     *  Pass (0, 0) or call ClearBaselineMinContentSize() to disable automatic scaling. */
    void SetBaselineMinContentSize (int min_content_w, int min_content_h,
                                    int max_w = INT_MAX, int max_h = INT_MAX);

    /** Disables automatic zoom-scaled resizing limits set via SetBaselineMinContentSize(). */
    void ClearBaselineMinContentSize ();

    /** Returns true when automatic zoom-scaled minimum content limits are active. */
    bool HasBaselineMinContentSize () const {
        return (mBaselineMinContentW > 0 || mBaselineMinContentH > 0);
    }

    /** Gets the configured 1.0x baseline minimum content dimensions (0 = unset). */
    void GetBaselineMinContentSize (int& min_content_w, int& min_content_h) const {
        min_content_w = mBaselineMinContentW;
        min_content_h = mBaselineMinContentH;
    }

    /** Returns true if this window's decoration supports user border resizing
     *  (either SelfDecoratedResizable or native RoundRectangle). */
    bool IsResizableDecoration () const {
        return bHandleWndResize || HasSystemDecoration();
    }

    /** Sets the resting anchor pivot kept stationary by ResizeAnchored(),
     *  ScaleWindowGeometry(), ResizeToScale(), and FitToBaselineOrUndo().
     *  Values are clamped to [0.0f, 1.0f]. Defaults to WindowAnchor::TopLeft(). */
    void SetWindowAnchor (WindowAnchor anchor);

    /** Returns the window's resting anchor pivot. */
    WindowAnchor GetWindowAnchor () const { return mWindowAnchor; }

    /** Sets the 1.0x baseline reference window dimensions (including chrome).
     *  Also updates the authoritative 1.0x content baseline (subtracting active
     *  unscaled chrome), resets the logical content baseline to match, and clears
     *  any active Fit undo snapshot. */
    void SetBaselineWindowSize (int width, int height);

    /** Gets the 1.0x baseline reference window dimensions (including chrome). */
    void GetBaselineWindowSize (int& width, int& height) const { width = mBaselineWidth; height = mBaselineHeight; }

    /** Sets the authoritative 1.0x content baseline explicitly (excluding fixed chrome),
     *  resets the logical content baseline to match, and clears any Fit undo snapshot. */
    void SetBaselineContentSize (int content_width, int content_height);

    /** Gets the authoritative 1.0x content baseline (target for [Fit]). */
    void GetOriginalContentSize (int& width, int& height) const { width = mOriginalContentW; height = mOriginalContentH; }

    /** Gets the user's current logical 1.0x content baseline (updated only by manual
     *  border drag-resizes; never overwritten by clamped programmatic zoom or chrome changes). */
    void GetLogicalContentSize (int& width, int& height) const { width = mLogicalContentW; height = mLogicalContentH; }

    /** Sets/gets the window's tracked content zoom scale (default 1.0f).
     *  Updated automatically by ScaleWindowGeometry() / ResizeToScale() and used by
     *  manual-resize detection, [Fit], and Pop-Out -> Pop-In zoom continuity. */
    void  SetCurrentZoomScale (float scale);
    float GetCurrentZoomScale () const { return mCurrentZoomScale; }

    /** Returns true when continuous zoom stepping (wheel/thumbstick notches or held +/-)
     *  should debounce geometry resizes until the gesture pauses: true in VR (where XPLM
     *  always center-resizes around (0.5, 0.5)) or when mWindowAnchor != controlsCorner. */
    bool ShouldDebounceZoomResize (WindowAnchor controlsCorner = WindowAnchor::TopLeft()) const;

    /** Sets invariant, unscaled chrome dimensions (e.g. fixed headers, footers, or sidebars)
     *  that should not be multiplied by font scale ratio during proportional window resizing.
     *  Once the window has rendered or locked its content baseline, changing chrome height
     *  (e.g. collapsing/expanding a toolbar row) never mutates mOriginalContentW/H or
     *  mLogicalContentW/H. */
    void SetUnscaledChrome (int fixed_width, int fixed_height);

    /** Gets invariant, unscaled chrome dimensions */
    void GetUnscaledChrome (int& fixed_width, int& fixed_height) const {
        fixed_width  = mChromeWidth;
        fixed_height = mChromeHeight;
    }
    int  GetUnscaledChromeWidth () const  { return mChromeWidth; }
    int  GetUnscaledChromeHeight () const { return mChromeHeight; }

    /** Pure math converter: scales (cur_w, cur_h) proportionally from from_scale to to_scale,
     *  optionally accounting for invariant unscaled chrome dimensions. */
    static void ConvertSizeForScale (int cur_w, int cur_h, float from_scale, float to_scale, int& out_w, int& out_h,
                                     int chrome_w = 0, int chrome_h = 0);

    /** Core anchor-preserving programmatic resize primitive across In-Sim 2D, Popped-Out OS
     *  (handling macOS Y-up vs. Windows/Linux Y-down), and VR.
     *  Updates last-applied tracking and arms the 2-frame OS settle guard without overwriting
     *  mOriginalContentW/H or mLogicalContentW/H (safe for auto-shrink-wrapping windows).
     *  @param anchorOverride Optional temporary pivot override for this call only. */
    bool ResizeAnchored (int new_w, int new_h,
                         bool avoidMenuBarConflict = true,
                         const WindowAnchor* anchorOverride = nullptr);

    /** Proportionally scales window dimensions from from_scale to to_scale around the active
     *  anchor (or anchorOverride) using the two-baseline model (eliminating cumulative rounding
     *  and edge-clamp drift). Resizable windows clamp each axis independently against its own
     *  monitor/max ceiling so hitting vertical height still allows width to expand cleanly (and
     *  vice versa); non-resizable/fixed-size windows retain uniform proportional clamping.
     *  Mode-aware: handles in-sim 2D, OS popped-out, and VR windows seamlessly. */
    bool ScaleWindowGeometry (float from_scale, float to_scale,
                              bool avoidMenuBarConflict = true,
                              const WindowAnchor* anchorOverride = nullptr);

    /** Resizes window proportionally to target_scale based on the logical 1.0x baseline
     *  (scaled relative to baseline_scale if != 1.0f) around the active anchor (or anchorOverride).
     *  Resizable windows clamp each axis independently against its own monitor/max ceiling;
     *  non-resizable/fixed-size windows retain uniform proportional clamping. */
    bool ResizeToScale (float target_scale, float baseline_scale = 1.0f,
                        bool avoidMenuBarConflict = true,
                        const WindowAnchor* anchorOverride = nullptr);

    /** Returns true if FitToBaselineOrUndo() can snap back to the authoritative 1.0x
     *  content baseline or restore its 1-click Undo snapshot. */
    bool CanFitToBaseline () const;

    /** Returns true if a 1-click pre-Fit Undo snapshot is currently available. */
    bool HasFitUndo () const { return mHasFitUndo; }

    /** Clears any stored 1-click pre-Fit Undo snapshot. */
    void ClearFitUndo () { mHasFitUndo = false; }

    /** First call saves a 1-slot pre-Fit snapshot and snaps mLogicalContentW/H back to
     *  mOriginalContentW/H (resizing to mOriginalContent * currentZoom around the anchor).
     *  Second call restores the exact saved rect and logical baseline.
     *  Automatically cleared on manual drag-resize, zoom change, or In-Sim/Pop-Out/VR switch. */
    bool FitToBaselineOrUndo (bool avoidMenuBarConflict = true,
                              const WindowAnchor* anchorOverride = nullptr);

    /** Queries the bounding rectangle of the monitor containing this window.
     *  In-Sim 2D: global boxel coordinates (+Y up, outT > outB).
     *  Popped-Out OS: OS pixel coordinates (macOS +Y up, Win/Linux +Y down).
     *  VR: returns false (no 2D monitor). */
    bool GetMonitorBoundsForWindow (int& outL, int& outT, int& outR, int& outB) const;

    /** Returns where the requested window anchor point currently sits in [0.0..1.0]
     *  across its active monitor (0.0 = left/top, 1.0 = right/bottom), handling
     *  negative global boxel coordinates cleanly on multi-monitor setups. */
    bool GetAnchorMonitorFraction (WindowAnchor anchor, float& outFracX, float& outFracY) const;

    /** Clamps window geometry (l, t, r, b) to stay completely within legal screen boundaries,
     *  honoring top menu bar safety margins and min/max limits without mutating aspect ratio.
     *  If top_margin is < 0, defaults to GetTopMargin(xplm_WindowDecorationRoundRectangle). */
    static void ClampGeometryToScreen(int& in_out_l, int& in_out_t, int& in_out_r, int& in_out_b,
                                      int min_w = 0, int min_h = 0, int max_w = 0, int max_h = 0,
                                      int top_margin = -1);

    /** SetVisible() makes the window visible after making the onShow() call.
     * It is also at this time that the window will be relocated onto the VR
     * display if the VR headset is in use.
     *
     * @param inIsVisible true to be displayed, false if the window is to be
     * hidden.
     */
    virtual void SetVisible(bool inIsVisible);

    /** GetVisible() returns the current window visibility.
     * @return true if the window is visible, false otherwise.
    */
    bool GetVisible() const;
    
    /** Enables/disables ImGui handling of all mouse cursors inside window. */
    inline void SetImgCursorHandling (bool inIsEnabled)
    { bUseImgCursors = inIsEnabled; }

    /** Returns whether ImGui handling of mouse cursors is enabled for this window. */
    inline bool GetImgCursorHandling () const
    { return bUseImgCursors; }

    /** Is Window popped out */
    bool IsPoppedOut () const { return XPLMWindowIsPoppedOut(mWindowID) != 0; }

    /** Is Window in VR? */
    bool IsInVR () const { return XPLMWindowIsInVR(mWindowID) != 0; }

    /** Returns true when this window is in VR AND X-Plane's 3D VR Mouse Cursor is active
     *  (sim/graphics/VR/using_3d_mouse == 1). */
    bool IsUsingVrMouse() const;

    /** Returns true when this window is in VR and the user is interacting via VR laser wands
     *  (i.e. IsInVR() && !IsUsingVrMouse()). */
    bool IsUsingVrWand() const;
    
    /** Is Window inside the sim? */
    bool IsInsideSim () const { return !IsPoppedOut() && !IsInVR(); }

    /** Returns true if the simulator itself is running in full-screen mode on any monitor.
     *  In windowed desktop mode, in-sim top menu bar conflicts do not exist. */
    static bool IsSimulatorFullScreen();

    /** Queries the global boxel bounds of X-Plane's Main Monitor (the primary monitor containing
     *  global boxel origin (0, 0) and the simulator menu bar) via XPLMGetAllMonitorBoundsGlobal.
     *  Falls back to XPLMGetScreenBoundsGlobal when running in desktop windowed mode. */
    static void GetMainMonitorBoundsGlobal(int* outLeft, int* outTop, int* outRight, int* outBottom);

    /** Controls whether WindowGeometry::Centered, Sanitize, and ClampGeometryToScreen treat all
     *  monitors as a single combined virtual desktop (true) or target individual monitors with
     *  default placement on the Main Monitor (false, default). */
    static void SetSpanMonitorsForCentering(bool enable) { sSpanMonitorsForCentering = enable; }
    static bool GetSpanMonitorsForCentering() { return sSpanMonitorsForCentering; }

    /** Gets the decoration style specified at creation */
    XPLMWindowDecoration GetWindowDecoration() const { return mDecoration; }

    /** Returns true if window uses system window decorations (e.g. round rectangle) */
    bool HasSystemDecoration() const {
        return mDecoration == xplm_WindowDecorationRoundRectangle;
    }

    /** Returns true if window is self-decorated or undecorated (no system title bar) */
    bool IsSelfDecorated() const {
        return mDecoration == xplm_WindowDecorationSelfDecorated ||
               mDecoration == xplm_WindowDecorationSelfDecoratedResizable ||
               mDecoration == xplm_WindowDecorationNone;
    }

    /** Returns recommended minimum ImGui WindowPadding (x, y) to keep interactive
     *  controls clear of the in-sim SelfDecoratedResizable grab borders (15px
     *  left/right/bottom, 5px top); returns (0, 0) when popped out, in VR, or
     *  not using xplm_WindowDecorationSelfDecoratedResizable. */
    ImVec2 GetSelfResizeSafePadding() const {
        if (IsInsideSim() && mDecoration == xplm_WindowDecorationSelfDecoratedResizable) {
            return ImVec2(17.0f, 10.0f);
        }
        return ImVec2(0.0f, 0.0f);
    }

    /** Calculates the effective top clearance margin for this window instance,
     *  accounting for both the system menu bar trigger zone and any native window title bar.
     *  Returns 0 if the window is popped out, in VR, or if the simulator is running in windowed mode. */
    int GetEffectiveTopMargin() const {
        if (!IsInsideSim() || !IsSimulatorFullScreen())
            return 0;
        return GetTopMargin(mDecoration);
    }
    
    /** Is Window using XPLM v4.4+'s Panel Graphics API instead of OpenGL? */
    bool IsUsingPanelGraphics () const;
    
    /** Set the positioning mode
     * @see https://developer.x-plane.com/sdk/XPLMDisplay/#XPLMWindowPositioningMode */
    void SetWindowPositioningMode (XPLMWindowPositioningMode inPosMode,
                                   int                       inMonitorIdx = -1)
    { XPLMSetWindowPositioningMode (mWindowID, inPosMode, inMonitorIdx); }

    /** Crash-safe deferred version of SetWindowPositioningMode() for calling inside
     *  buildInterface() / DrawWindowCB (e.g. Pop-Out / Pop-In buttons). Executes on the
     *  next BeforeFlightModel flight loop tick via the shared deferred flight loop.
     *  Semantics: last-write-wins per window, no-op if already in the requested mode,
     *  and automatically unregistered in ~ImgWindow() if destroyed before dispatch. */
    void DeferPositioningMode (XPLMWindowPositioningMode inPosMode,
                               int                       inMonitorIdx = -1);

    /** Respawns a visible VR window directly in front of the pilot's current headset
     *  pose by bouncing xplm_WindowPositionFree -> xplm_WindowVR while preserving its
     *  current VR boxel dimensions and saved pre-VR 2D geometry.
     *  No-op when hidden or not in VR. Safe to call inside buildInterface()/DrawWindowCB
     *  (automatically coalesces and defers onto the next flight loop tick). */
    void RecenterInVR ();

    /** Opt-in automatic VR recentering after X-Plane VR teleport hops (cockpit/cabin
     *  teleports via aircraft-local pilots_head_x/y/z and external walkaround teleports
     *  via sim/graphics/VR/teleport_on_ground + aircraft-relative camera coordinates).
     *  Default is false on base ImgWindow (true on ephemeral ImgToastWindow / ImgTickerWindow).
     *  Zero flight-loop overhead when no window opts in. */
    void SetVrFollowOnTeleport (bool enable);
    bool GetVrFollowOnTeleport () const { return mVrFollowOnTeleport; }

    /** Tunes the spatial jump threshold (in meters, default 0.75m, clamped [0.25..10.0])
     *  used by the opt-in VR teleport detector. */
    static void  SetVrTeleportDistanceThreshold (float meters);
    static float GetVrTeleportDistanceThreshold ();

    /** Tunes the post-teleport settle delay (in seconds, default 0.20s, clamped [0.0..2.0])
     *  before opted-in VR windows call RecenterInVR(). */
    static void  SetVrTeleportSettleDelay (float seconds);
    static float GetVrTeleportSettleDelay ();

    /** Bring window to front of Z-order (never takes keyboard focus).
     *  Safe to call during buildInterface()/DrawWindowCB: automatically defers via
     *  DeferSafeAction() onto the next flight loop tick so XPLM's floating-window
     *  Z-order list is never mutated mid-draw. */
    void BringWindowToFront ();

#define IMGWINDOW_HOST_WHEEL_GESTURE_DEFINED 1
    /** Records a host-handled modifier + mouse-wheel gesture (e.g. Ctrl/Cmd+Wheel zoom
     *  or Alt/Option+Wheel Glass opacity) so ImGee TimedTooltip suppresses tooltips
     *  while the initiating modifier key stays held plus a brief post-release settle
     *  window (default 0.45s), without affecting IsWindowMoving(). */
    void NotifyHostWheelGesture (bool trackCtrl, bool trackAlt, double settleSec = 0.45);

    /** Returns true while a recent host modifier+wheel gesture is suppressing tooltips. */
    bool IsHostGestureSuppressingTooltips () const;

#define IMGWINDOW_POST_BUILD_WHEEL_HANDLER_DEFINED 1
    /** Registers a Tier-3 (lowest-priority fallback) mouse-wheel handler to run
     *  at the end of the current buildInterface() pass -- AFTER all Tier-1 scrollbars
     *  and Tier-2 per-widget wheel controls have had first crack at io.MouseWheel.
     *  If called outside buildInterface(), executes synchronously right away. */
    void SetPostBuildWheelHandler (std::function<void()> handler);

    /** Returns true while executing inside this window's buildInterface() pass. */
    bool IsBuildingInterface () const { return s_CurrentBuildingWindow == this; }
    
    /** Is Window in front of Z-order? */
    bool IsWindowInFront () const { return XPLMIsWindowInFront(mWindowID) != 0; }
    
    /** Is the window actively being moved or resized by the user? */
    bool IsWindowMoving() const { return dragWhat.isResize() || (dragWhat.wnd && (mMoveDragThreshold == 0 || mMoveDragActive)); }

    /** Is the window currently being dragged (moved, not border-resized) via in-sim
     *  self-decorated dragging? */
    bool IsBeingDragged() const { return dragWhat.wnd && (mMoveDragThreshold == 0 || mMoveDragActive); }

    /** Returns true if this window allows user move-drags (both drag-area left-drag
     *  and in-sim right-drag-anywhere window movement). */
    bool CanMove() const { return bCanMove; }

    /** Sets the minimum pointer travel (in XPLM boxels) before a left-button press
     *  inside a drag area transitions into an active window move-drag.
     *  Default is 0 (immediate drag). Set to e.g. 5 on click-or-drag surfaces like
     *  ImgToastWindow / ImgTickerWindow so crisp left-clicks (<= 5px) reach ImGui
     *  widgets normally while left-drags (> 5px) move the window with ResizeAll cursor
     *  and cancel the pending click cleanly on release. Right-drag is always immediate
     *  (any nonzero boxel motion starts a move-drag and sets DidRightButtonDrag()). */
    void SetMoveDragThreshold(int px) { mMoveDragThreshold = (px >= 0) ? px : 0; }
    int  GetMoveDragThreshold() const { return mMoveDragThreshold; }

    /** Returns true if the most recent right-button press moved at all (>= 1 boxel),
     *  so right-drag releases are never misinterpreted as right-clicks even if a
     *  cursor callback runs between MouseUp and DrawWindowCB. */
    bool DidRightButtonDrag() const { return mRightDragOccurred; }
    
    /** @brief Define Window drag area, ie. an area in which dragging with the mouse
     * moves the entire window.
     * @details Useful for windows without decoration.
     * For convenience (often you want a strip at the top of the window to be the drag area,
     * much like a little title bar), coordinates originate in the top-left
     * corner of the window and go right/down, ie. vertical axis is contrary
     * to what X-Plane usually uses, but in line with the ImGui system.
     * Right/Bottom can be set much large than window size just to extend the
     * drag area to the window's edges. So 0,0,INT_MAX,INT_MAX will surely
     * make the entire window the drag area.
     * @param left Left begin of drag area, relative to window's origin
     * @param top Ditto, top begin
     * @param right Ditto, right end
     * @param bottom Ditto, bottom end
     */
    void SetWindowDragArea (int left=0, int top=0, int right=INT_MAX, int bottom=INT_MAX);
    
    /** Clear the drag area, ie. stop the drag-the-window functionality */
    void ClearWindowDragArea ();
    
    /** Is a drag area defined? Return its sizes if wanted */
    bool HasWindowDragArea (int* pL = nullptr, int* pT = nullptr,
                            int* pR = nullptr, int* pB = nullptr) const;
    
    /** Is given position inside the defined drag area?
     * @param x Horizontal position in ImGui coordinates (0,0 in top/left corner)
     * @param y Vertical position in ImGui coordinates
     */
    bool IsInsideWindowDragArea (int x, int y) const;

    /** Opt-in selective click-through hit rects for immovable FlightOverlay windows.
     *  When empty (default), immovable xplm_WindowLayerFlightOverlay windows pass
     *  100% of clicks, right-clicks, wheel events, and cursor updates straight
     *  through to the simulator. When non-empty, input inside any rect (or during
     *  an active drag started inside a rect) is routed to ImGui while all other
     *  pixels remain transparent click-through. */
    void SetOverlayInteractiveHitRects(const std::vector<OverlayHitRect>& rects);
    void ClearOverlayInteractiveHitRects();
    bool HasOverlayInteractiveHitRects() const { return !mOverlayHitRects.empty(); }
    bool IsPointInOverlayHitRects(float localX, float localY) const;

    /** Phase-2 Transient Transparent Canvas Expansion (RFC Rev 3.1 Section 3.7).
     *  In-sim 2D only (clean no-op in VR / Pop-Out / FlightOverlay). Expands the
     *  XPLM window rect by up to (padLeft, padTop, padRight, padBottom) boxels
     *  (clamped to screen bounds) while keeping the visible ImGui root window
     *  pixel-stationary at its resting rect, offsetting SetWindowDragArea()
     *  automatically, protecting locked baselines, and collapsing cleanly on
     *  CollapseTransientCanvas(), mode change, drag, hide, or outer-margin click. */
    bool RequestTransientCanvasExpansion(int padLeft, int padTop, int padRight, int padBottom);
    bool RequestTransientCanvasExpansion(const TransientCanvasPadding& pad) {
        return RequestTransientCanvasExpansion(pad.left, pad.top, pad.right, pad.bottom);
    }
    void CollapseTransientCanvas();
    bool IsTransientCanvasExpanded() const { return mCanvasExpanded; }
    TransientCanvasPadding GetTransientCanvasPadding() const {
        return TransientCanvasPadding{ mCanvasPadLeft, mCanvasPadTop, mCanvasPadRight, mCanvasPadBottom };
    }
    /** Returns the un-expanded resting window geometry when transiently expanded,
     *  or the live GetWindowGeometry() otherwise. Safe to use for persistence. */
    void GetRestingWindowGeometry(int& left, int& top, int& right, int& bottom) const;
    /** Local ImGui offset (padLeft, padTop) of the resting window inside the active canvas. */
    ImVec2 GetRestingContentOffset() const {
        return mCanvasExpanded ? ImVec2(static_cast<float>(mCanvasPadLeft), static_cast<float>(mCanvasPadTop))
                               : ImVec2(0.0f, 0.0f);
    }

    // -----------------------------------------------------------------------
    // Monitor-Edge Docking (Edge-Docking-RFC.md -- 2D in-sim only)
    // -----------------------------------------------------------------------

    /** Queries all live X-Plane monitors in global boxels (+Y up). Falls back to
     *  XPLMGetScreenBoundsGlobal() as a single Main Monitor when running windowed. */
    static std::vector<MonitorBounds> GetAllMonitorsGlobal();

    /** Pure boxel interval test (Edge-Docking-RFC Section 3): returns true iff the
     *  specified edge of monitor `monitorIndex` at `coordAlongEdge` is a true outer
     *  bezel of the multi-monitor desktop (not a shared interior seam between monitors). */
    static bool IsTrueOuterEdge(
        const std::vector<MonitorBounds>& monitors,
        int monitorIndex,
        DockEdge edge,
        int coordAlongEdge,
        int seamTol = 4);

    /** Finds the nearest true outer monitor edge within `snapMargin` boxels of
     *  `(globalX, globalY)`, honoring Main-Monitor top menu-bar protection. */
    static DockTarget FindNearestOuterDockEdge(
        const std::vector<MonitorBounds>& monitors,
        int globalX, int globalY,
        int snapMargin = 8,
        bool allowMainTopAutoHide = false,
        int tabThickness = 28,
        int tabLength = 96,
        int mainTopMargin = -1);

    static DockTarget FindNearestOuterDockEdge(
        int globalX, int globalY,
        int snapMargin = 8,
        bool allowMainTopAutoHide = false,
        int tabThickness = 28,
        int tabLength = 96);

    /** Configures Monitor-Edge Docking options for this window (opt-in via cfg.dockable). */
    void SetDockConfig(const DockConfig& cfg);
    const DockConfig& GetDockConfig() const { return mDockConfig; }
    bool IsDockable() const { return mDockConfig.dockable; }

    /** Live Monitor-Edge Docking state inspection. */
    WindowDockState GetDockState() const         { return mDockState; }
    DockEdge        GetDockedEdge() const        { return mDockedEdge; }
    int             GetDockedMonitorIndex() const { return mDockedMonitorIndex; }
    float           GetDockedEdgeFraction() const { return mDockedEdgeFraction; }
    bool            IsDocked() const             { return mDockState == WindowDockState::Docked; }
    bool            IsPeekExpanded() const       { return mDockState == WindowDockState::PeekExpanded; }

    /** Docks this 2D in-sim window flush to a true outer monitor edge at normalized
     *  offset `edgeFraction` in [0.0..1.0] (0.0 = top/left, 1.0 = bottom/right).
     *  Pass `monitorIndex < 0` to auto-select the monitor currently containing this window. */
    bool DockToEdge(DockEdge edge, float edgeFraction = 0.5f, int monitorIndex = -1);

    /** Blooms a docked window flush from its docked edge into PeekExpanded state. */
    bool ExpandDockedPeek();

    /** Collapses a PeekExpanded window cleanly back into its Docked tab/sensor strip. */
    bool CollapseDockedPeek();

    /** Restores a Docked or PeekExpanded window back to its sanitized floating geometry. */
    bool UndockToFloating();

    /** Drag-edge dwell snap-preview state (armed while dragging and pausing near an outer bezel). */
    bool IsDockDragPreviewActive() const { return mDockDragPreviewActive; }
    const DockTarget& GetDockDragPreviewTarget() const { return mDockDragPreviewTarget; }

    /** Explicit lock inhibiting hover-out auto-collapse while in PeekExpanded (in addition to
     *  automatic popup, active mouse-drag, and transient-canvas collapse locks). */
    void SetDockPeekCollapseLocked(bool locked) { mDockPeekCollapseLocked = locked; }
    bool IsDockPeekCollapseLocked() const { return mDockPeekCollapseLocked; }

    // -----------------------------------------------------------------------
    // Canonical Window Persistence Snapshot, Single-Line Codec & Dirty Signal
    // -----------------------------------------------------------------------

    /** Exports resting floating geometry, VR size, 1.0x logical baseline, anchor,
     *  zoom scale, and edge-docking state as a plain POD snapshot. */
    WindowPersistenceState ExportWindowState() const;

    /** Restores a previously exported snapshot cleanly (auto-sanitizing geometry
     *  against live monitors and re-docking if saved in Docked state). */
    bool ImportWindowState(
        const WindowPersistenceState& state,
        WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin);

    /** Exports ExportWindowState() as a single-line human-readable ASCII key=value;
     *  string (zero newlines, zero spaces, forward-compatible). */
    std::string ExportWindowStateString() const;

    /** Zero-allocation fixed-buffer overload (ideal for static dataref buffers).
     *  Returns characters written (excluding NUL terminator), always NUL-terminating if cap > 0. */
    size_t ExportWindowStateString(char* outBuf, size_t cap) const;

    /** Parses a key=value; string produced by ExportWindowStateString() (silently
     *  ignoring unknown keys from future versions or Layer-3 chrome extensions) and
     *  applies it via ImportWindowState(). */
    bool ImportWindowStateString(
        const char* str,
        WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin);

    /** Marks user-persisted window state as dirty and notifies onUserStateChanged()
     *  plus any registered callback (suppressed automatically during Import*). */
    void MarkUserStateDirty();
    bool IsUserStateDirty() const { return mUserStateDirty; }
    bool ConsumeUserStateDirty() {
        const bool was = mUserStateDirty;
        mUserStateDirty = false;
        return was;
    }
    void SetOnUserStateChangedCallback(std::function<void()> cb) {
        mOnUserStateChangedCb = std::move(cb);
    }

    /** Lifetime-tracking token invalidated automatically in ~ImgWindow().
     *  Used by external observers such as ImgWindowPrefs to guarantee safe
     *  teardown regardless of destruction order. */
    std::shared_ptr<bool> GetAliveToken() const { return mAliveToken; }
    
#ifdef IMGUI_V192_REFACTOR
    [[deprecated("SafeDeleteTexture is obsolete in Phase 6 Redux. X-Plane 12.4.4b3+ permits synchronous destruction. Please migrate to the new unified DeleteTexture() method.")]]
    void SafeDeleteTexture(ImTextureID texture) {
        DeleteTexture(texture);
    }
#endif /* IMGUI_V192_REFACTOR */

    /** Unified API to create and destroy custom textures dynamically 
     *  using either Panel Graphics (if available) or OpenGL fallback.
     */
    static ImTextureID CreateTexture(const unsigned char* pixels, int width, int height);
    static void DeleteTexture(ImTextureID textureID);

    /** In-Memory Named Texture Registry:
     *  Registers a raw 4-channel RGBA pixel buffer into the named texture registry.
     *  Creates the underlying GPU texture via CreateTexture() and manages its lifecycle.
     *  Automatically deleted on Shutdown().
     *  @param name Unique identifier string (e.g. "company_logo" or "icon_warning")
     *  @param rgba_pixels Pointer to raw 4-channel RGBA pixel data
     *  @param width Image width in pixels
     *  @param height Image height in pixels
     *  @return The created ImTextureID, or (ImTextureID)0 on failure. */
    static ImTextureID RegisterNamedTexture(const std::string& name, const unsigned char* rgba_pixels, int width, int height);

    /** Registers an existing GPU ImTextureID with specified dimensions (and optional sprite UVs / tint / border)
     *  into the named texture registry. The texture resource is non-owning (will not be deleted by ImgWindow on Shutdown). */
    static ImTextureID RegisterNamedTexture(const std::string& name, ImTextureID textureID, ImVec2 size = ImVec2(0.0f, 0.0f),
                                            ImVec2 uv0 = ImVec2(0.0f, 0.0f), ImVec2 uv1 = ImVec2(1.0f, 1.0f),
                                            ImVec4 tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f), ImVec4 border_col = ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    /** Looks up a named texture registered via RegisterNamedTexture (or RegisterMemoryImage).
     *  @param name The texture identifier
     *  @param outSize Optional pointer to receive the native dimensions of the texture
     *  @return The ImTextureID, or (ImTextureID)0 if not found. */
    static ImTextureID GetNamedTexture(const std::string& name, ImVec2* outSize = nullptr);

    /** Extended lookup overload also retrieving optional sprite UVs, tint, and border color. */
    static ImTextureID GetNamedTexture(const std::string& name, ImVec2* outSize, ImVec2* outUv0, ImVec2* outUv1,
                                       ImVec4* outTintCol = nullptr, ImVec4* outBorderCol = nullptr);

    /** Unregisters a named texture and frees its GPU texture resource (if owned). */
    static void UnregisterNamedTexture(const std::string& name);

    // Backward-compatibility aliases:
    static inline void UnregisterMemoryImage(const std::string& name) { UnregisterNamedTexture(name); }
    static inline ImTextureID RegisterMarkdownNamedTexture(const std::string& name, ImTextureID id, ImVec2 size = ImVec2(0.0f, 0.0f),
                                                           ImVec2 uv0 = ImVec2(0.0f, 0.0f), ImVec2 uv1 = ImVec2(1.0f, 1.0f),
                                                           ImVec4 tint_col = ImVec4(1,1,1,1), ImVec4 border_col = ImVec4(0,0,0,0)) {
        return RegisterNamedTexture(name, id, size, uv0, uv1, tint_col, border_col);
    }
    static inline void UnregisterMarkdownNamedTexture(const std::string& name) { UnregisterNamedTexture(name); }

    /** Image decoding hook types for compressed in-memory formats (PNG, JPG, etc.).
     *  Allows third-party or host decoders (such as stb_image) to plug in dynamically. */
    typedef unsigned char* (*MemoryImageDecodeFn)(const void* data, size_t len, int* outW, int* outH);
    typedef void (*MemoryImageFreeFn)(void* pixels);

    /** Registers a custom image decoder and deallocator for RegisterMemoryImage.
     *  Auto-wired by contrib/ImGee when present, or configurable by host applications. */
    static void SetMemoryImageDecoder(MemoryImageDecodeFn decodeFn, MemoryImageFreeFn freeFn);

    /** In-Memory Compressed Image Service:
     *  Decodes in-memory compressed images (PNG, JPG, BMP, etc.) via the active decoder hook,
     *  creates the underlying GPU texture via CreateTexture(), and registers it by name.
     *  Cleaned up automatically on Shutdown().
     *  @param name Unique identifier string
     *  @param data Pointer to raw compressed image data in memory
     *  @param lengthBytes Size of data in bytes
     *  @param outWidth Optional pointer to receive decoded width in pixels
     *  @param outHeight Optional pointer to receive decoded height in pixels
     *  @return The created ImTextureID, or (ImTextureID)0 on failure. */
    static ImTextureID RegisterMemoryImage(const std::string& name, const void* data, size_t lengthBytes, int* outWidth = nullptr, int* outHeight = nullptr);

    /** Shutdown listener callback type */
    typedef void (*ShutdownHandlerFn)();

    /** Registers a shutdown handler invoked during ImgWindow::Shutdown().
     *  Allows decoupled subsystems (e.g. Markdown image cache) to flush VRAM safely. */
    static void AddShutdownHandler(ShutdownHandlerFn fn);

    /** Clear ActiveID early if an InputText currently holds focus and the user clicked outside its bounding rect.
     *  Automatically invoked every frame in updateImgui() right after ImGui::NewFrame().
     *  Can also be called manually by custom event loops or toolbar renderers.
     *  @return true if ActiveId was cleared, false otherwise. */
    static bool ClearActiveInputTextIfClickedOutside();

    /** Keyboard focus management methods */
    void SetExplicitKeyboardFocus(bool req) { bExplicitKeyboardFocus = req; }
    bool GetExplicitKeyboardFocus() const { return bExplicitKeyboardFocus; }
    void SetCaptureKeyboardOnMouseFocus(bool enable) { bCaptureKeyboardOnMouseFocus = enable; }
    bool GetCaptureKeyboardOnMouseFocus() const { return bCaptureKeyboardOnMouseFocus; }

    /** Controls whether ImGui hover coordinates remain active while X-Plane itself is unfocused
     *  in the background (default: false). Even when enabled, software cursor rendering
     *  (io.MouseDrawCursor) remains suppressed while X-Plane is unfocused so the foreground OS
     *  cursor and ImGui cursor are never drawn simultaneously. */
    void SetAllowBackgroundHover(bool enable) { bAllowBackgroundHover = enable; }
    bool GetAllowBackgroundHover() const { return bAllowBackgroundHover; }

    /** Opt-in occlusion-safe hover tracking while this floating window is visible
     *  on screen but does NOT have front-window focus (e.g. toast/alert windows
     *  that pause their TTL on hover while another settings window has focus).
     *  Gated strictly by X-Plane's HandleCursorFuncCB (which only fires for the
     *  visible, un-occluded window under the cursor) with a 2-frame expiry. */
    void SetAllowUnfocusedHover(bool enable) { bAllowUnfocusedHover = enable; }
    bool GetAllowUnfocusedHover() const { return bAllowUnfocusedHover; }

    /** Queries the live physical modifier key state as an XPLMKeyFlags bitfield
     *  (xplm_ShiftFlag, xplm_OptionAltFlag, xplm_ControlFlag, and CapsLock bit 0x20).
     *  Uses XPLMGetModifierKeys() natively via runtime symbol lookup on X-Plane 12.4.4+
     *  (macOS, Windows, and Linux), transparently falling back to OS hardware queries
     *  on macOS (CGEventSourceFlagsState) and Windows (GetKeyState) for older X-Plane builds.
     *  As in the X-Plane SDK, macOS Command is folded into xplm_ControlFlag.
     *  @param outIsLive Optional; set to true if live hardware state was queried, false if
     *                   unavailable on the current platform/simulator (e.g. pre-12.4.4 Linux). */
    static XPLMKeyFlags GetModifierKeys(bool* outIsLive = nullptr);

    /** DeferCommand() safely queues an XPLMCommandRef from inside buildInterface()
     *  (or any ImGui draw callback) so XPLMCommandOnce(inCmd) executes on the next
     *  BeforeFlightModel flight loop tick -- completely outside ImGui and X-Plane's
     *  active drawing phase.
     *
     *  Always prefer DeferCommand() over calling XPLMCommandOnce() directly inside
     *  buildInterface() when the target command might construct, show, hide, or
     *  destroy an ImgWindow (which would switch or corrupt the active ImGui context).
     *  Passing nullptr is a safe no-op.
     */
    static void DeferCommand(XPLMCommandRef inCmd);

    /** DeferAction() safely queues an arbitrary callable from inside buildInterface()
     *  (or any ImGui draw callback) to run on the next BeforeFlightModel flight loop
     *  tick -- completely outside ImGui and X-Plane's active drawing phase.
     *
     *  Use DeferAction() whenever a button or menu item needs to construct, show,
     *  or destroy an ImgWindow (especially with parameters like jumping a manual to
     *  a specific #anchor) without registering a dedicated XPLMCommandRef. */
    static void DeferAction(std::function<void()> inAction);

    /** Window-lifetime-safe convenience wrapper around DeferAction(): captures this
     *  window's alive token and silently cancels the action if this ImgWindow is
     *  destroyed before the next flight loop tick (safe when capturing `this`). */
    void DeferSafeAction(std::function<void()> inAction);

    /** Optional global cursor-enable query callback (e.g. wired to ImGui::GetDynamicCursorsEnabled
     *  when using ImGee). When registered and returning false, ImgWindow suppresses ImGui's
     *  software cursor and yields to X-Plane's zero-latency hardware OS cursor. */
    typedef bool (*DynamicCursorQueryFn)();
    static void SetDynamicCursorQueryCallback(DynamicCursorQueryFn fn);
    static DynamicCursorQueryFn GetDynamicCursorQueryCallback();

    /** Default minimum interval (in seconds) between emitted VR wand thumbstick wheel
     *  notches across all ImgWindow instances (default: 0.06s, ~16.7 notches/sec).
     *  Values <= 0.0f disable VR wheel cadence gating globally.
     *  Has no effect on 2D desktop mouse wheels, trackpads, or X-Plane's 3D VR Mouse Cursor. */
    static constexpr float kDefaultVrWheelRepeatInterval = 0.06f;
    static void SetDefaultVrWheelRepeatInterval(float inSeconds);
    static float GetDefaultVrWheelRepeatInterval();

    /** Per-window override for the VR thumbstick wheel repeat interval (in seconds).
     *  Pass < 0.0f (default) to inherit GetDefaultVrWheelRepeatInterval(), or 0.0f to
     *  disable VR wheel cadence gating for this window. */
    void SetVrWheelRepeatInterval(float inSeconds);
    float GetVrWheelRepeatInterval() const;

    // -----------------------------------------------------------------------
    // DEPRECATED ALIASES (Retained for API backwards compatibility for now)
    // -----------------------------------------------------------------------
    [[deprecated("Use CreateTexture() instead. The 'Custom' component of the method name is obsolete.")]]
    static inline ImTextureID CreateCustomTexture(const unsigned char* pixels, int width, int height)
    { return CreateTexture(pixels, width, height); }
    // -----------------------------------------------------------------------
    [[deprecated("Use DeleteTexture() instead. The 'Custom' component of the method name is obsolete.")]]
    static inline void DestroyCustomTexture(ImTextureID textureID)
    { DeleteTexture(textureID); }
    // -----------------------------------------------------------------------

    /** Flushes all pending texture destructions immediately. 
     *  Must be called during XPluginStop/XPluginDisable to prevent VRAM leaks. */
    static void Shutdown();

    [[deprecated("Texture bake delays are no longer required. X-Plane 12.4.4b3+ synchronously builds textures instantly. This method is a no-op and can be safely removed.")]]
    void SetTextureBakeDelay(bool enableDelay, int frameCount = 2) {
        (void)enableDelay;
        (void)frameCount;
    }

protected:
    bool mIsPendingDestruction = false;

    /** mFirstRender can be checked during buildInterface() to see if we're
     * being rendered for the first time or not.  This is particularly
     * important for windows that use Columns as SetColumnWidth() should only
     * be called once.
     *
     * There may be other times where it's advantageous to make specific ImGui
     * calls once and once only.
     */
    bool mFirstRender;

    /** Construct a window with the specified bounds
     *
     * @param left Left edge of the window's contents in global boxels.
     * @param top Top edge of the window's contents in global boxels.
     * @param right Right edge of the window's contents in global boxels.
     * @param bottom Bottom edge of the window's contents in global boxels.
     * @param decoration The decoration style to use (see notes)
     * @param layer the preferred layer to present this window in (see notes)
     * @param cursors switch to ImGui mouse cursors inside window  (brat)
     *
     * @note The decoration should generally be one presented/rendered by XP -
     *     the ImGui window decorations are very intentionally supressed by
     *     ImgWindow to allow them to fit in with the rest of the simulator.
     *
     * @note The only layers that really make sense are Floating and Modal.  Do
     *     not set VR layer here however unless the window is ONLY to be
     *     rendered in VR.
     */
    ImgWindow(
        int left,
        int top,
        int right,
        int bottom,
        XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = false);

    /** Construct a window using a WindowGeometry parameter object.
     *
     * @param geometry WindowGeometry parameter object containing boxel coordinates.
     * @param decoration The decoration style to use.
     * @param layer The preferred layer to present this window in.
     * @param cursors Switch to ImGui mouse cursors inside window.
     */
    ImgWindow(
        const WindowGeometry& geometry,
        XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = false)
        : ImgWindow(geometry.left, geometry.top, geometry.right, geometry.bottom, decoration, layer, cursors)
    {}

    /** Construct a window auto-centered on the main monitor by width and height.
     *
     * @param width Desired window width in boxels.
     * @param height Desired window height in boxels.
     * @param decoration The decoration style to use.
     * @param layer The preferred layer to present this window in.
     * @param cursors Switch to ImGui mouse cursors inside window.
     */
    ImgWindow(
        int width,
        int height,
        XPLMWindowDecoration decoration = xplm_WindowDecorationRoundRectangle,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = false)
        : ImgWindow(WindowGeometry::Centered(width, height, decoration), decoration, layer, cursors)
    {}
    
    /** An ImgWindow object must not be copied!
     */
    ImgWindow (const ImgWindow&) = delete;
    ImgWindow& operator = (const ImgWindow&) = delete;

    /** SetWindowTitle sets the title of the window both in the ImGui layer and
     * at the XPLM layer.
     *
     * @param title the title to set.
     */
    void SetWindowTitle(const std::string &title);

    /** moveForVR() is an internal helper for moving the window to either it's
     * preferred layer or the VR layer depending on if the headset is in use.
     */
    void moveForVR();

    /** Converts target boxel dimensions to OS pixels using the live (OS pixel / boxel) ratio,
     *  anchors around mWindowAnchor (or anchorOverride), clamps to resizing limits and the
     *  containing OS monitor via XPLMGetAllMonitorBoundsOS(), and preserves Y-up (macOS) vs.
     *  Y-down (Windows/Linux) OS coordinate conventions. */
    bool ApplyBoxelSizeToPoppedOutOS (int target_boxel_w, int target_boxel_h,
                                      const WindowAnchor* anchorOverride = nullptr);

    /** In-sim self-decorated move-drag lifecycle hooks (dragWhat.wnd only -- does not fire
     *  for native OS titlebar drags on popped-out windows where XPLM owns the event loop).
     *  onMoveStart() fires on the first actual drag movement (not on plain clicks inside
     *  the drag bar); onMoveDrag() fires on each drag delta; onMoveEnd(committed) fires
     *  on mouse release (committed = true) or drag abort/cancel (committed = false). */
    virtual void onMoveStart() {}
    virtual void onMoveDrag() {}
    virtual void onMoveEnd(bool /*committed*/) {}

    /** Invoked when the user clicks in the transparent outer margin of a transiently
     *  expanded canvas (outside both the resting widget and any open ImGui popup/window).
     *  ImgWindow automatically collapses the transient canvas and passes the click through. */
    virtual void onTransientCanvasOuterClick() {}

    /** Invoked whenever this window transitions between Floating, Docked, and PeekExpanded. */
    virtual void onDockStateChanged(WindowDockState /*oldState*/, WindowDockState /*newState*/) {}

    /** Invoked whenever user-persisted state changes (move end, manual resize, anchor change,
     *  dock/undock, or explicit MarkUserStateDirty()). */
    virtual void onUserStateChanged() {}
    
    /** A hook called right before ImGui::Begin in case you want to set up something
     * before interface building begins
     * @return addition flags to be passed to the imgui::begin() call,
     *         like for example ImGuiWindowFlags_MenuBar */
    virtual ImGuiWindowFlags_ beforeBegin() { return ImGuiWindowFlags_None; }

    /** buildInterface() is the method where you can define your ImGui interface
     * and handle events.  It is called every frame the window is drawn.
     *
     * @note You must NOT delete the window object inside buildInterface() -
     *     use SafeDelete() for that.
     */
    /** Returns this window's own ImGuiContext* without relying on ImGui::GetCurrentContext().
     *  Preferred over ImGui::GetCurrentContext() in subclass constructors and helpers. */
    ImGuiContext* GetImGuiContext() const { return mImGuiContext; }

    virtual void buildInterface() = 0;

    /** A hook called after all rendering is done, right before the
     * X-Plane window draw call back returns
     * in case you want to do something that otherwise would conflict with rendering. */
    virtual void afterRendering() {}

    /** onShow() is called before making the Window visible.  It provides an
     * opportunity to prevent the window being shown.
     *
     * @note the implementation in the base-class is a null handler.  You can
     *     safely override this without chaining.
     *
     * @return true if the Window should be shown, false if the attempt to show
     *     should be suppressed.
     */
    virtual bool onShow();

    /** SafeDelete() can be used within buildInterface() to get the object to
     *     self-delete once it's finished rendering this frame.
     */
    void SafeDelete();
    
    /** Returns X-Plane's internal Window id */
    XPLMWindowID GetWindowId () const { return mWindowID; }

private:
    std::shared_ptr<ImgFontAtlas> mFontAtlas;

    static void DrawWindowCB(XPLMWindowID inWindowID, void *inRefcon);

    static int HandleMouseClickCB(
        XPLMWindowID inWindowID,
        int x, int y,
        XPLMMouseStatus inMouse,
        void *inRefcon);

    static void HandleKeyFuncCB(
        XPLMWindowID inWindowID,
        char inKey,
        XPLMKeyFlags inFlags,
        char inVirtualKey,
        void *inRefcon,
        int losingFocus);

    static XPLMCursorStatus HandleCursorFuncCB(
        XPLMWindowID inWindowID,
        int x, int y,
        void *inRefcon);

    static int HandleMouseWheelFuncCB(
        XPLMWindowID inWindowID,
        int x, int y,
        int wheel,
        int clicks,
        void *inRefcon);

    static int HandleRightClickFuncCB(
        XPLMWindowID inWindowID,
        int x, int y,
        XPLMMouseStatus inMouse,
        void *inRefcon);

    struct PendingPositioningMode {
        ImgWindow*                window = nullptr;
        XPLMWindowPositioningMode mode   = xplm_WindowPositionFree;
        int                       monitorIndex = -1;
    };

    static float SelfDestructCallback(float inElapsedSinceLastCall,
                                      float inElapsedTimeSinceLastFlightLoop,
                                      int inCounter,
                                      void *inRefcon);
    static void ScheduleDeferredFlightLoop();
    static std::queue<ImgWindow *>              sPendingDestruction;
    static std::queue<XPLMCommandRef>           sPendingCommands;
    static std::queue<std::function<void()>>    sPendingActions;
    static std::vector<PendingPositioningMode>  sPendingPositioningModes;
    static XPLMFlightLoopID                     sSelfDestructHandler;
    static XPLMFlightLoopID                     sVrTeleportHandler;
    static float VrTeleportMonitorCallback(
        float inElapsedSinceLastCall,
        float inElapsedTimeSinceLastFlightLoop,
        int   inCounter,
        void *inRefcon);
    static DynamicCursorQueryFn                 sDynamicCursorQueryFn;

    bool IsEffectiveImgCursorEnabled() const;

    void ResetVrCursorWatchdog(bool active = false);
    void ResetVrWheelGate();


    int HandleMouseClickGeneric(
        int x, int y,
        XPLMMouseStatus inMouse,
        int button = 0);

    void RenderImGui(ImDrawData *draw_data);

    void updateImgui();

    void updateMatrices();

    void boxelsToNative(int x, int y, int &outX, int &outY);

    void translateImguiToBoxel(float inX, float inY, int &outX, int &outY);

    void translateToImguiSpace(int inX, int inY, float &outX, float &outY);

    bool IsInSelfResizeBorder(int globalX, int globalY) const;

    float mModelView[16], mProjection[16];
    int mViewport[4];

    std::string mWindowTitle;

    XPLMWindowID mWindowID;
    ImGuiContext *mImGuiContext;
    ImTextureID mFontTexture = (ImTextureID)0;

    int mTop;
    int mBottom;
    int mLeft;
    int mRight;

    /** Shall window be locked in place, e.g. invisible full-screen root container? */
    bool bCanMove = true;

    /** Shall reset the backspace key? (see HandleKeyFuncCB for details) */
    bool bResetBackspace = false;

    /** Set if `xplm_WindowDecorationSelfDecoratedResizable`,
     *  ie. we need to handle resizing ourselves: X-Plane provides
     *  the "hand" mouse icon but as we catch mouse events X-Plane
     *  cannot handle resizing. (And passing on mouse events is
     *  discouraged.
     *  @see https://developer.x-plane.com/sdk/XPLMHandleMouseClick_f/ */
    const bool bHandleWndResize;

    XPLMWindowDecoration mDecoration = xplm_WindowDecorationRoundRectangle;
    XPLMWindowLayer mPreferredLayer;

    /** Shall window allow ImGui to manage the mouse cursor inside windows? */
    bool bUseImgCursors = false;

    /** Resize limits. There's no way to query XP, so we need to keep track ourself */
    int minWidth    = 100;
    int minHeight   = 100;
    int maxWidth    = INT_MAX;
    int maxHeight   = INT_MAX;

    /** Optional 1.0x baseline minimum content footprint (excluding chrome) auto-scaled on zoom/chrome changes */
    int mBaselineMinContentW = 0;
    int mBaselineMinContentH = 0;
    int mBaselineMaxWidth    = INT_MAX;
    int mBaselineMaxHeight   = INT_MAX;

    /** 1.0x baseline reference dimensions (total window incl. chrome) */
    int mBaselineWidth  = 0;
    int mBaselineHeight = 0;

    /** Invariant unscaled chrome dimensions (fixed headers, footers, sidebars) */
    int mChromeWidth    = 0;
    int mChromeHeight   = 0;

    /** Resting anchor pivot kept stationary by anchored resizes & zoom scaling */
    WindowAnchor mWindowAnchor = WindowAnchor::TopLeft();

    /** Two-baseline 1.0x content model (excluding mChromeWidth / mChromeHeight):
     *  - mOriginalContentW/H: authoritative baseline (target for [Fit]).
     *  - mLogicalContentW/H: user logical baseline (updated ONLY by manual drag-resizes).
     *  Separated lock flags ensure constructor Bind()/ImportWindowState() locks mLogicalContentW/H
     *  without preventing Frame-1 SetUnscaledChrome() from subtracting initial chrome from mOriginalContentW/H. */
    int   mOriginalContentW          = 0;
    int   mOriginalContentH          = 0;
    int   mLogicalContentW           = 0;
    int   mLogicalContentH           = 0;
    bool  mHasLockedOriginalBaseline = false;
    bool  mHasLockedLogicalSize      = false;
    float mCurrentZoomScale          = 1.0f;

    /** Recomputes and applies zoom-scaled XPLM resizing limits when mBaselineMinContentW/H is active */
    void ApplyZoomScaledResizingLimits (float scale);

    /** Last programmatically applied dimensions & mode-transition hygiene */
    enum class WindowMode { InSim, PoppedOut, VR };
    WindowMode mLastObservedMode       = WindowMode::InSim;
    bool       mHasLastObservedMode    = false;
    int        mLastAppliedW           = 0;
    int        mLastAppliedH           = 0;
    int        mLastAppliedOsW         = 0;
    int        mLastAppliedOsH         = 0;
    double     mLastOsScaleX           = 0.0;
    double     mLastOsScaleY           = 0.0;
    int        mSettleFramesRemaining  = 0;

    /** 1-click pre-Fit Undo snapshot (cleared on manual resize, zoom, or mode transition) */
    bool       mHasFitUndo      = false;
    WindowMode mFitUndoMode     = WindowMode::InSim;
    int        mFitUndoL        = 0;
    int        mFitUndoT        = 0;
    int        mFitUndoR        = 0;
    int        mFitUndoB        = 0;
    int        mFitUndoLogicalW = 0;
    int        mFitUndoLogicalH = 0;

    /** True once an in-sim move drag (dragWhat.wnd) has emitted onMoveStart() */
    bool       mMoveDragActive  = false;

    /** Internal helpers for two-baseline scaled sizing & mode/resize tracking */
    WindowMode GetWindowModeInternal() const;
    void SyncLastAppliedGeometry(int settleFrames = 0);
    bool ComputeScaledWindowSize(int logicalW, int logicalH, float targetScale,
                                 bool avoidMenuBarConflict, int& outW, int& outH) const;
    void TrackGeometryAndModeTransitions();
    void FinishActiveMoveDrag(bool committed);

    /** Active top menu bar margin in boxels */
    static int sTopMenuBarMargin;

    /** Estimated native system title bar height in boxels */
    static int sSystemTitleBarHeight;

    /** Whether centering and clamping span all monitors as a combined virtual desktop */
    static bool sSpanMonitorsForCentering;

    /** Default minimum interval (seconds) between VR thumbstick wheel notches */
    static float sDefaultVrWheelRepeatInterval;

    /** Window drag area in ImGui coordinates (0,0 is top/left corner) */
    int dragLeft    = -1;
    int dragTop     = -1;
    int dragRight   = -1;       // right > left
    int dragBottom  = -1;       // bottom > top!

    /** Last (processed) mouse drag pos while moving/resizing */
    int lastMouseDragX  = -1;
    int lastMouseDragY  = -1;

    /** VR cursor-leave watchdog (XPLM stops invoking HandleCursorFuncCB when VR ray exits window) */
    bool  mWasInVR                   = false;
    bool  mWasVrWand                 = false;
    bool  mVrCursorActive            = false;
    int   mVrCursorIdleFrames        = 0;
    float mVrCursorIdleSec           = 0.0f;
    float mSavedDesktopDragThreshold = 6.0f;

    /** Last known valid 2D floating geometry before entering VR (for VR -> 2D restoration) */
    bool  mHasSavedPreVrGeom         = false;
    int   mSavedPreVrLeft            = 0;
    int   mSavedPreVrTop             = 0;
    int   mSavedPreVrRight           = 0;
    int   mSavedPreVrBottom          = 0;

    /** Unified X/Y VR thumbstick wheel cadence gate (< 0.0f inherits global default) */
    float mVrWheelRepeatInterval = -1.0f;
    float mLastVrWheelTime       = -1.0f;
    int   mLastVrWheelAxis       = -1;
    int   mLastVrWheelDir        = 0;

    /** True while an ImGui mouse button drag (not window self-resize) is active */
    bool  mMouseBtnDown[2]           = { false, false };
    bool  IsActiveImGuiMouseDrag() const { return (mMouseBtnDown[0] || mMouseBtnDown[1]) && !dragWhat.isResize(); }

    /** Selective click-through hit rects & capture state for immovable FlightOverlay windows */
    std::vector<OverlayHitRect> mOverlayHitRects;
    bool  mOverlayPointerCaptured[2] = { false, false };
    bool  mOverlayHoverWasInside     = false;
    bool  mOverlayCursorSeenFrame    = false;
    int   mOverlayCursorMissFrames   = 0;

    /** Occlusion-safe HandleCursorFuncCB latch for opt-in unfocused floating window hover */
    bool  mUnfocusedHoverActive      = false;
    bool  mUnfocusedCursorSeenFrame  = false;
    int   mUnfocusedCursorMissFrames = 0;

    /** Phase-2 Transient Transparent Canvas Expansion state (in-sim 2D only) */
    bool  mCanvasExpanded            = false;
    int   mRestL                     = 0;
    int   mRestT                     = 0;
    int   mRestR                     = 0;
    int   mRestB                     = 0;
    int   mCanvasPadLeft             = 0;
    int   mCanvasPadTop              = 0;
    int   mCanvasPadRight            = 0;
    int   mCanvasPadBottom           = 0;

    bool IsPointInRestingCanvasRect(float localX, float localY) const;
    bool IsPointOverAnyTransientPopup(float localX, float localY) const;

    /** Monitor-Edge Docking internal state & helpers (2D in-sim only) */
    DockConfig      mDockConfig{};
    WindowDockState mDockState                  = WindowDockState::Floating;
    DockEdge        mDockedEdge                 = DockEdge::None;
    int             mDockedMonitorIndex         = -1;
    float           mDockedEdgeFraction         = 0.5f;
    WindowGeometry  mPreDockGeom{};
    bool            mHasPreDockGeom             = false;
    WindowAnchor    mPreDockAnchor              = WindowAnchor::TopLeft();
    bool            mPreDockAllowUnfocusedHover = false;
    bool            mDockPeekCollapseLocked     = false;
    bool            mDockWaitForHoverLeave      = false;
    float           mDockUnhoverTimer           = 0.0f;
    WindowGeometry  mDragStartGeom{};
    bool            mHasDragStartGeom           = false;
    bool            mDockDragPreviewActive      = false;
    DockTarget      mDockDragPreviewTarget{};
    float           mDockDragDwellStart         = -1.0f;
    int             mDockDragDwellX             = 0;
    int             mDockDragDwellY             = 0;
    DockEdge        mDockDragDwellEdge          = DockEdge::None;
    int             mDockDragDwellMonIdx        = -1;
    bool            mHasSavedDockIntent         = false;
    DockEdge        mSavedDockIntentEdge        = DockEdge::None;
    int             mSavedDockIntentMonIdx      = -1;
    float           mSavedDockIntentFraction    = 0.5f;

    WindowGeometry ComputeDockedTabRect(const MonitorBounds& mon, DockEdge edge, float edgeFraction, bool& outUseSensorStrip) const;
    WindowGeometry ComputePeekExpandedRect(const MonitorBounds& mon, DockEdge edge, float edgeFraction, int targetW, int targetH) const;
    void UpdateDockDragDwell(int globalMouseX, int globalMouseY);
    void ResetDockDragDwell();
    void UpdateDockedHoverState(bool isMouseInside, float deltaTime);
    void ExitDockForNonInSimMode();
    void RestoreDockIntentIfSaved();

    /** Persistence dirty tracking */
    bool                  mUserStateDirty       = false;
    bool                  mSuppressDirtyNotify  = false;
    std::function<void()> mOnUserStateChangedCb;
    std::shared_ptr<bool> mAliveToken           = std::make_shared<bool>(true);

    /** Re-entrancy guard distinguishing voluntary XPLMTakeKeyboardFocus(nullptr) from external focus loss */
    bool  mSelfReleasingKeyboardFocus = false;

    /** Coalesced flight-loop deferral for VR visibility/geometry mutations requested inside DrawWindowCB */
    int   mPendingVrVisible           = -1;    // -1 = none, 0 = hide, 1 = show
    bool  mHasPendingVrGeom           = false;
    int   mPendingVrGeomW             = 0;
    int   mPendingVrGeomH             = 0;
    bool  mPendingVrRecenter          = false;
    bool  mVrFollowOnTeleport         = false;

    /** Minimum boxel travel before a left drag-area press becomes an active window move-drag (0 = immediate). */
    int   mMoveDragThreshold          = 0;
    /** Latched true whenever the active/last right-button press moved >= 1 boxel (cleared on next right-button press). */
    bool  mRightDragOccurred          = false;
    bool  mRightPressActive           = false;
    int   mRightPressX                = -1;
    int   mRightPressY                = -1;

    /** Host modifier+wheel tooltip suppression window (keeps IsWindowMoving() strictly for dragWhat). */
    mutable double mHostWheelGestureUntil     = 0.0;
    double         mHostWheelGestureSettleSec = 0.45;
    mutable bool   mHostWheelTrackCtrl        = false;
    mutable bool   mHostWheelTrackAlt         = false;
    /** Tier-3 post-buildInterface() fallback wheel handler (cleared every frame). */
    std::function<void()> mPostBuildWheelHandler;

#ifdef IMGUI_V190_REFACTOR
private:
    int bLastKeyboardFocused = 0;  // last known keyboard focus state from XPLMHasKeyboardFocus
#endif /* IMGUI_V190_REFACTOR */

protected:
    bool bExplicitKeyboardFocus = false;
    bool bCaptureKeyboardOnMouseFocus = false;
    bool bAllowBackgroundHover = false;
    bool bAllowUnfocusedHover  = false;
    bool bHasMouseFocus = false;
    float mCustomExtensionScale = 0.0f;

    /** What are we dragging right now? */
    struct DragTy {
        bool wnd    : 1;
        bool left   : 1;
        bool top    : 1;
        bool right  : 1;
        bool bottom : 1;
        
        DragTy () { clear(); }
        void clear () { wnd = left = top = right = bottom = false; }
        bool isResize () const { return left || top || right || bottom; }
        operator bool() const { return wnd || isResize(); }
    } dragWhat;
};

namespace ImGui {
#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
    namespace Detail {
        typedef ImTextureID (*NamedTextureResolverFn)(const char* name, ImVec2* outSize);
        inline NamedTextureResolverFn& GetNamedTextureResolver() {
            static NamedTextureResolverFn s_Resolver = nullptr;
            return s_Resolver;
        }
#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
        inline uint32_t& GetNamedTextureResolverEpoch() {
            static uint32_t s_Epoch = 1u;
            return s_Epoch;
        }
#endif
    }
#endif
#ifndef IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
    inline void SetNamedTextureResolver(Detail::NamedTextureResolverFn fn) {
        Detail::GetNamedTextureResolver() = fn;
        ++Detail::GetNamedTextureResolverEpoch();
    }
#endif

#ifndef IMGUI_IMAGE_NAMED_DECLARED
#define IMGUI_IMAGE_NAMED_DECLARED
    /** Renders an image registered by name via ImgWindow::RegisterMemoryImage or ImgWindow::RegisterMarkdownNamedTexture.
     *  If size is {0, 0}, automatically renders at the texture's native 1:1 pixel dimensions.
     *  If one dimension is 0, automatically scales the other dimension while preserving aspect ratio. */
    IMGUI_API void ImageNamed(const char* name, const ImVec2& size = ImVec2(0.0f, 0.0f), const ImVec2& uv0 = ImVec2(0.0f, 0.0f), const ImVec2& uv1 = ImVec2(1.0f, 1.0f), const ImVec4& tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f), const ImVec4& border_col = ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
#endif
}

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif
 
#endif // #ifndef IMGWINDOW_H
