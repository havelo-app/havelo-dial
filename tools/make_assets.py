"""Turn Roboto Flex and the icons into outlines the dial can draw at any size and weight.

  python3 -m venv .venv && .venv/bin/pip install fonttools uharfbuzz
  .venv/bin/python tools/make_assets.py

Writes core/assets.gen.cpp. Each letter keeps the same points at every weight, so the
dial blends between them instead of storing a picture for each size.
"""
import io, json, pathlib
import uharfbuzz as hb
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

ROOT = pathlib.Path(__file__).parent.parent
FONT = ROOT / "assets/RobotoFlex.ttf"
# Small text: two weights. Large numbers: three weights, narrow and wide.
TEXT = [dict(wght=w, wdth=100, opsz=16) for w in (450, 650)]
BIG = [dict(wght=w, wdth=d, opsz=60) for w in (300, 500, 800) for d in (82, 126)]
BIG_CHARS = "0123456789%°K:.,-−OffClosedpen "


def cut(spec):
    font = TTFont(FONT)
    axes = {a.axisTag: spec.get(a.axisTag, a.defaultValue) for a in font["fvar"].axes}
    return instancer.instantiateVariableFont(font, axes)


def outline(font, name):
    glyf = font["glyf"]
    points, ends, flags = glyf[name].getCoordinates(glyf)
    last = set(ends)
    return [(x, y) for x, y in points], [(f & 1) | (2 if i in last else 0) for i, f in enumerate(flags)]


def font_set(specs, chars):
    fonts = [cut(s) for s in specs]
    cmap = fonts[0].getBestCmap()
    glyphs = []
    for code in sorted(c for c in cmap if chars is None or chr(c) in chars):
        if code < 32 or 0x2100 <= code < 0x2190 and code not in (0x2116, 0x2122):
            continue
        shapes = [outline(f, cmap[code]) for f in fonts]
        assert len({tuple(s[1]) for s in shapes}) == 1, chr(code)
        glyphs.append((code, [f["hmtx"][cmap[code]][0] for f in fonts], shapes))
    return fonts, glyphs


def kerning(font):
    """Pairs of plain letters that sit closer or further apart than usual."""
    data = io.BytesIO(); font.save(data)
    face = hb.Font(hb.Face(data.getvalue())); cmap = font.getBestCmap(); order = font.getReverseGlyphMap()
    letters = [c for c in range(33, 127) if c in cmap]; pairs = []
    for a in letters:
        for b in letters:
            buf = hb.Buffer(); buf.add_str(chr(a) + chr(b)); buf.guess_segment_properties()
            hb.shape(face, buf, {"liga": False, "kern": True})
            if len(buf.glyph_infos) != 2: continue
            move = buf.glyph_positions[0].x_advance - font["hmtx"][cmap[a]][0]
            if abs(move) >= 12: pairs.append((a << 8 | b, max(-127, min(127, round(move / 4)))))
    return sorted(pairs)


def icon(path):
    pen = TTGlyphPen(None)
    parse_path(path, _Scale(Cu2QuPen(pen, 1.5)))
    glyph = pen.glyph(); points, ends, flags = glyph.coordinates, glyph.endPtsOfContours, glyph.flags
    return list(points), [(f & 1) | (2 if i in set(ends) else 0) for i, f in enumerate(flags)]


class _Scale:
    """Icons are drawn on a 24 unit grid. Store them 64 times larger, as whole numbers."""
    def __init__(self, pen): self.pen = pen
    def __getattr__(self, name):
        call = getattr(self.pen, name)
        return lambda *p, **k: call(*[(x * 64, y * 64) for x, y in p], **k)


xy, flags, out = [], [], []


def store(shapes):
    at = (len(xy) // 2, len(flags))
    for points, _ in shapes:
        for x, y in points: xy.extend((round(x), round(y)))
    flags.extend(shapes[0][1])
    return at


def table(name, glyphs, masters):
    rows = []
    for code, adv, shapes in glyphs:
        p, f = store(shapes)
        rows.append(f"{{{code},{p},{f},{len(shapes[0][1])},{{{','.join(map(str, adv + [0] * (6 - masters)))}}}}}")
    out.append(f"const Glyph {name}[]={{{','.join(rows)}}};\nconst int {name}Count={len(rows)};")


text_fonts, text = font_set(TEXT, None)
_, big = font_set(BIG, BIG_CHARS)
table("textGlyphs", text, 2)
table("bigGlyphs", big, 6)
icons = json.loads((ROOT / "assets/icons.json").read_text())
rows = []
for name, path in icons.items():
    shape = icon(path); p, f = store([shape])
    rows.append(f"{{{p},{f},{len(shape[1])}}}")
out.append(f"const IconShape iconShapes[]={{{','.join(rows)}}};")
pairs = kerning(text_fonts[0])
out.append(f"const Kern kerns[]={{{','.join(f'{{{k},{v}}}' for k, v in pairs)}}};\nconst int kernCount={len(pairs)};")
(ROOT / "core/assets.gen.cpp").write_text(
    "// Made by tools/make_assets.py from Roboto Flex (OFL) and Material Design Icons (Apache 2.0). Don't edit.\n"
    '#include "assets.h"\nnamespace dial {\n'
    f"const int16_t outlineXY[]={{{','.join(map(str, xy))}}};\nconst uint8_t outlineFlags[]={{{','.join(map(str, flags))}}};\n"
    + "\n".join(out) + "\n}\n")
(ROOT / "core/icons.gen.h").write_text("// Made by tools/make_assets.py. Don't edit.\n#pragma once\n#include <cstdint>\nnamespace dial {\nenum class Icon : uint8_t { " + ", ".join({"auto": "automatic"}.get(n, n) for n in icons) + ", none };\n}\n")
size = len(xy) * 2 + len(flags) + (len(text) + len(big)) * 28 + len(pairs) * 3
print(f"{len(text)} letters, {len(big)} large ones, {len(icons)} icons, {len(pairs)} kerning pairs, about {size // 1024} KB")
