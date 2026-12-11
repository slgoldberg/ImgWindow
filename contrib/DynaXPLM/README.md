# `DynaXPLM` -- Header-Only Runtime Linker for the X-Plane SDK

**Copyright (c) 2026 Steven L. Goldberg (`@slgoldberg`)** -- Conceived, architected, and maintained by Steven L. Goldberg *(developed with AI pair-programming assistance from Google Gemini / Antigravity)*. Released under the **BSD 3-Clause License**.

**`DynaXPLM`** is a pure header-only C++11 runtime linker for X-Plane's XPLM SDK (`XPLM 301` through `XPLM 440+`, verified against official **`XPSDK 4.4.0-r2`**) -- think **Volk / GLAD for X-Plane**.

It has **zero dependency on `ImgWindow` or `ImGui`** and requires **zero `.cpp` files** in your CMake, Makefile, or Xcode build.

---

## Why `DynaXPLM`?

Laminar's `#define XPLM4xx` header model creates two traps for single-binary plugins supporting X-Plane 11 through X-Plane 12.4.4+:
1. **Load-time `dlopen` / `LoadLibrary` failures:** Calling any `#if defined(XPLM400..440)` function creates a hard external link that prevents X-Plane 11 (or older XP12) from loading your `.xpl` before `XPluginStart()` ever runs.
2. **Global `structSize` ABI inflation:** Defining `-DXPLM440=1` grows structs like `XPLMCreateWindow_t` and `XPLMWeatherInfo_t` in place across every translation unit, breaking legacy callers that pass `sizeof(params)`.

With **`DynaXPLM`**, you follow **one simple rule**:
> Compile against your minimum safe XPLM baseline (e.g. `-DXPLM301`, `-DXPLM200..400`, or `-DXPLM200..430` without `-DXPLM440`), and call newer XPLM APIs through **`dyna::XPLM...(...)`**.

Every function in `dyna::` (short alias for `DynaXPLM::`) **always** resolves dynamically at runtime via `XPLMFindSymbol()` inside C++11 `inline` function-local `static` caches -- even when your build defines `-DXPLM400=1` through `-DXPLM430=1` -- guaranteeing zero `XPLM301+` hard links in your `.xpl`.

---

## When to Use `dyna::` vs. Direct `XPLM*` Calls

- **You still build against an official X-Plane SDK** (any version from `3.0.1` onward, e.g. `3.0.3`, `4.0.0`, or `4.4.0`) for `XPLMDefs.h`, your platform import library (`XPLM.lib` / `XPLM.framework`), and baseline XPLM symbols. You just never need to upgrade an older `SDK 3.0.x` tree or add `-DXPLM4xx=1` flags to call newer APIs.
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
| **`XPLM440`** | XP 12.4.4+ | Panel Graphics (83 APIs), `XPLMCreateWindow_t_440`, `XPLMReloadThisPlugin`, `XPLMGetModifierKeys`, `XPLMGetProLicenseStatus`, `snow_coverage_pct` | **100% dynamic** (`dyna::Has440()`, `dyna::HasSafePanelGraphics()`) |

---

## Integration (Zero Build Changes)

`DynaXPLM` is 100% header-only (12 `.h` files, ~135 KB total). Pick whichever style fits your repo:

1. **Vendor (Recommended for most plugins):** Copy `DynaXPLM.h`, the 11 `dyna_XPLM*.h` headers, and `LICENSE` into your plugin's `third-party/DynaXPLM/` (or `contrib/DynaXPLM/`) directory and `#include "DynaXPLM/DynaXPLM.h"`. Zero submodules, zero `.cpp` files to add.
2. **CMake `INTERFACE` target / `FetchContent` / submodule:** Point CMake at the `DynaXPLM` directory (`add_subdirectory(DynaXPLM)`) and link `target_link_libraries(your_plugin PRIVATE DynaXPLM::DynaXPLM)`.
3. **Already using `ImgWindow v2.7+`?** `DynaXPLM` is already vendored at `ImgWindow/contrib/DynaXPLM/` -- just `#include "contrib/DynaXPLM/DynaXPLM.h"`.

---

## Quick Start

