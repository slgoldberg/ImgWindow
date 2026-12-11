/*
 * DynaXPLM -- Compile-Time ABI Parity & Mock-Runtime Unit Test Suite
 *
 * Build & run examples:
 *   1. Compile-only + nm -u zero-dlopen check (no MOCK_RUNTIME):
 *      clang++ -std=c++17 -DAPL=1 -DIBM=0 -DLIN=0 -I. -I<xpsdk>/CHeaders/XPLM \
 *          -DXPLM200=1 ... -DXPLM440=1 -DTEST_PREINCLUDE_SDK4_HEADERS \
 *          -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Wfloat-equal -Werror \
 *          -c contrib/DynaXPLM/tests/test_dyna_xplm.cpp -o /tmp/dyna_test.o
 *      nm -u /tmp/dyna_test.o | grep -i xplm
 *
 *   2. Executable mock-runtime test for simulated host tier (301 / 400 / 420 / 440):
 *      clang++ -std=c++17 -DAPL=1 -DIBM=0 -DLIN=0 -I. -I<xpsdk>/CHeaders/XPLM \
 *          -DXPLM200=1 -DXPLM210=1 -DXPLM300=1 -DXPLM301=1 -DXPLM400=1 \
 *          -DTEST_MOCK_RUNTIME -DMOCK_XPLM_VER=420 -DMOCK_XP_INTERNAL=121400 \
 *          -Wall -Wextra -Wpedantic -Wshadow -Wsign-conversion -Wfloat-equal -Werror \
 *          contrib/DynaXPLM/tests/test_dyna_xplm.cpp -o /tmp/dyna_test && /tmp/dyna_test
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#if defined(TEST_SIMULATE_WINDOWS_MINMAX)
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#if defined(TEST_USING_STD)
#include <algorithm>
#include <string>
using namespace std;
#endif

#if defined(TEST_PREINCLUDE_SDK4_HEADERS)
#include "XPLMDataAccess.h"
#include "XPLMDisplay.h"
#include "XPLMGraphics.h"
#include "XPLMInstance.h"
#include "XPLMNavigation.h"
#include "XPLMPlanes.h"
#include "XPLMPlugin.h"
#include "XPLMScenery.h"
#include "XPLMSound.h"
#include "XPLMUtilities.h"
#include "XPLMWeather.h"
#if defined(XPLM440)
#include "XPLMPanelGraphics.h"
#endif
#endif

#include "contrib/DynaXPLM/DynaXPLM.h"

#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------
// 1. Compile-Time ABI Parity Proofs Against Official Laminar XPSDK Headers
// ---------------------------------------------------------------------------

#if defined(TEST_PREINCLUDE_SDK4_HEADERS) && defined(XPLM400)
static_assert(sizeof(dyna::XPLMDataRefInfo_t) == sizeof(::XPLMDataRefInfo_t),
              "XPLMDataRefInfo_t size mismatch");
static_assert(sizeof(dyna::XPLMFixedString150_t) == sizeof(::XPLMFixedString150_t),
              "XPLMFixedString150_t size mismatch");
static_assert(sizeof(dyna::XPLMWeatherInfoWinds_t) == sizeof(::XPLMWeatherInfoWinds_t),
              "XPLMWeatherInfoWinds_t size mismatch");
static_assert(sizeof(dyna::XPLMWeatherInfoClouds_t) == sizeof(::XPLMWeatherInfoClouds_t),
              "XPLMWeatherInfoClouds_t size mismatch");
#if !defined(XPLM420)
static_assert(sizeof(dyna::XPLMWeatherInfo_t_400) == sizeof(::XPLMWeatherInfo_t),
              "XPLMWeatherInfo_t_400 size mismatch");
#elif !defined(XPLM440)
static_assert(sizeof(dyna::XPLMWeatherInfo_t_420) == sizeof(::XPLMWeatherInfo_t),
              "XPLMWeatherInfo_t_420 size mismatch");
static_assert(offsetof(dyna::XPLMWeatherInfo_t_420, max_altitude_msl_ft) ==
              offsetof(::XPLMWeatherInfo_t, max_altitude_msl_ft),
              "XPLMWeatherInfo_t_420 tail offset mismatch");
#else
static_assert(sizeof(dyna::XPLMWeatherInfo_t_440) == sizeof(::XPLMWeatherInfo_t),
              "XPLMWeatherInfo_t_440 size mismatch");
static_assert(offsetof(dyna::XPLMWeatherInfo_t_440, snow_coverage_pct) ==
              offsetof(::XPLMWeatherInfo_t, snow_coverage_pct),
              "XPLMWeatherInfo_t_440 tail offset mismatch");
#endif

#if !defined(XPLM410)
static_assert(sizeof(dyna::XPLMCustomizeAvionics_t_400) == sizeof(::XPLMCustomizeAvionics_t),
              "XPLMCustomizeAvionics_t_400 size mismatch");
#elif !defined(XPLM440)
static_assert(sizeof(dyna::XPLMCustomizeAvionics_t_410) == sizeof(::XPLMCustomizeAvionics_t),
              "XPLMCustomizeAvionics_t_410 size mismatch");
static_assert(sizeof(dyna::XPLMCreateAvionics_t_410) == sizeof(::XPLMCreateAvionics_t),
              "XPLMCreateAvionics_t_410 size mismatch");
#else
static_assert(sizeof(dyna::XPLMCustomizeAvionics_t_440) == sizeof(::XPLMCustomizeAvionics_t),
              "XPLMCustomizeAvionics_t_440 size mismatch");
static_assert(sizeof(dyna::XPLMCreateAvionics_t_440) == sizeof(::XPLMCreateAvionics_t),
              "XPLMCreateAvionics_t_440 size mismatch");
#endif
#endif // TEST_PREINCLUDE_SDK4_HEADERS && XPLM400

#if defined(TEST_PREINCLUDE_SDK4_HEADERS) && defined(XPLM301) && !defined(XPLM440)
static_assert(sizeof(dyna::XPLMCreateWindow_t_301) == sizeof(::XPLMCreateWindow_t),
              "XPLMCreateWindow_t_301 size mismatch");
#endif

#if defined(TEST_PREINCLUDE_SDK4_HEADERS) && defined(XPLM420)
static_assert(sizeof(dyna::XPLMDrawInfoDouble_t) == sizeof(::XPLMDrawInfoDouble_t),
              "XPLMDrawInfoDouble_t size mismatch");
#endif

#if defined(TEST_PREINCLUDE_SDK4_HEADERS) && defined(XPLM440)
static_assert(sizeof(dyna::XPLMCreateWindow_t_440) == sizeof(::XPLMCreateWindow_t),
              "XPLMCreateWindow_t_440 size mismatch");
static_assert(offsetof(dyna::XPLMCreateWindow_t_440, contentType) ==
              offsetof(::XPLMCreateWindow_t, contentType),
              "XPLMCreateWindow_t_440 contentType offset mismatch");
static_assert(sizeof(dyna::XPLMInstanceObject_t) == sizeof(::XPLMInstanceObject_t),
              "XPLMInstanceObject_t size mismatch");
static_assert(sizeof(dyna::XPLMCreateInstance_t) == sizeof(::XPLMCreateInstance_t),
              "XPLMCreateInstance_t size mismatch");
static_assert(sizeof(dyna::XPLMVertex_t) == sizeof(::XPLMVertex_t), "XPLMVertex_t mismatch");
static_assert(sizeof(dyna::XPLMVertexColor_t) == sizeof(::XPLMVertexColor_t), "XPLMVertexColor_t mismatch");
static_assert(sizeof(dyna::XPLMFontMetrics_t) == sizeof(::XPLMFontMetrics_t), "XPLMFontMetrics_t mismatch");
static_assert(sizeof(dyna::XPLMTextureVertex_t) == sizeof(::XPLMTextureVertex_t), "XPLMTextureVertex_t mismatch");
static_assert(sizeof(dyna::XPLMTouchZoneSpec_t) == sizeof(::XPLMTouchZoneSpec_t), "XPLMTouchZoneSpec_t mismatch");
static_assert(sizeof(dyna::XPLMCreateSVT_t) == sizeof(::XPLMCreateSVT_t), "XPLMCreateSVT_t mismatch");
static_assert(sizeof(dyna::XPLMSVTCustomData_t) == sizeof(::XPLMSVTCustomData_t), "XPLMSVTCustomData_t mismatch");
static_assert(sizeof(dyna::XPLMMapCustomData_t) == sizeof(::XPLMMapCustomData_t), "XPLMMapCustomData_t mismatch");
static_assert(sizeof(dyna::XPLMCreateMap_t) == sizeof(::XPLMCreateMap_t), "XPLMCreateMap_t mismatch");
static_assert(sizeof(dyna::XPLMMapDrawInfo_t) == sizeof(::XPLMMapDrawInfo_t), "XPLMMapDrawInfo_t mismatch");
static_assert(sizeof(dyna::XPLMDrawCall_t) == sizeof(::XPLMDrawCall_t), "XPLMDrawCall_t mismatch");
static_assert(sizeof(dyna::XPLMMesh_t) == sizeof(::XPLMMesh_t), "XPLMMesh_t mismatch");
#endif

// ---------------------------------------------------------------------------
// 2. Compile-Only Full Module Exercise (Used for nm -u Zero-dlopen Proof)
// ---------------------------------------------------------------------------

int TestDynaXPLMAllModules() {
    int score = 0;
    if (dyna::Has400()) score += dyna::XPLMCountDataRefs();
    dyna::XPLMDataRefInfo_t drInfo;
    if (dyna::GetDataRefInfoSafe(nullptr, &drInfo)) score += 1;

    dyna::XPLMFixedString150_t metar{};
    if (dyna::Has_XPLMGetMETARForAirport()) {
        dyna::XPLMGetMETARForAirport("KSEA", &metar);
    }
    dyna::XPLMWeatherInfo_t_440 wx{};
    dyna::InitWeatherInfo(&wx);
    if (dyna::Has_XPLMGetWeatherAtLocation()) {
        score += dyna::XPLMGetWeatherAtLocation(47.45, -122.30, 130.0, &wx);
    }
    if (dyna::Has420() && dyna::Has_XPLMBeginWeatherUpdate()) {
        dyna::XPLMBeginWeatherUpdate();
        dyna::XPLMSetWeatherAtLocation(47.45, -122.30, 130.0, &wx);
        dyna::XPLMEndWeatherUpdate(1, 0);
    }
    if (dyna::Has410() && dyna::Has_XPLMCountFMSFlightPlanEntries()) {
        score += dyna::XPLMCountFMSFlightPlanEntries(dyna::xplm_Fpl_Pilot_Primary);
    }
    if (dyna::Has440() && dyna::Has_XPLMReloadThisPlugin()) {
        dyna::XPLMReloadThisPlugin(0);
    }
    if (dyna::Has440() && dyna::Has_XPLMGetProLicenseStatus()) {
        score += dyna::XPLMGetProLicenseStatus();
    }
    if (dyna::Has440() && dyna::Has_XPLMGetModifierKeys()) {
        score += static_cast<int>(dyna::XPLMGetModifierKeys());
    }
    if (dyna::Has301() && dyna::Has_XPLMWindowIsInVR()) {
        score += dyna::XPLMWindowIsInVR(nullptr);
    }
    if (dyna::Has400() && dyna::Has_XPLMPlayPCMOnBus()) {
        dyna::FMOD_CHANNEL* ch = dyna::XPLMPlayPCMOnBus(
            nullptr, 0, dyna::FMOD_SOUND_FORMAT_PCM16, 44100, 1, 0,
            dyna::xplm_AudioUI, nullptr, nullptr);
        if (ch != nullptr) (void)dyna::XPLMStopAudio(ch);
    }
    if (dyna::Has420() && dyna::Has_XPLMInstanceSetPositionDouble()) {
        dyna::XPLMDrawInfoDouble_t pos{};
        pos.structSize = static_cast<int>(sizeof(pos));
        dyna::XPLMInstanceSetPositionDouble(nullptr, &pos, nullptr);
    }
    if (dyna::Has430() && dyna::Has_XPLMInitFlight()) {
        score += dyna::XPLMInitFlight("{}");
    }
    if (dyna::HasSafePanelGraphics() && dyna::Has_XPLMCreateTexture()) {
        void* tex = dyna::XPLMCreateTexture(nullptr, 0, 0);
        if (tex != nullptr) dyna::XPLMDestroyTexture(tex);
        float minAlt = 0.0f, maxAlt = 0.0f;
        score += dyna::XPLMMapDisplayGetTerrainAltitudes(nullptr, &minAlt, &maxAlt);
    }
    return score;
}

// ---------------------------------------------------------------------------
// 3. Optional Mock-Runtime Executable Test Suite (-DTEST_MOCK_RUNTIME)
// ---------------------------------------------------------------------------
#if defined(TEST_MOCK_RUNTIME)

#ifndef MOCK_XPLM_VER
#define MOCK_XPLM_VER 440
#endif
#ifndef MOCK_XP_INTERNAL
#define MOCK_XP_INTERNAL 124415
#endif

static int s_mockReloadArg = -1;
static int s_mockLastWeatherStructSize = 0;

static int Mock_XPLMCountDataRefs(void) { return 42; }

static void Mock_XPLMGetDataRefInfo(XPLMDataRef /*inRef*/, dyna::XPLMDataRefInfo_t* outInfo) {
    assert(outInfo != nullptr);
    assert(outInfo->structSize == static_cast<int>(sizeof(dyna::XPLMDataRefInfo_t)));
    outInfo->name = "sim/test/mock_ref";
    outInfo->type = xplmType_Float;
    outInfo->writable = 1;
    outInfo->owner = 7;
}

