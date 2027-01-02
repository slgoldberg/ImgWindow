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
#include <cstdio>
#include <cstring>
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
#if defined(IMGEE_WINDOW_CHROME_DOCK_DEFINED)
    host.is_dockable           = win.IsDockable();
    host.is_docked             = win.IsDocked();
    host.is_peek_expanded      = win.IsPeekExpanded();
    host.dock_edge             = static_cast<int>(win.GetDockedEdge());
    host.dock_visibility       = static_cast<int>(win.GetDockConfig().visibility);
    host.dock_expand_mode      = static_cast<int>(win.GetDockConfig().expand_mode);
#endif
#if defined(IMGEE_WINDOW_CHROME_DRAG_TOOLTIP_DEFINED)
    host.supports_right_drag_move = !win.IsPoppedOut() && !win.IsInVR() && win.IsSelfDecorated() && win.CanMove();
#endif
#if defined(IMGEE_WINDOW_CHROME_VR_FOLLOW_DEFINED)
    host.vr_follow_on_teleport    = win.GetVrFollowOnTeleport();
#endif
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

/** Enforces MinWidthLock XPLM resizing floor from live CalcChromeMinWidth(). */
inline void EnforceMinWidthLock(
    ImgWindow& win,
    const ImGui::WindowChromeConfig& cfg,
    const ImGui::WindowChromeHost& host)
{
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
    bool autoHandleClose = false,
    bool* outModifierZoomChanged = nullptr)
{
    if (outModifierZoomChanged) {
        *outModifierZoomChanged = false;
    }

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

    // 3. MinWidthLock policy helper: ensure XPLM minimum width honors live CalcChromeMinWidth()
    EnforceMinWidthLock(win, cfg, host);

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
        EnforceMinWidthLock(win, cfg, host);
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

#if defined(IMGEE_WINDOW_CHROME_VR_FOLLOW_DEFINED)
    // 8b. VR-only Row-1 "Follow on Teleport" toggle (zero pixels in 2D / Pop-Out)
    if (act.vr_follow_toggled && host.is_in_vr) {
        win.SetVrFollowOnTeleport(act.want_vr_follow);
        win.MarkUserStateDirty();
    }
#endif

    // 9. Per-window dynamic cursor handling toggle
    if (act.cursors_changed) {
        win.SetImgCursorHandling(state.dynamic_cursors);
    }

    // 9a. Tier-3 Fallback OS-modifier + mouse-wheel shortcuts (runs AFTER buildInterface()
    //     completes so Tier-1 scrollbars and Tier-2 per-widget wheel controls ALWAYS get
    //     first crack at io.MouseWheel regardless of which modifier key is held):
    //     - Ctrl/Cmd + Wheel: step window zoom by +-5% (when cfg.enable_zoom)
    //     - Alt/Option + Wheel: step Glass opacity by +-5% when Glass is ON, or Backdrop
    //       Tint / Saturation (opaque_saturation) by +-5% when Glass is OFF or Pop-Out
    //       (when cfg.enable_opacity)
    //     Bare wheel is NEVER intercepted here.
    {
        const ImGui::WindowChromeConfig cfgVal  = cfg;
        const ImGui::WindowChromeHost   hostVal = host;
        // Only write outModifierZoomChanged on synchronous (non-buildInterface) calls
        // so we never dereference a caller's stack local after buildInterface() returns.
        bool* const syncZoomOut = win.IsBuildingInterface() ? nullptr : outModifierZoomChanged;
        win.SetPostBuildWheelHandler([&win, cfgVal, hostVal, &state, syncZoomOut]() {
            bool wheelWidgetHovered = false;
#if defined(IMGEE_WHEEL_WIDGET_HOVER_TRACKING_DEFINED)
            wheelWidgetHovered = ImGui::Detail::IsWheelWidgetHoveredThisFrame();
#endif
            bool blockedByPopup = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
            bool drawerOnlyOpen = false;
#if defined(IMGEE_WINDOW_CHROME_NESTED_POPUP_STATE_DEFINED)
            // Keep Tier-3 Cmd/Ctrl+Wheel and Option/Alt+Wheel active while the [Gear]
            // overlay drawer / configurator is open (so users can watch live Zoom/Opacity/Tint
            // readouts update), while still yielding to nested popups (e.g. Theme combo) and
            // Tier-2 wheel widgets inside the drawer.
            if (blockedByPopup && state.configurator_open && !state._nested_popup_open) {
                blockedByPopup = false;
                drawerOnlyOpen = true;
            }
#endif
            const ImGuiHoveredFlags hoverFlags = drawerOnlyOpen
                ? (ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByPopup)
                : ImGuiHoveredFlags_RootAndChildWindows;

            if (!hostVal.is_in_vr && !win.IsWindowMoving() &&
                !wheelWidgetHovered &&
                ImGui::IsWindowHovered(hoverFlags) &&
                !ImGui::IsAnyItemActive() &&
                !blockedByPopup)
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.MouseWheel != 0.0f) {
                    bool isLive = false;
                    const XPLMKeyFlags mods = ImgWindow::GetModifierKeys(&isLive);
                    const bool ctrlDown = ((mods & xplm_ControlFlag) != 0) || (!isLive && (io.KeyCtrl || io.KeySuper));
                    const bool altDown  = ((mods & xplm_OptionAltFlag) != 0) || (!isLive && io.KeyAlt);
                    const int  dir      = (io.MouseWheel > 0.0f) ? 1 : -1;

                    bool row2InlineVisible = false;
                    if (cfgVal.tier == ImGui::WindowChromeTier::Panel && !state._collapsed_to_popover) {
#if defined(IMGEE_WINDOW_CHROME_ROW2_MODE_DEFINED)
                        row2InlineVisible = (cfgVal.row2_mode == ImGui::WindowChromeRow2Mode::InlineAlways);
#else
                        row2InlineVisible = true;
#endif
                    }
                    const bool showHudPill = !state.configurator_open && !row2InlineVisible;

                    if (ctrlDown && !altDown && cfgVal.enable_zoom) {
                        win.NotifyHostWheelGesture(true, false);
#if defined(IMGUI_TOOLTIP_EXT_READY)
                        ImGui::TimedTooltip::ClearActiveTooltip();
#endif
                        const float oldZoom = state.GetZoom();
                        const float step    = (cfgVal.zoom_wheel_step > 0.0f) ? cfgVal.zoom_wheel_step : 0.05f;
                        const float minZ    = (cfgVal.min_zoom > 0.0f) ? cfgVal.min_zoom : 0.50f;
                        const float maxZ    = (cfgVal.max_zoom > minZ) ? cfgVal.max_zoom : 2.50f;
                        float newZoom = std::round((oldZoom + dir * step) * 100.0f) * 0.01f;
                        newZoom = (std::max)(minZ, (std::min)(maxZ, newZoom));
                        if (std::fabs(newZoom - oldZoom) > 0.001f) {
                            // Use state.SetZoom() (not viewport.SetZoom()) so _committed_zoom stays
                            // synced with the immediately resized window and 100% / slider resets
                            // always scale from the true current zoom instead of a stale baseline.
                            state.SetZoom(newZoom);
                            win.SetCurrentZoomScale(state.GetZoom());
                            if (hostVal.scale_on_zoom) {
                                win.ScaleWindowGeometry(oldZoom, state.GetZoom());
                                EnforceMinWidthLock(win, cfgVal, hostVal);
                            }
                            if (syncZoomOut) {
                                *syncZoomOut = true;
                            }
                            win.MarkUserStateDirty();
                        }
#if defined(IMGEE_WINDOW_CHROME_HUD_READOUT_DEFINED)
                        if (showHudPill) {
                            char hudBuf[32];
                            std::snprintf(hudBuf, sizeof(hudBuf), "Zoom %d%%",
                                          static_cast<int>(std::lround(state.GetZoom() * 100.0f)));
                            ImGui::ShowWindowChromeHud(state, hudBuf);
                        }
#endif
                        io.MouseWheel = 0.0f;
                    } else if (altDown && !ctrlDown && cfgVal.enable_opacity) {
                        win.NotifyHostWheelGesture(false, true);
#if defined(IMGUI_TOOLTIP_EXT_READY)
                        ImGui::TimedTooltip::ClearActiveTooltip();
#endif
                        const float step = (cfgVal.opacity_wheel_step > 0.0f) ? (std::max)(cfgVal.opacity_wheel_step, 0.05f) : 0.05f;
                        if (state.IsEffectiveGlass(hostVal)) {
                            const float oldOp = state.glass_opacity;
                            const float minOp = (cfgVal.glass_opacity_min >= 0.0f) ? cfgVal.glass_opacity_min : 0.20f;
                            const float maxOp = (cfgVal.glass_opacity_max > minOp) ? cfgVal.glass_opacity_max : 1.00f;
                            float newOp = std::round((oldOp + dir * step) * 100.0f) * 0.01f;
                            newOp = (std::max)(minOp, (std::min)(maxOp, newOp));
                            if (std::fabs(newOp - oldOp) > 0.001f) {
                                state.glass_opacity = newOp;
                                ApplyWindowBgAlpha(hostVal, state);
                                win.MarkUserStateDirty();
                            }
#if defined(IMGEE_WINDOW_CHROME_HUD_READOUT_DEFINED)
                            if (showHudPill) {
                                char hudBuf[32];
                                std::snprintf(hudBuf, sizeof(hudBuf), "Opacity %d%%",
                                              static_cast<int>(std::lround(state.glass_opacity * 100.0f)));
                                ImGui::ShowWindowChromeHud(state, hudBuf);
                            }
#endif
                        } else {
                            const float oldSat = state.opaque_saturation;
                            float newSat = std::round((oldSat + dir * step) * 100.0f) * 0.01f;
                            newSat = (std::max)(0.0f, (std::min)(1.0f, newSat));
                            if (std::fabs(newSat - oldSat) > 0.001f) {
                                state.opaque_saturation = newSat;
                                ApplyWindowBgAlpha(hostVal, state);
                                win.MarkUserStateDirty();
                            }
#if defined(IMGEE_WINDOW_CHROME_HUD_READOUT_DEFINED)
                            if (showHudPill) {
                                char hudBuf[32];
                                std::snprintf(hudBuf, sizeof(hudBuf), "Tint %d%%",
                                              static_cast<int>(std::lround(state.opaque_saturation * 100.0f)));
                                ImGui::ShowWindowChromeHud(state, hudBuf);
                            }
#endif
                        }
                        io.MouseWheel = 0.0f;
                    }
                }
            }
        });
    }

