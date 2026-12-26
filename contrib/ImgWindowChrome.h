// ============================================================================
// ImgWindow Contrib: Layer-3 Unified Window Chrome Glue (ImgWindowChrome.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Optional header-only Layer-3 glue connecting:
//   - Layer 1: Core ImgWindow (WindowAnchor, ResizeAnchored, two-baseline
//              ScaleWindowGeometry, FitToBaselineOrUndo, DeferPositioningMode,
//              ShouldDebounceZoomResize, IsBeingDragged)
//   - Layer 2: Standalone ImGee WindowChrome (ImGui::WindowChromeConfig /
//              Host / State -> Actions, DrawWindowChromeBar,
//              DrawWindowChromeBackdrop, ApplyWindowChromeTheme)
//
// Two ways to use it:
//   1. Composition (for existing ImgWindow subclasses like FWLLuiGeeWindow or
//      ImgDocWindow): call ImgWindowChrome::MakeHost(), DrawWindowChromeBackdrop(),
//      DrawWindowChromeBar(), and ImgWindowChrome::ApplyActions().
//   2. Inheritance (for new managed panels/widgets): subclass ImgChromeWindow
//      and override buildContent().
//
// Core ImgWindow.h remains 100% decoupled from ImGee -- include this header
// only in translation units that opt into unified ImGee WindowChrome.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGWINDOWCHROME_H
#define IMGWINDOW_CONTRIB_IMGWINDOWCHROME_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "../ImgWindow.h"
#include "imgee.h"

#if defined(IMGUI_WINDOW_CHROME_H)

#include <algorithm>
#include <cmath>
#include <string>

namespace ImgWindowChrome {

/** Builds a per-frame ImGui::WindowChromeHost snapshot from a Layer-1 ImgWindow.
 *  Honors all RFC Rev 3.1 VR, Pop-Out, drag-state, [Fit], and anchor-mismatch
 *  zoom-debounce invariants automatically. */
inline ImGui::WindowChromeHost MakeHost(
    const ImgWindow& win,
    bool isResizable,
    bool scaleOnZoom = true,
    WindowAnchor zoomControlsCorner = WindowAnchor::TopLeft(),
    float topRightInset = 0.0f)
{
    ImGui::WindowChromeHost host;
    host.supports_transparency = !win.IsPoppedOut();
    host.is_self_decorated     = win.IsSelfDecorated();
    host.is_popped_out         = win.IsPoppedOut();
    host.is_in_vr              = win.IsInVR();
    host.is_in_front           = win.IsWindowInFront();
    host.is_moving             = win.IsBeingDragged();
    host.is_resizable          = isResizable;
    host.scale_on_zoom         = scaleOnZoom;
    host.can_fit               = win.CanFitToBaseline();
    host.has_fit_undo          = win.HasFitUndo();
    host.top_right_inset       = topRightInset;
    host.debounce_zoom_resize  = win.ShouldDebounceZoomResize(zoomControlsCorner);
    return host;
}

/** Convenience overload that infers isResizable from win.IsResizableDecoration(). */
inline ImGui::WindowChromeHost MakeHost(
    const ImgWindow& win,
    bool scaleOnZoom = true,
    WindowAnchor zoomControlsCorner = WindowAnchor::TopLeft(),
    float topRightInset = 0.0f)
{
    return MakeHost(win, win.IsResizableDecoration(), scaleOnZoom, zoomControlsCorner, topRightInset);
}

/** Updates ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w to match the active
 *  effective-glass state (glass_opacity when transparent, opaque_saturation when
 *  opaque / popped out over DrawWindowChromeBackdrop). Call in beforeBegin() or
 *  outside any PushStyleColor scope. */
inline void ApplyWindowBgAlpha(
    const ImGui::WindowChromeHost& host,
    const ImGui::WindowChromeState& state)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const float alpha = state.IsEffectiveGlass(host) ? state.glass_opacity : state.opaque_saturation;
    style.Colors[ImGuiCol_WindowBg].w = (alpha < 0.0f) ? 0.0f : ((alpha > 1.0f) ? 1.0f : alpha);
}

/** Ensures ImGui::GetStyle().WindowPadding clears X-Plane's in-sim self-resize
 *  border grab zones (15px left/right/bottom, 5px top) on SelfDecoratedResizable
 *  windows so Row-1 [X] / [Pop-Out] and edge controls are never intercepted by
 *  resize drags, while restoring compact basePad when popped out or in VR. */
