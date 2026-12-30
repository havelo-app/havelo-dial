#!/bin/sh
# Installs the firmware on a virtual ESP32-S3 through the page and checks its flash afterwards.
#   docker build -t havelo-dial-chip tools/chip     once
#   sh tools/chip/install.sh fresh|update [1.28|2.1]
cd "$(dirname "$0")/../.." || exit 1
size=${2:-1.28} work=$PWD/build/chip/install-$1-$size name=havelo-chip-$1-$size; mkdir -p "$work"
case $1-$size in fresh-1.28) port=5555;; update-1.28) port=5558;; fresh-2.1) port=5561;; *) port=5564;; esac
python3 -c "import random, sys; random.seed(7); open(sys.argv[1], 'wb').write(random.randbytes(16 << 20))" "$work/flash.bin"
cp "$work/flash.bin" "$work/before.bin"
docker rm -f $name >/dev/null 2>&1
docker run -d --name $name --cpus 2 -p 127.0.0.1:$port:5555 -v "$work:/work" havelo-dial-chip -nographic -M esp32s3 -m 8M \
  -global driver=esp32s3.gpio,property=strap_mode,value=0x07 -drive file=/work/flash.bin,if=mtd,format=raw \
  -serial tcp::5555,server,nowait -monitor none >/dev/null
sleep 3
CHIP=$port node tests/install_test.mjs "$1" "$size" $PICTURES; result=$?
docker rm -f $name >/dev/null
python3 - "$1" "$work" "$size" <<'PY' && exit $result
import json, sys
from pathlib import Path
mode, work, site = sys.argv[1], Path(sys.argv[2]), Path("site/firmware") / (sys.argv[3] if sys.argv[3] == "2.1" else "")
r = json.loads((site / "firmware.json").read_text())
firmware, now, before = (site / r["file"]).read_bytes(), (work / "flash.bin").read_bytes(), (work / "before.bin").read_bytes()
at, size = r["settings"]["address"], r["settings"]["size"]
end = -(-len(firmware) // 4096) * 4096
checks = {
    "the firmware arrived": now[:len(firmware)] == firmware,
    "settings are kept" if mode == "update" else "the place for settings is empty": now[at:at + size] == (before[at:at + size] if mode == "update" else b"\xff" * size),
    "nothing else changed": now[end:at] == before[end:at],
}
for what, good in checks.items(): print("  ok    " if good else "  FAIL  ", what, sep="")
sys.exit(not all(checks.values()))
PY
exit 1
