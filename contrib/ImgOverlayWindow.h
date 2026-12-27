// ============================================================================
// ImgWindow Contrib: Layer-3 Passive 2D HUD Overlay Host (ImgOverlayWindow.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Purely additive Layer-3 X-Plane host connecting:
//   - Layer 1: Core ImgWindow (xplm_WindowLayerFlightOverlay +
//              xplm_WindowDecorationNone + ImGuiWindowFlags_NoMove unconditional
//              click-through / wheel-through / cursor-through; universal Panel
//              Graphics on X-Plane 12.4.4+ and OpenGL fallback on older sims)
//   - Layer 2: Standalone ImGee OverlayCanvas (ImGui::OverlayCanvas,
//              OverlayBubbleItem, OverlayTextItem, OverlayBadgeItem,
//              off-frame-safe MeasureOverlayBubble())
//
// Features:
//   - Per-plugin instance (zero global singletons; zero edits to core ImgWindow)
//   - VR-safe SetVisible() override (bypasses moveForVR() so a 2D FlightOverlay
//     canvas never teleports into a VR headset; clean no-op when IsInVR())
//   - Automatic Main-Monitor (or spanned-desktop) resize tracking
//   - Zero-cost idle path (emits 0 vertices / 0 draw calls when canvas is empty)
//   - Off-frame-safe MeasureBubble() with automatic ImGuiContext save/restore
//   - XPLMGetScreenSize() pixel <-> overlay boxel conversion helpers (accurate
//     at 100%, 150%, and 200% X-Plane UI scale for legacy bubble() wrappers)
//
// Core ImgWindow.h remains 100% decoupled from ImGee -- include this header
// only in translation units that opt into ImgOverlayWindow.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H
#define IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "../ImgWindow.h"
#include "imgee.h"

#if defined(IMGUI_OVERLAY_CANVAS_H)

#include <algorithm>
#include <cmath>
#include <string>

#include "XPLMProcessing.h"

class ImgOverlayWindow : public ImgWindow {
public:
    /** Constructs a passive, zero-chrome, full-screen 2D HUD overlay window on
     *  xplm_WindowLayerFlightOverlay (Panel Graphics on XP 12.4.4+, OpenGL
     *  fallback on older sims). Starts hidden; call SetVisible(true) when ready.
     *
     *  @param debugTitle      Internal XPLM title (never displayed visually).
     *  @param spanAllMonitors false (default) covers X-Plane's Main Monitor via
     *                         GetMainMonitorBoundsGlobal() (matching XPLMGetScreenSize());
     *                         true spans XPLMGetScreenBoundsGlobal(). */
    explicit ImgOverlayWindow(
        const std::string& debugTitle = "ImgOverlayWindow",
        bool spanAllMonitors = false)
        : ImgWindow(
            InitialBound(spanAllMonitors, 0),
            InitialBound(spanAllMonitors, 1),
            InitialBound(spanAllMonitors, 2),
            InitialBound(spanAllMonitors, 3),
            xplm_WindowDecorationNone,
            xplm_WindowLayerFlightOverlay,
            false) // Never override mouse cursor on a passive overlay
        , mSpanAllMonitors(spanAllMonitors)
    {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        mOverlayImGuiContext = GetImGuiContext();
        SetWindowTitle(debugTitle);

        QueryOverlayBounds(mSpanAllMonitors, mLastL, mLastT, mLastR, mLastB);

        if (mOverlayImGuiContext) {
            ImGui::SetCurrentContext(mOverlayImGuiContext);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;

            ImGuiStyle& style = ImGui::GetStyle();
            style.WindowPadding    = ImVec2(0.0f, 0.0f);
            style.WindowBorderSize = 0.0f;
            style.WindowRounding   = 0.0f;
            // Preserve WindowBg RGB so OverlayCanvas theme luminance detection
            // (dark vs. Paper Light) stays accurate while the host stays transparent.
            style.Colors[ImGuiCol_WindowBg].w = 0.0f;
        }
        if (prevCtx) {
            ImGui::SetCurrentContext(prevCtx);
        }
    }

    ~ImgOverlayWindow() override = default;

