# `XPLMDyn` -- Version-Safe Dynamic XPLM Loader (`contrib/XPLMDyn/`)

**`XPLMDyn`** is a pure header-only C++11 dynamic loader and version-delta ABI suite for X-Plane's XPLM SDK (`XPLM 301` through `XPLM 440+`) -- think **GLAD / Volk for X-Plane**.

It has **zero dependency on `ImgWindow` or `ImGui`** and requires **zero `.cpp` files** in your CMake, Makefile, or Xcode build.

---

## Why `XPLMDyn`?

Laminar's `#define XPLM4xx` model creates two traps for single-binary plugins supporting X-Plane 11 and X-Plane 12.0-12.4.4+:
1. **Load-time `dlopen` / `LoadLibrary` failures:** Calling any `#if defined(XPLM400..440)` function creates a hard external link that prevents X-Plane 11 (or older XP12) from loading your `.xpl` before `XPluginStart()` ever runs.
2. **Global `structSize` ABI inflation:** Defining `-DXPLM440=1` grows structs like `XPLMCreateWindow_t` and `XPLMWeatherInfo_t` in place across every translation unit, breaking legacy callers that pass `sizeof(params)`.

With **`XPLMDyn`**, you follow **one simple rule**:
> Compile against your minimum safe XPLM baseline (e.g. `-DXPLM301`, FlyWithLua's `-DXPLM200..400`, or ABC's `-DXPLM200..430` without `-DXPLM440`), and call newer XPLM APIs through `XPLMDyn::XPLM...(...)`.

Every function in `XPLMDyn::` **always** resolves dynamically via `XPLMFindSymbol()` inside C++11 `inline` function-local `static` caches -- even when your build defines `-DXPLM400=1` through `-DXPLM430=1` -- guaranteeing zero `XPLM301+` hard links in your `.xpl`.

---

## Quick Start

```cpp
#include "contrib/XPLMDyn/xplm_dyn.h" // Umbrella (or include individual module headers)

// 1. Cached runtime version & tier checks:
if (XPLMDyn::Has400() && XPLMDyn::Has_XPLMCountDataRefs()) {
    int total = XPLMDyn::XPLMCountDataRefs();
    XPLMDyn::XPLMDataRefInfo_t info;
    if (XPLMDyn::GetDataRefInfoSafe(someRef, &info)) {
        // info.name, info.type, info.writable, info.owner
    }
}

// 2. Version-safe weather across XP 12.0 (400), 12.1.4+ (420), and 12.4.4+ (440):
if (XPLMDyn::Has_XPLMGetWeatherAtLocation()) {
    XPLMDyn::XPLMWeatherInfo_t_440 wx{};
    XPLMDyn::InitWeatherInfo(&wx); // Sets exact structSize for the active X-Plane host!
    if (XPLMDyn::XPLMGetWeatherAtLocation(lat, lon, alt_m, &wx)) {
        float tempC = wx.temperature_alt;
        if (XPLMDyn::Has420()) { float tropo = wx.troposphere_alt; }
        if (XPLMDyn::Has440()) { float snow  = wx.snow_coverage_pct; }
    }
}

// 3. XPLM 440 plugin self-reload (without -DXPLM440):
if (XPLMDyn::Has_XPLMReloadThisPlugin()) {
    XPLMDyn::XPLMReloadThisPlugin(0);
}
```

---

## Modular Header Map (`160+` Dynamic XPLM APIs)

Include `contrib/XPLMDyn/xplm_dyn.h` for everything, or include only the modules you need:

| Header | XPLM Tiers | Coverage |
| :--- | :--- | :--- |
| `xplm_dyn_core.h` | Core + `420`/`440` | `XPlaneVersion()`, `XPLMVersion()`, `XPlaneInternalVersion()`, `Has301()`..`Has440()`, `HasSafePanelGraphics()`, `XPLMDefs` 420/440 enums & `XPLMFixedString150_t` |
| `xplm_dyn_data_access.h` | `400` | `XPLMCountDataRefs`, `XPLMGetDataRefsByIndex`, `XPLMGetDataRefInfo`, `GetDataRefInfoSafe` (`3` APIs) |
| `xplm_dyn_weather.h` | `400`/`420`/`440` | All `8` Weather APIs + versioned `XPLMWeatherInfo_t_400` / `_420` / `_440` + `WeatherInfoStructSize()` / `InitWeatherInfo()` |
| `xplm_dyn_navigation.h` | `410` | All `13` FMS Flight Plan APIs + `XPLMNavFlightPlan` |
| `xplm_dyn_plugin.h` | `301`-`440` | `XPLM_MSG_*` constants (`109`-`116`) + `XPLMReloadThisPlugin` (`1` API) |
| `xplm_dyn_utilities.h` | `400`/`440` | `xplm_Language_Ukrainian`, `XPLMProLicenseStatus`, `XPLMGetProLicenseStatus` (`1` API) |
| `xplm_dyn_display.h` | `301`-`440` | All `37` VR / ModifierKeys / Browser / Avionics APIs + versioned `XPLMCreateWindow_t_301`/`440`, `XPLMCustomizeAvionics_t_400`/`410`/`440`, `XPLMCreateAvionics_t_410`/`440` + `XPLMCreateWindowEx` |
| `xplm_dyn_sound.h` | `400` | All `7` PCM bus & 3D spatial audio APIs (+ `XPLMGetFMODStudio`/`ChannelGroup` when `_FMOD_COMMON_H` is defined) |
| `xplm_dyn_instance.h` | `420`/`440` | `XPLMDrawInfoDouble_t`, `XPLMCoordinateSpace_t`, `XPLMCreateInstance_t`, all `4` Instance APIs |
| `xplm_dyn_planes.h` | `430` | `XPLMInitResult`, `XPLMInitFlight`, `XPLMUpdateFlight` (`2` APIs) |
| `xplm_dyn_panel_graphics.h` | `440` | Auto-generated from `XPLMPanelGraphics.h`: all `34` types/enums + all `83` Panel Graphics APIs (regenerate via `tools/gen_panel_graphics.py`) |

