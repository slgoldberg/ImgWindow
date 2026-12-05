# ImgWindow & ImGee RFC: Anchor-Aware Window Scaling, Positioning & Unified Chrome

**Status:** Rev 2.2 -- Converged Design Doc (Incorporating `FlyWithLua v2.8.25` Field Report, ABC Transient Canvas Pattern & VR SelfDecorated Chrome Rules; No Code Changes Yet)  
**Target:** `ImgWindow v2.6.0+` & `ImGee v1.6.0+`  
**Related:** `ImgWindow::ScaleWindowGeometry`, `ResizeToScale`, `ClampGeometryToScreen`, `ApplyBoxelSizeToPoppedOutOS`, `DeferCommand`, `ImgDocWindow`, `FWLLuiGeeWindow`, `imgui4xp`, `XPPython3`/`PyGee`, and ABC (A-Better-Camera) zero-chrome widgets.

---

## 1. Why This Exists

Across `ImgWindow`, `ImGee`, `FlyWithLua`, `imgui4xp`, and ABC, four recurring windowing problems kept resurfacing independently:

1. **Zoom controls run away from the cursor:** `ImgWindow::ScaleWindowGeometry()` and `ResizeToScale()` always pin the **top-left corner** `(l, t)`. Any zoom control placed at the far right or bottom-right shifts away from the pointer mid-click (or stops a held `+`/`-` adjustment early).
2. **Bottom-anchored cockpit overlays need to grow upward:** In 2D cockpit overlays and zero-chrome status widgets (like ABC's strip/widget tiers), users park panels on a **bottom baseline** (glareshield or instrument edge) and expect content changes or zoom to grow *upward* instead of pushing the bottom edge off-screen.
3. **Edge-clamped zoom permanently squashes aspect ratio:** Scaling the current `(r - l, t - b)` incrementally means hitting a monitor edge or `maxWidth` clips one axis -- and zooming back down scales the *clipped* size, permanently distorting the window's original `W:H` ratio.
4. **Duplicated window chrome across four codebases:** `ImgDocWindow`/`imgui_doc_viewer.h`, `FWLWindowChrome.h`, `FWLLuiGeeWindow.cpp`, and `imgee_demo.h` each maintain slightly different copies of the same Theme / Glass / Opacity / Zoom / Fit / Cursor controls.

---

## 2. Core Design Rule: Strict 3-Layer Split

To avoid bloating core `ImgWindow` or breaking standalone `ImGee` consumers (`XPPython3`/`PyGee`, WASM Playground) that do not use `ImgWindow`, responsibilities divide into three clean layers:

| Layer | Owner | Dependencies | Owns |
| :--- | :--- | :--- | :--- |
| **1. Core Window Mechanism** | `ImgWindow` (Roger) | XPLM + ImGui only (zero `ImGee` coupling) | `WindowAnchor`, `ResizeAnchored`, two-baseline `ScaleWindowGeometry` & `Fit` snapshot primitives, uniform proportional edge clamping, `IsBeingDragged` / `onMove*` hooks, `GetAnchorMonitorFraction`, per-frame `DeferPositioningMode`. |
| **2. Pure-ImGui Window Chrome** | `ImGee` (Gal) | Public `imgui.h` + `ImGee` only (zero XPLM / `ImgWindow` coupling) | One canonical `ImGui::WindowChrome` renderer + plain state/action struct supporting Level 1 (Full Panel bar), Level 2 (Compact `[⚙]` Configurator popover), and later Level 3 (Micro Flipside). |
| **3. Optional Managed-Window Glue** | `ImgWindow/contrib/` (Roger) | Opt-in header/mixin alongside `ImgDocWindow` | Connects Layer 1 + Layer 2 for `ImgWindow` subclasses: neutral opaque backdrop when Glass is off/popped out, popped-out `Glass` honesty, `SetImgCursorHandling` wiring, auto-closing Configurator on drag/defocus, and `DeferPositioningMode` Pop-Out/Pop-In. |

**Policy stays in the plugin / widget / user preferences:** whether a window uses `TopLeft` or `BottomCenter`, whether a panel locks its minimum width to its chrome or collapses into a Configurator, whether drag-to-third alignment inference is active, and how settings are persisted to disk.

---

## 3. Layer 1: `ImgWindow` Core Mechanism

### 3.1 `WindowAnchor` (Arbitrary Normalized Pivot + Named Shorthands)

```cpp
struct WindowAnchor {
    float x = 0.0f; // 0.0 = Left edge, 0.5 = Horizontal center, 1.0 = Right edge
    float y = 0.0f; // 0.0 = Top edge,  0.5 = Vertical center,   1.0 = Bottom edge

    static constexpr WindowAnchor TopLeft()      { return { 0.0f, 0.0f }; }
    static constexpr WindowAnchor TopCenter()    { return { 0.5f, 0.0f }; }
    static constexpr WindowAnchor TopRight()     { return { 1.0f, 0.0f }; }
    static constexpr WindowAnchor CenterLeft()   { return { 0.0f, 0.5f }; }
    static constexpr WindowAnchor Center()       { return { 0.5f, 0.5f }; }
    static constexpr WindowAnchor CenterRight()  { return { 1.0f, 0.5f }; }
    static constexpr WindowAnchor BottomLeft()   { return { 0.0f, 1.0f }; }
    static constexpr WindowAnchor BottomCenter() { return { 0.5f, 1.0f }; }
    static constexpr WindowAnchor BottomRight()  { return { 1.0f, 1.0f }; }
};
```

- **Default:** `WindowAnchor::TopLeft()` `(0.0f, 0.0f)` -- 100% backwards-compatible with every existing `ImgWindow` subclass.
- Named shorthands cover 95% of call sites cleanly; raw normalized `(x, y)` floats allow arbitrary pivots without changing the API later.

### 3.2 Resting Anchor, `ResizeAnchored`, and Per-Call Override

```cpp
void         SetWindowAnchor(WindowAnchor anchor);
WindowAnchor GetWindowAnchor() const;

// Core anchor-preserving resize primitive (in-sim 2D, popped-out OS, and VR):
bool ResizeAnchored(int new_w, int new_h,
                    bool avoidMenuBarConflict = true,
                    const WindowAnchor* anchorOverride = nullptr);

// Existing ScaleWindowGeometry / ResizeToScale gain an optional trailing anchorOverride
// and uniform proportional edge clamping:
bool ScaleWindowGeometry(float from_scale, float to_scale,
                         bool avoidMenuBarConflict = true,
                         const WindowAnchor* anchorOverride = nullptr);
```

- When `anchorOverride == nullptr`, the window uses its resting `mWindowAnchor`.
- Passing a temporary `anchorOverride` (e.g. `&WindowAnchor::TopRight()`) lets a single zoom gesture keep a specific corner stationary without mutating the window's resting anchor.

### 3.3 Exact Coordinate Math Across All Three Window Modes

| Window Mode | Coordinate System | Anchor Pivot Formula |
| :--- | :--- | :--- |
| **In-Sim 2D** (`XPLMSetWindowGeometry`) | Boxels, `+X` right, **`+Y` UP** (`t > b`) | `px = l + round(cur_w * ax)`<br>`py = t - round(cur_h * ay)`<br>`new_l = px - round(new_w * ax)`<br>`new_t = py + round(new_h * ay)`<br>`new_r = new_l + new_w`, `new_b = new_t - new_h` |
| **Popped-Out OS** (`XPLMSetWindowGeometryOS`) | OS desktop pixels, `+X` right, **`+Y` DOWN** (`b > t`) | `px = os_l + round(cur_os_w * ax)`<br>`py = os_t + round(cur_os_h * ay)`<br>`new_os_l = px - round(new_os_w * ax)`<br>`new_os_t = py - round(new_os_h * ay)` |
| **VR** (`XPLMSetWindowGeometryVR`) | X-Plane centers VR geometry around the placed 3D quad | Apply `(new_w, new_h)` via `SetWindowGeometryVR` (XPLM controls 3D placement). |

After computing `(new_l, new_t, new_r, new_b)`, run `ClampGeometryToScreen(...)` with `avoidMenuBarConflict` so the window never goes off-monitor or under the X-Plane top menu bar.

### 3.4 Two-Baseline Model & Uniform Proportional Clamping

Validated directly in `FWLLuiGeeWindow` live X-Plane 12 testing:

- **Two distinct `1.0x` baselines** (excluding fixed `1.0x` chrome `mChromeWidth` / `mChromeHeight`):
  1. **`mOriginalContentW / H` (Authoritative Baseline):** Immutable `1.0x` content size set at construction (or explicitly updated via `SetBaselineGeometry`). Target for `[Fit]`.
  2. **`mLogicalContentW / H` (User Logical Baseline):** Starts equal to `mOriginalContentW / H`. Updated **only** when the user manually drag-resizes a window border (detected in-sim via `dragWhat` and in popped-out OS windows by comparing live geometry against `(mLastAppliedW, mLastAppliedH)`). **Never** overwritten by clamped output from programmatic zoom.
- **Exact baseline scaling (zero cumulative drift):**
  - On zoom to `to_scale`, compute target dimensions directly from `mLogicalContentW / H * to_scale` rather than incrementally from the previous frame's boxels. Eliminates rounding and edge-clamp shrink drift across `50% -> 200% -> 50% -> 100%`.
- **Uniform proportional clamping at monitor/max bounds (Default):**
  - When zooming up toward a monitor edge or `maxWidth`/`maxHeight` ceiling, compute `eff_scale = min(to_scale, max_scale_x, max_scale_y)` so the window preserves its exact `W:H` ratio up to the limit instead of stretching tall and skinny along the unclamped axis.
  - Zooming back down recovers the exact pre-clamp `W:H` ratio automatically from `mLogicalContentW / H`.
- **`[Fit]` with 1-click Undo/Restore primitive:**
  - Meaningful only on `resizable && scale_on_zoom` windows (fixed-aspect `resizable = false` windows are always fitted to `mOriginalContentW / H`).
  - First `[Fit]` saves a 1-slot pre-Fit snapshot `(l, t, r, b, logicalW, logicalH)` and resets `mLogicalContentW / H = mOriginalContentW / H`, snapping to `mOriginalContentW / H * currentZoom`.
  - Second `[Fit]` restores the exact saved position, size, and user baseline.
  - Any manual drag-resize or zoom change clears the pending undo snapshot; UI can query `CanFit()` / `HasFitUndo()` to dim the button when already fitted with nothing to undo.
- **Fixed-aspect (`resizable = false`) bonus:**
  - `SelfDecorated` fixed-aspect widgets still scale cleanly across `min_zoom..max_zoom` via `ScaleWindowGeometry`.
  - For persistence, host subclasses can restore only `(l, t) + zoom` and keep the widget's current `(width, height)`, letting dynamic-width widgets (e.g. adding a 9th knob) widen cleanly without being trapped by a stale saved rect.

### 3.5 Lightweight Drag-Lifecycle Hooks & Monitor-Fraction Queries

- `bool IsBeingDragged() const;` -- returns whether the window is currently being moved (`dragWhat.wnd`). Also powers auto-closing Level-2 Configurator popovers on drag start.
- Optional virtual callbacks (default no-ops):
  - `virtual void onMoveStart() {}`
  - `virtual void onMoveDrag() {}`
  - `virtual void onMoveEnd(bool committed) {}` (fires only on mouse release; abandoned/cancelled drags pass `committed = false`).
- Monitor-relative query helpers:
  - `bool GetMonitorBoundsForWindow(int& outL, int& outT, int& outR, int& outB) const;`
  - `bool GetAnchorMonitorFraction(WindowAnchor anchor, float& outFracX, float& outFracY) const;` -- returns where the requested anchor point sits in `[0.0..1.0]` across its active monitor, cleanly handling negative global boxel coordinates on multi-monitor setups.

### 3.6 Per-Frame `DeferPositioningMode`

- Calling `XPLMSetWindowPositioningMode` (Pop-Out / Pop-In / VR) directly inside `DrawWindowCB` / `buildInterface()` is unsafe in X-Plane.
- Piggyback a per-frame `DeferPositioningMode(XPLMWindowPositioningMode mode, int monitorIndex = -1)` onto the existing `BeforeFlightModel` flight loop introduced in Track C (`DeferCommand`), unregistering any pending entry in `~ImgWindow()` so destroyed windows can never dangle.
- Result: 100% crash-safe Pop-Out/Pop-In that executes on the very next frame (instantaneous, instead of waiting on a 1-second timer).

### 3.7 Transient Transparent Canvas Expansion (For Micro Widgets, Pop-Up Menus & Rich Tooltips)

Because ImGui popups and tooltips inside an `ImgWindow` clip strictly to the host XPLM window rect, a 1- or 2-row widget (such as ABC's status bar) does **not** have to cram a 30-row pop-up menu or a multi-line Markdown tooltip into its tiny resting footprint:

- **How the hybrid pattern works in X-Plane:**
  - The widget keeps a compact **resting rect** (e.g. `800x32` boxels) pinned to its resting anchor (`BottomLeft`, `BottomCenter`, `BottomRight`, or `Top*`).
  - While a pop-up / pop-down menu, Configurator popover, or rich Markdown tooltip ("a page out of the user manual") is open, the host requests a **transient transparent canvas expansion** `(padLeft, padTop, padRight, padBottom)` around the resting rect -- expanding both vertically (upward or downward, up to monitor limits before scrolling) **and horizontally** (left or right away from monitor edges so rich side-by-side tooltips have room to render!).
  - The outer expansion area is rendered completely transparent (no visible backdrop), while the visible 1-2 line widget stays pinned at its exact screen coordinates inside the expanded canvas (zero pixel shift!).
  - The instant the popup/tooltip closes, the canvas snaps cleanly back to the exact resting rect.
- **Why `ImgWindow` needs a tiny mechanism primitive for this (Phase 2):**
  - Separating **transient canvas padding** from persistent `ResizeAnchored()` guarantees that opening a 30-row menu or full-page tooltip **never** mutates `mOriginalContentW/H`, `mLogicalContentW/H`, or saved `Rect`, and never trips popped-out manual-resize detection.
  - Exposing `GetMonitorBoundsForWindow()` lets the widget compute exact available space above, below, left, and right of its resting bar so menus auto-flip upward vs. downward and side tooltips auto-flip left vs. right against monitor edges.

---

## 4. Layer 2: Unified 3-Tier `ImGee` Window Chrome

Because ImGui popups and tooltips inside an `ImgWindow` clip strictly to the host X-Plane window rect, standard chrome organizes into **three physical real-estate tiers** spanning two distinct axes (**width** and **height**):

### 4.1 The 3 Real-Estate Tiers

1. **Level 1 -- Full (`Panel`):**
   - Enough width for a Row-1 drag bar (`[X]`, monospace drag title, `[Pop-Out]`) + a fixed-`1.0x` Row-2 inline control bar.
   - **Canonical Level-1 Zoom placement: Top-Left of Row 2** (`Zoom: [-] [100%] [+] [↺] [Fit]` on the left, right next to the default `TopLeft` anchor). Keeps Zoom `0.0px` stationary under the cursor even on held `+`/`-` clicks and even on non-`ImgWindow` hosts (`PyGee`, WASM Playground). *(Dynamic anchor-following chrome relocation for `TopRight` / `Bottom*` windows is intentionally deferred as a future option until real layouts demand it.)*
2. **Level 2 -- Compact (`Widget` / Configurator):**
   - Medium-small windows (e.g. `328x252` rotary-knob mixer) with no horizontal room for Row 2, *but* enough vertical body area to host a **100% opaque, fixed-`1.0x` `[⚙]` Configurator popover** pinned directly below `[⚙]` at top-left.
   - **Mandatory popup hygiene:**
     - Never open while `is_moving` (`IsBeingDragged()`) is true.
     - Auto-close immediately on `is_moving`, `(!is_in_front && !is_in_vr)` (window defocus -- gated with `!is_in_vr` because X-Plane VR focus semantics differ from 2D floating windows), explicit `[Close]` button, `Esc`, or clicking `[⚙]` again.
     - Reset `zoom_slider_dragging = false` at the top of every frame so a mid-drag popup close can never strand a pending zoom commit.
3. **Level 3 -- Micro (`Strip` / `Bar` -- Transient Canvas + Flipside Hybrid, Phase 2):**
   - Primarily **height-constrained** rather than width-constrained: tiny 1-2 line cockpit strips/HUDs (e.g. an `800x32` ABC status bar) whose resting boxel height cannot fit popups or multi-line tooltips natively.
   - Two complementary mechanisms handle this cleanly depending on window mode and preference:
     - **Transient Transparent Canvas Expansion (In-Sim 2D):** Temporarily expands the invisible host XPLM canvas upward/downward (for tall pop-up/pop-down menus or Configurator popovers) and horizontally (for rich, manual-page Markdown tooltips beside menu items), leaving the visible strip pixel-stationary and snapping back cleanly to the resting rect on close without touching saved geometry (Section 3.7).
     - **Flipside (Back-Face Config Mode):** For ultra-compact inline config (or modes where transparent canvas expansion isn't available/desired, e.g. popped-out OS or VR strips), `[⚙]` flips the strip onto its reverse face (`[Zoom] [Theme] [Glass] [Done]`) and flips cleanly back on `Done` without mutating saved `Rect`.

### 4.2 Minimum Width & Responsive Degradation Policies

Fixed-`1.0x` chrome exposes `CalcChromeMinWidth(config)` so each window owner can choose its space-pressure strategy:

- **`MinWidthLock` (default for standard Panels):** The sum of enabled Level-1 chrome components sets a floor on the window's minimum width. Because chrome stays fixed at `1.0x`, this floor stays constant regardless of content zoom.
- **`AdaptiveCollapse` (opt-in responsive fallback):** Allows the user to narrow a Panel below `CalcChromeMinWidth()`. When available width drops below the threshold, Row 2 automatically collapses into the **Level-2 `[⚙]` Configurator popover** (or drops lower-priority inline controls first), expanding back seamlessly when widened.

### 4.3 Full-Parity Chrome Controls (Each Opt-Outable Per Window)

- **Zoom suite (`Zoom: [-] [100%] [+] [↺]`):** 1-click reset to `100%` / restore prior zoom, deferred window-resize commit on slider release, plus per-window `min_zoom` / `max_zoom` (default `0.75..2.00`, e.g. `0.50..2.00` for `CockpitNotes`).
- **`[Fit]` with 1-click Undo/Restore:** Rendered only when `resizable && scale_on_zoom`. Dimmed when already at `mOriginalContentW/H` with no undo snapshot.
- **`Theme` picker:** `MouseWheelCombo` across all presets with full-contrast `Theme:` label (never `TextDisabled`).
- **`Glass` toggle + Split `Glass Opacity` / `Opaque Saturation` Slider (Same Slot, Two Independent Settings):**
  - Instead of sharing one float and clamping it destructively on mode transitions, keep **two separate values** bound dynamically to the single slider slot:
    - **`glass_opacity`** (default `0.95f`, sane lower floor e.g. `0.20f` so the window can never go completely invisible): active whenever **effective Glass is ON** (in-sim + `glass_on == true`).
    - **`opaque_saturation`** (default `1.00f`): active whenever **effective Glass is OFF** (`glass_on == false` *or* popped out to an OS window), tuning theme color saturation over a 100% opaque neutral backdrop with zero see-through.
  - **Popped-out honesty:** When `!supports_transparency` (popped out), render the `Glass` toggle forced **OFF + `BeginDisabled`** (without mutating the saved `glass_on` preference underneath). The slider right beside it stays live and edits `opaque_saturation`.
  - **Zero lost preferences:** Popping out, dialing down Saturation, and popping back in restores the user's exact `glass_on` state *and* their exact `glass_opacity` (e.g. `65%`) with zero surprise clamps or clobbered settings.
- **Dynamic Cursor toggle (`[↗]`):** Filled/outline pointer arrow glyph toggling per-window cursor handling (`SetImgCursorHandling`), capturing `wasDisabled` before `PushStyleVar` so mid-frame toggles never mismatch `PopStyleVar`.
- **Theme-native chrome styling & fonts:** Chrome buttons (`[⚙]`, `[Pop-Out]`, `[Pop-In]`) inherit active theme `ImGuiCol_Button` / `ButtonHovered` / `Text` (no hardcoded color overrides). Row 2, Configurator, and Footer use crisp proportional `1.0x` UI font (never Proggy); monospace is reserved strictly for the Row-1 drag-bar title.

### 4.4 VR Chrome Invariant (`SelfDecorated` vs. `RoundRectangle`)

Verified live in X-Plane 12 VR: for `SelfDecorated` (`2`) and `SelfDecoratedResizable` (`3`) windows in VR (`IsInVR() == true`), X-Plane draws **zero** native titlebar and **zero** native `[X]` close button (only `RoundRectangle` decoration `1` receives X-Plane's native VR bar).

Therefore, managed chrome (both Layer 2 `ImGui::WindowChrome` and Layer 3 `contrib/` glue) **must** follow this exact predicate:

- **Render Row 1 (`[X]`, `[⚙]`, Title):** whenever `IsSelfDecorated() && !IsPoppedOut()` (i.e. **both** in-sim 2D **and** VR -- never gate Row 1 on `IsInsideSim()`, or VR users lose `[X]` and cannot close the window!).
- **Omit in VR (`!IsInVR()`):** hide the `[Pop-Out]` / `[Pop-In]` button and skip 2D `SetWindowDragArea(...)` (call `ClearWindowDragArea()` in VR; X-Plane handles 3D VR quad grabbing natively).
- **Popup focus gate in VR:** gate `!IsWindowInFront()` auto-close on Level-2 Configurator popovers with `!IsInVR()` so VR pointer/focus behavior cannot prematurely dismiss an open Configurator.

---

## 5. Concrete Policy Walkthroughs

### Policy A: Standard Application Window (Default)
- Resting anchor: `WindowAnchor::TopLeft()`.
- Zero code changes required for existing `ImgWindow` subclasses; behaves identically to `ImgWindow v2.5.x`.

### Policy B: Standard Managed Panel (`ImgDocWindow`, Showcase, Dev Console, Macros Browser, `CockpitNotes`)
- Resting anchor: `WindowAnchor::TopLeft()`.
- Level-1 `Panel` chrome with top-left Zoom + `[Fit]` + `Theme` + `Glass` + split Opacity/Saturation slider + `[↗]` cursor toggle.
- `MinWidthLock` (or `AdaptiveCollapse` to Level-2 `[⚙]` Configurator when narrowed).
- Zoom scales cleanly from `mLogicalContentW/H` with uniform proportional edge clamping and `0.0px` button drift.

### Policy C: Compact Fixed-Aspect Widget (`ImGui_LuiGee_sound_settings.lua`)
- `resizable = false`, `scale_on_zoom = true`, Level-2 `Widget` chrome (`[⚙]` Configurator popover pinned top-left).
- `[Fit]` hidden automatically; zoom scales smoothly across `min_zoom..max_zoom`; persistence restores `(l, t) + zoom` only so adding controls widens naturally.

### Policy D: ABC Zero-Chrome Auto-Wrap Strip + Drag-to-Third Alignment (Phase 2)
- Resting default anchor: `WindowAnchor::BottomLeft()` (grows up and right as auto-layout content changes).
- Level-3 `Strip` chrome: uses **Transient Transparent Canvas Expansion** (Section 3.7) in-sim for tall pop-up/pop-down menus and horizontal side-by-side rich Markdown tooltips (zero pixel shift on the resting bar, zero mutation of saved `Rect`), with **Flipside** back-face config mode as the inline fallback.
- When `kPolicyAllowAlignment` is enabled:
  1. During `onMoveDrag()`, query `GetAnchorMonitorFraction(anchor, fx, fy)`:
     - `fx < 1/3` -> preview Left-aligned (`|<`)
     - `1/3 <= fx <= 2/3` -> preview Centered (`><`)
     - `fx > 2/3` -> preview Right-aligned (`>|`)
  2. On `onMoveEnd(true)` (drop only -- never on abandon): commit `SetWindowAnchor(BottomLeft / BottomCenter / BottomRight)` and store monitor-edge margin.
  3. On every content-size change: call `ResizeAnchored(content_w, content_h)` so left grows right+up, center grows symmetrically+up, and right grows left+up.

---

## 6. Settled Decisions & Phased Implementation Roadmap

### Settled Decisions (From Live Field Testing)
1. **Drag-zone reference point:** Left to the plugin via `GetAnchorMonitorFraction(anchor, ...)`.
2. **Corner pinning vs. pixel-cursor pinning:** Corner pinning (`TopLeft` / `TopRight`) already achieves `0.0px` shift; arbitrary normalized `(x, y)` floats remain available when needed.
3. **Persistence:** Excluded from core `ImgWindow`; host/subclass owns serialization.
4. **Edge clamping:** Uniform proportional clamping is the default.
5. **Popped-out resize detection:** Live geometry vs. `(mLastAppliedW, mLastAppliedH)` comparison in `updateImgui()`.
6. **Canonical Level-1 Zoom placement:** Top-Left of Row 2 (nearest the default `TopLeft` anchor).
7. **Glass Opacity vs. Opaque Saturation:** Two independent floats sharing one slider slot, preserving user settings cleanly across every `Glass` and `Pop-Out`/`Pop-In` transition.
8. **VR `SelfDecorated` Chrome Invariant:** Always render Row 1 (`[X]`, `[⚙]`, Title) when `IsSelfDecorated() && !IsPoppedOut()` (including VR); omit only `[Pop-Out]` and 2D `SetWindowDragArea(...)` in VR, and gate `!IsWindowInFront()` popup auto-close with `!IsInVR()`.

### Phased Rollout

- **Phase 1A -- `ImgWindow` Core Mechanism (`ImgWindow-sandbox`, `origin/dev`):**
  - `WindowAnchor`, `SetWindowAnchor` / `GetWindowAnchor`, `ResizeAnchored`, two-baseline `mOriginalContentW/H` + `mLogicalContentW/H`, uniform proportional edge clamping, `Fit` + 1-click Undo primitives, `IsBeingDragged` / `onMove*`, `GetMonitorBoundsForWindow` / `GetAnchorMonitorFraction`, and per-frame `DeferPositioningMode`.
- **Phase 1B -- Shared `ImGee` Chrome + Optional `contrib/` Glue (`ImGee-sandbox` + `ImgWindow-sandbox`):**
  - Pure-ImGui `ImGui::WindowChrome` in `ImGee` supporting Level 1 (`Panel`, top-left Zoom, `MinWidthLock` / `AdaptiveCollapse`) and Level 2 (`Widget` `[⚙]` Configurator + full popup hygiene), with split `glass_opacity` / `opaque_saturation`.
  - Thin opt-in `contrib/` host glue in `ImgWindow` migrating `ImgDocWindow`, `imgee_demo.h`, `FlyWithLua` (`FWLLuiGeeWindow`), and `imgui4xp` onto one shared chrome implementation.
- **Phase 2 -- Micro `Strip` (Transient Canvas + Flipside) & Gesture Policies:**
  - `ImgWindow` transient transparent canvas expansion primitive (`SetTransientCanvasPadding` / resting-rect isolation for tall pop-up/pop-down menus and horizontal rich-tooltip breathing room).
  - Level-3 Flipside back-face config mode in `ImGee::WindowChrome`.
  - ABC zero-chrome drag-to-third alignment policy integration + optional anchor-following chrome mirroring if real layouts need it.