```cpp
#include "contrib/DynaXPLM/DynaXPLM.h" // Umbrella (or include individual dyna_XPLM*.h headers)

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

---

## Modular Header Map (`161` Dynamic XPLM APIs -- Mirroring Laminar's Header Names!)

Include **`DynaXPLM.h`** for everything, or include only the **`dyna_<LaminarHeader>.h`** modules you need (matching the `dyna::` call-site prefix 1-to-1):

| Header | XPLM Tiers | Coverage |
| :--- | :--- | :--- |
| `dyna_XPLMCore.h` | Core + `420`/`440` | `XPlaneVersion()`, `XPLMVersion()`, `XPlaneInternalVersion()`, `Has301()`..`Has440()`, `HasSafePanelGraphics()`, `XPLMDefs` 420/440 constants & `XPLMFixedString150_t` |
| `dyna_XPLMDataAccess.h` | `400` | `XPLMCountDataRefs`, `XPLMGetDataRefsByIndex`, `XPLMGetDataRefInfo`, `GetDataRefInfoSafe` (`3` APIs) |
| `dyna_XPLMWeather.h` | `400`/`420`/`440` | All `8` Weather APIs + versioned `XPLMWeatherInfo_t_400` / `_420` / `_440` + `WeatherInfoStructSize()` / `InitWeatherInfo()` |
| `dyna_XPLMNavigation.h` | `410` | All `13` FMS Flight Plan APIs + `XPLMNavFlightPlan` |
| `dyna_XPLMPlugin.h` | `301`-`440` | `XPLM_MSG_*` constants (`109`-`116`) + `XPLMReloadThisPlugin` (`1` API) |
| `dyna_XPLMUtilities.h` | `400`/`440` | `xplm_Language_Ukrainian`, `XPLMProLicenseStatus`, `XPLMGetProLicenseStatus` (`1` API) |
| `dyna_XPLMDisplay.h` | `301`-`440` | All `37` VR / ModifierKeys / Browser / Avionics APIs + versioned `XPLMCreateWindow_t_301`/`440`, `XPLMCustomizeAvionics_t_400`/`410`/`440`, `XPLMCreateAvionics_t_410`/`440` + `Init*()` helpers & `XPLMCreateWindowEx` |
| `dyna_XPLMSound.h` | `400` | All `7` PCM bus & 3D spatial audio APIs (+ `XPLMGetFMODStudio`/`ChannelGroup` when `_FMOD_COMMON_H` is defined) |
| `dyna_XPLMInstance.h` | `420`/`440` | `XPLMDrawInfoDouble_t`, `XPLMCoordinateSpace_t`, `XPLMCreateInstance_t`, all `4` Instance APIs |
| `dyna_XPLMPlanes.h` | `430` | `XPLMInitResult`, `XPLMInitFlight`, `XPLMUpdateFlight` (`2` APIs) |
| `dyna_XPLMPanelGraphics.h` | `440` | Auto-generated from official `XPSDK 4.4.0-r2` `XPLMPanelGraphics.h`: all `34` types/enums + all `83` Panel Graphics APIs (regenerate via `tools/gen_panel_graphics.py`) |

### Namespace & Opt-Out Macros
- **Short Namespace Alias:** `namespace dyna = DynaXPLM;` is provided by default. Define `DYNAXPLM_NO_SHORT_NAMESPACE` before including if your project already uses the identifier `dyna` (then use `DynaXPLM::`).
- **Per-Module Opt-Outs:** Define any of `DYNAXPLM_DISABLE_DATA_ACCESS`, `DYNAXPLM_DISABLE_WEATHER`, `DYNAXPLM_DISABLE_NAVIGATION`, `DYNAXPLM_DISABLE_PLUGIN`, `DYNAXPLM_DISABLE_UTILITIES`, `DYNAXPLM_DISABLE_DISPLAY`, `DYNAXPLM_DISABLE_SOUND`, `DYNAXPLM_DISABLE_INSTANCE`, `DYNAXPLM_DISABLE_PLANES`, or `DYNAXPLM_DISABLE_PANEL_GRAPHICS` before `#include "DynaXPLM.h"`.

### Accessor Convention
Every wrapped function `XPLMFoo` exposes three inline entry points inside `namespace DynaXPLM` (`dyna::`):
- `dyna::Has_XPLMFoo()` -- cached `bool` capability check (use before allocating buffers or populating out-structs).
- `dyna::Get_XPLMFoo()` -- cached typed function pointer (`nullptr` if unavailable on the host X-Plane).
- `dyna::XPLMFoo(...)` -- safe wrapper calling through the cached pointer (no-op / safe sentinel return if unavailable).

### Important Usage Notes & Requirements
- **Language & Baseline Floor:** Header-only **C++11+** (not plain C); assumes a baseline floor of `XPLM300` (X-Plane 11.10+) and dynamically links all `161` official APIs introduced in `XPLM 301` through `XPLM 440` (`DYNAXPLM_MAX_SDK_VERSION == 440`, verified against official **`XPSDK 4.4.0-r2`**).
- **Lifecycle Rule:** Do not call `dyna::...` inside a C++ global static constructor before `XPluginStart()` -- XPLM symbol resolution and `XPLMGetVersions()` are only valid once X-Plane enters `XPluginStart()`.
- **Pure XPLM (Zero OS Dependencies):** Functions like `dyna::XPLMGetModifierKeys()` resolve the pure `XPLM 440` symbol without pulling in platform OS libraries (unlike `ImgWindow::GetModifierKeys()`, which adds macOS/Windows XP11 fallbacks).
- **Note on `XPLMCustomizeAvionics_t`:** Unlike `XPLMWeatherInfo_t`, `XPLMCreateWindow_t`, and `XPLMCreateAvionics_t` (which are strictly append-only across tiers), Laminar inserted 9 callbacks *before* `refcon` in `XPLMCustomizeAvionics_t` in `XPLM 410`. Use `XPLMCustomizeAvionics_t_400` when `!dyna::Has410()` and `XPLMCustomizeAvionics_t_410` / `_440` when `dyna::Has410()`.

---

## Verification & Tests (`tests/test_dyna_xplm.cpp`)
Verified warning-clean under strict Clang (`-std=c++11` and `-std=c++17`, `-Wall -Wextra -Wpedantic -Wshadow -Wunused-parameter -Wsign-conversion -Wfloat-equal -Werror`) with:
- **22 compile-time `static_assert(sizeof/offsetof)` ABI parity proofs** against official **`XPSDK 4.4.0-r2`** across 5 SDK/macro matrices (XP11 `SDK 3.x`, `r2 XPLM301`, `FlyWithLua` `-DXPLM200..400`, `ABC` `-DXPLM200..430` + `using namespace std;` + Windows `min`/`max`, and full `-DXPLM200..440` + pre-included headers).
- **`nm -u` zero-`dlopen` link proof** (only XP 10 baseline symbols `_XPLMFindSymbol`, `_XPLMGetVersions`, `_XPLMFindDataRef`, `_XPLMGetDatai` ever appear in `.o` files).
- **Mock-runtime executable unit tests** verifying simulated hosts across `301` (XP 11), `400` (XP 12.0), `420` (XP 12.1.4), `440b2` (`internal=124412`, `HasSafePanelGraphics() == false`), and `440-r2` (`internal=124415`, `HasSafePanelGraphics() == true`).
