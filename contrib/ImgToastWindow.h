// ============================================================================
// ImgWindow Contrib: Layer-3 Toast ("Growl") Alert Host (ImgToastWindow.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Purely additive Layer-3 X-Plane host connecting:
//   - Layer 1: Core ImgWindow (xplm_WindowLayerFloatingWindows +
//              xplm_WindowDecorationNone + WindowAnchor + ResizeAnchored()
//              shrink-wrap; universal Panel Graphics on XP 12.4.4+ and OpenGL
//              fallback on older simulators)
//   - Layer 2: Standalone ImGee ToastManager (ImGui::ToastManager,
//              ToastRequest, ToastConfig, ToastSeverity -- priority gating,
//              wall-clock TTL, hover-to-pause, explicit [X] Dismiss vs. body
//              Consume, opaque-backdrop default)
//
// Features:
//   - Per-plugin instance (zero global singletons; zero edits to core ImgWindow)
//   - FloatingWindows Z-order so urgent alerts render cleanly above settings
//     panels, while tightly shrink-wrapping to the active toast card so pixels
//     outside the alert stay 100% click-through & wheel-through
//   - 2D auto-show on Post() and auto-hide when idle (literal 0.00 ms idle cost)
//   - Monitor-anchor positioning (TopCenter default with automatic Main Monitor
//     top menu-bar clearance) + user drag-to-reposition in Placement Preview mode
//   - Clean VR auto-hide when idle by default (mVrPersistentIdle = false):
//     verified on Valve Index that X-Plane's VR compositor still ray-hits/shows
//     invisible ghost quads for visible 0-vertex VR windows, so hiding via
//     SetVisible(false) keeps the cockpit unobstructed while SetVrPersistentIdle(true)
//     remains available as an opt-in for always-on streams
//   - Unified XPLMGetElapsedTime() clock across off-frame flight-loop Post()
//     calls and on-frame Render() ticks
//
// Core ImgWindow.h remains 100% decoupled from ImGee -- include this header
// only in translation units that opt into ImgToastWindow.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGTOASTWINDOW_H
#define IMGWINDOW_CONTRIB_IMGTOASTWINDOW_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "../ImgWindow.h"
#include "imgee.h"

#if defined(IMGUI_TOAST_H)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "XPLMProcessing.h"

