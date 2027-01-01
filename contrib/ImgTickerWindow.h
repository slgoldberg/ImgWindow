// ============================================================================
// ImgWindow Contrib: Layer-3 Ephemeral Ticker & Caption Host (ImgTickerWindow.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Purely additive Layer-3 X-Plane host connecting:
//   - Layer 1: Core ImgWindow (xplm_WindowLayerFloatingWindows +
//              xplm_WindowDecorationNone + WindowAnchor + ResizeAnchored()
//              shrink-wrap; universal Panel Graphics on XP 12.4.4+ and OpenGL
//              fallback on older simulators)
//   - Layer 2: Standalone ImGee TickerFeed (ImGui::TickerFeed, TickerItem,
//              TickerConfig, TickerLayout, TickerMotionMode -- ChipShift
//              screencast command chips, SmoothSweep marquee, CaptionRoll ATC
//              closed captions, VerticalStack, plus scrollable RenderHistoryLog)
//
// Features:
//   - Per-plugin instance (zero global singletons; zero edits to core ImgWindow)
//   - Tight shrink-wrap to active ticker strip (native 100% click-through outside)
//   - 2D auto-show on Push() and auto-hide when idle (literal 0.00 ms idle cost)
//   - Live right-drag & left-drag grip repositioning with automatic 2D position
//     memory + single-line ExportStateString() / ImportStateString() compatible
//     with ImgWindowPrefs::Bind()
//   - Clean VR auto-hide when idle by default (mVrPersistentIdle = false,
//     avoiding invisible X-Plane VR ghost quads over cockpit switches; opt-in
//     SetVrPersistentIdle(true) available) + automatic 1.75x VR laser-wand TTL
//     via contrib/imgee.h auto-wire bridge
//   - Optional click-to-open History Log catch-up drawer (2D and VR)
//
// Core ImgWindow.h remains 100% decoupled from ImGee -- include this header
// only in translation units that opt into ImgTickerWindow.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGTICKERWINDOW_H
#define IMGWINDOW_CONTRIB_IMGTICKERWINDOW_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "../ImgWindow.h"
#include "imgee.h"

#if defined(IMGUI_TICKER_H)

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "XPLMProcessing.h"

class ImgTickerWindow : public ImgWindow {
public:
    /** Constructs a compact, chromeless floating ticker / caption host window on
     *  xplm_WindowLayerFloatingWindows (Panel Graphics on XP 12.4.4+, OpenGL
     *  fallback on older sims). Starts hidden until Push(), SetPlacementPreview(),
     *  or SetHistoryLogOpen(true).
     *
     *  @param debugTitle    Internal XPLM title (never shown on screen).
     *  @param anchor        Normalized screen anchor (default BottomCenter).
     *  @param externalFeed  Optional caller-owned TickerFeed (nullptr = owned internally). */
    explicit ImgTickerWindow(
        const std::string& debugTitle = "ImgTickerWindow",
        WindowAnchor anchor = WindowAnchor::BottomCenter(),
        ImGui::TickerFeed* externalFeed = nullptr)
        : ImgWindow(
            InitialGeom(anchor, 420, 44, 24, 24),
            xplm_WindowDecorationNone,
            xplm_WindowLayerFloatingWindows,
            true)
        , mExternalFeed(externalFeed)
        , mScreenAnchor(anchor)
        , mUserPlacedAnchorXFrac(anchor.x)
        , mUserPlacedAnchorYFrac(anchor.y)
    {
        mConfig.newest_at_bottom = (anchor.y >= 0.5f);
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        mTickerImGuiContext = GetImGuiContext();
        SetWindowTitle(debugTitle);
        SetWindowAnchor(anchor);
        SetWindowResizingLimits(160, 28, 1600, 900);
        // Allow occlusion-safe hover-to-pause even while another floating window has focus.
        SetAllowUnfocusedHover(true);
        // Click-vs-drag discrimination (5px threshold): crisp clicks open the History Log
        // on MouseUp, while drags (> 5px) anywhere on the strip reposition it cleanly.
        SetMoveDragThreshold(5);
        ClearWindowDragArea();
        // Ephemeral live tickers follow VR teleports by default.
        SetVrFollowOnTeleport(true);

        if (mTickerImGuiContext) {
            ImGui::SetCurrentContext(mTickerImGuiContext);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;

            ImGuiStyle& style = ImGui::GetStyle();
            style.WindowPadding    = ImVec2(0.0f, 0.0f);
            style.WindowBorderSize = 0.0f;
            style.WindowRounding   = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 0.0f;
        }
        if (prevCtx) {
            ImGui::SetCurrentContext(prevCtx);
        }
    }

    ~ImgTickerWindow() override = default;

    // --- Accessors ---
    ImGui::TickerFeed&        GetFeed()        { return mExternalFeed ? *mExternalFeed : mOwnedFeed; }
    const ImGui::TickerFeed&  GetFeed() const  { return mExternalFeed ? *mExternalFeed : mOwnedFeed; }

    ImGui::TickerConfig&       GetConfig()       { return mConfig; }
    const ImGui::TickerConfig& GetConfig() const { return mConfig; }

    ImGuiContext* GetTickerImGuiContext() const  { return mTickerImGuiContext; }

