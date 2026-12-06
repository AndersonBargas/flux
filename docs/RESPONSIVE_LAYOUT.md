# Flux — Responsive Layout Architecture Study

**Status:** research, isolated PoC and recommendation.  
**Production impact:** none. No screen, app state, persistence or production build was changed.  
**Related:** [DESIGN_SYSTEM.md](DESIGN_SYSTEM.md), [UX_AUDIT.md](UX_AUDIT.md), [UX_ROADMAP.md](UX_ROADMAP.md).

---

## 1. Executive recommendation

Flux does **not** need a full UI framework to become responsive. It needs a small, deterministic layout layer between the existing financial state and the 1-bit renderer:

1. **Reject LVGL and Yoga for this native module.** LVGL is capable but far larger than the six Flux screens justify; Yoga is C++-only, layout-only and would add a C++ runtime to a C module.
2. **Clay is technically viable, but is not a turnkey responsive system.** It compiles with the Xtensa C99 toolchain, has no libm dependency, produces a small 53 KB text section, and maps cleanly to a 1-bit render-command renderer. However, its fixed arena is 156 KB for 128 elements, and it has flex-like row/column layout, **not** CSS Grid, flex-wrap or media queries. Responsive breakpoints remain application policy.
3. **Recommended target: a small in-house Flux Layout Engine (FLE)** inspired by the declarative parts of Clay and by the existing design tokens. It should support row/column layout, grow/fixed/percent sizing, gaps/padding/alignment, a constrained grid, text measurement via u8g2, hit rectangles, clipping and explicit breakpoints. A budget of roughly 8–16 KB of layout arena and 10–20 KB of code is realistic for Flux's current screens, but must be proven by a second, production-shaped PoC.
4. **Clay remains the fallback library** if a second PoC shows that the in-house engine would delay the product. The Clay home PoC in `poc/clay-home/` is the evidence for that fallback; it is not an adoption decision.

The rest of this document justifies those choices, documents the Clay measurements and PoC, and proposes an incremental migration that preserves the financial logic and the 1-bit canvas.

---

## 2. Constraints and current architecture

### 2.1 Product constraints

| Constraint | Consequence for layout |
| --- | --- |
| reTerminal Sticky, 800×480, 1-bit e-paper | Layout must produce integer rectangles and 1-bit render commands; no anti-aliased assets |
| Active area approx. 86×52 mm | Physical mm, not desktop pixels, drives type and touch; see `DESIGN_SYSTEM.md` |
| Horizontal is the shipping orientation | 480×800 in this study is a stress test, not a claim that the Sticky is used portrait |
| Existing u8g2 pixel fonts | Text measurement must use the actual bitmap font metrics |
| 8 MB PSRAM, native ELF module | Static arena can be in PSRAM, but must be measured and budgeted |
| E-paper refresh | Full-frame host exchange; layout must not cause unnecessary presents |
| PT-BR and EN-US | Text must be measured with the longer localized string; no fixed English widths |
| Preserve financial logic | The layout layer may only read view models/state; it must not own transactions, balances or persistence |

### 2.2 Current rendering path

- `main/main.c:343-347` selects the 800×480 layout or the 400×240 compact layout and sets `ui_scale` to 2 in compact mode.
- `main/app.c:1784-1830` maps pointer coordinates into the app's virtual canvas, handles tap activation and the 48 px page gesture.
- `main/screens.c` and `main/modals.c` place elements with literals such as `80`, `106`, `168`, `height - 96`, `52×36`; these are the absolute coordinates the study wants to remove.
- `main/ui.c` provides the 1-bit primitives and maps fonts through a compact table; current type mapping is documented in `DESIGN_SYSTEM.md`.
- `main/canvas.c` is already a narrow u8g2-to-framebuffer adapter; a layout renderer can target it without touching the financial model.
- `tools/preview.c` renders the production app at 800×480 and 400×240; the PoC uses the same `canvas.c`, u8g2 sources and fonts.

### 2.3 What “declarative and responsive” should mean here

It should **not** mean a browser engine. For Flux it means:

