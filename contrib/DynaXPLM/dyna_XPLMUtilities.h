/*
 * DynaXPLM -- XPLMUtilities.h Dynamic APIs & Constants (XPLM 400 / 440)
 *
 * Covers xplm_Language_Ukrainian (XPLM 400) and XPLMGetProLicenseStatus (XPLM 440).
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

} // namespace DynaXPLM

#endif // DYNA_XPLM_UTILITIES_H
