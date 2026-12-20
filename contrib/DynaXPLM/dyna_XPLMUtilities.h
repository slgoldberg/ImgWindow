/*
 * DynaXPLM -- XPLMUtilities.h Dynamic APIs & Constants (XPLM 400 / 440)
 *
 * Covers xplm_Language_Ukrainian (XPLM 400), XPLMGetProLicenseStatus (XPLM 440),
 * and XPLMReturnString (XPLM 440, required by Browser Window/Avionics callbacks).
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_UTILITIES_H
#define DYNA_XPLM_UTILITIES_H

#include "dyna_XPLMCore.h"

namespace DynaXPLM {

enum {
    xplm_Language_Ukrainian                  = 11
};

enum {
    xplm_ProLicense_Unknown                  = 0,
    xplm_ProLicense_NotLicensed              = 1,
    xplm_ProLicense_Licensed                 = 2
};
typedef int XPLMProLicenseStatus;

// ---------------------------------------------------------------------------
// XPLMGetProLicenseStatus (XPLM 440)
// ---------------------------------------------------------------------------
typedef XPLMProLicenseStatus (*XPLMGetProLicenseStatus_f)(void);

inline XPLMGetProLicenseStatus_f Get_XPLMGetProLicenseStatus() {
    static XPLMGetProLicenseStatus_f s_fn =
        Detail::FindSymbol<XPLMGetProLicenseStatus_f>("XPLMGetProLicenseStatus");
    return s_fn;
}
inline bool Has_XPLMGetProLicenseStatus() { return Get_XPLMGetProLicenseStatus() != nullptr; }
inline XPLMProLicenseStatus XPLMGetProLicenseStatus() {
    XPLMGetProLicenseStatus_f fn = Get_XPLMGetProLicenseStatus();
    return (fn != nullptr) ? fn() : xplm_ProLicense_Unknown;
}

// ---------------------------------------------------------------------------
// XPLMReturnString (XPLM 440 -- Browser Window / Avionics string callback return)
// ---------------------------------------------------------------------------
// Copies inString into X-Plane's host-managed callback return slot. Must only
// be called inside an XPLM callback whose return type is const char* (e.g.
// XPLMBrowserCallback_f / XPLMAvionicsBrowserCallback_f).
typedef const char* (*XPLMReturnString_f)(const char* inString);

inline XPLMReturnString_f Get_XPLMReturnString() {
    static XPLMReturnString_f s_fn =
        Detail::FindSymbol<XPLMReturnString_f>("XPLMReturnString");
    return s_fn;
}
inline bool Has_XPLMReturnString() { return Get_XPLMReturnString() != nullptr; }
inline const char* XPLMReturnString(const char* inString) {
    XPLMReturnString_f fn = Get_XPLMReturnString();
    return (fn != nullptr) ? fn(inString) : nullptr;
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_UTILITIES_H
