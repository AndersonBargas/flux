# Flux — UX/UI Audit (Phase 1)

**Status:** audit and design-system proposal only. No functional redesign or data-model change is included in this phase.

**Snapshot:** `feat/responsive-layout` at `28ec5ea`, with the current compact 400×240 renderer and the optional SolarOS screen-keyboard path.

**Target:** Seeed Studio reTerminal Sticky — 3.97-inch, 800×480, 1-bit e-paper, approximately 86×52 mm, used in **horizontal** orientation.

---

## 1. Executive summary

Flux already has a recognisable identity: a monochrome, unpadded pixel face, large cards, no colour, no shadows, no animation, and a very small set of financial concepts. The app feels closer to an instrument than to a phone app, and that direction should be preserved.

The audit found five systemic problems:

1. **There is no design-token layer.** A few constants exist, but most spacing, radii, heights, and control sizes are literals spread across rendering files.
2. **Borders are doing too much work.** Cards, list rows, fields, buttons, segments, icon tiles, and modals are all framed; several surfaces have a frame inside another frame.
3. **The type hierarchy is both flat and inconsistent.** At native size the same 28 px face is used for screen titles, card titles, and empty-state titles; at the compact scale the physical sizes change because the font mapping is different.
4. **Physical legibility and touch are not yet treated as hardware constraints.** At roughly 236 px/inch, a 12 px caption is about 1.3 mm and a 36 px control is about 3.9 mm high. Those are below a comfortable finger target on this device.
5. **Static strings are allowed to truncate.** `ui_text_fit` is used for both dynamic user data and fixed localized copy, so PT-BR/EN-US hints and even the Settings footer can lose meaning.

The most important design decision for the next phase is therefore not “make it prettier”. It is: **define a compact token system for this exact 86×52 mm instrument, and spend reclaimed border/padding pixels on legibility and touch, not on larger margins.**

---

## 2. Hardware and physical baseline

| Property | Value |
| --- | --- |
| Panel | 800 × 480 monochrome e-paper |
| Physical active area | approximately 86 × 52 mm |
| Pixel density | approximately 236 px/inch |
| Pixel pitch | approximately 0.108 mm |
| Colour | 1 bit, black/white only |
| Orientation | horizontal |
| Input | GT911 touch, optional physical keys/OS screen keyboard |
| Refresh | host-controlled e-paper refresh; full frames exchanged by the app |

Useful physical conversions (rounded):

| px | mm |
| ---: | ---: |
| 8 | 0.86 |
| 12 | 1.29 |
| 16 | 1.72 |
| 20 | 2.15 |
| 24 | 2.58 |
| 28 | 3.01 |
| 36 | 3.87 |
| 40 | 4.30 |
| 44 | 4.73 |
| 48 | 5.16 |
| 56 | 6.02 |
| 64 | 6.88 |
| 72 | 7.74 |

**Consequence:** 44 px is only 4.7 mm on this panel. A mobile “44 px minimum” cannot be imported directly. The design system uses **64 px (6.9 mm) as the preferred primary target**, **56 px (6.0 mm)** for secondary controls, and 48 px only as an absolute dense minimum where the surrounding row is also tappable.

---

## 3. Method and visual evidence

The review covered:

- `README.md`, `docs/DESIGN.md`, `docs/DATA-FORMAT.md`, build and preview instructions.
- `main/main.c` (display/service lifecycle), `main/app.c` (state, navigation, editing), `main/screens.c`, `main/modals.c`, `main/screen_util.h`, `main/ui.c`, `main/ui.h`, `main/i18n.c`, `main/strings.inc`.
- `make preview`, which renders every screen at 800×480 and at the compact 400×240 scale-2 canvas (`tools/preview.c:77-89`).
- Current previews and 86×52 mm print proofs generated from them.

| Reference | File |
| --- | --- |
| Native 800×480 contact sheet | [contact-sheet-800.png](audit/contact-sheet-800.png) |
| Compact 400×240 contact sheet | [contact-sheet-400.png](audit/contact-sheet-400.png) |
| Home, native | [home-800.png](audit/home-800.png) |
| Home, compact | [home-400.png](audit/home-400.png) |
| Registrations, native | [registrations-800.png](audit/registrations-800.png) |
| Empty accounts, native | [accounts-empty-800.png](audit/accounts-empty-800.png) |
| Account form, compact | [account-form-400.png](audit/account-form-400.png) |
| Rule form/stepper, compact | [rule-form-400.png](audit/rule-form-400.png) |
| Date picker, native | [date-picker-800.png](audit/date-picker-800.png) |
| Settings, compact | [settings-400.png](audit/settings-400.png) |
| Physical proof, home (print at 300 dpi = 86×52 mm) | [home-physical-300dpi.png](audit/home-physical-300dpi.png) |
| Physical proof, compact home | [home-compact-physical-300dpi.png](audit/home-compact-physical-300dpi.png) |

