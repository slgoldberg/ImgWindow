# Third-Party & Community Offerings in ImgWindow (`contrib/`)

Welcome to the `contrib/` directory of **ImgWindow**.

`ImgWindow/contrib/` is `ImgWindow`'s general **community third-party container** -- an open home for optional, community-contributed libraries, packages, and add-ons that work alongside `ImgWindow`, enhance ImGui development, or both.

* **`contrib.h` (Community Umbrella Header):** Pulls in all bundled packages inside `contrib/` (via `contrib/includes.h`).
* **`contrib/ImGee/` (Inaugural Flagship Toolkit, via `contrib/imgee.h`):** Houses **[ImGee](https://github.com/slgoldberg/ImGee)** (`v1.7.0` staging, [`slgoldberg/ImGee`](https://github.com/slgoldberg/ImGee) -- live visual catalog at [slgoldberg.github.io/ImGee](https://slgoldberg.github.io/ImGee/) & live browser playground at [slgoldberg.github.io/ImGee/playground](https://slgoldberg.github.io/ImGee/playground/)), a 100% generic, standalone ImGui UI toolkit bundled here as a git submodule for `ImgWindow` users out of the box.
* **`contrib/ImgWindowChrome.h` (Layer-3 Unified Window Chrome Glue):** Opt-in header connecting Layer 1 (`ImgWindow` anchoring, two-baseline scaling, `[Fit]`/Undo, `DeferPositioningMode`, drag state) with Layer 2 (`ImGee::WindowChrome` Level-1 Panel & Level-2 `[⚙]` Configurator) -- usable both via composition (`ImgWindowChrome::MakeHost` / `ApplyActions`) and via turnkey inheritance (`class MyPanel : public ImgChromeWindow`).
* **`contrib/ImgOverlayWindow.h` (Layer-3 Passive 2D HUD Overlay Host):** Opt-in zero-chrome `xplm_WindowLayerFlightOverlay` subclass hosting a per-plugin `ImGee::OverlayCanvas` (callout bubbles, HUD labels, rounded glass pills) with automatic monitor-resize sync, VR-safe `SetVisible()`, `0`-draw-call idle skip, off-frame-safe `MeasureBubble()`, and `XPLMGetScreenSize()` pixel <-> boxel conversion across 100%/150%/200% UI scaling.
* **`contrib/ImgDocWindow.h` (Turnkey In-Simulator Markdown Manual Window):** Single-include `ImgWindow` subclass hosting `ImGee::DocumentViewer` with TOC jumper, live `Ctrl+F` search, companion PDF button, zoom/theme persistence hooks, and automatic disk mtime hot-reloading.
* **`contrib/DynaXPLM/` (Header-Only Runtime Linker for the X-Plane SDK, via `contrib/DynaXPLM/DynaXPLM.h`):** Clean vendored snapshot of standalone [`slgoldberg/DynaXPLM`](https://github.com/slgoldberg/DynaXPLM) (`v1.0.0`, `161` APIs across `XPLM 301`-`440`, verified against official `X-Plane/xpsdk` `xpsdk_4.4.0-r2`) -- pure header-only C++11 with zero `ImgWindow`/ImGui dependency, `dyna::XPLM...(...)` short namespace, lazy `XPLMFindSymbol()` caching, and version-adaptive `Init*()` helpers (`XPLMWeatherInfo_t`, `XPLMCreateWindow_t`, `XPLMCustomizeAvionics_t`, `XPLMCreateAvionics_t`) so plugins stay backward-compatible with XP11 / older XP12 without defining `-DXPLM440`. See [contrib/DynaXPLM/README.md](DynaXPLM/README.md).
* **Future Community Packages (`contrib/<PackageName>/`):** Third-party developers are welcome to submit independent packages under `contrib/` without coupling them to `ImgWindow` core or `ImGee`.

---

## 🎯 Why ImGee? (From Debug Menus to Polished End-User Interfaces)

Pure ImGui is fundamentally an engine designed for game-dev debug menus and developer panels. When developers and plugin authors build user-facing tools with it, they immediately hit friction:

* **Tooltips follow the mouse, flicker, and fall off the screen** when moving near window edges.
* **Help text in tooltips is limited to plain ASCII strings** without headers, bullet lists, bold emphasis, or documentation links.
* **Toggles are clunky checkboxes** rather than tactile pill and rocker switches with clear dual-state affordances.
* **Sliders and combos don't respond naturally to the mouse scroll-wheel**, making fine tuning feel clumsy compared to hardware dials.
* **There is no standard "revert to default" pattern**, so users hesitate to tweak settings lest they lose their calibrated values.

Look at the spectrum of common UI tasks, and how **ImGee** covers them today:

| Common UI Task | Vanilla ImGui Friction | ImGee Solution |
| :--- | :--- | :--- |
| **Interactive Help & Manuals** | `SetTooltip()` follows the mouse cursor, flickers, and clips outside window boundaries. Limited to plain ASCII strings, and building an in-app manual window takes hundreds of lines of boilerplate. | **`ImGui::DocumentViewer`, `ImgDocWindow`, `ImGui::TimedTooltip` & `ImGui::MD`**<br>Turnkey 2-row zoomable Markdown manual viewer with TOC jump pulldown, opacity/theme chrome, image lightboxes, and stationary delayed tooltips. |
| **Two-Position Switches** | Clunky `[x]` checkboxes with no visual state distinction or dual-label tooltips. | **`ImGui::ToggleButton`**<br>Animated pill and dual-rocker switches with font-relative scaling, custom palettes, and automatic dual-state tooltips (`"Off Hint", "On Hint"`). |
| **Rotary Knobs & Wheel Sliders** | Requires click-and-drag. The mouse wheel does nothing, requiring awkward custom tracking. | **`ImGui::Knob` / `MouseWheelSlider` / `MouseWheelDrag` / `MouseWheelCombo`**<br>Natural mouse-wheel stepping with configurable increments and 270-degree rotary dials. |
| **Fearless Settings Tweaking** | No standard "revert to default" pattern; users hesitate to adjust complex tuning parameters. | **`ImGui::AdjustItemOnMouseWheel` & Reset Chasers**<br>Inline 1-click restore-to-default icon chaser with instant undo history. |
| **One-Click Clipboard Copying** | Requires manual clipboard handling, lacks transient visual feedback, and twitches layout. | **`ImGui::CopyButton` & `CopyLastItemButton`**<br>Procedural vector icons (clipboard & checkmark), 1.5s feedback, anti-twitch sizing, and automatic chaser extraction from InputText. |
| **Interactive Data Tables** | Tables require dozens of manual `TableSetupColumn` / `TableHeadersRow` lines, manual sort callbacks, and custom sizing persistence. | **`ImGui::MD` CommonMark Tables**<br>Standard GFM table syntax with tristate column sorting, divider drag resizing, right-border width grip, A/B toggle memory, and 2-tier comment persistence (`<!-- table-preset: ... -->` / `<!-- table-state: ... -->`). |
| **Universal Vector Icons & Glyphs** | Missing glyph diamond boxes (`?`) when font atlases omit extended Unicode blocks (e.g. `↺`, `▲`, `▼`, `✓`, `⚙`). | **`ImGui::Icon` & Procedural Engine**<br>Zero-texture, zero-font procedural vector icon engine. Markdown `<icon ...>`, emoji shortcodes (`:gear:`), fallback link macros (`#[^](ICON_CARET_UP)`), and automatic raw Unicode glyph rescue. |
| **External Docs & Web Links** | Raw text URLs or awkward styled buttons with default arrow cursors. | **`ImGui::ButtonLink`, `TextLink`, `MenuItemLink`**<br>Native OS hand cursors (`ImGuiMouseCursor_Hand`), hover underlines, and one-click browser launch via `XPLMOpenURL`. |


---

## 🚀 Quick Start: `#include "contrib/imgee.h"` (or `#include "contrib.h"`)

Using ImGee (or the full `contrib/` container) requires zero setup or CMake changes:

```cpp
// Include strictly the ImGee UI toolkit:
#include "contrib/imgee.h"

// (Or include ImgWindow's community umbrella header for all contrib/ packages):
// #include "contrib.h"
```

*(Note: `contrib/ImGee` is bundled as a git submodule inside `ImgWindow`. Make sure your repository was cloned or updated with `git submodule update --init --recursive` so `contrib/ImGee/` is populated on disk.)*

> [!IMPORTANT]
> **macOS Developers: Enable OS Clipboard (`IMGUI_ENABLE_OSX_DEFAULT_CLIPBOARD_FUNCTIONS`)**  
> To enable one-click clipboard copying (`[Copy]` in code blocks) and text selection shortcuts (`Cmd+C`/`Cmd+V`) on macOS:
> 1. Add `#define IMGUI_ENABLE_OSX_DEFAULT_CLIPBOARD_FUNCTIONS` to your `imconfig.h` (or pass it as a compiler flag).
> 2. Link `-framework ApplicationServices` in your project linker flags.  
> *(On Windows, clipboard works out of the box via `user32.lib`. On Linux, provide `MarkdownConfig::setClipboardTextFn` or set `ImGui::GetPlatformIO().Platform_SetClipboardTextFn`.)*

All widgets and extensions immediately feel like native ImGui:

```cpp
// 1. Cockpit widgets live directly in ImGui:::
static bool s_HudActive = true;
ImGui::ToggleButton("HUD Active", &s_HudActive);

static float s_Brightness = 0.85f;
ImGui::MouseWheelSlider("Brightness", &s_Brightness, 0.0f, 1.0f, "%.0f%%");

// 2. Extensions mirror standard ImGui text & tooltip vocabulary:
ImGui::Markdown::Text("# Flight Deck\nTelemetry is **active**.");
ImGui::TimedTooltip::Text("Hover-delayed stationary tooltip.");
```

> [!TIP]
> **Forgiving Aliases ("It Just Works")**  
> Don't sweat memorizing rigid namespace rules. The library includes transparent aliases so whatever you intuitively reach for compiles cleanly:
> * Prefer brevity? **`ImGui::MD::Text(...)`** is an official shorthand alias for **`ImGui::Markdown::Text(...)`**.
> * Prefer root access? **`ImGui::TextMD(...)`** and **`ImGui::TextMarkdown(...)`** work directly under `ImGui::`.
> * Combining tooltips and markdown? **`ImGui::TimedTooltip::MD::Text`** and **`ImGui::MD::TimedTooltip::Text`** work identically.
> * Want to skip `ImGui::` completely? `#define IMGEE_ENABLE_GLOBAL_NAMESPACES` before including `contrib/imgee.h` (or `contrib.h`) to use `Markdown::`, `MD::`, and `TimedTooltip::` directly in the global scope.

---

## Ecosystem Organization: Multi-Package Container Architecture

The `contrib/` directory serves as an extensible **community container** for ImGui enhancements. Its flagship suite is **`ImGee`**, a general-purpose modern ergonomic UI toolkit for ImGui (battle-tested across desktop tools and X-Plane plugin interfaces).

```
ImgWindow/
├── contrib.h                              # Community umbrella header (-> contrib/includes.h)
└── contrib/
    ├── includes.h                         # Level-1 Container Switchboard (cascades to packages)
    ├── imgee.h                            # Convenience forwarder strictly for ImGee (-> ImGee/imgee.h)
    ├── imgee_demo.h                       # Opt-in 8-tab interactive showcase forwarder (-> ImGee/imgee_demo.h)
    ├── ImgDocWindow.h                     # Optional turnkey X-Plane manual window subclassing ImgWindow
    ├── ImgOverlayWindow.h                 # Optional Layer-3 passive 2D FlightOverlay HUD host (OverlayCanvas)
    ├── ImgWindowChrome.h                  # Optional Layer-3 WindowChrome glue & ImgChromeWindow base class
    │
    ├── ImGee/                             # Package 1: ImGee Modern Ergonomic UI Toolkit (v1.7.0)
    │   ├── imgee.h                        # Canonical ImGee master header & IMGEE_* switches
    │   ├── imgee_demo.h                   # Opt-in 8-tab interactive showcase (ShowImGeeDemoWindow/Content)
    │   ├── imgee-global.h                 # Opt-in global namespace aliases
    │   ├── docs/                          # Visual Dashboard (index.html), User Guide & UX Manifesto (MD + PDF)
    │   ├── extensions/                    # Subsystems (Typography, Markdown, TimedTooltip, Viewport, DocViewer)
    │   ├── widgets/                       # Immediate-mode controls, Menu Strips, file dialogs & vector icons
    │   └── themes/                        # Curated color palettes (Charcoal, Rusty, Paper Light)
    │
    ├── DynaXPLM/                          # Package 2: Header-Only Runtime Linker for X-Plane SDK (301-440)
    │   ├── DynaXPLM.h                     # Single-include umbrella (dyna::XPLM... / DynaXPLM::XPLM...)
    │   ├── dyna_XPLM*.h                   # 11 modular headers mirroring Laminar's XPLM*.h names 1-to-1
    │   ├── tests/test_dyna_xplm.cpp       # Compile-time ABI parity + mock-runtime unit tests
    │   ├── tools/gen_panel_graphics.py    # Dev-time generator for dyna_XPLMPanelGraphics.h
    │   └── README.md                      # Quick start & module map
    │
    ├── extensions/                        # Backward-Compatible Forwarding Headers
    └── widgets/                           # Backward-Compatible Forwarding Headers
```

### 1. ImGee Suite (`contrib/ImGee/`)
The complete modern ergonomic UI toolkit for ImGui. Browse all 20 headers visually on the **[ImGee Visual Dashboard](https://slgoldberg.github.io/ImGee/)**, or see **[ImGee User Guide](https://github.com/slgoldberg/ImGee/blob/master/docs/ImGee_User_Guide.md)** and **[ImGee README](https://github.com/slgoldberg/ImGee/blob/master/README.md)**.

### 2. Turnkey X-Plane Manual Window (`contrib/ImgDocWindow.h`)
Want a complete in-sim Markdown User Guide window (with a 20px full-width Row-1 title/drag bar, `1.0x` zoom/TOC/opacity/theme header chrome, proportional X-Plane window scaling, Pop-Out/VR transitions, and automatic plugin-relative image/file lookup) while keeping core `ImgWindow.h` 100% decoupled? Include `contrib/ImgDocWindow.h`:

```cpp
#include "contrib/ImgDocWindow.h"

auto manual = std::make_unique<ImgDocWindow>("My Plugin -- User Guide");
manual->LoadMarkdownFile("docs/User_Guide.md");   // Resolves relative to your plugin folder!
manual->SetCompanionPdfPath("docs/User_Guide.pdf");
manual->SetVisible(true);
```

### 3. Zero-Breakage Forwarding Shims (`contrib/extensions/`, `contrib/widgets/`)
To guarantee 100% backward compatibility for existing code and downstream CI pipelines, thin forwarding headers remain in `contrib/extensions/` and `contrib/widgets/`, routing cleanly to their canonical locations in `contrib/ImGee/`.

---

## ⚙️ Configuration Reference: Opt-Out Flags

> [!NOTE]
> **Core ImgWindow is 100% Opt-In:** Neither `ImgWindow.h` nor `ImgWindow.cpp` includes anything from `contrib/`. If your plugin only uses core windowing, simply `#include "ImgWindow.h"` -- zero contrib code is compiled, and no disable macros are needed.
>
> The opt-out flags below apply only when you explicitly include `contrib.h` (or `contrib/imgee.h`) and want to selectively exclude specific features or subsystems.

### Tier 1: Suite Toggles
* **`IMGEE_DISABLE_ALL`** (or `CONTRIB_IMGEE_DISABLE_ALL`): Disables the entire ImGee suite when including container headers.
* **`CONTRIB_DISABLE_ALL`** *(Legacy)*: Legacy global kill-switch retained in container headers for backward compatibility.

### Tier 2: ImGee Feature & Subsystem Toggles
Uncomment or pass any of these macros to selectively exclude individual ImGee subsystems or widgets:

| Canonical Macro Directive | Legacy Alias | Description |
| :--- | :--- | :--- |
| **`IMGEE_DISABLE_EXTENSIONS`** | `CONTRIB_DISABLE_EXTENSIONS` | Excludes all extensions (`Typography`, `Markdown`, `TimedTooltip`). |
| **`IMGEE_DISABLE_WIDGETS`** | `CONTRIB_DISABLE_WIDGETS` | Excludes all contributed widgets in `widgets/`. |
| **`IMGEE_DISABLE_ICONS`** | `CONTRIB_DISABLE_ICONS` | Excludes procedural vector icon engine and `ImGui::Icon`. |
| **`IMGEE_DISABLE_ICON_BUTTON`** | `CONTRIB_DISABLE_ICON_BUTTON` | Excludes `IconButton` and `ButtonIcon` push buttons. |
| **`IMGEE_DISABLE_TYPOGRAPHY`** | `CONTRIB_DISABLE_TYPOGRAPHY` | Excludes `ImFontRole` and `ImGui::StyledText`. |
| **`IMGEE_DISABLE_MARKDOWN`** | `CONTRIB_DISABLE_MARKDOWN` | Excludes Markdown parser, GFM tables, and callouts. |
| **`IMGEE_DISABLE_TIMED_TOOLTIP`** | `CONTRIB_DISABLE_TIMED_TOOLTIP` | Excludes stationary delayed tooltip engine. |
| **`IMGEE_DISABLE_ZOOMABLE_VIEWPORT`** | `CONTRIB_DISABLE_ZOOMABLE_VIEWPORT` | Excludes zoomable child viewport container (`BeginZoomedViewport`). |
| **`IMGEE_DISABLE_DOC_VIEWER`** | `CONTRIB_DISABLE_DOC_VIEWER` | Excludes composite `ImGui::DocumentViewer` extension. |
| **`IMGEE_DISABLE_KNOBS`** | `CONTRIB_DISABLE_KNOBS` | Excludes rotary knobs, dials, and detents. |
| **`IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS`** | `CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS` | Excludes mouse-wheel sliders, drags, combos, and reset buttons. |
| **`IMGEE_DISABLE_BADGES`** | `CONTRIB_DISABLE_BADGES` | Excludes status badges, pills, annunciators, and keycaps. |
| **`IMGEE_DISABLE_POPUP_MENUS`** | `CONTRIB_DISABLE_POPUP_MENUS` | Excludes directional anchored popups (`AboveItem`) and pulldowns. |
| **`IMGEE_DISABLE_TOGGLE_BUTTONS`** | `CONTRIB_DISABLE_TOGGLE_BUTTONS` | Excludes animated physical toggle switches. |
| **`IMGEE_DISABLE_CLICKABLE_LINKS`** | `CONTRIB_DISABLE_CLICKABLE_LINKS` | Excludes OS hand cursor links (`ButtonLink`, `TextLink`). |
| **`IMGEE_DISABLE_SPINNERS`** | `CONTRIB_DISABLE_SPINNERS` | Excludes activity spinners and countdown timer dials. |
| **`IMGEE_ENABLE_GLOBAL_NAMESPACES`** | `CONTRIB_ENABLE_GLOBAL_NAMESPACES` | Publishes `Markdown::`, `MD::`, and `TimedTooltip::` to global scope. |

*(Note: Legacy `CONTRIB_DISABLE_*` flags are automatically mapped via an internal alias bridge in `contrib/ImGee/imgee.h` with zero build warnings.)*

---

## How to Contribute

We welcome community contributions!

1. **Contributing a New Third-Party Package (`contrib/<PackageName>/`):** If you have built a standalone library, utility, or add-on that works with `ImgWindow` or ImGui, place it in its own self-contained folder under `contrib/<PackageName>/` with a primary `.h` entry point, license header, and `README.md`.
2. **Contributing to ImGee (`contrib/ImGee/`):** To propose a new widget, theme, or extension for the **ImGee** toolkit itself, see the architecture and namespacing guidelines in **[`slgoldberg/ImGee`](https://github.com/slgoldberg/ImGee/blob/master/README.md)**.
3. **Keep Dependencies Minimal:** Header-only or clean single-file implementations with zero build-system friction are strongly preferred.
4. **Open a PR:** Submit a Pull Request against the repository with a clear description and sample screenshot or code snippet.