class ImgToastWindow : public ImgWindow {
public:
    /** Constructs a compact, chromeless floating toast host window on
     *  xplm_WindowLayerFloatingWindows (Panel Graphics on XP 12.4.4+, OpenGL
     *  fallback on older sims). Starts hidden until Post() or SetPlacementPreview(true).
     *
     *  @param debugTitle       Internal XPLM title (never shown on screen).
     *  @param anchor           Normalized screen/window anchor (default TopCenter).
     *  @param externalManager  Optional caller-owned ToastManager (nullptr = owned internally). */
    explicit ImgToastWindow(
        const std::string& debugTitle = "ImgToastWindow",
        WindowAnchor anchor = WindowAnchor::TopCenter(),
        ImGui::ToastManager* externalManager = nullptr)
        : ImgWindow(
            InitialGeom(anchor, 320, 72, 20, 16),
            xplm_WindowDecorationNone,
            xplm_WindowLayerFloatingWindows,
            true)
        , mExternalManager(externalManager)
        , mScreenAnchor(anchor)
        , mUserPlacedAnchorXFrac(anchor.x)
        , mUserPlacedAnchorYFrac(anchor.y)
    {
        mConfig.grow_upward = (anchor.y >= 0.9f);
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        mToastImGuiContext = GetImGuiContext();
        SetWindowTitle(debugTitle);
        SetWindowAnchor(anchor);
        SetWindowResizingLimits(160, 36, 960, 720);
        // Allow occlusion-safe hover-to-pause even while another floating settings
        // window has focus (gated strictly by X-Plane's HandleCursorFuncCB).
        SetAllowUnfocusedHover(true);
        // Click-vs-drag discrimination (5px threshold): crisp clicks (<= 5px) trigger
        // [X] Dismiss or body Consume() on MouseUp, while drags (> 5px) anywhere on the
        // card reposition the toast with ResizeAll cursor and cancel Consume() cleanly.
        SetMoveDragThreshold(5);
        ClearWindowDragArea();
        // Ephemeral alerts (and VR-Hold pinned toasts) follow VR teleports by default.
        SetVrFollowOnTeleport(true);

        if (mToastImGuiContext) {
            ImGui::SetCurrentContext(mToastImGuiContext);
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

    ~ImgToastWindow() override = default;

    // --- Accessors ---
    ImGui::ToastManager&       GetManager()       { return mExternalManager ? *mExternalManager : mOwnedManager; }
    const ImGui::ToastManager& GetManager() const { return mExternalManager ? *mExternalManager : mOwnedManager; }

    ImGui::ToastConfig&        GetConfig()        { return mConfig; }
    const ImGui::ToastConfig&  GetConfig() const  { return mConfig; }

    ImGuiContext* GetToastImGuiContext() const    { return mToastImGuiContext; }

    /** Applies a style/theme callback inside this toast window's ImGuiContext
     *  while preserving transparent outer chrome (WindowBg.w = 0, zero padding)
     *  and restoring the caller's previous ImGuiContext cleanly. */
    template <typename Fn>
    void WithToastContext(Fn&& fn) {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mToastImGuiContext) {
            ImGui::SetCurrentContext(mToastImGuiContext);
        }
        fn();
        if (mToastImGuiContext) {
            ImGuiStyle& style = ImGui::GetStyle();
            style.WindowPadding    = ImVec2(0.0f, 0.0f);
            style.WindowBorderSize = 0.0f;
            style.WindowRounding   = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 0.0f;
        }
        ImGui::SetCurrentContext(prevCtx);
    }

    // --- Anchor & Positioning Policy ---
    /** Configures the 2D screen anchor and edge margins (boxels). Automatically
     *  clears X-Plane's top menu bar when top-anchored (anchor.y <= 0.1f) and
     *  sets ToastConfig::grow_upward = true when bottom-anchored (anchor.y >= 0.9f). */
    void SetScreenAnchor(WindowAnchor anchor, int marginX = 20, int marginY = 16) {
        mScreenAnchor          = anchor;
        mUserPlacedAnchorXFrac = anchor.x;
        mUserPlacedAnchorYFrac = anchor.y;
        mMarginX               = (marginX >= 0) ? marginX : 0;
        mMarginY               = (marginY >= 0) ? marginY : 0;
        mHasUserPlaced2D       = false;
        mConfig.grow_upward    = (anchor.y >= 0.9f);
        SetWindowAnchor(anchor);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = 320, curH = 72;
            GetCurrentWindowSize(curW, curH);
            PositionAtScreenAnchor(curW, curH);
        }
    }

    WindowAnchor GetScreenAnchor() const { return mScreenAnchor; }

    /** Controls whether top-anchored 2D toasts add ImgWindow::GetTopMenuBarMargin()
     *  clearance (default: true). */
    void SetAvoidTopMenuBar(bool enable) { mAvoidTopMenuBar = enable; }
    bool GetAvoidTopMenuBar() const      { return mAvoidTopMenuBar; }

    /** Controls whether users can right-drag live 2D toasts anywhere on screen
     *  to reposition them (default: true). Left-click on the card body still
     *  triggers Consume() cleanly without accidental drags. */
    void SetAllowRightDragMove(bool enable) { mAllowRightDragMove = enable; }
    bool GetAllowRightDragMove() const      { return mAllowRightDragMove; }