#if defined(IMGEE_WINDOW_CHROME_DOCK_DEFINED)
    // 9b. Monitor-Edge Docking toggle & dock preference edits (2D in-sim only)
    if (act.dock_prefs_changed && win.IsDockable()) {
        DockConfig dcfg = win.GetDockConfig();
        dcfg.visibility  = (act.new_dock_visibility == 1)
            ? DockVisibility::AutoHideUntilHover : DockVisibility::AlwaysShowTab;
        dcfg.expand_mode = (act.new_dock_expand_mode == 0)
            ? DockExpandMode::ClickToRestoreFloating
            : ((act.new_dock_expand_mode == 1)
                ? DockExpandMode::EdgeDrawerClickToggle
                : DockExpandMode::EdgeDrawerHoverPeek);
        win.SetDockConfig(dcfg);
    }
    if (act.dock_toggled && win.IsDockable() && !host.is_in_vr && !host.is_popped_out) {
        if (act.want_dock) {
            if (!win.IsDocked() && !win.IsPeekExpanded()) {
                // Auto-pick nearest outer edge (default Right at current vertical fraction)
                DockEdge chosen = DockEdge::Right;
                float frac = 0.5f;
                float fx = 0.5f, fy = 0.5f;
                if (win.GetAnchorMonitorFraction(WindowAnchor::Center(), fx, fy)) {
                    chosen = (fx < 0.5f) ? DockEdge::Left : DockEdge::Right;
                    frac   = fy;
                }
                win.DockToEdge(chosen, frac, -1);
            } else if (win.IsPeekExpanded()) {
                win.CollapseDockedPeek();
            }
        } else {
            if (win.IsDocked()) {
                if (win.GetDockConfig().expand_mode == DockExpandMode::ClickToRestoreFloating) {
                    win.UndockToFloating();
                } else {
                    win.ExpandDockedPeek();
                }
            } else if (win.IsPeekExpanded()) {
                win.UndockToFloating();
            }
        }
    }
