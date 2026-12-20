# `DynaXPLM` -- Header-Only Runtime Linker for the X-Plane SDK

> [!NOTE]
> **Vendored Snapshot:** This folder is a clean, header-only vendored copy of [**`slgoldberg/DynaXPLM`**](https://github.com/slgoldberg/DynaXPLM) (`v1.0.1`, commit `a0fe117`, verified against official [`X-Plane/xpsdk`](https://github.com/X-Plane/xpsdk) `xpsdk_4.4.0-r2`). For upstream issues, PRs, standalone releases, ABI tests, and the Panel Graphics generator (`tools/gen_panel_graphics.py`), see the standalone [`DynaXPLM` repository](https://github.com/slgoldberg/DynaXPLM).

[![CI](https://github.com/slgoldberg/DynaXPLM/actions/workflows/ci.yml/badge.svg)](https://github.com/slgoldberg/DynaXPLM/actions/workflows/ci.yml)
[![License: BSD-3-Clause](https://img.shields.io/badge/License-BSD_3--Clause-blue.svg)](LICENSE)

**Copyright (c) 2026 Steven L. Goldberg (`@slgoldberg`)** -- Conceived, architected, and maintained by Steven L. Goldberg *(developed with AI pair-programming assistance from Google Gemini / Antigravity)*. Released under the **BSD 3-Clause License**.

**`DynaXPLM`** is a pure header-only C++11 runtime linker for Laminar Research's official [**X-Plane Plugin SDK (`X-Plane/xpsdk`)**](https://github.com/X-Plane/xpsdk) (`XPLM 301` through `XPLM 440+`, ABI-verified against official [**`xpsdk_4.4.0-r2`**](https://github.com/X-Plane/xpsdk/releases/tag/xpsdk_4.4.0-r2)) -- think **Volk / GLAD for X-Plane**.

It has **zero dependency on `ImgWindow` or `ImGui`** and requires **zero `.cpp` files** in your CMake, Makefile, or Xcode build.

---

## Why `DynaXPLM`?

Laminar's `#define XPLM4xx` header model creates two traps for single-binary plugins supporting X-Plane 11 through X-Plane 12.4.4+:
1. **Load-time `dlopen` / `LoadLibrary` failures:** Calling any `#if defined(XPLM400..440)` function creates a hard external link that prevents X-Plane 11 (or older XP12) from loading your `.xpl` before `XPluginStart()` ever runs.
2. **Global `structSize` ABI inflation:** Defining `-DXPLM440=1` grows structs like `XPLMCreateWindow_t` and `XPLMWeatherInfo_t` in place across every translation unit, breaking legacy callers that pass `sizeof(params)`.

With **`DynaXPLM`**, you follow **one simple rule**:
> Compile against your minimum safe XPLM baseline (e.g. `-DXPLM301`, `-DXPLM200..400`, or `-DXPLM200..430` without `-DXPLM440`), and call newer XPLM APIs through **`dyna::XPLM...(...)`**.

Every function in `dyna::` (short alias for `DynaXPLM::`) **always** resolves dynamically at runtime via `XPLMFindSymbol()` inside C++11 `inline` function-local `static` caches -- even when your build defines `-DXPLM400=1` through `-DXPLM430=1` -- guaranteeing zero `XPLM301+` hard links in your `.xpl`.

### Real-World Example: `ImgWindow` & `FlyWithLua`

- **`ImgWindow v2.7+` (Panel Graphics + OpenGL in one binary):** Compiles once against a safe legacy baseline (`XPLM301` - `XPLM430`) and uses `DynaXPLM` at runtime to render via X-Plane 12.4.4+'s native Vulkan/Metal Panel Graphics API (`XPLM440`) when present, while automatically falling back to OpenGL on X-Plane 11 and earlier X-Plane 12 builds -- no separate `.xpl` builds and no `-DXPLM440` struct-ABI breakage.
- **`FlyWithLua v2.9.0` (Modern `XPLM 400` - `440` Lua APIs in a universal plugin):** Uses `DynaXPLM` at both layers -- indirectly through `ImgWindow` for its modern ImGui/Panel Graphics windows, and directly through `dyna::` calls to expose newer X-Plane 12 APIs (weather, DataRef inspection, multi-device FMS flight plans, and `XPLM440` utilities) to Lua scripts without breaking backwards compatibility on older X-Plane releases.

---

## When to Use `dyna::` vs. Direct `XPLM*` Calls

- **You still build against an official [X-Plane Plugin SDK](https://developer.x-plane.com/sdk/plugin-sdk-downloads/)** ([`X-Plane/xpsdk`](https://github.com/X-Plane/xpsdk), any version from `3.0.1` onward, e.g. `3.0.3`, `4.0.0`, or `4.4.0`) for `XPLMDefs.h`, your platform import library (`XPLM.lib` / `XPLM.framework`), and baseline XPLM symbols. You just never need to upgrade an older `SDK 3.0.x` tree or add `-DXPLM4xx=1` flags to call newer APIs.
- **Keep calling baseline XPLM (`1.0` - `3.0.1`) directly** (`XPLMFindDataRef`, `XPLMGetDataf`, `XPLMRegisterCommandHandler`, `XPLMGetScreenSize`, etc.). Those symbols exist in every X-Plane 11.20+ and X-Plane 12 build, so calling them directly is clean and zero-overhead.
- **Use `dyna::` for APIs introduced in `XPLM 400` - `440`** (plus the 4 versioned-struct calls like `dyna::XPLMCreateWindowEx` that grew in later SDK tiers). That keeps a single `.xpl` binary loadable on X-Plane 11 while lighting up X-Plane 12.0 - 12.4.4+ features automatically at runtime.

### X-Plane SDK Tier Timeline (Why `301` -> `400`?)

Laminar never released an `XPLM310` -- `302` and `303` only added two constants (zero new C functions) before jumping straight to `400` for X-Plane 12:

| SDK Tier | X-Plane Release | What Laminar Added | `DynaXPLM` Coverage |
| :--- | :--- | :--- | :--- |
| **`XPLM300`** | XP 11.10 | Modern windows, `XPLMMap`, `XPLMInstance` | Baseline (call directly) |
| **`XPLM301`** | XP 11.20 | VR window API (`XPLMWindowIsInVR`, `XPLMGetWindowGeometryVR`, `XPLMWindowDecoration`) | Included (`dyna::Has301()` + VR wrappers + `XPLMCreateWindow_t_301`) |
| **`XPLM302`** | XP 11.50 | **0 new functions** -- `xplm_Phase_Modern3D = 31` (Vulkan/Metal 3D phase) | Included (`dyna::Has302()`, `dyna::xplm_Phase_Modern3D`) |
| **`XPLM303`** | XP 11.50 | **0 new functions** -- `XPLM_MSG_RELEASE_PLANES = 111` | Included (`dyna::Has303()`, `XPLM_MSG_RELEASE_PLANES`) |
| **`XPLM400`** | XP 12.00 | DataRef inspection, live Weather, Sound (FMOD), Avionics customization | **100% dynamic** (`dyna::Has400()`) |
| **`XPLM410`** | XP 12.04+ | Multi-device FMS flight plans, Avionics creation & extended customization | **100% dynamic** (`dyna::Has410()`) |
| **`XPLM420`** | XP 12.1.4+ | Extended Weather (`WeatherInfo_t_420` + setters), `XPLMInstanceSetPositionDouble`, `XPLMOpenBrowser` | **100% dynamic** (`dyna::Has420()`) |
| **`XPLM430`** | XP 12.2+ | `XPLMInitFlight`, `XPLMUpdateFlight` | **100% dynamic** (`dyna::Has430()`) |
| **`XPLM440`** | XP 12.4.4+ | Panel Graphics (83 APIs), Browser Window/Avionics + `XPLMReturnString`, `XPLMCreateWindow_t_440`, `XPLMReloadThisPlugin`, `XPLMGetModifierKeys`, `XPLMGetProLicenseStatus`, `snow_coverage_pct` | **100% dynamic** (`dyna::Has440()`, `dyna::HasSafePanelGraphics()`) |

---

## Integration (Zero Build Changes)

`DynaXPLM` is 100% header-only (12 `.h` files, ~135 KB total). Pick whichever style fits your repo:

1. **Vendor (Recommended for most plugins):** Download the release zip from [GitHub Releases](https://github.com/slgoldberg/DynaXPLM/releases) -- or simply copy `DynaXPLM.h`, the 11 `dyna_XPLM*.h` headers, and `LICENSE` -- into your plugin's `third-party/DynaXPLM/` (or `contrib/DynaXPLM/`) directory and `#include "DynaXPLM.h"`. Zero submodules, zero `.cpp` files to add.
2. **CMake `INTERFACE` target (`add_subdirectory` / `FetchContent` / submodule):**
   ```cmake
   add_subdirectory(third-party/DynaXPLM)
   target_link_libraries(your_plugin PRIVATE DynaXPLM::DynaXPLM)
   ```
   *(Note: You do **not** need to initialize the optional `tests/xpsdk` submodule -- it is used strictly by `DynaXPLM`'s own ABI verification test suite and generator script.)*
3. **Already using [`ImgWindow v2.7+`](https://github.com/slgoldberg/ImgWindow)?** `DynaXPLM` is already vendored at `ImgWindow/contrib/DynaXPLM/` -- just `#include "contrib/DynaXPLM/DynaXPLM.h"`.

---

## Quick Start

```cpp
#include "DynaXPLM.h" // Umbrella (or include individual dyna_XPLM*.h headers)

// 1. Cached runtime version checks & XPLM 400 DataRef inspection:
if (dyna::Has400() && dyna::Has_XPLMCountDataRefs()) {
    int total = dyna::XPLMCountDataRefs();
    dyna::XPLMDataRefInfo_t info;
    if (dyna::GetDataRefInfoSafe(someRef, &info)) {
        // info.name, info.type, info.writable, info.owner
    }
}

// 2. Version-adaptive weather across XP 12.0 (400), 12.1.4+ (420), and 12.4.4+ (440):
if (dyna::Has_XPLMGetWeatherAtLocation()) {
    dyna::XPLMWeatherInfo_t_440 wx{};
    dyna::InitWeatherInfo(&wx); // Automatically stamps the highest structSize supported by the host!
    if (dyna::XPLMGetWeatherAtLocation(lat, lon, alt_m, &wx)) {
        float tempC = wx.temperature_alt;
        if (dyna::Has420()) { float tropo = wx.troposphere_alt; }
        if (dyna::Has440()) { float snow  = wx.snow_coverage_pct; }
    }
}

// 3. XPLM 440 plugin self-reload (without -DXPLM440):
if (dyna::Has_XPLMReloadThisPlugin()) {
    dyna::XPLMReloadThisPlugin(0);
}
```

*Want to see every module side by side? Jump to the **[Appendix: Complete Multi-Module Example](#appendix-complete-multi-module-example)** at the bottom of this file.*

---

## Modular Header Map (`162` Dynamic XPLM APIs -- Mirroring Laminar's Header Names!)

Include **`DynaXPLM.h`** for everything, or include only the **`dyna_<LaminarHeader>.h`** modules you need (matching the `dyna::` call-site prefix 1-to-1):

| Header | XPLM Tiers | Coverage |
| :--- | :--- | :--- |
| `dyna_XPLMCore.h` | Core + `420`/`440` | `XPlaneVersion()`, `XPLMVersion()`, `XPlaneInternalVersion()`, `Has301()`..`Has440()`, `HasSafePanelGraphics()`, `XPLMDefs` 420/440 constants & `XPLMFixedString150_t` |
| `dyna_XPLMDataAccess.h` | `400` | `XPLMCountDataRefs`, `XPLMGetDataRefsByIndex`, `XPLMGetDataRefInfo`, `GetDataRefInfoSafe` (`3` APIs) |
| `dyna_XPLMWeather.h` | `400`/`420`/`440` | All `8` Weather APIs + versioned `XPLMWeatherInfo_t_400` / `_420` / `_440` + `WeatherInfoStructSize()` / `InitWeatherInfo()` |
| `dyna_XPLMNavigation.h` | `410` | All `13` FMS Flight Plan APIs + `XPLMNavFlightPlan` |
| `dyna_XPLMPlugin.h` | `301`-`440` | `XPLM_MSG_*` constants (`109`-`116`) + `XPLMReloadThisPlugin` (`1` API) |
| `dyna_XPLMUtilities.h` | `400`/`440` | `xplm_Language_Ukrainian`, `XPLMProLicenseStatus`, `XPLMGetProLicenseStatus`, `XPLMReturnString` (`2` APIs) |
| `dyna_XPLMDisplay.h` | `301`-`440` | All `37` VR / ModifierKeys / Browser / Avionics APIs + versioned `XPLMCreateWindow_t_301`/`440`, `XPLMCustomizeAvionics_t_400`/`410`/`440`, `XPLMCreateAvionics_t_410`/`440` + `Init*()` helpers & `XPLMCreateWindowEx` |
| `dyna_XPLMSound.h` | `400` | All `7` PCM bus & 3D spatial audio APIs (+ `XPLMGetFMODStudio`/`ChannelGroup` when `_FMOD_COMMON_H` is defined) |
| `dyna_XPLMInstance.h` | `420`/`440` | `XPLMDrawInfoDouble_t`, `XPLMCoordinateSpace_t`, `XPLMCreateInstance_t`, all `4` Instance APIs |
| `dyna_XPLMPlanes.h` | `430` | `XPLMInitResult`, `XPLMInitFlight`, `XPLMUpdateFlight` (`2` APIs) |
| `dyna_XPLMPanelGraphics.h` | `440` | Auto-generated from official `X-Plane/xpsdk` `xpsdk_4.4.0-r2` `XPLMPanelGraphics.h`: all `34` types/enums + all `83` Panel Graphics APIs (regenerate via `tools/gen_panel_graphics.py`) |

### Namespace & Opt-Out Macros
- **Short Namespace Alias:** `namespace dyna = DynaXPLM;` is provided by default. Define `DYNAXPLM_NO_SHORT_NAMESPACE` before including if your project already uses the identifier `dyna` (then use `DynaXPLM::`).
- **Per-Module Opt-Outs:** Define any of `DYNAXPLM_DISABLE_DATA_ACCESS`, `DYNAXPLM_DISABLE_WEATHER`, `DYNAXPLM_DISABLE_NAVIGATION`, `DYNAXPLM_DISABLE_PLUGIN`, `DYNAXPLM_DISABLE_UTILITIES`, `DYNAXPLM_DISABLE_DISPLAY`, `DYNAXPLM_DISABLE_SOUND`, `DYNAXPLM_DISABLE_INSTANCE`, `DYNAXPLM_DISABLE_PLANES`, or `DYNAXPLM_DISABLE_PANEL_GRAPHICS` before `#include "DynaXPLM.h"`.

### Accessor Convention
Every wrapped function `XPLMFoo` exposes three inline entry points inside `namespace DynaXPLM` (`dyna::`):
- `dyna::Has_XPLMFoo()` -- cached `bool` capability check (use before allocating buffers or populating out-structs).
- `dyna::Get_XPLMFoo()` -- cached typed function pointer (`nullptr` if unavailable on the host X-Plane).
- `dyna::XPLMFoo(...)` -- safe wrapper calling through the cached pointer (no-op / safe sentinel return if unavailable).

### Important Usage Notes & Requirements
- **Language & Baseline Floor:** Header-only **C++11+** (not plain C); assumes a baseline floor of `XPLM300` (X-Plane 11.10+) and dynamically links all `162` official APIs introduced in `XPLM 301` through `XPLM 440` (`DYNAXPLM_MAX_SDK_VERSION == 440`, verified against official [**`X-Plane/xpsdk` `xpsdk_4.4.0-r2`**](https://github.com/X-Plane/xpsdk/releases/tag/xpsdk_4.4.0-r2)).
- **Lifecycle Rule:** Do not call `dyna::...` inside a C++ global static constructor before `XPluginStart()` -- XPLM symbol resolution and `XPLMGetVersions()` are only valid once X-Plane enters `XPluginStart()`.
- **Pure XPLM (Zero OS Dependencies):** Functions like `dyna::XPLMGetModifierKeys()` resolve the pure `XPLM 440` symbol without pulling in platform OS libraries.
- **Note on `XPLMCustomizeAvionics_t`:** Unlike `XPLMWeatherInfo_t`, `XPLMCreateWindow_t`, and `XPLMCreateAvionics_t` (which are strictly append-only across tiers), Laminar inserted 9 callbacks *before* `refcon` in `XPLMCustomizeAvionics_t` in `XPLM 410`. Use `XPLMCustomizeAvionics_t_400` when `!dyna::Has410()` and `XPLMCustomizeAvionics_t_410` / `_440` when `dyna::Has410()`.

---

## Verification & CI (`tests/test_dyna_xplm.cpp`)

The upstream repository ([`slgoldberg/DynaXPLM`](https://github.com/slgoldberg/DynaXPLM)) pins Laminar Research's official [**`X-Plane/xpsdk`**](https://github.com/X-Plane/xpsdk) repository as a test-only submodule at `tests/xpsdk` (tag [**`xpsdk_4.4.0-r2`**](https://github.com/X-Plane/xpsdk/releases/tag/xpsdk_4.4.0-r2)) purely for exact ABI provenance, regenerating `dyna_XPLMPanelGraphics.h` via [`tools/gen_panel_graphics.py`](https://github.com/slgoldberg/DynaXPLM/blob/master/tools/gen_panel_graphics.py), and running GitHub Actions CI across **Linux (GCC & Clang)**, **macOS (Clang)**, and **Windows (MSVC `/W4 /WX` & MinGW-w64)** against [`tests/test_dyna_xplm.cpp`](https://github.com/slgoldberg/DynaXPLM/blob/master/tests/test_dyna_xplm.cpp):
- **22 compile-time `static_assert(sizeof/offsetof)` ABI parity proofs** against official [`X-Plane/xpsdk`](https://github.com/X-Plane/xpsdk) headers across 5 SDK/macro matrices (`XPLM301` C++11, `-DXPLM200..400`, `-DXPLM200..430` + `using namespace std;` + Windows `min`/`max`, full `-DXPLM200..440` + pre-included official headers, and `DYNAXPLM_NO_SHORT_NAMESPACE`).
- **`nm -u` zero-`dlopen` link proof** verifying only 4 XP 10 baseline symbols (`XPLMFindSymbol`, `XPLMGetVersions`, `XPLMFindDataRef`, `XPLMGetDatai`) appear as external imports.
- **Mock-runtime executable unit tests** simulating hosts across `301` (XP 11), `400` (XP 12.0), `420` (XP 12.1.4), `440b2` (`internal=124412`, `HasSafePanelGraphics() == false`), and `440-r2` (`internal=124415`, `HasSafePanelGraphics() == true`).
- **CMake `INTERFACE` target smoke test** verifying `add_subdirectory()` + `DynaXPLM::DynaXPLM`.

---

## Appendix: Complete Multi-Module Example

Adapted from [`tests/test_dyna_xplm.cpp`](https://github.com/slgoldberg/DynaXPLM/blob/master/tests/test_dyna_xplm.cpp), this single function shows how every `XPLM 301` - `440` module fits together cleanly in one binary that still loads on X-Plane 11.20+:

```cpp
#include "DynaXPLM.h"

void DemoAllDynaXPLMModules(XPLMDataRef someRef, XPLMWindowID myWindow) {
    // 1. DataRef Inspection (XPLM 400)
    if (dyna::Has400() && dyna::Has_XPLMCountDataRefs()) {
        int totalDataRefs = dyna::XPLMCountDataRefs();
        (void)totalDataRefs;
        dyna::XPLMDataRefInfo_t drInfo;
        if (dyna::GetDataRefInfoSafe(someRef, &drInfo)) {
            // drInfo.name, drInfo.type, drInfo.writable, drInfo.owner
        }
    }

    // 2. Live Weather & Version-Adaptive Struct Sizing (XPLM 400 / 420 / 440)
    dyna::XPLMFixedString150_t metar{};
    if (dyna::Has_XPLMGetMETARForAirport()) {
        dyna::XPLMGetMETARForAirport("KSEA", &metar);
    }
    dyna::XPLMWeatherInfo_t_440 wx{};
    dyna::InitWeatherInfo(&wx); // Stamps 400 (424B), 420 (548B), or 440 (552B) automatically
    if (dyna::Has_XPLMGetWeatherAtLocation() &&
        dyna::XPLMGetWeatherAtLocation(47.45, -122.30, 130.0, &wx)) {
        float tempAlt = wx.temperature_alt;
        float tropo   = dyna::Has420() ? wx.troposphere_alt   : 0.0f;
        float snow    = dyna::Has440() ? wx.snow_coverage_pct : 0.0f;
        (void)tempAlt; (void)tropo; (void)snow;
    }
    if (dyna::Has420() && dyna::Has_XPLMBeginWeatherUpdate()) {
        dyna::XPLMBeginWeatherUpdate();
        dyna::XPLMSetWeatherAtLocation(47.45, -122.30, 130.0, &wx);
        dyna::XPLMEndWeatherUpdate(1, 0);
    }

    // 3. Multi-Device FMS Flight Plans (XPLM 410)
    if (dyna::Has410() && dyna::Has_XPLMCountFMSFlightPlanEntries()) {
        int entries = dyna::XPLMCountFMSFlightPlanEntries(dyna::xplm_Fpl_Pilot_Primary);
        (void)entries;
    }

    // 4. VR Windows (XPLM 301) & Hardware Modifier Keys (XPLM 440)
    if (dyna::Has301() && dyna::Has_XPLMWindowIsInVR()) {
        bool inVR = (dyna::XPLMWindowIsInVR(myWindow) != 0);
        (void)inVR;
    }
    if (dyna::Has440() && dyna::Has_XPLMGetModifierKeys()) {
        XPLMKeyFlags mods = dyna::XPLMGetModifierKeys();
        (void)mods;
    }

    // 5. Plugin Self-Reload & Pro License Status (XPLM 440)
    if (dyna::Has440() && dyna::Has_XPLMGetProLicenseStatus()) {
        int status = dyna::XPLMGetProLicenseStatus();
        (void)status;
    }
    if (dyna::Has440() && dyna::Has_XPLMReloadThisPlugin()) {
        // Call on demand (e.g. from a menu item or command handler):
        // dyna::XPLMReloadThisPlugin(0);
    }

    // 6. PCM Bus & 3D Spatial Audio (XPLM 400)
    if (dyna::Has400() && dyna::Has_XPLMPlayPCMOnBus()) {
        dyna::FMOD_CHANNEL* ch = dyna::XPLMPlayPCMOnBus(
            /*audioBuffer*/ nullptr, /*bufferSize*/ 0,
            dyna::FMOD_SOUND_FORMAT_PCM16, 44100, 1, 0,
            dyna::xplm_AudioUI, nullptr, nullptr);
        if (ch != nullptr) {
            (void)dyna::XPLMStopAudio(ch);
        }
    }

    // 7. Double-Precision Object Instancing (XPLM 420)
    if (dyna::Has420() && dyna::Has_XPLMInstanceSetPositionDouble()) {
        dyna::XPLMDrawInfoDouble_t pos{};
        pos.structSize = static_cast<int>(sizeof(pos));
        dyna::XPLMInstanceSetPositionDouble(/*instance*/ nullptr, &pos, nullptr);
    }

    // 8. JSON Flight Initialization (XPLM 430)
    if (dyna::Has430() && dyna::Has_XPLMInitFlight()) {
        dyna::XPLMInitResult res = dyna::XPLMInitFlight("{}");
        (void)res;
    }

    // 9. Native Vulkan/Metal Panel Graphics (XPLM 440, safely gated to XP 12.4.4b3+)
    if (dyna::HasSafePanelGraphics() && dyna::Has_XPLMCreateTexture()) {
        void* tex = dyna::XPLMCreateTexture(/*rgba*/ nullptr, 0, 0);
        if (tex != nullptr) {
            dyna::XPLMDestroyTexture(tex);
        }
        float minAlt = 0.0f, maxAlt = 0.0f;
        (void)dyna::XPLMMapDisplayGetTerrainAltitudes(/*map*/ nullptr, &minAlt, &maxAlt);
    }
}
```
