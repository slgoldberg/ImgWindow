/*
 * DynaXPLM -- XPLMDisplay.h Dynamic APIs (XPLM 301 / 400 / 410 / 430 / 440)
 *
 * Covers:
 *   - VR window APIs (301): XPLMGetWindowGeometryVR, XPLMSetWindowGeometryVR, XPLMWindowIsInVR
 *   - Live modifier keys (440): XPLMGetModifierKeys
 *   - Browser window APIs (440): XPLMWindowSetURL, XPLMWindowRefresh, XPLMWindowInjectScript,
 *     XPLMWindowAddBrowserFunction
 *   - Versioned XPLMCreateWindow_t (301 vs 440) + dynamic XPLMCreateWindowEx + CreateWindowStructSize()
 *   - Full Avionics APIs (400 / 410 / 430 / 440) + versioned XPLMCustomizeAvionics_t (400/410/440)
 *     and XPLMCreateAvionics_t (410/440) + structSize helpers
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_DISPLAY_H
#define DYNA_XPLM_DISPLAY_H

#include "dyna_XPLMCore.h"
#include "XPLMDisplay.h"
#include "XPLMScenery.h"

namespace DynaXPLM {

// XPLM 302 drawing phase
enum {
    xplm_Phase_Modern3D                      = 31
};

// XPLM 301 window decoration & VR layer
enum {
    xplm_WindowDecorationNone                   = 0,
    xplm_WindowDecorationRoundRectangle         = 1,
    xplm_WindowDecorationSelfDecorated          = 2,
    xplm_WindowDecorationSelfDecoratedResizable = 3
};
typedef int XPLMWindowDecoration;

enum {
    xplm_WindowVR                            = 5
};

// XPLM 440 window / avionics content type
enum {
    xplm_WindowContentTypeOpenGL             = 0,
    xplm_WindowContentTypePanelGraphics      = 1,
    xplm_WindowContentTypeBrowser            = 2
};
typedef int XPLMWindowContentType;

// XPLM 400 / 430 avionics device IDs
enum {
    xplm_device_GNS430_1                     = 0,
    xplm_device_GNS430_2                     = 1,
    xplm_device_GNS530_1                     = 2,
    xplm_device_GNS530_2                     = 3,
    xplm_device_CDU739_1                     = 4,
    xplm_device_CDU739_2                     = 5,
    xplm_device_G1000_PFD_1                  = 6,
    xplm_device_G1000_MFD                    = 7,
    xplm_device_G1000_PFD_2                  = 8,
    xplm_device_CDU815_1                     = 9,
    xplm_device_CDU815_2                     = 10,
    xplm_device_Primus_PFD_1                 = 11,
    xplm_device_Primus_PFD_2                 = 12,
    xplm_device_Primus_MFD_1                 = 13,
    xplm_device_Primus_MFD_2                 = 14,
    xplm_device_Primus_MFD_3                 = 15,
    xplm_device_Primus_RMU_1                 = 16,
    xplm_device_Primus_RMU_2                 = 17,
    xplm_device_MCDU_1                       = 18,
    xplm_device_MCDU_2                       = 19,
    xplm_device_MCDU_3                       = 24
};
typedef int XPLMDeviceID;

typedef void* XPLMAvionicsID;

// Callback typedefs (400 / 410 / 440)
typedef int (*XPLMAvionicsCallback_f)(XPLMDeviceID inDeviceID, int inIsBefore, void* inRefcon);
typedef int (*XPLMAvionicsMouse_f)(int x, int y, XPLMMouseStatus inMouse, void* inRefcon);
typedef int (*XPLMAvionicsMouseWheel_f)(int x, int y, int wheel, int clicks, void* inRefcon);
typedef XPLMCursorStatus (*XPLMAvionicsCursor_f)(int x, int y, void* inRefcon);
typedef int (*XPLMAvionicsKeyboard_f)(char inKey, XPLMKeyFlags inFlags, char inVirtualKey,
                                      void* inRefcon, int losingFocus);
typedef void (*XPLMAvionicsScreenCallback_f)(void* inRefcon);
typedef void (*XPLMAvionicsBezelCallback_f)(float inAmbiantR, float inAmbiantG,
                                            float inAmbiantB, void* inRefcon);
typedef float (*XPLMAvionicsBrightness_f)(float inRheoValue, float inAmbiantBrightness,
                                          float inBusVoltsRatio, void* inRefcon);

typedef void (*XPLMBrowserLoadFinished_f)(XPLMWindowID inWindow, const char* inURL, void* inRefcon);
typedef void (*XPLMBrowserLoadError_f)(XPLMWindowID inWindow, const char* inURL,
                                       const char* inError, void* inRefcon);
typedef const char* (*XPLMBrowserCallback_f)(XPLMWindowID inWindowID, const char* inJSON,
                                             void* inRefcon);

typedef void (*XPLMAvionicsBrowserLoadFinished_f)(XPLMAvionicsID inAvionics, const char* inURL,
                                                  void* inRefcon);
typedef void (*XPLMAvionicsBrowserLoadError_f)(XPLMAvionicsID inAvionics, const char* inURL,
                                               const char* inError, void* inRefcon);
typedef const char* (*XPLMAvionicsBrowserCallback_f)(XPLMAvionicsID inAvionicsID,
                                                     const char* inJSON, void* inRefcon);

// ---------------------------------------------------------------------------
// Versioned Structs: XPLMCreateWindow_t (301 vs 440)
// ---------------------------------------------------------------------------

struct XPLMCreateWindow_t_301 {
    int                    structSize;
    int                    left;
    int                    top;
    int                    right;
    int                    bottom;
    int                    visible;
    XPLMDrawWindow_f       drawWindowFunc;
    XPLMHandleMouseClick_f handleMouseClickFunc;
    XPLMHandleKey_f        handleKeyFunc;
    XPLMHandleCursor_f     handleCursorFunc;
    XPLMHandleMouseWheel_f handleMouseWheelFunc;
    void*                  refcon;
    XPLMWindowDecoration   decorateAsFloatingWindow;
    XPLMWindowLayer        layer;
    XPLMHandleMouseClick_f handleRightClickFunc;
};

struct XPLMCreateWindow_t_440 {
    int                       structSize;
    int                       left;
    int                       top;
    int                       right;
    int                       bottom;
    int                       visible;
    XPLMDrawWindow_f          drawWindowFunc;
    XPLMHandleMouseClick_f    handleMouseClickFunc;
    XPLMHandleKey_f           handleKeyFunc;
    XPLMHandleCursor_f        handleCursorFunc;
    XPLMHandleMouseWheel_f    handleMouseWheelFunc;
    void*                     refcon;
    XPLMWindowDecoration      decorateAsFloatingWindow;
    XPLMWindowLayer           layer;
    XPLMHandleMouseClick_f    handleRightClickFunc;
    // Added in XPLM 440:
    XPLMWindowContentType     contentType;
    XPLMBrowserLoadFinished_f browserLoadFinishedFunc;
    XPLMBrowserLoadError_f    browserLoadErrorFunc;
};

inline int CreateWindowStructSize() {
    return Has440()
        ? static_cast<int>(sizeof(XPLMCreateWindow_t_440))
        : static_cast<int>(sizeof(XPLMCreateWindow_t_301));
}

inline void InitCreateWindow(XPLMCreateWindow_t_301* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = static_cast<int>(sizeof(XPLMCreateWindow_t_301));
}

inline void InitCreateWindow(XPLMCreateWindow_t_440* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = CreateWindowStructSize();
}

// Dynamic XPLMCreateWindowEx supporting explicit versioned structs (301 or 440).
typedef XPLMWindowID (*XPLMCreateWindowEx_f)(void* inParams);
inline XPLMCreateWindowEx_f Get_XPLMCreateWindowEx() {
    static XPLMCreateWindowEx_f s_fn =
        Detail::FindSymbol<XPLMCreateWindowEx_f>("XPLMCreateWindowEx");
    return s_fn;
}
inline bool Has_XPLMCreateWindowEx() { return Get_XPLMCreateWindowEx() != nullptr; }
inline XPLMWindowID XPLMCreateWindowEx(XPLMCreateWindow_t_301* inParams) {
    XPLMCreateWindowEx_f fn = Get_XPLMCreateWindowEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}
inline XPLMWindowID XPLMCreateWindowEx(XPLMCreateWindow_t_440* inParams) {
    XPLMCreateWindowEx_f fn = Get_XPLMCreateWindowEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}

// ---------------------------------------------------------------------------
// Versioned Structs: XPLMCustomizeAvionics_t (400 / 410 / 440)
// ---------------------------------------------------------------------------

struct XPLMCustomizeAvionics_t_400 {
    int                    structSize;
    XPLMDeviceID           deviceId;
    XPLMAvionicsCallback_f drawCallbackBefore;
    XPLMAvionicsCallback_f drawCallbackAfter;
    void*                  refcon;
};

struct XPLMCustomizeAvionics_t_410 {
    int                      structSize;
    XPLMDeviceID             deviceId;
    XPLMAvionicsCallback_f   drawCallbackBefore;
    XPLMAvionicsCallback_f   drawCallbackAfter;
    // Added in XPLM 410 (inserted before refcon in SDK headers):
    XPLMAvionicsMouse_f      bezelClickCallback;
    XPLMAvionicsMouse_f      bezelRightClickCallback;
    XPLMAvionicsMouseWheel_f bezelScrollCallback;
    XPLMAvionicsCursor_f     bezelCursorCallback;
    XPLMAvionicsMouse_f      screenTouchCallback;
    XPLMAvionicsMouse_f      screenRightTouchCallback;
    XPLMAvionicsMouseWheel_f screenScrollCallback;
    XPLMAvionicsCursor_f     screenCursorCallback;
    XPLMAvionicsKeyboard_f   keyboardCallback;
    void*                    refcon;
};

struct XPLMCustomizeAvionics_t_440 {
    int                      structSize;
    XPLMDeviceID             deviceId;
    XPLMAvionicsCallback_f   drawCallbackBefore;
    XPLMAvionicsCallback_f   drawCallbackAfter;
    XPLMAvionicsMouse_f      bezelClickCallback;
    XPLMAvionicsMouse_f      bezelRightClickCallback;
    XPLMAvionicsMouseWheel_f bezelScrollCallback;
    XPLMAvionicsCursor_f     bezelCursorCallback;
    XPLMAvionicsMouse_f      screenTouchCallback;
    XPLMAvionicsMouse_f      screenRightTouchCallback;
    XPLMAvionicsMouseWheel_f screenScrollCallback;
    XPLMAvionicsCursor_f     screenCursorCallback;
    XPLMAvionicsKeyboard_f   keyboardCallback;
    void*                    refcon;
    // Added in XPLM 440:
    XPLMWindowContentType    contentType;
};

// Note: XPLMCustomizeAvionics_t inserted 9 callback fields BEFORE refcon in
// XPLM 410 (not strictly append-only across 400 -> 410). Use _400 on XP 12.0
// (XPLMVersion() < 410) and _410 / _440 on XP 12.1+ (Has410()).
inline void InitCustomizeAvionics(XPLMCustomizeAvionics_t_400* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = static_cast<int>(sizeof(XPLMCustomizeAvionics_t_400));
}

inline void InitCustomizeAvionics(XPLMCustomizeAvionics_t_410* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = static_cast<int>(sizeof(XPLMCustomizeAvionics_t_410));
}

inline void InitCustomizeAvionics(XPLMCustomizeAvionics_t_440* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = Has440()
        ? static_cast<int>(sizeof(XPLMCustomizeAvionics_t_440))
        : static_cast<int>(sizeof(XPLMCustomizeAvionics_t_410));
}

// ---------------------------------------------------------------------------
// Versioned Structs: XPLMCreateAvionics_t (410 / 440)
// ---------------------------------------------------------------------------

struct XPLMCreateAvionics_t_410 {
    int                          structSize;
    int                          screenWidth;
    int                          screenHeight;
    int                          bezelWidth;
    int                          bezelHeight;
    int                          screenOffsetX;
    int                          screenOffsetY;
    int                          drawOnDemand;
    XPLMAvionicsBezelCallback_f  bezelDrawCallback;
    XPLMAvionicsScreenCallback_f drawCallback;
    XPLMAvionicsMouse_f          bezelClickCallback;
    XPLMAvionicsMouse_f          bezelRightClickCallback;
    XPLMAvionicsMouseWheel_f     bezelScrollCallback;
    XPLMAvionicsCursor_f         bezelCursorCallback;
    XPLMAvionicsMouse_f          screenTouchCallback;
    XPLMAvionicsMouse_f          screenRightTouchCallback;
    XPLMAvionicsMouseWheel_f     screenScrollCallback;
    XPLMAvionicsCursor_f         screenCursorCallback;
    XPLMAvionicsKeyboard_f       keyboardCallback;
    XPLMAvionicsBrightness_f     brightnessCallback;
    const char*                  deviceID;
    const char*                  deviceName;
    void*                        refcon;
};

struct XPLMCreateAvionics_t_440 {
    int                              structSize;
    int                              screenWidth;
    int                              screenHeight;
    int                              bezelWidth;
    int                              bezelHeight;
    int                              screenOffsetX;
    int                              screenOffsetY;
    int                              drawOnDemand;
    XPLMAvionicsBezelCallback_f      bezelDrawCallback;
    XPLMAvionicsScreenCallback_f     drawCallback;
    XPLMAvionicsMouse_f              bezelClickCallback;
    XPLMAvionicsMouse_f              bezelRightClickCallback;
    XPLMAvionicsMouseWheel_f         bezelScrollCallback;
    XPLMAvionicsCursor_f             bezelCursorCallback;
    XPLMAvionicsMouse_f              screenTouchCallback;
    XPLMAvionicsMouse_f              screenRightTouchCallback;
    XPLMAvionicsMouseWheel_f         screenScrollCallback;
    XPLMAvionicsCursor_f             screenCursorCallback;
    XPLMAvionicsKeyboard_f           keyboardCallback;
    XPLMAvionicsBrightness_f         brightnessCallback;
    const char*                      deviceID;
    const char*                      deviceName;
    void*                            refcon;
    // Added in XPLM 440:
    XPLMWindowContentType            contentType;
    int                              windowWithChrome;
    XPLMAvionicsBrowserLoadFinished_f browserLoadFinishedFunc;
    XPLMAvionicsBrowserLoadError_f   browserLoadErrorFunc;
};

inline int CreateAvionicsStructSize() {
    return Has440()
        ? static_cast<int>(sizeof(XPLMCreateAvionics_t_440))
        : static_cast<int>(sizeof(XPLMCreateAvionics_t_410));
}

inline void InitCreateAvionics(XPLMCreateAvionics_t_410* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = static_cast<int>(sizeof(XPLMCreateAvionics_t_410));
}

inline void InitCreateAvionics(XPLMCreateAvionics_t_440* params) {
    if (params == nullptr) return;
    std::memset(params, 0, sizeof(*params));
    params->structSize = CreateAvionicsStructSize();
}

// ---------------------------------------------------------------------------
// VR Window APIs (XPLM 301)
// ---------------------------------------------------------------------------

typedef void (*XPLMGetWindowGeometryVR_f)(XPLMWindowID inWindowID,
                                          int* outWidthBoxels, int* outHeightBoxels);
inline XPLMGetWindowGeometryVR_f Get_XPLMGetWindowGeometryVR() {
    static XPLMGetWindowGeometryVR_f s_fn =
        Detail::FindSymbol<XPLMGetWindowGeometryVR_f>("XPLMGetWindowGeometryVR");
    return s_fn;
}
inline bool Has_XPLMGetWindowGeometryVR() { return Get_XPLMGetWindowGeometryVR() != nullptr; }
inline void XPLMGetWindowGeometryVR(XPLMWindowID inWindowID,
                                    int* outWidthBoxels, int* outHeightBoxels) {
    XPLMGetWindowGeometryVR_f fn = Get_XPLMGetWindowGeometryVR();
    if (fn != nullptr) fn(inWindowID, outWidthBoxels, outHeightBoxels);
}

typedef void (*XPLMSetWindowGeometryVR_f)(XPLMWindowID inWindowID,
                                          int widthBoxels, int heightBoxels);
inline XPLMSetWindowGeometryVR_f Get_XPLMSetWindowGeometryVR() {
    static XPLMSetWindowGeometryVR_f s_fn =
        Detail::FindSymbol<XPLMSetWindowGeometryVR_f>("XPLMSetWindowGeometryVR");
    return s_fn;
}
inline bool Has_XPLMSetWindowGeometryVR() { return Get_XPLMSetWindowGeometryVR() != nullptr; }
inline void XPLMSetWindowGeometryVR(XPLMWindowID inWindowID,
                                    int widthBoxels, int heightBoxels) {
    XPLMSetWindowGeometryVR_f fn = Get_XPLMSetWindowGeometryVR();
    if (fn != nullptr) fn(inWindowID, widthBoxels, heightBoxels);
}

typedef int (*XPLMWindowIsInVR_f)(XPLMWindowID inWindowID);
inline XPLMWindowIsInVR_f Get_XPLMWindowIsInVR() {
    static XPLMWindowIsInVR_f s_fn =
        Detail::FindSymbol<XPLMWindowIsInVR_f>("XPLMWindowIsInVR");
    return s_fn;
}
inline bool Has_XPLMWindowIsInVR() { return Get_XPLMWindowIsInVR() != nullptr; }
inline int XPLMWindowIsInVR(XPLMWindowID inWindowID) {
    XPLMWindowIsInVR_f fn = Get_XPLMWindowIsInVR();
    return (fn != nullptr) ? fn(inWindowID) : 0;
}

// ---------------------------------------------------------------------------
// Live Modifier Keys (XPLM 440)
// ---------------------------------------------------------------------------

typedef XPLMKeyFlags (*XPLMGetModifierKeys_f)(void);
inline XPLMGetModifierKeys_f Get_XPLMGetModifierKeys() {
    static XPLMGetModifierKeys_f s_fn =
        Detail::FindSymbol<XPLMGetModifierKeys_f>("XPLMGetModifierKeys");
    return s_fn;
}
inline bool Has_XPLMGetModifierKeys() { return Get_XPLMGetModifierKeys() != nullptr; }
inline XPLMKeyFlags XPLMGetModifierKeys() {
    XPLMGetModifierKeys_f fn = Get_XPLMGetModifierKeys();
    return (fn != nullptr) ? fn() : static_cast<XPLMKeyFlags>(0);
}

// ---------------------------------------------------------------------------
// Browser Window APIs (XPLM 440)
// ---------------------------------------------------------------------------

typedef void (*XPLMWindowSetURL_f)(XPLMWindowID inWindowID, const char* inURL);
inline XPLMWindowSetURL_f Get_XPLMWindowSetURL() {
    static XPLMWindowSetURL_f s_fn = Detail::FindSymbol<XPLMWindowSetURL_f>("XPLMWindowSetURL");
    return s_fn;
}
inline bool Has_XPLMWindowSetURL() { return Get_XPLMWindowSetURL() != nullptr; }
inline void XPLMWindowSetURL(XPLMWindowID inWindowID, const char* inURL) {
    XPLMWindowSetURL_f fn = Get_XPLMWindowSetURL();
    if (fn != nullptr) fn(inWindowID, inURL);
}

typedef void (*XPLMWindowRefresh_f)(XPLMWindowID inWindowID, int inIgnoreCache);
inline XPLMWindowRefresh_f Get_XPLMWindowRefresh() {
    static XPLMWindowRefresh_f s_fn = Detail::FindSymbol<XPLMWindowRefresh_f>("XPLMWindowRefresh");
    return s_fn;
}
inline bool Has_XPLMWindowRefresh() { return Get_XPLMWindowRefresh() != nullptr; }
inline void XPLMWindowRefresh(XPLMWindowID inWindowID, int inIgnoreCache) {
    XPLMWindowRefresh_f fn = Get_XPLMWindowRefresh();
    if (fn != nullptr) fn(inWindowID, inIgnoreCache);
}

typedef void (*XPLMWindowInjectScript_f)(XPLMWindowID inWindowID, const char* inScript);
inline XPLMWindowInjectScript_f Get_XPLMWindowInjectScript() {
    static XPLMWindowInjectScript_f s_fn =
        Detail::FindSymbol<XPLMWindowInjectScript_f>("XPLMWindowInjectScript");
    return s_fn;
}
inline bool Has_XPLMWindowInjectScript() { return Get_XPLMWindowInjectScript() != nullptr; }
inline void XPLMWindowInjectScript(XPLMWindowID inWindowID, const char* inScript) {
    XPLMWindowInjectScript_f fn = Get_XPLMWindowInjectScript();
    if (fn != nullptr) fn(inWindowID, inScript);
}

typedef void (*XPLMWindowAddBrowserFunction_f)(XPLMWindowID inWindowID, const char* inName,
                                               XPLMBrowserCallback_f inFunction, void* inRefcon);
inline XPLMWindowAddBrowserFunction_f Get_XPLMWindowAddBrowserFunction() {
    static XPLMWindowAddBrowserFunction_f s_fn =
        Detail::FindSymbol<XPLMWindowAddBrowserFunction_f>("XPLMWindowAddBrowserFunction");
    return s_fn;
}
inline bool Has_XPLMWindowAddBrowserFunction() {
    return Get_XPLMWindowAddBrowserFunction() != nullptr;
}
inline void XPLMWindowAddBrowserFunction(XPLMWindowID inWindowID, const char* inName,
                                         XPLMBrowserCallback_f inFunction, void* inRefcon) {
    XPLMWindowAddBrowserFunction_f fn = Get_XPLMWindowAddBrowserFunction();
    if (fn != nullptr) fn(inWindowID, inName, inFunction, inRefcon);
}

// ---------------------------------------------------------------------------
// Avionics APIs (XPLM 400 / 410 / 440)
// ---------------------------------------------------------------------------

typedef XPLMAvionicsID (*XPLMRegisterAvionicsCallbacksEx_f)(void* inParams);
inline XPLMRegisterAvionicsCallbacksEx_f Get_XPLMRegisterAvionicsCallbacksEx() {
    static XPLMRegisterAvionicsCallbacksEx_f s_fn =
        Detail::FindSymbol<XPLMRegisterAvionicsCallbacksEx_f>("XPLMRegisterAvionicsCallbacksEx");
    return s_fn;
}
inline bool Has_XPLMRegisterAvionicsCallbacksEx() {
    return Get_XPLMRegisterAvionicsCallbacksEx() != nullptr;
}
inline XPLMAvionicsID XPLMRegisterAvionicsCallbacksEx(XPLMCustomizeAvionics_t_400* inParams) {
    XPLMRegisterAvionicsCallbacksEx_f fn = Get_XPLMRegisterAvionicsCallbacksEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}
inline XPLMAvionicsID XPLMRegisterAvionicsCallbacksEx(XPLMCustomizeAvionics_t_410* inParams) {
    XPLMRegisterAvionicsCallbacksEx_f fn = Get_XPLMRegisterAvionicsCallbacksEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}
inline XPLMAvionicsID XPLMRegisterAvionicsCallbacksEx(XPLMCustomizeAvionics_t_440* inParams) {
    XPLMRegisterAvionicsCallbacksEx_f fn = Get_XPLMRegisterAvionicsCallbacksEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}

typedef XPLMAvionicsID (*XPLMGetAvionicsHandle_f)(XPLMDeviceID inDeviceID);
inline XPLMGetAvionicsHandle_f Get_XPLMGetAvionicsHandle() {
    static XPLMGetAvionicsHandle_f s_fn =
        Detail::FindSymbol<XPLMGetAvionicsHandle_f>("XPLMGetAvionicsHandle");
    return s_fn;
}
inline bool Has_XPLMGetAvionicsHandle() { return Get_XPLMGetAvionicsHandle() != nullptr; }
inline XPLMAvionicsID XPLMGetAvionicsHandle(XPLMDeviceID inDeviceID) {
    XPLMGetAvionicsHandle_f fn = Get_XPLMGetAvionicsHandle();
    return (fn != nullptr) ? fn(inDeviceID) : nullptr;
}

typedef void (*XPLMUnregisterAvionicsCallbacks_f)(XPLMAvionicsID inAvionicsId);
inline XPLMUnregisterAvionicsCallbacks_f Get_XPLMUnregisterAvionicsCallbacks() {
    static XPLMUnregisterAvionicsCallbacks_f s_fn =
        Detail::FindSymbol<XPLMUnregisterAvionicsCallbacks_f>("XPLMUnregisterAvionicsCallbacks");
    return s_fn;
}
inline bool Has_XPLMUnregisterAvionicsCallbacks() {
    return Get_XPLMUnregisterAvionicsCallbacks() != nullptr;
}
inline void XPLMUnregisterAvionicsCallbacks(XPLMAvionicsID inAvionicsId) {
    XPLMUnregisterAvionicsCallbacks_f fn = Get_XPLMUnregisterAvionicsCallbacks();
    if (fn != nullptr) fn(inAvionicsId);
}

typedef XPLMAvionicsID (*XPLMCreateAvionicsEx_f)(void* inParams);
inline XPLMCreateAvionicsEx_f Get_XPLMCreateAvionicsEx() {
    static XPLMCreateAvionicsEx_f s_fn =
        Detail::FindSymbol<XPLMCreateAvionicsEx_f>("XPLMCreateAvionicsEx");
    return s_fn;
}
inline bool Has_XPLMCreateAvionicsEx() { return Get_XPLMCreateAvionicsEx() != nullptr; }
inline XPLMAvionicsID XPLMCreateAvionicsEx(XPLMCreateAvionics_t_410* inParams) {
    XPLMCreateAvionicsEx_f fn = Get_XPLMCreateAvionicsEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}
inline XPLMAvionicsID XPLMCreateAvionicsEx(XPLMCreateAvionics_t_440* inParams) {
    XPLMCreateAvionicsEx_f fn = Get_XPLMCreateAvionicsEx();
    return (fn != nullptr) ? fn(inParams) : nullptr;
}

typedef void (*XPLMDestroyAvionics_f)(XPLMAvionicsID inHandle);
inline XPLMDestroyAvionics_f Get_XPLMDestroyAvionics() {
    static XPLMDestroyAvionics_f s_fn =
        Detail::FindSymbol<XPLMDestroyAvionics_f>("XPLMDestroyAvionics");
    return s_fn;
}
inline bool Has_XPLMDestroyAvionics() { return Get_XPLMDestroyAvionics() != nullptr; }
inline void XPLMDestroyAvionics(XPLMAvionicsID inHandle) {
    XPLMDestroyAvionics_f fn = Get_XPLMDestroyAvionics();
    if (fn != nullptr) fn(inHandle);
}

typedef void (*XPLMAvionicsSetURL_f)(XPLMAvionicsID inAvionicsID, const char* inURL);
inline XPLMAvionicsSetURL_f Get_XPLMAvionicsSetURL() {
    static XPLMAvionicsSetURL_f s_fn =
        Detail::FindSymbol<XPLMAvionicsSetURL_f>("XPLMAvionicsSetURL");
    return s_fn;
}
inline bool Has_XPLMAvionicsSetURL() { return Get_XPLMAvionicsSetURL() != nullptr; }
inline void XPLMAvionicsSetURL(XPLMAvionicsID inAvionicsID, const char* inURL) {
    XPLMAvionicsSetURL_f fn = Get_XPLMAvionicsSetURL();
    if (fn != nullptr) fn(inAvionicsID, inURL);
}

typedef void (*XPLMAvionicsRefresh_f)(XPLMAvionicsID inAvionicsID, int inIgnoreCache);
inline XPLMAvionicsRefresh_f Get_XPLMAvionicsRefresh() {
    static XPLMAvionicsRefresh_f s_fn =
        Detail::FindSymbol<XPLMAvionicsRefresh_f>("XPLMAvionicsRefresh");
    return s_fn;
}
inline bool Has_XPLMAvionicsRefresh() { return Get_XPLMAvionicsRefresh() != nullptr; }
inline void XPLMAvionicsRefresh(XPLMAvionicsID inAvionicsID, int inIgnoreCache) {
    XPLMAvionicsRefresh_f fn = Get_XPLMAvionicsRefresh();
    if (fn != nullptr) fn(inAvionicsID, inIgnoreCache);
}

typedef void (*XPLMAvionicsInjectScript_f)(XPLMAvionicsID inAvionicsID, const char* inScript);
inline XPLMAvionicsInjectScript_f Get_XPLMAvionicsInjectScript() {
    static XPLMAvionicsInjectScript_f s_fn =
        Detail::FindSymbol<XPLMAvionicsInjectScript_f>("XPLMAvionicsInjectScript");
    return s_fn;
}
inline bool Has_XPLMAvionicsInjectScript() { return Get_XPLMAvionicsInjectScript() != nullptr; }
inline void XPLMAvionicsInjectScript(XPLMAvionicsID inAvionicsID, const char* inScript) {
    XPLMAvionicsInjectScript_f fn = Get_XPLMAvionicsInjectScript();
    if (fn != nullptr) fn(inAvionicsID, inScript);
}

typedef void (*XPLMAvionicsAddBrowserFunction_f)(XPLMAvionicsID inAvionicsID, const char* inName,
                                                 XPLMAvionicsBrowserCallback_f inFunction,
                                                 void* inRefcon);
inline XPLMAvionicsAddBrowserFunction_f Get_XPLMAvionicsAddBrowserFunction() {
    static XPLMAvionicsAddBrowserFunction_f s_fn =
        Detail::FindSymbol<XPLMAvionicsAddBrowserFunction_f>("XPLMAvionicsAddBrowserFunction");
    return s_fn;
}
inline bool Has_XPLMAvionicsAddBrowserFunction() {
    return Get_XPLMAvionicsAddBrowserFunction() != nullptr;
}
inline void XPLMAvionicsAddBrowserFunction(XPLMAvionicsID inAvionicsID, const char* inName,
                                           XPLMAvionicsBrowserCallback_f inFunction,
                                           void* inRefcon) {
    XPLMAvionicsAddBrowserFunction_f fn = Get_XPLMAvionicsAddBrowserFunction();
    if (fn != nullptr) fn(inAvionicsID, inName, inFunction, inRefcon);
}

typedef int (*XPLMSetObjectAvionics_f)(XPLMObjectRef inObject, XPLMAvionicsID inAvionics);
inline XPLMSetObjectAvionics_f Get_XPLMSetObjectAvionics() {
    static XPLMSetObjectAvionics_f s_fn =
        Detail::FindSymbol<XPLMSetObjectAvionics_f>("XPLMSetObjectAvionics");
    return s_fn;
}
inline bool Has_XPLMSetObjectAvionics() { return Get_XPLMSetObjectAvionics() != nullptr; }
inline int XPLMSetObjectAvionics(XPLMObjectRef inObject, XPLMAvionicsID inAvionics) {
    XPLMSetObjectAvionics_f fn = Get_XPLMSetObjectAvionics();
    return (fn != nullptr) ? fn(inObject, inAvionics) : 0;
}

typedef void (*XPLMClearObjectAvionics_f)(XPLMObjectRef inObject, XPLMAvionicsID inAvionics);
inline XPLMClearObjectAvionics_f Get_XPLMClearObjectAvionics() {
    static XPLMClearObjectAvionics_f s_fn =
        Detail::FindSymbol<XPLMClearObjectAvionics_f>("XPLMClearObjectAvionics");
    return s_fn;
}
inline bool Has_XPLMClearObjectAvionics() { return Get_XPLMClearObjectAvionics() != nullptr; }
inline void XPLMClearObjectAvionics(XPLMObjectRef inObject, XPLMAvionicsID inAvionics) {
    XPLMClearObjectAvionics_f fn = Get_XPLMClearObjectAvionics();
    if (fn != nullptr) fn(inObject, inAvionics);
}

typedef int (*XPLMIsAvionicsBound_f)(XPLMAvionicsID inHandle);
inline XPLMIsAvionicsBound_f Get_XPLMIsAvionicsBound() {
    static XPLMIsAvionicsBound_f s_fn =
        Detail::FindSymbol<XPLMIsAvionicsBound_f>("XPLMIsAvionicsBound");
    return s_fn;
}
inline bool Has_XPLMIsAvionicsBound() { return Get_XPLMIsAvionicsBound() != nullptr; }
inline int XPLMIsAvionicsBound(XPLMAvionicsID inHandle) {
    XPLMIsAvionicsBound_f fn = Get_XPLMIsAvionicsBound();
    return (fn != nullptr) ? fn(inHandle) : 0;
}

typedef void (*XPLMSetAvionicsBrightnessRheo_f)(XPLMAvionicsID inHandle, float brightness);
inline XPLMSetAvionicsBrightnessRheo_f Get_XPLMSetAvionicsBrightnessRheo() {
    static XPLMSetAvionicsBrightnessRheo_f s_fn =
        Detail::FindSymbol<XPLMSetAvionicsBrightnessRheo_f>("XPLMSetAvionicsBrightnessRheo");
    return s_fn;
}
inline bool Has_XPLMSetAvionicsBrightnessRheo() {
    return Get_XPLMSetAvionicsBrightnessRheo() != nullptr;
}
inline void XPLMSetAvionicsBrightnessRheo(XPLMAvionicsID inHandle, float brightness) {
    XPLMSetAvionicsBrightnessRheo_f fn = Get_XPLMSetAvionicsBrightnessRheo();
    if (fn != nullptr) fn(inHandle, brightness);
}

typedef float (*XPLMGetAvionicsBrightnessRheo_f)(XPLMAvionicsID inHandle);
inline XPLMGetAvionicsBrightnessRheo_f Get_XPLMGetAvionicsBrightnessRheo() {
    static XPLMGetAvionicsBrightnessRheo_f s_fn =
        Detail::FindSymbol<XPLMGetAvionicsBrightnessRheo_f>("XPLMGetAvionicsBrightnessRheo");
    return s_fn;
}
inline bool Has_XPLMGetAvionicsBrightnessRheo() {
    return Get_XPLMGetAvionicsBrightnessRheo() != nullptr;
}
inline float XPLMGetAvionicsBrightnessRheo(XPLMAvionicsID inHandle) {
    XPLMGetAvionicsBrightnessRheo_f fn = Get_XPLMGetAvionicsBrightnessRheo();
    return (fn != nullptr) ? fn(inHandle) : 0.0f;
}

typedef float (*XPLMGetAvionicsBusVoltsRatio_f)(XPLMAvionicsID inHandle);
inline XPLMGetAvionicsBusVoltsRatio_f Get_XPLMGetAvionicsBusVoltsRatio() {
    static XPLMGetAvionicsBusVoltsRatio_f s_fn =
        Detail::FindSymbol<XPLMGetAvionicsBusVoltsRatio_f>("XPLMGetAvionicsBusVoltsRatio");
    return s_fn;
}
inline bool Has_XPLMGetAvionicsBusVoltsRatio() {
    return Get_XPLMGetAvionicsBusVoltsRatio() != nullptr;
}
inline float XPLMGetAvionicsBusVoltsRatio(XPLMAvionicsID inHandle) {
    XPLMGetAvionicsBusVoltsRatio_f fn = Get_XPLMGetAvionicsBusVoltsRatio();
    return (fn != nullptr) ? fn(inHandle) : 0.0f;
}

typedef int (*XPLMIsCursorOverAvionics_f)(XPLMAvionicsID inHandle, int* outX, int* outY);
inline XPLMIsCursorOverAvionics_f Get_XPLMIsCursorOverAvionics() {
    static XPLMIsCursorOverAvionics_f s_fn =
        Detail::FindSymbol<XPLMIsCursorOverAvionics_f>("XPLMIsCursorOverAvionics");
    return s_fn;
}
inline bool Has_XPLMIsCursorOverAvionics() { return Get_XPLMIsCursorOverAvionics() != nullptr; }
inline int XPLMIsCursorOverAvionics(XPLMAvionicsID inHandle, int* outX, int* outY) {
    XPLMIsCursorOverAvionics_f fn = Get_XPLMIsCursorOverAvionics();
    return (fn != nullptr) ? fn(inHandle, outX, outY) : 0;
}

typedef void (*XPLMAvionicsNeedsDrawing_f)(XPLMAvionicsID inHandle);
inline XPLMAvionicsNeedsDrawing_f Get_XPLMAvionicsNeedsDrawing() {
    static XPLMAvionicsNeedsDrawing_f s_fn =
        Detail::FindSymbol<XPLMAvionicsNeedsDrawing_f>("XPLMAvionicsNeedsDrawing");
    return s_fn;
}
inline bool Has_XPLMAvionicsNeedsDrawing() { return Get_XPLMAvionicsNeedsDrawing() != nullptr; }
inline void XPLMAvionicsNeedsDrawing(XPLMAvionicsID inHandle) {
    XPLMAvionicsNeedsDrawing_f fn = Get_XPLMAvionicsNeedsDrawing();
    if (fn != nullptr) fn(inHandle);
}

typedef void (*XPLMSetAvionicsPopupVisible_f)(XPLMAvionicsID inHandle, int inVisible);
inline XPLMSetAvionicsPopupVisible_f Get_XPLMSetAvionicsPopupVisible() {
    static XPLMSetAvionicsPopupVisible_f s_fn =
        Detail::FindSymbol<XPLMSetAvionicsPopupVisible_f>("XPLMSetAvionicsPopupVisible");
    return s_fn;
}
inline bool Has_XPLMSetAvionicsPopupVisible() {
    return Get_XPLMSetAvionicsPopupVisible() != nullptr;
}
inline void XPLMSetAvionicsPopupVisible(XPLMAvionicsID inHandle, int inVisible) {
    XPLMSetAvionicsPopupVisible_f fn = Get_XPLMSetAvionicsPopupVisible();
    if (fn != nullptr) fn(inHandle, inVisible);
}

typedef int (*XPLMIsAvionicsPopupVisible_f)(XPLMAvionicsID inHandle);
inline XPLMIsAvionicsPopupVisible_f Get_XPLMIsAvionicsPopupVisible() {
    static XPLMIsAvionicsPopupVisible_f s_fn =
        Detail::FindSymbol<XPLMIsAvionicsPopupVisible_f>("XPLMIsAvionicsPopupVisible");
    return s_fn;
}
inline bool Has_XPLMIsAvionicsPopupVisible() {
    return Get_XPLMIsAvionicsPopupVisible() != nullptr;
}
inline int XPLMIsAvionicsPopupVisible(XPLMAvionicsID inHandle) {
    XPLMIsAvionicsPopupVisible_f fn = Get_XPLMIsAvionicsPopupVisible();
    return (fn != nullptr) ? fn(inHandle) : 0;
}

typedef void (*XPLMPopOutAvionics_f)(XPLMAvionicsID inHandle);
inline XPLMPopOutAvionics_f Get_XPLMPopOutAvionics() {
    static XPLMPopOutAvionics_f s_fn =
        Detail::FindSymbol<XPLMPopOutAvionics_f>("XPLMPopOutAvionics");
    return s_fn;
}
inline bool Has_XPLMPopOutAvionics() { return Get_XPLMPopOutAvionics() != nullptr; }
inline void XPLMPopOutAvionics(XPLMAvionicsID inHandle) {
    XPLMPopOutAvionics_f fn = Get_XPLMPopOutAvionics();
    if (fn != nullptr) fn(inHandle);
}

typedef int (*XPLMIsAvionicsPoppedOut_f)(XPLMAvionicsID inHandle);
inline XPLMIsAvionicsPoppedOut_f Get_XPLMIsAvionicsPoppedOut() {
    static XPLMIsAvionicsPoppedOut_f s_fn =
        Detail::FindSymbol<XPLMIsAvionicsPoppedOut_f>("XPLMIsAvionicsPoppedOut");
    return s_fn;
}
inline bool Has_XPLMIsAvionicsPoppedOut() { return Get_XPLMIsAvionicsPoppedOut() != nullptr; }
inline int XPLMIsAvionicsPoppedOut(XPLMAvionicsID inHandle) {
    XPLMIsAvionicsPoppedOut_f fn = Get_XPLMIsAvionicsPoppedOut();
    return (fn != nullptr) ? fn(inHandle) : 0;
}

typedef void (*XPLMSetAvionicsMappedToVR_f)(XPLMAvionicsID inHandle, int inMapped);
inline XPLMSetAvionicsMappedToVR_f Get_XPLMSetAvionicsMappedToVR() {
    static XPLMSetAvionicsMappedToVR_f s_fn =
        Detail::FindSymbol<XPLMSetAvionicsMappedToVR_f>("XPLMSetAvionicsMappedToVR");
    return s_fn;
}
inline bool Has_XPLMSetAvionicsMappedToVR() { return Get_XPLMSetAvionicsMappedToVR() != nullptr; }
inline void XPLMSetAvionicsMappedToVR(XPLMAvionicsID inHandle, int inMapped) {
    XPLMSetAvionicsMappedToVR_f fn = Get_XPLMSetAvionicsMappedToVR();
    if (fn != nullptr) fn(inHandle, inMapped);
}

typedef int (*XPLMIsAvionicsMappedToVR_f)(XPLMAvionicsID inHandle);
inline XPLMIsAvionicsMappedToVR_f Get_XPLMIsAvionicsMappedToVR() {
    static XPLMIsAvionicsMappedToVR_f s_fn =
        Detail::FindSymbol<XPLMIsAvionicsMappedToVR_f>("XPLMIsAvionicsMappedToVR");
    return s_fn;
}
inline bool Has_XPLMIsAvionicsMappedToVR() { return Get_XPLMIsAvionicsMappedToVR() != nullptr; }
inline int XPLMIsAvionicsMappedToVR(XPLMAvionicsID inHandle) {
    XPLMIsAvionicsMappedToVR_f fn = Get_XPLMIsAvionicsMappedToVR();
    return (fn != nullptr) ? fn(inHandle) : 0;
}

typedef void (*XPLMTakeAvionicsKeyboardFocus_f)(XPLMAvionicsID inHandle);
inline XPLMTakeAvionicsKeyboardFocus_f Get_XPLMTakeAvionicsKeyboardFocus() {
    static XPLMTakeAvionicsKeyboardFocus_f s_fn =
        Detail::FindSymbol<XPLMTakeAvionicsKeyboardFocus_f>("XPLMTakeAvionicsKeyboardFocus");
    return s_fn;
}
inline bool Has_XPLMTakeAvionicsKeyboardFocus() {
    return Get_XPLMTakeAvionicsKeyboardFocus() != nullptr;
}
inline void XPLMTakeAvionicsKeyboardFocus(XPLMAvionicsID inHandle) {
    XPLMTakeAvionicsKeyboardFocus_f fn = Get_XPLMTakeAvionicsKeyboardFocus();
    if (fn != nullptr) fn(inHandle);
}

typedef int (*XPLMHasAvionicsKeyboardFocus_f)(XPLMAvionicsID inHandle);
inline XPLMHasAvionicsKeyboardFocus_f Get_XPLMHasAvionicsKeyboardFocus() {
    static XPLMHasAvionicsKeyboardFocus_f s_fn =
        Detail::FindSymbol<XPLMHasAvionicsKeyboardFocus_f>("XPLMHasAvionicsKeyboardFocus");
    return s_fn;
}
inline bool Has_XPLMHasAvionicsKeyboardFocus() {
    return Get_XPLMHasAvionicsKeyboardFocus() != nullptr;
}
inline int XPLMHasAvionicsKeyboardFocus(XPLMAvionicsID inHandle) {
    XPLMHasAvionicsKeyboardFocus_f fn = Get_XPLMHasAvionicsKeyboardFocus();
    return (fn != nullptr) ? fn(inHandle) : 0;
}

typedef void (*XPLMGetAvionicsGeometry_f)(XPLMAvionicsID inHandle,
                                          int* outLeft, int* outTop,
                                          int* outRight, int* outBottom);
inline XPLMGetAvionicsGeometry_f Get_XPLMGetAvionicsGeometry() {
    static XPLMGetAvionicsGeometry_f s_fn =
        Detail::FindSymbol<XPLMGetAvionicsGeometry_f>("XPLMGetAvionicsGeometry");
    return s_fn;
}
inline bool Has_XPLMGetAvionicsGeometry() { return Get_XPLMGetAvionicsGeometry() != nullptr; }
inline void XPLMGetAvionicsGeometry(XPLMAvionicsID inHandle,
                                    int* outLeft, int* outTop,
                                    int* outRight, int* outBottom) {
    XPLMGetAvionicsGeometry_f fn = Get_XPLMGetAvionicsGeometry();
    if (fn != nullptr) fn(inHandle, outLeft, outTop, outRight, outBottom);
}

typedef void (*XPLMSetAvionicsGeometry_f)(XPLMAvionicsID inHandle,
                                          int inLeft, int inTop,
                                          int inRight, int inBottom);
inline XPLMSetAvionicsGeometry_f Get_XPLMSetAvionicsGeometry() {
    static XPLMSetAvionicsGeometry_f s_fn =
        Detail::FindSymbol<XPLMSetAvionicsGeometry_f>("XPLMSetAvionicsGeometry");
    return s_fn;
}
inline bool Has_XPLMSetAvionicsGeometry() { return Get_XPLMSetAvionicsGeometry() != nullptr; }
inline void XPLMSetAvionicsGeometry(XPLMAvionicsID inHandle,
                                    int inLeft, int inTop,
                                    int inRight, int inBottom) {
    XPLMSetAvionicsGeometry_f fn = Get_XPLMSetAvionicsGeometry();
    if (fn != nullptr) fn(inHandle, inLeft, inTop, inRight, inBottom);
}

typedef void (*XPLMGetAvionicsGeometryOS_f)(XPLMAvionicsID inHandle,
                                            int* outLeft, int* outTop,
                                            int* outRight, int* outBottom);
inline XPLMGetAvionicsGeometryOS_f Get_XPLMGetAvionicsGeometryOS() {
    static XPLMGetAvionicsGeometryOS_f s_fn =
        Detail::FindSymbol<XPLMGetAvionicsGeometryOS_f>("XPLMGetAvionicsGeometryOS");
    return s_fn;
}
inline bool Has_XPLMGetAvionicsGeometryOS() { return Get_XPLMGetAvionicsGeometryOS() != nullptr; }
inline void XPLMGetAvionicsGeometryOS(XPLMAvionicsID inHandle,
                                      int* outLeft, int* outTop,
                                      int* outRight, int* outBottom) {
    XPLMGetAvionicsGeometryOS_f fn = Get_XPLMGetAvionicsGeometryOS();
    if (fn != nullptr) fn(inHandle, outLeft, outTop, outRight, outBottom);
}

typedef void (*XPLMSetAvionicsGeometryOS_f)(XPLMAvionicsID inHandle,
                                            int inLeft, int inTop,
                                            int inRight, int inBottom);
inline XPLMSetAvionicsGeometryOS_f Get_XPLMSetAvionicsGeometryOS() {
    static XPLMSetAvionicsGeometryOS_f s_fn =
        Detail::FindSymbol<XPLMSetAvionicsGeometryOS_f>("XPLMSetAvionicsGeometryOS");
    return s_fn;
}
inline bool Has_XPLMSetAvionicsGeometryOS() { return Get_XPLMSetAvionicsGeometryOS() != nullptr; }
inline void XPLMSetAvionicsGeometryOS(XPLMAvionicsID inHandle,
                                      int inLeft, int inTop,
                                      int inRight, int inBottom) {
    XPLMSetAvionicsGeometryOS_f fn = Get_XPLMSetAvionicsGeometryOS();
    if (fn != nullptr) fn(inHandle, inLeft, inTop, inRight, inBottom);
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_DISPLAY_H
