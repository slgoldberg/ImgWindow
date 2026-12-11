/*
 * DynaXPLM -- Version-Safe Dynamic XPLM Loader (Umbrella Header)
 *
 * Pure header-only C++11 dynamic loader for X-Plane SDK 3.01 through 4.40+.
 * Compile your plugin at your minimum safe XPLM baseline (e.g. -DXPLM301,
 * -DXPLM200..400, or -DXPLM200..430 without -DXPLM440) and call any newer
 * XPLM API through DynaXPLM::XPLM...(...) with zero load-time dlopen links
 * and zero structSize ABI contamination.
 *
 * Zero dependency on ImgWindow or ImGui.
 *
 * Optional per-module opt-out macros (define before including DynaXPLM.h):
 *   DYNAXPLM_DISABLE_DATA_ACCESS
 *   DYNAXPLM_DISABLE_WEATHER
 *   DYNAXPLM_DISABLE_NAVIGATION
 *   DYNAXPLM_DISABLE_PLUGIN
 *   DYNAXPLM_DISABLE_UTILITIES
 *   DYNAXPLM_DISABLE_DISPLAY
 *   DYNAXPLM_DISABLE_SOUND
 *   DYNAXPLM_DISABLE_INSTANCE
 *   DYNAXPLM_DISABLE_PLANES
 *   DYNAXPLM_DISABLE_PANEL_GRAPHICS
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_H
#define DYNA_XPLM_H

#include "dyna_XPLMCore.h"

#ifndef DYNAXPLM_DISABLE_DATA_ACCESS
#include "dyna_XPLMDataAccess.h"
#endif

#ifndef DYNAXPLM_DISABLE_WEATHER
#include "dyna_XPLMWeather.h"
#endif

#ifndef DYNAXPLM_DISABLE_NAVIGATION
#include "dyna_XPLMNavigation.h"
#endif

#ifndef DYNAXPLM_DISABLE_PLUGIN
#include "dyna_XPLMPlugin.h"
#endif

#ifndef DYNAXPLM_DISABLE_UTILITIES
#include "dyna_XPLMUtilities.h"
#endif

#ifndef DYNAXPLM_DISABLE_DISPLAY
#include "dyna_XPLMDisplay.h"
#endif

#ifndef DYNAXPLM_DISABLE_SOUND
#include "dyna_XPLMSound.h"
#endif

#ifndef DYNAXPLM_DISABLE_INSTANCE
#include "dyna_XPLMInstance.h"
#endif

#ifndef DYNAXPLM_DISABLE_PLANES
#include "dyna_XPLMPlanes.h"
#endif

#ifndef DYNAXPLM_DISABLE_PANEL_GRAPHICS
#include "dyna_XPLMPanelGraphics.h"
#endif

#endif // DYNA_XPLM_H