#endif

    // 10. Optional default close behavior
    if (autoHandleClose && act.close_requested) {
        win.SetVisible(false);
    }
}

// ---------------------------------------------------------------------------
// Layer-3 Combined Persistence String Codec (Window + Dock + WindowChrome)
// ---------------------------------------------------------------------------
// Uses canonical theme names ("Charcoal", "Rusty", "Dark", "Classic", "Light")
// and merges Layer-1 ImgWindow::ExportWindowStateString() with Layer-2 chrome
// keys into a single newline-free ASCII line. Unknown keys are silently ignored.

inline const char* CanonicalChromeThemeName(int themeIndex) {
#if defined(IMGEE_WINDOW_CHROME_SERIALIZE_DEFINED)
    return ImGui::WindowChromeThemeName(themeIndex);
#else
    switch (themeIndex) {
        case ImGui::WindowChromeTheme_Charcoal: return "Charcoal";
        case ImGui::WindowChromeTheme_Rusty:    return "Rusty";
        case ImGui::WindowChromeTheme_Dark:     return "Dark";
        case ImGui::WindowChromeTheme_Classic:  return "Classic";
        case ImGui::WindowChromeTheme_Light:    return "Light";
        default:                                return "Charcoal";
    }
#endif
}

inline int CanonicalChromeThemeFromName(const char* name, int fallback = ImGui::WindowChromeTheme_Charcoal) {
#if defined(IMGEE_WINDOW_CHROME_SERIALIZE_DEFINED)
    return ImGui::WindowChromeThemeFromName(name, fallback);
#else
    if (!name || !*name) return fallback;
    if (std::strcmp(name, "Charcoal") == 0) return ImGui::WindowChromeTheme_Charcoal;
    if (std::strcmp(name, "Rusty")    == 0) return ImGui::WindowChromeTheme_Rusty;
    if (std::strcmp(name, "Dark")     == 0) return ImGui::WindowChromeTheme_Dark;
    if (std::strcmp(name, "Classic")  == 0) return ImGui::WindowChromeTheme_Classic;
    if (std::strcmp(name, "Light")    == 0) return ImGui::WindowChromeTheme_Light;
    return fallback;
#endif
}

