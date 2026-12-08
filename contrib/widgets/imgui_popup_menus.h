#pragma once
#ifndef IMGUI_CONTRIB_FORWARD_IMGUI_POPUP_MENUS_H
#define IMGUI_CONTRIB_FORWARD_IMGUI_POPUP_MENUS_H
#if defined(__has_include)
  #if !__has_include("../ImGee/widgets/imgui_popup_menus.h")
    #error "ImgWindow/contrib/ImGee submodule is not initialized! Please run: git submodule update --init --recursive"
  #endif
#endif
#include "../ImGee/widgets/imgui_popup_menus.h"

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
#endif
