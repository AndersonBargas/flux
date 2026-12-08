# Compact Editorial — graphic foundation

## Ownership

- `tokens.json` is the source of truth for shared geometry and font-face selection.
- `main/ui_tokens.h` is generated, committed and checked by `make tokens-check`. Change JSON, run `python3 scripts/gen_ui_tokens.py`, commit both.
- Clay owns component geometry, padding, gaps and alignment. U8g2 owns the 1-bit raster. No screen should compensate for font metrics by adding arbitrary baseline offsets.
- Coordinates passed to UI/Clay are logical layout pixels: 800×480 or 480×800 for Sticky. Scale 2 maps them to a 400×240 or 240×400 framebuffer. Physical font faces are chosen independently; do not divide the nominal font name by two.

## Geometry

The spacing scale is 2, 4, 6, 8, 12, 16, 20, 24 and 32 logical pixels. The standard screen margin is 24; Home retains a deliberate 20-pixel editorial inset until the component review. Ordinary separators and outlines use 2 logical pixels (1 raster pixel at Scale 2); emphasis uses 4. Standard radius is 4. Chips, tiles and compact corners have named exceptions. The preferred interactive target is 80 logical pixels; existing smaller controls remain a migration backlog, not a validated accessibility claim.

Quantize shared edges rather than positions and widths independently: for scale S, raster width = floor((x + w)/S) - floor(x/S). This keeps adjacent fills adjacent. Rectangles are half-open. A zero-size fill or zero-thickness stroke draws nothing. Rounded corners are clamped to valid dimensions.

## Typography

| Role | Existing enum | Scale 1 bitmap face | Scale 2 bitmap face |
| --- | --- | --- | --- |
| Caption | UI_FONT_12 | FreeUniversal 11 | 11 |
| Body | UI_FONT_16 | 14 | 11 |
| Strong body | UI_FONT_20 | 17 | 14 |
| Title | UI_FONT_24 | 20 | 17 |
| Headline | UI_FONT_28 | 25 | 20 |
| Display | UI_FONT_40 | 35 | 25 |

Compact display faces retain intermediate sizes for fitting long monetary values instead of jumping straight from 25 to 17. Use the largest face fitting the actual track. A 44-logical-pixel control is reserved for short labels; long localized actions require a measured larger control (80 logical pixels is preferred). The gallery deliberately retains its undersized long-label stress case so it cannot be mistaken for an approved layout.

Regular and bold use the same role table. The numbers identify bitmap faces, not exact glyph heights. Use `ui_font_metrics()` for ascent, positive descent, cap height, height and line height in logical pixels. The same face must be used for measuring and rasterizing. Use `UI_ALIGN_FONT_BOX` for a full font envelope, `UI_ALIGN_ASCENT_AXIS` for optically centered controls (clamped to keep descenders inside the leaf), and `UI_ALIGN_CAP_AXIS` for headings sharing an icon axis. Native Clay single-line text reports logical ascent as its measured height and rasterizes at `box.y + ascent`; stacked labels reserve descent as bottom padding. Multiline controls retain the full line pitch to prevent collisions. Font reference and baseline mode are unchanged. At Scale 2, ascent and descent are converted to logical units before layout and converted back only at rasterization.

## Validation

`make compact-test` verifies token synchronization, metrics for all roles and weights, adjacent odd-sized raster edges, divider thickness, degenerate drawing and the header's optical alignment in all four supported display modes. The existing preview suite checks Clay use and in-bounds touch rectangles. These are necessary but not sufficient for visual or physical touch approval.

This stage establishes the shared foundation. A component-by-component migration, Component Gallery, fresh visual scores, stress cases and real Sticky interaction validation are separate stages. Existing local layout dimensions are not all tokens yet; replace them when rebuilding their components rather than applying an indiscriminate global search-and-replace.
