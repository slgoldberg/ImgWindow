/*
 * DynaXPLM -- XPLMPanelGraphics.h Dynamic APIs (XPLM 440)
 *
 * Auto-generated from Laminar XPLMPanelGraphics.h (83 APIs).
 * Do NOT hand-edit -- re-run contrib/DynaXPLM/tools/gen_panel_graphics.py
 * against Laminar's official XPLMPanelGraphics.h to update.
 *
 * Does NOT require #include "XPLMPanelGraphics.h" or -DXPLM440=1.
 * Check DynaXPLM::HasSafePanelGraphics() before calling on XP 12.4.4b1/b2.
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_PANEL_GRAPHICS_H
#define DYNA_XPLM_PANEL_GRAPHICS_H

#include "dyna_XPLMCore.h"
#include "XPLMDisplay.h"

namespace DynaXPLM {

// ---------------------------------------------------------------------------
// Panel Graphics Types, Enums & Structs (XPLM 440)
// ---------------------------------------------------------------------------

struct XPLMVertex_t {
    float x;
    float y;
};

struct XPLMVertexColor_t {
    float x;
    float y;
    uint32_t color;
};

enum {
    xplm_LineCapButt = 0,
    xplm_LineCapRound = 1,
    xplm_LineCapSquare = 2
};

typedef int XPLMLineCap_t;

enum {
    xplm_CharSetDigits = 0,
    xplm_CharSetASCII = 1,
    xplm_CharSetUnicode = 2
};

typedef int XPLMCharSet_t;

enum {
    xplm_JustLeft = 0,
    xplm_JustCenter = 1,
    xplm_JustRight = 2
};

typedef int XPLMJustification_t;

struct XPLMFontMetrics_t {
    int structSize;
    float lineHeight;
    float lineAscent;
    float lineDescent;
};

typedef void* XPLMFontHandle;

typedef void * XPLMTextureAtlasRef;

struct XPLMTextureVertex_t {
    float x;
    float y;
    float s;
    float t;
};

enum {
    xplm_Texture_WeatherRadar1 = 0,
    xplm_Texture_WeatherRadar2 = 1
};

typedef int XPLMTextureSource;

enum {
    xplm_TouchZone_Nothing = 0,
    xplm_TouchZone_Command = 1,
    xplm_TouchZone_Identifier = 2
};

typedef int XPLMTouchZone;

typedef void (* XPLMTouchEvent_f)( int identifier, XPLMMouseStatus status, int x, int y, int dx, int dy, int button, void* ref);

struct XPLMTouchZoneSpec_t {
    int structSize;
    XPLMTouchZone type;
    XPLMCommandRef command;
    int identifier;
    int left;
    int top;
    int right;
    int bottom;
};

typedef void * XPLMRetainedDrawing_t;

enum {
    xplm_SVT_Terrain = 1,
    xplm_SVT_Runways = 2,
    xplm_SVT_Obstacles = 4,
    xplm_SVT_FlightPath = 8,
    xplm_SVT_Traffic = 16,
    xplm_SVT_AirportSigns = 32,
    xplm_SVT_ILSHoops = 64,
    xplm_SVT_HorizonHeading = 128,
    xplm_SVT_All = 255
};

typedef int XPLMSVTFeatures;

struct XPLMCreateSVT_t {
    int structSize;
    int pilotIndex;
    float pixelsPerDegree;
};

typedef void * XPLMSVTDisplayRef;

struct XPLMSVTCustomData_t {
    int structSize;
    float pitchDeg;
    float rollDeg;
    float headingMagDeg;
    float magVarDeg;
    float indicatedAltFt;
    float baroSettingInHg;
    int hsiSource;
    float hdefDots;
    float vdefDots;
};

enum {
    xplm_Map_Nexrad = 1,
    xplm_Map_clouds = 2,
    xplm_Map_color_IR = 4,
    xplm_Map_Topo = 8,
    xplm_Map_Terrain = 16,
    xplm_Map_Water = 32,
    xplm_Map_EGPWS = 64,
    xplm_Map_raw_elev = 128,
    xplm_Map_safe_taxi = 256
};

typedef int XPLMMapLayers;

enum {
    xplm_EGPWS_Style_Blocky = 0,
    xplm_EGPWS_Style_Smooth = 1
};

typedef int XPLMEGPWSStyle;

struct XPLMMapCustomData_t {
    int structSize;
    float datLat;
    float datLon;
    int centerX;
    int centerY;
    int roseRadius;
    float mapRange;
    int orientation;
    float terrainWarn;
    float terrainCaution;
    float acfAlt;
    int gearDown;
    float trueRotation;
    float nearestRwyElev;
    float egpwsBrightness;
    XPLMEGPWSStyle egpwsStyle;
};

struct XPLMCreateMap_t {
    int structSize;
    int pilotIndex;
};

typedef void * XPLMMapDisplayRef;

struct XPLMMapDrawInfo_t {
    int structSize;
    XPLMMapLayers layers;
    int left;
    int top;
    int right;
    int bottom;
};

struct XPLMDrawCall_t {
    void * tex_ref;
    float scissors[4];
    int idx_offset;
    int element_count;
    int vtx_offset;
};

struct XPLMMesh_t {
    int vertex_count;
    const float * vertices;
    int index_count;
    const uint16_t* indices;
};

// ---------------------------------------------------------------------------
// Panel Graphics Dynamic Functions (83 APIs, XPLM 440)
// ---------------------------------------------------------------------------

typedef uint32_t (*XPLMMakeColor_f)(float red, float green, float blue, float alpha);
inline XPLMMakeColor_f Get_XPLMMakeColor() {
    static XPLMMakeColor_f s_fn = Detail::FindSymbol<XPLMMakeColor_f>("XPLMMakeColor");
    return s_fn;
}
inline bool Has_XPLMMakeColor() { return Get_XPLMMakeColor() != nullptr; }
inline uint32_t XPLMMakeColor(float red, float green, float blue, float alpha) {
    XPLMMakeColor_f fn = Get_XPLMMakeColor();
    return (fn != nullptr) ? fn(red, green, blue, alpha) : 0u;
}

typedef void (*XPLMSetLineCap_f)(XPLMLineCap_t lineCap);
inline XPLMSetLineCap_f Get_XPLMSetLineCap() {
    static XPLMSetLineCap_f s_fn = Detail::FindSymbol<XPLMSetLineCap_f>("XPLMSetLineCap");
    return s_fn;
}
inline bool Has_XPLMSetLineCap() { return Get_XPLMSetLineCap() != nullptr; }
inline void XPLMSetLineCap(XPLMLineCap_t lineCap) {
    XPLMSetLineCap_f fn = Get_XPLMSetLineCap();
    if (fn != nullptr) fn(lineCap);
}

typedef void (*XPLMLines_f)(uint32_t color, const XPLMVertex_t vertices[], int count);
inline XPLMLines_f Get_XPLMLines() {
    static XPLMLines_f s_fn = Detail::FindSymbol<XPLMLines_f>("XPLMLines");
    return s_fn;
}
inline bool Has_XPLMLines() { return Get_XPLMLines() != nullptr; }
inline void XPLMLines(uint32_t color, const XPLMVertex_t vertices[], int count) {
    XPLMLines_f fn = Get_XPLMLines();
    if (fn != nullptr) fn(color, vertices, count);
}

typedef void (*XPLMLinesWithWidth_f)(uint32_t color, float lineWidth, const XPLMVertex_t vertices[], int count);
inline XPLMLinesWithWidth_f Get_XPLMLinesWithWidth() {
    static XPLMLinesWithWidth_f s_fn = Detail::FindSymbol<XPLMLinesWithWidth_f>("XPLMLinesWithWidth");
    return s_fn;
}
inline bool Has_XPLMLinesWithWidth() { return Get_XPLMLinesWithWidth() != nullptr; }
inline void XPLMLinesWithWidth(uint32_t color, float lineWidth, const XPLMVertex_t vertices[], int count) {
    XPLMLinesWithWidth_f fn = Get_XPLMLinesWithWidth();
    if (fn != nullptr) fn(color, lineWidth, vertices, count);
}

typedef void (*XPLMLinesc_f)(const XPLMVertexColor_t vertices[], int count);
inline XPLMLinesc_f Get_XPLMLinesc() {
    static XPLMLinesc_f s_fn = Detail::FindSymbol<XPLMLinesc_f>("XPLMLinesc");
    return s_fn;
}
inline bool Has_XPLMLinesc() { return Get_XPLMLinesc() != nullptr; }
inline void XPLMLinesc(const XPLMVertexColor_t vertices[], int count) {
    XPLMLinesc_f fn = Get_XPLMLinesc();
    if (fn != nullptr) fn(vertices, count);
}

typedef void (*XPLMLinescWithWidth_f)(float lineWidth, const XPLMVertexColor_t vertices[], int count);
inline XPLMLinescWithWidth_f Get_XPLMLinescWithWidth() {
    static XPLMLinescWithWidth_f s_fn = Detail::FindSymbol<XPLMLinescWithWidth_f>("XPLMLinescWithWidth");
    return s_fn;
}
inline bool Has_XPLMLinescWithWidth() { return Get_XPLMLinescWithWidth() != nullptr; }
inline void XPLMLinescWithWidth(float lineWidth, const XPLMVertexColor_t vertices[], int count) {
    XPLMLinescWithWidth_f fn = Get_XPLMLinescWithWidth();
    if (fn != nullptr) fn(lineWidth, vertices, count);
}

typedef void (*XPLMLinesStipple_f)(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth);
inline XPLMLinesStipple_f Get_XPLMLinesStipple() {
    static XPLMLinesStipple_f s_fn = Detail::FindSymbol<XPLMLinesStipple_f>("XPLMLinesStipple");
    return s_fn;
}
inline bool Has_XPLMLinesStipple() { return Get_XPLMLinesStipple() != nullptr; }
inline void XPLMLinesStipple(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth) {
    XPLMLinesStipple_f fn = Get_XPLMLinesStipple();
    if (fn != nullptr) fn(color, pts, count, dashLength, lineWidth);
}

typedef void (*XPLMLineStrip_f)(uint32_t color, const XPLMVertex_t pts[], int count);
inline XPLMLineStrip_f Get_XPLMLineStrip() {
    static XPLMLineStrip_f s_fn = Detail::FindSymbol<XPLMLineStrip_f>("XPLMLineStrip");
    return s_fn;
}
inline bool Has_XPLMLineStrip() { return Get_XPLMLineStrip() != nullptr; }
inline void XPLMLineStrip(uint32_t color, const XPLMVertex_t pts[], int count) {
    XPLMLineStrip_f fn = Get_XPLMLineStrip();
    if (fn != nullptr) fn(color, pts, count);
}

typedef void (*XPLMLineStripWithWidth_f)(uint32_t color, float lineWidth, const XPLMVertex_t pts[], int count);
inline XPLMLineStripWithWidth_f Get_XPLMLineStripWithWidth() {
    static XPLMLineStripWithWidth_f s_fn = Detail::FindSymbol<XPLMLineStripWithWidth_f>("XPLMLineStripWithWidth");
    return s_fn;
}
inline bool Has_XPLMLineStripWithWidth() { return Get_XPLMLineStripWithWidth() != nullptr; }
inline void XPLMLineStripWithWidth(uint32_t color, float lineWidth, const XPLMVertex_t pts[], int count) {
    XPLMLineStripWithWidth_f fn = Get_XPLMLineStripWithWidth();
    if (fn != nullptr) fn(color, lineWidth, pts, count);
}

typedef void (*XPLMLineStripc_f)(const XPLMVertexColor_t pts[], int count);
inline XPLMLineStripc_f Get_XPLMLineStripc() {
    static XPLMLineStripc_f s_fn = Detail::FindSymbol<XPLMLineStripc_f>("XPLMLineStripc");
    return s_fn;
}
inline bool Has_XPLMLineStripc() { return Get_XPLMLineStripc() != nullptr; }
inline void XPLMLineStripc(const XPLMVertexColor_t pts[], int count) {
    XPLMLineStripc_f fn = Get_XPLMLineStripc();
    if (fn != nullptr) fn(pts, count);
}

typedef void (*XPLMLineStripcWithWidth_f)(float lineWidth, const XPLMVertexColor_t pts[], int count);
inline XPLMLineStripcWithWidth_f Get_XPLMLineStripcWithWidth() {
    static XPLMLineStripcWithWidth_f s_fn = Detail::FindSymbol<XPLMLineStripcWithWidth_f>("XPLMLineStripcWithWidth");
    return s_fn;
}
inline bool Has_XPLMLineStripcWithWidth() { return Get_XPLMLineStripcWithWidth() != nullptr; }
inline void XPLMLineStripcWithWidth(float lineWidth, const XPLMVertexColor_t pts[], int count) {
    XPLMLineStripcWithWidth_f fn = Get_XPLMLineStripcWithWidth();
    if (fn != nullptr) fn(lineWidth, pts, count);
}

typedef void (*XPLMLineStripStipple_f)(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth);
inline XPLMLineStripStipple_f Get_XPLMLineStripStipple() {
    static XPLMLineStripStipple_f s_fn = Detail::FindSymbol<XPLMLineStripStipple_f>("XPLMLineStripStipple");
    return s_fn;
}
inline bool Has_XPLMLineStripStipple() { return Get_XPLMLineStripStipple() != nullptr; }
inline void XPLMLineStripStipple(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth) {
    XPLMLineStripStipple_f fn = Get_XPLMLineStripStipple();
    if (fn != nullptr) fn(color, pts, count, dashLength, lineWidth);
}

typedef void (*XPLMLineLoop_f)(uint32_t color, const XPLMVertex_t pts[], int count);
inline XPLMLineLoop_f Get_XPLMLineLoop() {
    static XPLMLineLoop_f s_fn = Detail::FindSymbol<XPLMLineLoop_f>("XPLMLineLoop");
    return s_fn;
}
inline bool Has_XPLMLineLoop() { return Get_XPLMLineLoop() != nullptr; }
inline void XPLMLineLoop(uint32_t color, const XPLMVertex_t pts[], int count) {
    XPLMLineLoop_f fn = Get_XPLMLineLoop();
    if (fn != nullptr) fn(color, pts, count);
}

typedef void (*XPLMLineLoopWithWidth_f)(uint32_t color, float lineWidth, const XPLMVertex_t pts[], int count);
inline XPLMLineLoopWithWidth_f Get_XPLMLineLoopWithWidth() {
    static XPLMLineLoopWithWidth_f s_fn = Detail::FindSymbol<XPLMLineLoopWithWidth_f>("XPLMLineLoopWithWidth");
    return s_fn;
}
inline bool Has_XPLMLineLoopWithWidth() { return Get_XPLMLineLoopWithWidth() != nullptr; }
inline void XPLMLineLoopWithWidth(uint32_t color, float lineWidth, const XPLMVertex_t pts[], int count) {
    XPLMLineLoopWithWidth_f fn = Get_XPLMLineLoopWithWidth();
    if (fn != nullptr) fn(color, lineWidth, pts, count);
}

typedef void (*XPLMLineLoopc_f)(const XPLMVertexColor_t pts[], int count);
inline XPLMLineLoopc_f Get_XPLMLineLoopc() {
    static XPLMLineLoopc_f s_fn = Detail::FindSymbol<XPLMLineLoopc_f>("XPLMLineLoopc");
    return s_fn;
}
inline bool Has_XPLMLineLoopc() { return Get_XPLMLineLoopc() != nullptr; }
inline void XPLMLineLoopc(const XPLMVertexColor_t pts[], int count) {
    XPLMLineLoopc_f fn = Get_XPLMLineLoopc();
    if (fn != nullptr) fn(pts, count);
}

typedef void (*XPLMLineLoopcWithWidth_f)(float lineWidth, const XPLMVertexColor_t pts[], int count);
inline XPLMLineLoopcWithWidth_f Get_XPLMLineLoopcWithWidth() {
    static XPLMLineLoopcWithWidth_f s_fn = Detail::FindSymbol<XPLMLineLoopcWithWidth_f>("XPLMLineLoopcWithWidth");
    return s_fn;
}
inline bool Has_XPLMLineLoopcWithWidth() { return Get_XPLMLineLoopcWithWidth() != nullptr; }
inline void XPLMLineLoopcWithWidth(float lineWidth, const XPLMVertexColor_t pts[], int count) {
    XPLMLineLoopcWithWidth_f fn = Get_XPLMLineLoopcWithWidth();
    if (fn != nullptr) fn(lineWidth, pts, count);
}

typedef void (*XPLMLineLoopStipple_f)(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth);
inline XPLMLineLoopStipple_f Get_XPLMLineLoopStipple() {
    static XPLMLineLoopStipple_f s_fn = Detail::FindSymbol<XPLMLineLoopStipple_f>("XPLMLineLoopStipple");
    return s_fn;
}
inline bool Has_XPLMLineLoopStipple() { return Get_XPLMLineLoopStipple() != nullptr; }
inline void XPLMLineLoopStipple(uint32_t color, const XPLMVertex_t pts[], int count, float dashLength, float lineWidth) {
    XPLMLineLoopStipple_f fn = Get_XPLMLineLoopStipple();
    if (fn != nullptr) fn(color, pts, count, dashLength, lineWidth);
}

typedef void (*XPLMPolygon_f)(uint32_t color, const XPLMVertex_t vertices[], int count);
inline XPLMPolygon_f Get_XPLMPolygon() {
    static XPLMPolygon_f s_fn = Detail::FindSymbol<XPLMPolygon_f>("XPLMPolygon");
    return s_fn;
}
inline bool Has_XPLMPolygon() { return Get_XPLMPolygon() != nullptr; }
inline void XPLMPolygon(uint32_t color, const XPLMVertex_t vertices[], int count) {
    XPLMPolygon_f fn = Get_XPLMPolygon();
    if (fn != nullptr) fn(color, vertices, count);
}

typedef void (*XPLMPolygonc_f)(const XPLMVertexColor_t vertices[], int count);
inline XPLMPolygonc_f Get_XPLMPolygonc() {
    static XPLMPolygonc_f s_fn = Detail::FindSymbol<XPLMPolygonc_f>("XPLMPolygonc");
    return s_fn;
}
inline bool Has_XPLMPolygonc() { return Get_XPLMPolygonc() != nullptr; }
inline void XPLMPolygonc(const XPLMVertexColor_t vertices[], int count) {
    XPLMPolygonc_f fn = Get_XPLMPolygonc();
    if (fn != nullptr) fn(vertices, count);
}

typedef void (*XPLMQuadstrip_f)(uint32_t color, const XPLMVertex_t vertices[], int count);
inline XPLMQuadstrip_f Get_XPLMQuadstrip() {
    static XPLMQuadstrip_f s_fn = Detail::FindSymbol<XPLMQuadstrip_f>("XPLMQuadstrip");
    return s_fn;
}
inline bool Has_XPLMQuadstrip() { return Get_XPLMQuadstrip() != nullptr; }
inline void XPLMQuadstrip(uint32_t color, const XPLMVertex_t vertices[], int count) {
    XPLMQuadstrip_f fn = Get_XPLMQuadstrip();
    if (fn != nullptr) fn(color, vertices, count);
}

typedef void (*XPLMQuadstripc_f)(const XPLMVertexColor_t vertices[], int count);
inline XPLMQuadstripc_f Get_XPLMQuadstripc() {
    static XPLMQuadstripc_f s_fn = Detail::FindSymbol<XPLMQuadstripc_f>("XPLMQuadstripc");
    return s_fn;
}
inline bool Has_XPLMQuadstripc() { return Get_XPLMQuadstripc() != nullptr; }
inline void XPLMQuadstripc(const XPLMVertexColor_t vertices[], int count) {
    XPLMQuadstripc_f fn = Get_XPLMQuadstripc();
    if (fn != nullptr) fn(vertices, count);
}

typedef XPLMFontHandle (*XPLMCreateFont_f)(XPLMCharSet_t charset);
inline XPLMCreateFont_f Get_XPLMCreateFont() {
    static XPLMCreateFont_f s_fn = Detail::FindSymbol<XPLMCreateFont_f>("XPLMCreateFont");
    return s_fn;
}
inline bool Has_XPLMCreateFont() { return Get_XPLMCreateFont() != nullptr; }
inline XPLMFontHandle XPLMCreateFont(XPLMCharSet_t charset) {
    XPLMCreateFont_f fn = Get_XPLMCreateFont();
    return (fn != nullptr) ? fn(charset) : nullptr;
}

typedef void (*XPLMDestroyFont_f)(XPLMFontHandle font);
inline XPLMDestroyFont_f Get_XPLMDestroyFont() {
    static XPLMDestroyFont_f s_fn = Detail::FindSymbol<XPLMDestroyFont_f>("XPLMDestroyFont");
    return s_fn;
}
inline bool Has_XPLMDestroyFont() { return Get_XPLMDestroyFont() != nullptr; }
inline void XPLMDestroyFont(XPLMFontHandle font) {
    XPLMDestroyFont_f fn = Get_XPLMDestroyFont();
    if (fn != nullptr) fn(font);
}

typedef int (*XPLMFontAddFace_f)(XPLMFontHandle font, char const* ttf_path);
inline XPLMFontAddFace_f Get_XPLMFontAddFace() {
    static XPLMFontAddFace_f s_fn = Detail::FindSymbol<XPLMFontAddFace_f>("XPLMFontAddFace");
    return s_fn;
}
inline bool Has_XPLMFontAddFace() { return Get_XPLMFontAddFace() != nullptr; }
inline int XPLMFontAddFace(XPLMFontHandle font, char const* ttf_path) {
    XPLMFontAddFace_f fn = Get_XPLMFontAddFace();
    return (fn != nullptr) ? fn(font, ttf_path) : static_cast<int>(0);
}

typedef void (*XPLMFontGetMetrics_f)(XPLMFontHandle font, float fontSize, XPLMFontMetrics_t* outMetrics);
inline XPLMFontGetMetrics_f Get_XPLMFontGetMetrics() {
    static XPLMFontGetMetrics_f s_fn = Detail::FindSymbol<XPLMFontGetMetrics_f>("XPLMFontGetMetrics");
    return s_fn;
}
inline bool Has_XPLMFontGetMetrics() { return Get_XPLMFontGetMetrics() != nullptr; }
inline void XPLMFontGetMetrics(XPLMFontHandle font, float fontSize, XPLMFontMetrics_t* outMetrics) {
    XPLMFontGetMetrics_f fn = Get_XPLMFontGetMetrics();
    if (fn != nullptr) fn(font, fontSize, outMetrics);
}

typedef float (*XPLMFontMeasureString_f)(XPLMFontHandle font, float fontSize, char const* string);
inline XPLMFontMeasureString_f Get_XPLMFontMeasureString() {
    static XPLMFontMeasureString_f s_fn = Detail::FindSymbol<XPLMFontMeasureString_f>("XPLMFontMeasureString");
    return s_fn;
}
inline bool Has_XPLMFontMeasureString() { return Get_XPLMFontMeasureString() != nullptr; }
inline float XPLMFontMeasureString(XPLMFontHandle font, float fontSize, char const* string) {
    XPLMFontMeasureString_f fn = Get_XPLMFontMeasureString();
    return (fn != nullptr) ? fn(font, fontSize, string) : 0.0f;
}

typedef int (*XPLMFontGetLineCount_f)(XPLMFontHandle font, float fontSize, char const* string, float width);
inline XPLMFontGetLineCount_f Get_XPLMFontGetLineCount() {
    static XPLMFontGetLineCount_f s_fn = Detail::FindSymbol<XPLMFontGetLineCount_f>("XPLMFontGetLineCount");
    return s_fn;
}
inline bool Has_XPLMFontGetLineCount() { return Get_XPLMFontGetLineCount() != nullptr; }
inline int XPLMFontGetLineCount(XPLMFontHandle font, float fontSize, char const* string, float width) {
    XPLMFontGetLineCount_f fn = Get_XPLMFontGetLineCount();
    return (fn != nullptr) ? fn(font, fontSize, string, width) : static_cast<int>(0);
}

typedef int (*XPLMFontFitForward_f)(XPLMFontHandle font, float fontSize, char const* string, float width);
inline XPLMFontFitForward_f Get_XPLMFontFitForward() {
    static XPLMFontFitForward_f s_fn = Detail::FindSymbol<XPLMFontFitForward_f>("XPLMFontFitForward");
    return s_fn;
}
inline bool Has_XPLMFontFitForward() { return Get_XPLMFontFitForward() != nullptr; }
inline int XPLMFontFitForward(XPLMFontHandle font, float fontSize, char const* string, float width) {
    XPLMFontFitForward_f fn = Get_XPLMFontFitForward();
    return (fn != nullptr) ? fn(font, fontSize, string, width) : static_cast<int>(0);
}

typedef int (*XPLMFontFitReverse_f)(XPLMFontHandle font, float fontSize, char const* string, float width);
inline XPLMFontFitReverse_f Get_XPLMFontFitReverse() {
    static XPLMFontFitReverse_f s_fn = Detail::FindSymbol<XPLMFontFitReverse_f>("XPLMFontFitReverse");
    return s_fn;
}
inline bool Has_XPLMFontFitReverse() { return Get_XPLMFontFitReverse() != nullptr; }
inline int XPLMFontFitReverse(XPLMFontHandle font, float fontSize, char const* string, float width) {
    XPLMFontFitReverse_f fn = Get_XPLMFontFitReverse();
    return (fn != nullptr) ? fn(font, fontSize, string, width) : static_cast<int>(0);
}

typedef void (*XPLMFontDrawString_f)(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, XPLMJustification_t justification);
inline XPLMFontDrawString_f Get_XPLMFontDrawString() {
    static XPLMFontDrawString_f s_fn = Detail::FindSymbol<XPLMFontDrawString_f>("XPLMFontDrawString");
    return s_fn;
}
inline bool Has_XPLMFontDrawString() { return Get_XPLMFontDrawString() != nullptr; }
inline void XPLMFontDrawString(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, XPLMJustification_t justification) {
    XPLMFontDrawString_f fn = Get_XPLMFontDrawString();
    if (fn != nullptr) fn(font, color, fontSize, x, y, string, justification);
}

typedef void (*XPLMFontDrawStringFixedSpacing_f)(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, int fixedSpacing, XPLMJustification_t justification);
inline XPLMFontDrawStringFixedSpacing_f Get_XPLMFontDrawStringFixedSpacing() {
    static XPLMFontDrawStringFixedSpacing_f s_fn = Detail::FindSymbol<XPLMFontDrawStringFixedSpacing_f>("XPLMFontDrawStringFixedSpacing");
    return s_fn;
}
inline bool Has_XPLMFontDrawStringFixedSpacing() { return Get_XPLMFontDrawStringFixedSpacing() != nullptr; }
inline void XPLMFontDrawStringFixedSpacing(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, int fixedSpacing, XPLMJustification_t justification) {
    XPLMFontDrawStringFixedSpacing_f fn = Get_XPLMFontDrawStringFixedSpacing();
    if (fn != nullptr) fn(font, color, fontSize, x, y, string, fixedSpacing, justification);
}

typedef void (*XPLMFontDrawStringWordWrapped_f)(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, int wrapWidth, XPLMJustification_t justification);
inline XPLMFontDrawStringWordWrapped_f Get_XPLMFontDrawStringWordWrapped() {
    static XPLMFontDrawStringWordWrapped_f s_fn = Detail::FindSymbol<XPLMFontDrawStringWordWrapped_f>("XPLMFontDrawStringWordWrapped");
    return s_fn;
}
inline bool Has_XPLMFontDrawStringWordWrapped() { return Get_XPLMFontDrawStringWordWrapped() != nullptr; }
inline void XPLMFontDrawStringWordWrapped(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, int wrapWidth, XPLMJustification_t justification) {
    XPLMFontDrawStringWordWrapped_f fn = Get_XPLMFontDrawStringWordWrapped();
    if (fn != nullptr) fn(font, color, fontSize, x, y, string, wrapWidth, justification);
}

typedef void (*XPLMFontDrawStringRotated_f)(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, float angle, XPLMJustification_t justification);
inline XPLMFontDrawStringRotated_f Get_XPLMFontDrawStringRotated() {
    static XPLMFontDrawStringRotated_f s_fn = Detail::FindSymbol<XPLMFontDrawStringRotated_f>("XPLMFontDrawStringRotated");
    return s_fn;
}
inline bool Has_XPLMFontDrawStringRotated() { return Get_XPLMFontDrawStringRotated() != nullptr; }
inline void XPLMFontDrawStringRotated(XPLMFontHandle font, uint32_t color, float fontSize, float x, float y, char const* string, float angle, XPLMJustification_t justification) {
    XPLMFontDrawStringRotated_f fn = Get_XPLMFontDrawStringRotated();
    if (fn != nullptr) fn(font, color, fontSize, x, y, string, angle, justification);
}

typedef XPLMTextureAtlasRef (*XPLMCreateTextureAtlas_f)(void);
inline XPLMCreateTextureAtlas_f Get_XPLMCreateTextureAtlas() {
    static XPLMCreateTextureAtlas_f s_fn = Detail::FindSymbol<XPLMCreateTextureAtlas_f>("XPLMCreateTextureAtlas");
    return s_fn;
}
inline bool Has_XPLMCreateTextureAtlas() { return Get_XPLMCreateTextureAtlas() != nullptr; }
inline XPLMTextureAtlasRef XPLMCreateTextureAtlas() {
    XPLMCreateTextureAtlas_f fn = Get_XPLMCreateTextureAtlas();
    return (fn != nullptr) ? fn() : nullptr;
}

typedef void (*XPLMDestroyTextureAtlas_f)(XPLMTextureAtlasRef inTextureAtlas);
inline XPLMDestroyTextureAtlas_f Get_XPLMDestroyTextureAtlas() {
    static XPLMDestroyTextureAtlas_f s_fn = Detail::FindSymbol<XPLMDestroyTextureAtlas_f>("XPLMDestroyTextureAtlas");
    return s_fn;
}
inline bool Has_XPLMDestroyTextureAtlas() { return Get_XPLMDestroyTextureAtlas() != nullptr; }
inline void XPLMDestroyTextureAtlas(XPLMTextureAtlasRef inTextureAtlas) {
    XPLMDestroyTextureAtlas_f fn = Get_XPLMDestroyTextureAtlas();
    if (fn != nullptr) fn(inTextureAtlas);
}

typedef int (*XPLMTextureAtlasAddImageFile_f)(XPLMTextureAtlasRef inTextureAtlas, const char * inImageFilePath);
inline XPLMTextureAtlasAddImageFile_f Get_XPLMTextureAtlasAddImageFile() {
    static XPLMTextureAtlasAddImageFile_f s_fn = Detail::FindSymbol<XPLMTextureAtlasAddImageFile_f>("XPLMTextureAtlasAddImageFile");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasAddImageFile() { return Get_XPLMTextureAtlasAddImageFile() != nullptr; }
inline int XPLMTextureAtlasAddImageFile(XPLMTextureAtlasRef inTextureAtlas, const char * inImageFilePath) {
    XPLMTextureAtlasAddImageFile_f fn = Get_XPLMTextureAtlasAddImageFile();
    return (fn != nullptr) ? fn(inTextureAtlas, inImageFilePath) : static_cast<int>(0);
}

typedef int (*XPLMTextureAtlasAddImageFileSet_f)(XPLMTextureAtlasRef inTextureAtlas, const char * inImageFilePath, int inCellsX, int inCellsY);
inline XPLMTextureAtlasAddImageFileSet_f Get_XPLMTextureAtlasAddImageFileSet() {
    static XPLMTextureAtlasAddImageFileSet_f s_fn = Detail::FindSymbol<XPLMTextureAtlasAddImageFileSet_f>("XPLMTextureAtlasAddImageFileSet");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasAddImageFileSet() { return Get_XPLMTextureAtlasAddImageFileSet() != nullptr; }
inline int XPLMTextureAtlasAddImageFileSet(XPLMTextureAtlasRef inTextureAtlas, const char * inImageFilePath, int inCellsX, int inCellsY) {
    XPLMTextureAtlasAddImageFileSet_f fn = Get_XPLMTextureAtlasAddImageFileSet();
    return (fn != nullptr) ? fn(inTextureAtlas, inImageFilePath, inCellsX, inCellsY) : static_cast<int>(0);
}

typedef int (*XPLMTextureAtlasAddImage_f)(XPLMTextureAtlasRef inTextureAtlas, const unsigned char * inImage, int inWidth, int inHeight);
inline XPLMTextureAtlasAddImage_f Get_XPLMTextureAtlasAddImage() {
    static XPLMTextureAtlasAddImage_f s_fn = Detail::FindSymbol<XPLMTextureAtlasAddImage_f>("XPLMTextureAtlasAddImage");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasAddImage() { return Get_XPLMTextureAtlasAddImage() != nullptr; }
inline int XPLMTextureAtlasAddImage(XPLMTextureAtlasRef inTextureAtlas, const unsigned char * inImage, int inWidth, int inHeight) {
    XPLMTextureAtlasAddImage_f fn = Get_XPLMTextureAtlasAddImage();
    return (fn != nullptr) ? fn(inTextureAtlas, inImage, inWidth, inHeight) : static_cast<int>(0);
}

typedef int (*XPLMTextureAtlasAddImageSet_f)(XPLMTextureAtlasRef inTextureAtlas, const uint8_t inImage[], int inWidth, int inHeight, int inCellsX, int inCellsY);
inline XPLMTextureAtlasAddImageSet_f Get_XPLMTextureAtlasAddImageSet() {
    static XPLMTextureAtlasAddImageSet_f s_fn = Detail::FindSymbol<XPLMTextureAtlasAddImageSet_f>("XPLMTextureAtlasAddImageSet");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasAddImageSet() { return Get_XPLMTextureAtlasAddImageSet() != nullptr; }
inline int XPLMTextureAtlasAddImageSet(XPLMTextureAtlasRef inTextureAtlas, const uint8_t inImage[], int inWidth, int inHeight, int inCellsX, int inCellsY) {
    XPLMTextureAtlasAddImageSet_f fn = Get_XPLMTextureAtlasAddImageSet();
    return (fn != nullptr) ? fn(inTextureAtlas, inImage, inWidth, inHeight, inCellsX, inCellsY) : static_cast<int>(0);
}

typedef void (*XPLMTextureAtlasBake_f)(XPLMTextureAtlasRef inTextureAtlas);
inline XPLMTextureAtlasBake_f Get_XPLMTextureAtlasBake() {
    static XPLMTextureAtlasBake_f s_fn = Detail::FindSymbol<XPLMTextureAtlasBake_f>("XPLMTextureAtlasBake");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasBake() { return Get_XPLMTextureAtlasBake() != nullptr; }
inline void XPLMTextureAtlasBake(XPLMTextureAtlasRef inTextureAtlas) {
    XPLMTextureAtlasBake_f fn = Get_XPLMTextureAtlasBake();
    if (fn != nullptr) fn(inTextureAtlas);
}

typedef int (*XPLMTextureAtlasGetImageWidth_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex);
inline XPLMTextureAtlasGetImageWidth_f Get_XPLMTextureAtlasGetImageWidth() {
    static XPLMTextureAtlasGetImageWidth_f s_fn = Detail::FindSymbol<XPLMTextureAtlasGetImageWidth_f>("XPLMTextureAtlasGetImageWidth");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasGetImageWidth() { return Get_XPLMTextureAtlasGetImageWidth() != nullptr; }
inline int XPLMTextureAtlasGetImageWidth(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex) {
    XPLMTextureAtlasGetImageWidth_f fn = Get_XPLMTextureAtlasGetImageWidth();
    return (fn != nullptr) ? fn(inTextureAtlas, inImageIndex) : static_cast<int>(0);
}

typedef int (*XPLMTextureAtlasGetImageHeight_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex);
inline XPLMTextureAtlasGetImageHeight_f Get_XPLMTextureAtlasGetImageHeight() {
    static XPLMTextureAtlasGetImageHeight_f s_fn = Detail::FindSymbol<XPLMTextureAtlasGetImageHeight_f>("XPLMTextureAtlasGetImageHeight");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasGetImageHeight() { return Get_XPLMTextureAtlasGetImageHeight() != nullptr; }
inline int XPLMTextureAtlasGetImageHeight(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex) {
    XPLMTextureAtlasGetImageHeight_f fn = Get_XPLMTextureAtlasGetImageHeight();
    return (fn != nullptr) ? fn(inTextureAtlas, inImageIndex) : static_cast<int>(0);
}

typedef void (*XPLMTextureAtlasDrawAt_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inX, float inY);
inline XPLMTextureAtlasDrawAt_f Get_XPLMTextureAtlasDrawAt() {
    static XPLMTextureAtlasDrawAt_f s_fn = Detail::FindSymbol<XPLMTextureAtlasDrawAt_f>("XPLMTextureAtlasDrawAt");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasDrawAt() { return Get_XPLMTextureAtlasDrawAt() != nullptr; }
inline void XPLMTextureAtlasDrawAt(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inX, float inY) {
    XPLMTextureAtlasDrawAt_f fn = Get_XPLMTextureAtlasDrawAt();
    if (fn != nullptr) fn(inTextureAtlas, inImageIndex, inTintColor, inX, inY);
}

typedef void (*XPLMTextureAtlasDrawIn_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inLeft, float inTop, float inRight, float inBottom);
inline XPLMTextureAtlasDrawIn_f Get_XPLMTextureAtlasDrawIn() {
    static XPLMTextureAtlasDrawIn_f s_fn = Detail::FindSymbol<XPLMTextureAtlasDrawIn_f>("XPLMTextureAtlasDrawIn");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasDrawIn() { return Get_XPLMTextureAtlasDrawIn() != nullptr; }
inline void XPLMTextureAtlasDrawIn(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inLeft, float inTop, float inRight, float inBottom) {
    XPLMTextureAtlasDrawIn_f fn = Get_XPLMTextureAtlasDrawIn();
    if (fn != nullptr) fn(inTextureAtlas, inImageIndex, inTintColor, inLeft, inTop, inRight, inBottom);
}

typedef void (*XPLMTextureAtlasDrawStretched_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inLeft, float inTop, float inRight, float inBottom);
inline XPLMTextureAtlasDrawStretched_f Get_XPLMTextureAtlasDrawStretched() {
    static XPLMTextureAtlasDrawStretched_f s_fn = Detail::FindSymbol<XPLMTextureAtlasDrawStretched_f>("XPLMTextureAtlasDrawStretched");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasDrawStretched() { return Get_XPLMTextureAtlasDrawStretched() != nullptr; }
inline void XPLMTextureAtlasDrawStretched(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inLeft, float inTop, float inRight, float inBottom) {
    XPLMTextureAtlasDrawStretched_f fn = Get_XPLMTextureAtlasDrawStretched();
    if (fn != nullptr) fn(inTextureAtlas, inImageIndex, inTintColor, inLeft, inTop, inRight, inBottom);
}

typedef void (*XPLMTextureAtlasDrawScaled_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inXPanel, float inYPanel, float inXAtlas, float inYAtlas, float inXScale, float inYScale, float inRotateCW);
inline XPLMTextureAtlasDrawScaled_f Get_XPLMTextureAtlasDrawScaled() {
    static XPLMTextureAtlasDrawScaled_f s_fn = Detail::FindSymbol<XPLMTextureAtlasDrawScaled_f>("XPLMTextureAtlasDrawScaled");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasDrawScaled() { return Get_XPLMTextureAtlasDrawScaled() != nullptr; }
inline void XPLMTextureAtlasDrawScaled(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, float inXPanel, float inYPanel, float inXAtlas, float inYAtlas, float inXScale, float inYScale, float inRotateCW) {
    XPLMTextureAtlasDrawScaled_f fn = Get_XPLMTextureAtlasDrawScaled();
    if (fn != nullptr) fn(inTextureAtlas, inImageIndex, inTintColor, inXPanel, inYPanel, inXAtlas, inYAtlas, inXScale, inYScale, inRotateCW);
}

typedef void (*XPLMTextureAtlasDrawMesh_f)(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, const XPLMTextureVertex_t vertices[], int count);
inline XPLMTextureAtlasDrawMesh_f Get_XPLMTextureAtlasDrawMesh() {
    static XPLMTextureAtlasDrawMesh_f s_fn = Detail::FindSymbol<XPLMTextureAtlasDrawMesh_f>("XPLMTextureAtlasDrawMesh");
    return s_fn;
}
inline bool Has_XPLMTextureAtlasDrawMesh() { return Get_XPLMTextureAtlasDrawMesh() != nullptr; }
inline void XPLMTextureAtlasDrawMesh(XPLMTextureAtlasRef inTextureAtlas, int inImageIndex, uint32_t inTintColor, const XPLMTextureVertex_t vertices[], int count) {
    XPLMTextureAtlasDrawMesh_f fn = Get_XPLMTextureAtlasDrawMesh();
    if (fn != nullptr) fn(inTextureAtlas, inImageIndex, inTintColor, vertices, count);
}

typedef void (*XPLMTextureSourceDrawIn_f)(XPLMTextureSource tex, uint32_t tint, int left, int top, int right, int bottom);
inline XPLMTextureSourceDrawIn_f Get_XPLMTextureSourceDrawIn() {
    static XPLMTextureSourceDrawIn_f s_fn = Detail::FindSymbol<XPLMTextureSourceDrawIn_f>("XPLMTextureSourceDrawIn");
    return s_fn;
}
inline bool Has_XPLMTextureSourceDrawIn() { return Get_XPLMTextureSourceDrawIn() != nullptr; }
inline void XPLMTextureSourceDrawIn(XPLMTextureSource tex, uint32_t tint, int left, int top, int right, int bottom) {
    XPLMTextureSourceDrawIn_f fn = Get_XPLMTextureSourceDrawIn();
    if (fn != nullptr) fn(tex, tint, left, top, right, bottom);
}

typedef void (*XPLMTextureSourceDrawMesh_f)(XPLMTextureSource tex, uint32_t tint, const XPLMTextureVertex_t mesh[], int count);
inline XPLMTextureSourceDrawMesh_f Get_XPLMTextureSourceDrawMesh() {
    static XPLMTextureSourceDrawMesh_f s_fn = Detail::FindSymbol<XPLMTextureSourceDrawMesh_f>("XPLMTextureSourceDrawMesh");
    return s_fn;
}
inline bool Has_XPLMTextureSourceDrawMesh() { return Get_XPLMTextureSourceDrawMesh() != nullptr; }
inline void XPLMTextureSourceDrawMesh(XPLMTextureSource tex, uint32_t tint, const XPLMTextureVertex_t mesh[], int count) {
    XPLMTextureSourceDrawMesh_f fn = Get_XPLMTextureSourceDrawMesh();
    if (fn != nullptr) fn(tex, tint, mesh, count);
}

typedef void (*XPLMTransformPush_f)(void);
inline XPLMTransformPush_f Get_XPLMTransformPush() {
    static XPLMTransformPush_f s_fn = Detail::FindSymbol<XPLMTransformPush_f>("XPLMTransformPush");
    return s_fn;
}
inline bool Has_XPLMTransformPush() { return Get_XPLMTransformPush() != nullptr; }
inline void XPLMTransformPush() {
    XPLMTransformPush_f fn = Get_XPLMTransformPush();
    if (fn != nullptr) fn();
}

typedef void (*XPLMTransformPop_f)(void);
inline XPLMTransformPop_f Get_XPLMTransformPop() {
    static XPLMTransformPop_f s_fn = Detail::FindSymbol<XPLMTransformPop_f>("XPLMTransformPop");
    return s_fn;
}
inline bool Has_XPLMTransformPop() { return Get_XPLMTransformPop() != nullptr; }
inline void XPLMTransformPop() {
    XPLMTransformPop_f fn = Get_XPLMTransformPop();
    if (fn != nullptr) fn();
}

typedef void (*XPLMTransformTranslate_f)(float dx, float dy);
inline XPLMTransformTranslate_f Get_XPLMTransformTranslate() {
    static XPLMTransformTranslate_f s_fn = Detail::FindSymbol<XPLMTransformTranslate_f>("XPLMTransformTranslate");
    return s_fn;
}
inline bool Has_XPLMTransformTranslate() { return Get_XPLMTransformTranslate() != nullptr; }
inline void XPLMTransformTranslate(float dx, float dy) {
    XPLMTransformTranslate_f fn = Get_XPLMTransformTranslate();
    if (fn != nullptr) fn(dx, dy);
}

typedef void (*XPLMTransformRotate_f)(float centerX, float centerY, float angle);
inline XPLMTransformRotate_f Get_XPLMTransformRotate() {
    static XPLMTransformRotate_f s_fn = Detail::FindSymbol<XPLMTransformRotate_f>("XPLMTransformRotate");
    return s_fn;
}
inline bool Has_XPLMTransformRotate() { return Get_XPLMTransformRotate() != nullptr; }
inline void XPLMTransformRotate(float centerX, float centerY, float angle) {
    XPLMTransformRotate_f fn = Get_XPLMTransformRotate();
    if (fn != nullptr) fn(centerX, centerY, angle);
}

typedef void (*XPLMTransformScale_f)(float scaleX, float scaleY);
inline XPLMTransformScale_f Get_XPLMTransformScale() {
    static XPLMTransformScale_f s_fn = Detail::FindSymbol<XPLMTransformScale_f>("XPLMTransformScale");
    return s_fn;
}
inline bool Has_XPLMTransformScale() { return Get_XPLMTransformScale() != nullptr; }
inline void XPLMTransformScale(float scaleX, float scaleY) {
    XPLMTransformScale_f fn = Get_XPLMTransformScale();
    if (fn != nullptr) fn(scaleX, scaleY);
}

typedef void (*XPLMScissorPush_f)(void);
inline XPLMScissorPush_f Get_XPLMScissorPush() {
    static XPLMScissorPush_f s_fn = Detail::FindSymbol<XPLMScissorPush_f>("XPLMScissorPush");
    return s_fn;
}
inline bool Has_XPLMScissorPush() { return Get_XPLMScissorPush() != nullptr; }
inline void XPLMScissorPush() {
    XPLMScissorPush_f fn = Get_XPLMScissorPush();
    if (fn != nullptr) fn();
}

typedef void (*XPLMScissorPop_f)(void);
inline XPLMScissorPop_f Get_XPLMScissorPop() {
    static XPLMScissorPop_f s_fn = Detail::FindSymbol<XPLMScissorPop_f>("XPLMScissorPop");
    return s_fn;
}
inline bool Has_XPLMScissorPop() { return Get_XPLMScissorPop() != nullptr; }
inline void XPLMScissorPop() {
    XPLMScissorPop_f fn = Get_XPLMScissorPop();
    if (fn != nullptr) fn();
}

typedef void (*XPLMScissorSet_f)(int left, int top, int right, int bottom);
inline XPLMScissorSet_f Get_XPLMScissorSet() {
    static XPLMScissorSet_f s_fn = Detail::FindSymbol<XPLMScissorSet_f>("XPLMScissorSet");
    return s_fn;
}
inline bool Has_XPLMScissorSet() { return Get_XPLMScissorSet() != nullptr; }
inline void XPLMScissorSet(int left, int top, int right, int bottom) {
    XPLMScissorSet_f fn = Get_XPLMScissorSet();
    if (fn != nullptr) fn(left, top, right, bottom);
}

typedef void (*XPLMScissorIntersect_f)(int left, int top, int right, int bottom);
inline XPLMScissorIntersect_f Get_XPLMScissorIntersect() {
    static XPLMScissorIntersect_f s_fn = Detail::FindSymbol<XPLMScissorIntersect_f>("XPLMScissorIntersect");
    return s_fn;
}
inline bool Has_XPLMScissorIntersect() { return Get_XPLMScissorIntersect() != nullptr; }
inline void XPLMScissorIntersect(int left, int top, int right, int bottom) {
    XPLMScissorIntersect_f fn = Get_XPLMScissorIntersect();
    if (fn != nullptr) fn(left, top, right, bottom);
}

typedef void (*XPLMBeginSetupStencilMask_f)(unsigned int bits, unsigned int mask);
inline XPLMBeginSetupStencilMask_f Get_XPLMBeginSetupStencilMask() {
    static XPLMBeginSetupStencilMask_f s_fn = Detail::FindSymbol<XPLMBeginSetupStencilMask_f>("XPLMBeginSetupStencilMask");
    return s_fn;
}
inline bool Has_XPLMBeginSetupStencilMask() { return Get_XPLMBeginSetupStencilMask() != nullptr; }
inline void XPLMBeginSetupStencilMask(unsigned int bits, unsigned int mask) {
    XPLMBeginSetupStencilMask_f fn = Get_XPLMBeginSetupStencilMask();
    if (fn != nullptr) fn(bits, mask);
}

typedef void (*XPLMEndSetupStencilMask_f)(void);
inline XPLMEndSetupStencilMask_f Get_XPLMEndSetupStencilMask() {
    static XPLMEndSetupStencilMask_f s_fn = Detail::FindSymbol<XPLMEndSetupStencilMask_f>("XPLMEndSetupStencilMask");
    return s_fn;
}
inline bool Has_XPLMEndSetupStencilMask() { return Get_XPLMEndSetupStencilMask() != nullptr; }
inline void XPLMEndSetupStencilMask() {
    XPLMEndSetupStencilMask_f fn = Get_XPLMEndSetupStencilMask();
    if (fn != nullptr) fn();
}

typedef void (*XPLMUseStencilMask_f)(unsigned int bits, unsigned int mask);
inline XPLMUseStencilMask_f Get_XPLMUseStencilMask() {
    static XPLMUseStencilMask_f s_fn = Detail::FindSymbol<XPLMUseStencilMask_f>("XPLMUseStencilMask");
    return s_fn;
}
inline bool Has_XPLMUseStencilMask() { return Get_XPLMUseStencilMask() != nullptr; }
inline void XPLMUseStencilMask(unsigned int bits, unsigned int mask) {
    XPLMUseStencilMask_f fn = Get_XPLMUseStencilMask();
    if (fn != nullptr) fn(bits, mask);
}

typedef void (*XPLMClearStencilMask_f)(void);
inline XPLMClearStencilMask_f Get_XPLMClearStencilMask() {
    static XPLMClearStencilMask_f s_fn = Detail::FindSymbol<XPLMClearStencilMask_f>("XPLMClearStencilMask");
    return s_fn;
}
inline bool Has_XPLMClearStencilMask() { return Get_XPLMClearStencilMask() != nullptr; }
inline void XPLMClearStencilMask() {
    XPLMClearStencilMask_f fn = Get_XPLMClearStencilMask();
    if (fn != nullptr) fn();
}

typedef int (*XPLMAccumulateTouchZone_f)(XPLMTouchZoneSpec_t * inSpec);
inline XPLMAccumulateTouchZone_f Get_XPLMAccumulateTouchZone() {
    static XPLMAccumulateTouchZone_f s_fn = Detail::FindSymbol<XPLMAccumulateTouchZone_f>("XPLMAccumulateTouchZone");
    return s_fn;
}
inline bool Has_XPLMAccumulateTouchZone() { return Get_XPLMAccumulateTouchZone() != nullptr; }
inline int XPLMAccumulateTouchZone(XPLMTouchZoneSpec_t * inSpec) {
    XPLMAccumulateTouchZone_f fn = Get_XPLMAccumulateTouchZone();
    return (fn != nullptr) ? fn(inSpec) : static_cast<int>(0);
}

typedef void (*XPLMAvionicsSetTouchEventHandler_f)(XPLMAvionicsID avionic, XPLMTouchEvent_f handler, void* ref);
inline XPLMAvionicsSetTouchEventHandler_f Get_XPLMAvionicsSetTouchEventHandler() {
    static XPLMAvionicsSetTouchEventHandler_f s_fn = Detail::FindSymbol<XPLMAvionicsSetTouchEventHandler_f>("XPLMAvionicsSetTouchEventHandler");
    return s_fn;
}
inline bool Has_XPLMAvionicsSetTouchEventHandler() { return Get_XPLMAvionicsSetTouchEventHandler() != nullptr; }
inline void XPLMAvionicsSetTouchEventHandler(XPLMAvionicsID avionic, XPLMTouchEvent_f handler, void* ref) {
    XPLMAvionicsSetTouchEventHandler_f fn = Get_XPLMAvionicsSetTouchEventHandler();
    if (fn != nullptr) fn(avionic, handler, ref);
}

typedef void (*XPLMWindowSetTouchEventHandler_f)(XPLMWindowID window, XPLMTouchEvent_f handler, void* ref);
inline XPLMWindowSetTouchEventHandler_f Get_XPLMWindowSetTouchEventHandler() {
    static XPLMWindowSetTouchEventHandler_f s_fn = Detail::FindSymbol<XPLMWindowSetTouchEventHandler_f>("XPLMWindowSetTouchEventHandler");
    return s_fn;
}
inline bool Has_XPLMWindowSetTouchEventHandler() { return Get_XPLMWindowSetTouchEventHandler() != nullptr; }
inline void XPLMWindowSetTouchEventHandler(XPLMWindowID window, XPLMTouchEvent_f handler, void* ref) {
    XPLMWindowSetTouchEventHandler_f fn = Get_XPLMWindowSetTouchEventHandler();
    if (fn != nullptr) fn(window, handler, ref);
}

typedef void (*XPLMBeginRetainedDrawing_f)(void);
inline XPLMBeginRetainedDrawing_f Get_XPLMBeginRetainedDrawing() {
    static XPLMBeginRetainedDrawing_f s_fn = Detail::FindSymbol<XPLMBeginRetainedDrawing_f>("XPLMBeginRetainedDrawing");
    return s_fn;
}
inline bool Has_XPLMBeginRetainedDrawing() { return Get_XPLMBeginRetainedDrawing() != nullptr; }
inline void XPLMBeginRetainedDrawing() {
    XPLMBeginRetainedDrawing_f fn = Get_XPLMBeginRetainedDrawing();
    if (fn != nullptr) fn();
}

typedef XPLMRetainedDrawing_t (*XPLMEndRetainedDrawing_f)(void);
inline XPLMEndRetainedDrawing_f Get_XPLMEndRetainedDrawing() {
    static XPLMEndRetainedDrawing_f s_fn = Detail::FindSymbol<XPLMEndRetainedDrawing_f>("XPLMEndRetainedDrawing");
    return s_fn;
}
inline bool Has_XPLMEndRetainedDrawing() { return Get_XPLMEndRetainedDrawing() != nullptr; }
inline XPLMRetainedDrawing_t XPLMEndRetainedDrawing() {
    XPLMEndRetainedDrawing_f fn = Get_XPLMEndRetainedDrawing();
    return (fn != nullptr) ? fn() : nullptr;
}

typedef void (*XPLMDrawRetained_f)(XPLMRetainedDrawing_t drawing);
inline XPLMDrawRetained_f Get_XPLMDrawRetained() {
    static XPLMDrawRetained_f s_fn = Detail::FindSymbol<XPLMDrawRetained_f>("XPLMDrawRetained");
    return s_fn;
}
inline bool Has_XPLMDrawRetained() { return Get_XPLMDrawRetained() != nullptr; }
inline void XPLMDrawRetained(XPLMRetainedDrawing_t drawing) {
    XPLMDrawRetained_f fn = Get_XPLMDrawRetained();
    if (fn != nullptr) fn(drawing);
}

typedef void (*XPLMDestroyRetainedDrawing_f)(XPLMRetainedDrawing_t drawing);
inline XPLMDestroyRetainedDrawing_f Get_XPLMDestroyRetainedDrawing() {
    static XPLMDestroyRetainedDrawing_f s_fn = Detail::FindSymbol<XPLMDestroyRetainedDrawing_f>("XPLMDestroyRetainedDrawing");
    return s_fn;
}
inline bool Has_XPLMDestroyRetainedDrawing() { return Get_XPLMDestroyRetainedDrawing() != nullptr; }
inline void XPLMDestroyRetainedDrawing(XPLMRetainedDrawing_t drawing) {
    XPLMDestroyRetainedDrawing_f fn = Get_XPLMDestroyRetainedDrawing();
    if (fn != nullptr) fn(drawing);
}

typedef XPLMSVTDisplayRef (*XPLMCreateSVTDisplay_f)(XPLMCreateSVT_t * params);
inline XPLMCreateSVTDisplay_f Get_XPLMCreateSVTDisplay() {
    static XPLMCreateSVTDisplay_f s_fn = Detail::FindSymbol<XPLMCreateSVTDisplay_f>("XPLMCreateSVTDisplay");
    return s_fn;
}
inline bool Has_XPLMCreateSVTDisplay() { return Get_XPLMCreateSVTDisplay() != nullptr; }
inline XPLMSVTDisplayRef XPLMCreateSVTDisplay(XPLMCreateSVT_t * params) {
    XPLMCreateSVTDisplay_f fn = Get_XPLMCreateSVTDisplay();
    return (fn != nullptr) ? fn(params) : nullptr;
}

typedef void (*XPLMDestroySVTDisplay_f)(XPLMSVTDisplayRef svt);
inline XPLMDestroySVTDisplay_f Get_XPLMDestroySVTDisplay() {
    static XPLMDestroySVTDisplay_f s_fn = Detail::FindSymbol<XPLMDestroySVTDisplay_f>("XPLMDestroySVTDisplay");
    return s_fn;
}
inline bool Has_XPLMDestroySVTDisplay() { return Get_XPLMDestroySVTDisplay() != nullptr; }
inline void XPLMDestroySVTDisplay(XPLMSVTDisplayRef svt) {
    XPLMDestroySVTDisplay_f fn = Get_XPLMDestroySVTDisplay();
    if (fn != nullptr) fn(svt);
}

typedef void (*XPLMSVTDisplayDrawIn_f)(XPLMSVTDisplayRef svt, XPLMSVTFeatures features, int left, int top, int right, int bottom, XPLMSVTCustomData_t* dataOverrides);
inline XPLMSVTDisplayDrawIn_f Get_XPLMSVTDisplayDrawIn() {
    static XPLMSVTDisplayDrawIn_f s_fn = Detail::FindSymbol<XPLMSVTDisplayDrawIn_f>("XPLMSVTDisplayDrawIn");
    return s_fn;
}
inline bool Has_XPLMSVTDisplayDrawIn() { return Get_XPLMSVTDisplayDrawIn() != nullptr; }
inline void XPLMSVTDisplayDrawIn(XPLMSVTDisplayRef svt, XPLMSVTFeatures features, int left, int top, int right, int bottom, XPLMSVTCustomData_t* dataOverrides) {
    XPLMSVTDisplayDrawIn_f fn = Get_XPLMSVTDisplayDrawIn();
    if (fn != nullptr) fn(svt, features, left, top, right, bottom, dataOverrides);
}

typedef XPLMMapDisplayRef (*XPLMCreateMapDisplay_f)(XPLMCreateMap_t * params);
inline XPLMCreateMapDisplay_f Get_XPLMCreateMapDisplay() {
    static XPLMCreateMapDisplay_f s_fn = Detail::FindSymbol<XPLMCreateMapDisplay_f>("XPLMCreateMapDisplay");
    return s_fn;
}
inline bool Has_XPLMCreateMapDisplay() { return Get_XPLMCreateMapDisplay() != nullptr; }
inline XPLMMapDisplayRef XPLMCreateMapDisplay(XPLMCreateMap_t * params) {
    XPLMCreateMapDisplay_f fn = Get_XPLMCreateMapDisplay();
    return (fn != nullptr) ? fn(params) : nullptr;
}

typedef void (*XPLMDestroyMapDisplay_f)(XPLMMapDisplayRef map);
inline XPLMDestroyMapDisplay_f Get_XPLMDestroyMapDisplay() {
    static XPLMDestroyMapDisplay_f s_fn = Detail::FindSymbol<XPLMDestroyMapDisplay_f>("XPLMDestroyMapDisplay");
    return s_fn;
}
inline bool Has_XPLMDestroyMapDisplay() { return Get_XPLMDestroyMapDisplay() != nullptr; }
inline void XPLMDestroyMapDisplay(XPLMMapDisplayRef map) {
    XPLMDestroyMapDisplay_f fn = Get_XPLMDestroyMapDisplay();
    if (fn != nullptr) fn(map);
}

typedef void (*XPLMMapDisplayDrawIn_f)(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides);
inline XPLMMapDisplayDrawIn_f Get_XPLMMapDisplayDrawIn() {
    static XPLMMapDisplayDrawIn_f s_fn = Detail::FindSymbol<XPLMMapDisplayDrawIn_f>("XPLMMapDisplayDrawIn");
    return s_fn;
}
inline bool Has_XPLMMapDisplayDrawIn() { return Get_XPLMMapDisplayDrawIn() != nullptr; }
inline void XPLMMapDisplayDrawIn(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides) {
    XPLMMapDisplayDrawIn_f fn = Get_XPLMMapDisplayDrawIn();
    if (fn != nullptr) fn(map, info, dataOverrides);
}

typedef int (*XPLMMapDisplayProject_f)(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, double latitude, double longitude, float * outX, float * outY);
inline XPLMMapDisplayProject_f Get_XPLMMapDisplayProject() {
    static XPLMMapDisplayProject_f s_fn = Detail::FindSymbol<XPLMMapDisplayProject_f>("XPLMMapDisplayProject");
    return s_fn;
}
inline bool Has_XPLMMapDisplayProject() { return Get_XPLMMapDisplayProject() != nullptr; }
inline int XPLMMapDisplayProject(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, double latitude, double longitude, float * outX, float * outY) {
    XPLMMapDisplayProject_f fn = Get_XPLMMapDisplayProject();
    return (fn != nullptr) ? fn(map, info, dataOverrides, latitude, longitude, outX, outY) : static_cast<int>(0);
}

typedef int (*XPLMMapDisplayUnproject_f)(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y, double * outLatitude, double * outLongitude);
inline XPLMMapDisplayUnproject_f Get_XPLMMapDisplayUnproject() {
    static XPLMMapDisplayUnproject_f s_fn = Detail::FindSymbol<XPLMMapDisplayUnproject_f>("XPLMMapDisplayUnproject");
    return s_fn;
}
inline bool Has_XPLMMapDisplayUnproject() { return Get_XPLMMapDisplayUnproject() != nullptr; }
inline int XPLMMapDisplayUnproject(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y, double * outLatitude, double * outLongitude) {
    XPLMMapDisplayUnproject_f fn = Get_XPLMMapDisplayUnproject();
    return (fn != nullptr) ? fn(map, info, dataOverrides, x, y, outLatitude, outLongitude) : static_cast<int>(0);
}

typedef float (*XPLMMapDisplayScaleMeter_f)(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y);
inline XPLMMapDisplayScaleMeter_f Get_XPLMMapDisplayScaleMeter() {
    static XPLMMapDisplayScaleMeter_f s_fn = Detail::FindSymbol<XPLMMapDisplayScaleMeter_f>("XPLMMapDisplayScaleMeter");
    return s_fn;
}
inline bool Has_XPLMMapDisplayScaleMeter() { return Get_XPLMMapDisplayScaleMeter() != nullptr; }
inline float XPLMMapDisplayScaleMeter(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y) {
    XPLMMapDisplayScaleMeter_f fn = Get_XPLMMapDisplayScaleMeter();
    return (fn != nullptr) ? fn(map, info, dataOverrides, x, y) : 0.0f;
}

typedef float (*XPLMMapDisplayGetNorthHeading_f)(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y);
inline XPLMMapDisplayGetNorthHeading_f Get_XPLMMapDisplayGetNorthHeading() {
    static XPLMMapDisplayGetNorthHeading_f s_fn = Detail::FindSymbol<XPLMMapDisplayGetNorthHeading_f>("XPLMMapDisplayGetNorthHeading");
    return s_fn;
}
inline bool Has_XPLMMapDisplayGetNorthHeading() { return Get_XPLMMapDisplayGetNorthHeading() != nullptr; }
inline float XPLMMapDisplayGetNorthHeading(XPLMMapDisplayRef map, XPLMMapDrawInfo_t * info, XPLMMapCustomData_t * dataOverrides, float x, float y) {
    XPLMMapDisplayGetNorthHeading_f fn = Get_XPLMMapDisplayGetNorthHeading();
    return (fn != nullptr) ? fn(map, info, dataOverrides, x, y) : 0.0f;
}

typedef int (*XPLMMapDisplayGetTerrainAltitudes_f)(XPLMMapDisplayRef map, float* outMin, float* outMax);
inline XPLMMapDisplayGetTerrainAltitudes_f Get_XPLMMapDisplayGetTerrainAltitudes() {
    static XPLMMapDisplayGetTerrainAltitudes_f s_fn = Detail::FindSymbol<XPLMMapDisplayGetTerrainAltitudes_f>("XPLMMapDisplayGetTerrainAltitudes");
    return s_fn;
}
inline bool Has_XPLMMapDisplayGetTerrainAltitudes() { return Get_XPLMMapDisplayGetTerrainAltitudes() != nullptr; }
inline int XPLMMapDisplayGetTerrainAltitudes(XPLMMapDisplayRef map, float* outMin, float* outMax) {
    XPLMMapDisplayGetTerrainAltitudes_f fn = Get_XPLMMapDisplayGetTerrainAltitudes();
    return (fn != nullptr) ? fn(map, outMin, outMax) : static_cast<int>(0);
}

typedef void * (*XPLMCreateTexture_f)(const unsigned char * rgba_image, int width, int height);
inline XPLMCreateTexture_f Get_XPLMCreateTexture() {
    static XPLMCreateTexture_f s_fn = Detail::FindSymbol<XPLMCreateTexture_f>("XPLMCreateTexture");
    return s_fn;
}
inline bool Has_XPLMCreateTexture() { return Get_XPLMCreateTexture() != nullptr; }
inline void * XPLMCreateTexture(const unsigned char * rgba_image, int width, int height) {
    XPLMCreateTexture_f fn = Get_XPLMCreateTexture();
    return (fn != nullptr) ? fn(rgba_image, width, height) : nullptr;
}

typedef void (*XPLMDestroyTexture_f)(void * tex_ref);
inline XPLMDestroyTexture_f Get_XPLMDestroyTexture() {
    static XPLMDestroyTexture_f s_fn = Detail::FindSymbol<XPLMDestroyTexture_f>("XPLMDestroyTexture");
    return s_fn;
}
inline bool Has_XPLMDestroyTexture() { return Get_XPLMDestroyTexture() != nullptr; }
inline void XPLMDestroyTexture(void * tex_ref) {
    XPLMDestroyTexture_f fn = Get_XPLMDestroyTexture();
    if (fn != nullptr) fn(tex_ref);
}

typedef void (*XPLMDrawCalls_f)(const XPLMMesh_t * inMesh, int inCount, const XPLMDrawCall_t inDrawCalls[]);
inline XPLMDrawCalls_f Get_XPLMDrawCalls() {
    static XPLMDrawCalls_f s_fn = Detail::FindSymbol<XPLMDrawCalls_f>("XPLMDrawCalls");
    return s_fn;
}
inline bool Has_XPLMDrawCalls() { return Get_XPLMDrawCalls() != nullptr; }
inline void XPLMDrawCalls(const XPLMMesh_t * inMesh, int inCount, const XPLMDrawCall_t inDrawCalls[]) {
    XPLMDrawCalls_f fn = Get_XPLMDrawCalls();
    if (fn != nullptr) fn(inMesh, inCount, inDrawCalls);
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_PANEL_GRAPHICS_H
