# Flux — Incremental UX/UI Roadmap

**Phase:** 1 (audit and design system) complete as documentation only.  
**Scope:** horizontal 800×480 reTerminal Sticky; compact 400×240 is a rendering mode, not a second product.  
**Constraint:** preserve financial logic, persistence, data model, 1-bit rendering and no network.

The order below is intentional: establish tokens and component contracts before changing the look; validate every visual change on the physical panel before calling it final.

---

## 1. Visual baseline and references

| Reference | File |
| --- | --- |
| Native contact sheet | [audit/contact-sheet-800.png](audit/contact-sheet-800.png) |
| Compact contact sheet | [audit/contact-sheet-400.png](audit/contact-sheet-400.png) |
| Physical print proof (86×52 mm, 300 dpi) | [audit/home-physical-300dpi.png](audit/home-physical-300dpi.png) |
| Compact physical proof | [audit/home-compact-physical-300dpi.png](audit/home-compact-physical-300dpi.png) |
| Audit | [UX_AUDIT.md](UX_AUDIT.md) |
| Design system | [DESIGN_SYSTEM.md](DESIGN_SYSTEM.md) |

The preview harness is `make preview`; it writes native and `-small` images under `build-host/screens/` (`tools/preview.c:77-89`). The physical proofs are 1016×614 PNGs tagged at 300 dpi; print them at 86×52 mm for a size check.

---

## 2. Phase 0 — Audit and design system (this phase)

**Deliverables**

- `docs/UX_AUDIT.md`
- `docs/DESIGN_SYSTEM.md`
- `docs/UX_ROADMAP.md`
- Current native/compact previews and physical-size proofs under `docs/audit/`

**Guardrails**

- No functional code change.
- No data-model, persistence or i18n content change required for this phase.
- No claim that a preview is a physical-panel acceptance.

**Exit criteria**

- Findings reference concrete files/lines.
- The token and component proposal is internally consistent.
- Current 800/400 previews and physical proofs exist.
- The next phases have files, dependencies, risks and acceptance gates.

---

## 3. Phase 1 — Token and metrics foundation (no visual redesign)

**Goal:** create the vocabulary before changing the pixels.

**Files**

- New `main/ui_tokens.h` (spacing, radii, strokes, touch, type roles, safe areas).
- `main/ui.h`, `main/ui.c` (role → font/metrics mapping; no layout redesign).
- `main/screens.c`, `main/modals.c`, `main/screen_util.h` (replace literals with tokens in a mechanical pass).
- `tools/preview.c` plus preview naming/check scripts.
- Existing tests.

**Work**

1. Define the tokens from `DESIGN_SYSTEM.md`.
2. Add role names for type (`display/title/subtitle/body/caption`) while preserving the current physical output at scale 1.
3. Make the scale-2 font mapping an explicit table. Do not change it silently.
4. Replace `UI_MARGIN`, header/card/row/field/button/page values with token names; keep a temporary compatibility layer where a literal is layout-specific.
5. Add a small geometry report to the preview tool or a script: text bounds, hit bounds, overlap checks.

**Dependencies:** none beyond the current codebase.

**Risks:** mechanical refactor can change a coordinate by a few pixels; hit rects may drift; preview canvas setup has shared display-info behavior (`main/canvas.c` uses a static display info) and must be set up correctly for each render.

**Acceptance criteria**

- Visual output at 800×480 is pixel-identical or within an explicitly reviewed 1–2 px delta.
- 400×240 compact output preserves current layout and font sizes.
- `make test`, `make ui-test`, `make compact-test`, `make device-test`, and preview generation pass.
- No functional file or data path changes.
- Token audit lists any remaining literals and why they are layout-specific.

---

## 4. Phase 2 — Component kit and de-duplication

**Goal:** one implementation per visual component.

**Components**

- Header/scaffold (`s_header`, `s_header_add`, `s_header_delete` consolidated).
- Card and list row.
- Form field, label, error line.
- Primary/secondary/ghost button.
- Segmented selector.
- Checkbox.
- Page controls.
- Empty state.
- Keyboard/keypad/date/picker/confirm modal surfaces.
- Toast.

**Files**

- `main/screen_util.h`, `main/ui.h`, `main/ui.c`, `main/screens.c`, `main/modals.c`.
- `tests/ui_flow_test.c`, `tests/compact_test.c`, `tests/device_harness.c`.

**Sequence**

1. Header/scaffold and page footer (shared by most screens).
2. Empty state and list row (accounts, entries, rules, timeline, balance, reminders).
3. Field and button (forms and modals).
4. Segment/checkbox and selection states.
5. Modal surfaces and key primitives.

**Dependencies:** Phase 1 tokens. Do not start with the home screen; it is the most visible and the most tempting to over-decorate.

**Risks:** hit-order changes; modal fallback; keyboard layout; existing test taps use action IDs but need geometry checks; source files are large.

**Acceptance criteria**