    /** Applies a style/theme callback inside this ticker window's ImGuiContext
     *  while preserving transparent outer chrome (WindowBg.w = 0, zero padding)
     *  and restoring the caller's previous ImGuiContext cleanly. */
    template <typename Fn>
    void WithTickerContext(Fn&& fn) {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mTickerImGuiContext) {
            ImGui::SetCurrentContext(mTickerImGuiContext);
        }
        fn();
        if (mTickerImGuiContext) {
            ImGuiStyle& style = ImGui::GetStyle();
            style.WindowPadding    = ImVec2(0.0f, 0.0f);
            style.WindowBorderSize = 0.0f;
            style.WindowRounding   = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 0.0f;
        }
        ImGui::SetCurrentContext(prevCtx);
    }

    // --- Anchor & Positioning Policy ---
    void SetScreenAnchor(WindowAnchor anchor, int marginX = 24, int marginY = 24) {
        mScreenAnchor          = anchor;
        mUserPlacedAnchorXFrac = anchor.x;
        mUserPlacedAnchorYFrac = anchor.y;
        mMarginX               = (marginX >= 0) ? marginX : 0;
        mMarginY               = (marginY >= 0) ? marginY : 0;
        mHasUserPlaced2D       = false;
        mConfig.newest_at_bottom = (anchor.y >= 0.5f);
        SetWindowAnchor(anchor);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = 420, curH = 44;
            GetCurrentWindowSize(curW, curH);
            PositionAtScreenAnchor(curW, curH);
        }
    }

    WindowAnchor GetScreenAnchor() const { return mScreenAnchor; }

    void SetAvoidTopMenuBar(bool enable) { mAvoidTopMenuBar = enable; }
    bool GetAvoidTopMenuBar() const      { return mAvoidTopMenuBar; }

    void SetAllowRightDragMove(bool enable) { mAllowRightDragMove = enable; }
    bool GetAllowRightDragMove() const      { return mAllowRightDragMove; }

    void SetAllowLeftDragHandle(bool enable) {
        mAllowLeftDragHandle = enable;
        if (!enable && !mPlacementPreview && !mHistoryLogOpen) {
            ClearWindowDragArea();
        }
    }
    bool GetAllowLeftDragHandle() const { return mAllowLeftDragHandle; }

    /** Enables end-user inline Quick-Config strip (right-click anywhere in 2D or
     *  left-click [Gear] button in 2D & VR) and Ctrl/Cmd + MouseWheel live zoom.
     *  Default is true. */
    void SetAllowUserQuickConfig(bool enable) {
        mAllowUserQuickConfig = enable;
        if (!enable) {
            mQuickConfigOpen = false;
        }
    }
    bool GetAllowUserQuickConfig() const { return mAllowUserQuickConfig; }

    void SetQuickConfigOpen(bool open) {
        if (!mAllowUserQuickConfig) {
            mQuickConfigOpen = false;
            return;
        }
        if (open && !mQuickConfigOpen) {
            mQuickConfigFrozenNow = ResolveXplmTime(-1.0);
        }
        mQuickConfigOpen = open;
        if (mQuickConfigOpen && !IsInVR()) {
            BringWindowToFront();
        }
    }
    bool IsQuickConfigOpen() const { return mQuickConfigOpen; }

    bool HasUserPlacedPosition() const { return mHasUserPlaced2D; }

    bool GetUserPlacedPosition(int& outAnchorX, int& outAnchorY) const {
        if (!mHasUserPlaced2D) return false;
        outAnchorX = mUserPlacedAnchorX;
        outAnchorY = mUserPlacedAnchorY;
        return true;
    }

    void SetUserPlacedPosition(int anchorX, int anchorY) {
        mUserPlacedAnchorX = anchorX;
        mUserPlacedAnchorY = anchorY;
        mHasUserPlaced2D   = true;
        UpdateUserAnchorPolicy(anchorX, anchorY);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = (mLastWrapW > 0) ? mLastWrapW : 420;
            int curH = (mLastWrapH > 0) ? mLastWrapH : 44;
            PositionAtUserAnchor(curW, curH);
            int l = 0, t = 0, r = 0, b = 0;
            GetWindowGeometry(l, t, r, b);
            if (r > l && t > b) {
                const int w = r - l;
                const int h = t - b;
                mUserPlacedAnchorX = l + static_cast<int>(std::lround(static_cast<double>(w) * static_cast<double>(mUserPlacedAnchorXFrac)));
                mUserPlacedAnchorY = t - static_cast<int>(std::lround(static_cast<double>(h) * static_cast<double>(mUserPlacedAnchorYFrac)));
            }
        }
    }

    void ResetToScreenAnchor() {
        mHasUserPlaced2D         = false;
        mUserPlacedAnchorXFrac   = mScreenAnchor.x;
        mUserPlacedAnchorYFrac   = mScreenAnchor.y;
        mConfig.newest_at_bottom = (mScreenAnchor.y >= 0.5f);
        SetWindowAnchor(mScreenAnchor);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = (mLastWrapW > 0) ? mLastWrapW : 420;
            int curH = (mLastWrapH > 0) ? mLastWrapH : 44;
            PositionAtScreenAnchor(curW, curH);
        }
    }

    void SetOnPositionChangedCallback(std::function<void(int, int)> cb) {
        mOnPositionChanged = std::move(cb);
    }

    // --- History Log Catch-Up Drawer (2D & VR) ---
    /** Controls whether clicking the live ticker strip opens the scrollable
     *  RenderHistoryLog() catch-up drawer (default: true). */
    void SetOpenHistoryOnStripClick(bool enable) { mOpenHistoryOnStripClick = enable; }
    bool GetOpenHistoryOnStripClick() const      { return mOpenHistoryOnStripClick; }

    void SetHistoryLogTitle(const std::string& title) { mHistoryTitle = title; }
    const std::string& GetHistoryLogTitle() const     { return mHistoryTitle; }

    void SetHistoryCategoryNames(std::vector<std::string> names) {
        mHistoryCategoryNames = std::move(names);
    }

    void SetHistoryLogOpen(bool open) {
        if (mHistoryLogOpen == open) return;
        mHistoryLogOpen = open;
        if (mHistoryLogOpen) {
            mHistoryCategoryFilter = mConfig.visible_categories;
            EnsureVisibleForActiveTicker();
            if (!IsInVR()) {
                BringWindowToFront();
            }
        } else {
            ClearWindowDragArea();
            SyncVisibility();
        }
    }
    bool IsHistoryLogOpen() const { return mHistoryLogOpen; }

    // --- Unified Persistence Codec (Position + Anchor + TickerConfig Prefs) ---
    /** Exports 2D user-placed pivot, screen anchor, margins, VR persistent-idle
     *  flag, and TickerConfig preferences as a single newline-free ASCII
     *  key=value; string (zero-alloc fixed-buffer overload; auto-discovered by
     *  ImgWindowPrefs::Bind()). */
    size_t ExportStateString(char* outBuf, size_t cap) const {
        if (!outBuf || cap == 0) return 0;
        size_t pos = 0;
        auto appendStr = [&](const char* s, size_t len) {
            if (!s || len == 0 || pos >= cap - 1) return;
            const size_t avail = (cap - 1) - pos;
            const size_t take  = (len < avail) ? len : avail;
            std::memcpy(outBuf + pos, s, take);
            pos += take;
            outBuf[pos] = '\0';
        };
        char tmp[192];
        int n = std::snprintf(
            tmp, sizeof(tmp),
            "v=1;anc=%.2f,%.2f;mar=%d,%d;vrp=%d",
            static_cast<double>(mScreenAnchor.x),
            static_cast<double>(mScreenAnchor.y),
            mMarginX, mMarginY,
            mVrPersistentIdle ? 1 : 0);
        if (n > 0) appendStr(tmp, static_cast<size_t>(n));
        if (mHasUserPlaced2D) {
            n = std::snprintf(tmp, sizeof(tmp), ";pos=%d,%d", mUserPlacedAnchorX, mUserPlacedAnchorY);
            if (n > 0) appendStr(tmp, static_cast<size_t>(n));
        }
#if defined(IMGEE_TICKER_SERIALIZE_DEFINED)
        char cfgBuf[256];
        const size_t cn = ImGui::SerializeTickerConfig(mConfig, cfgBuf, sizeof(cfgBuf));
        if (cn > 0) {
            appendStr(";", 1);
            appendStr(cfgBuf, cn);
        }
#endif
        outBuf[pos] = '\0';
        return pos;
    }

    std::string ExportStateString() const {
        char buf[512];
        const size_t n = ExportStateString(buf, sizeof(buf));
        return std::string(buf, n);
    }

    /** Restores ticker anchor, user-placed 2D position, and TickerConfig prefs
     *  from a string produced by ExportStateString() (silently ignoring unknown keys). */
    bool ImportStateString(const char* str) {
        if (!str || !*str) return false;
        bool parsedAny = false;
        bool hasPos = false;
        int posX = 0, posY = 0;

        const char* p = str;
        while (*p) {
            while (*p == ';' || *p == ' ' || *p == '\t') ++p;
            if (!*p) break;
            const char* tokStart = p;
            while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
            const char* tokEnd = p;

            const char* eq = tokStart;
            while (eq < tokEnd && *eq != '=') ++eq;
            if (eq == tokEnd || eq == tokStart) continue;

            const size_t keyLen = static_cast<size_t>(eq - tokStart);
            const char* val     = eq + 1;
            const size_t valLen = static_cast<size_t>(tokEnd - val);
            if (valLen == 0 || valLen >= 64) continue;

            char vbuf[64];
            std::memcpy(vbuf, val, valLen);
            vbuf[valLen] = '\0';

            if (keyLen == 3 && std::strncmp(tokStart, "anc", 3) == 0) {
                float ax = 0.5f, ay = 1.0f;
                if (std::sscanf(vbuf, "%f,%f", &ax, &ay) == 2) {
                    mScreenAnchor.x = (ax < 0.0f) ? 0.0f : ((ax > 1.0f) ? 1.0f : ax);
                    mScreenAnchor.y = (ay < 0.0f) ? 0.0f : ((ay > 1.0f) ? 1.0f : ay);
                    SetWindowAnchor(mScreenAnchor);
                    parsedAny = true;
                }
            } else if (keyLen == 3 && std::strncmp(tokStart, "mar", 3) == 0) {
                int mx = 24, my = 24;
                if (std::sscanf(vbuf, "%d,%d", &mx, &my) == 2 && mx >= 0 && my >= 0) {
                    mMarginX = mx;
                    mMarginY = my;
                    parsedAny = true;
                }
            } else if (keyLen == 3 && std::strncmp(tokStart, "pos", 3) == 0) {
                if (std::sscanf(vbuf, "%d,%d", &posX, &posY) == 2) {
                    hasPos = true;
                    parsedAny = true;
                }
            } else if (keyLen == 3 && std::strncmp(tokStart, "vrp", 3) == 0) {
                int v = 0;
                if (std::sscanf(vbuf, "%d", &v) == 1) { mVrPersistentIdle = (v != 0); parsedAny = true; }
            }
        }
#if defined(IMGEE_TICKER_SERIALIZE_DEFINED)
        if (ImGui::DeserializeTickerConfig(str, mConfig)) {
            parsedAny = true;
        }
#endif
        if (hasPos) {
            SetUserPlacedPosition(posX, posY);
        } else if (parsedAny) {
            mHasUserPlaced2D       = false;
            mUserPlacedAnchorXFrac = mScreenAnchor.x;
            mUserPlacedAnchorYFrac = mScreenAnchor.y;
            if (!IsInVR() && !IsPoppedOut()) {
                int curW = (mLastWrapW > 0) ? mLastWrapW : 420;
                int curH = (mLastWrapH > 0) ? mLastWrapH : 44;
                PositionAtScreenAnchor(curW, curH);
            }
        }
        return parsedAny;
    }

    // --- VR Persistent-Idle & Placement Preview ---
    /** Controls VR persistent-idle behavior (default: false).
     *  When false (recommended), idle VR tickers call SetVisible(false) so X-Plane's
     *  VR compositor does not leave an invisible ghost quad / laser raycast box
     *  blocking cockpit switches behind the expired strip. Set true only if a plugin
     *  explicitly wants the VR window kept alive at 0 draw calls to retain 3D pose. */
    void SetVrPersistentIdle(bool enable) {
        mVrPersistentIdle = enable;
        if (!mVrPersistentIdle) {
            SyncVisibility();
        }
    }
    bool GetVrPersistentIdle() const      { return mVrPersistentIdle; }

    void SetPlacementPreview(bool enable,
                             const std::string& sampleTitle = "Ticker Position Preview",
                             const std::string& sampleBody = "Drag to reposition ticker / captions, then click Done.") {
        if (mPlacementPreview == enable) return;
        mPlacementPreview = enable;
        mPreviewTitle     = sampleTitle;
        mPreviewBody      = sampleBody;
        if (mPlacementPreview) {
            SetWindowDragArea(0, 0, INT_MAX, INT_MAX);
            if (!IsInVR() && !IsPoppedOut() && !mHasUserPlaced2D) {
                int curW = 420, curH = 84;
                GetCurrentWindowSize(curW, curH);
                PositionAtScreenAnchor(curW, curH);
            }
            SetVisible(true);
            if (!IsInVR()) {
                BringWindowToFront();
            }
        } else {
            ClearWindowDragArea();
            SyncVisibility();
        }
    }
    bool IsPlacementPreview() const { return mPlacementPreview; }

    // --- High-Level Feed Dispatch ---
    /** Pushes a ticker item using XPLMGetElapsedTime() and mConfig.coalesce_window_sec,
     *  automatically revealing the host window if the item matches visible_categories. */
    uint64_t Push(ImGui::TickerItem item, double now_sec = -1.0) {
        const double now = ResolveXplmTime(now_sec);
        const uint32_t itemMask = item.category_mask;
        const uint64_t id = GetFeed().Push(std::move(item), now, mConfig.coalesce_window_sec);
        if (id != 0 && (itemMask & mConfig.visible_categories) != 0u) {
            EnsureVisibleForActiveTicker();
        }
        return id;
    }

    void ClearLive(double now_sec = -1.0) {
        GetFeed().ClearLive(ResolveXplmTime(now_sec));
        SyncVisibility(now_sec);
    }

    void ClearHistory() {
        GetFeed().ClearHistory();
        SyncVisibility();
    }

    bool HasLiveItems(double now_sec = -1.0) const {
        return GetFeed().HasLiveItems(mConfig.visible_categories, ResolveXplmTime(now_sec));
    }

    size_t LiveCount(double now_sec = -1.0) const {
        return GetFeed().LiveCount(mConfig.visible_categories, ResolveXplmTime(now_sec));
    }

    size_t HistoryCount() const {
        return GetFeed().HistoryCount();
    }