- a view is a tree/value description of components, not a sequence of `ui_rect(x, y, ...)`;
- component style comes from tokens (spacing, type, border, touch);
- sizing is relative where possible (`grow`, `fit`, `percent`, grid columns);
- breakpoints select a small number of layout variants for width/orientation;
- text measurement and wrapping are explicit callbacks;
- the renderer maps layout output to the existing 1-bit primitives;
- the same component tree can be laid out at 800×480, 480×800, 400×300, 1200×800 and 1600×1200;
- the financial logic remains outside the layout tree.

---

## 3. Alternatives

### 3.1 Clay

**Version and provenance:** Clay 0.14, commit `e6cc369` (2026-05-20), <https://github.com/nicbarker/clay>. License: zlib/libpng. Single 297 KB header; C99 or C++20. Clay describes itself as a high-performance UI layout library with an immediate-mode, render-command API.

#### Compatibility

- **Compiler:** compiled successfully with the repository's ESP32-S3 Xtensa GCC 14.2.0 toolchain in C11 mode (`-std=c11 -Os -fno-stack-protector`). No C++ compiler or runtime was required.
- **libc / math:** the implementation does not call libm; the Xtensa object's only external references were `memcpy`, `memset`, `__divsf3` and `__umoddi3` (compiler runtime, already linked through `-lgcc`). Flux's `main/compat.c` already supplies `memcpy`/`memset`; a `bzero` shim is needed only for some host builds, not the Xtensa object.
- **Xtensa object size:** `text 53,327 B`, `data 152 B`, `bss 1,057 B` (unstripped object; section contents, not a linked image).
- **Stack:** `-fstack-usage` reports `Clay_EndLayout` at 1,072 B and the optional debug view at 2,624 B; the layout path itself is around 640 B. This is not a full worst-case stack proof; it must be measured in the native worker stack.
- **Floating point:** Clay uses `float` for geometry. Xtensa supplies the compiler runtime for division; layout arithmetic is basic and measured cheap on the host. Integer rounding is the renderer's responsibility.

#### Memory

Measured with `Clay_SetMaxElementCount(n)` before initialization:

| Max elements | `Clay_MinMemorySize()` |
| ---: | ---: |
| 64 | 111,936 B |
| 128 | 156,608 B (PoC configuration) |
| 256 | 245,952 B |
| 512 | 406,720 B |
| default (8,192) | 5,785,280 B |

The default arena is far larger than a screen-level PSRAM allocation for this app and is therefore not usable as-is. A screen-level configuration of 64–128 elements is plausible; the home PoC uses 128 and 39 render commands. The arena must be a deliberate static/PSRAM allocation, not a hidden malloc per frame.

#### Performance

A host benchmark of a 3-row/2-column home with 12 text nodes and 10,000 layouts measured **0.0025 ms per layout** (measurement callback included as a constant approximation). This is far below e-paper refresh time; the constraint is memory and integration, not layout CPU. Xtensa timing still needs device measurement.

#### Layout capabilities relevant to Flux

| Need | Clay status |
| --- | --- |
| Row/column flex-like layout | Yes |
| Grow/fixed/percent/fit sizing | Yes |
| Padding, child gap, cross-axis alignment | Yes |
| Text measurement callback | Yes |
| Word wrapping, line height, alignment | Yes |
| Hit testing / pointer state | Yes (`Clay_SetPointerState`, element IDs) |
| Scissor/clipping commands | Yes (renderer must implement) |
| Rounded rectangles/borders | Render data; renderer implements |
| Flex wrap | **No** property; app must create rows/columns |
| CSS Grid | **No**; nested rows/columns only |
| Media queries | **No**; app-side breakpoints |
| Scrolling | Scroll containers; pagination remains an app concern |
| Partial e-paper refresh | Not provided; renderer/app policy |

#### Integration with `canvas.c` and `ui.c`

Clay produces render commands (rectangle, border, text, scissor, custom). A 1-bit adapter can:

