/*
 * DynaXPLM -- XPLMPlugin.h Dynamic APIs & Messages (XPLM 301 - 440)
 *
 * Covers plugin message IDs (VR, release planes, FMOD banks, DataRefs added,
 * weather delivered, pro license changed) and XPLM 440's XPLMReloadThisPlugin.
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_PLUGIN_H
#define DYNA_XPLM_PLUGIN_H

#include "dyna_XPLMCore.h"
#include "XPLMPlugin.h"

// Macro-safe XPLM message constants (defined if missing from baseline headers).
#ifndef XPLM_MSG_ENTERED_VR
#define XPLM_MSG_ENTERED_VR 109
#endif
#ifndef XPLM_MSG_EXITING_VR
#define XPLM_MSG_EXITING_VR 110
#endif
#ifndef XPLM_MSG_RELEASE_PLANES
#define XPLM_MSG_RELEASE_PLANES 111
#endif
#ifndef XPLM_MSG_FMOD_BANK_LOADED
#define XPLM_MSG_FMOD_BANK_LOADED 112
#endif
#ifndef XPLM_MSG_FMOD_BANK_UNLOADING
#define XPLM_MSG_FMOD_BANK_UNLOADING 113
#endif
#ifndef XPLM_MSG_DATAREFS_ADDED
#define XPLM_MSG_DATAREFS_ADDED 114
#endif
#ifndef XPLM_MSG_WEATHER_DELIVERED
#define XPLM_MSG_WEATHER_DELIVERED 115
#endif
#ifndef XPLM_MSG_PRO_LICENSE_CHANGED
#define XPLM_MSG_PRO_LICENSE_CHANGED 116
#endif

namespace DynaXPLM {

static constexpr int kMsgEnteredVR          = 109;
static constexpr int kMsgExitingVR          = 110;
static constexpr int kMsgReleasePlanes      = 111;
static constexpr int kMsgFmodBankLoaded     = 112;
static constexpr int kMsgFmodBankUnloading  = 113;
static constexpr int kMsgDataRefsAdded      = 114;
static constexpr int kMsgWeatherDelivered   = 115;
static constexpr int kMsgProLicenseChanged  = 116;

// ---------------------------------------------------------------------------
// XPLMReloadThisPlugin (XPLM 440)
// ---------------------------------------------------------------------------
typedef void (*XPLMReloadThisPlugin_f)(int forReplacement);

inline XPLMReloadThisPlugin_f Get_XPLMReloadThisPlugin() {
    static XPLMReloadThisPlugin_f s_fn =
        Detail::FindSymbol<XPLMReloadThisPlugin_f>("XPLMReloadThisPlugin");
    return s_fn;
}
inline bool Has_XPLMReloadThisPlugin() { return Get_XPLMReloadThisPlugin() != nullptr; }
inline void XPLMReloadThisPlugin(int forReplacement) {
    XPLMReloadThisPlugin_f fn = Get_XPLMReloadThisPlugin();
    if (fn != nullptr) {
        fn(forReplacement);
    }
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_PLUGIN_H