    /** Controls whether live 2D toasts allow whole-card left-drag repositioning
     *  (with 5px click-vs-drag discrimination so crisp clicks still Consume/Dismiss
     *  cleanly on MouseUp, default: true). */
    void SetAllowLeftDragHandle(bool enable) {
        mAllowLeftDragHandle = enable;
        if (!enable && !mPlacementPreview) {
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

    /** Returns true if the user has dragged/parked the toast to a custom 2D position. */
    bool HasUserPlacedPosition() const { return mHasUserPlaced2D; }

    /** Retrieves the user's parked 2D anchor-pivot coordinates (in global XPLM boxels)
     *  for persistence across plugin sessions. Returns false if still using the
     *  default screen anchor. */
    bool GetUserPlacedPosition(int& outAnchorX, int& outAnchorY) const {
        if (!mHasUserPlaced2D) return false;
        outAnchorX = mUserPlacedAnchorX;
        outAnchorY = mUserPlacedAnchorY;
        return true;
    }

    /** Restores a persisted 2D anchor-pivot position (global XPLM boxels) so future
     *  alerts open at the user's preferred screen location (clamped safely on-screen,
     *  clearing X-Plane's top menu bar, and syncing vertical growth direction to the
     *  monitor half where the toast sits). */
    void SetUserPlacedPosition(int anchorX, int anchorY) {
        mUserPlacedAnchorX = anchorX;
        mUserPlacedAnchorY = anchorY;
        mHasUserPlaced2D   = true;
        UpdateUserAnchorPolicy(anchorX, anchorY);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = (mLastWrapW > 0) ? mLastWrapW : 320;
            int curH = (mLastWrapH > 0) ? mLastWrapH : 72;
            PositionAtUserAnchor(curW, curH);
            // Re-sync saved pivot if top menu-bar / screen clamping adjusted it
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

    /** Clears any user-dragged 2D position and snaps back to the configured screen anchor. */
    void ResetToScreenAnchor() {
        mHasUserPlaced2D       = false;
        mUserPlacedAnchorXFrac = mScreenAnchor.x;
        mUserPlacedAnchorYFrac = mScreenAnchor.y;
        mConfig.grow_upward    = (mScreenAnchor.y >= 0.9f);
        SetWindowAnchor(mScreenAnchor);
        if (!IsInVR() && !IsPoppedOut()) {
            int curW = (mLastWrapW > 0) ? mLastWrapW : 320;
            int curH = (mLastWrapH > 0) ? mLastWrapH : 72;
            PositionAtScreenAnchor(curW, curH);
        }
    }

    /** Optional callback invoked whenever the user finishes dragging the 2D toast
     *  to a new parked position (receives global XPLM anchorX, anchorY). */
    void SetOnPositionChangedCallback(std::function<void(int, int)> cb) {
        mOnPositionChanged = std::move(cb);
    }

    // --- Unified Persistence Codec (Position + Anchor + ToastConfig Prefs) ---
    /** Exports 2D user-placed pivot, screen anchor, margins, VR persistent-idle
     *  flag, and user-facing ToastConfig preferences as a single newline-free ASCII
     *  key=value; string (zero-alloc fixed-buffer overload for static buffers). */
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
#if defined(IMGEE_TOAST_SERIALIZE_DEFINED)
        char cfgBuf[192];
        const size_t cn = ImGui::SerializeToastConfig(mConfig, cfgBuf, sizeof(cfgBuf));
        if (cn > 0) {
            appendStr(";", 1);
            appendStr(cfgBuf, cn);
        }
#else
        n = std::snprintf(
            tmp, sizeof(tmp),
            ";zoom=%.2f;max=%d;op=%d;pb=%d;gu=%d;pah=%d",
            static_cast<double>(mConfig.zoom_scale),
            mConfig.max_visible,
            mConfig.force_opaque_backdrop ? 1 : 0,
            mConfig.show_progress_bar ? 1 : 0,
            mConfig.grow_upward ? 1 : 0,
            mConfig.pause_all_on_hover ? 1 : 0);
        if (n > 0) appendStr(tmp, static_cast<size_t>(n));
#endif
        outBuf[pos] = '\0';
        return pos;
    }

    std::string ExportStateString() const {
        char buf[384];
        const size_t n = ExportStateString(buf, sizeof(buf));
        return std::string(buf, n);
    }

    /** Restores toast anchor, user-placed 2D position, and ToastConfig prefs from
     *  a string produced by ExportStateString() (silently ignoring unknown keys). */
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
                float ax = 0.5f, ay = 0.0f;
                if (std::sscanf(vbuf, "%f,%f", &ax, &ay) == 2) {
                    mScreenAnchor.x = (ax < 0.0f) ? 0.0f : ((ax > 1.0f) ? 1.0f : ax);
                    mScreenAnchor.y = (ay < 0.0f) ? 0.0f : ((ay > 1.0f) ? 1.0f : ay);
                    SetWindowAnchor(mScreenAnchor);
                    mConfig.grow_upward = (mScreenAnchor.y >= 0.9f);
                    parsedAny = true;
                }
            } else if (keyLen == 3 && std::strncmp(tokStart, "mar", 3) == 0) {
                int mx = 20, my = 16;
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
#if !defined(IMGEE_TOAST_SERIALIZE_DEFINED)
            else if (keyLen == 4 && std::strncmp(tokStart, "zoom", 4) == 0) {
                float zs = 1.0f;
                if (std::sscanf(vbuf, "%f", &zs) == 1 && zs >= 0.5f && zs <= 3.0f) { mConfig.zoom_scale = zs; parsedAny = true; }
            } else if (keyLen == 3 && std::strncmp(tokStart, "max", 3) == 0) {
                int mv = 1;
                if (std::sscanf(vbuf, "%d", &mv) == 1 && mv >= 1 && mv <= 10) { mConfig.max_visible = mv; parsedAny = true; }
            } else if (keyLen == 2 && std::strncmp(tokStart, "op", 2) == 0) {
                int op = 1;
                if (std::sscanf(vbuf, "%d", &op) == 1) { mConfig.force_opaque_backdrop = (op != 0); parsedAny = true; }
            } else if (keyLen == 2 && std::strncmp(tokStart, "pb", 2) == 0) {
                int pb = 1;
                if (std::sscanf(vbuf, "%d", &pb) == 1) { mConfig.show_progress_bar = (pb != 0); parsedAny = true; }
            } else if (keyLen == 2 && std::strncmp(tokStart, "gu", 2) == 0) {
                int gu = 0;
                if (std::sscanf(vbuf, "%d", &gu) == 1) { mConfig.grow_upward = (gu != 0); parsedAny = true; }
            } else if (keyLen == 3 && std::strncmp(tokStart, "pah", 3) == 0) {
                int pah = 1;
                if (std::sscanf(vbuf, "%d", &pah) == 1) { mConfig.pause_all_on_hover = (pah != 0); parsedAny = true; }
            }
#endif
        }
#if defined(IMGEE_TOAST_SERIALIZE_DEFINED)
        if (ImGui::DeserializeToastConfig(str, mConfig)) {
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
                int curW = (mLastWrapW > 0) ? mLastWrapW : 320;
                int curH = (mLastWrapH > 0) ? mLastWrapH : 72;
                PositionAtScreenAnchor(curW, curH);
            }
        }
        return parsedAny;
    }

    /** Controls VR persistent-idle behavior (default: false).
     *  When false (recommended), idle VR toasts call SetVisible(false) so X-Plane's
     *  VR compositor does not leave an invisible ghost quad / laser raycast box
     *  blocking cockpit switches behind the expired toast. Set true only if a plugin
     *  explicitly wants the VR window kept alive at 0 draw calls to retain 3D pose. */
    void SetVrPersistentIdle(bool enable) {
        mVrPersistentIdle = enable;
        if (!mVrPersistentIdle) {
            SyncVisibility();
        }
    }
    bool GetVrPersistentIdle() const      { return mVrPersistentIdle; }

    /** Enables or disables interactive Placement Preview mode (for plugin settings
     *  "Position Alerts" button): shows a sample draggable card in 2D or VR so the
     *  user can park alerts effortlessly without chasing a 4-second live toast. */
    void SetPlacementPreview(bool enable, const std::string& sampleTitle = "Alert Position Preview",
                             const std::string& sampleBody = "Drag to reposition alerts, then click Done.") {
        if (mPlacementPreview == enable) return;
        mPlacementPreview = enable;
        mPreviewTitle     = sampleTitle;
        mPreviewBody      = sampleBody;
        if (mPlacementPreview) {
            SetWindowDragArea(0, 0, INT_MAX, INT_MAX);
            if (!IsInVR() && !IsPoppedOut() && !mHasUserPlaced2D) {
                int curW = 320, curH = 84;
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

    // --- High-Level Toast Dispatch & Command-Bindable Actions ---
    /** Posts a toast using XPLMGetElapsedTime() and automatically reveals the
     *  host window if accepted (returns toast ID, or 0 if priority-gated). */
    uint64_t Post(ImGui::ToastRequest req, double now_sec = -1.0) {
        const double now = ResolveXplmTime(now_sec);
        const uint64_t id = GetManager().Post(std::move(req), now);
        if (id != 0) {
            EnsureVisibleForActiveAlert();
            if (!IsInVR()) {
                BringWindowToFront();
            }
        }
        return id;
    }

    bool HasActive(double now_sec = -1.0) const {
        return GetManager().HasActive(ResolveXplmTime(now_sec));
    }

    int ActiveCount(double now_sec = -1.0) const {
        return GetManager().ActiveCount(ResolveXplmTime(now_sec));
    }

    bool Dismiss(uint64_t id) {
        const bool ok = GetManager().Dismiss(id);
        SyncVisibility();
        return ok;
    }

    bool Consume(uint64_t id) {
        const bool ok = GetManager().Consume(id);
        SyncVisibility();
        return ok;
    }

    bool DismissActive() {
        const bool ok = GetManager().DismissActive();
        SyncVisibility();
        return ok;
    }

    bool ConsumeActive() {
        const bool ok = GetManager().ConsumeActive();
        SyncVisibility();
        return ok;
    }

    void DismissAll() {
        GetManager().DismissAll();
        SyncVisibility();
    }

    /** Reconciles window visibility with active toast / preview / VR state. */
    void SyncVisibility(double now_sec = -1.0) {
        const bool active = mPlacementPreview || HasActive(now_sec);
        if (active) {
            EnsureVisibleForActiveAlert();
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
        // Allow right-drag repositioning of live 2D toasts unless explicitly disabled
        // (left-click Consume() remains protected by ClearWindowDragArea() / grip-only rect).
        if (!mAllowRightDragMove && !mPlacementPreview) {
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

        ImGui::ToastManager& mgr = GetManager();
        const double evalNow =
#if defined(IMGEE_TOAST_CONFIG_BUTTON_DEFINED)
            now;
#else
            (mQuickConfigOpen && mQuickConfigFrozenNow >= 0.0) ? mQuickConfigFrozenNow : now;
#endif
        if (!mgr.HasActive(evalNow)) {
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
                    StepToastZoom((io.MouseWheel > 0.0f) ? 1 : -1);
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

        ImGui::ToastConfig renderCfg = mConfig;
        const bool wantWholeCardLeftDrag = mAllowLeftDragHandle && !mQuickConfigOpen && !IsInVR() && !IsPoppedOut();
        if (wantWholeCardLeftDrag) {
            SetWindowDragArea(0, 0, INT_MAX, INT_MAX);
        } else {
            ClearWindowDragArea();
        }
#if defined(IMGEE_TOAST_DRAG_HANDLE_DEFINED)
        // Whole-card click-vs-drag (5px threshold) eliminates the faux top drag pill bar;
        // dragging > 5px anywhere moves the toast with ResizeAll cursor and cancels Consume().
        renderCfg.show_drag_handle = false;
#endif
#if defined(IMGEE_TOAST_CONFIG_BUTTON_DEFINED)
        renderCfg.show_config_button = mAllowUserQuickConfig;
        renderCfg.config_open        = mQuickConfigOpen;
#endif

        // Place Quick-Config strip flush against the ANCHORED edge (below bottom-anchored cards,
        // above top-anchored cards) with zero gap and exact edge-to-edge width matching.
        const bool  anchoredBottom = mHasUserPlaced2D ? (mUserPlacedAnchorYFrac >= 0.5f) : (mScreenAnchor.y >= 0.5f);
        const bool  stripOnTop     = mQuickConfigOpen && !anchoredBottom;
        const float minStripW      = mQuickConfigOpen ? CalcQuickConfigMinWidth() : 0.0f;
        if (mQuickConfigOpen && minStripW > 1.0f) {
            const float effScale = (std::max)(0.25f, renderCfg.zoom_scale);
            renderCfg.min_width  = (std::max)(renderCfg.min_width, minStripW / effScale);
        }

        const ImVec2 stackOrigin = ImGui::GetCursorScreenPos();
        ImVec2 stripSz(0.0f, 0.0f);
        if (stripOnTop) {
            const float topTargetW = (mLastCardW > 1.0f)
                ? (std::max)(minStripW, mLastCardW)
                : (std::max)(minStripW, static_cast<float>(mLastWrapW) - 2.0f);
            stripSz = BuildQuickConfigStrip(topTargetW);
            ImGui::SetCursorScreenPos(ImVec2(stackOrigin.x, stackOrigin.y + stripSz.y));
        }

        const ImVec2 measured = mgr.Render(renderCfg, evalNow, nullptr);
        if (measured.x > 1.0f) {
            mLastCardW = measured.x;
        } else if (stripOnTop) {
            // Submit a zero-size item after SetCursorScreenPos so ImGui v1.92 never warns.
            ImGui::Dummy(ImVec2(0.0f, 0.0f));
        }

#if defined(IMGEE_TOAST_CONFIG_BUTTON_DEFINED)
        if (mAllowUserQuickConfig && mgr.WasConfigClicked()) {
            SetQuickConfigOpen(!mQuickConfigOpen);
        }
#endif

        // If Dismiss/Consume or TTL expiry cleared the final toast during Render(),
        // hide immediately BEFORE drawing any bottom strip or shrink-wrapping so no
        // 1-frame geometry jump / sweep-off ever occurs on close.
        if (!mgr.HasActive(evalNow)) {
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
        outW = (r > l) ? (r - l) : 320;
        outH = (t > b) ? (t - b) : 72;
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
            // Left third of monitor: pin left edge so varying widths stay flush
            mUserPlacedAnchorXFrac = 0.0f;
        } else if (cx > third2) {
            // Right third of monitor: pin right edge so varying widths stay flush
            mUserPlacedAnchorXFrac = 1.0f;
        } else {
            // Center third of monitor: keep horizontally centered
            mUserPlacedAnchorXFrac = 0.5f;
        }

        const int monMidY = monB + (monT - monB) / 2;
        if (cy < monMidY) {
            // Lower half of monitor: anchor bottom edge & grow stack upward
            mUserPlacedAnchorYFrac = 1.0f;
            mConfig.grow_upward    = true;
        } else {
            // Upper half of monitor: anchor top edge & grow stack downward
            mUserPlacedAnchorYFrac = 0.0f;
            mConfig.grow_upward    = false;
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
        const int w = (r > l) ? (r - l) : 320;
        const int h = (t > b) ? (t - b) : 72;

        // Prevent top edge from hiding behind X-Plane's top menu bar.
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

        // Keep user-placed toast safely visible inside its containing monitor (multi-monitor aware).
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

    void EnsureVisibleForActiveAlert() {
        if (!GetVisible()) {
            if (!IsInVR() && !IsPoppedOut()) {
                int curW = (mLastWrapW > 0) ? mLastWrapW : static_cast<int>(std::ceil((std::max)(mConfig.min_width, 280.0f)));
                int curH = (mLastWrapH > 0) ? mLastWrapH : 72;
                if (mHasUserPlaced2D) {
                    PositionAtUserAnchor(curW, curH);
                } else {
                    PositionAtScreenAnchor(curW, curH);
                }
            }
            SetVisible(true);
            if (!IsInVR()) {
                BringWindowToFront();
            }
        }
    }

    void ShrinkWrapToMeasured(const ImVec2& measured) {
        if (IsWindowMoving()) {
            return; // Never snap back to the pre-drag anchor while user is actively dragging
        }
        const int targetW = (std::max)(160, static_cast<int>(std::ceil(measured.x)) + 2);
        const int targetH = (std::max)(36,  static_cast<int>(std::ceil(measured.y)) + 2);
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

    void StepToastZoom(int dir) {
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
            StepToastZoom(-1);
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Shrink alert size by **5%%**");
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
                StepToastZoom((ImGui::GetIO().MouseWheel > 0.0f) ? 1 : -1);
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
            // resize settle frames so a shifting card never clears the suppression latch.
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGUI_TOOLTIP_EXT_READY)
        // Keep tooltip copy invariant across zoom percentage numbers (the button label
        // already shows the live %) so every wheel notch preserves the 5s cooldown hash.
        if (pct != 100) {
            ImGui::TimedTooltip::TextMD("Alert size -- scroll wheel to adjust, or click to reset to **100%%**");
        } else if (prevPct != 100) {
            ImGui::TimedTooltip::TextMD("Alert size -- scroll wheel to adjust, or click to restore previous size");
        } else {
            ImGui::TimedTooltip::TextMD("Alert size -- scroll wheel to adjust");
        }
#endif
        ImGui::SameLine(0.0f, 3.0f);
        std::snprintf(btnId, sizeof(btnId), "+##%s_zp", idPrefix);
        if (ImGui::SmallButton(btnId)) {
            StepToastZoom(1);
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Enlarge alert size by **5%%**");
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
                             + 5.0f + (ImGui::CalcTextSize("Dismiss All").x + fpx)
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
        ImGui::BeginChild("##img_toast_qcfg", ImVec2(stripW, stripH), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        ImGui::BeginChild("##img_toast_qcfg", ImVec2(stripW, stripH), ImGuiChildFlags_Border,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##img_toast_qcfg", ImVec2(stripW, stripH), true,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Size");
        ImGui::SameLine(0.0f, 4.0f);
        DrawCompactZoomStepper("tq");

        if (showResetPos) {
            ImGui::SameLine(0.0f, 7.0f);
            if (ImGui::SmallButton("Reset Pos##tq_rpos")) {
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
            ImGui::TimedTooltip::TextMD("Snap alerts back to their default screen anchor position");
#endif
        }

        ImGui::SameLine(0.0f, 5.0f);
        bool wantDismissAll = ImGui::SmallButton("Dismiss All##tq_dall");
        if (wantDismissAll) {
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Dismiss all currently visible alerts immediately");
#endif

        ImGui::SameLine(0.0f, 5.0f);
        bool wantDone = ImGui::SmallButton("Done##tq_done");
        if (wantDone) {
#if defined(IMGUI_TOOLTIP_EXT_READY)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
#if defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
        if (ImGui::IsItemHovered()) ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#endif
#if defined(IMGUI_TOOLTIP_EXT_READY)
        ImGui::TimedTooltip::TextMD("Close this toolbar and resume the countdown\n*Tip: press Esc or right-click anytime*");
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

        if (wantDismissAll) {
            mQuickConfigOpen = false;
            DeferSafeAction([this]() { DismissAll(); });
        } else if (wantDone || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            mQuickConfigOpen = false;
        }
        return actualSz;
    }

    void BuildPlacementPreviewCard() {
        const float cardW = (std::max)(mConfig.min_width, 320.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.11f, 0.14f, 0.20f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border,  ImVec4(0.35f, 0.65f, 0.98f, 1.00f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19140)
        const ImGuiChildFlags cflags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY;
        ImGui::BeginChild("##img_toast_preview", ImVec2(cardW, 0.0f), cflags,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        const ImGuiChildFlags cflags = ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY;
        ImGui::BeginChild("##img_toast_preview", ImVec2(cardW, 0.0f), cflags,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##img_toast_preview", ImVec2(cardW, 108.0f), true,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
        ImGui::TextColored(ImVec4(0.45f, 0.78f, 1.0f, 1.0f), "%s", mPreviewTitle.c_str());
        ImGui::TextWrapped("%s", mPreviewBody.c_str());
        ImGui::Spacing();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Size:");
        ImGui::SameLine(0.0f, 4.0f);
        DrawCompactZoomStepper("tp");
        ImGui::SameLine(0.0f, 12.0f);
        const bool wantClosePreview = ImGui::Button("Done##img_toast_preview_done");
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

    ImGui::ToastManager  mOwnedManager;
    ImGui::ToastManager* mExternalManager   = nullptr;
    ImGui::ToastConfig   mConfig;
    ImGuiContext*        mToastImGuiContext = nullptr;
    WindowAnchor         mScreenAnchor      = WindowAnchor::TopCenter();
    int                  mMarginX           = 20;
    int                  mMarginY           = 16;
    bool                 mAvoidTopMenuBar    = true;
    bool                 mAllowRightDragMove = true;
    bool                 mAllowLeftDragHandle  = true;
    bool                 mAllowUserQuickConfig = true;
    bool                 mQuickConfigOpen      = false;
    double               mQuickConfigFrozenNow = -1.0;
    bool                 mVrPersistentIdle     = false;
    bool                 mHasUserPlaced2D       = false;
    float                mUserPlacedAnchorXFrac = 0.5f;
    float                mUserPlacedAnchorYFrac = 0.0f;
    int                  mUserPlacedAnchorX     = 0;
    int                  mUserPlacedAnchorY     = 0;
    bool                 mPlacementPreview   = false;
    int                  mLastWrapW          = 0;
    int                  mLastWrapH          = 0;
    float                mLastCardW               = 0.0f;
    float                mPrevZoomScale           = 1.0f;
    int                  mZoomTooltipSettleFrames = 0;
    std::string          mPreviewTitle;
    std::string          mPreviewBody;
    std::function<void(int, int)> mOnPositionChanged;
};

#endif // IMGUI_TOAST_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGTOASTWINDOW_H