- map Clay colors to black/white by luminance/alpha;
- draw rectangles and borders through the existing u8g2/canvas primitives;
- use u8g2 `GetUTF8Width`/ascent/descent in the measure callback;
- map touch coordinates to Clay's pointer state and use element IDs/actions for activation;
- ignore or implement scissor start/end; the PoC currently ignores clipping, which is a known gap;
- round float bounds to integers consistently (PoC uses `+0.5` truncation).

The PoC (`poc/clay-home/home_poc.c`) is a working adapter for home at five sizes. It does not touch production screens.

#### Advantages

- Proven, small, single-header, permissive license.
- C99, no libm, no C++ runtime.
- Text measurement callback fits u8g2 exactly.
- Render-command array is a clean seam for a 1-bit renderer.
- Immediate-mode tree naturally separates view from retained app state.
- Fast enough for layout-on-change; no framework event loop.

#### Disadvantages and risks

- 156 KB arena for 128 elements is a significant static allocation on a memory-constrained native app, though feasible in PSRAM.
- No flex-wrap, Grid or media queries; responsive columns are manual breakpoints, as the PoC demonstrates.
- Immediate-mode rebuild means app code must decide when to lay out; e-paper still wants coalesced presents.
- The renderer must implement clipping, borders, text wrapping, hit mapping and rounded shapes; Clay is not a renderer.
- Float geometry requires disciplined pixel rounding; no half-pixel/antialiasing support.
- Large header/API surface and macro-heavy declarations increase compile/mental overhead compared with a small in-house subset.
- The PoC does not prove touch, PT-BR/EN-US, scrolling/pagination, rotation, or hardware ghosting.

### 3.2 LVGL

**Version inspected:** LVGL `96ff461` (2026-12-06), MIT, C with C++ compatibility. The repository contains 6,646 tracked files and is 302 MB including docs/tests/demos.

From LVGL's README:

- “For a typical UI, you need only ~100 kB RAM, ~200–300 kB flash, and a buffer size of 1/10 of the screen.”
- “At a bare minimum needs only 32 kB RAM and 128 kB Flash, a frame buffer, and at least a 1/10 screen-sized buffer.”
- It supports monochrome/e-paper displays, Flexbox and Grid-like layouts, 30+ widgets, styles and an event loop.

**Fit:** technically compatible in principle, but it replaces much more than layout: widgets, styles, display/indev drivers, timers, memory allocator and event handling. Flux's app is already a small immediate-mode renderer with its own 1-bit primitives and production screens; bringing LVGL would add a second UI architecture, a larger flash/RAM footprint, and a new event-loop/ownership model. It is not justified by six screens whose layout needs are row/column/grid and text measurement. It remains a possible future route only if Flux moves to a widget-heavy product; it is not recommended for this migration.

**Risks:** memory/heap behavior, display flush/dirty integration, duplicate style system, event loop/tick ownership, 1-bit font conversion, larger binary, and a much larger migration surface.

### 3.3 Yoga

**Version inspected:** Facebook Yoga `403c363` (2026-12-04), MIT. Yoga's README states that its main implementation targets **C++20** with CMake. The `yoga/` source contains 26 `.cpp` files; the repository is 27 MB.

Yoga is a flexbox layout engine only. It provides no text measurement, renderer, touch handling, widgets or e-paper integration. Adopting it would add:

- a C++20 runtime/toolchain to a pure-C native module;
- a C++/C boundary and exception/ABI policy;
- layout only, leaving all rendering/text/input work unchanged;
- a large code/compile dependency for a subset Flux can implement much smaller.

**Fit:** poor for this environment. The layout quality is high, but the language/runtime and missing UI layer make it a worse choice than Clay or a small C engine.

### 3.4 Custom Flux Layout Engine (FLE)

**Concept:** a C99, arena-based layout tree with a deliberately small feature set:

- node kinds: column, row, grid (column count), text, icon, spacer, fixed-size control;
- sizing: `fit`, `grow`, `fixed`, `percent`;
- spacing: padding, gap, alignment, min/max;
- styles: token references for type, border, radius, background/inversion;
- text measure callback using u8g2; wrapping for static copy; ellipsis for dynamic names;
- clipping/scissor and a render-command list;
- hit rectangles and action IDs;
- explicit breakpoints (`compact`, `portrait`, `wide`) rather than a CSS parser;
- no heap in the steady state; fixed arena sized per build/screen.

