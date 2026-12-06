#pragma once
#ifndef IMGUI_CONTRIB_FORWARD_IMGUI_TOOLTIP_EXT_H
#define IMGUI_CONTRIB_FORWARD_IMGUI_TOOLTIP_EXT_H
#if defined(__has_include)
  #if !__has_include("../../ImGee/extensions/TimedTooltip/imgui_tooltip_ext.h")
    #error "ImgWindow/contrib/ImGee submodule is not initialized! Please run: git submodule update --init --recursive"
  #endif
#endif
#include "../../ImGee/extensions/TimedTooltip/imgui_tooltip_ext.h"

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
#endif
