#!/usr/bin/env python3
"""Write the GitHub release notes for a Flux native-module artifact."""

from __future__ import annotations

import argparse
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--version", required=True)
parser.add_argument("--tag", required=True)
parser.add_argument("--asset", required=True)
parser.add_argument("--changes", default="")
args = parser.parse_args()

changes = ""
if args.changes:
    changes_path = Path(args.changes)
    if changes_path.is_file():
        changes = changes_path.read_text().strip()

print(f"""# Flux {args.version}

Native SolarOS module for the **reTerminal Sticky** (800x480 mono e-paper,
GT911 touch).

Built from tag `{args.tag}` with ESP-IDF v5.5.6 for `esp32s3`.

## Install

Copy `{args.asset}` to the device, then from a SolarOS display shell:

```text
mkdir /modules/apps
cp /sdcard/{args.asset} /modules/apps/flux.elf
flux
```

Or run it directly with `load /sdcard/{args.asset}`. The app stores its data in
`/.flux.tsv` on the default volume. See the repository README for the complete
build, install, usage and data-format guide.

## Validation

- Host tests passed: dates/model, tap-driven UI flow, and the SolarOS foreground
  harness.
- The ELF imports only `solar_os_native_host_v1`.
- The manifest is `id=flux`, lifecycle ABI 2, GUI, resumable + pointer events.
- `SHA256SUMS` contains the artifact checksum.

CI validates the ELF structure and manifest and has not flashed a physical
Sticky; the device-side test remains the final installation check.
""")
if changes:
    print("## Changes\n")
    print(changes)
