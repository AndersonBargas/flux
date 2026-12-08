#!/usr/bin/env python3
"""Generate the firmware token contract from the design source of truth."""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "docs/design/tokens.json"
TARGET = ROOT / "main/ui_tokens.h"

def generate():
    t = json.loads(SOURCE.read_text())
    g = t["geometry"]
    mapping = {
        "UI_MARGIN": t["screenPadding"],
        "UI_HOME_MARGIN": g["homePadding"],
        "UI_HEADER_H": g["headerHeight"],
        "UI_HEADER_BACK_W": g["headerBackWidth"],
        "UI_HEADER_ACTION_SIZE": g["headerActionSize"],
        "UI_HEADER_GLYPH": g["headerGlyph"],
        "UI_PAGE_FOOTER_H": g["pageFooterHeight"],
        "UI_CONTROL_H": g["controlHeight"],
        "UI_CHIP_H": g["chipHeight"],
        "UI_CHIP_RADIUS": g["chipRadius"],
        "UI_CHIP_PAD": g["chipPadding"],
        "UI_TILE_RADIUS": g["tileRadius"],
        "UI_SMALL_RADIUS": g["smallRadius"],
        "UI_RADIUS": t["radius"],
        "UI_RULE": t["divider"],
        "UI_RULE_STRONG": t["strongDivider"],
        "UI_TOUCH_PREFERRED": t["touchPreferred"],
        "UI_LINE_GAP": t["type"]["lineGap"],
    }
    mapping.update({f"UI_SPACE_{x}": x for x in t["spacing"]})
    lines = ["#pragma once", "/* Generated from docs/design/tokens.json; run scripts/gen_ui_tokens.py. */", ""]
    lines.extend(f"#define {name} {value}" for name, value in mapping.items())
    lines.extend(["#define UI_GAP UI_SPACE_12", "", "/* X(legacy size, native face suffix, compact face suffix) */",
                  "#define UI_FONT_FACE_TABLE(X) " + chr(92)])
    roles = t["type"]["roles"]
    for i, role in enumerate(roles):
        suffix = " " + chr(92) if i < len(roles) - 1 else ""
        lines.append(f'    X({role["legacy"]}, {role["native"]}, {role["compact"]}){suffix}')
    return "\n".join(lines) + "\n"

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    expected = generate()
    if args.check:
        if not TARGET.exists() or TARGET.read_text() != expected:
            raise SystemExit("Design tokens out of sync; run python3 scripts/gen_ui_tokens.py")
        print("Design tokens synchronized")
    else:
        TARGET.write_text(expected)
