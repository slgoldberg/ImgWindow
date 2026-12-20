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
        return (w != nullptr && w->IsWindowMoving());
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
#endif // IMGUI_CONTRIB_IMGEE_H