inline void ApplySelfResizeSafePadding(
    const ImgWindow& win,
    ImVec2 basePad = ImVec2(8.0f, 8.0f))
{
    ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 safePad = win.GetSelfResizeSafePadding();
    style.WindowPadding = ImVec2(
        (std::max)(basePad.x, safePad.x),
        (std::max)(basePad.y, safePad.y));
}

/** One-call beforeBegin() style prep combining ApplySelfResizeSafePadding()
 *  and ApplyWindowBgAlpha() for both ImgChromeWindow and composition callers. */
inline void PrepareFrameStyle(
    const ImgWindow& win,
    const ImGui::WindowChromeHost& host,
    const ImGui::WindowChromeState& state,
    ImVec2 basePad = ImVec2(8.0f, 8.0f))
{
    ApplySelfResizeSafePadding(win, basePad);
    ApplyWindowBgAlpha(host, state);
}

/** Applies ImGui::WindowChromeActions returned by DrawWindowChromeBar() cleanly
 *  to a Layer-1 ImgWindow (strictly outside any PushStyleColor scope).
 *
 *  Wires:
 *    - SetWindowDragArea / ClearWindowDragArea (VR Chrome Invariant)
 *    - SetUnscaledChrome from live 1.0x measured_chrome_h
 *    - MinWidthLock resizing floor (when cfg.width_policy == MinWidthLock)
 *    - Deferred theme swap via ApplyWindowChromeTheme (when autoApplyTheme)
 *    - Two-baseline ScaleWindowGeometry on zoom_committed
 *    - FitToBaselineOrUndo on fit_requested
 *    - VR-safe last-write-wins DeferPositioningMode on popout_toggled
 *    - SetImgCursorHandling on cursors_changed
 *    - Optional SetVisible(false) on close_requested (when autoHandleClose)
 */
inline void ApplyActions(
    ImgWindow& win,
    const ImGui::WindowChromeConfig& cfg,
    const ImGui::WindowChromeHost& host,
    ImGui::WindowChromeState& state,
    const ImGui::WindowChromeActions& act,
    bool autoApplyTheme = true,
    bool autoHandleClose = false)
{
    // 1. In-sim 2D drag area (VR Chrome Invariant: always ClearWindowDragArea in VR/Pop-Out)
    if (!host.is_in_vr && !host.is_popped_out && host.is_self_decorated &&
        act.drag_rect_max.x > act.drag_rect_min.x &&
        act.drag_rect_max.y > act.drag_rect_min.y)
    {
        win.SetWindowDragArea(
            static_cast<int>(std::floor(act.drag_rect_min.x)),
            static_cast<int>(std::floor(act.drag_rect_min.y)),
            static_cast<int>(std::ceil(act.drag_rect_max.x)),
            static_cast<int>(std::ceil(act.drag_rect_max.y)));
    } else {
        win.ClearWindowDragArea();
    }

    // 2. Live 1.0x unscaled chrome height (never mutates locked content baselines)
    if (act.measured_chrome_h > 0.0f) {
        const int chromeH = static_cast<int>(std::ceil(act.measured_chrome_h));
        if (chromeH != win.GetUnscaledChromeHeight()) {
            win.SetUnscaledChrome(win.GetUnscaledChromeWidth(), chromeH);
        }
    }

    // 3. MinWidthLock policy: ensure XPLM minimum width honors live CalcChromeMinWidth()
    if (cfg.tier == ImGui::WindowChromeTier::Panel &&
        cfg.width_policy == ImGui::WindowChromeWidthPolicy::MinWidthLock &&
        host.is_resizable)
    {
        const float minWChrome = ImGui::CalcChromeMinWidth(cfg, &host);
        if (minWChrome > 0.0f) {
            int curMinW = 0, curMinH = 0, curMaxW = 0, curMaxH = 0;
            win.GetWindowResizingLimits(curMinW, curMinH, curMaxW, curMaxH);
            const float padX = ImGui::GetStyle().WindowPadding.x * 2.0f;
            const int reqMinW = static_cast<int>(std::ceil(minWChrome + padX));
            const int clampedReq = (curMaxW > 0 && reqMinW > curMaxW) ? curMaxW : reqMinW;
            if (clampedReq > curMinW) {
                win.SetWindowResizingLimits(clampedReq, curMinH, curMaxW, curMaxH);
            }
        }
    }

    // 4. Deferred theme swap strictly outside any PushStyleColor scope
    if (autoApplyTheme && act.theme_changed) {
        ImGui::ApplyWindowChromeTheme(state.theme_index);
    }

    // 5. Keep WindowBg alpha synced on any appearance edit
    if (act.theme_changed || act.glass_changed || act.opacity_changed) {
        ApplyWindowBgAlpha(host, state);
    }

    // 6. Track live zoom scale & commit anchored two-baseline window resize
    if (act.zoom_changed || act.zoom_committed) {
        win.SetCurrentZoomScale(state.GetZoom());
    }
    if (act.zoom_committed && host.scale_on_zoom) {
        win.ScaleWindowGeometry(act.from_zoom, act.to_zoom);
    }

    // 7. 1-click [Fit] / Undo aspect restore
    if (act.fit_requested && host.is_resizable && host.scale_on_zoom) {
        win.FitToBaselineOrUndo();
    }

    // 8. Crash-safe deferred Pop-Out / Pop-In (strictly 2D; never in VR)
    if (act.popout_toggled && !host.is_in_vr) {
        win.DeferPositioningMode(
            act.want_popout ? xplm_WindowPopOut : xplm_WindowPositionFree,
            -1);
    }

    // 9. Per-window dynamic cursor handling toggle
    if (act.cursors_changed) {
        win.SetImgCursorHandling(state.dynamic_cursors);
    }

    // 10. Optional default close behavior
    if (autoHandleClose && act.close_requested) {
        win.SetVisible(false);
    }
}

} // namespace ImgWindowChrome

