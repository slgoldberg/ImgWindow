// ============================================================================
// ImGee: Package Forwarding Header (contrib/imgee.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg) and the Rogers
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Primary package forwarding header for the ImGee suite:
//   #include "ImgWindow/contrib/imgee.h"
//
// Forwards directly to the canonical ImGee master suite header:
//   #include "ImGee/imgee.h"
// ============================================================================

#pragma once

#ifndef IMGUI_CONTRIB_IMGEE_H
#define IMGUI_CONTRIB_IMGEE_H

#if defined(__has_include)
  #if !__has_include("ImGee/imgee.h")
    #error "ImgWindow/contrib/ImGee submodule is not initialized! Please run: git submodule update --init --recursive"
  #endif
#endif
#include "ImGee/imgee.h"

// Automatically synchronize ImgWindow's software-cursor gate with ImGee's global
// dynamic cursor setting (ImGui::SetDynamicCursorsEnabled) whenever both headers
// are present in a translation unit (zero mandatory coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_DYNAMIC_CURSORS_DEFINED)
namespace ImgWindowImGeeBridge {
    struct AutoWireDynamicCursors {
        AutoWireDynamicCursors() {
            if (ImgWindow::GetDynamicCursorQueryCallback() == nullptr) {
                ImgWindow::SetDynamicCursorQueryCallback(&ImGui::GetDynamicCursorsEnabled);
            }
        }
    };
    static AutoWireDynamicCursors s_AutoWireDynamicCursors;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's TimedTooltip window-moving suppression with
// ImgWindow::GetCurrentBuildingWindow()->IsWindowMoving() ((bool)dragWhat)
// whenever both headers are present in a translation unit (zero coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED) && !defined(IMGWINDOW_TOOLTIP_MOVING_AUTOWIRED)
#define IMGWINDOW_TOOLTIP_MOVING_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline bool QueryCurrentImgWindowMoving() {
        ImgWindow* w = ImgWindow::GetCurrentBuildingWindow();
        return (w != nullptr && (w->IsWindowMoving() || w->IsHostGestureSuppressingTooltips()));
    }
    struct AutoWireTooltipWindowMoving {
        AutoWireTooltipWindowMoving() {
            if (ImGui::TimedTooltip::GetHostWindowMovingCallback() == nullptr) {
                ImGui::TimedTooltip::SetHostWindowMovingCallback(&QueryCurrentImgWindowMoving);
            }
        }
    };
    static AutoWireTooltipWindowMoving s_AutoWireTooltipWindowMoving;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's discrete picker wheel ratchet interval (0.40s for VR
// laser wands, 0.0f in 2D desktop and when VR 3D Mouse Cursor is active) with ImgWindow
// whenever both headers are present in a translation unit (zero mandatory coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED) && !defined(IMGWINDOW_DISCRETE_WHEEL_AUTOWIRED)
#define IMGWINDOW_DISCRETE_WHEEL_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline float QueryCurrentImgWindowDiscreteWheelInterval() {
        ImgWindow* w = ImgWindow::GetCurrentBuildingWindow();
        return (w != nullptr && w->IsUsingVrWand()) ? 0.40f : 0.0f;
    }
    struct AutoWireDiscreteWheelRatchet {
        AutoWireDiscreteWheelRatchet() {
            if (ImGui::GetDiscreteWheelMinIntervalCallback() == nullptr) {
                ImGui::SetDiscreteWheelMinIntervalCallback(&QueryCurrentImgWindowDiscreteWheelInterval);
            }
        }
    };
    static AutoWireDiscreteWheelRatchet s_AutoWireDiscreteWheelRatchet;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's TimedTooltip hoverless-pointer query (true strictly
// in VR laser-wand mode; false in 2D desktop and when VR 3D Mouse Cursor is active) with
// ImgWindow whenever both headers are present in a translation unit (zero coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_TIMED_TOOLTIP_HOVERLESS_CALLBACK_DEFINED) && !defined(IMGWINDOW_TOOLTIP_HOVERLESS_AUTOWIRED)
#define IMGWINDOW_TOOLTIP_HOVERLESS_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline bool QueryCurrentImgWindowHoverlessPointer() {
        ImgWindow* w = ImgWindow::GetCurrentBuildingWindow();
        return (w != nullptr && w->IsUsingVrWand());
    }
    struct AutoWireTooltipHoverlessPointer {
        AutoWireTooltipHoverlessPointer() {
            if (ImGui::TimedTooltip::GetHostHoverlessPointerCallback() == nullptr) {
                ImGui::TimedTooltip::SetHostHoverlessPointerCallback(&QueryCurrentImgWindowHoverlessPointer);
            }
        }
    };
    static AutoWireTooltipHoverlessPointer s_AutoWireTooltipHoverlessPointer;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's ToastManager hoverless-pointer query (true strictly
// in VR laser-wand mode; false in 2D desktop and when VR 3D Mouse Cursor is active) with
// ImgWindow whenever both headers are present in a translation unit (zero coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_TOAST_HOVERLESS_CALLBACK_DEFINED) && !defined(IMGWINDOW_TOAST_HOVERLESS_AUTOWIRED)
#define IMGWINDOW_TOAST_HOVERLESS_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline bool QueryCurrentImgWindowToastHoverlessPointer() {
        ImgWindow* w = ImgWindow::GetCurrentBuildingWindow();
        return (w != nullptr && w->IsUsingVrWand());
    }
    struct AutoWireToastHoverlessPointer {
        AutoWireToastHoverlessPointer() {
            if (ImGui::GetToastHostHoverlessPointerCallback() == nullptr) {
                ImGui::SetToastHostHoverlessPointerCallback(&QueryCurrentImgWindowToastHoverlessPointer);
            }
        }
    };
    static AutoWireToastHoverlessPointer s_AutoWireToastHoverlessPointer;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's TickerFeed hoverless-pointer query (true strictly
