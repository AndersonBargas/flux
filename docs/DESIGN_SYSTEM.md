# Flux — Design System (Phase 1)

**Status:** proposal for the current Flux codebase. This document accompanies [UX_AUDIT.md](UX_AUDIT.md) and does not change the app, data model, or persistence format.

---

## 1. Purpose

Flux is a **pocket financial instrument**, not a small phone app. It runs on a 3.97-inch, 800×480, 1-bit e-paper panel with an active area of approximately 86×52 mm, held horizontally. The design system exists to make that instrument:

- readable at arm's length on a 236 px/inch panel;
- fast to scan and operate with a thumb;
- visually quiet, with content before chrome;
- predictable in both EN-US and PT-BR;
- inexpensive to refresh on e-paper;
- implementable in C with the existing pixel fonts and 1-bit primitives.

The system does **not** add colour, shadows, transparency, animation, network features, or dependencies. It does **not** change the financial model.

### Design principles

1. **Instrument, not portal.** One screen, one job. Fewer choices, stronger hierarchy.
2. **Content before decoration.** Remove a line before adding a line. Borders must earn their ink.
3. **Whitespace is organisation, not luxury.** Keep margins compact; use gaps to group, not to inflate.
4. **Monochrome is the material.** Use inversion, weight, scale, and position; never colour or grey.
5. **Density is a feature.** Preserve useful rows and controls; do not trade information for oversized decoration.
6. **Touch is physical.** Size controls in millimetres on the actual panel, not in desktop pixels.
7. **Static type must fit.** Reserve truncation for user-entered names, not for fixed labels or hints.
8. **Validate on the panel.** Previews are evidence; the Sticky's glass, lighting, ghosting and finger are the acceptance environment.

---

## 2. Hardware constraints and units

| Constraint | Decision |
| --- | --- |
| 800×480, 1-bit | Design at 800×480 native pixels; no grey, colour, alpha or shadows |
| 86×52 mm | Approximately 236 px/inch; 1 px ≈ 0.108 mm |
| Horizontal only | No portrait layout in this system |
| E-paper | Static screens; no animation; minimise full-frame transitions and large black floods |
| Touch | Minimum physical target governed by mm, not the web's 44 px convention |
| Firmware | Existing u8g2 subset, pixel fonts 12/16/20/24/28/40, 1-bit primitives |

**Unit convention:** all tokens in this document are **native 800×480 pixels**. At the compact 400×240 logical canvas the UI is drawn at half coordinates and the host presents it at 2×; the physical token result is the same for spacing and hit rectangles, but *not* for type (the current compact font map intentionally enlarges type). Validate both modes.

Do not introduce 16:9 desktop-like margins or a second visual language for the compact mode.

---

## 3. Design tokens

### 3.1 Spacing

Use a 4 px base. The scale is deliberately compact.

| Token | px | mm | Use |
| --- | ---: | ---: | --- |
| `space-0` | 0 | 0 | flush |
| `space-1` | 4 | 0.43 | hairline separation, icon optical nudge |
| `space-2` | 8 | 0.86 | icon/text gap, compact internal gap |
| `space-3` | 12 | 1.29 | field/button gap, card inner rhythm |
| `space-4` | 16 | 1.72 | card padding, list row horizontal padding |
| `space-5` | 24 | 2.58 | screen margin, modal gutter, section gap |
| `space-6` | 32 | 3.44 | larger section break only |
| `space-7` | 48 | 5.16 | exceptional separation, not a default |

**Do not increase the 24 px screen margin.** The current 24 px margin is already 2.6 mm, a large fraction of a 52 mm height. Reclaim space from nested borders and oversized cards instead.

### 3.2 Grid and scaffold

| Token | Value | Notes |
| --- | ---: | --- |
| `screen-width` | 800 | native |
| `screen-height` | 480 | native |
| `margin` | 24 | left/right |
| `content-width` | 752 | `800 - 2*24` |
| `header-height` | 64 | title, back, action |
| `content-top` | 80 | first content row |
| `gutter` | 16 | two-column cards |
| `two-column-width` | 368 | `(752 - 16) / 2` |
| `footer-height` | 56 | page controls/primary action band |
| `list-row-height` | 72 | preferred |
| `form-field-height` | 60 | preferred |
| `card-padding` | 16 | no extra nested padding |

The scaffold defines a safe top/bottom rule: the content must not rely on the last 8 px of the panel. The compact Settings footer at the current 468 px baseline is a violation (see audit F-18); the next implementation must reserve a bottom safe area.