**Advantages**

- Exact fit: only the features Flux needs, with no unused widgets or framework.
- Small estimated footprint: 8–16 KB arena and roughly 10–20 KB of code is a realistic target to validate, versus Clay's 156 KB arena and 53 KB text.
- Native 1-bit and e-paper control: render commands can be coalesced/diffed; no color/style layer to fight.
- Can share the existing `ui_t` token/type mapping and `canvas.c`.
- Easier to guarantee no C++/libc/libm surprises; same C11/Xtensa toolchain.
- Removal of absolute coordinates is a design constraint, not a framework side effect.

**Risks**

- Must implement and test flex/grid edge cases, text wrapping, clipping, hit testing and pagination; that is real engineering.
- Easy to accidentally grow a second mini-framework; scope must be frozen to Flux's components.
- A custom engine can be less battle-tested than Clay; golden-image and geometry tests are mandatory.
- Breakpoints remain application policy; a custom engine does not magically understand “mobile/desktop”.
- Touch/rotation/e-paper still require explicit work.

### 3.5 Comparison

Scores are qualitative, for prioritisation; “high” is better.

| Criterion | Clay | LVGL | Yoga | Custom FLE |
| --- | --- | --- | --- | --- |
| C / Xtensa compatibility | High | Medium–high | Low (C++20) | High |
| Flash/RAM fit for Flux | Medium | Low–medium | Low–medium | High |
| Layout power (flex/grid) | Medium (flex, no wrap/grid) | High | High | Medium–high (subset) |
| Text measurement integration | High | High | None | High |
| 1-bit renderer integration | High (render commands) | Medium (display driver/style layer) | None | High |
| Touch integration | Medium (pointer/IDs) | Medium (indev/event loop) | None | High |
| E-paper control | Medium (app owns refresh) | Medium (flush/dirty hooks) | None | High |
| Migration effort | Medium | High | High (C++ boundary) | High initially, then low |
| Dependency/license risk | Low (zlib) | Low (MIT) but large surface | Low (MIT) but C++ | None |
| Overall fit | Viable fallback | Overkill | Reject | Recommended target |

---

## 4. Recommendation

### 4.1 Reject for this phase

- **LVGL:** not because it is incompatible, but because its footprint and scope are disproportionate. It would replace the existing UI architecture rather than add responsive layout.
- **Yoga:** C++20, layout-only and no renderer/text/input; wrong runtime and wrong layer for this app.

### 4.2 Clay: technically viable fallback

Clay passed the **technical** PoC: it compiles for Xtensa, uses no libm, produces 53 KB of text, lays out the home tree quickly and renders through the 1-bit adapter. It is a credible fallback if an in-house engine is not approved.

It is **not approved for production** because the PoC does not yet demonstrate:

- touch/action mapping through Clay IDs;
- scissor/clipping (the PoC currently ignores it);
- PT-BR/EN-US longest strings;
- pagination/scroll and modal interaction;
- hardware ghosting and stack behavior;
- incremental migration of the real screens;
- a memory budget with the app's other allocations.

### 4.3 Preferred: Flux Layout Engine

Recommend a **small declarative layout engine** owned by Flux, not a general UI framework. It should use the existing design tokens and 1-bit primitives, and be migrated screen by screen behind a compile-time flag. The Clay PoC is the reference for the component tree and the render-command seam; it also gives a concrete benchmark/fallback if the custom engine becomes a schedule risk.

**Decision gate:** after a second PoC that includes touch, PT-BR/EN-US, clipping and a production-shaped home/list/form subset, choose one of:

- **FLE** if its arena/code/stack budget and parity targets are met;
- **Clay** if FLE cannot meet the schedule or correctness bar;
- **No migration** if neither passes the hardware/UX gates.

---

## 5. PoC: one home definition, five sizes

### 5.1 Scope and source

