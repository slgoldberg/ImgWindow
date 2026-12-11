/*
 * DynaXPLM -- XPLMInstance.h & XPLMScenery.h Dynamic APIs (XPLM 420 / 440)
 *
 * Covers XPLMDrawInfoDouble_t, XPLMInstanceSetAutoShift,
 * XPLMInstanceSetPositionDouble (420), plus XPLMCoordinateSpace_t,
 * XPLMInstanceObject_t, XPLMCreateInstance_t, XPLMCreateInstanceEx, and
 * XPLMInstanceSetCoordinateSpace (440).
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_INSTANCE_H
#define DYNA_XPLM_INSTANCE_H

#include "dyna_XPLMCore.h"
#include "XPLMScenery.h"
#include "XPLMInstance.h"

namespace DynaXPLM {

// XPLM 420 double-precision draw info (XPLMScenery.h)
#if defined(XPLM420)
typedef ::XPLMDrawInfoDouble_t XPLMDrawInfoDouble_t;
#else
struct XPLMDrawInfoDouble_t {
    int    structSize;
    double x;
    double y;
    double z;
    double pitch;
    double heading;
    double roll;
};
#endif

// XPLM 440 instance coordinate spaces (XPLMInstance.h)
enum {
    xplm_CoordSpace_World                    = 0,
    xplm_CoordSpace_AircraftInterior         = 1,
    xplm_CoordSpace_AircraftExterior         = 2,
    xplm_CoordSpace_Camera                   = 3
};
typedef int XPLMCoordinateSpace_t;

#if defined(XPLM440)
typedef ::XPLMInstanceObject_t XPLMInstanceObject_t;
typedef ::XPLMCreateInstance_t XPLMCreateInstance_t;
#else
struct XPLMInstanceObject_t {
    XPLMObjectRef object;
    float         x;
    float         y;
    float         z;
    float         pitch;
    float         heading;
    float         roll;
};

struct XPLMCreateInstance_t {
    int                         structSize;
    const XPLMInstanceObject_t* objects;
    int                         objectCount;
    const char**                datarefs;
    XPLMCoordinateSpace_t       coordinateSpace;
    int                         aircraftIndex;
    int                         autoShift;
};
#endif

// ---------------------------------------------------------------------------
// XPLMInstanceSetAutoShift (XPLM 420)
// ---------------------------------------------------------------------------
typedef void (*XPLMInstanceSetAutoShift_f)(XPLMInstanceRef instance);
inline XPLMInstanceSetAutoShift_f Get_XPLMInstanceSetAutoShift() {
    static XPLMInstanceSetAutoShift_f s_fn =
        Detail::FindSymbol<XPLMInstanceSetAutoShift_f>("XPLMInstanceSetAutoShift");
    return s_fn;
}
inline bool Has_XPLMInstanceSetAutoShift() { return Get_XPLMInstanceSetAutoShift() != nullptr; }
inline void XPLMInstanceSetAutoShift(XPLMInstanceRef instance) {
    XPLMInstanceSetAutoShift_f fn = Get_XPLMInstanceSetAutoShift();
    if (fn != nullptr) fn(instance);
}

// ---------------------------------------------------------------------------
// XPLMInstanceSetPositionDouble (XPLM 420)
// ---------------------------------------------------------------------------
typedef void (*XPLMInstanceSetPositionDouble_f)(
    XPLMInstanceRef instance, const XPLMDrawInfoDouble_t* new_position, const float data[]);
inline XPLMInstanceSetPositionDouble_f Get_XPLMInstanceSetPositionDouble() {
    static XPLMInstanceSetPositionDouble_f s_fn =
        Detail::FindSymbol<XPLMInstanceSetPositionDouble_f>("XPLMInstanceSetPositionDouble");
    return s_fn;
}
inline bool Has_XPLMInstanceSetPositionDouble() {
    return Get_XPLMInstanceSetPositionDouble() != nullptr;
}
inline void XPLMInstanceSetPositionDouble(
    XPLMInstanceRef instance, const XPLMDrawInfoDouble_t* new_position, const float data[]) {
    XPLMInstanceSetPositionDouble_f fn = Get_XPLMInstanceSetPositionDouble();
    if (fn != nullptr) fn(instance, new_position, data);
}

// ---------------------------------------------------------------------------
// XPLMCreateInstanceEx (XPLM 440)
// ---------------------------------------------------------------------------
typedef XPLMInstanceRef (*XPLMCreateInstanceEx_f)(const XPLMCreateInstance_t* inParams);
inline XPLMCreateInstanceEx_f Get_XPLMCreateInstanceEx() {
    static XPLMCreateInstanceEx_f s_fn =
        Detail::FindSymbol<XPLMCreateInstanceEx_f>("XPLMCreateInstanceEx");
    return s_fn;
}
inline bool Has_XPLMCreateInstanceEx() { return Get_XPLMCreateInstanceEx() != nullptr; }
inline XPLMInstanceRef XPLMCreateInstanceEx(const XPLMCreateInstance_t* inParams) {
    XPLMCreateInstanceEx_f fn = Get_XPLMCreateInstanceEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}

// ---------------------------------------------------------------------------
// XPLMInstanceSetCoordinateSpace (XPLM 440)
// ---------------------------------------------------------------------------
typedef void (*XPLMInstanceSetCoordinateSpace_f)(
    XPLMInstanceRef instance, XPLMCoordinateSpace_t space, int aircraft_index);
inline XPLMInstanceSetCoordinateSpace_f Get_XPLMInstanceSetCoordinateSpace() {
    static XPLMInstanceSetCoordinateSpace_f s_fn =
        Detail::FindSymbol<XPLMInstanceSetCoordinateSpace_f>("XPLMInstanceSetCoordinateSpace");
    return s_fn;
}
inline bool Has_XPLMInstanceSetCoordinateSpace() {
    return Get_XPLMInstanceSetCoordinateSpace() != nullptr;
}
inline void XPLMInstanceSetCoordinateSpace(
    XPLMInstanceRef instance, XPLMCoordinateSpace_t space, int aircraft_index) {
    XPLMInstanceSetCoordinateSpace_f fn = Get_XPLMInstanceSetCoordinateSpace();
    if (fn != nullptr) fn(instance, space, aircraft_index);
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_INSTANCE_H