inline size_t ExportStateString(
    const ImgWindow& win,
    const ImGui::WindowChromeState& state,
    char* outBuf,
    size_t cap)
{
    if (!outBuf || cap == 0) return 0;
    size_t pos = win.ExportWindowStateString(outBuf, cap);
    if (pos >= cap - 1) {
        outBuf[cap - 1] = '\0';
        return pos;
    }
#if defined(IMGEE_WINDOW_CHROME_SERIALIZE_DEFINED)
    char chromeBuf[192];
    const size_t cn = ImGui::SerializeWindowChromeState(state, chromeBuf, sizeof(chromeBuf));
    if (cn > 0 && pos + 1 < cap) {
        outBuf[pos++] = ';';
        const size_t avail = (cap - 1) - pos;
        const size_t take  = (cn < avail) ? cn : avail;
        std::memcpy(outBuf + pos, chromeBuf, take);
        pos += take;
        outBuf[pos] = '\0';
    }
#else
    const int n = std::snprintf(
        outBuf + pos, cap - pos,
        ";theme=%s;glass=%d;alpha=%.2f;sat=%.2f;cur=%d",
        CanonicalChromeThemeName(state.theme_index),
        state.glass_on ? 1 : 0,
        static_cast<double>(state.glass_opacity),
        static_cast<double>(state.opaque_saturation),
        state.dynamic_cursors ? 1 : 0);
    if (n > 0) {
        const size_t avail = (cap - 1) - pos;
        pos += (static_cast<size_t>(n) < avail) ? static_cast<size_t>(n) : avail;
    }
    outBuf[pos] = '\0';
#endif
    return pos;
}

inline std::string ExportStateString(
    const ImgWindow& win,
    const ImGui::WindowChromeState& state)
{
    char buf[512];
    const size_t n = ExportStateString(win, state, buf, sizeof(buf));
    return std::string(buf, n);
}

inline bool ImportStateString(
    ImgWindow& win,
    ImGui::WindowChromeState& state,
    const char* str,
    WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin)
{
    if (!str || !*str) return false;
    bool ok = win.ImportWindowStateString(str, sanitizeMode);

#if defined(IMGEE_WINDOW_CHROME_SERIALIZE_DEFINED)
    if (ImGui::DeserializeWindowChromeState(str, state)) {
        ok = true;
    }
#else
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

        if (keyLen == 5 && std::strncmp(tokStart, "theme", 5) == 0) {
            state.theme_index = CanonicalChromeThemeFromName(vbuf, state.theme_index);
            ok = true;
        } else if (keyLen == 5 && std::strncmp(tokStart, "glass", 5) == 0) {
            int g = 1;
            if (std::sscanf(vbuf, "%d", &g) == 1) { state.glass_on = (g != 0); ok = true; }
        } else if (keyLen == 5 && std::strncmp(tokStart, "alpha", 5) == 0) {
            float a = 0.95f;
            if (std::sscanf(vbuf, "%f", &a) == 1 && a >= 0.0f && a <= 1.0f) { state.glass_opacity = a; ok = true; }
        } else if (keyLen == 3 && std::strncmp(tokStart, "sat", 3) == 0) {
            float s = 1.00f;
            if (std::sscanf(vbuf, "%f", &s) == 1 && s >= 0.0f && s <= 1.0f) { state.opaque_saturation = s; ok = true; }
        } else if (keyLen == 3 && std::strncmp(tokStart, "cur", 3) == 0) {
            int c = 1;
            if (std::sscanf(vbuf, "%d", &c) == 1) { state.dynamic_cursors = (c != 0); ok = true; }
        } else if (keyLen == 4 && std::strncmp(tokStart, "zoom", 4) == 0) {
            float z = 1.0f;
            if (std::sscanf(vbuf, "%f", &z) == 1 && z >= 0.25f && z <= 4.0f) { state.SetZoom(z); ok = true; }
        }
    }