- Location: [`poc/clay-home/`](../poc/clay-home).
- PoC source: [`poc/clay-home/home_poc.c`](../poc/clay-home/home_poc.c) (experimental; not linked into Flux).
- Clay: 0.14, `clay.h` vendored with its license; see [`poc/clay-home/LICENSE.clay.md`](../poc/clay-home/LICENSE.clay.md).
- Build: `make -C poc/clay-home clean all`.
- Outputs: `poc/clay-home/out/*.pbm`; checked-in study images under [`docs/audit/layout-poc/`](audit/layout-poc).

The PoC uses the **same `Home` tree**, `HomeCard` data and card component for every size. Only a small `Layout` policy changes columns, card height, font roles and whether secondary hints are shown; there are no per-size screen functions. It uses Flux's `canvas.c`, u8g2 sources and the real pixel fonts; it does not import `screens.c`, `app.c`, `book.c` or `store.c`.

The production compact canvas is currently 400×240. The requested 400×300 PoC is a stress test with more vertical room; the same component policy would need to be re-run at 400×240 before any production claim.

### 5.2 Results

| Logical canvas | Columns | Card height | Render commands | Result |
| --- | ---: | ---: | ---: | --- |
| 800×480 | 2 | 106 px | 39 | All six cards visible; 2×3 grid |
| 480×800 (portrait stress test) | 1 | 90 px | 39 | All six cards visible in one column |
| 400×300 | 2 | 62 px | 33 | All six cards visible in 3 rows; hints omitted by the compact policy |
| 1200×800 | 3 | 140 px | 39 | All six cards visible; 2 rows; extra horizontal room |
| 1600×1200 | 3 | 210 px | 39 | All six cards visible; 2 rows; unused vertical space below the grid |

Clay arena for the 128-element configuration: **156,608 bytes**. All five layouts completed through the 1-bit adapter; no text or cards were clipped in the checked-in previews at 800, 480, 400 and 1200. The 1600×1200 view deliberately leaves a large lower area because the PoC uses fixed card heights and does not “stretch” cards; that is a composition-policy decision, not a Clay failure.

![PoC contact sheet](audit/layout-poc/contact-sheet.png)

Individual results:

- [800×480](audit/layout-poc/home-800x480.png)
- [480×800](audit/layout-poc/home-480x800.png)
- [400×300](audit/layout-poc/home-400x300.png)
- [1200×800](audit/layout-poc/home-1200x800.png)
- [1600×1200](audit/layout-poc/home-1600x1200.png)

### 5.3 What the PoC proves

- Clay compiles and runs with Flux's 1-bit canvas/u8g2 stack without changing production code.
- A single component definition can produce useful layouts at all five sizes with explicit breakpoints.
- Text measurement through the real bitmap fonts is straightforward.
- The render-command seam is small enough to adapt to the existing canvas.
- The resource cost is known: 53 KB text, 156 KB arena for 128 elements, and fast layout.

### 5.4 What the PoC does not prove

- **No touch/action mapping.** The PoC renders only; it does not use Clay pointer state or action IDs.
- **No clipping.** Scissor commands are intentionally ignored; overflow behavior is unproven.
- **No PT-BR/EN-US validation.** The PoC uses English labels; localized longest strings and wrapping still need a gate.
- **No pagination/scroll, modals, forms or lists.**
- **No physical panel.** Only the 800×480 output is a real Sticky shape; 480×800, 400×300, 1200×800 and 1600×1200 are layout stresses, not supported display modes.
- **No memory/stack measurement on device.** Arena is host-allocated; production would need a static/PSRAM arena and a stack check.
- **No production design.** The PoC's glyph placeholders, card heights and type choices are not a redesign.

### 5.5 PoC lessons

- **Breakpoints are unavoidable.** Clay has no flex-wrap/media queries; the app must decide columns/card density. That policy belongs in the design system/view model, not in each card.
- **`CLAY_BORDER_ALL` includes `betweenChildren`.** The first PoC drew an unwanted vertical rule between the icon and text. `CLAY_BORDER_OUTSIDE` is the correct primitive for a card/control border. This is a concrete example of why a component layer is valuable.
- **Large screens need a fill policy.** At 1600×1200 the fixed-height grid leaves blank space; a production system would define `grow` rows or a max content width. This should be a design decision, not an engine default.
- **Compact mode must drop secondary copy.** At 400×300 the hints were omitted to preserve card/title legibility; that is a valid responsive variant but must be tested in both languages.

