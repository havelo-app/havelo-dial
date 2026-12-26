"""Puts the design and the simulator next to each other and measures the difference.
   compare.py sheet.png folder names.txt out.png [worst]"""
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter
import numpy as np
sheet, folder, steps, out = sys.argv[1:5]; show = int(sys.argv[5]) if len(sys.argv) > 5 else 16
names = [l.split()[1] for l in open(steps) if l.startswith("shot")]
S = Image.open(sheet).convert("RGB"); k = S.width // 240 // 8 or 1
if S.width != 1920: S = S.resize((1920, S.height * 1920 // S.width), Image.LANCZOS)
rows = []
for i, n in enumerate(names):
    a = S.crop((i % 8 * 240, i // 8 * 240, i % 8 * 240 + 240, i // 8 * 240 + 240)); b = Image.open(f"{folder}/{n}.png").convert("RGB")
    d = ImageChops.difference(a.filter(ImageFilter.BoxBlur(1)), b.filter(ImageFilter.BoxBlur(1)))
    m = np.asarray(d).max(axis=2); rows.append(((m > 40).mean() * 100, m.mean(), n, a, b, d))
rows.sort(key=lambda r: -r[0])
print("share of pixels that clearly differ: worst " + ", ".join(f"{r[2]} {r[0]:.1f}%" for r in rows[:10]) + f"; middle {rows[len(rows)//2][0]:.2f}%")
per = 4; W = Image.new("RGB", (per * 500, ((min(show, len(rows)) + per - 1) // per) * 262), "#202020"); g = ImageDraw.Draw(W)
for i, r in enumerate(rows[:show]):
    x, y = i % per * 500, i // per * 262; W.paste(r[3], (x, y + 18)); W.paste(r[4], (x + 244, y + 18)); g.text((x + 6, y + 3), f"{r[2]}  design | simulator  {r[0]:.1f}%", fill="white")
W.save(out)