    /** VR-safe visibility toggle: bypasses ImgWindow::moveForVR() so a 2D
     *  FlightOverlay canvas can never be teleported into xplm_WindowVR. */
    void SetVisible(bool inIsVisible) override {
        if (!GetWindowId()) return;
        if (GetVisible() == inIsVisible) return;
        if (inIsVisible) {
            if (!onShow()) return;
            SyncMonitorBounds();
        }
        XPLMSetWindowIsVisible(GetWindowId(), inIsVisible ? 1 : 0);
    }

    /** Re-queries monitor/screen bounds and updates XPLM window geometry if
     *  the simulator display size changed. Safe to call from flight loops,
     *  draw callbacks, or buildInterface(). */
    void SyncMonitorBounds() {
        int l = 0, t = 0, r = 0, b = 0;
        QueryOverlayBounds(mSpanAllMonitors, l, t, r, b);
        if (r > l && t > b &&
            (l != mLastL || t != mLastT || r != mLastR || b != mLastB))
        {
            mLastL = l;
            mLastT = t;
            mLastR = r;
            mLastB = b;
            SetWindowGeometry(l, t, r, b);
        }
    }

    /** Returns the current overlay canvas size in boxels. */
    ImVec2 GetCanvasSizeBoxels() const {
        int l = mLastL, t = mLastT, r = mLastR, b = mLastB;
        if (r <= l || t <= b) {
            QueryOverlayBounds(mSpanAllMonitors, l, t, r, b);
        }
        return ImVec2(static_cast<float>((std::max)(1, r - l)),
                      static_cast<float>((std::max)(1, t - b)));
    }

    /** Computes the conversion scale from XPLMGetScreenSize() framebuffer pixels
     *  to overlay boxels (e.g. 1.0 at 100%, 0.667 at 150%, 0.5 at 200% UI scale). */
    void GetScreenPxToBoxelScale(float& outScaleX, float& outScaleY) const {
        int pixW = 0, pixH = 0;
        XPLMGetScreenSize(&pixW, &pixH);
        const ImVec2 box = GetCanvasSizeBoxels();
        outScaleX = (pixW > 0 && box.x > 0.0f) ? (box.x / static_cast<float>(pixW)) : 1.0f;
        outScaleY = (pixH > 0 && box.y > 0.0f) ? (box.y / static_cast<float>(pixH)) : 1.0f;
    }

    /** Converts XPLMGetScreenSize() pixel coordinates (e.g. MOUSE_X, MOUSE_Y,
     *  SCREEN_WIDTH, SCREEN_HIGHT) into overlay boxel coordinates. */
    ImVec2 ScreenPxToOverlayBoxels(float screenPxX, float screenPxY) const {
        float sx = 1.0f, sy = 1.0f;
        GetScreenPxToBoxelScale(sx, sy);
        return ImVec2(screenPxX * sx, screenPxY * sy);
    }

    /** Converts overlay boxel coordinates/dimensions back to XPLMGetScreenSize()
     *  pixel units (exact inverse of ScreenPxToOverlayBoxels()). */
    ImVec2 OverlayBoxelsToScreenPx(float boxelX, float boxelY) const {
        float sx = 1.0f, sy = 1.0f;
        GetScreenPxToBoxelScale(sx, sy);
        return ImVec2((sx > 0.0001f) ? (boxelX / sx) : boxelX,
                      (sy > 0.0001f) ? (boxelY / sy) : boxelY);
    }

    /** Direct access to this window's isolated ImGui::OverlayCanvas instance. */
    ImGui::OverlayCanvas&       GetCanvas()       { return mCanvas; }
    const ImGui::OverlayCanvas& GetCanvas() const { return mCanvas; }

    /** Exposes this overlay's ImGuiContext (e.g. to sync ImGee themes into the
     *  overlay without disturbing the caller's active ImGuiContext). */
    ImGuiContext* GetOverlayImGuiContext() const { return mOverlayImGuiContext; }

