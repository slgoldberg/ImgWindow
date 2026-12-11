/*
 * DynaXPLM -- XPLMNavigation.h Dynamic APIs (XPLM 410)
 *
 * Covers all 13 X-Plane 12 FMS Flight Plan APIs + XPLMNavFlightPlan enum.
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_NAVIGATION_H
#define DYNA_XPLM_NAVIGATION_H

#include "dyna_XPLMCore.h"
#include "XPLMNavigation.h"

namespace DynaXPLM {

enum {
    xplm_Fpl_Pilot_Primary                   = 0,
    xplm_Fpl_CoPilot_Primary                 = 1,
    xplm_Fpl_Pilot_Approach                  = 2,
    xplm_Fpl_CoPilot_Approach                = 3,
    xplm_Fpl_Pilot_Temporary                 = 4,
    xplm_Fpl_CoPilot_Temporary               = 5
};
typedef int XPLMNavFlightPlan;

// ---------------------------------------------------------------------------
// Flight Plan Queries & Setters (XPLM 410)
// ---------------------------------------------------------------------------

typedef int (*XPLMCountFMSFlightPlanEntries_f)(XPLMNavFlightPlan inFlightPlan);
inline XPLMCountFMSFlightPlanEntries_f Get_XPLMCountFMSFlightPlanEntries() {
    static XPLMCountFMSFlightPlanEntries_f s_fn =
        Detail::FindSymbol<XPLMCountFMSFlightPlanEntries_f>("XPLMCountFMSFlightPlanEntries");
    return s_fn;
}
inline bool Has_XPLMCountFMSFlightPlanEntries() { return Get_XPLMCountFMSFlightPlanEntries() != nullptr; }
inline int XPLMCountFMSFlightPlanEntries(XPLMNavFlightPlan inFlightPlan) {
    XPLMCountFMSFlightPlanEntries_f fn = Get_XPLMCountFMSFlightPlanEntries();
    return (fn != nullptr) ? fn(inFlightPlan) : 0;
}

typedef int (*XPLMGetDisplayedFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan);
inline XPLMGetDisplayedFMSFlightPlanEntry_f Get_XPLMGetDisplayedFMSFlightPlanEntry() {
    static XPLMGetDisplayedFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMGetDisplayedFMSFlightPlanEntry_f>("XPLMGetDisplayedFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMGetDisplayedFMSFlightPlanEntry() { return Get_XPLMGetDisplayedFMSFlightPlanEntry() != nullptr; }
inline int XPLMGetDisplayedFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan) {
    XPLMGetDisplayedFMSFlightPlanEntry_f fn = Get_XPLMGetDisplayedFMSFlightPlanEntry();
    return (fn != nullptr) ? fn(inFlightPlan) : -1;
}

typedef int (*XPLMGetDestinationFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan);
inline XPLMGetDestinationFMSFlightPlanEntry_f Get_XPLMGetDestinationFMSFlightPlanEntry() {
    static XPLMGetDestinationFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMGetDestinationFMSFlightPlanEntry_f>("XPLMGetDestinationFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMGetDestinationFMSFlightPlanEntry() { return Get_XPLMGetDestinationFMSFlightPlanEntry() != nullptr; }
inline int XPLMGetDestinationFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan) {
    XPLMGetDestinationFMSFlightPlanEntry_f fn = Get_XPLMGetDestinationFMSFlightPlanEntry();
    return (fn != nullptr) ? fn(inFlightPlan) : -1;
}

typedef void (*XPLMSetDisplayedFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan, int inIndex);
inline XPLMSetDisplayedFMSFlightPlanEntry_f Get_XPLMSetDisplayedFMSFlightPlanEntry() {
    static XPLMSetDisplayedFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMSetDisplayedFMSFlightPlanEntry_f>("XPLMSetDisplayedFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMSetDisplayedFMSFlightPlanEntry() { return Get_XPLMSetDisplayedFMSFlightPlanEntry() != nullptr; }
inline void XPLMSetDisplayedFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan, int inIndex) {
    XPLMSetDisplayedFMSFlightPlanEntry_f fn = Get_XPLMSetDisplayedFMSFlightPlanEntry();
    if (fn != nullptr) fn(inFlightPlan, inIndex);
}

typedef void (*XPLMSetDestinationFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan, int inIndex);
inline XPLMSetDestinationFMSFlightPlanEntry_f Get_XPLMSetDestinationFMSFlightPlanEntry() {
    static XPLMSetDestinationFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMSetDestinationFMSFlightPlanEntry_f>("XPLMSetDestinationFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMSetDestinationFMSFlightPlanEntry() { return Get_XPLMSetDestinationFMSFlightPlanEntry() != nullptr; }
inline void XPLMSetDestinationFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan, int inIndex) {
    XPLMSetDestinationFMSFlightPlanEntry_f fn = Get_XPLMSetDestinationFMSFlightPlanEntry();
    if (fn != nullptr) fn(inFlightPlan, inIndex);
}

typedef void (*XPLMSetDirectToFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan, int inIndex);
inline XPLMSetDirectToFMSFlightPlanEntry_f Get_XPLMSetDirectToFMSFlightPlanEntry() {
    static XPLMSetDirectToFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMSetDirectToFMSFlightPlanEntry_f>("XPLMSetDirectToFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMSetDirectToFMSFlightPlanEntry() { return Get_XPLMSetDirectToFMSFlightPlanEntry() != nullptr; }
inline void XPLMSetDirectToFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan, int inIndex) {
    XPLMSetDirectToFMSFlightPlanEntry_f fn = Get_XPLMSetDirectToFMSFlightPlanEntry();
    if (fn != nullptr) fn(inFlightPlan, inIndex);
}

typedef void (*XPLMGetFMSFlightPlanEntryInfo_f)(
    XPLMNavFlightPlan inFlightPlan, int inIndex,
    XPLMNavType* outType, char outID[256], XPLMNavRef* outRef,
    int* outAltitude, float* outLat, float* outLon);
inline XPLMGetFMSFlightPlanEntryInfo_f Get_XPLMGetFMSFlightPlanEntryInfo() {
    static XPLMGetFMSFlightPlanEntryInfo_f s_fn =
        Detail::FindSymbol<XPLMGetFMSFlightPlanEntryInfo_f>("XPLMGetFMSFlightPlanEntryInfo");
    return s_fn;
}
inline bool Has_XPLMGetFMSFlightPlanEntryInfo() { return Get_XPLMGetFMSFlightPlanEntryInfo() != nullptr; }
inline void XPLMGetFMSFlightPlanEntryInfo(
    XPLMNavFlightPlan inFlightPlan, int inIndex,
    XPLMNavType* outType, char outID[256], XPLMNavRef* outRef,
    int* outAltitude, float* outLat, float* outLon) {
    XPLMGetFMSFlightPlanEntryInfo_f fn = Get_XPLMGetFMSFlightPlanEntryInfo();
    if (fn != nullptr) {
        fn(inFlightPlan, inIndex, outType, outID, outRef, outAltitude, outLat, outLon);
    }
}

typedef void (*XPLMSetFMSFlightPlanEntryInfo_f)(
    XPLMNavFlightPlan inFlightPlan, int inIndex, XPLMNavRef inRef, int inAltitudeFt);
inline XPLMSetFMSFlightPlanEntryInfo_f Get_XPLMSetFMSFlightPlanEntryInfo() {
    static XPLMSetFMSFlightPlanEntryInfo_f s_fn =
        Detail::FindSymbol<XPLMSetFMSFlightPlanEntryInfo_f>("XPLMSetFMSFlightPlanEntryInfo");
    return s_fn;
}
inline bool Has_XPLMSetFMSFlightPlanEntryInfo() { return Get_XPLMSetFMSFlightPlanEntryInfo() != nullptr; }
inline void XPLMSetFMSFlightPlanEntryInfo(
    XPLMNavFlightPlan inFlightPlan, int inIndex, XPLMNavRef inRef, int inAltitudeFt) {
    XPLMSetFMSFlightPlanEntryInfo_f fn = Get_XPLMSetFMSFlightPlanEntryInfo();
    if (fn != nullptr) fn(inFlightPlan, inIndex, inRef, inAltitudeFt);
}

typedef void (*XPLMSetFMSFlightPlanEntryLatLon_f)(
    XPLMNavFlightPlan inFlightPlan, int inIndex, float inLat, float inLon, int inAltitudeFt);
inline XPLMSetFMSFlightPlanEntryLatLon_f Get_XPLMSetFMSFlightPlanEntryLatLon() {
    static XPLMSetFMSFlightPlanEntryLatLon_f s_fn =
        Detail::FindSymbol<XPLMSetFMSFlightPlanEntryLatLon_f>("XPLMSetFMSFlightPlanEntryLatLon");
    return s_fn;
}
inline bool Has_XPLMSetFMSFlightPlanEntryLatLon() { return Get_XPLMSetFMSFlightPlanEntryLatLon() != nullptr; }
inline void XPLMSetFMSFlightPlanEntryLatLon(
    XPLMNavFlightPlan inFlightPlan, int inIndex, float inLat, float inLon, int inAltitudeFt) {
    XPLMSetFMSFlightPlanEntryLatLon_f fn = Get_XPLMSetFMSFlightPlanEntryLatLon();
    if (fn != nullptr) fn(inFlightPlan, inIndex, inLat, inLon, inAltitudeFt);
}

typedef void (*XPLMSetFMSFlightPlanEntryLatLonWithId_f)(
    XPLMNavFlightPlan inFlightPlan, int inIndex, float inLat, float inLon,
    int inAltitudeFt, const char* inId, unsigned int inIdLength);
inline XPLMSetFMSFlightPlanEntryLatLonWithId_f Get_XPLMSetFMSFlightPlanEntryLatLonWithId() {
    static XPLMSetFMSFlightPlanEntryLatLonWithId_f s_fn =
        Detail::FindSymbol<XPLMSetFMSFlightPlanEntryLatLonWithId_f>("XPLMSetFMSFlightPlanEntryLatLonWithId");
    return s_fn;
}
inline bool Has_XPLMSetFMSFlightPlanEntryLatLonWithId() { return Get_XPLMSetFMSFlightPlanEntryLatLonWithId() != nullptr; }
inline void XPLMSetFMSFlightPlanEntryLatLonWithId(
    XPLMNavFlightPlan inFlightPlan, int inIndex, float inLat, float inLon,
    int inAltitudeFt, const char* inId, unsigned int inIdLength) {
    XPLMSetFMSFlightPlanEntryLatLonWithId_f fn = Get_XPLMSetFMSFlightPlanEntryLatLonWithId();
    if (fn != nullptr) fn(inFlightPlan, inIndex, inLat, inLon, inAltitudeFt, inId, inIdLength);
}

typedef void (*XPLMClearFMSFlightPlanEntry_f)(XPLMNavFlightPlan inFlightPlan, int inIndex);
inline XPLMClearFMSFlightPlanEntry_f Get_XPLMClearFMSFlightPlanEntry() {
    static XPLMClearFMSFlightPlanEntry_f s_fn =
        Detail::FindSymbol<XPLMClearFMSFlightPlanEntry_f>("XPLMClearFMSFlightPlanEntry");
    return s_fn;
}
inline bool Has_XPLMClearFMSFlightPlanEntry() { return Get_XPLMClearFMSFlightPlanEntry() != nullptr; }
inline void XPLMClearFMSFlightPlanEntry(XPLMNavFlightPlan inFlightPlan, int inIndex) {
    XPLMClearFMSFlightPlanEntry_f fn = Get_XPLMClearFMSFlightPlanEntry();
    if (fn != nullptr) fn(inFlightPlan, inIndex);
}

typedef void (*XPLMLoadFMSFlightPlan_f)(int inDevice, const char* inBuffer, unsigned int inBufferLen);
inline XPLMLoadFMSFlightPlan_f Get_XPLMLoadFMSFlightPlan() {
    static XPLMLoadFMSFlightPlan_f s_fn =
        Detail::FindSymbol<XPLMLoadFMSFlightPlan_f>("XPLMLoadFMSFlightPlan");
    return s_fn;
}
inline bool Has_XPLMLoadFMSFlightPlan() { return Get_XPLMLoadFMSFlightPlan() != nullptr; }
inline void XPLMLoadFMSFlightPlan(int inDevice, const char* inBuffer, unsigned int inBufferLen) {
    XPLMLoadFMSFlightPlan_f fn = Get_XPLMLoadFMSFlightPlan();
    if (fn != nullptr) fn(inDevice, inBuffer, inBufferLen);
}

typedef unsigned int (*XPLMSaveFMSFlightPlan_f)(int inDevice, char* inBuffer, unsigned int inBufferLen);
inline XPLMSaveFMSFlightPlan_f Get_XPLMSaveFMSFlightPlan() {
    static XPLMSaveFMSFlightPlan_f s_fn =
        Detail::FindSymbol<XPLMSaveFMSFlightPlan_f>("XPLMSaveFMSFlightPlan");
    return s_fn;
}
inline bool Has_XPLMSaveFMSFlightPlan() { return Get_XPLMSaveFMSFlightPlan() != nullptr; }
inline unsigned int XPLMSaveFMSFlightPlan(int inDevice, char* inBuffer, unsigned int inBufferLen) {
    XPLMSaveFMSFlightPlan_f fn = Get_XPLMSaveFMSFlightPlan();
    return (fn != nullptr) ? fn(inDevice, inBuffer, inBufferLen) : 0u;
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_NAVIGATION_H