#if defined(IMGEE_TICKER_PAUSE_BUTTON_DEFINED)
    void SetPaused(bool paused) {
        GetFeed().SetPaused(paused);
    }

    bool IsPaused() const {
        return GetFeed().IsPaused();
    }

    void TogglePaused() {
        GetFeed().TogglePaused();
    }

    size_t PausedNewCount() const {
        return GetFeed().PausedNewCount();
    }
#endif

    void SyncVisibility(double now_sec = -1.0) {
        const bool active = mPlacementPreview || mHistoryLogOpen || HasLiveItems(now_sec);
        if (active) {
            EnsureVisibleForActiveTicker();
        } else if (GetVisible()) {
            if (!IsInVR() || !mVrPersistentIdle) {
                SetVisible(false);
            }
        }
    }

protected:
    void onMoveEnd(bool committed) override {
        if (committed && !IsInVR() && !IsPoppedOut()) {
            mHasUserPlaced2D = true;
            CaptureUserPlacedAnchorPos();
            if (mOnPositionChanged) {
                mOnPositionChanged(mUserPlacedAnchorX, mUserPlacedAnchorY);
            }
            MarkUserStateDirty();
        }
    }

    ImGuiWindowFlags_ beforeBegin() override {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoNav |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoBringToFrontOnFocus;
        if (!mAllowRightDragMove && !mPlacementPreview && !mHistoryLogOpen) {
            flags |= ImGuiWindowFlags_NoMove;
        }
        return static_cast<ImGuiWindowFlags_>(flags);
    }

    void buildInterface() override {
        const double now = ResolveXplmTime(-1.0);

        if (mPlacementPreview) {
            BuildPlacementPreviewCard();
            return;
        }

        if (mHistoryLogOpen) {
            BuildHistoryLogDrawer();
            return;
        }

        ImGui::TickerFeed& feed = GetFeed();
        const double evalNow =
#if defined(IMGEE_TICKER_CONFIG_BUTTON_DEFINED)
            now;
#else
            (mQuickConfigOpen && mQuickConfigFrozenNow >= 0.0) ? mQuickConfigFrozenNow : now;
#endif
        if (!feed.HasLiveItems(mConfig.visible_categories, evalNow)) {
            mQuickConfigOpen = false;
            ClearWindowDragArea();
            if (!IsInVR() || !mVrPersistentIdle) {
                SetVisible(false);
            }
            return; // 0 vertices / 0 Panel Graphics draw calls when idle
        }

        // Ctrl/Cmd + MouseWheel live zoom (2D hovered; bare wheel never touches zoom)
        if (mAllowUserQuickConfig && !IsInVR() && !IsWindowMoving() &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows))
        {
            ImGuiIO& io = ImGui::GetIO();
            if (io.MouseWheel != 0.0f) {
                bool isLive = false;
                const XPLMKeyFlags mods = ImgWindow::GetModifierKeys(&isLive);
                const bool ctrlDown = ((mods & xplm_ControlFlag) != 0) || (!isLive && (io.KeyCtrl || io.KeySuper));
                const bool altDown  = ((mods & xplm_OptionAltFlag) != 0) || (!isLive && io.KeyAlt);
                if (ctrlDown && !altDown) {
                    NotifyHostWheelGesture(true, false);
#if defined(IMGUI_TOOLTIP_EXT_READY)
                    ImGui::TimedTooltip::ClearActiveTooltip();
#endif
                    StepTickerZoom((io.MouseWheel > 0.0f) ? 1 : -1);
                    io.MouseWheel = 0.0f;
                }
            }
        }

        // Crisp stationary 2D right-click (0px travel; any right-drag >= 1px sets
        // DidRightButtonDrag() and is ALWAYS a move, never a right-click) toggles
        // the inline Quick-Config strip cleanly on and off.
        if (mAllowUserQuickConfig && !IsInVR() && !IsWindowMoving() &&
            !DidRightButtonDrag() &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
            ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        {
            SetQuickConfigOpen(!mQuickConfigOpen);
        }

        ImGui::TickerConfig renderCfg = mConfig;
        const bool wantWholeCardLeftDrag = mAllowLeftDragHandle && !mQuickConfigOpen && !IsInVR() && !IsPoppedOut();
        if (wantWholeCardLeftDrag) {
            SetWindowDragArea(0, 0, INT_MAX, INT_MAX);
        } else {
            ClearWindowDragArea();
        }
#if defined(IMGEE_TICKER_DRAG_HANDLE_DEFINED)
        // Whole-card click-vs-drag (5px threshold) eliminates the faux top drag pill bar.
        renderCfg.show_drag_handle = false;
#endif
#if defined(IMGEE_TICKER_CONFIG_BUTTON_DEFINED)
        renderCfg.show_config_button = mAllowUserQuickConfig;
        renderCfg.config_open        = mQuickConfigOpen;
#endif

        // Place Quick-Config strip flush against the ANCHORED edge (below bottom-anchored tickers,
        // above top-anchored tickers) with zero gap and exact edge-to-edge width matching.
        const bool  anchoredBottom = mHasUserPlaced2D ? (mUserPlacedAnchorYFrac >= 0.5f) : (mScreenAnchor.y >= 0.5f);
        const bool  stripOnTop     = mQuickConfigOpen && !anchoredBottom;
        const float minStripW      = mQuickConfigOpen ? CalcQuickConfigMinWidth() : 0.0f;
#if defined(IMGEE_TICKER_MIN_WIDTH_DEFINED)
        if (mQuickConfigOpen && minStripW > 1.0f) {
            const float effScale = (std::max)(0.25f, renderCfg.zoom_scale);
            renderCfg.min_width  = (std::max)(renderCfg.min_width, minStripW / effScale);
        }
#endif

        const ImVec2 stackOrigin = ImGui::GetCursorScreenPos();
        ImVec2 stripSz(0.0f, 0.0f);
        if (stripOnTop) {
            const float topTargetW = (mLastCardW > 1.0f)
                ? (std::max)(minStripW, mLastCardW)
                : (std::max)(minStripW, static_cast<float>(mLastWrapW) - 2.0f);
            stripSz = BuildQuickConfigStrip(topTargetW);
            ImGui::SetCursorScreenPos(ImVec2(stackOrigin.x, stackOrigin.y + stripSz.y));
        }

        const ImVec2 measured = feed.RenderOverlay(renderCfg, evalNow, nullptr);
        if (measured.x > 1.0f) {
            mLastCardW = measured.x;
        } else if (stripOnTop) {
            // Submit a zero-size item after SetCursorScreenPos so ImGui v1.92 never warns.
            ImGui::Dummy(ImVec2(0.0f, 0.0f));
        }

#if defined(IMGEE_TICKER_CONFIG_BUTTON_DEFINED)
        if (mAllowUserQuickConfig && feed.WasConfigClicked()) {
            SetQuickConfigOpen(!mQuickConfigOpen);
        }
#endif

        if (mOpenHistoryOnStripClick && feed.WasStripClicked()) {
            mQuickConfigOpen = false;
            SetHistoryLogOpen(true);
            return;
        }

        // If [X] or TTL expiry cleared the live feed during RenderOverlay(), hide immediately
        // BEFORE drawing any bottom strip or shrink-wrapping so no 1-frame sweep-off occurs.
        if (!feed.HasLiveItems(mConfig.visible_categories, evalNow)) {
            mQuickConfigOpen = false;
            if (!IsInVR() || !mVrPersistentIdle) {
                ClearWindowDragArea();
                SetVisible(false);
            }
            return;
        }

        if (mQuickConfigOpen && !stripOnTop) {
            ImGui::SetCursorScreenPos(ImVec2(stackOrigin.x, stackOrigin.y + measured.y));
            stripSz = BuildQuickConfigStrip((std::max)(minStripW, measured.x));
        }

        ImVec2 totalMeasured = measured;
        if (mQuickConfigOpen && stripSz.x > 1.0f && stripSz.y > 1.0f) {
            totalMeasured.x = (std::max)(measured.x, stripSz.x);
            totalMeasured.y = measured.y + stripSz.y;
        }
        if (totalMeasured.x > 1.0f && totalMeasured.y > 1.0f) {
            ShrinkWrapToMeasured(totalMeasured);
        }
    }

