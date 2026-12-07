#!/usr/bin/env python3
"""Build an offline, self-contained review catalog from native gallery PBMs."""
import argparse
import base64
import hashlib
import json
from collections import Counter, defaultdict
from pathlib import Path
from PIL import Image

MODES = {"landscape-s1": (800, 480, 1), "landscape-s2": (400, 240, 2),
         "portrait-s1": (480, 800, 1), "portrait-s2": (240, 400, 2)}

def build(root):
    frames = [json.loads(line) for line in (root / "manifest.jsonl").read_text().splitlines()]
    if not frames:
        raise SystemExit("Gallery has no frames")
    seen = set()
    groups = defaultdict(set)
    families = Counter()
    for f in frames:
        key = (f["id"], f["language"], f["mode"])
        if key in seen or f["language"] not in ("pt", "en"):
            raise SystemExit(f"Duplicate or invalid specimen: {key}")
        seen.add(key)
        groups[f["id"]].add(key[1:])
        families[f["family"]] += 1
        w, h, scale = MODES[f["mode"]]
        if (f["width"], f["height"], f["scale"]) != (w, h, scale):
            raise SystemExit(f"Invalid dimensions: {key}")
        if not f["clayLayouts"] or f["fallbacks"] or not f["boxes"]:
            raise SystemExit(f"Missing geometry or failed layout: {key}")
        path = root / f["file"]
        if path.name != f["file"]:
            raise SystemExit("Invalid filename")
        with Image.open(path.with_suffix(".pbm")) as src:
            im = src.convert("1")
            if im.size != (w, h):
                raise SystemExit(f"Incorrect bitmap size: {key}")
            hist = im.histogram()
            if not hist[0] or not hist[255]:
                raise SystemExit(f"Blank or solid frame: {key}")
            im.save(path, optimize=True)
            f["inkPercent"] = round(100 * hist[0] / (w*h), 2)
        f["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
        for b in f["boxes"]:
            if b["w"] <= 0 or b["h"] <= 0 or b["x"] < 0 or b["y"] < 0 or b["x"]+b["w"] > w*scale or b["y"]+b["h"] > h*scale:
                raise SystemExit(f"Out-of-bounds specimen: {key} {b}")
    expected = {(lang, mode) for lang in ("pt", "en") for mode in MODES}
    if any(group != expected for group in groups.values()):
        raise SystemExit("Incomplete language/display coverage")
    actual = {p.name for p in root.glob("*.pbm")}
    if actual != {Path(f["file"]).with_suffix(".pbm").name for f in frames}:
        raise SystemExit("Untracked or missing native frames; remove stale gallery output")
    summary = {
        "stories": len(groups), "frames": len(frames), "families": len(families),
        "componentBoxes": sum(len(f["boxes"]) for f in frames),
        "clayLayouts": sum(f["clayLayouts"] for f in frames),
        "fallbacks": sum(f["fallbacks"] for f in frames),
        "targets": sum(b["target"] for f in frames for b in f["boxes"]),
        "smallTargets": sum(f["smallTargets"] for f in frames),
        "incompleteControls": sum(f.get("incompleteControls", 0) for f in frames),
        "targetThresholdLogical": 80,
        "familiesBreakdown": dict(families),
    }
    (root / "manifest.json").write_text(json.dumps({"summary":summary,"frames":frames},ensure_ascii=False,indent=2)+"\n")
    embedded = []
    for f in frames:
        # Crop only the specimen region, preserving original native pixels.
        # The full frame remains embedded for inspection of context.
        import io
        scale = f["scale"]
        w, h = f["width"], f["height"]
        boxes = f["boxes"]
        margin = max(4, 12 // scale)
        x0 = max(0, min(b["x"] // scale for b in boxes) - margin)
        y0 = max(0, min(b["y"] // scale for b in boxes) - margin)
        x1 = min(w, max((b["x"]+b["w"]+scale-1)//scale for b in boxes) + margin)
        y1 = min(h, max((b["y"]+b["h"]+scale-1)//scale for b in boxes) + margin)
        with Image.open(root / f["file"]) as im:
            crop = im.crop((x0,y0,x1,y1))
            buf = io.BytesIO()
            crop.save(buf, format="PNG", optimize=True)
        embedded.append(dict(f, image="data:image/png;base64,"+base64.b64encode((root/f["file"]).read_bytes()).decode(),
                             cropImage="data:image/png;base64,"+base64.b64encode(buf.getvalue()).decode(),
                             crop=[x0,y0,x1-x0,y1-y0]))
    data = json.dumps({"summary":summary,"frames":embedded},ensure_ascii=False).replace("<","\\u003c")
    template = Path(__file__).with_name("gallery.html").read_text()
    (root / "index.html").write_text(template.replace("/*__GALLERY_DATA__*/",data))
    print(json.dumps(summary,ensure_ascii=False))

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    build(parser.parse_args().directory)
