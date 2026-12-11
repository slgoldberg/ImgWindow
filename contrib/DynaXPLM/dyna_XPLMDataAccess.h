/*
 * DynaXPLM -- XPLMDataAccess.h Dynamic APIs (XPLM 400)
 *
 * Covers X-Plane 12 DataRef inspection:
 *   - XPLMCountDataRefs
 *   - XPLMGetDataRefsByIndex
 *   - XPLMGetDataRefInfo (+ XPLMDataRefInfo_t)
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_DATA_ACCESS_H
#define DYNA_XPLM_DATA_ACCESS_H

#include "dyna_XPLMCore.h"

namespace DynaXPLM {

// XPLMDataRefInfo_t (introduced in XPLM400, unchanged through XPLM440).
// Aliases ::XPLMDataRefInfo_t when XPLM400 is defined at compile time so callers
// can pass either ::XPLMDataRefInfo_t* or DynaXPLM::XPLMDataRefInfo_t* seamlessly.
#if defined(XPLM400)
typedef ::XPLMDataRefInfo_t XPLMDataRefInfo_t;
#else
struct XPLMDataRefInfo_t {
    int            structSize;
    const char*    name;
    XPLMDataTypeID type;
    int            writable;
    XPLMPluginID   owner;
};
#endif

// ---------------------------------------------------------------------------
// XPLMCountDataRefs (XPLM 400)
// ---------------------------------------------------------------------------
typedef int (*XPLMCountDataRefs_f)(void);

inline XPLMCountDataRefs_f Get_XPLMCountDataRefs() {
    static XPLMCountDataRefs_f s_fn = Detail::FindSymbol<XPLMCountDataRefs_f>("XPLMCountDataRefs");
    return s_fn;
}
inline bool Has_XPLMCountDataRefs() { return Get_XPLMCountDataRefs() != nullptr; }
inline int XPLMCountDataRefs() {
    XPLMCountDataRefs_f fn = Get_XPLMCountDataRefs();
    return (fn != nullptr) ? fn() : 0;
}

// ---------------------------------------------------------------------------
// XPLMGetDataRefsByIndex (XPLM 400)
// ---------------------------------------------------------------------------
typedef void (*XPLMGetDataRefsByIndex_f)(int offset, int count, XPLMDataRef outDataRefs[]);

inline XPLMGetDataRefsByIndex_f Get_XPLMGetDataRefsByIndex() {
    static XPLMGetDataRefsByIndex_f s_fn =
        Detail::FindSymbol<XPLMGetDataRefsByIndex_f>("XPLMGetDataRefsByIndex");
    return s_fn;
}
inline bool Has_XPLMGetDataRefsByIndex() { return Get_XPLMGetDataRefsByIndex() != nullptr; }
inline void XPLMGetDataRefsByIndex(int offset, int count, XPLMDataRef outDataRefs[]) {
    XPLMGetDataRefsByIndex_f fn = Get_XPLMGetDataRefsByIndex();
    if (fn != nullptr) {
        fn(offset, count, outDataRefs);
    }
}

// ---------------------------------------------------------------------------
// XPLMGetDataRefInfo (XPLM 400)
// ---------------------------------------------------------------------------
typedef void (*XPLMGetDataRefInfo_f)(XPLMDataRef inDataRef, XPLMDataRefInfo_t* outInfo);

inline XPLMGetDataRefInfo_f Get_XPLMGetDataRefInfo() {
    static XPLMGetDataRefInfo_f s_fn =
        Detail::FindSymbol<XPLMGetDataRefInfo_f>("XPLMGetDataRefInfo");
    return s_fn;
}
inline bool Has_XPLMGetDataRefInfo() { return Get_XPLMGetDataRefInfo() != nullptr; }
inline void XPLMGetDataRefInfo(XPLMDataRef inDataRef, XPLMDataRefInfo_t* outInfo) {
    XPLMGetDataRefInfo_f fn = Get_XPLMGetDataRefInfo();
    if (fn != nullptr) {
        fn(inDataRef, outInfo);
    }
}

// Convenience helper: zero-initializes outInfo, stamps structSize, and queries XPLMGetDataRefInfo.
// Returns true if XPLMGetDataRefInfo is available and outInfo != nullptr.
inline bool GetDataRefInfoSafe(XPLMDataRef inDataRef, XPLMDataRefInfo_t* outInfo) {
    XPLMGetDataRefInfo_f fn = Get_XPLMGetDataRefInfo();
    if (fn == nullptr || outInfo == nullptr) {
        return false;
    }
    std::memset(outInfo, 0, sizeof(XPLMDataRefInfo_t));
    outInfo->structSize = static_cast<int>(sizeof(XPLMDataRefInfo_t));
    fn(inDataRef, outInfo);
    return true;
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_DATA_ACCESS_H
