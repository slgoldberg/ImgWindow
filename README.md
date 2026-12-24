# `ImgWindow v2`: ImGui wrapper for X-Plane Modern XPLM Window API with font support

The sources in this repository are shared with the greater X-Plane developer
community in the hope that it may save somebody a headache some day.

This was originally the public XSquawkBox Public (`xsb_public`) repository, which contained several components, including `ImgWindow` and its dependencies. But it has been heavily expanded to add some critically important improvements for using **ImGui** in C++ X-Plane plugins. 

Here are the major additions to the framework since it was forked:
---

+ **Full support for major ImGui API changes** (while keeping ImGui v1.8x compatibility):
  
  - **`ImGui v1.90` Keyboard event processing:**<br>
  This is a completely transparent rewrite under the hood. XPLM Window API's keyboard handling remains identical from your plugin's perspective, but it fully supports ImGui's v1.90 keyboard IO refactor. You still get full "editing shortcuts" (Ctrl+C/V, Shift+arrow selections) working perfectly across Windows, Linux, and macOS.
  
    * **Hardware Modifier Key Synchronization (`ImgWindow::GetModifierKeys()`, v2.5.1+):**<br>
      Eliminates the long-standing XPLM "sticky Shift / stuck Ctrl" bug across all platforms. Every frame, `ImgWindow` queries live modifier state via `ImgWindow::GetModifierKeys()` -- dynamically resolving X-Plane 12.4.4+'s native `XPLMGetModifierKeys()` (macOS, Windows, and Linux with zero X11 dependencies) and falling back transparently to `CGEventSourceFlagsState` (macOS) or `GetKeyState` (Windows) on older X-Plane builds -- preventing keys from remaining stuck down if key-up events are consumed by X-Plane or the OS during focus changes. Plugins can also call `ImgWindow::GetModifierKeys(&isLive)` directly.
    * **Comprehensive Virtual Key Mapping:**<br>
      Provides complete mapping in `vpXPLMKeyToImGuiKey` for all X-Plane virtual keys (equals, minus, letters A-Z, punctuation, numpad, F1-F12), enabling window-level hotkeys (e.g. `Cmd+=`, `Cmd+-`, `Ctrl+Z`, `Ctrl+F`) to work reliably.
    * **Window-Level Keyboard Focus Management:**<br>
      Adds opt-in `SetCaptureKeyboardOnMouseFocus()` (disabled by default so windows do not steal simulator hotkeys unless explicitly requested), `SetExplicitKeyboardFocus()`, and auto-release on Escape back to X-Plane.
  
    * _**Note:**_<br>
	_The "legacy" keyboard processing logic is **still supported** in `ImgWindow` for ImGui v1.8x! The framework **automatically** detects which version of ImGui you are using (based on `imgui.h` defining it in `IMGUI_VERSION_NUM`). As long as your version of ImGui contains this definition, and sets it correctly, `ImgWindow` will still support it with no changes needed vis-à-vis the original `ImgWindow` repository!_

> [!IMPORTANT]
> **Enabling Operating System Clipboard Integration (macOS / Linux / Windows):**  
> To ensure clipboard copy/paste works seamlessly with the host OS clipboard (outside of X-Plane into TextEdit, browser, or IDE):
> * **macOS (`APL=1` / `__APPLE__`):** You **MUST** define `#define IMGUI_ENABLE_OSX_DEFAULT_CLIPBOARD_FUNCTIONS` in your `imconfig.h` (or pass `-DIMGUI_ENABLE_OSX_DEFAULT_CLIPBOARD_FUNCTIONS` in your build flags) and link `-framework ApplicationServices`. Upstream ImGui disables the macOS OS clipboard by default unless this macro is explicitly defined!
> * **Windows (`IBM=1` / `_WIN32`):** OS clipboard works out of the box via ImGui's built-in Win32 implementation (`user32.lib`).
> * **Linux (`LIN=1` / `__linux__`):** Upstream ImGui does not provide an out-of-the-box X11 clipboard implementation. Provide a clipboard callback via `ImGui::GetPlatformIO().Platform_SetClipboardTextFn` or `MarkdownConfig::setClipboardTextFn`.
  
  - **`ImGui v1.92` Font Atlas changes & Panel Graphics Dynamic Lifecycle (v2.6.0+):**<br>
  The new `ImFontAtlas` features (like dynamic glyph/size loading) are fully supported. Crucially, the `ImgFontAtlas` wrapper painstakingly preserves the _exact_ same "shared atlas" semantics that earlier versions used. You can still construct a single shared atlas at plugin-enable time, and `ImgWindow` synchronizes `ImTextureData` creation, updates, and multi-cycle deferred destruction across all open windows on both OpenGL and Panel Graphics.
  
    _**N.B.:** We did this so your code shouldn't have to change at all. We intentionally hide ImGui's new per-window atlas management (which would needlessly complicate 98% of X-Plane plugins). ImgWindow just auto-detects your ImGui version at compile time and does the heavy lifting for you._