---

## 6. Proposed architecture

### 6.1 Layers

```
financial state (book/store/app)      <- unchanged, pure logic
            │ view models
            ▼
view composition (home_view.c, ...)   <- declarative tree, no coordinates
            │ nodes + style tokens
            ▼
layout engine (FLE or Clay adapter)   <- measure, arrange, clip, hit
            │ render commands / rects
            ▼
1-bit renderer (ui.c/canvas.c)        <- black/white primitives, no color
            │ frame
            ▼
SolarOS video_exchange / e-paper      <- app controls present cadence
```

### 6.2 Declarative view shape

Illustrative C (not implemented in production):

```c
static const flux_card_t home_timeline = {
    .glyph = "T",
    .title = STR_TIMELINE,
    .hint = STR_TIMELINE_HINT,
    .action = FLUX_ACT_TIMELINE,
};

static const flux_node_t home_children[] = {
    FLUX_HEADER(STR_HOME_TITLE),
    FLUX_GRID(.columns = FLUX_RESPONSIVE_COLUMNS, .children = home_cards),
};
```

The view describes **what** is grouped; the engine computes **where**. Component style references tokens (`space-4`, `type-title`, `touch-primary`) rather than raw pixels. Strings are localized before measurement.

### 6.3 Responsive policy

- Breakpoints are explicit: `compact` (narrow/short), `portrait`, `wide`; each selects a small set of layout variants.
- Grid columns derive from available width and a minimum readable card width; not from a fixed device list.
- `grow` consumes remaining space; `fit` lets text/card height follow content; fixed heights are reserved for touch-critical controls.
- Cap content width for very wide displays instead of stretching cards indefinitely.
- The 800×480 native canvas remains the design reference; the 400×240 scale-2 compact canvas is a legibility variant.
- Do not add desktop-like margins on large canvases; cap/centre content or add functional information.

### 6.4 Text measurement and i18n

- `measure(text, font_role) -> width,height` uses u8g2.
- Static strings have line budgets and wrap rules; dynamic values (account/entry names) may ellipsize.
- Test the longest PT-BR and EN-US variant at 800×480 and 400×240 before a component is accepted.
- Line height comes from the font ascent/descent, not a guessed constant.

### 6.5 Touch and coordinate transforms

- Layout engine returns hit rectangles keyed by action IDs; no screen-specific coordinate constants.
- The app transforms host pointer coordinates into the current logical canvas (existing `ui_scale` path), then hit-tests.
- Rotation: pass swapped layout dimensions; transform pointer x/y consistently. The display host owns actual panel rotation; the app must not assume a fixed origin.
- Touch targets remain physical-mm tokens (64/56/48 px) independent of layout scale.

### 6.6 Clipping, pagination and scrolling

- Implement Clay/FLE scissor rectangles in the 1-bit renderer; otherwise text can bleed into adjacent cards.
- Pagination is a view-model decision: select the page's items before building the tree; the engine lays out only that page.
- Scroll containers are acceptable on future larger panels but not a substitute for Flux's page model on e-paper.
- The page footer is part of the view, not a hardcoded y.

### 6.7 E-paper

- The host still exchanges full frames (`main/main.c:111-123`). No layout library can promise partial refresh that the host does not expose.
- Build layout only when content/style/page changes; coalesce key/pointer events into one present.
- Render-command arrays can be hashed/diffed to skip presenting an unchanged frame.
- Avoid large permanent inverted areas; the design system limits inversion to one primary/selected surface.
- Validate ghosting after layout changes, keyboard open/close and page changes on the Sticky.

---

## 7. Incremental migration plan

No production changes are included in this phase.