### 3.3 Shape and stroke

| Token | Value | Use |
| --- | ---: | --- |
| `radius-control` | 8 | fields, small buttons |
| `radius-card` | 10 | cards and list rows |
| `radius-sheet` | 12 | modal cards/sheets |
| `radius-pill` | height/2 | chips, selected pills |
| `stroke-hairline` | 1 | dividers, secondary outlines |
| `stroke-control` | 2 | interactive frame |
| `stroke-focus` | 2 | focus/selection emphasis |
| `stroke-none` | 0 | surfaces that need no frame |

Current code uses 8/10/12/14/16 and 1/2/3 px strokes. Normalise to the four values above. The 3 px field frame and 3 px modal border are too heavy for a small panel; use 2 px and inversion/position for emphasis.

### 3.4 Typography

Flux uses a pixel face. The face is part of the identity and should be preserved; legibility is improved through size, weight and spacing, not by switching to a smooth desktop font.

#### Physical roles

| Role | Native target | Physical | Use |
| --- | ---: | ---: | --- |
| `display` | 40 px | 4.30 mm | Home brand only |
| `title` | 28 px | 3.01 mm | Screen header, card title, empty-state title |
| `subtitle` | 20 px | 2.15 mm | Row title, section heading, primary amount |
| `body` | 16 px | 1.72 mm | Hints, secondary copy, field labels at native |
| `caption` | 12 px | 1.29 mm | Status/meta only; never a paragraph |

`caption` is the absolute minimum and must not be used for essential instructions. If a hint is essential, use `body` at 16 px or preferably `subtitle` at 20 px; at 236 px/inch, 12 px is only about 1.3 mm and is not a reading size.

#### Current implementation mapping

The current code requests a font and maps it through `main/ui.c:123-129`:

| Requested | Scale 1 physical | Scale 2 physical |
| --- | ---: | ---: |
| 12 | 16 | 24 |
| 16 | 20 | 24 |
| 20 | 28 | 32 |
| 24 | 28 | 32 |
| 28 | 28 | 40 |
| 40 | 40 | 40 |

This means the *requested* size is not the physical size. For the next phase, introduce role names (`display/title/subtitle/body/caption`) and make the mapping table explicit. A screen must not pass raw `UI_FONT_20` where it means “subtitle”; it should pass the role.

The compact 400×240 renderer is a **legibility-compatible mode**: it intentionally uses larger physical type. If exact physical parity with native is required, additional logical faces (for example 8/10/14 px) would need generated assets; that is a separate, explicit decision. Do not silently change the compact mapping while calling it “the same layout”.

#### Type rules

- Maximum of three type roles on a screen, excluding the display brand.
- No 24 vs 28 ambiguity: use `title` or `subtitle`, not both for the same level.
- Bold is for emphasis, not for every label.
- Body copy is left-aligned; amounts and dates are right-aligned; do not center paragraphs.
- Avoid all-caps for PT-BR/EN-US prose; the small pixel face loses accents/diacritics at distance.
- One line per static hint at native; two lines only where the layout explicitly reserves line height.
- Truncation policy: user names/account labels may ellipsize; fixed copy must fit or wrap.

### 3.5 Touch

Physical target rule:

| Token | px | mm | Use |
| --- | ---: | ---: | --- |
| `touch-primary` | 64 | 6.88 | primary buttons, empty-state CTAs, header actions |
| `touch-secondary` | 56 | 6.02 | secondary controls and page arrows |
| `touch-dense` | 48 | 5.16 | absolute dense minimum; never for destructive/primary actions |
| `row-height` | 72 | 7.74 | list row hit area |
| `field-height` | 60 | 6.45 | form field |
| `modal-key-height` | 48–56 | 5.2–6.0 | keyboard/keypad/date controls |

The current 36 px page arrows, 36 px checkbox rows, 36 px month navigation and 30 px date cells fail this rule. Increase them or make the surrounding row the target. Do not compensate with extra margins. A 56 px target is 6.0 mm; 64 px is 6.9 mm; both are still compact enough for an 86 mm-wide instrument.

### 3.6 Colour, elevation and motion

| Token | Value |
| --- | --- |
| `ink` | black (u8g2 draw colour 1) |
| `paper` | white (u8g2 draw colour 0) |
| `inverted` | black surface + white content |
| `elevation` | none |
| `motion` | none |
| `opacity` | not available; use line/fill/pattern states |

No grey. A “disabled” state cannot be a 50% alpha; use a 1 px outline, no fill, and a predictable label. No shadows; no soft elevation.