+ **A universal, dynamic "Panel Graphics Bridge":**<br>
  Across **all** supported ImGui versions (legacy v1.7x/v1.8x, interim v1.90 -- v1.91, and modern v1.92 -- v1.93+), you can take full advantage of the modern X-Plane 12.4.4+ **Panel Graphics API** (Vulkan/Metal) _without_ forcing your plugin to require `XPLM440=1` or upgrading your bundled ImGui dependency!
  
> [!NOTE]
> Define `IMGWINDOW_USE_PANEL_GRAPHICS` in your build to enable the **Universal Dynamic Bridge** (powered by bundled `contrib/DynaXPLM/`): `ImgWindow` renders via native Vulkan/Metal Panel Graphics on XP 12.4.4+ and automatically falls back to OpenGL on XP 11.10 through XP 12.4.3 -- with any X-Plane SDK (`3.0.1` through `4.4.0+`) and zero `XPLM400+` load-time imports. `ImgWindow` itself is immune even if another part of your build defines `XPLM440=1` (though your own non-ImgWindow code still shouldn't define `XPLM440=1` if you want XP11 / older XP12 compatibility). Read the [Panel Graphics Migration Guide](docs/Panel-Graphics-Migration.md) for the full details.

+ **Right-drag window moving & drag state detection:**<br>
An opt-in feature allowing the framework to move in-simulator windows automatically if the user right-clicks and drags anywhere on the window (saving them from hunting for a tiny drag region). Callers can also query `IsWindowMoving()` during their `buildInterface()` loop to detect when the user is actively dragging or resizing the window (e.g. to pause heavy computations or graph updates during movement).

+ **Cursor invalidation on blur:**<br>
Automatically invalidates the cursor position when the window loses focus, ensuring it updates correctly when the user clicks back in.

+ **Background Window Hover Freeze & Blur Safety (v2.5+):**<br>
Prevents phantom clicks and hover flickering when X-Plane is unfocused in the background (e.g. while interacting with charts, web browsers, or Discord on a secondary display). `ImgWindow` automatically detects when the simulator loses OS-level application focus and freezes mouse hover and cursor state transitions. Plugins that intentionally require active background cursor interaction can selectively opt out via `SetAllowBackgroundHover(true)`.

+ **Multi-Monitor Default Placement & OpenGL Modal Compatibility (v2.5+):**<br>
`WindowGeometry::Centered`, `Sanitize`, and `ClampGeometryToScreen` now target individual monitors (defaulting to X-Plane's Main Monitor containing `(0, 0)` instead of straddling two displays, with top menu-bar clearance reserved only on the Main Monitor), alongside `GetMainMonitorBoundsGlobal()`, `FromMainMonitorTopLeft()`, and opt-in `SetSpanMonitorsForCentering(true)`. Also updates the OpenGL fallback renderer to honor `pcmd->IdxOffset` so ImGui 1.92 reordered modal dim overlays render cleanly on X-Plane 11 and pre-12.4.4 X-Plane 12.

+ **Turnkey In-Simulator Documentation Windows (`ImgDocWindow.h`, v2.5+ / v2.6+):**<br>
Single-include drop-in window class (`contrib/ImgDocWindow.h`) combining `ImgWindow` with `ImGee::DocumentViewer` to deliver searchable, table-of-contents navigated, zoomable, thematic documentation windows with a clean 20px full-width Row-1 title/drag bar (close button, centered title, drag strip, and 2D Pop-Out button automatically hidden in VR) -- supporting in-sim floating, native OS pop-out windows, and VR mode out of the box.

+ **VR Wand Ergonomics, Voluntary Focus Release & Deferred Commands (v2.6.0+):**<br>
  - **`IsUsingVrMouse()` / `IsUsingVrWand()`**: Distinguish X-Plane's VR 3D Mouse Cursor (`sim/graphics/VR/using_3d_mouse`) from VR hand-controller laser wands, scoping the `0.06s` thumbstick wheel cadence gate (`SetDefaultVrWheelRepeatInterval` / `SetVrWheelRepeatInterval`), `18px` oblique drag threshold, and auto-wired `0.40s` `ImGee` discrete picker ratchet strictly to VR wands while preserving crisp 1:1 desktop/VR-mouse feel.
  - **VR Hover & Click Hardening**: Uniform `0.08s` idle cursor-leave watchdog, `#2702` `TouchScreen` click trickle so `AllowOverlap` tabs respond on the first wand click, and voluntary keyboard-focus release guarding (fixing the 2-click bug after `InputText` in both 2D and VR).
  - **`ImgWindow::DeferCommand(XPLMCommandRef)`**: Safely queue X-Plane commands from inside `buildInterface()` onto the `BeforeFlightModel` flight loop alongside `SafeDelete()`.
  - **Automatic `contrib/imgee.h` Bridges**: Automatically wires four host hooks out of the box -- dynamic OS cursor fallback (`SetDynamicCursorQueryCallback`), `TimedTooltip` suppression while dragging/resizing (`SetHostWindowMovingCallback`), the `0.40s` VR discrete picker ratchet (`SetDiscreteWheelMinIntervalCallback`), and VR hoverless-pointer detection (`SetHostHoverlessPointerCallback` -> `IsUsingVrWand()`).

+ **Anchored Geometry, Zero-Drift Scaling, `DynaXPLM v1.0.1` & Managed Chrome/Overlays (v2.7.0-v2.7.2):**<br>
  - **Vendored `contrib/DynaXPLM/` (`v1.0.1`) & `-DXPLM440` Immunity**: Ships a clean, header-only vendored snapshot of [`slgoldberg/DynaXPLM`](https://github.com/slgoldberg/DynaXPLM) (`162` XPLM `301`-`440` APIs under `dyna::XPLM...()`, including `XPLMReturnString`) powering `ImgWindow`'s Panel Graphics bridge and OpenGL fallback -- keeping `ImgWindow` 100% XP11-XP12 compatible even when `-DXPLM440` is defined elsewhere in a build.
  - **Out-of-Bounds Drag Tracking (v2.7.1+)**: Keeps sliders, scrollbars, and drag controls smoothly tracking even when the pointer drags past the X-Plane window boundary without dropping capture.
  - **Anchor-Preserving Resizing & Two-Baseline Zoom (`WindowAnchor`, `ResizeAnchored()`, `FitToBaselineOrUndo()`)**: Pin any of 9 named anchors (or arbitrary `(x, y)` pivots) across In-Sim 2D, Popped-Out OS (macOS `+Y` up & Win/Linux `+Y` down), and VR; resizable windows clamp each axis independently against monitor ceilings while tracking per-axis manual-resize baselines with zero cumulative zoom drift, plus 1-click `[Fit]` / Undo.
  - **Drag Hooks, Monitor Queries & Safe Pop-Out Transitions**: `IsBeingDragged()` + `onMoveStart()`/`onMoveDrag()`/`onMoveEnd(bool)`, negative-coordinate-safe `GetMonitorBoundsForWindow()` / `GetAnchorMonitorFraction()`, crash-safe `DeferPositioningMode()` (last-write-wins Pop-Out/Pop-In from inside `buildInterface()`), `ShouldDebounceZoomResize()`, and VR-exit 2D geometry restoration in `moveForVR()`.
  - **Opt-In Layer-3 Managed Chrome & Passive HUD Overlays**: [`contrib/ImgWindowChrome.h`](contrib/ImgWindowChrome.h) (composable glue + turnkey `ImgChromeWindow` for `ImGee::WindowChrome`) and [`contrib/ImgOverlayWindow.h`](contrib/ImgOverlayWindow.h) (zero-chrome passive `xplm_WindowLayerFlightOverlay` host for `ImGee::OverlayCanvas` with VR-safe `SetVisible()`, dynamic Main-Monitor top menu-bar clearance, and 100%/150%/200% pixel-to-boxel scaling).

+ **Optional Per-Window Custom ImGui Cursors:**<br>
Opt-in support for dynamic ImGui mouse cursors. If enabled, the plugin can change the mouse cursor based on what ImGui is hovering over (e.g., an I-beam over text inputs, or a pointing finger over buttons). These were always part of the ImGui API, but ImgWindow used to ignore them. Now, it ensures the cursor is properly handed off between X-Plane and ImGui.

+ And more...

---

This repository is maintained by **Steven L. Goldberg (`slgoldberg`)**, and was forked from Chris Collins' original `xsb_public` repository. Going forward, this fork focuses strictly on `ImgWindow`, `ImgFontAtlas`, the `ImgPanelGraphics` bridge, and optional community extensions under `contrib/`. If you need the other legacy utility code from the original project -- specifically `WavFile` or `XOGLUtils` -- please see the original repository instead. Please submit any Pull Requests or other feedback directly on **this** repository at [https://github.com/slgoldberg/ImgWindow](https://github.com/slgoldberg/ImgWindow). **Read below** for detailed usage information, as well as an important migration guide for the **Panel Graphics** support if you are planning to enable it for your plugin.

## Licensing Note

New sources are released under the BSD 3-Clause license, following on to
the exact license terms provided for the ImgWindow and related sources
carried forward herein.

There are no other licensed dependencies included, as this repository is
solely focused on providing developers a way to use ImgWindow to bring
ImGui to XPLM Modern Windows -- and/or to the modern X-Plane **Panel Graphics
API**, available in the XPLM v4.4 SDK (starting with X-Plane v12.4.4).

## Prerequisites

Components in this library assume the availability of the X-Plane XPLM3 or
later SDK, and rely on the developer including these files within their own
build projects for any X-Plane plugins that use ImGui, which must also be
installed (compatible with ImGui v1.78 WIP through v1.93+, with native support for the new `ImFontAtlas` API in ImGui v1.92+ and `ImDrawData::CmdLists.Size` in ImGui v1.93+). Later versions may work fine, but no guarantees are made.

## Components in this Repository

* `ImgWindow` and `ImgFontAtlas` - Wrappers for the [Dear ImGui](https://github.com/ocornut/imgui) immediate mode GUI library.
* **Dynamic X-Plane 12.4.4+ Panel Graphics support** -- Define `-DIMGWINDOW_USE_PANEL_GRAPHICS` to render ImGui via native Vulkan/Metal **Panel Graphics** on X-Plane 12.4.4+ and automatically fall back to **OpenGL** on X-Plane 11.10 through 12.4.3 from a single backward-compatible binary (powered by bundled `contrib/DynaXPLM/`, with zero `XPLM400+` load-time imports). Omit `-DIMGWINDOW_USE_PANEL_GRAPHICS` to build Legacy OpenGL Only.
* `ImgPanelGraphics::` - Dynamic runtime symbol proxy namespace for zero-dependency backward compatibility (!!). Details within.
* **Modern Window Geometry & Ergonomic Constructors (v2.2+ / v2.5+)** -- Eliminates inverted Y boxel math and prevents off-screen window bugs via `WindowGeometry` and C++11 delegating constructors:
  - **Auto-Centered on Main Monitor**: `ImgWindow(width, height)` and `WindowGeometry::Centered(w, h)` auto-center cleanly on X-Plane's primary display (with optional `SetSpanMonitorsForCentering(true)` for virtual-desktop centering).
  - **Top-Left Origin**: `WindowGeometry::FromTopLeft(x, y, w, h)` and `WindowGeometry::FromMainMonitorTopLeft(dx, dy, w, h)` provide natural 2D top-left coordinates.
  - **Safe Out-of-Bounds Recovery**: `WindowGeometry::Sanitize(...)` and `ClampGeometryToScreen(...)` keep saved window coordinates visible per-monitor across disconnected displays or resolution shifts.
  - **VR-Ready**: Automatically initializes VR window geometry and aspect ratio via `XPLMSetWindowGeometryVR`.
  - **Proportional Window & Font Scaling**: `ScaleWindowGeometry(from_scale, to_scale)`, `ResizeToScale(target_scale)`, and `ConvertSizeForScale(...)` resize the X-Plane window proportionally to font zoom changes with top-left anchoring, supporting `SetUnscaledChrome(fixed_w, fixed_h)` so fixed headers, footers, or sidebars stay crisp at `1.0x`.
  - **Dynamic Decoration-Aware Top Menu Bar Clearance**: Automatically reserves top screen clearance on the Main Monitor based on window decoration style (`RoundRectangle` vs. `SelfDecorated`), keeping title bars and drag handles out from under X-Plane's top menu bar trigger zone.
* **Named Texture & In-Memory Image Service (Core `ImgWindow.h`, v2.4+)** -- Register raw RGBA pixel buffers (`ImgWindow::RegisterNamedTexture`) or compressed PNG/JPG byte arrays (`ImgWindow::RegisterMemoryImage`) into GPU textures with zero disk I/O, and draw them anywhere via `ImGui::ImageNamed(...)`.
* **Optional Community Container (`contrib/`) & Bundled ImGee UI Toolkit (`contrib/ImGee`, v1.7.2)** -- `ImgWindow/contrib/` is an open, 100% opt-in container for community add-ons (core `ImgWindow.h` never includes anything from `contrib/`):
  - **`contrib/ImgWindowChrome.h`**: Opt-in Layer-3 glue & turnkey `ImgChromeWindow` connecting `ImgWindow` anchoring/two-baseline scaling/deferred Pop-Out with `ImGee::WindowChrome` (Level-1 Panel & Level-2 `[⚙]` Configurator).
  - **`contrib/ImgOverlayWindow.h`**: Opt-in Layer-3 passive 2D `xplm_WindowLayerFlightOverlay` host for `ImGee::OverlayCanvas` (callout bubbles, HUD labels, rounded glass pills, dynamic Main-Monitor menu-bar clearance, and 100%/150%/200% screen-pixel scaling).
  - **`contrib/ImgDocWindow.h`**: Turnkey drop-in in-simulator Markdown manual window combining `ImgWindow` with `ImGee::DocumentViewer` (15x chunk virtualization, zoom-invariant scroll anchoring, live Find-in-Doc, TOC, themes, pop-out, and VR support).
  - **`contrib/DynaXPLM/` ([`slgoldberg/DynaXPLM`](https://github.com/slgoldberg/DynaXPLM), v1.0.1)**: Clean header-only vendored snapshot of the dynamic XPLM `301`-`440` runtime linker (`162` APIs via `dyna::XPLM...()`, zero `ImgWindow`/ImGui dependencies).
  - **`contrib/ImGee/` ([`slgoldberg/ImGee`](https://github.com/slgoldberg/ImGee), v1.7.2)**: Pinned Git submodule for the standalone ImGui UI toolkit -- providing unified `WindowChrome` (with Row-1 drag track), passive `OverlayCanvas` HUD callout bubbles/badges, virtualized & scroll-anchored `DocumentViewer`, stationary hover-delayed tooltips (`TimedTooltip`, with post-interaction suppression, release cooldown, VR-aware click-pinning, adaptive wrap-width & zero-jump custom cards), rich CommonMark/GFM tables & image lightboxes (`ImGui::MD`), semantic font roles (`ImFontRole`) & inline `StyledText`, procedural vector icons (`ImGui::Icon`), mouse-wheel sliders/combos/knobs with 1-click reset & undo, proportional checkboxes & animated toggles, flush/opaque viewport-clamped directional `SelectPulldown` menus & hover-latching menu strips (`BeginMenuStrip`), non-blocking file pickers with filename validation, optional root sandboxing, left-elided paths & `/` Go-to-Path navigation, curated themes (`Charcoal`, `Rusty`, `Paper Light`), and an opt-in interactive showcase (`contrib/imgee_demo.h`). Activate in one line with `#include "contrib/imgee.h"` (or `#include "contrib.h"`). Browse visually on the [ImGee Visual Dashboard](https://slgoldberg.github.io/ImGee/) (or try live in your browser at the [ImGee WebAssembly Playground](https://slgoldberg.github.io/ImGee/playground/)), or see [contrib/README.md](contrib/README.md), the [ImGee User Guide](https://github.com/slgoldberg/ImGee/blob/master/docs/ImGee_User_Guide.md), and the [ImGee UX Design Manifesto](https://github.com/slgoldberg/ImGee/blob/master/docs/ImGee_UX_Design_Manifesto.md). *(Using Python / XPPython3? See Peter Buckner's standalone [`imgee` package on PyPI](https://pypi.org/project/imgee/).)*

## No longer supported (see original repository):

* `WavFile` - Simple PCM Wavfile loader as used by XSB 1.4 onwards.
* `XOGLUtils` - an old OpenGL2 binding library for libxplanemp1.
* `XSquawkBox` support - these libraries were needed for it, but it's not
the goal of this `ImgWindow`-focused project to support `XSquawkBox` anymore.

---

## Production Status & Architecture

`ImgWindow v2` is production-ready and verified stable across **Windows, macOS (Metal), and Linux (Vulkan)**. It delivers a unified, zero-boilerplate bridge supporting native **XPLM 4.4 Panel Graphics** on modern X-Plane 12 while maintaining 100% backward compatibility with legacy **OpenGL** on earlier simulator releases.

If you maintain an existing plugin that uses `ImgWindow`, you can safely drop in this update to modernize your rendering pipeline. We continue to welcome developer feedback and contributions via the issue tracker and pull requests!

---

## 🗺️ How-To Guides ("TripTiks")

For quick, scenario-based walkthroughs with copy-pasteable CMake snippets and code:
* 🚀 **[TripTik 1: Get Started With ImgWindow](docs/how-to/Get-Started-With-ImgWindow.md)** -- The 6-step starter guide for creating your first window, command-first dispatching, and choosing your build mode.
* 🛠️ **[TripTik 2: Support Panel Graphics](docs/how-to/Support-Panel-Graphics.md)** -- The 10-minute migration checklist for updating existing v1 plugins.
* 🖼️ **[TripTik 3: Render Custom Textures](docs/how-to/Render-Custom-Textures.md)** -- Using `ImgWindow::CreateTexture()` to draw images without raw OpenGL pipeline code.
* 🎓 **[Ground School](docs/how-to/Ground-School.md)** -- Fundamental ImGui immediate-mode principles in X-Plane.

---

## Getting Started: Basic Usage Model

If you are new to the framework or building a plugin from scratch, understanding how `ImgWindow` intercepts XPLM rendering and proxies it to ImGui is crucial. 

At a high level, using the framework requires only two core components:
1. **`ImgFontAtlas`**: A shared class that manages your fonts and safely bakes the texture to the GPU. You instantiate this once for your entire plugin.
2. **`ImgWindow`**: The base class you must subclass. By overriding the `buildInterface()` method, you define your standard ImGui UI layout. The framework handles the rest -- intercepting mouse/keyboard events and generating the draw lists for X-Plane.

👉 **[Read the Basic Usage Guide](docs/Basic-Usage-Guide.md)** for a complete walkthrough of the architecture, code examples for creating your windows, and details on managing the shared font atlas.

---

## Advanced Architecture Patterns

Once your plugin begins scaling up to multiple windows, complex tooltips, and bespoke symbol fonts, you'll need a more robust architecture. We have compiled a masterclass document on advanced patterns used by large-scale production plugins.

👉 **[Read the Advanced Architecture Patterns Guide](docs/Advanced-Architecture-Patterns.md)** for detailed strategies on managing the ImGui lifecycle, `ImgFontAtlas` optimization (including FontAwesome VRAM reduction), and building smart auto-positioning widgets.

---

## Modern Panel Graphics Support (Vulkan / Metal)

`ImgWindow` features full, production-ready support for X-Plane's modern **Panel Graphics API** (introduced in the XPLM v4.4 SDK / X-Plane 12.4.4+). This allows your plugin to render UI natively through X-Plane's Vulkan/Metal graphics pipeline, bypassing legacy OpenGL completely.

The transition to native **Panel Graphics** brings substantially **improved rendering performance**, eliminates OpenGL context overhead, and **future-proofs** your plugin against the eventual deprecation of OpenGL. 

### Why Use `ImgWindow` for Panel Graphics?
* **Zero-Downtime Backward Compatibility:** With our dynamic bridge (`ImgPanelGraphics`), a single binary will run on modern Vulkan/Metal on X-Plane 12.4.4+ while seamlessly falling back to OpenGL on X-Plane 11 and earlier X-Plane 12 releases. You do **not** need to build separate plugin binaries or force users to update their simulator.
* **Internal Lifecycle & Atlas Safeguards:** The framework automatically manages the shared font atlas across multi-window environments and guards against Vulkan null-descriptor pipeline crashes.

### 🛠️ Developing with `ImgWindow` (X-Plane 12.4.4+)
Because Laminar Research relaxed earlier Panel Graphics phase restrictions in X-Plane 12.4.4, texture management under modern Vulkan/Metal now works just like legacy OpenGL: you can safely create and destroy textures directly on the main thread (including inside draw callbacks) without building custom deferred flight-loop texture queues. *(Note: constructing or destroying `ImgWindow` instances or switching Pop-Out/VR positioning modes should still be deferred outside active draw callbacks -- use `SafeDelete()` for destruction and a 1-shot flight-loop callback for window creation or mode transitions.)*

Just keep these two simple rules in mind:

1. **Use the Unified Texture API:** To abstract the complexity of supporting both Panel Graphics and the legacy OpenGL fallback, always use the unified `ImgWindow::CreateTexture()` and `ImgWindow::DeleteTexture()` wrappers instead of managing raw `GLuint` handles yourself. These are 100% safe to call synchronously on the main thread (including inside draw callbacks!).
2. **Mandatory 4-Channel RGBA Buffers:** Panel Graphics strictly requires 32-bit RGBA image buffers. Loading 3-channel RGB images will cause instant memory overrun crashes in the Vulkan driver.

👉 **[Read the Panel Graphics Migration Guide](docs/Panel-Graphics-Migration.md)** for complete CMake build configurations, step-by-step migration examples for `ImGui::Image()`, and architectural guides on avoiding invalid texture crashes.

---

## Using this repository (as a "submodule" in your own project)

This repository contains the core `ImgWindow`, `ImgFontAtlas`, and `ImgPanelGraphics` sources (headers and C++ implementations), sample font/initialization helpers in `sample-code/`, and optional community extensions under `contrib/` (such as `contrib/ImgDocWindow.h` and the pinned `contrib/ImGee` submodule, which core-only plugins do not need to populate).

This can be included as a "submodule" (see below) within your X-Plane plugin sources, along with a submodule for the latest [dear imgui](https://github.com/ocornut/imgui) sources.

This is *not* a complete, "buildable" X-Plane sample plugin, though some limited sample code is provided in the `sample-code` directory, to assist with basic configuration of a shared font atlas with custom-loaded fonts, which are actually included in the `sample-code/fonts` directory as well.

## `imgui4xp`: A full sample plugin using `ImgWindow`

For a *much* more robust project containing a full sample X-Plane plugin with C++ sources to demonstrate exactly how to set up and use `ImgWindow` and `ImGui` for the user interface, while also demonstrating how to set up `Docker` for cross-compilation and how to use `Cmake`, see Bill Good's project, **[imgui4xp](https://github.com/sparker256/imgui4xp)**.

The [imgui4xp](https://github.com/sparker256/imgui4xp) project also demonstrates how to incorporate `ImgWindow` using this repository as a **git submodule** within your own project.

For example, let's say you want to have `ImgWindow` within your own source code tree under a directory at the top-level titled, "`third-party`". If you already have a subfolder containing an older version of `ImgWindow` called, "`ImgWindow`", you can simply delete that from the project, and re-add it as a submodule:

```bash
% cd /path/to/project_sources
% git rm -rf third-party/ImgWindow             # (ONLY if it already existed!)
% git commit -m "Remove embedded ImgWindow code to replace with submodule"
```

To set up the "submodule" connection within your project:

```bash
% cd /path/to/project_sources
% git submodule add https://github.com/slgoldberg/ImgWindow third-party/ImgWindow
% git commit -m "Replace embedded ImgWindow from slgoldberg's fork"
```

**Users** of your repository will need to pull the sources into that submodule directory once they clone or fork it locally:

```bash
% cd /path/to/cloned_project        
% git submodule update --init --recursive
```

To update the submodule any time (including nested packages such as `contrib/ImGee`):

```bash
% cd /path/to/project_sources/third-party/ImgWindow
% git pull
% git submodule update --init --recursive
% cd /path/to/project_sources
% git add third-party/ImgWindow
% git commit -m "Update embedded ImgWindow from slgoldberg's fork"
```

> [!IMPORTANT]
> **Upgrading from ImgWindow v2.4.x or earlier (ImGee Users):**
> Starting with `ImgWindow v2.5.0` (`ImGee v1.1.0`), `contrib/ImGee` is bundled as a nested git submodule inside `ImgWindow`.
> * If your plugin **only uses core `ImgWindow.h`** (and never includes `contrib.h` or `contrib/imgee.h`), you do not need `contrib/ImGee` populated at all.
> * If your plugin **uses ImGee (`contrib/imgee.h` or `contrib.h`)**, run `git submodule update --init --recursive` once after pulling so Git populates `contrib/ImGee/`.

### Self-Healing Submodules in CMake (Recommended)

If your plugin build system uses CMake, you can make submodule management completely hands-off and foolproof for contributors and CI pipelines. Adding the following self-healing block to your `CMakeLists.txt` automatically detects if `ImgWindow` or nested packages like `contrib/ImGee` are uninitialized, and fetches them in the background during the CMake configure step:

```cmake
# ------------------------------------------------------------------------------
# Self-Healing Submodule Initialization (ImgWindow & ImGee)
# ------------------------------------------------------------------------------
find_package(Git QUIET)
if(GIT_FOUND)
    # Adjust path if your submodule lives in third-party/ or src/
    set(_IMGWINDOW_CHECK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ImgWindow")
    if(NOT EXISTS "${_IMGWINDOW_CHECK_DIR}")
        set(_IMGWINDOW_CHECK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/ImgWindow")
    endif()

    # Resolve enclosing git repository root (handles root or src/ CMakeLists.txt)
    set(_GIT_REPO_ROOT "")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
        set(_GIT_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../.git")
        get_filename_component(_GIT_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
    endif()

    # Case 1: ImgWindow itself is missing (fresh clone without --recursive)
    if(_GIT_REPO_ROOT AND NOT EXISTS "${_IMGWINDOW_CHECK_DIR}/ImgWindow.h")
        message(STATUS "[ImgWindow] Submodule missing -- initializing recursively...")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" submodule update --init --recursive
            WORKING_DIRECTORY "${_GIT_REPO_ROOT}"
            RESULT_VARIABLE _GIT_SUBMOD_RESULT
        )
        if(NOT _GIT_SUBMOD_RESULT EQUAL "0")
            message(WARNING "[ImgWindow] Automatic submodule update failed. Please run 'git submodule update --init --recursive' manually.")
        else()
            message(STATUS "[ImgWindow] Submodules successfully initialized!")
        endif()
    # Case 2: ImgWindow is present, but nested contrib/ImGee submodule is uninitialized.
    # Runs inside ImgWindow itself so ImGee is initialized without touching or reverting your ImgWindow checkout!
    elseif(EXISTS "${_IMGWINDOW_CHECK_DIR}/.git"
           AND EXISTS "${_IMGWINDOW_CHECK_DIR}/.gitmodules"
           AND NOT EXISTS "${_IMGWINDOW_CHECK_DIR}/contrib/ImGee/imgee.h")
        message(STATUS "[ImgWindow] contrib/ImGee submodule missing -- initializing recursively...")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" submodule update --init --recursive
            WORKING_DIRECTORY "${_IMGWINDOW_CHECK_DIR}"
            RESULT_VARIABLE _GIT_SUBMOD_RESULT
        )
        if(NOT _GIT_SUBMOD_RESULT EQUAL "0")
            message(WARNING "[ImgWindow] Automatic contrib/ImGee submodule update failed. Please run 'git -C \"${_IMGWINDOW_CHECK_DIR}\" submodule update --init --recursive' manually.")
        else()
            message(STATUS "[ImgWindow] contrib/ImGee submodule successfully initialized!")
        endif()
    endif()
endif()
```

## Contributing to this project

Pull Requests (PRs) are welcome, though it's usually better to start by contacting the owner (Steve Goldberg) via private message (PM) to the [X-Plane.org forum](https://forums.x-plane.org). Send a private message to `@slgoldberg` on that forum, and introduce yourself and explain what you're hoping to accomplish.

In general, to contribute code here, the best place to start is by "`fork`ing" this `ImgWindow` repository, which lets you make changes locally which makes it trivial for owner(s) of the forked repository to see your proposed changes even before you submit a formal Pull Request (PR).

### Forking, testing, and managing changes in advance of a Pull Request:

To create your own "`fork`" of `ImgWindow` to start the process, simply click the "**Fork**" button on the main [web page](https://github.com/slgoldberg/ImgWindow) for [`ImgWindow` at github.com](https://github.com/slgoldberg/ImgWindow), then use your favorite method to clone that locally.

Once you have your local fork, do all your work *within* that local fork. There are two paths forward from here:

1. **Standalone changes.**
If you _only_ want to make minor changes, such as fix typos or add a line or two, then make all your changes in place and push them back to your `master` branch on the upstream repository (i.e., on GitHub).
2. **Testing and iterating on changes in context with your plugin using `ImgWindow`.**
This assumes your plugin's source code defines `ImgWindow` as a "`submodule`". First, change your plugin's source project by **renaming** your `ImgWindow` directory so that it can readily be "redirected" to different targets:

```bash
% cd /path/to/plugin_project
% git mv third-party/ImgWindow third-party/ImgWindow_GITHUB
% ln -s third-party/ImgWindow_GITHUB third-party/ImgWindow
% git add third-party/ImgWindow    
% git commit -m "Add layer of indirection using symbolic link to ImgWindow"
```

Finally, for testing, you start by making changes to your `ImgWindow` clone project, within *its* source tree. Update your `third-party/ImgWindow` symbolic link to point to *this* directory where you're working on your fork:

```bash
% cd /path/to/plugin_project
% rm third-party/ImgWindow   
% ln -s /path/to/ImgWindow_fork third-party/ImgWindow
```

After you make a change locally in the `ImgWindow` fork's local files, test those changes by switching over to your **plugin**'s project repository and build and run it in X-Plane!

Once you have a final, working set of changes to `ImgWindow`:

```bash
% cd /path/to/ImgWindow_fork
% git add .       
% git commit -m "Clear descriptions since the PR will show these"
% git push
```

---

### Errata / Missing Info?

If anything is wrong or missing from this README, please either fix it and send us a PR, or let us know.

This file was last updated in *November, 2026* by Steven L. Goldberg.