The physical proofs are upscaled to 1016×614 at 300 dpi (86×52 mm). They are print proofs, not a substitute for viewing the panel under its real lighting and refresh behaviour.

![Native contact sheet](audit/contact-sheet-800.png)

![Compact contact sheet](audit/contact-sheet-400.png)

The compact renderer is not a second graphic language: it reuses the same 800×480 virtual layout with half-coordinate drawing and a different font map (`main/ui.c:123-129`). That is useful for reachability and readability, but it also explains several of the inconsistencies below.

---

## 4. What already works

- **Strong, honest identity.** The black/white pixel language, large brand mark, and sparse home screen are coherent with the Braun/Light Phone/Playdate reference set.
- **Content is usually before chrome.** Home cards, list rows and forms are primarily labels and numbers; there is no unnecessary illustration.
- **No network, no accounts, no telemetry.** The product promise is visible in the interface.
- **Good core separation.** Financial state (`book.c`), persistence (`store.c`), layout (`screens.c`/`modals.c`), primitives (`ui.c`) and preview (`tools/preview.c`) are separable; the audit does not require touching the model.
- **Centralized localization.** Almost all UI copy lives in `main/strings.inc`; dates, months, weekdays and money are localized through `i18n.c`/`money.c`.
- **Useful automated evidence.** Host tests, a tap-driven UI test, a device harness, and dual 800/400 previews make visual regressions discoverable.
- **The e-paper constraint is respected conceptually.** There is no colour, transparency, shadow or animation; the interface is deliberately static.
- **The day selector now occupies one control row**, not 31 buttons (`main/screens.c:493-509`), which is the right density direction.

---

## 5. Findings

Severity: **S1** blocks comfortable use/legibility; **S2** high; **S3** medium; **S4** low.

| ID | Severity | Finding |
| --- | --- | --- |
| F-01 | S1 | No shared token/metric layer; dimensions drift across screens |
| F-02 | S2 | Vertical rhythm and footer positions are inconsistent |
| F-03 | S2 | Border inflation and nested frames reduce usable content |
| F-04 | S2 | Type hierarchy is flat and role names are ambiguous |
| F-05 | S1 | Physical type sizes are at/below comfortable reading size |
| F-06 | S1 | Several touch targets are below 5–6 mm physically |
| F-07 | S2 | Fixed localized strings truncate instead of wrapping/shortening |
| F-08 | S2 | Empty states duplicate the add action and can waste half the screen |
| F-09 | S3 | Some cards have large internal voids; others are dense |
| F-10 | S3 | Icon geometry, tile size and stroke weight drift |
| F-11 | S2 | Duplicated component implementations make consistency expensive |
| F-12 | S3 | Pagination behaviour and page sizes differ by screen |
| F-13 | S2 | Disabled, invalid, focused and pressed states are incomplete |
| F-14 | S3 | Tap, swipe, keyboard and OS-keyboard interaction rules differ |
| F-15 | S3 | The SolarOS keyboard is a second visual language and has no cursor state in Flux |
| F-16 | S2 | Full-frame redraws and large black areas risk e-paper ghosting |
| F-17 | S2 | Scale 1 and scale 2 produce different physical type hierarchies |
| F-18 | S4 | Settings footer is cramped at the bottom edge in compact mode |
| F-19 | S2 | Icon-only actions lack visible labels; focus/accessibility is minimal |
| F-20 | S3 | Existing screenshots/docs lag the current render and physical QA is not formalized |

### F-01 — No token layer

`main/ui.h:9-12` defines only four values:

```c
#define UI_MARGIN 24
#define UI_HEADER_H 64
#define UI_GAP 12
#define UI_RADIUS 10
```

They are not consistently used. Examples of local literals:

- Home rows: `100`, `+106+14`, card `106` (`main/screens.c:56-62`).
- Registrations: cards `80/264`, height `168` (`main/screens.c:117-139`).
- Settings: cards `80/208/336`, height `116`, inner padding `20`, segment `44` (`main/screens.c:142-190`).
- Lists: start `82`, row strides `78`, `80`, `84`, heights `72`, `74`, `78`, `100` (`main/screens.c:228`, `270`, `325`, `700`, `790`).
- Forms: field strides `72`, heights `60`, save `height-96` (`main/screens.c:392-425`, `374-379`).
- Modals: keyboard keys `72/80/90` wide, `44` high; keypad `158×46`; date cells `cell_h - 4 = 30` (`main/modals.c:66-67`, `224-232`, `302-320`).

**Impact:** changing one visual rule requires searching all renderers; scale-2 adjustments are especially fragile. The design system cannot be validated while the source has no single source of truth.

### F-02 — Vertical rhythm

The main content starts at `80` on most screens, but list rows start at `82`; cards and lists use different bottom rules; save buttons use `height - 96` while list footers use `height - 46`; Settings ends with a 12 px version line at `468`, leaving no safe edge margin in the compact canvas. The result is a visible “almost aligned” quality rather than a deliberate grid.

Evidence: `main/screens.c:56-62`, `117-139`, `142-190`, `228`, `374-379`; `main/screen_util.h:107-118`; `main/ui.c:701-745`.

### F-03 — Border inflation

Almost every surface is outlined:

- Home card: 2 px rounded frame; icon inside a 50 px tile with its own 2 px frame; primary card also has an inverted inner frame (`main/screens.c:13-35`).
- Registrations: 2 px card frame + 56 px icon tile frame.
- Forms: 2 px field frame; focus becomes 3 px (`main/ui.c:583-595`).
- Buttons: filled/outlined rounded rectangles (`main/ui.c:540-556`).
- Segments: outer 2 px frame + inner filled half + divider (`main/ui.c:614-640`).
- Lists: rows with 2 px frames; timeline adds a vertical divider and a horizontal divider (`main/screens.c:655-688`).
- Modals: sheet/card frame plus dividers plus button frames.

The visual result is a page of boxes. On e-paper, those boxes are high-contrast edges and increase ghosting risk without adding information. **Recommendation:** one frame per surface at most; prefer a single 1 px hairline or whitespace; reserve inversion for selection/primary action.

### F-04 / F-05 — Type hierarchy and physical size

The font map is:

```c
static const uint8_t readable[] = {1, 2, 4, 4, 4, 5}; /* scale 1 */
static const uint8_t compact[]  = {0, 0, 1, 1, 2, 2}; /* scale 2 */
```

(`main/ui.c:123-129`). Effective physical sizes:

| Requested role | Scale 1 (800) | Scale 2 (400 logical, shown 2×) |
| --- | ---: | ---: |
| `UI_FONT_12` | 16 px / 1.72 mm | 24 px / 2.58 mm |
| `UI_FONT_16` | 20 px / 2.15 mm | 24 px / 2.58 mm |
| `UI_FONT_20` | 28 px / 3.01 mm | 32 px / 3.44 mm |
| `UI_FONT_24` | 28 px / 3.01 mm | 32 px / 3.44 mm |
| `UI_FONT_28` | 28 px / 3.01 mm | 40 px / 4.30 mm |
| `UI_FONT_40` | 40 px / 4.30 mm | 40 px / 4.30 mm |

Problems:

- **Scale 1 flattens 20/24/28 to 28.** Screen headers, card titles, empty-state titles and list titles all read at the same weight, so hierarchy comes only from position.
- **Scale 2 flattens 28/40 to 40** and makes captions 24 px. It is physically larger, but not equivalent to scale 1.
- The smallest requested face, 12 px, maps to 16 px at scale 1 and 24 px at scale 2. There is no single physical type scale.
- The app mixes 12/16/20/24/28/40 requests; there is no “display/title/body/caption” role in the code.

**Recommendation:** define type roles in names, not requested pixel sizes; keep the native scale as the density reference; define a compact-mode mapping explicitly. Static copy must respect a line/character budget; truncation is acceptable only for user-entered names and dynamic account/entry labels.

### F-06 — Touch targets