### Optional Per-Module Opt-Out Macros
Define any of `XPLMDYN_DISABLE_DATA_ACCESS`, `XPLMDYN_DISABLE_WEATHER`, `XPLMDYN_DISABLE_NAVIGATION`, `XPLMDYN_DISABLE_PLUGIN`, `XPLMDYN_DISABLE_UTILITIES`, `XPLMDYN_DISABLE_DISPLAY`, `XPLMDYN_DISABLE_SOUND`, `XPLMDYN_DISABLE_INSTANCE`, `XPLMDYN_DISABLE_PLANES`, or `XPLMDYN_DISABLE_PANEL_GRAPHICS` before `#include "contrib/XPLMDyn/xplm_dyn.h"`.

### Accessor Convention
Every wrapped function `XPLMFoo` exposes three inline entry points inside `namespace XPLMDyn`:
- `XPLMDyn::Has_XPLMFoo()` -- cached `bool` capability check (use before allocating buffers or populating out-structs).
- `XPLMDyn::Get_XPLMFoo()` -- cached typed function pointer (`nullptr` if unavailable on host X-Plane).
- `XPLMDyn::XPLMFoo(...)` -- safe wrapper that calls through the cached pointer (no-op / safe sentinel return if unavailable).

### Important Usage Notes & Requirements
- **Language & Baseline Floor:** Header-only **C++11+** (not plain C); assumes a baseline floor of `XPLM300` (X-Plane 11.10+) and dynamically wraps all `161` official APIs introduced in `XPLM 301` through `XPLM 440` (`XPLMDYN_MAX_SDK_VERSION == 440`, verified against official **`XPSDK 4.4.0-r2`**).
- **Lifecycle Rule:** Do not call `XPLMDyn::...` inside a C++ global static constructor before `XPluginStart()` -- XPLM symbol resolution and `XPLMGetVersions()` are only valid once X-Plane enters `XPluginStart()`.
- **Pure XPLM (Zero OS Dependencies):** Functions like `XPLMDyn::XPLMGetModifierKeys()` resolve the pure `XPLM 440` symbol without pulling in platform OS libraries (unlike `ImgWindow::GetModifierKeys()`, which adds macOS/Windows XP11 fallbacks). Check `Has_XPLMGetModifierKeys()` on older X-Plane builds.
- **Note on `XPLMCustomizeAvionics_t`:** Unlike `XPLMWeatherInfo_t`, `XPLMCreateWindow_t`, and `XPLMCreateAvionics_t` (which are strictly append-only across tiers), Laminar inserted 9 callbacks *before* `refcon` in `XPLMCustomizeAvionics_t` in `XPLM 410`. Use `XPLMCustomizeAvionics_t_400` when `!Has410()` and `XPLMCustomizeAvionics_t_410` / `_440` when `Has410()`.

---

## Verification & Compatibility
Verified warning-clean under strict Clang (`-std=c++11` and `-std=c++17`, `-Wall -Wextra -Wpedantic -Wshadow -Wunused-parameter -Wsign-conversion -Wfloat-equal -Werror`) with compile-time `static_assert(sizeof/offsetof)` ABI parity against official **`XPSDK 4.4.0-r2`** and `nm -u` zero-`dlopen` link checks across:
- Legacy XP11 `SDK 3.x` headers (`XPLM301` only)
- Official `XPSDK 4.4.0-r2` with `-DXPLM301` only
- Official `XPSDK 4.4.0-r2` with `-DXPLM200..400` (`FlyWithLua` baseline)
- Official `XPSDK 4.4.0-r2` with `-DXPLM200..430` + `using namespace std;` + Windows `min`/`max` macros (`ABC` baseline)
- Official `XPSDK 4.4.0-r2` with full `-DXPLM200..440` + pre-included `XPLMWeather.h`, `XPLMSound.h`, `XPLMPanelGraphics.h`
