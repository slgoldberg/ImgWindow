/*
 * DynaXPLM -- XPLMWeather.h Dynamic APIs (XPLM 400 / 420 / 440)
 *
 * Covers all 8 XPLMWeather APIs plus explicit ABI-versioned structs for
 * XPLMWeatherInfo_t (which grew in XPLM 420 and again in XPLM 440):
 *   - XPLMWeatherInfo_t_400 (XP 12.0+)
 *   - XPLMWeatherInfo_t_420 (XP 12.1.4+)
 *   - XPLMWeatherInfo_t_440 (XP 12.4.4+)
 *   - WeatherInfoStructSize() / InitWeatherInfo() helpers so a single stack
 *     XPLMWeatherInfo_t_440 struct works safely across XP 12.0, 12.1.4+, & 12.4.4+!
 *
 * Does NOT require #include "XPLMWeather.h" (works even on SDK 3.x headers).
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_WEATHER_H
#define DYNA_XPLM_WEATHER_H

#include "dyna_XPLMCore.h"

// Macro-safe constants (define official Laminar macros if not already defined).
#ifndef XPLM_NUM_WIND_LAYERS
#define XPLM_NUM_WIND_LAYERS 13
#endif
#ifndef XPLM_NUM_CLOUD_LAYERS
#define XPLM_NUM_CLOUD_LAYERS 3
#endif
#ifndef XPLM_NUM_TEMPERATURE_LAYERS
#define XPLM_NUM_TEMPERATURE_LAYERS 13
#endif
#ifndef XPLM_WIND_UNDEFINED_LAYER
#define XPLM_WIND_UNDEFINED_LAYER -1
#endif
#ifndef XPLM_TEMP_UNDEFINED_LAYER
#define XPLM_TEMP_UNDEFINED_LAYER -274
#endif
#ifndef XPLM_DEFAULT_WXR_RADIUS_NM
#define XPLM_DEFAULT_WXR_RADIUS_NM 30
#endif
#ifndef XPLM_DEFAULT_WXR_LIMIT_MSL_FT
#define XPLM_DEFAULT_WXR_LIMIT_MSL_FT 10000
#endif

namespace DynaXPLM {

static constexpr int kNumWindLayers        = 13;
static constexpr int kNumCloudLayers       = 3;
static constexpr int kNumTemperatureLayers = 13;
static constexpr int kWindUndefinedLayer   = -1;
static constexpr int kTempUndefinedLayer   = -274;
static constexpr int kDefaultWxrRadiusNm   = 30;
static constexpr int kDefaultWxrLimitMslFt = 10000;

struct XPLMWeatherInfoWinds_t {
    float alt_msl;
    float speed;
    float direction;
    float gust_speed;
    float shear;
    float turbulence;
};

struct XPLMWeatherInfoClouds_t {
    float cloud_type;
    float coverage;
    float alt_top;
    float alt_base;
};

// XPLM 400 weather struct layout (XP 12.0 - 12.1.3)
struct XPLMWeatherInfo_t_400 {
    int                     structSize;
    float                   temperature_alt;
    float                   dewpoint_alt;
    float                   pressure_alt;
    float                   precip_rate_alt;
    float                   wind_dir_alt;
    float                   wind_spd_alt;
    float                   turbulence_alt;
    float                   wave_height;
    float                   wave_length;
    int                     wave_dir;
    float                   wave_speed;
    float                   visibility;
    float                   precip_rate;
    float                   thermal_climb;
    float                   pressure_sl;
    XPLMWeatherInfoWinds_t  wind_layers[kNumWindLayers];
    XPLMWeatherInfoClouds_t cloud_layers[kNumCloudLayers];
};

// XPLM 420 weather struct layout (XP 12.1.4 - 12.4.3)
struct XPLMWeatherInfo_t_420 {
    int                     structSize;
    float                   temperature_alt;
    float                   dewpoint_alt;
    float                   pressure_alt;
    float                   precip_rate_alt;
    float                   wind_dir_alt;
    float                   wind_spd_alt;
    float                   turbulence_alt;
    float                   wave_height;
    float                   wave_length;
    int                     wave_dir;
    float                   wave_speed;
    float                   visibility;
    float                   precip_rate;
    float                   thermal_climb;
    float                   pressure_sl;
    XPLMWeatherInfoWinds_t  wind_layers[kNumWindLayers];
    XPLMWeatherInfoClouds_t cloud_layers[kNumCloudLayers];
    // Added in XPLM 420:
    float                   temp_layers[kNumTemperatureLayers];
    float                   dewp_layers[kNumTemperatureLayers];
    float                   troposphere_alt;
    float                   troposphere_temp;
    float                   age;
    float                   radius_nm;
    float                   max_altitude_msl_ft;
};

// XPLM 440 weather struct layout (XP 12.4.4+)
struct XPLMWeatherInfo_t_440 {
    int                     structSize;
    float                   temperature_alt;
    float                   dewpoint_alt;
    float                   pressure_alt;
    float                   precip_rate_alt;
    float                   wind_dir_alt;
    float                   wind_spd_alt;
    float                   turbulence_alt;
    float                   wave_height;
    float                   wave_length;
    int                     wave_dir;
    float                   wave_speed;
    float                   visibility;
    float                   precip_rate;
    float                   thermal_climb;
    float                   pressure_sl;
    XPLMWeatherInfoWinds_t  wind_layers[kNumWindLayers];
    XPLMWeatherInfoClouds_t cloud_layers[kNumCloudLayers];
    // Added in XPLM 420:
    float                   temp_layers[kNumTemperatureLayers];
    float                   dewp_layers[kNumTemperatureLayers];
    float                   troposphere_alt;
    float                   troposphere_temp;
    float                   age;
    float                   radius_nm;
    float                   max_altitude_msl_ft;
    // Added in XPLM 440:
    float                   snow_coverage_pct;
};

// Returns the exact XPLMWeatherInfo_t structSize supported by the running X-Plane host.
inline int WeatherInfoStructSize() {
    const int ver = XPLMVersion();
    if (ver >= 440) {
        return static_cast<int>(sizeof(XPLMWeatherInfo_t_440));
    }
    if (ver >= 420) {
        return static_cast<int>(sizeof(XPLMWeatherInfo_t_420));
    }
    return static_cast<int>(sizeof(XPLMWeatherInfo_t_400));
}

// Zero-initializes a weather struct and sets structSize to the highest size
// accepted by both the struct type and the running X-Plane host.
inline void InitWeatherInfo(XPLMWeatherInfo_t_400* info) {
    if (info == nullptr) return;
    std::memset(info, 0, sizeof(*info));
    info->structSize = static_cast<int>(sizeof(XPLMWeatherInfo_t_400));
}

inline void InitWeatherInfo(XPLMWeatherInfo_t_420* info) {
    if (info == nullptr) return;
    std::memset(info, 0, sizeof(*info));
    info->structSize = (XPLMVersion() >= 420)
        ? static_cast<int>(sizeof(XPLMWeatherInfo_t_420))
        : static_cast<int>(sizeof(XPLMWeatherInfo_t_400));
}

inline void InitWeatherInfo(XPLMWeatherInfo_t_440* info) {
    if (info == nullptr) return;
    std::memset(info, 0, sizeof(*info));
    info->structSize = WeatherInfoStructSize();
}

// ---------------------------------------------------------------------------
// XPLMGetMETARForAirport (XPLM 400)
// ---------------------------------------------------------------------------
typedef void (*XPLMGetMETARForAirport_f)(const char* airport_id, void* outMETAR);

inline XPLMGetMETARForAirport_f Get_XPLMGetMETARForAirport() {
    static XPLMGetMETARForAirport_f s_fn =
        Detail::FindSymbol<XPLMGetMETARForAirport_f>("XPLMGetMETARForAirport");
    return s_fn;
}
inline bool Has_XPLMGetMETARForAirport() { return Get_XPLMGetMETARForAirport() != nullptr; }

inline void XPLMGetMETARForAirport(const char* airport_id, XPLMFixedString150_t* outMETAR) {
    XPLMGetMETARForAirport_f fn = Get_XPLMGetMETARForAirport();
    if (fn != nullptr) {
        fn(airport_id, outMETAR);
    }
}
#if defined(XPLM400)
inline void XPLMGetMETARForAirport(const char* airport_id, ::XPLMFixedString150_t* outMETAR) {
    XPLMGetMETARForAirport_f fn = Get_XPLMGetMETARForAirport();
    if (fn != nullptr) {
        fn(airport_id, outMETAR);
    }
}
#endif

// ---------------------------------------------------------------------------
// XPLMGetWeatherAtLocation (XPLM 400; structSize selects 400 / 420 / 440)
// ---------------------------------------------------------------------------
typedef int (*XPLMGetWeatherAtLocation_f)(double latitude, double longitude,
                                          double altitude_m, void* out_info);

inline XPLMGetWeatherAtLocation_f Get_XPLMGetWeatherAtLocation() {
    static XPLMGetWeatherAtLocation_f s_fn =
        Detail::FindSymbol<XPLMGetWeatherAtLocation_f>("XPLMGetWeatherAtLocation");
    return s_fn;
}
inline bool Has_XPLMGetWeatherAtLocation() { return Get_XPLMGetWeatherAtLocation() != nullptr; }

inline int XPLMGetWeatherAtLocation(double latitude, double longitude,
                                    double altitude_m, XPLMWeatherInfo_t_400* out_info) {
    XPLMGetWeatherAtLocation_f fn = Get_XPLMGetWeatherAtLocation();
    return (fn != nullptr) ? fn(latitude, longitude, altitude_m, out_info) : 0;
}
inline int XPLMGetWeatherAtLocation(double latitude, double longitude,
                                    double altitude_m, XPLMWeatherInfo_t_420* out_info) {
    XPLMGetWeatherAtLocation_f fn = Get_XPLMGetWeatherAtLocation();
    return (fn != nullptr) ? fn(latitude, longitude, altitude_m, out_info) : 0;
}
inline int XPLMGetWeatherAtLocation(double latitude, double longitude,
                                    double altitude_m, XPLMWeatherInfo_t_440* out_info) {
    XPLMGetWeatherAtLocation_f fn = Get_XPLMGetWeatherAtLocation();
    return (fn != nullptr) ? fn(latitude, longitude, altitude_m, out_info) : 0;
}
#if defined(_XPLMWeather_h_) && defined(XPLM400)
inline int XPLMGetWeatherAtLocation(double latitude, double longitude,
                                    double altitude_m, ::XPLMWeatherInfo_t* out_info) {
    XPLMGetWeatherAtLocation_f fn = Get_XPLMGetWeatherAtLocation();
    return (fn != nullptr) ? fn(latitude, longitude, altitude_m, out_info) : 0;
}
#endif

// ---------------------------------------------------------------------------
// XPLMBeginWeatherUpdate / XPLMEndWeatherUpdate (XPLM 420)
// ---------------------------------------------------------------------------
typedef void (*XPLMBeginWeatherUpdate_f)(void);
typedef void (*XPLMEndWeatherUpdate_f)(int isIncremental, int updateImmediately);

inline XPLMBeginWeatherUpdate_f Get_XPLMBeginWeatherUpdate() {
    static XPLMBeginWeatherUpdate_f s_fn =
        Detail::FindSymbol<XPLMBeginWeatherUpdate_f>("XPLMBeginWeatherUpdate");
    return s_fn;
}
inline bool Has_XPLMBeginWeatherUpdate() { return Get_XPLMBeginWeatherUpdate() != nullptr; }
inline void XPLMBeginWeatherUpdate() {
    XPLMBeginWeatherUpdate_f fn = Get_XPLMBeginWeatherUpdate();
    if (fn != nullptr) fn();
}

inline XPLMEndWeatherUpdate_f Get_XPLMEndWeatherUpdate() {
    static XPLMEndWeatherUpdate_f s_fn =
        Detail::FindSymbol<XPLMEndWeatherUpdate_f>("XPLMEndWeatherUpdate");
    return s_fn;
}
inline bool Has_XPLMEndWeatherUpdate() { return Get_XPLMEndWeatherUpdate() != nullptr; }
inline void XPLMEndWeatherUpdate(int isIncremental, int updateImmediately) {
    XPLMEndWeatherUpdate_f fn = Get_XPLMEndWeatherUpdate();
    if (fn != nullptr) fn(isIncremental, updateImmediately);
}

// ---------------------------------------------------------------------------
// XPLMSetWeatherAtLocation / XPLMEraseWeatherAtLocation (XPLM 420)
// ---------------------------------------------------------------------------
typedef void (*XPLMSetWeatherAtLocation_f)(double latitude, double longitude,
                                           double ground_altitude_msl, void* in_info);
typedef void (*XPLMEraseWeatherAtLocation_f)(double latitude, double longitude);

inline XPLMSetWeatherAtLocation_f Get_XPLMSetWeatherAtLocation() {
    static XPLMSetWeatherAtLocation_f s_fn =
        Detail::FindSymbol<XPLMSetWeatherAtLocation_f>("XPLMSetWeatherAtLocation");
    return s_fn;
}
inline bool Has_XPLMSetWeatherAtLocation() { return Get_XPLMSetWeatherAtLocation() != nullptr; }

inline void XPLMSetWeatherAtLocation(double latitude, double longitude,
                                     double ground_altitude_msl, XPLMWeatherInfo_t_420* in_info) {
    XPLMSetWeatherAtLocation_f fn = Get_XPLMSetWeatherAtLocation();
    if (fn != nullptr) fn(latitude, longitude, ground_altitude_msl, in_info);
}
inline void XPLMSetWeatherAtLocation(double latitude, double longitude,
                                     double ground_altitude_msl, XPLMWeatherInfo_t_440* in_info) {
    XPLMSetWeatherAtLocation_f fn = Get_XPLMSetWeatherAtLocation();
    if (fn != nullptr) fn(latitude, longitude, ground_altitude_msl, in_info);
}
#if defined(_XPLMWeather_h_) && defined(XPLM420)
inline void XPLMSetWeatherAtLocation(double latitude, double longitude,
                                     double ground_altitude_msl, ::XPLMWeatherInfo_t* in_info) {
    XPLMSetWeatherAtLocation_f fn = Get_XPLMSetWeatherAtLocation();
    if (fn != nullptr) fn(latitude, longitude, ground_altitude_msl, in_info);
}
#endif

inline XPLMEraseWeatherAtLocation_f Get_XPLMEraseWeatherAtLocation() {
    static XPLMEraseWeatherAtLocation_f s_fn =
        Detail::FindSymbol<XPLMEraseWeatherAtLocation_f>("XPLMEraseWeatherAtLocation");
    return s_fn;
}
inline bool Has_XPLMEraseWeatherAtLocation() { return Get_XPLMEraseWeatherAtLocation() != nullptr; }
inline void XPLMEraseWeatherAtLocation(double latitude, double longitude) {
    XPLMEraseWeatherAtLocation_f fn = Get_XPLMEraseWeatherAtLocation();
    if (fn != nullptr) fn(latitude, longitude);
}

// ---------------------------------------------------------------------------
// XPLMSetWeatherAtAirport / XPLMEraseWeatherAtAirport (XPLM 420)
// ---------------------------------------------------------------------------
typedef void (*XPLMSetWeatherAtAirport_f)(const char* airport_id, void* in_info);
typedef void (*XPLMEraseWeatherAtAirport_f)(const char* airport_id);

inline XPLMSetWeatherAtAirport_f Get_XPLMSetWeatherAtAirport() {
    static XPLMSetWeatherAtAirport_f s_fn =
        Detail::FindSymbol<XPLMSetWeatherAtAirport_f>("XPLMSetWeatherAtAirport");
    return s_fn;
}
inline bool Has_XPLMSetWeatherAtAirport() { return Get_XPLMSetWeatherAtAirport() != nullptr; }

inline void XPLMSetWeatherAtAirport(const char* airport_id, XPLMWeatherInfo_t_420* in_info) {
    XPLMSetWeatherAtAirport_f fn = Get_XPLMSetWeatherAtAirport();
    if (fn != nullptr) fn(airport_id, in_info);
}
inline void XPLMSetWeatherAtAirport(const char* airport_id, XPLMWeatherInfo_t_440* in_info) {
    XPLMSetWeatherAtAirport_f fn = Get_XPLMSetWeatherAtAirport();
    if (fn != nullptr) fn(airport_id, in_info);
}
#if defined(_XPLMWeather_h_) && defined(XPLM420)
inline void XPLMSetWeatherAtAirport(const char* airport_id, ::XPLMWeatherInfo_t* in_info) {
    XPLMSetWeatherAtAirport_f fn = Get_XPLMSetWeatherAtAirport();
    if (fn != nullptr) fn(airport_id, in_info);
}
#endif

inline XPLMEraseWeatherAtAirport_f Get_XPLMEraseWeatherAtAirport() {
    static XPLMEraseWeatherAtAirport_f s_fn =
        Detail::FindSymbol<XPLMEraseWeatherAtAirport_f>("XPLMEraseWeatherAtAirport");
    return s_fn;
}
inline bool Has_XPLMEraseWeatherAtAirport() { return Get_XPLMEraseWeatherAtAirport() != nullptr; }
inline void XPLMEraseWeatherAtAirport(const char* airport_id) {
    XPLMEraseWeatherAtAirport_f fn = Get_XPLMEraseWeatherAtAirport();
    if (fn != nullptr) fn(airport_id);
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_WEATHER_H
