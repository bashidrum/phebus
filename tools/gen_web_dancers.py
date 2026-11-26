#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The installer page's dancers (web/index_pkg.html): BEACH's four characters (tools/gen_sprites.py, voice order:
robot, alien, snake, crocodile), one row each, four frames a row (IDLE, LEAN, UP, LEAN mirrored), 56 x 52 at 1x, in
the voices' shades, see-through around them. Writes the sheet into the page as a data URI (the page is one file):
  tools/gen_web_dancers.py [PREVIEW.png]
Needs numpy and Pillow."""
import base64
import io
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_sprites as G  # noqa: E402
from PIL import Image  # noqa: E402

PAGE = Path(__file__).resolve().parent.parent / "web" / "index_pkg.html"


def sheet():
    W, H = G.BW, G.BH
    im = Image.new("RGBA", (4 * W, 4 * H), (0, 0, 0, 0))
    for r, (_, f) in enumerate(G.BEACH_CHARS):
        pal = G.shades(G.TRACK_RGB[r])
        for c, pz in enumerate(["IDLE", "LEAN", "UP", "LEAN"]):
            a = G.dancer(f, pz)
            if c == 3:
                a = a[:, ::-1]
            cell = Image.new("RGBA", (W, H))
            cell.putdata([pal[v] + (255,) if v else (0, 0, 0, 0) for v in a.flatten().tolist()])
            im.paste(cell, (c * W, r * H))
    return im


def main():
    im = sheet()
    if len(sys.argv) > 1:
        im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(sys.argv[1])
    buf = io.BytesIO()
    im.quantize(colors=32, method=Image.Quantize.FASTOCTREE).save(buf, "PNG", optimize=True)
    uri = "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()
    html = PAGE.read_text(encoding="utf-8")
    html, n = re.subn(r'url\("data:image/png;base64,[^"]*"\)(?=; /\*dancers\*/)', f'url("{uri}")', html)
    if n != 1:
        raise SystemExit("index_pkg.html must contain url(\"data:image/png;base64,...\"); /*dancers*/ once")
    PAGE.write_text(html, encoding="utf-8")
    print(f"{PAGE}: dancers {len(buf.getvalue())} B")


if __name__ == "__main__":
    main()