    /** Applies an arbitrary style/theme callback inside this overlay's
     *  ImGuiContext while preserving transparent WindowBg/zero-padding chrome
     *  and restoring the caller's previous ImGuiContext cleanly. */
    template <typename Fn>
    void WithOverlayContext(Fn&& fn) {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mOverlayImGuiContext) {
            ImGui::SetCurrentContext(mOverlayImGuiContext);
        }
        fn();
        if (mOverlayImGuiContext) {
            ImGuiStyle& style = ImGui::GetStyle();
            style.WindowPadding    = ImVec2(0.0f, 0.0f);
            style.WindowBorderSize = 0.0f;
            style.WindowRounding   = 0.0f;
            // Preserve WindowBg RGB so OverlayCanvas theme luminance detection
            // (dark vs. Paper Light) stays accurate while the host stays transparent.
            style.Colors[ImGuiCol_WindowBg].w = 0.0f;
        }
        ImGui::SetCurrentContext(prevCtx);
    }

    /** Controls whether top-clamped overlay items automatically clear X-Plane's
     *  auto-hide top menu bar while the cursor hovers the top reveal strip of
     *  the Main Monitor (default: true). Reclaims full top real estate as soon
     *  as the cursor leaves or moves to a secondary monitor. */
    void SetAvoidMenuBarOnHover(bool enable) {
        mAvoidMenuBarOnHover = enable;
        if (!mAvoidMenuBarOnHover) {
            mCanvas.SetTopClampMargin(0.0f);
        }
    }
    bool GetAvoidMenuBarOnHover() const { return mAvoidMenuBarOnHover; }

    /** Dynamically adjusts the canvas top clamp margin when the cursor hovers
     *  over X-Plane's Main Monitor top menu-bar reveal strip (both fullscreen
     *  and windowed modes; never triggers on secondary monitors). */
    void UpdateDynamicTopMenuBarMargin() {
        if (!mAvoidMenuBarOnHover || IsInVR()) {
            mCanvas.SetTopClampMargin(0.0f);
            return;
        }
        int monL = 0, monT = 0, monR = 0, monB = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&monL, &monT, &monR, &monB);
        if (monR <= monL || monT <= monB) {
            mCanvas.SetTopClampMargin(0.0f);
            return;
        }
        const int barH = ImgWindow::GetTopMenuBarMargin();
        if (barH <= 0) {
            mCanvas.SetTopClampMargin(0.0f);
            return;
        }
        int mx = 0, my = 0;
        XPLMGetMouseLocationGlobal(&mx, &my);
        const bool overMainTopBar = (mx >= monL && mx <= monR) &&
                                    (my <= monT && my >= monT - barH);
        mCanvas.SetTopClampMargin(overMainTopBar ? (static_cast<float>(barH) + 4.0f) : 0.0f);
    }

    // --- Double-Buffered Immediate Frame API ---
    void BeginImmediateFrame() {
        SyncMonitorBounds();
        UpdateDynamicTopMenuBarMargin();
        mCanvas.BeginImmediateFrame();
    }
    void AddBubble(const ImGui::OverlayBubbleItem& item) { mCanvas.AddBubble(item); }
    void AddText(const ImGui::OverlayTextItem& item)     { mCanvas.AddText(item); }
    void AddBadge(const ImGui::OverlayBadgeItem& item)   { mCanvas.AddBadge(item); }
    void CommitImmediateFrame()                          { mCanvas.CommitImmediateFrame(); }
    void ClearImmediate()                                { mCanvas.ClearImmediate(); }

    // --- Retained / Wall-Clock TTL API (XPLMGetElapsedTime() consistent across callbacks) ---
    void PostBubble(const std::string& id, const ImGui::OverlayBubbleItem& item, double now_sec = -1.0) {
        mCanvas.PostBubble(id, item, ResolveXplmTime(now_sec));
    }
    void PostText(const std::string& id, const ImGui::OverlayTextItem& item, double now_sec = -1.0) {
        mCanvas.PostText(id, item, ResolveXplmTime(now_sec));
    }
    void PostBadge(const std::string& id, const ImGui::OverlayBadgeItem& item, double now_sec = -1.0) {
        mCanvas.PostBadge(id, item, ResolveXplmTime(now_sec));
    }
    bool RemoveRetained(const std::string& id) { return mCanvas.RemoveRetained(id); }
    void ClearRetained()                       { mCanvas.ClearRetained(); }
    void ClearAll()                            { mCanvas.ClearAll(); }

    bool IsEmpty(double now_sec = -1.0) const {
        return mCanvas.IsEmpty(ResolveXplmTime(now_sec));
    }

    /** Off-frame-safe synchronous bubble measurement. Temporarily switches to
     *  this overlay's ImGuiContext (so shared font metrics / ImFontRoles are
     *  available even from XPLM draw phases or flight loops) and restores the
     *  caller's previous context before returning. */
    ImGui::OverlayBubbleMetrics MeasureBubble(const ImGui::OverlayBubbleItem& item) const {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mOverlayImGuiContext) {
            ImGui::SetCurrentContext(mOverlayImGuiContext);
        }
        const ImVec2 canvasBox = GetCanvasSizeBoxels();
        const ImGui::OverlayBubbleMetrics metrics = ImGui::MeasureOverlayBubble(item, canvasBox.x);
        ImGui::SetCurrentContext(prevCtx);
        return metrics;
    }

    /** Convenience helper for legacy BottomLeft XPLMGetScreenSize() pixel callers
     *  (e.g. FlyWithLua's bubble() / big_bubble() / huge_bubble()):
     *    1. Converts (screenPxX, screenPxY) from screen pixels to overlay boxels
     *       (automatically handling 100%, 150%, and 200% X-Plane UI scaling).
     *    2. Sets item.x, item.y, and item.origin = BottomLeft, measures its exact
     *       clamped footprint, and appends it to the active immediate staging frame.
     *    3. Optionally outputs the bubble's top Y and right X edges back in screen
     *       pixel units so vertically stacked calls (`y = bubble(20, y, ...)`)
     *       align with zero overlap across every UI scale factor. */
    ImGui::OverlayBubbleMetrics AddBubbleFromScreenPx(
        float screenPxX,
        float screenPxY,
        ImGui::OverlayBubbleItem item,
        float* outTopScreenPx = nullptr,
        float* outRightScreenPx = nullptr)
    {
        const ImVec2 boxPos    = ScreenPxToOverlayBoxels(screenPxX, screenPxY);
        const ImVec2 canvasBox = GetCanvasSizeBoxels();
        item.x      = boxPos.x;
        item.y      = boxPos.y;
        item.origin = ImGui::OverlayCoordOrigin::BottomLeft;

        const ImGui::OverlayBubbleMetrics m = MeasureBubble(item);
        mCanvas.AddBubble(item);

        if (outTopScreenPx || outRightScreenPx) {
            // Mirror RenderBubble's TopLeft-converted clamping (including any active
            // dynamic top menu-bar margin) so returned stack coords match rendered bounds.
            float localLeft = item.x;
            float localTop  = (canvasBox.y - item.y) - m.total_height;
            if (item.clamp_to_canvas) {
                const float mx    = (std::min)(ImGui::OverlayCanvasDetail::kClampMargin, canvasBox.x * 0.25f);
                const float topMy = (std::min)(mCanvas.GetTopClampMargin(), canvasBox.y * 0.25f);
                const float botMy = (std::min)(ImGui::OverlayCanvasDetail::kClampMargin, canvasBox.y * 0.25f);
                const float maxLeft = (std::max)(mx, canvasBox.x - mx - m.width);
                const float maxTop  = (std::max)(topMy, canvasBox.y - botMy - m.total_height);
                localLeft = ImGui::OverlayCanvasDetail::ClampFloat(localLeft, mx, maxLeft);
                localTop  = ImGui::OverlayCanvasDetail::ClampFloat(localTop,  topMy, maxTop);
            }
            const float boxRight = localLeft + m.width;
            const float boxTopBL = canvasBox.y - localTop; // BottomLeft +Y up top edge
            const ImVec2 pxTopRight = OverlayBoxelsToScreenPx(boxRight, boxTopBL);
            if (outTopScreenPx)   *outTopScreenPx   = pxTopRight.y;
            if (outRightScreenPx) *outRightScreenPx = pxTopRight.x;
        }
        return m;
    }

    /** Enables or disables selective interactive input on this FlightOverlay
     *  window (for subclasses or interactive OverlayCanvas items that populate
     *  hit rects via buildOverlayExtras() / SetOverlayInteractiveHitRects()).
     *  When false (default), the window remains 100% passive click-through. */
    void SetInteractiveOverlayEnabled(bool enable, bool enableDynamicCursors = true) {
        mInteractiveEnabled = enable;
        SetImgCursorHandling(enable && enableDynamicCursors);
        if (!enable) {
            ClearOverlayInteractiveHitRects();
        }
    }
    bool IsInteractiveOverlayEnabled() const { return mInteractiveEnabled; }