static int Mock_XPLMGetWeatherAtLocation(double /*lat*/, double /*lon*/, double /*alt*/, void* outInfo) {
    int sz = 0;
    std::memcpy(&sz, outInfo, sizeof(sz));
    s_mockLastWeatherStructSize = sz;
    return 1;
}

static void Mock_XPLMReloadThisPlugin(int forReplacement) {
    s_mockReloadArg = forReplacement;
}

static void* Mock_XPLMCreateTexture(const unsigned char* /*rgba*/, int /*w*/, int /*h*/) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(0x1234));
}

static void Mock_XPLMDrawCalls(const dyna::XPLMMesh_t* /*m*/, int /*c*/, const dyna::XPLMDrawCall_t* /*d*/) {}

template <typename FnPtr>
static void* ToVoidPtr(FnPtr fn) {
    void* p = nullptr;
    std::memcpy(&p, &fn, sizeof(p));
    return p;
}

extern "C" {

void XPLMGetVersions(int* outXPlaneVersion, int* outXPLMVersion, XPLMHostApplicationID* outHostID) {
    if (outXPlaneVersion) *outXPlaneVersion = (MOCK_XPLM_VER >= 400) ? 12440 : 11550;
    if (outXPLMVersion)   *outXPLMVersion   = MOCK_XPLM_VER;
    if (outHostID)        *outHostID        = xplm_Host_XPlane;
}

XPLMDataRef XPLMFindDataRef(const char* inDataRefName) {
    if (inDataRefName && std::strcmp(inDataRefName, "sim/version/xplane_internal_version") == 0) {
        return reinterpret_cast<XPLMDataRef>(static_cast<uintptr_t>(0xCAFE));
    }
    return nullptr;
}

int XPLMGetDatai(XPLMDataRef inDataRef) {
    if (inDataRef == reinterpret_cast<XPLMDataRef>(static_cast<uintptr_t>(0xCAFE))) {
        return MOCK_XP_INTERNAL;
    }
    return 0;
}

void* XPLMFindSymbol(const char* inString) {
    if (!inString) return nullptr;
    if (MOCK_XPLM_VER >= 400) {
        if (std::strcmp(inString, "XPLMCountDataRefs") == 0)
            return ToVoidPtr(&Mock_XPLMCountDataRefs);
        if (std::strcmp(inString, "XPLMGetDataRefInfo") == 0)
            return ToVoidPtr(&Mock_XPLMGetDataRefInfo);
        if (std::strcmp(inString, "XPLMGetWeatherAtLocation") == 0)
            return ToVoidPtr(&Mock_XPLMGetWeatherAtLocation);
    }
    if (MOCK_XPLM_VER >= 440) {
        if (std::strcmp(inString, "XPLMReloadThisPlugin") == 0)
            return ToVoidPtr(&Mock_XPLMReloadThisPlugin);
        if (std::strcmp(inString, "XPLMCreateTexture") == 0)
            return ToVoidPtr(&Mock_XPLMCreateTexture);
        if (std::strcmp(inString, "XPLMDrawCalls") == 0)
            return ToVoidPtr(&Mock_XPLMDrawCalls);
    }
    return nullptr;
}

} // extern "C"