// ============================================================================
// Turnkey Managed-Chrome ImgWindow Base Class (Optional Inheritance Wrapper)
// ============================================================================
// Subclass ImgChromeWindow and implement buildContent() to get full unified
// Level-1 Panel or Level-2 Widget chrome, theme/glass/saturation backdrop,
// anchored two-baseline scaling, [Fit]/Undo, VR invariants, and deferred
// Pop-Out/Pop-In with zero boilerplate.
// ============================================================================
class ImgChromeWindow : public ImgWindow {
public:
    explicit ImgChromeWindow(
        const std::string& windowTitle = "Window",
        int width = 560,
        int height = 400,
        XPLMWindowDecoration decoration = xplm_WindowDecorationSelfDecoratedResizable,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = true)
        : ImgWindow(width, height, decoration, layer, cursors)
        , mChromeTitle(windowTitle)
    {
        initChromeWindow(cursors);
    }

    ImgChromeWindow(
        const std::string& windowTitle,
        const WindowGeometry& geometry,
        XPLMWindowDecoration decoration = xplm_WindowDecorationSelfDecoratedResizable,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = true)
        : ImgWindow(geometry, decoration, layer, cursors)
        , mChromeTitle(windowTitle)
    {
        initChromeWindow(cursors);
    }

    ImGui::WindowChromeConfig&       GetChromeConfig()       { return mChromeConfig; }
    const ImGui::WindowChromeConfig& GetChromeConfig() const { return mChromeConfig; }

    ImGui::WindowChromeState&        GetChromeState()        { return mChromeState; }
    const ImGui::WindowChromeState&  GetChromeState() const  { return mChromeState; }

    void SetChromeTitle(const std::string& title) {
        mChromeTitle = title;
        SetWindowTitle(mChromeTitle);
        mChromeConfig.title = mChromeTitle.c_str();
    }
    const std::string& GetChromeTitle() const { return mChromeTitle; }

    void SetScaleWindowOnZoom(bool enable) { mScaleOnZoom = enable; }
    bool GetScaleWindowOnZoom() const      { return mScaleOnZoom; }

    void SetUseZoomedViewport(bool enable) { mUseZoomedViewport = enable; }
    bool GetUseZoomedViewport() const      { return mUseZoomedViewport; }

    void SetChromeTopRightInset(float insetPx) { mTopRightInset = (insetPx > 0.0f) ? insetPx : 0.0f; }
    float GetChromeTopRightInset() const       { return mTopRightInset; }

