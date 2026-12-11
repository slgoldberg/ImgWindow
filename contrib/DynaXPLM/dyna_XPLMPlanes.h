/*
 * DynaXPLM -- XPLMPlanes.h Dynamic APIs (XPLM 430)
 *
 * Covers JSON flight initialization & updates:
 *   - XPLMInitResult enum
 *   - XPLMInitFlight
 *   - XPLMUpdateFlight
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_PLANES_H
#define DYNA_XPLM_PLANES_H

#include "dyna_XPLMCore.h"

namespace DynaXPLM {

enum {
    xplm_Init_Success                        = 0,
    xplm_Init_Invalid                        = 1,
    xplm_Init_MissingAircraft                = 2,
    xplm_Init_MissingLivery                  = 3,
    xplm_Init_MissingAirport                 = 4,
    xplm_Init_MissingRamp                    = 5,
    xplm_Init_MissingRunway                  = 6
};
typedef int XPLMInitResult;

typedef XPLMInitResult (*XPLMInitFlight_f)(const char* inJsonData);
inline XPLMInitFlight_f Get_XPLMInitFlight() {
    static XPLMInitFlight_f s_fn =
        Detail::FindSymbol<XPLMInitFlight_f>("XPLMInitFlight");
    return s_fn;
}
inline bool Has_XPLMInitFlight() { return Get_XPLMInitFlight() != nullptr; }
inline XPLMInitResult XPLMInitFlight(const char* inJsonData) {
    XPLMInitFlight_f fn = Get_XPLMInitFlight();
    return (fn != nullptr) ? fn(inJsonData) : xplm_Init_Invalid;
}

typedef XPLMInitResult (*XPLMUpdateFlight_f)(const char* inJsonData);
inline XPLMUpdateFlight_f Get_XPLMUpdateFlight() {
    static XPLMUpdateFlight_f s_fn =
        Detail::FindSymbol<XPLMUpdateFlight_f>("XPLMUpdateFlight");
    return s_fn;
}
inline bool Has_XPLMUpdateFlight() { return Get_XPLMUpdateFlight() != nullptr; }
inline XPLMInitResult XPLMUpdateFlight(const char* inJsonData) {
    XPLMUpdateFlight_f fn = Get_XPLMUpdateFlight();
    return (fn != nullptr) ? fn(inJsonData) : xplm_Init_Invalid;
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_PLANES_H