### 3.7 Icon grid

| Token | Value |
| --- | ---: |
| `icon-sm` | 20 |
| `icon-md` | 28 |
| `icon-lg` | 40 |
| `icon-stroke` | 2 |
| `icon-tile-sm` | 40 |
| `icon-tile-lg` | 56 |
| `icon-tile-radius` | 10 |

Use one grid and one stroke. Do not mix a 50 px tile with a 56 px tile in the same screen. Remove the nested icon tile on secondary cards where the icon can sit directly on the card surface. Keep a tile only for the primary home card, empty states, or a genuinely prominent destination.

---

## 4. Components

The following specifications are the target system. They are intentionally compact and reuse the current font/primitive capabilities where possible.

### 4.1 Screen scaffold

```
┌──────────────────────────────────────────────┐ 0
│ back 56           title 28          action   │ 0–64
│ ──────────────────────────────────────────── │ 60–64 hairline
│                                              │
│ content starts at 80                         │
│                                              │
│ footer / primary action at 424–480           │
└──────────────────────────────────────────────┘ 480
```

- Header height 64; divider 1 px at y=60.
- Back and action targets 56×56 (minimum secondary target); the header is 64 high.
- Screen title uses `title` 28; do not reuse the brand `display` 40 inside headers.
- Content starts at 80; no ad-hoc 82/74 starts.
- Footer band 56; page controls and save actions share it.

### 4.2 Header

- Title: `title`, one line, ellipsis only if the localized title cannot fit.
- Back/action: icon 28, target 56×56; no decorative frame around the header.
- A header action must have a visible meaning; `+` is acceptable only when the screen title supplies context (Accounts +, Entries +, Rules +). Trash is always followed by a confirmation.
- Delete and add never appear side by side without labels.

### 4.3 Card

- One 1 px rounded frame (`radius-card`) or no frame when the card sits in a clearly separated band.
- Padding 16; icon 28/40 direct or one tile; no frame inside a frame.
- Title `subtitle` (20/28 depending scale); hint `body` (16) at native.
- Primary/selected card: invert the whole card; only one per screen.
- Card heights derive from content: 96–112 for home, 112–128 for registrations; avoid 168 px unless the extra height is used for a second information line.
- Hover/pressed state: not drawn; e-paper cannot animate. Use focus inversion only for a selected control if it changes on release.

### 4.4 List row

- One row per item, height 72 (or 80 where two lines are required).
- No full frame; use one 1 px divider between rows. The row hit area is the full 72 px.
- Primary text `subtitle` 20/28; secondary `body` 16; amount `subtitle` bold; status `caption` or `body` depending importance.
- Amounts right-aligned on a fixed 224 px column; status aligned under it.
- Selected row: invert, but only while pressed/selected; avoid permanent inversion on lists.
- Empty state replaces the row area, not a row with “no data”.

### 4.5 Form field

- Height 60; radius 8; 1 px frame at rest; 2 px focus; 2 px invalid.
- Label `body` at native, value `subtitle`; no 12 px value.
- One line of value, ellipsis for user data only.
- Focus border plus caret for the OS keyboard (phase 4).
- Invalid: 2 px border plus one inline `body` error line under the field; do not rely only on a toast.
- Disabled: 1 px outline, no fill; the control remains visible.
- Placeholder uses the same visual weight as value but no bold; “Tap to type” is a placeholder, not a label.

### 4.6 Buttons

| Style | Height | Treatment |
| --- | ---: | --- |
| Primary | 56–64 | black fill, white label, radius 8, label `subtitle`/`title` depending context |
| Secondary | 48–56 | 1 px frame, black label, no fill |
| Ghost | 48 | text/icon only, no frame |
| Destructive | 56 | secondary frame or confirmation action; never a permanent primary black bar |

- One primary action per screen/band.
- Disabled: 1 px outline, label at normal weight, no fill; do not use a grey.
- Full-width Save buttons at the bottom are appropriate; do not add a second bordered container around them.

### 4.7 Segmented selector

- Height 48–56 (48 only as the absolute dense minimum); 1 px outer frame; selected half filled black with white label.
- Label `subtitle`/`body`; both halves are 44+ high targets.
- Selected state must not rely only on a thin line; inversion is the strongest 1-bit signal.
- Disabled segment: outline only, label without fill; no interaction.
- Never use a segment for more than two choices at this size; use a picker.

### 4.8 Checkbox

