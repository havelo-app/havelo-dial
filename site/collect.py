"""Puts the finished page in a folder.

  collect.py FOLDER

What the page loads gets an address that changes with its contents. Otherwise a browser could
use the scripts it kept from an older version with a newer page.
"""
import hashlib, re, shutil, sys
from pathlib import Path

site, out = Path(__file__).parent, Path(sys.argv[1])
if out.exists(): shutil.rmtree(out)
shutil.copytree(site, out, ignore=shutil.ignore_patterns("*.py", "*.cpp", "*.sh", ".*"))

# in this order, because the later ones contain the addresses of the earlier ones
for name in "dial.wasm", "home.json", "dial.js", "install.js", "style.css", "app.js":
    address = f"{name}?{hashlib.sha256((out / name).read_bytes()).hexdigest()[:10]}"
    uses = 0
    for file in out.glob("*.*"):
        if file.suffix not in (".html", ".js"): continue
        text, n = re.subn(rf"""(?<=["'/]){re.escape(name)}(?=["'])""", address, file.read_text())
        if n: file.write_text(text)
        uses += n
    if uses != 1: sys.exit(f"{name} is used {uses} times, not once")
