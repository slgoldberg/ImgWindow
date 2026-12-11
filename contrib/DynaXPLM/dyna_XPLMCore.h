/*
 * DynaXPLM -- Version-Safe Dynamic XPLM Loader (Core)
 *
 * Pure header-only C++11 dynamic symbol loader and version-delta ABI header
 * for X-Plane's XPLM SDK (XPLM 301 through XPLM 440+).
 *
 * Design principles:
 *   1. Zero dependency on ImgWindow or ImGui -- depends only on baseline XPLM
 *      headers (XPLMDefs.h, XPLMUtilities.h, XPLMDataAccess.h).
 *   2. ALWAYS resolves XPLM 301-440+ functions dynamically via XPLMFindSymbol()
 *      inside C++11 inline function-local static caches -- even if the caller
 *      defined -DXPLM400=1 .. -DXPLM430=1 at compile time -- so a single .xpl
 *      binary loads cleanly on X-Plane 11 without dlopen/LoadLibrary failures.
 *   3. Safe to include under ANY compile-time XPLM macro baseline (pure XP11
 *      XPLM300/301, FlyWithLua's XPLM200..400, ABC's XPLM200..430, or XPLM440).
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_CORE_H
#define DYNA_XPLM_CORE_H

#include "XPLMDefs.h"
#include "XPLMUtilities.h"
#include "XPLMDataAccess.h"

#include <cstdint>
#include <cstring>

#define DYNAXPLM_VERSION         "1.0.0"
#define DYNAXPLM_VERSION_NUM     10000
#define DYNAXPLM_MAX_SDK_VERSION 440

namespace DynaXPLM {

namespace Detail {

    // Zero-overhead, -Wpedantic-clean void* -> function-pointer conversion.
    template <typename FnPtr>
    inline FnPtr FindSymbol(const char* symbolName) {
        static_assert(sizeof(FnPtr) == sizeof(void*),
                      "DynaXPLM requires a flat pointer model");
        void* sym = ::XPLMFindSymbol(symbolName);
        FnPtr fn = nullptr;
        if (sym != nullptr) {
            std::memcpy(&fn, &sym, sizeof(fn));
        }
        return fn;
    }

} // namespace Detail

// ---------------------------------------------------------------------------
// Cached Runtime Version & Capability Queries
// ---------------------------------------------------------------------------

// Returns X-Plane's numeric version from XPLMGetVersions() (e.g. 11550, 12440).
inline int XPlaneVersion() {
    static int s_xpVersion = 0;
    static bool s_queried = false;
    if (!s_queried) {
        s_queried = true;
        int xplmVersion = 0;
        XPLMHostApplicationID hostId = 0;
        ::XPLMGetVersions(&s_xpVersion, &xplmVersion, &hostId);
    }
    return s_xpVersion;
}

// Returns the host XPLM SDK version from XPLMGetVersions() (e.g. 301, 400, 410, 420, 430, 440).
inline int XPLMVersion() {
    static int s_xplmVersion = 0;
    static bool s_queried = false;
    if (!s_queried) {
        s_queried = true;
        int xpVersion = 0;
        XPLMHostApplicationID hostId = 0;
        ::XPLMGetVersions(&xpVersion, &s_xplmVersion, &hostId);
    }
    return s_xplmVersion;
}

// Returns sim/version/xplane_internal_version (e.g. 124413 for XP 12.4.4b3+).
inline int XPlaneInternalVersion() {
    static int s_internalVer = 0;
    static bool s_queried = false;
    if (!s_queried) {
        s_queried = true;
        XPLMDataRef dr = ::XPLMFindDataRef("sim/version/xplane_internal_version");
        s_internalVer = (dr != nullptr) ? ::XPLMGetDatai(dr) : 0;
    }
    return s_internalVer;
}

inline bool Has301() { return XPLMVersion() >= 301; }
inline bool Has302() { return XPLMVersion() >= 302; }
inline bool Has303() { return XPLMVersion() >= 303; }
inline bool Has400() { return XPLMVersion() >= 400; }
inline bool Has410() { return XPLMVersion() >= 410; }
inline bool Has420() { return XPLMVersion() >= 420; }
inline bool Has430() { return XPLMVersion() >= 430; }
inline bool Has440() { return XPLMVersion() >= 440; }

// True when X-Plane 12.4.4b3+ final Panel Graphics ABI is present (internal > 124412).
inline bool HasSafePanelGraphics() {
    static bool s_safe = false;
    static bool s_queried = false;
    if (!s_queried) {
        s_queried = true;
        s_safe = (::XPLMFindSymbol("XPLMCreateTexture") != nullptr) &&
                 (::XPLMFindSymbol("XPLMDrawCalls") != nullptr) &&
                 (XPlaneInternalVersion() > 124412);
    }
    return s_safe;
}

// ---------------------------------------------------------------------------
// XPLMDefs.h Delta Constants & Types (XPLM 400 / 420 / 440)
// ---------------------------------------------------------------------------

// XPLM 440 key modifier flag (XPLMDefs.h)
enum {
    xplm_CapsLockFlag                        = 32
};

// XPLM 420 cursor status constants (XPLMDefs.h)
enum {
    xplm_CursorRotateSmall                   = 4,
    xplm_CursorRotateSmallLeft               = 5,
    xplm_CursorRotateSmallRight              = 6,
    xplm_CursorRotateMedium                  = 7,
    xplm_CursorRotateMediumLeft              = 8,
    xplm_CursorRotateMediumRight             = 9,
    xplm_CursorRotateLarge                   = 10,
    xplm_CursorRotateLargeLeft               = 11,
    xplm_CursorRotateLargeRight              = 12,
    xplm_CursorUpDown                        = 13,
    xplm_CursorDown                          = 14,
    xplm_CursorUp                            = 15,
    xplm_CursorLeftRight                     = 16,
    xplm_CursorLeft                          = 17,
    xplm_CursorRight                         = 18,
    xplm_CursorButton                        = 19,
    xplm_CursorHandle                        = 20,
    xplm_CursorFourArrows                    = 21,
    xplm_CursorSplitterH                     = 22,
    xplm_CursorSplitterV                     = 23,
    xplm_CursorText                          = 24
};

// XPLM 420 graphics texture IDs (XPLMGraphics.h)
enum {
    xplm_Tex_Radar_Pilot                     = 3,
    xplm_Tex_Radar_Copilot                   = 4
};

// XPLM 400 fixed string container (present in SDK 4.x XPLMDefs.h, absent in SDK 3.x).
struct FixedString150_t {
    char buffer[150];
};
typedef FixedString150_t XPLMFixedString150_t;

} // namespace DynaXPLM

#ifndef DYNAXPLM_NO_SHORT_NAMESPACE
namespace dyna = DynaXPLM;
#endif

#endif // DYNA_XPLM_CORE_H