private:
    static double ResolveXplmTime(double now_sec) {
        return (now_sec >= 0.0) ? now_sec : static_cast<double>(XPLMGetElapsedTime());
    }

    static WindowGeometry InitialGeom(WindowAnchor anchor, int w, int h, int marginX, int marginY) {
        int monL = 0, monT = 1080, monR = 1920, monB = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&monL, &monT, &monR, &monB);
        if (monR <= monL || monT <= monB) {
            monL = 0; monB = 0; monR = 1920; monT = 1080;
        }
        const int topClear = (anchor.y <= 0.1f) ? (ImgWindow::GetTopMenuBarMargin() + marginY) : marginY;
        const int availW   = (std::max)(w, (monR - monL) - 2 * marginX);
        const int availH   = (std::max)(h, (monT - monB) - topClear - marginY);
        const int left     = monL + marginX + static_cast<int>(std::lround(static_cast<double>(availW - w) * static_cast<double>(anchor.x)));
        const int top      = (monT - topClear) - static_cast<int>(std::lround(static_cast<double>(availH - h) * static_cast<double>(anchor.y)));
        return WindowGeometry(left, top, left + w, top - h);
    }

    void GetCurrentWindowSize(int& outW, int& outH) const {
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        outW = (r > l) ? (r - l) : 420;
        outH = (t > b) ? (t - b) : 44;
    }

    void PositionAtScreenAnchor(int w, int h) {
        const int topMargin = (mAvoidTopMenuBar && mScreenAnchor.y <= 0.1f)
            ? (ImgWindow::GetTopMenuBarMargin() + mMarginY)
            : mMarginY;
        int monL = 0, monT = 1080, monR = 1920, monB = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&monL, &monT, &monR, &monB);
        if (monR <= monL || monT <= monB) {
            monL = 0; monB = 0; monR = 1920; monT = 1080;
        }
        const int availW = (std::max)(w, (monR - monL) - 2 * mMarginX);
        const int availH = (std::max)(h, (monT - monB) - topMargin - mMarginY);
        const int left   = monL + mMarginX + static_cast<int>(std::lround(static_cast<double>(availW - w) * static_cast<double>(mScreenAnchor.x)));
        const int top    = (monT - topMargin) - static_cast<int>(std::lround(static_cast<double>(availH - h) * static_cast<double>(mScreenAnchor.y)));
        SetWindowGeometry(left, top, left + w, top - h);
    }

    static void QueryMonitorBoundsAtPoint(int px, int py, int& outL, int& outT, int& outR, int& outB) {
        const std::vector<MonitorBounds> mons = ImgWindow::GetAllMonitorsGlobal();
        for (const auto& m : mons) {
            if (m.right > m.left && m.top > m.bottom &&
                px >= m.left && px <= m.right && py >= m.bottom && py <= m.top)
            {
                outL = m.left; outT = m.top; outR = m.right; outB = m.bottom;
                return;
            }
        }
        ImgWindow::GetMainMonitorBoundsGlobal(&outL, &outT, &outR, &outB);
        if (outR <= outL || outT <= outB) {
            XPLMGetScreenBoundsGlobal(&outL, &outT, &outR, &outB);
        }
        if (outR <= outL || outT <= outB) {
            outL = 0; outB = 0; outR = 1920; outT = 1080;
        }
    }

    void UpdateUserAnchorPolicy(int cx, int cy) {
        int monL = 0, monT = 1080, monR = 1920, monB = 0;
        QueryMonitorBoundsAtPoint(cx, cy, monL, monT, monR, monB);
        const int monW   = (std::max)(1, monR - monL);
        const int third1 = monL + monW / 3;
        const int third2 = monL + (monW * 2) / 3;
        if (cx < third1) {
            mUserPlacedAnchorXFrac = 0.0f;
        } else if (cx > third2) {
            mUserPlacedAnchorXFrac = 1.0f;
        } else {
            mUserPlacedAnchorXFrac = 0.5f;
        }

        const int monMidY = monB + (monT - monB) / 2;
        if (cy < monMidY) {
            mUserPlacedAnchorYFrac   = 1.0f;
            mConfig.newest_at_bottom = true;
        } else {
            mUserPlacedAnchorYFrac   = 0.0f;
            mConfig.newest_at_bottom = false;
        }
        SetWindowAnchor(WindowAnchor{mUserPlacedAnchorXFrac, mUserPlacedAnchorYFrac});
    }

    void ClampTopAgainstMainMenuBar(int left, int w, int& top) const {
        if (!mAvoidTopMenuBar) return;
        int monL = 0, monT = 1080, monR = 1920, monB = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&monL, &monT, &monR, &monB);
        if (monR > monL && monT > monB && left < monR && (left + w) > monL) {
            const int maxTop = monT - ImgWindow::GetTopMenuBarMargin();
            if (top > maxTop) {
                top = maxTop;
            }
        }
    }

    void CaptureUserPlacedAnchorPos() {
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        const int w = (r > l) ? (r - l) : 420;
        const int h = (t > b) ? (t - b) : 44;

        int clampedTop = t;
        ClampTopAgainstMainMenuBar(l, w, clampedTop);
        if (clampedTop != t) {
            t = clampedTop;
            b = t - h;
            SetWindowGeometry(l, t, l + w, b);
        }

        const int cx = l + w / 2;
        const int cy = b + h / 2;
        UpdateUserAnchorPolicy(cx, cy);

        mUserPlacedAnchorX = l + static_cast<int>(std::lround(static_cast<double>(w) * static_cast<double>(mUserPlacedAnchorXFrac)));
        mUserPlacedAnchorY = t - static_cast<int>(std::lround(static_cast<double>(h) * static_cast<double>(mUserPlacedAnchorYFrac)));
    }

    void PositionAtUserAnchor(int w, int h) {
        int left = mUserPlacedAnchorX - static_cast<int>(std::lround(static_cast<double>(w) * static_cast<double>(mUserPlacedAnchorXFrac)));
        int top  = mUserPlacedAnchorY + static_cast<int>(std::lround(static_cast<double>(h) * static_cast<double>(mUserPlacedAnchorYFrac)));

        int monL = 0, monT = 1080, monR = 1920, monB = 0;
        QueryMonitorBoundsAtPoint(mUserPlacedAnchorX, mUserPlacedAnchorY, monL, monT, monR, monB);
        if (monR > monL && monT > monB) {
            if (left < monL) left = monL;
            if (left + w > monR) left = (std::max)(monL, monR - w);
            if (top > monT) top = monT;
            if (top - h < monB) top = (std::min)(monT, monB + h);
        }
        ClampTopAgainstMainMenuBar(left, w, top);
        SetWindowGeometry(left, top, left + w, top - h);
    }

    void EnsureVisibleForActiveTicker() {
        if (!GetVisible()) {
            if (!IsInVR() && !IsPoppedOut()) {
                int curW = (mLastWrapW > 0) ? mLastWrapW : static_cast<int>(std::ceil((std::min)(mConfig.max_width, 480.0f)));
                int curH = (mLastWrapH > 0) ? mLastWrapH : 44;
                if (mHasUserPlaced2D) {
                    PositionAtUserAnchor(curW, curH);
                } else {
                    PositionAtScreenAnchor(curW, curH);
                }
            }
            SetVisible(true);
        }
    }

    void ShrinkWrapToMeasured(const ImVec2& measured) {
        if (IsWindowMoving()) {
            return; // Never snap back to the pre-drag anchor while user is actively dragging
        }
        const int targetW = (std::max)(160, static_cast<int>(std::ceil(measured.x)) + 2);
        const int targetH = (std::max)(28,  static_cast<int>(std::ceil(measured.y)) + 2);
        if (std::abs(targetW - mLastWrapW) <= 1 && std::abs(targetH - mLastWrapH) <= 1) {
            return;
        }
        mLastWrapW = targetW;
        mLastWrapH = targetH;
        if (!IsInVR() && !IsPoppedOut()) {
            if (mHasUserPlaced2D) {
                PositionAtUserAnchor(targetW, targetH);
            } else {
                PositionAtScreenAnchor(targetW, targetH);
            }
        } else if (IsInVR()) {
            SetWindowGeometryVR(targetW, targetH);
        }
    }

    void BuildHistoryLogDrawer() {
        const float drawerW = (std::max)(360.0f, (std::min)(mConfig.max_width, 620.0f));
        const float drawerH = 300.0f;
        ShrinkWrapToMeasured(ImVec2(drawerW, drawerH));

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.12f, 0.16f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border,  ImVec4(0.32f, 0.42f, 0.56f, 0.95f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19140)
        ImGui::BeginChild("##img_ticker_history_drawer", ImVec2(drawerW, drawerH), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        ImGui::BeginChild("##img_ticker_history_drawer", ImVec2(drawerW, drawerH), ImGuiChildFlags_Border,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##img_ticker_history_drawer", ImVec2(drawerW, drawerH), true,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
        const float headerTop = ImGui::GetCursorPosY();
        ImGui::TextUnformatted(mHistoryTitle.c_str());
        const float closeBtnW = 56.0f;
        const float availR = ImGui::GetWindowContentRegionMax().x;
        ImGui::SameLine((std::max)(120.0f, availR - closeBtnW));
        bool wantClose = ImGui::SmallButton("Close##img_ticker_hist_close");
        const float headerBot = ImGui::GetCursorPosY();
        if (!IsInVR() && !IsPoppedOut()) {
            SetWindowDragArea(8, static_cast<int>(headerTop), static_cast<int>((std::max)(80.0f, availR - closeBtnW - 8.0f)), static_cast<int>(headerBot));
        } else {
            ClearWindowDragArea();
        }
        ImGui::Separator();

        std::vector<const char*> catPtrs;
        catPtrs.reserve(mHistoryCategoryNames.size());
        for (const auto& s : mHistoryCategoryNames) {
            catPtrs.push_back(s.c_str());
        }
        GetFeed().RenderHistoryLog(
            mConfig,
            catPtrs.empty() ? nullptr : &mHistoryCategoryFilter,
            catPtrs.empty() ? nullptr : catPtrs.data(),
            static_cast<int>(catPtrs.size()));

        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);

        if (wantClose || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            DeferSafeAction([this]() { SetHistoryLogOpen(false); });
        }
    }

    void StepTickerZoom(int dir) {
        const float oldZoom = mConfig.zoom_scale;
        float newZoom = std::round((oldZoom + dir * 0.05f) * 20.0f) * 0.05f;
        newZoom = (std::max)(0.60f, (std::min)(2.00f, newZoom));
        if (std::fabs(newZoom - oldZoom) > 0.001f) {
            if (std::fabs(newZoom - 1.0f) > 0.001f) {
                mPrevZoomScale = newZoom;
            }
            mConfig.zoom_scale = newZoom;
            MarkUserStateDirty();
        }
    }

    void DrawCompactZoomStepper(const char* idPrefix) {
        char btnId[48];
        std::snprintf(btnId, sizeof(btnId), "-##%s_zm", idPrefix);
        if (ImGui::SmallButton(btnId)) {
            StepTickerZoom(-1);
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Shrink ticker size by **5%%**");
#endif
        ImGui::SameLine(0.0f, 3.0f);
        char pctBuf[48];
        const int pct = static_cast<int>(std::lround(mConfig.zoom_scale * 100.0f));
        const int prevPct = static_cast<int>(std::lround(mPrevZoomScale * 100.0f));
        std::snprintf(pctBuf, sizeof(pctBuf), "%d%%###%s_zr", pct, idPrefix);
        if (ImGui::SmallButton(pctBuf)) {
            if (std::fabs(mConfig.zoom_scale - 1.0f) > 0.001f) {
                mPrevZoomScale = mConfig.zoom_scale;
                mConfig.zoom_scale = 1.0f;
                MarkUserStateDirty();
            } else if (std::fabs(mPrevZoomScale - 1.0f) > 0.001f) {
                mConfig.zoom_scale = mPrevZoomScale;
                MarkUserStateDirty();
            }
            mZoomTooltipSettleFrames = 3;
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
        if (ImGui::IsItemHovered()) {
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeNS);
#endif
            if (ImGui::GetIO().MouseWheel != 0.0f) {
                StepTickerZoom((ImGui::GetIO().MouseWheel > 0.0f) ? 1 : -1);
                mZoomTooltipSettleFrames = 3;
#if defined(IMGUI_TOOLTIP_EXT_READY)
                ImGui::TimedTooltip::MarkItemInteracted();
#endif
                ImGui::GetIO().MouseWheel = 0.0f;
            }
        }
        if (mZoomTooltipSettleFrames > 0) {
            --mZoomTooltipSettleFrames;
#if defined(IMGUI_TOOLTIP_EXT_READY)
            // Keep dismissed_until_unhover latched across the 1-2 ShrinkWrapToMeasured()
            // resize settle frames so a shifting strip never clears the suppression latch.
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGUI_TOOLTIP_EXT_READY)
        // Keep tooltip copy invariant across zoom percentage numbers (the button label
        // already shows the live %) so every wheel notch preserves the 5s cooldown hash.
        if (pct != 100) {
            ImGui::TimedTooltip::TextMD("Ticker size -- scroll wheel to adjust, or click to reset to **100%%**");
        } else if (prevPct != 100) {
            ImGui::TimedTooltip::TextMD("Ticker size -- scroll wheel to adjust, or click to restore previous size");
        } else {
            ImGui::TimedTooltip::TextMD("Ticker size -- scroll wheel to adjust");
        }
#endif
        ImGui::SameLine(0.0f, 3.0f);
        std::snprintf(btnId, sizeof(btnId), "+##%s_zp", idPrefix);
        if (ImGui::SmallButton(btnId)) {
            StepTickerZoom(1);
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Enlarge ticker size by **5%%**");
#endif
    }

    float CalcQuickConfigMinWidth() const {
        ImFont* regFont = nullptr;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        regFont = ImGui::GetFont(ImGui::ImFontRole::Regular);
        if (regFont) {
            ImGui::ImGeeCompat::PushFont(regFont);
        }
#endif
        const float padX = 7.0f;
        const float fpx  = 10.0f; // FramePadding.x = 5.0f * 2
        const bool showResetPos = !IsInVR() && !IsPoppedOut();
        const float contentW = ImGui::CalcTextSize("Size").x + 4.0f
                             + (ImGui::CalcTextSize("-").x + fpx) + 3.0f
                             + (ImGui::CalcTextSize("200%").x + fpx) + 3.0f
                             + (ImGui::CalcTextSize("+").x + fpx)
                             + (showResetPos ? (7.0f + ImGui::CalcTextSize("Reset Pos").x + fpx) : 0.0f)
                             + 5.0f + (ImGui::CalcTextSize("History").x + fpx)
                             + 5.0f + (ImGui::CalcTextSize("Clear").x + fpx)
                             + 5.0f + (ImGui::CalcTextSize("Done").x + fpx);
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (regFont) {
            ImGui::PopFont();
        }
#endif
        return std::ceil(contentW + padX * 2.0f + 4.0f);
    }

    ImVec2 BuildQuickConfigStrip(float targetW) {
        ImFont* regFont = nullptr;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        regFont = ImGui::GetFont(ImGui::ImFontRole::Regular);
        if (regFont) {
            ImGui::ImGeeCompat::PushFont(regFont);
        }
#endif
        const float padX = 7.0f;
        const float padY = 4.0f;
        const bool showResetPos = !IsInVR() && !IsPoppedOut();
        const float minStripW = CalcQuickConfigMinWidth();
        const float stripW    = (std::max)(targetW, minStripW);
        const float stripH    = std::ceil(ImGui::GetTextLineHeight() + 4.0f + padY * 2.0f + 2.0f);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.11f, 0.14f, 0.20f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border,  ImVec4(0.35f, 0.65f, 0.98f, 0.92f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5.0f, 0.0f));

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19140)
        ImGui::BeginChild("##img_ticker_qcfg", ImVec2(stripW, stripH), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        ImGui::BeginChild("##img_ticker_qcfg", ImVec2(stripW, stripH), ImGuiChildFlags_Border,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##img_ticker_qcfg", ImVec2(stripW, stripH), true,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Size");
        ImGui::SameLine(0.0f, 4.0f);
        DrawCompactZoomStepper("kq");

        if (showResetPos) {
            ImGui::SameLine(0.0f, 7.0f);
            if (ImGui::SmallButton("Reset Pos##kq_rpos")) {
                ResetToScreenAnchor();
                MarkUserStateDirty();
#if defined(IMGUI_TOOLTIP_EXT_READY)
                ImGui::TimedTooltip::MarkItemInteracted();
#endif
            }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
            if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::TextMD("Snap ticker back to its default screen anchor position");
#endif
        }

        ImGui::SameLine(0.0f, 5.0f);
        bool wantHistory = ImGui::SmallButton("History##kq_hist");
        if (wantHistory) {
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Open the searchable ticker history log");
#endif

        ImGui::SameLine(0.0f, 5.0f);
        bool wantClear = ImGui::SmallButton("Clear##kq_clr");
        if (wantClear) {
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Clear live ticker items *(history is preserved)*");
#endif

        ImGui::SameLine(0.0f, 5.0f);
        bool wantDone = ImGui::SmallButton("Done##kq_done");
        if (wantDone) {
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Close this toolbar and resume the ticker\n*Tip: press Esc or right-click anytime*");
#endif

        const ImVec2 actualSz = ImGui::GetWindowSize();
        ImGui::EndChild();
        ImGui::PopStyleVar(5);
        ImGui::PopStyleColor(2);
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (regFont) {
            ImGui::PopFont();
        }
#endif

        if (wantHistory) {
            mQuickConfigOpen = false;
            DeferSafeAction([this]() { SetHistoryLogOpen(true); });
        } else if (wantClear) {
            mQuickConfigOpen = false;
            DeferSafeAction([this]() { ClearLive(); });
        } else if (wantDone || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            mQuickConfigOpen = false;
        }
        return actualSz;
    }

    void BuildPlacementPreviewCard() {
        const float cardW = (std::max)(340.0f, (std::min)(mConfig.max_width, 460.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.11f, 0.14f, 0.20f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border,  ImVec4(0.35f, 0.65f, 0.98f, 1.00f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19140)
        const ImGuiChildFlags cflags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY;
        ImGui::BeginChild("##img_ticker_preview", ImVec2(cardW, 0.0f), cflags,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        const ImGuiChildFlags cflags = ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY;
        ImGui::BeginChild("##img_ticker_preview", ImVec2(cardW, 0.0f), cflags,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##img_ticker_preview", ImVec2(cardW, 108.0f), true,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
        ImGui::TextColored(ImVec4(0.45f, 0.78f, 1.0f, 1.0f), "%s", mPreviewTitle.c_str());
        ImGui::TextWrapped("%s", mPreviewBody.c_str());
        ImGui::Spacing();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Size:");
        ImGui::SameLine(0.0f, 4.0f);
        DrawCompactZoomStepper("kp");
        ImGui::SameLine(0.0f, 12.0f);
        const bool wantClosePreview = ImGui::Button("Done##img_ticker_preview_done");
        const ImVec2 sz = ImGui::GetWindowSize();
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
        if (wantClosePreview) {
            DeferSafeAction([this]() { SetPlacementPreview(false); });
        } else if (sz.x > 1.0f && sz.y > 1.0f) {
            ShrinkWrapToMeasured(sz);
        }
    }

    ImGui::TickerFeed        mOwnedFeed;
    ImGui::TickerFeed*       mExternalFeed            = nullptr;
    ImGui::TickerConfig      mConfig;
    ImGuiContext*            mTickerImGuiContext      = nullptr;
    WindowAnchor             mScreenAnchor            = WindowAnchor::BottomCenter();
    int                      mMarginX                 = 24;
    int                      mMarginY                 = 24;
    bool                     mAvoidTopMenuBar         = true;
    bool                     mAllowRightDragMove      = true;
    bool                     mAllowLeftDragHandle     = true;
    bool                     mAllowUserQuickConfig    = true;
    bool                     mQuickConfigOpen         = false;
    double                   mQuickConfigFrozenNow    = -1.0;
    bool                     mVrPersistentIdle        = false;
    bool                     mHasUserPlaced2D         = false;
    float                    mUserPlacedAnchorXFrac   = 0.5f;
    float                    mUserPlacedAnchorYFrac   = 1.0f;
    int                      mUserPlacedAnchorX       = 0;
    int                      mUserPlacedAnchorY       = 0;
    bool                     mPlacementPreview        = false;
    bool                     mOpenHistoryOnStripClick = true;
    bool                     mHistoryLogOpen          = false;
    uint32_t                 mHistoryCategoryFilter   = 0xFFFFFFFFu;
    int                      mLastWrapW               = 0;
    int                      mLastWrapH               = 0;
    float                    mLastCardW               = 0.0f;
    float                    mPrevZoomScale           = 1.0f;
    int                      mZoomTooltipSettleFrames = 0;
    std::string              mHistoryTitle            = "Ticker History";
    std::vector<std::string> mHistoryCategoryNames;
    std::string              mPreviewTitle;
    std::string              mPreviewBody;
    std::function<void(int, int)> mOnPositionChanged;
};

#endif // IMGUI_TICKER_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGTICKERWINDOW_H