protected:
    /** Optional hook for subclasses that render additional interactive ImGui
     *  overlay items on top of mCanvas. Append each item's local ImGui bounds
     *  (x0, y0, x1, y1) to outHitRects to opt those pixels into click/hover/wheel
     *  routing while leaving the rest of the screen 100% click-through. */
    virtual void buildOverlayExtras(std::vector<OverlayHitRect>& /*outHitRects*/) {}

    ImGuiWindowFlags_ beforeBegin() override {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoNav |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoBringToFrontOnFocus;
        if (!mInteractiveEnabled && !HasOverlayInteractiveHitRects()) {
            flags |= ImGuiWindowFlags_NoInputs;
        }
        return static_cast<ImGuiWindowFlags_>(flags);
    }

    void buildInterface() override {
        // FlightOverlay is a 2D monitor surface; clean no-op if ever active in VR.
        if (IsInVR()) {
            ClearOverlayInteractiveHitRects();
            return;
        }
        SyncMonitorBounds();
        UpdateDynamicTopMenuBarMargin();
        const double now = ResolveXplmTime(-1.0);
        const bool canvasEmpty = mCanvas.IsEmpty(now);
        if (!canvasEmpty) {
            mCanvas.Render(ImGui::GetWindowSize(), now);
        }

        if (mInteractiveEnabled) {
            mPendingHitRects.clear();
            buildOverlayExtras(mPendingHitRects);
            if (mPendingHitRects.empty()) {
                ClearOverlayInteractiveHitRects();
            } else {
                SetOverlayInteractiveHitRects(mPendingHitRects);
            }
        } else if (canvasEmpty) {
            ClearOverlayInteractiveHitRects();
        }
    }

