# ImgWindow RFC: Anchor-Aware Window Scaling & Auto-Positioning

**Status:** Draft / Exploratory Design Doc (No Code Changes Yet)  
**Target:** `ImgWindow v2.6.0+`  
**Related:** `ImgWindow::ScaleWindowGeometry`, `ResizeToScale`, `ClampGeometryToScreen`, `ApplyBoxelSizeToPoppedOutOS`, and ABC (A-Better-Camera) zero-chrome auto-layout widgets.

---

## 1. Why This Exists

Right now, `ImgWindow::ScaleWindowGeometry()` and `ResizeToScale()` always pin the **top-left corner** `(l, t)` when resizing a window. That creates three recurring usability problems across X-Plane plugins:

1. **Zoom controls run away from the cursor:** Standard ImGee / `ImgWindow` chrome places zoom controls (`[-]` / slider / `[+]` / `Reset`) in the **top-right** corner. With a top-left resize pivot, every zoom click shifts the right edge horizontally away from the pointer.
2. **Bottom-anchored cockpit overlays need to grow upward:** In 2D cockpit overlays and zero-chrome status widgets (like ABC's widget tier), users mentally park panels on a **bottom baseline** (the glareshield / instrument edge) and expect dynamic content or zoom to grow *upward* rather than pushing the bottom edge off-screen or over instruments.
3. **Edge-clamped zoom permanently squashes aspect ratio:** Because `ScaleWindowGeometry(from, to)` currently scales the *current* `(r - l, t - b)` incrementally, zooming up into a monitor edge or `maxWidth` limit clips one axis -- and zooming back down scales the *clipped* dimension, permanently distorting the window's original `W:H` ratio.

---

## 2. Core Design Rule: Mechanism vs. Policy

To avoid over-engineering `ImgWindow` (or baking one plugin's UX opinions into a general-purpose library), keep a strict boundary between **mechanism** and **policy**:

- **Mechanism (lives in `ImgWindow`):**
  - Arbitrary 2D anchor math (`WindowAnchor`),
  - Anchor-preserving resize/scaling across in-sim 2D, popped-out OS windows, and VR,
  - Multi-monitor clamping, menu-bar top margin handling, and unclamped logical-baseline aspect-ratio recovery,
  - Lightweight drag lifecycle hooks and monitor-fraction queries so subclasses can inspect drag position without re-implementing XPLM monitor math.
- **Policy (lives in the plugin / widget / user preference):**
  - Whether a window uses `TopLeft`, `BottomLeft`, `BottomCenter`, `BottomRight`, or an arbitrary pivot,
  - Whether a window temporarily overrides its pivot to `TopRight` during zoom clicks,
  - Whether a zero-chrome widget offers drag-zone alignment inference (like ABC's left / center / right monitor-third drop zones),
  - Whether and how user preferences persist across sessions.

---

## 3. Proposed Mechanism Surface (`ImgWindow`)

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
- **Why normalized floats instead of an enum only:** Named shorthands keep 95% of call sites readable (`WindowAnchor::TopRight()`, `WindowAnchor::BottomCenter()`), while raw `(x, y)` floats allow arbitrary reference points (for example, pinning the exact horizontal position of a zoom button or custom layout pivot inside a window).

### 3.2 Resting Anchor vs. Per-Call Override

```cpp
void         SetWindowAnchor(WindowAnchor anchor);
WindowAnchor GetWindowAnchor() const;

// Core anchor-preserving resize primitive (in-sim 2D, popped-out OS, and VR):
bool ResizeAnchored(int new_w, int new_h,
                    bool avoidMenuBarConflict = true,
                    const WindowAnchor* anchorOverride = nullptr);

// Existing ScaleWindowGeometry / ResizeToScale gain an optional trailing anchorOverride:
bool ScaleWindowGeometry(float from_scale, float to_scale,
                         bool avoidMenuBarConflict = true,
                         const WindowAnchor* anchorOverride = nullptr);
```

- When `anchorOverride == nullptr`, the window uses its resting `mWindowAnchor`.
- Passing `&WindowAnchor::TopRight()` on a zoom call keeps the top-right controls stationary without disturbing a window's resting anchor (e.g. `BottomCenter`).

### 3.3 Exact Coordinate Math Across All Three Window Modes

| Window Mode | Coordinate System | Anchor Pivot Formula |
| :--- | :--- | :--- |
| **In-Sim 2D** (`XPLMSetWindowGeometry`) | Boxels, `+X` right, **`+Y` UP** (`t > b`) | `px = l + round(cur_w * ax)`<br>`py = t - round(cur_h * ay)`<br>`new_l = px - round(new_w * ax)`<br>`new_t = py + round(new_h * ay)`<br>`new_r = new_l + new_w`, `new_b = new_t - new_h` |
| **Popped-Out OS** (`XPLMSetWindowGeometryOS`) | OS desktop pixels, `+X` right, **`+Y` DOWN** (`b > t`) | `px = os_l + round(cur_os_w * ax)`<br>`py = os_t + round(cur_os_h * ay)`<br>`new_os_l = px - round(new_os_w * ax)`<br>`new_os_t = py - round(new_os_h * ay)` |
| **VR** (`XPLMSetWindowGeometryVR`) | X-Plane centers VR geometry around the user's placed 3D quad | Apply `(new_w, new_h)` via `SetWindowGeometryVR` (XPLM controls 3D placement). |

After computing `(new_l, new_t, new_r, new_b)`, run `ClampGeometryToScreen(...)` with `avoidMenuBarConflict` so the window never goes off-monitor or under the X-Plane top menu bar.

### 3.4 Preserving Aspect Ratio Across Limit Hits (Unclamped Logical Baseline)

Problem today: if a `900x600` window zooms `100% -> 200%`, hits a `1400px` monitor width ceiling (becoming `1400x1100`), and then zooms `200% -> 100%`, incremental scaling shrinks `1400x1100` to `700x550` -- permanently losing the user's `900x600` aspect ratio.

**Proposed fix:**
- Track `mLogicalContentW` / `mLogicalContentH` (the unclamped `1.0x` scalable content dimensions, excluding fixed chrome `mChromeWidth` / `mChromeHeight`).
- Initialize them from the initial window size (or `SetBaselineGeometry`), and **refresh them whenever the user manually drags a window resize border** (at the active scale) -- **never** overwrite them with clamped output from programmatic `ScaleWindowGeometry()`.
- On `ScaleWindowGeometry(from, to)`:
  - Compute target `new_w = mChromeWidth + round(mLogicalContentW * to)` and `new_h = mChromeHeight + round(mLogicalContentH * to)`.
  - Clamp to `[minWidth..maxWidth]`, `[minHeight..maxHeight]`, and monitor bounds for display.
  - When zooming back down, the exact pre-clamp `W:H` ratio recovers automatically!

*(Open check: what if a plugin uses `ScaleWindowGeometry(from, to)` without ever calling `SetBaselineGeometry`, and the user manually resizes an OS popped-out window? We can detect unexpected external size changes that don't match our last programmatically applied `(mLastAppliedW, mLastAppliedH)` and treat them as a manual user resize, updating `mLogicalContentW/H` automatically!)*

### 3.5 Lightweight Drag-Lifecycle Hooks & Monitor-Fraction Queries (For Gesture Policies)

To support gesture-inferred policies (like ABC's drag-to-third alignment) without putting policy logic inside `ImgWindow`:

- `bool IsBeingDragged() const;` -- returns whether the window is currently being moved (`dragWhat.wnd`).
- Optional virtual callbacks (default no-ops):
  - `virtual void onMoveStart() {}`
  - `virtual void onMoveDrag() {}`
  - `virtual void onMoveEnd(bool committed) {}` (fires only on mouse release; abandoned/cancelled drags pass `committed = false`).
- Monitor-relative query helper:
  - `bool GetMonitorBoundsForWindow(int& outL, int& outT, int& outR, int& outB) const;`
  - `bool GetAnchorMonitorFraction(WindowAnchor anchor, float& outFracX, float& outFracY) const;` -- returns where the window's anchor point sits in `[0.0..1.0]` across its active monitor (cleanly handling negative global boxel coordinates on multi-monitor setups!).

---

## 4. Concrete Policy Walkthroughs

### Policy A: Standard Application Window (Default)
- Resting anchor: `WindowAnchor::TopLeft()`.
- Zero code changes required; behaves identically to `ImgWindow v2.5.x`.

### Policy B: Control-Stability Zoom (Showcase, `ImgDocWindow`, Dev Console, Macros Browser)
- Resting anchor: `TopLeft` (or whatever the user/plugin chose).
- On zoom commit: calls `ScaleWindowGeometry(old_z, new_z, true, &WindowAnchor::TopRight())`.
- Result: top-right `[-]` / slider / `[+]` / `Reset` buttons stay anchored under the user's cursor in both in-sim 2D and popped-out OS windows.

### Policy C: ABC Zero-Chrome Auto-Wrap Widget + Drag-to-Third Alignment
- Resting default anchor: `WindowAnchor::BottomLeft()` (grows up and right as auto-layout content changes).
- Widget exposes a policy bitmask (e.g., `kPolicyAllowAlignment`).
- When `kPolicyAllowAlignment` is enabled:
  1. During `onMoveDrag()`, query `GetAnchorMonitorFraction(WindowAnchor::BottomLeft(), fx, fy)` (or window center `fx` -- see Open Question #1 below):
     - `fx < 1/3` -> preview Left-aligned indicator (`|<`)
     - `1/3 <= fx <= 2/3` -> preview Centered indicator (`><`)
     - `fx > 2/3` -> preview Right-aligned indicator (`>|`)
  2. On `onMoveEnd(true)` (drop only -- never on abandon):
     - Commit `SetWindowAnchor(BottomLeft / BottomCenter / BottomRight)`.
     - Optionally store the margin relative to that monitor edge (`left_margin`, `center_offset`, or `right_margin`) for cross-session persistence.
  3. On every content-size change: call `ResizeAnchored(content_w, content_h)`.
     - Left-aligned stays pinned to the left margin and grows right + up.
     - Centered stays centered (`ax = 0.5` automatically shifts left edge by `-delta_w / 2`) and grows symmetrically + up.
     - Right-aligned stays pinned to the right margin (`right - delta`) and grows left + up.

---

## 5. Anti-Over-Engineering Guardrails & Open Questions

To keep this tight and avoid unnecessary complexity in `ImgWindow`, let's review and trim these open questions before writing any code:

1. **Drag-zone reference point for ABC-style alignment:** In Policy C, should the 1/3 and 2/3 zone checks measure the window's **bottom-left corner** (current ABC behavior), the window's **horizontal center** (`WindowAnchor::BottomCenter()`), or leave that purely to the plugin since `GetAnchorMonitorFraction(anchor, ...)` lets the plugin ask for whichever point it wants? *(Leaning: leave it to the plugin via `GetAnchorMonitorFraction` -- zero policy baked into `ImgWindow`!)*
2. **Exact button-pinning vs. `TopRight` corner pinning during zoom:** Is `WindowAnchor::TopRight()` already "close enough" for top-right Zoom controls (keeping the right edge pixel-fixed so `[-]` / `[+]` shift `0px` horizontally and `0px` vertically!), or do we ever need pixel-exact cursor pinning? *(Note: because the top-right Zoom suite has fixed `1.0x` width and fixed `top_right_inset` from the right edge, pinning `WindowAnchor::TopRight()` ALREADY keeps every zoom button **0.0px stationary** in both X and Y!)*
3. **Do we need `SaveAnchoredGeometry` / `RestoreAnchoredGeometry` in `ImgWindow` right away, or defer persistence helpers?** Keeping Phase 1 strictly to `WindowAnchor` + `ResizeAnchored` + `ScaleWindowGeometry(..., anchorOverride)` + `mLogicalContentW/H` aspect-ratio recovery + `IsBeingDragged` / `onMove*` / `GetAnchorMonitorFraction` keeps the diff small, clean, and easy to verify before adding serialization helpers.
4. **Uniform aspect-ratio clamping vs. independent axis clamping at monitor edges:** When zooming up hits the monitor width limit first, should height *keep growing* (filling available height) or *stop scaling proportionally* once either axis hits a limit ("preserve width:height ratio until limits are hit when going in either direction")?
   - **Proportional-clamp mode:** compute `eff_scale = min(to_scale, max_scale_x, max_scale_y)` so the window preserves its exact `W:H` ratio right up to the moment *either* axis touches a limit, rather than stretching tall and skinny once width caps out! Worth deciding whether that should be default or an opt-in flag.
5. **External/OS drag detection on popped-out windows:** On popped-out OS windows, X-Plane moves/resizes the native OS window directly without calling `HandleMouseClickGeneric`. `onMoveStart`/`onMoveEnd` naturally applies to in-sim self-dragged windows, while popped-out manual resize detection works cleanly via `mLastAppliedW/H` comparison on `updateImgui()`.
