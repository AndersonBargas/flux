# Flux Component Gallery

A host-only visual review tool. Every specimen uses the same C component
geometry, Clay adapter, FreeUniversal bitmap fonts, and U8g2 rasterizer as the
native application. The HTML catalog is a viewer for generated PNGs; it does not
imitate the device in HTML or require a network connection.

## Run locally

```sh
python3 -m pip install pillow
make gallery
```

Open `build-host/gallery/index.html` in a browser. The page embeds the full
frames and lossless crops, so the HTML can be moved or opened independently.
`make preview` remains the full-screen integration suite; use both suites.
Remove stale output with `make clean` after deleting or renaming stories.

## Review workflow

- Compare the same story in the four orientations/scales, in both EN and PT.
- Switch between native-pixel component crops and full screens. Inspect the
  measured bounds with the geometry overlay; amber denotes interaction
  regions and teal denotes other recorded geometry.
- Click the bitmap for a 2× nearest-neighbor inspection.
- Score appearance, usability, legibility, intuitiveness and Clay usage
  separately from 0–10. Mark pending, approved or needs changes and record
  the concrete issue.
- Export review JSON and import it on another machine or a subsequent build.
  Reviews are keyed by story, language, display mode and PNG SHA-256. A
  changed screenshot requires a new review. Browser storage is best-effort;
  export before closing if local storage is unavailable.
- A visual review is not a runtime interaction test. Use the native touch
  harness and real Sticky device before approving interaction behavior.

## Coverage and gates

The story registry in `tools/gallery.c` covers 32 scenarios in 15 families,
each in two languages and four modes (256 PNGs). It includes compact and
normal component heights, long UTF-8 text, signed/zero/maximum amounts,
field focus/error/placeholder states, both segmented selections, pagination
boundaries, editor context, dialogs, empty states, settings, icons and badges.

The renderer records specimen bounds, visible ink, layout calls, fallbacks,
and target dimensions. The catalog generator rejects missing/duplicate
frames, incomplete language/display coverage, invalid image dimensions,
out-of-bounds geometry, blank frames and any reported Clay failure.
Incomplete measured action labels and targets below the preferred
80-logical-pixel threshold are reported as review findings, not silently
accepted. Counts include repeated specimen states, not unique app controls.
Pixel presence alone cannot establish legibility or correct semantic layout.

The CI publishes a separate `flux-component-gallery` artifact with the
standalone catalog, original PNGs and manifest. Full app screenshots remain
in `flux-native-previews`. The isolated gallery is intentionally not an
interactive application simulator. Calendar, keyboard grids, detailed
transaction panels and screen-local layouts are covered by the screen suite
until they are factored into reusable components in roadmap item 4.

## Approval

A green CI is a necessary technical gate, not visual approval. The visual acceptance target is 10/10 in every criterion, for every supported
mode and scenario; reviewers should reject
essential truncated labels, overlap, inconsistent spacing and unusable
targets. Physical touch and e-ink behavior remain separate device checks.
