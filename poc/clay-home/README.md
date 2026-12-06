# Clay home layout PoC

**Experimental, not production.** This directory is isolated from `main/` and is not linked into the Flux application. It exists to answer the architecture question in `docs/RESPONSIVE_LAYOUT.md`.

It defines one `Home` component tree with Clay 0.14 and renders it at five logical sizes:

- 800 × 480
- 480 × 800
- 400 × 300
- 1200 × 800
- 1600 × 1200

The renderer is a small 1-bit adapter over the same `canvas.c`, u8g2 fonts and framebuffer primitives used by Flux. It deliberately does not import `screens.c`, `app.c`, `book.c` or store code.

## Run

```sh
cd poc/clay-home
make clean all
```

Outputs are PBM files under `out/`. Convert them with the repository's Python/Pillow environment if needed:

```sh
python3 - <<'PY'
from PIL import Image
from pathlib import Path
for p in Path('out').glob('*.pbm'):
    Image.open(p).save(p.with_suffix('.png'))
PY
```

To regenerate the checked-in study previews, copy the PNGs into `docs/audit/layout-poc/`.

## Provenance

- Clay 0.14 (`clay.h`), commit `e6cc369` from <https://github.com/nicbarker/clay>.
- Clay is zlib/libpng licensed; see `LICENSE.clay.md`.
- The PoC uses Flux's local `canvas.c`, u8g2 sources and pixel fonts only.