    /** Applies a saved zoom scale programmatically (optionally resizing the window). */
    void SetChromeZoom(float zoom, bool resizeWindow = false) {
        const float oldZoom = mChromeState.GetZoom();
        mChromeState.SetZoom(zoom);
        SetCurrentZoomScale(mChromeState.GetZoom());
        if (resizeWindow && mScaleOnZoom && std::fabs(mChromeState.GetZoom() - oldZoom) > 0.0005f) {
            ScaleWindowGeometry(oldZoom, mChromeState.GetZoom());
        }
    }

    /** Applies saved appearance preferences cleanly (e.g. when restoring from disk). */
    void SetChromeAppearance(int themeIndex, bool glassOn, float glassOpacity, float opaqueSaturation = 1.00f) {
        mChromeState.theme_index       = themeIndex;
        mChromeState.glass_on          = glassOn;
        mChromeState.glass_opacity     = glassOpacity;
        mChromeState.opaque_saturation = opaqueSaturation;
        mChromeThemeApplied            = false;
    }

protected:
    /** Implement your window's body UI here (drawn below the unified chrome bar). */
    virtual void buildContent() = 0;

    /** Optional persistence hooks fired when the user changes chrome settings. */
    virtual void onChromeAppearanceChanged(int /*themeIndex*/, bool /*glassOn*/,
                                           float /*glassOpacity*/, float /*opaqueSaturation*/) {}
    virtual void onChromeZoomCommitted(float /*newZoom*/) {}
    virtual void onChromeCursorsChanged(bool /*enabled*/) {}
    virtual void onChromeCloseRequested() { SetVisible(false); }

    ImGuiWindowFlags_ beforeBegin() override {
        if (!mChromeThemeApplied) {
            ImGui::ApplyWindowChromeTheme(mChromeState.theme_index);
            mChromeThemeApplied = true;
        }
        const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
            *this, IsResizableDecoration(), mScaleOnZoom, WindowAnchor::TopLeft(), mTopRightInset);
        ImgWindowChrome::PrepareFrameStyle(*this, host, mChromeState);

        if (mUseZoomedViewport) {
            return static_cast<ImGuiWindowFlags_>(
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        }
        return ImGuiWindowFlags_None;
    }

    void buildInterface() override {
        if (!mChromeConfig.title && !mChromeTitle.empty()) {
            mChromeConfig.title = mChromeTitle.c_str();
        }
        const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
            *this, IsResizableDecoration(), mScaleOnZoom, WindowAnchor::TopLeft(), mTopRightInset);

        ImGui::DrawWindowChromeBackdrop(host, mChromeState);
        const ImGui::WindowChromeActions act =
            ImGui::DrawWindowChromeBar(mChromeConfig, host, mChromeState);

        ImgWindowChrome::ApplyActions(*this, mChromeConfig, host, mChromeState, act, true, false);

        if (act.theme_changed || act.glass_changed || act.opacity_changed) {
            onChromeAppearanceChanged(
                mChromeState.theme_index,
                mChromeState.glass_on,
                mChromeState.glass_opacity,
                mChromeState.opaque_saturation);
        }
        if (act.zoom_committed) {
            onChromeZoomCommitted(act.to_zoom);
        }
        if (act.cursors_changed) {
            onChromeCursorsChanged(mChromeState.dynamic_cursors);
        }

#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
        if (mUseZoomedViewport) {
            if (ImGui::BeginZoomedViewport("##img_chrome_body", mChromeState.viewport,
                                           ImVec2(0.0f, 0.0f), ImGuiWindowFlags_None))
            {
                buildContent();
            }
            ImGui::EndZoomedViewport(mChromeState.viewport);
        } else {
            buildContent();
        }
#else
        buildContent();
#endif

        if (act.close_requested) {
            onChromeCloseRequested();
        }
    }

private:
    void initChromeWindow(bool cursors) {
        SetWindowTitle(mChromeTitle);
        mChromeConfig.title = mChromeTitle.c_str();
        mChromeState.dynamic_cursors = cursors;
        SetImgCursorHandling(cursors);
    }

    std::string               mChromeTitle;
    ImGui::WindowChromeConfig mChromeConfig;
    ImGui::WindowChromeState  mChromeState;
    bool                      mScaleOnZoom        = true;
    bool                      mUseZoomedViewport  = true;
    float                     mTopRightInset      = 0.0f;
    bool                      mChromeThemeApplied = false;
};

#endif // IMGUI_WINDOW_CHROME_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGWINDOWCHROME_H
