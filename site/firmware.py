"""Copies a built firmware next to the page and writes down what the page checks.

  firmware.py BUILD_FOLDER [SIZE]    such as esphome/.esphome/build/havelo-dial-2.1 2.1

Dials that are already set up read the same file to find new versions, in the form ESPHome expects (name, version and builds).
"""
import csv, hashlib, json, re, sys
from pathlib import Path

build, size = Path(sys.argv[1]), sys.argv[2] if len(sys.argv) > 2 else ""
out, name = Path(__file__).parent / "firmware" / size, f"havelo-dial-{size}-" if size else "havelo-dial-"
image = (build / "build/firmware.factory.bin").read_bytes()
image += b"\xff" * (-len(image) % 4)
update = (build / "build/firmware.ota.bin").read_bytes()
version = re.search(r'version: "?([\d.]+)', (Path(__file__).parent.parent / "esphome/dial.yaml").read_text())[1]

at, blank = 0x9000, None  # the first part starts after the partition table
for row in csv.reader((build / "partitions.csv").read_text().splitlines()):
    if not row or row[0].startswith("#"): continue
    part, kind, _, start, length = (c.strip() for c in row[:5])
    if start: at = int(start, 0)
    if kind == "app": at = -(-at // 0x10000) * 0x10000
    if part == "nvs": blank = {"address": at, "size": int(length, 0)}
    at += int(length, 0)
assert blank and len(image) <= blank["address"], "The settings have to come after the firmware"
blank["md5"] = hashlib.md5(b"\xff" * blank["size"]).hexdigest()

out.mkdir(parents=True, exist_ok=True)
for old in out.glob("*.bin"): old.unlink()
file = f"{name}{version}.bin"
(out / file).write_bytes(image)
over_air = f"{name}{version}.ota.bin"
(out / over_air).write_bytes(update)
builds = [{"chipFamily": "ESP32-S3", "ota": {"path": over_air, "md5": hashlib.md5(update).hexdigest()}}]
(out / "firmware.json").write_text(json.dumps({"name": "Havelo Dial", "version": version, "builds": builds, "file": file, "size": len(image), "sha256": hashlib.sha256(image).hexdigest(), "md5": hashlib.md5(image).hexdigest(), "settings": blank}, indent=2) + "\n")
print(file, len(image), hex(blank["address"]), hex(blank["size"]))