Current effective sizes (scale 1 physical; scale 2 keeps the same virtual box after the host's 2× presentation):

| Control | Virtual/physical size | Physical height |
| --- | ---: | ---: |
| Header back / add | 52×48 | 5.2 mm |
| Page footer arrows | 52×36 | 3.9 mm |
| Checkbox hit row | 36 high; box 30 | 3.9 mm |
| Date navigation | 52×36 | 3.9 mm |
| Date cell | approx. 74×30 | 3.2 mm |
| Keyboard key | 72×44 | 4.7 mm |
| Keypad digit | 158×46 | 4.9 mm |
| Form field | 60 high | 6.4 mm |
| Segment | 44 high | 4.7 mm |
| Empty CTA | 320×64 | 6.9 mm |
| Home card | 354×106 | 11.4 mm |

The primary rows are fine; the footer, date, checkbox and segment controls are not. **Recommendation: 64×64 px (6.9 mm) preferred for primary touch; 56×56 px (6.0 mm) for secondary; 48×48 px only as an absolute dense minimum where the whole row is a target. Do not solve this by increasing margins — reclaim border/padding area.**

### F-07 — Truncation

`ui_text_fit` always ellipsizes; there is no wrapping. It is used for static hints as well as dynamic values. Current compact previews show:

- `What happened, in o...` (home Timeline hint);
- `Current accounts, banks ...` (Registrations Accounts hint);
- `Accounts, entries a...` (home Registrations hint);
- `Account at confirmation · Ex...` (Reminders detail);
- `Version 1.1.0` crowded at the bottom edge in the compact Settings preview.

The strings are defined in `main/strings.inc` (for example `STR_HOME_TIMELINE_HINT:35`, `STR_REG_ACCOUNTS_HINT:48`, `STR_ACCOUNT_EMPTY_HINT:61`, `STR_BUSINESS_DAY_HINT:191`). The problem is not the translation; it is the absence of a **length budget per component** and a policy that distinguishes static copy (must fit or wrap) from dynamic values (may ellipsize).

### F-08 / F-09 — Empty states, duplicated actions, and card voids

- Accounts/Entries/Rules empty states show a header `+` and a centered primary CTA, two paths to the same action (`main/screen_util.h:121-147`; `s_header_add` `main/screen_util.h:91-97`).
- Registrations cards are 168 px high with a 56 px icon, title and a hint at `y+124` (`main/screens.c:103-115`). At native size the result is a large empty band; the density gain from removing the counters and the footer is not fully used.
- Settings cards are 116 px high with a 44 px segment; the third card and version footer are close to the edge in compact mode (`main/screens.c:142-190`).

**Recommendation:** one primary action per empty state; use the reclaimed footer/counter space for larger hit areas and shorter two-line hints, not for decorative empty space.

### F-10 — Icons

The icon family is hand-drawn from primitives (`main/ui.c:340-482`). Stroke thickness is selected by size (`size >= 40 ? 3 : 2`), and tiles use 50/52/56 px with radius 12/14. The header uses filled icon buttons while cards use outlined tiles. At compact size, a 28 px icon can become a 14 px actual icon; several arrow/back icons become hard to identify.

**Recommendation:** one optical icon grid (20/28/40 px), a fixed 2 px stroke, consistent rounded-square or bare icon treatment, and a visible text label for any icon-only action that is not universally understood. Re-test at 86×52 mm, not only at 800×480.

### F-11 — Duplicated components

- `home_card` and `registration_card` both compose icon/title/hint/frame (`main/screens.c:13-38`, `103-115`).
- Accounts, entries, rules, timeline, balance and reminders each draw their own row and page controls (`main/screens.c:228-237`, `270-283`, `325-362`, `655-688`, `700-748`, `790-823`).
- `form_save` is a local duplicate of the primary-button pattern (`main/screens.c:374-379`).
- `s_empty_state`, `draw_list_empty` and the balance empty state were three versions until the current cleanup; the helper should become the only source.
- Header variants `s_header`, `s_header_add`, `s_header_delete` (`main/screen_util.h:83-105`).
- `key_button` and `ui_button`; picker rows and list rows.

The cost is visible: a change to radius, focus or text size must be made in several places, and the screens drift.

### F-12 — Pagination

Page sizes are hardcoded per list: accounts/entries/rules use 4, timeline uses 4, balance uses 4, reminders uses 3. The page footer is 52×36 with a 12 px count (`main/ui.c:701-745`; `main/screen_util.h:107-118`). The disabled direction is only a thinner outline, not a clear disabled state. Only lists page; forms have no overflow strategy. **Recommendation:** one pagination contract (row count derived from the content area), one 56 px target, a visible count, and disabled arrows that are unmistakable in monochrome.

### F-13 / F-14 — States and interaction

- Save buttons are always black/active, even when required fields are empty (`main/screens.c:374-379`); validation happens only after a save attempt (`main/app.c` save functions).
- Invalid fields get a 3 px frame and a toast; there is no inline error line.
- The day stepper clamps at 1/31 but does not show a disabled plus/minus at the limits (`main/screens.c:493-509`).
- Segments have selected fill but no disabled state (`main/ui.c:614-640`).
- Pressed state is not drawn; taps activate on release only if the release stays within 24 px (`main/app.c:1805-1827`). Paging triggers at 48 px of vertical movement. This is simple and robust, but users get no feedback during a slow e-paper update.
- Physical keys handle only arrows/Escape; no Tab/focus traversal; the OS keyboard is an alternate input path with a different visual language and no cursor drawn by Flux (`main/app.c:993-1030`, `main/main.c:358-370`).

### F-15 — The SolarOS screen keyboard

The setting is present (`main/screens.c:172-185`), off by default, and the app starts/restarts the `screen-keyboard` job on focus (`main/main.c:160-210`, `358-370`). This is a good, pragmatic use of the OS. However:

- The system keyboard does not use Flux's pixel face or spacing; it is an external layer.
- Flux shows only its field focus border; there is no caret/selection/cursor in the underlying field.
- On amount fields, the Flux keypad is still used (`main/app.c:895-953`), so the user switches between two input paradigms.
- If the job is hidden or unavailable, the fallback is a toast + the Flux keyboard (`main/app.c:1023-1032`); the state transition is not visible otherwise.

This is acceptable as a compatibility path, but it needs an explicit focus/caret treatment and a documented input model.

### F-16 — E-paper behaviour

The host path is full-frame: `device_present` renders the complete app and exchanges the frame on every dirty state (`main/main.c:111-123`, `358-370`). Any key, toast expiry, or focus change can trigger a refresh. The UI uses large black areas (home primary card, total card, buttons, selected segments, keyboard keys) and thin 1 px dividers. On a 3.97-inch e-paper panel:

- full-screen black/white transitions are the main ghosting and latency risk;
- 1 px lines at 0.11 mm are at the edge of visibility;
- there is no animation, which is correct;
- the preview raster does not model ghosting, panel temperature, or refresh mode.

**Recommendation:** retain the full-frame path (the host API does not expose partial monotone updates), but coalesce redraws, avoid unnecessary toast/focus repaints, reduce large inverted flood areas to focused elements, and validate ghosting on the physical panel before declaring a visual change final.

### F-17 — Responsive type drift

The compact renderer is a good reachability tool, but it is not physically equivalent to scale 1: see the table in F-04. At 400×240, 12/16 px requests become 24 px physical; at 800×480 they become 16/20 px. A user switching scale sees a different hierarchy and density. The current `ui_scale` is an implementation detail, not a type token.

**Recommendation:** make the scale mapping a first-class table in the design system (role → logical size per scale → physical result), and use the same role names across screens. Do not rely on the current `mapped_font` table as an implicit design decision.

### F-18 — Settings footer

The version line is drawn at baseline `468` with 12 px type (`main/screens.c:186-189`). At compact 400×240 that is `y=234` actual; the text is close to the bottom edge and partially clipped in the preview. The Settings screen has no safe-edge token.

### F-19 — Accessibility

- Several actions are icon-only (`+`, back, trash, arrows) with no visible text label; the context helps but is not accessible.
- Focus is a 3 px field frame; there is no caret for the OS keyboard and no focus traversal order for physical keys.
- Disabled/invalid states are not explicitly represented.
- Touch targets below 56 px (F-06) are the most direct accessibility problem.
- Contrast is inherently high (black/white), which is a strength; the risk is size and thin strokes, not contrast.
- The app has no screen-reader semantics; this is a platform limitation, but visible labels and predictable focus still matter.

### F-20 — QA and documentation

- `make preview` is useful and produces both native and compact images (`tools/preview.c:77-89`), but there is no golden-image diff or physical-size checklist.
- `docs/screenshots/` mixes older screenshots with the current type/stepper/keyboard work.
- The README describes the app mostly as 800×480 and does not make the compact/scale-2 trade-off explicit.
- There is no dedicated ghosting/touch checklist for hardware sign-off.

---

## 6. Screen-by-screen notes

| Screen | Current strength | Audit notes |
| --- | --- | --- |
| **Home** | Strong brand, clear six-card map; primary card has a clear focus | Two-column cards at 400 compact truncate hints; large inverted card is a ghosting risk; icon tile is nested inside the card frame; no visible “pressed” state. |
| **Registrations** | Four destinations; emoji-free icons; contextual hints | Cards are 168 px high with a large internal void; counts and footer were removed but the space is not yet reallocated; hints truncate in compact; nested frames. |
| **Accounts / Entries / Rules** | Clear headers; list rows carry names and amounts; empty state is centered | Empty CTA duplicates header `+`; page size hardcoded 4; rows use a 2 px frame; rules hint/amount/status compete for width; add action is an unlabeled `+`. |
| **Forms (account/entry/rule/txn/settle)** | Predictable full-width fields; day stepper is compact; labels clear | Save is always active; no inline errors; rule stepper value field is visually oversized; amount/date use different modal paradigms; footer hints at the bottom are small. |
| **Timeline** | Dense, chronological, good amount/status alignment | 4 rows/page; 52×36 page arrows are below target; row frames + divider are redundant; status type is 12 px; full-width row hit is good. |
| **Balance** | Strong total card, clear per-account rows | Total card inversion is a ghosting risk; row frames; page arrows small; hint at 442 is close to the footer. |
| **Reminders** | Immediate “Done” action; summary count | Only 3 rows/page; with two items there is a large blank area; the compact hint truncates; “Done” button is large enough but competes with amount. |
| **Settings** | Three clear sections; keyboard toggle now explicit | Language/currency use one-line hints; 12 px version footer is close to the edge in compact; no About card anymore; card borders and segmented controls are visually heavy. |
| **Detail / settle** | Amount/status hierarchy is clear; destructive action separated | Delete is a full-width secondary button at the bottom; status chip and detail labels use mixed sizes; no disabled/mark-state distinction beyond text. |
| **Modals** | Large, legible keys; strong focus | Date cells are 30 px high; month navigation is 36 px; keyboard keys are 44 px high; sheet and card both use heavy frames; the OS keyboard is an entirely different visual language. |

---

## 7. Audit conclusions and design direction

### Keep

- Monochrome, no colour, no shadows, no animation.
- Large numeric values and a strong brand line.
- Full-width forms and large primary actions.
- One-bit icon language and pixel type.
- Direct, short labels.

### Change

- Introduce a **single token/metric layer** before any visual redesign.
- Remove one frame layer from cards, rows, tiles, and fields; rely on spacing and one hairline.
- Define **role-based typography** and a physical-size table; stop using raw `UI_FONT_*` values in screen code.
- Raise touch targets to 56 px where the finger interacts; reclaim space from borders and decorative padding.
- Give static localized copy a **line/character budget**; wrap or shorten it. Use ellipsis only for user-entered dynamic values.
- Make one primary action per empty state.
- Define default/focused/selected/invalid/disabled states in 1 bit.
- Add a caret and focus affordance for the OS keyboard, and document the two input modes.
- Coalesce full-frame presents and validate ghosting on hardware.
- Keep the native 800×480 layout as the density reference; treat 400×240 as a compact/legibility mode with an explicit type map.
- Do not add portrait or desktop-like spacing: the product is a horizontal 86×52 mm instrument.

### Do not

- Do not increase global margins or use decorative whitespace to imitate a phone app.
- Do not add colour, gradients, shadows, transparency, animation, or new dependencies.
- Do not change the financial model, persistence format, or data semantics in this phase.
- Do not assume the preview is the final product; every visual change needs a physical Sticky check.

---

## 8. Audit limitations

- This phase is code/preview-based; the physical proofs are printed-size references, not a measurement of panel ghosting, viewing angle, or finger ergonomics.
- Current compact previews are 400×240 logical; the physical result is produced by the host's 2× display scale.
- Demo data can hide real-world text lengths; all PT-BR/EN-US strings still need length tests.
- No formal usability sessions yet.
- Portrait is out of scope for this hardware/usage constraint.
- The OS screen keyboard is an external system surface; its final appearance is controlled by SolarOS.

**Acceptance for this audit:** the three documents exist, reference concrete files/lines, include native/compact previews and physical-size reasoning, and propose a tokenized system without changing functional code or data.