int main() {
    assert(dyna::XPLMVersion() == MOCK_XPLM_VER);
    assert(dyna::Has301() == (MOCK_XPLM_VER >= 301));
    assert(dyna::Has400() == (MOCK_XPLM_VER >= 400));
    assert(dyna::Has410() == (MOCK_XPLM_VER >= 410));
    assert(dyna::Has420() == (MOCK_XPLM_VER >= 420));
    assert(dyna::Has440() == (MOCK_XPLM_VER >= 440));

    // Verify safe sentinel returns when symbols are absent
    assert(dyna::XPLMStopAudio(nullptr) == dyna::kFmodUnavailable);
    assert(dyna::XPLMInitFlight("{}") == dyna::xplm_Init_Invalid);
    assert(dyna::XPLMGetDisplayedFMSFlightPlanEntry(dyna::xplm_Fpl_Pilot_Primary) == -1);
    assert(dyna::XPLMGetProLicenseStatus() == dyna::xplm_ProLicense_Unknown);

    // Verify DataRef inspection & version-adaptive Weather structSize
    dyna::XPLMWeatherInfo_t_440 wx{};
    dyna::InitWeatherInfo(&wx);

    if (MOCK_XPLM_VER < 400) {
        assert(!dyna::Has_XPLMCountDataRefs());
        assert(dyna::XPLMCountDataRefs() == 0);
        dyna::XPLMDataRefInfo_t info{};
        assert(!dyna::GetDataRefInfoSafe(nullptr, &info));
        assert(!dyna::Has_XPLMGetWeatherAtLocation());
        assert(dyna::XPLMGetWeatherAtLocation(0.0, 0.0, 0.0, &wx) == 0);
    } else {
        assert(dyna::Has_XPLMCountDataRefs());
        assert(dyna::XPLMCountDataRefs() == 42);
        dyna::XPLMDataRefInfo_t info{};
        assert(dyna::GetDataRefInfoSafe(nullptr, &info));
        assert(std::strcmp(info.name, "sim/test/mock_ref") == 0);
        assert(info.writable == 1 && info.owner == 7);

        assert(dyna::XPLMGetWeatherAtLocation(47.45, -122.30, 130.0, &wx) == 1);
        if (MOCK_XPLM_VER >= 440) {
            assert(wx.structSize == static_cast<int>(sizeof(dyna::XPLMWeatherInfo_t_440)));
        } else if (MOCK_XPLM_VER >= 420) {
            assert(wx.structSize == static_cast<int>(sizeof(dyna::XPLMWeatherInfo_t_420)));
        } else {
            assert(wx.structSize == static_cast<int>(sizeof(dyna::XPLMWeatherInfo_t_400)));
        }
        assert(s_mockLastWeatherStructSize == wx.structSize);
    }

    // Verify XPLMCreateWindow_t, XPLMCreateAvionics_t, XPLMCustomizeAvionics_t Init helpers
    dyna::XPLMCreateWindow_t_440 win{};
    dyna::InitCreateWindow(&win);
    assert(win.structSize == ((MOCK_XPLM_VER >= 440)
        ? static_cast<int>(sizeof(dyna::XPLMCreateWindow_t_440))
        : static_cast<int>(sizeof(dyna::XPLMCreateWindow_t_301))));

    dyna::XPLMCreateAvionics_t_440 av{};
    dyna::InitCreateAvionics(&av);
    assert(av.structSize == ((MOCK_XPLM_VER >= 440)
        ? static_cast<int>(sizeof(dyna::XPLMCreateAvionics_t_440))
        : static_cast<int>(sizeof(dyna::XPLMCreateAvionics_t_410))));

    dyna::XPLMCustomizeAvionics_t_440 cust{};
    dyna::InitCustomizeAvionics(&cust);
    assert(cust.structSize == ((MOCK_XPLM_VER >= 440)
        ? static_cast<int>(sizeof(dyna::XPLMCustomizeAvionics_t_440))
        : static_cast<int>(sizeof(dyna::XPLMCustomizeAvionics_t_410))));

    // Verify XPLM 440 self-reload & SafePanelGraphics beta-version gate (> 124412)
    if (MOCK_XPLM_VER >= 440) {
        assert(dyna::Has_XPLMReloadThisPlugin());
        dyna::XPLMReloadThisPlugin(1);
        assert(s_mockReloadArg == 1);
        assert(dyna::HasSafePanelGraphics() == (MOCK_XP_INTERNAL > 124412));
    } else {
        assert(!dyna::Has_XPLMReloadThisPlugin());
        dyna::XPLMReloadThisPlugin(1);
        assert(s_mockReloadArg == -1);
        assert(!dyna::HasSafePanelGraphics());
    }

    std::printf("PASS mock-runtime (MOCK_XPLM_VER=%d, MOCK_XP_INTERNAL=%d, wxSize=%d, safePG=%d)\n",
                MOCK_XPLM_VER, MOCK_XP_INTERNAL, wx.structSize,
                dyna::HasSafePanelGraphics() ? 1 : 0);
    return 0;
}
#endif // TEST_MOCK_RUNTIME
