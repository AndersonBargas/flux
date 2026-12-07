# Compact Editorial — components

The graphic foundation is defined in `tokens.json` and `foundation.md`. The
component layer lives in `main/ui_components.c` (geometry contracts) and
`main/ui.c` (rasterization). Screens supply state, content and their available
outer rectangle. They do not reconstruct the geometry of individual controls.

## Composition contract

`ui_component_layout()` accepts a small declarative tree of parent-indexed
nodes, with FIXED, GROW and FIT sizing, padding, gap, and cross/main-axis
alignment. Clay calculates the bounds in logical pixels. The adapter verifies
positive dimensions, containment in each parent and non-overlap of siblings,
then translates bounds into screen coordinates. A failed layout increments
the existing Clay failure counter; native preview tests reject any such frame.
Do not silently redraw a failed component using screen-specific offsets.

| Component | Contract |
| --- | --- |
| Header | Back hit area, glyph, title, action, divider |
| Button | Hit area, measured label or centered glyph |
| Field | Label, value, divider, selected value font |
| Checkbox | Hit area, checkbox face, check glyph, text |
| Segmented control | Two complete hit areas, faces, label slots; stable typography on selection |
| List row | Main track, up to three metadata tracks, separator |
| Pagination | Previous/next hit areas, page and range labels |
| Empty state | Centered icon/text/action group, optional action hit area |
| Stepper | Minus, value, divider and plus |
| Editor | Context label, live value, optional action, divider |
| Confirmation | Title, message and two equal action areas |
| Settings section | Title, explanation, segment geometry and divider |

Touch adapters must use the same returned geometry as rendering. Button and
field outer rectangles are already the hit areas; segments and pagination
return individual targets. `ui_label_box` bounds text horizontally and
vertically, preserves UTF-8 boundaries, and uses the shared type metrics.
Text/icon rasterization inside a Clay leaf remains the renderer's job.

## Validation and scope

`make compact-test` exercises component containment, gaps, shared axes,
text pixel presence, stable hit rectangles and divider thickness at all four
supported resolutions. `make preview` renders existing screen scenarios.
The Component Gallery (roadmap item 3) will render individual components
and a matrix of content, interaction and error states. Full screen composition
migration (item 4), performance profiling on physical Sticky and final visual
scoring (item 5) remain separate stages. Calendar/keypad grid layout and
specialized transaction amount/summary panels still use screen-local
composition; their reusable controls already use the shared layer.