// in VR laser-wand mode; false in 2D desktop and when VR 3D Mouse Cursor is active) with
// ImgWindow whenever both headers are present in a translation unit (zero coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_TICKER_HOVERLESS_CALLBACK_DEFINED) && !defined(IMGWINDOW_TICKER_HOVERLESS_AUTOWIRED)
#define IMGWINDOW_TICKER_HOVERLESS_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline bool QueryCurrentImgWindowTickerHoverlessPointer() {
        ImgWindow* w = ImgWindow::GetCurrentBuildingWindow();
        return (w != nullptr && w->IsUsingVrWand());
    }
    struct AutoWireTickerHoverlessPointer {
        AutoWireTickerHoverlessPointer() {
            if (ImGui::GetTickerHostHoverlessPointerCallback() == nullptr) {
                ImGui::SetTickerHostHoverlessPointerCallback(&QueryCurrentImgWindowTickerHoverlessPointer);
            }
        }
    };
    static AutoWireTickerHoverlessPointer s_AutoWireTickerHoverlessPointer;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically synchronize ImGee's semantic font roles (ImFontRole::Regular .. BoldItalic,
// Headings, Tiny, and Medium for crisp dark-on-light surfaces) whenever ImgFontAtlas loads
// its Standard Typography Pack via LoadStandardFonts*() (zero coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGUI_FONT_ROLES_H) && !defined(IMGWINDOW_STANDARD_FONTS_AUTOWIRED)
#define IMGWINDOW_STANDARD_FONTS_AUTOWIRED
namespace ImgWindowImGeeBridge {
    inline void ApplyStandardFontsToImGee(const StandardFonts& f) {
        if (!f.IsLoaded()) return;
        if (f.regular)         ImGui::SetFontRole(ImGui::ImFontRole::Regular,         f.regular);
        if (f.title)           ImGui::SetFontRole(ImGui::ImFontRole::Title,           f.title);
        if (f.smallFont)       ImGui::SetFontRole(ImGui::ImFontRole::Small,           f.smallFont);
        if (f.bold)            ImGui::SetFontRole(ImGui::ImFontRole::Bold,            f.bold);
        if (f.boldLarge)       ImGui::SetFontRole(ImGui::ImFontRole::BoldLarge,       f.boldLarge);
        if (f.monospace)       ImGui::SetFontRole(ImGui::ImFontRole::Monospace,       f.monospace);
        if (f.italic)          ImGui::SetFontRole(ImGui::ImFontRole::Italic,          f.italic);
        if (f.monospaceMedium) ImGui::SetFontRole(ImGui::ImFontRole::MonospaceMedium, f.monospaceMedium);
        if (f.boldItalic)      ImGui::SetFontRole(ImGui::ImFontRole::BoldItalic,      f.boldItalic);
        if (f.boldLarge)       ImGui::SetFontRole(ImGui::ImFontRole::Heading1,        f.boldLarge);
        if (f.title)           ImGui::SetFontRole(ImGui::ImFontRole::Heading2,        f.title);
        if (f.bold)            ImGui::SetFontRole(ImGui::ImFontRole::Heading3,        f.bold);
        if (f.smallFont)       ImGui::SetFontRole(ImGui::ImFontRole::Tiny,            f.smallFont);
#if defined(IMGEE_FONT_ROLE_MEDIUM_DEFINED)
        if (f.medium)          ImGui::SetFontRole(ImGui::ImFontRole::Medium,          f.medium);
#endif
    }
    struct AutoWireStandardFonts {
        AutoWireStandardFonts() {
            if (ImgFontAtlas::GetStandardFontsLoadedCallback() == nullptr) {
                ImgFontAtlas::SetStandardFontsLoadedCallback(&ApplyStandardFontsToImGee);
            }
            if (ImgWindow::sFontAtlas && ImgWindow::sFontAtlas->HasStandardFonts()) {
                ApplyStandardFontsToImGee(ImgWindow::sFontAtlas->GetStandardFonts());
            }
        }
    };
    static AutoWireStandardFonts s_AutoWireStandardFonts;
} // namespace ImgWindowImGeeBridge
#endif

// Automatically register ImgWindow's name and version with ImGee's attribution
// widgets (ImGeeStamp / ImGeeBadge) whenever both headers are present in a TU
// (zero mandatory coupling in core ImgWindow).
#if defined(IMGWINDOW_H) && defined(IMGEE_ATTRIBUTION_BADGE_DEFINED) && !defined(IMGWINDOW_HOST_ATTRIBUTION_AUTOWIRED)
#define IMGWINDOW_HOST_ATTRIBUTION_AUTOWIRED
namespace ImgWindowImGeeBridge {
    struct AutoWireHostAttribution {
        AutoWireHostAttribution() {
            const char* existingName = nullptr;
            const char* existingVer  = nullptr;
            if (!ImGui::GetImGeeHostAttribution(&existingName, &existingVer) || !existingName || !existingName[0]) {
                ImGui::SetImGeeHostAttribution("ImgWindow", IMGWINDOW_VERSION);
            }
        }
    };
    static AutoWireHostAttribution s_AutoWireHostAttribution;
} // namespace ImgWindowImGeeBridge
#endif
#endif // IMGUI_CONTRIB_IMGEE_H