private:
    static double ResolveXplmTime(double now_sec) {
        return (now_sec >= 0.0) ? now_sec : static_cast<double>(XPLMGetElapsedTime());
    }

    static void QueryOverlayBounds(bool spanAllMonitors, int& outL, int& outT, int& outR, int& outB) {
        outL = outT = outR = outB = 0;
        if (spanAllMonitors) {
            XPLMGetScreenBoundsGlobal(&outL, &outT, &outR, &outB);
        } else {
            ImgWindow::GetMainMonitorBoundsGlobal(&outL, &outT, &outR, &outB);
        }
        if (outR <= outL || outT <= outB) {
            XPLMGetScreenBoundsGlobal(&outL, &outT, &outR, &outB);
        }
        if (outR <= outL || outT <= outB) {
            outL = 0;
            outB = 0;
            outR = 1920;
            outT = 1080;
        }
    }

    static int InitialBound(bool spanAllMonitors, int idx) {
        int b[4] = { 0, 1080, 1920, 0 };
        QueryOverlayBounds(spanAllMonitors, b[0], b[1], b[2], b[3]);
        return b[idx];
    }

    ImGui::OverlayCanvas        mCanvas;
    ImGuiContext*               mOverlayImGuiContext = nullptr;
    std::vector<OverlayHitRect> mPendingHitRects;
    bool                        mSpanAllMonitors     = false;
    bool                        mAvoidMenuBarOnHover = true;
    bool                        mInteractiveEnabled  = false;
    int                         mLastL               = 0;
    int                         mLastT               = 0;
    int                         mLastR               = 0;
    int                         mLastB               = 0;
};

#endif // IMGUI_OVERLAY_CANVAS_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H