- Each component has one implementation and one documented API.
- No screen contains a duplicate button/card/field implementation.
- Native/compact previews show no overlap and no lost hit area.
- All existing flows and persistence tests pass.
- No financial logic or data-format change.

---

## 5. Phase 3 — Typography, spacing and i18n fit

**Goal:** make the instrument legible at 86×52 mm without adding margins.

**Files**

- `main/ui.c`/`ui.h` type mapping.
- `main/screens.c`, `main/modals.c` role usage.
- `main/strings.inc` and `main/i18n.c` only for line-length budgets or approved wording; do not change data strings.
- `docs/DESIGN_SYSTEM.md` and `docs/audit/` previews.

**Work**

1. Apply the role scale: display/title/subtitle/body/caption.
2. Replace raw `UI_FONT_*` calls with roles.
3. Define one- and two-line hint rules; wrap or shorten static copy.
4. Set PT-BR/EN-US character budgets; test the longer language.
5. Restore safe bottom/top margins; remove the 468 px Settings footer collision.
6. Keep the 24 px screen margin; reclaim space from borders and decorative padding.

**Dependencies:** Phases 1–2. If exact compact/native physical parity is required, decide explicitly whether to add generated 8/10/14 px pixel faces; otherwise document the compact mode's larger physical type.

**Risks:** longer PT-BR copy; text metrics with UTF-8 accents; font-height changes; the current compact mapping can flatten hierarchy if extended without a table.

**Acceptance criteria**

- No fixed EN-US or PT-BR string is truncated at 800×480 or 400×240.
- Essential hints are body-size or explicitly wrapped; captions are nonessential metadata.
- No type role is used for two competing hierarchy levels on the same screen.
- Physical print proof at 86×52 mm is reviewed.
- Existing tests pass; no data/model change.

---

## 6. Phase 4 — Touch, states and accessibility

**Goal:** make every primary action reliable with a finger and honest about its state.

**Files**

- `main/ui.c`, `main/ui.h` (button/field/checkbox/segment primitives).
- `main/screens.c`, `main/modals.c` (target sizes).
- `main/app.c`/`app.h` (focus/caret/disabled/error state).
- `tests/ui_flow_test.c`, `tests/compact_test.c`.

**Work**

1. Raise page arrows, checkbox rows, date cells and month navigation to the 64/56 px target system (48 px only as an absolute dense minimum).
2. Expose disabled and invalid states in the component API.
3. Add inline error text under fields; keep submit-level toast for form errors.
4. Add a caret/selection indicator for OS-keyboard text editing.
5. Standardise tap-release threshold and page gesture behavior; no pressed animation.
6. Verify hit rects at 800 and 400; no target is clipped by a frame or the OS keyboard.

**Dependencies:** Phase 1 tokens, Phase 2 components.

**Risks:** increasing targets reduces content area; date grid may need a different control (row/ribbon) instead of a 7×6 grid; adding state members may touch app persistence if not kept transient.

**Acceptance criteria**

- Every primary target is ≥64×64 px; secondary targets ≥56×56 px; 48 px only where the whole row is a target.
- No overlapping hit rectangles at 800 or 400.
- Disabled controls cannot activate; invalid fields show inline text; focus is visible.
- OS keyboard editing shows a caret and the field updates on every accepted key.
- All tests pass; no data change.

---

## 7. Phase 5 — E-paper refresh and ghosting

**Goal:** keep the interface calm and avoid unnecessary full-frame updates.

**Files**

- `main/main.c` (present/coalescing loop).
- `main/app.c` (dirty marking, toast expiry, input handling).
- `main/ui.c` (large inverted regions, line weights).
- `tests/device_harness.c` (frame count checks).
- Physical test checklist.

**Work**

1. Coalesce pointer/key events so one completed interaction causes at most one present.
2. Avoid presenting on no-op focus, hover or toast tick.
3. Reduce permanent large inverted areas; define one primary inverted surface per screen.
4. Remove/avoid 3 px frames and unnecessary dividers.
5. Measure ghosting after black/white transitions and keyboard open/close on hardware.
6. Document the host's full-frame limitation; do not claim partial refresh the API does not provide.

**Dependencies:** Phase 2–4 visual decisions; hardware access.

**Risks:** host may repaint on resume/keyboard overlay; e-paper temperature/refresh mode varies; fewer redraws can make input feel late if not coalesced carefully.

**Acceptance criteria**

- A no-op loop does not submit frames.
- One tap/one completed edit produces at most one full app frame (the OS keyboard layer is separate).
- Ghosting after a scripted transition is acceptable on the physical Sticky.
- No animation, grey or colour introduced.

---

## 8. Phase 6 — Compact 400×240 and scale parity

**Goal:** make the compact mode a deliberate legibility mode, not an accident of the font map.

**Files**

- `main/ui.c` (`ui_scale` mapping).
- `main/main.c` (layout selection).
- `main/screens.c`/`modals.c` (any remaining scale-sensitive coordinates).
- `tools/preview.c` and physical proofs.
- `tests/compact_test.c`.