- Target 56×56; box 24–28; label `body` 16.
- Checked: black fill + white check, or black box + white check depending surrounding surface.
- The whole row is tappable; the box is not the only target.
- Disabled: outline box, no fill.

### 4.9 Pagination

- Previous/next targets 56×56, not 52×36.
- Count `caption`/`body` centered; display “1 / 3”.
- Disabled direction: 1 px outline only, no arrow fill; no ambiguity with enabled.
- Page index resets when the list changes; the count reflects the filtered list.
- Page size derives from the row area and row height; do not hardcode 3/4 per screen.

### 4.10 Modals and sheets

- **Sheet** (keyboard/keypad): white surface with a 2 px top divider; no outer border on the sheet itself.
- **Dialog** (date/picker/confirm): radius 12, 1 px frame, 24 px gutter; one title, one content region, one action row.
- Keyboard keys: minimum 48 px high; use 52–56 where the sheet allows; 2 px key frames at most.
- Keypad keys: minimum 56 px high; action row 56.
- Date cells: minimum 48×48 for the hit area (current 30 px high is not acceptable); consider making the entire date row a horizontal ribbon if a 7×6 grid cannot meet the target.
- Month/year navigation: 56×56; do not use 36 px.
- Picker rows: 56–64 high; selected row inverted; one cancel action in the header.
- The OS keyboard is an external system surface; Flux owns only the field focus/caret and must leave room for the overlay.

### 4.11 Empty state

- Icon 56; title `title` 28; hint `body` 16; primary CTA 64 high.
- One primary action only. If the header already has `+`, either hide the header action when empty or make the centered CTA the only add path.
- Center the group in the usable area, not at a hardcoded y.
- Keep the hint to one line at native; allow two lines only with explicit line height.

### 4.12 Feedback and states

| State | Visual |
| --- | --- |
| Default | 1 px outline / no outline by surface role |
| Focused | 2 px outline; caret for text |
| Selected | Inverted fill; one per group |
| Invalid | 2 px outline + inline `body` error; error toast only for submit-level failures |
| Disabled | 1 px outline, no fill, normal label; no tap action |
| Success | Toast 56 px high, bottom safe area; no animation |
| Error | Toast + field inline error where applicable; no colour |
| Pressed | No animation; release activates; optional brief inversion only if hardware refresh allows |

Do not invent a grey disabled state. Do not animate a spinner or progress bar.

### 4.13 Toast

- Height 56; margin 24; `body` 16; one line or two short lines.
- Bottom safe area; it must not cover the current primary action or the OS keyboard's active field.
- Duration long enough to read, but no repeated full-frame refresh while visible.
- Success and error use the same monochrome treatment; the leading `!` is the error cue.

---

## 5. Accessibility and legibility

- **Physical target:** 64×64 px preferred (6.9 mm); 56×56 px for secondary; 48×48 only as an absolute dense minimum. No essential control below 48 px.
- **Type:** body ≥16 px native; caption 12 px only for nonessential metadata. A hint that is needed to complete the task is body.
- **Hierarchy:** exactly one `display` on home; one `title` per screen; `subtitle` for rows; `body` for instructions; `caption` for status.
- **Labels:** icon-only actions should be limited to back, add and delete where the screen context is unambiguous. Add a visible title or label on destructive actions.
- **Focus:** OS keyboard text editing needs a caret/selection, not only a 3 px border. Physical keyboard focus traversal is a roadmap item.
- **Language:** all copy goes through `main/strings.inc`; no hardcoded English/Portuguese in screens. Use the existing `i18n.c` month/weekday helpers.
- **Contrast:** black on white or white on black only. Thin 1 px lines can disappear at a distance; use 2 px for icons and interactive outlines.
- **Motion:** none. Do not add transitions that require refreshes.

---

## 6. Internationalization rules

- Fixed strings have a **screen/component budget**, not just a buffer.
- At native 800×480, every static hint must fit in one line or use an approved two-line block. PT-BR is often longer; budget for the longer language.
- `ui_text_fit` may ellipsize user-entered account/entry names and dynamic paths. It must not be used to hide a fixed instruction.
- Keep labels short: “Contas”, “Lançamentos”, “Recorrentes”, “Saldo”, “Lembretes”, “Ajustes” are preferable to long paraphrases.
- Dates and numbers: use `flux_i18n_date_full`, `flux_i18n_month_short`, `flux_money_format`; do not assemble locale-sensitive strings in screen code.
- The Settings language labels are `EN-US`/`PT-BR`; keep them as locale identifiers, not translated prose.
- Test at both scales with the longest PT-BR and EN-US strings. A phase-3 acceptance gate is: **zero truncated static strings at 800×480 and 400×240**.