| Stage | Work | Files | Gate |
| --- | --- | --- | --- |
| 0 | Study + isolated Clay PoC | `docs/RESPONSIVE_LAYOUT.md`, `poc/clay-home/`, `docs/audit/layout-poc/` | This document and previews |
| 1 | Freeze engine scope and component API; extract tokens | `main/ui_tokens.h`, `main/ui.[ch]`, `main/screen_util.h` | Tokens compile; current previews unchanged |
| 2 | Build FLE or Clay adapter with text measure, clipping, hit rects | new engine files, `main/ui.c` adapter | Unit tests: sizing, gaps, alignment, wrap, clip, hit |
| 3 | Migrate **home** behind a compile-time flag; compare 800/400 | new `home_view.c`, engine, tests | Pixel/geometry parity; preview review |
| 4 | Migrate lists/forms/modals; add pagination, PT/EN, touch | `screens.c`/`modals.c` or new views | No static truncation; all targets pass |
| 5 | Rotation/portrait stress, stack/heap/PSRAM measurement | engine, `main/main.c`, tests | Both orientations; hardware stack check |
| 6 | E-paper present coalescing/ghosting | `main/main.c`, renderer | No no-op presents; hardware ghosting check |
| 7 | Remove old absolute layout, release | production files | Full regression + hardware checklist |

**Ordering rule:** do not migrate all screens at once. Home is the best first visual reference, but forms/lists prove text, pagination and touch; the engine API should be frozen only after those tests.

---

## 8. Risks and mitigations

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Clay arena 156 KB + app BSS in PSRAM | Memory exhaustion/regression | Static PSRAM audit; choose 64/128 elements; measure with app |
| No flex-wrap/Grid/media queries | Responsive code drifts into manual branches | Central breakpoint policy; grid component; tests at five sizes |
| Clipping not implemented | Text bleeds between cards | Renderer scissor tests; PoC follow-up before adoption |
| PT-BR strings longer | Truncation/overlap | Longest-language preview gate; wrap/ellipsis policy |
| Float rounding | 1 px seams/overlaps | One rounding helper; geometry tests; visual diff |
| Touch mapping/rotation | Wrong hit target | Transform tests; action IDs; 64/56/48 px tokens |
| E-paper ghosting | Poor readability | One inverted surface; coalesced presents; physical checklist |
| Custom engine scope creep | Becomes a framework | Freeze node/style/component list; no CSS parser |
| C++/toolchain addition | Native compatibility risk | Reject Yoga; keep C99 for FLE |
| Migration regressions | Financial app errors | Logic untouched; host/UI/device tests each stage |

---

## 9. Decision and acceptance

### 9.1 Decision for this phase

- **LVGL:** rejected for the current product.
- **Yoga:** rejected.
- **Clay:** technically viable; **fallback**, not adopted.
- **Custom FLE:** **recommended target**, subject to a second PoC.
- **Production:** unchanged; no screen migration in this phase.

### 9.2 Acceptance criteria for a second PoC

1. One home, one list and one form use the same component definitions at 800×480 and 400×240.
2. Touch/action mapping works at both scales; tap targets remain 64/56/48 px physical.
3. Scissor/clipping and text wrapping are implemented and tested.
4. EN-US and PT-BR longest strings do not overlap or truncate static copy.
5. Memory/stack/PSRAM measured on the Sticky; no regression to the financial flows.
6. One completed interaction causes at most one full-frame present; no no-op present.
7. Physical ghosting check passes for a black/white transition, page change and keyboard open/close.
8. No change to `book.c`, `store.c`, data format or persistence semantics.

Until those gates pass, the production architecture and screens remain exactly as they are.

---

## 10. Artifacts

- Clay home PoC: [`poc/clay-home/`](../poc/clay-home), `make -C poc/clay-home clean all`.
- PoC previews: [`docs/audit/layout-poc/`](audit/layout-poc).
- Existing design system: [`docs/DESIGN_SYSTEM.md`](DESIGN_SYSTEM.md).
- Existing UX audit: [`docs/UX_AUDIT.md`](UX_AUDIT.md).
- Existing roadmap: [`docs/UX_ROADMAP.md`](UX_ROADMAP.md).

**No production screen, app logic or financial data was modified by this study.**