#endif
    win.SetCurrentZoomScale(state.GetZoom());
    win.SetImgCursorHandling(state.dynamic_cursors);
    return ok;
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

    /** Exports combined Layer-1 (geometry + 1.0x baseline + anchor + zoom + dock)
     *  and Layer-2 (theme + glass + opacity + saturation + cursors) state as a
     *  single newline-free ASCII string. */
    std::string ExportStateString() const {
        return ImgWindowChrome::ExportStateString(*this, mChromeState);
    }
    size_t ExportStateString(char* outBuf, size_t cap) const {
        return ImgWindowChrome::ExportStateString(*this, mChromeState, outBuf, cap);
    }

    /** Restores combined Layer-1 + Layer-2 state from a string produced by ExportStateString(). */
    bool ImportStateString(
        const char* str,
        WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin)
    {
        const bool ok = ImgWindowChrome::ImportStateString(*this, mChromeState, str, sanitizeMode);
        if (ok) {
            mChromeThemeApplied = false;
        }
        return ok;
    }

    /** Optional automatic Phase-2 Transient Transparent Canvas Expansion for compact
     *  Widget / Strip windows when the [Gear] configurator or strip popup needs extra headroom. */
    void SetAutoTransientCanvas(bool enable, int padX = 120, int padBottom = 220) {
        mAutoTransientCanvas  = enable;
        mTransientPadX        = (padX >= 0) ? padX : 0;
        mTransientPadBottom   = (padBottom >= 0) ? padBottom : 0;
    }
    bool GetAutoTransientCanvas() const { return mAutoTransientCanvas; }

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

#if defined(IMGEE_WINDOW_CHROME_DOCK_DEFINED)
        // Collapsed Docked tab / auto-hide sensor strip renders compact pill only
        if (IsDocked()) {
            ImGui::WindowChromeActions dockAct;
            ImGui::DrawWindowDockTab(mChromeConfig, host, mChromeState, dockAct);
            ImgWindowChrome::ApplyActions(*this, mChromeConfig, host, mChromeState, dockAct, true, false);
            return;
        }
#endif

        ImGui::DrawWindowChromeBackdrop(host, mChromeState);
        const ImGui::WindowChromeActions act =
            ImGui::DrawWindowChromeBar(mChromeConfig, host, mChromeState);

        ImgWindowChrome::ApplyActions(*this, mChromeConfig, host, mChromeState, act, true, false);

        if (mAutoTransientCanvas && IsInsideSim() && !IsDocked()) {
            bool wantCanvas = mChromeState.configurator_open;
#if defined(IMGEE_WINDOW_CHROME_DOCK_DEFINED)
            wantCanvas = wantCanvas || act.want_transient_canvas;
#endif
            if (wantCanvas) {
                RequestTransientCanvasExpansion(mTransientPadX, 0, mTransientPadX, mTransientPadBottom);
            } else if (IsTransientCanvasExpanded()) {
                CollapseTransientCanvas();
            }
        }

        bool anyChromePersistedChange = false;
        if (act.theme_changed || act.glass_changed || act.opacity_changed) {
            anyChromePersistedChange = true;
            onChromeAppearanceChanged(
                mChromeState.theme_index,
                mChromeState.glass_on,
                mChromeState.glass_opacity,
                mChromeState.opaque_saturation);
        }
        if (act.zoom_committed) {
            anyChromePersistedChange = true;
            onChromeZoomCommitted(act.to_zoom);
        }
        if (act.cursors_changed) {
            anyChromePersistedChange = true;
            onChromeCursorsChanged(mChromeState.dynamic_cursors);
        }
        if (anyChromePersistedChange) {
            MarkUserStateDirty();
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
    float                     mTopRightInset       = 0.0f;
    bool                      mChromeThemeApplied  = false;
    bool                      mAutoTransientCanvas = false;
    int                       mTransientPadX       = 120;
    int                       mTransientPadBottom  = 220;
};

#endif // IMGUI_WINDOW_CHROME_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGWINDOWCHROME_H
