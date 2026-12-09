/*
 * XPLMDyn -- Version-Safe Dynamic XPLM Loader (Umbrella Header)
 *
 * Pure header-only C++11 dynamic loader for X-Plane SDK 3.01 through 4.40+.
 * Compile your plugin at your minimum safe XPLM baseline (e.g. -DXPLM301,
 * -DXPLM200..400, or -DXPLM200..430 without -DXPLM440) and call any newer
 * XPLM API through XPLMDyn::XPLM...(...) with zero load-time dlopen links
 * and zero structSize ABI contamination.
 *
 * Zero dependency on ImgWindow or ImGui.
 *
 * Optional per-module opt-out macros (define before including xplm_dyn.h):
 *   XPLMDYN_DISABLE_DATA_ACCESS
 *   XPLMDYN_DISABLE_WEATHER
 *   XPLMDYN_DISABLE_NAVIGATION
 *   XPLMDYN_DISABLE_PLUGIN
 *   XPLMDYN_DISABLE_UTILITIES
 *   XPLMDYN_DISABLE_DISPLAY
 *   XPLMDYN_DISABLE_SOUND
 *   XPLMDYN_DISABLE_INSTANCE
 *   XPLMDYN_DISABLE_PLANES
 *   XPLMDYN_DISABLE_PANEL_GRAPHICS
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef XPLM_DYN_H
#define XPLM_DYN_H

#include "xplm_dyn_core.h"

#ifndef XPLMDYN_DISABLE_DATA_ACCESS
#include "xplm_dyn_data_access.h"
#endif

#ifndef XPLMDYN_DISABLE_WEATHER
#include "xplm_dyn_weather.h"
#endif

#ifndef XPLMDYN_DISABLE_NAVIGATION
#include "xplm_dyn_navigation.h"
#endif

#ifndef XPLMDYN_DISABLE_PLUGIN
#include "xplm_dyn_plugin.h"
#endif

#ifndef XPLMDYN_DISABLE_UTILITIES
#include "xplm_dyn_utilities.h"
#endif

#ifndef XPLMDYN_DISABLE_DISPLAY
#include "xplm_dyn_display.h"
#endif

#ifndef XPLMDYN_DISABLE_SOUND
#include "xplm_dyn_sound.h"
#endif

#ifndef XPLMDYN_DISABLE_INSTANCE
#include "xplm_dyn_instance.h"
#endif

#ifndef XPLMDYN_DISABLE_PLANES
#include "xplm_dyn_planes.h"
#endif

#ifndef XPLMDYN_DISABLE_PANEL_GRAPHICS
#include "xplm_dyn_panel_graphics.h"
#endif

#endif // XPLM_DYN_H