**Work**

1. Document the role → logical size → physical result table for scale 1 and 2.
2. Decide whether compact text stays intentionally larger or receives generated parity faces.
3. Validate that compact preserves the same information and hit targets as native.
4. Keep horizontal only; do not add a portrait layout in this hardware scope.
5. Do not increase margins to fill the compact canvas.

**Dependencies:** Phases 1–5.

**Risks:** font mapping changes can alter line heights/truncation; compact has 400×240 logical pixels and cannot show the same amount of text as 800×480; exact parity may require additional generated fonts.

**Acceptance criteria**

- The scale mapping is explicit in code and documented.
- Both 800×480 and 400×240 pass the no-truncation/no-overlap checks.
- Physical-size proofs are reviewed.
- Hit targets remain 56/48 px in physical terms.
- No portrait code is introduced under this hardware constraint.

---

## 9. Phase 7 — Hardware QA and release

**Goal:** make “validated on the Sticky” a repeatable gate, not a final anecdote.

**Checklist**

1. Install from the release artifact, not just the local build.
2. Home, registrations, one list, one empty state, one form, one detail, reminders.
3. Date picker, compact keyboard, OS screen keyboard open/close, custom keyboard toggle.
4. PT-BR and EN-US longest strings.
5. 800 native and 400 compact scales.
6. Black/white transition ghosting and refresh latency.
7. Touch targets across all four edges, especially page/date/checkbox.
8. Reboot/persistence/reload; no data format change.
9. Screenshot/print proof archived with the release.

**Acceptance:** the release is not “done” until the hardware checklist passes and the preview evidence is attached to the release/PR.

---

## 10. File dependency map

| Phase | Primary files | Depends on |
| --- | --- | --- |
| 0 | `docs/UX_AUDIT.md`, `docs/DESIGN_SYSTEM.md`, `docs/UX_ROADMAP.md`, `docs/audit/*` | current code/previews |
| 1 | new `main/ui_tokens.h`, `main/ui.[ch]`, `main/screen_util.h`, `main/screens.c`, `main/modals.c` | none (mechanical) |
| 2 | `main/screen_util.h`, `main/ui.[ch]`, `main/screens.c`, `main/modals.c` | 1 |
| 3 | `main/ui.[ch]`, `main/screens.c`, `main/modals.c`, `main/strings.inc` (length only) | 1–2 |
| 4 | `main/ui.[ch]`, `main/app.[ch]`, `main/screens.c`, `main/modals.c` | 1–3 |
| 5 | `main/main.c`, `main/app.c`, `main/ui.c`, `tests/device_harness.c` | 2–4 |
| 6 | `main/ui.c`, `main/main.c`, `tools/preview.c`, `tests/compact_test.c` | 1–5 |
| 7 | release/docs/tests | all |

---

## 11. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| Hit rectangles drift from visual rectangles | central hit registration in components; geometry tests at 800/400 |
| PT-BR strings exceed the budget | longest-language preview gate; wrap rules; no static ellipsis |
| Larger touch targets reduce content | reclaim nested borders/padding; no margin increase; page size derived from row area |
| E-paper ghosting from large inversions | one inverted surface per screen; hardware checklist; no animations |
| Compact/native hierarchy divergence | explicit role → physical table; decide parity policy before changing fonts |
| Refactor breaks financial flows | visual-only phases preserve `book.c`/`store.c`; run core/UI/device tests every phase |
| Source files remain monolithic | extract components incrementally; do not rewrite all screens at once |
| OS keyboard overlay/state conflict | explicit focus/caret state; start/hide job only when Flux owns it; fallback path tested |
| Preview setup shares display-info state | reset canvas setup per render; keep `tools/preview.c` deterministic (see current 800/400 render path) |

---

## 12. Metrics for sign-off

- **Static truncation:** 0 fixed strings truncated in EN-US or PT-BR at 800 and 400.
- **Touch:** 100% of primary targets ≥64×64 px; secondary ≥56×56 px; 48 px only as an absolute dense minimum.
- **Hierarchy:** max 3 roles per screen; one primary inverted surface.
- **Type:** body ≥16 px native; essential hint never caption-only.
- **Frame count:** no-op loop = 0 submitted frames; one completed interaction ≤1 app frame.
- **Ghosting:** pass the physical transition checklist.
- **Tests:** core, UI flow, compact, device, preview all green.
- **Data:** no format/model change; existing `.flux.tsv` loads unchanged.
- **Localization:** both language variants reviewed at physical size.

---

## 13. Recommended next step

Start with **Phase 1 only**: create `main/ui_tokens.h`, extract the role table, and replace literals mechanically without changing the rendered pixels. That gives the project a stable vocabulary and a safe place to make the visual decisions in Phases 2–4. Do not begin with a full home-screen redesign; it would hide regressions in the other eight screens and make the physical legibility check harder to interpret.