---

## 7. E-paper rendering rules

The host exchanges full 1-bit frames (`main/main.c:111-123`, `358-370`). The app does not expose partial monotone refresh to screens, so the design system must reduce the cost of each frame:

1. **Coalesce changes.** Do not present for a pointer move, a hover, or a toast tick unless the pixels changed.
2. **One refresh per completed interaction.** Avoid refreshing on press and release separately.
3. **Use fewer black acres.** Large inverted surfaces are useful for one primary card or one selection; they are expensive for ghosting. Prefer one inverted element per screen.
4. **Prefer hairlines and whitespace to frames.** Fewer edges mean fewer high-contrast transitions.
5. **No animation.** No blinking cursors, spinners, sliding sheets or fades.
6. **Validate ghosting** after a black-to-white screen transition, a keyboard open/close, and a page change. The preview cannot show this.
7. **Keep the pixel grid.** Do not introduce anti-aliased or smoothly scaled assets; e-paper and the 1-bit pipeline will lose them.
8. **Respect the bottom/top safe edge.** The panel's bezel and refresh area make the last pixels unreliable for essential content.

---

## 8. Implementation map

| Layer | File(s) | Planned role |
| --- | --- | --- |
| Tokens | new `main/ui_tokens.h` | Spacing, radii, stroke, type roles, touch, safe areas |
| Metrics/layout | `main/ui.h`, `main/ui.c` | `ui_metrics_t`, role-based fonts, text metrics, scale mapping |
| Primitives | `main/ui.c` | `ui_text`, `ui_button`, `ui_field`, `ui_segment`, `ui_checkbox`, `ui_page_footer`, `ui_icon` |
| Scaffold/components | `main/screen_util.h` | Header, empty state, page controls, toast |
| Screens | `main/screens.c` | Use tokens/components only; no literal spacing |
| Modals | `main/modals.c` | Use modal tokens; no duplicated key sizing |
| Interaction/state | `main/app.c`, `main/app.h` | Focus, disabled, invalid, selected, text cursor, OS keyboard |
| Persistence | `main/store.c`, `main/common.h` | Unchanged (no data model change in this phase) |
| Preview | `tools/preview.c` | Native + compact + physical-size references; golden images |
| Tests | `tests/core_test.c`, `tests/ui_flow_test.c`, `tests/compact_test.c`, `tests/device_harness.c` | Token/geometry regression, PT/EN, touch, keyboard |

No new dependency is needed. New pixel sizes, if the compact mode needs exact physical parity, are generated font assets; that is an explicit asset decision, not a new runtime library.

---

## 9. Acceptance criteria for the design system

A design-system implementation is accepted when:

1. A token audit finds no raw spacing/radius/type literals in `screens.c`/`modals.c` except layout-specific coordinates that reference a token or a named component.
2. Native 800×480 previews have no static-string truncation in EN-US or PT-BR, and no overlap of text, frames or touch rectangles.
3. Compact 400×240 previews pass the same content/overlap checks; the type mapping is explicitly documented and physically measured.
4. Every primary touch target is ≥64×64 px; every secondary target is ≥56×56 px; 48 px is permitted only where the whole row is also a target. Date cells, page arrows and checkboxes are included.
5. One frame per surface; no nested decorative frames; inverted surfaces are used only for primary/selected emphasis.
6. The UI has explicit default, focus, selected, invalid and disabled states, all renderable in 1 bit.
7. The app still passes the host tests and the compact/device harness.
8. A physical Sticky validation covers home, registrations, one list, one form, date picker, keyboard open/close and a black-to-white transition.
9. No financial logic, data format, or public behaviour changes are introduced by a visual-only phase.

---

## 10. Non-goals and guardrails

- No colour, greys, transparency, shadows, gradients or animation.
- No desktop/tablet-like margins; no increase of the 24 px margin without a measured need.
- No new runtime framework or UI dependency.
- No portrait layout in this hardware/usage scope.
- No data-model or persistence changes in this phase.
- No use of a browser-style 44 px target as a justification for 3.9 mm controls.
- No “pixel-perfect” claim from a raster preview alone; the panel is the final acceptance.

The next document, [UX_ROADMAP.md](UX_ROADMAP.md), turns these decisions into an incremental implementation sequence with file-level dependencies and acceptance gates. The layout-engine study and isolated five-size PoC are in [RESPONSIVE_LAYOUT.md](RESPONSIVE_LAYOUT.md).
