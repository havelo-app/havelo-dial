"""Checks that a dial updates itself from Home Assistant, on a virtual ESP32-S3 with a throwaway home.

  update_test.py URL TOKEN_FILE CONTAINER PORT NEW_FIRMWARE SERVER [folder for pictures]

CONTAINER is the Docker container the virtual chip runs in, with version 0.1.0 of the test firmware on it.
NEW_FIRMWARE is the firmware.ota.bin of version 0.1.1. SERVER is how the chip reaches this computer.
"""
import functools, hashlib, http.server, json, re, sys, tempfile, threading, time
from pathlib import Path

new, server = Path(sys.argv[5]).read_bytes(), sys.argv[6]
sys.argv = sys.argv[:5] + sys.argv[7:]
source = (Path(__file__).parent / "chip_test.py").read_text().split("\nfor e in call(")[0]  # the same helpers
exec(compile(source, "chip_test.py", "exec"))

folder = Path(tempfile.mkdtemp())
(folder / "new.bin").write_bytes(new)
def offer(name, version, md5=hashlib.md5(new).hexdigest(), path="new.bin"):
    (folder / name).write_text(json.dumps({"name": "Havelo Dial", "version": version, "builds": [{"chipFamily": "ESP32-S3", "ota": {"path": path, "md5": md5}}]}))
offer("same.json", "0.1.0"); offer("damaged.json", "0.1.1", "0" * 32); offer("gone.json", "0.1.1", path="gone.bin"); offer("firmware.json", "0.1.1")
class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=folder))
threading.Thread(target=web.serve_forever, daemon=True).start()
here = f"http://{server}:{web.server_port}/"

FIRMWARE, USED, RESTART = "update.dial_test_chip_firmware", "binary_sensor.dial_test_chip_in_use", "button.dial_test_chip_restart"
def until(entity, good, limit=20):
    end = time.time() + limit
    while time.time() < end:
        try:
            if good(s := of(entity)): return s
        except Exception: pass
        time.sleep(.3)
    return None
def look(where):
    end = time.time() + 45
    while time.time() < end:  # it only does one look at a time, and gives up on each after 10 seconds
        since = len(log()); call("/api/services/esphome/havelo_dial_chip_look_for_update", {"url": where})
        if not wait("already in progress", since, 1.5): return
        time.sleep(1)
def install():
    def ask():
        try: call("/api/services/update/install", {"entity_id": FIRMWARE})
        except Exception as e: print("        Home Assistant:", e)  # it stops waiting while the dial restarts
    threading.Thread(target=ask, daemon=True).start()
versions = lambda s: s and (s["state"], s["attributes"]["installed_version"], s["attributes"]["latest_version"])

for e in call("/api/config/config_entries/entry"):
    if e["domain"] == "esphome" and e["title"] == TITLE: call("/api/config/config_entries/entry/" + e["entry_id"], method="DELETE")
flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
entry = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})["result"]["entry_id"]
flow = call("/api/config/config_entries/options/flow", {"handler": entry})
call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": True, "subscribe_logs": False})
ok("it's connected", wait("Home Assistant is connected", 0, 40), log()[-5:])
time.sleep(1)

ok("nobody has touched it", of(USED)["state"] == "off", of(USED))
call("/api/services/select/select_option", {"entity_id": "select.dial_test_chip_rest_after", "option": "15 seconds"}); time.sleep(1.5)
ok("changing a setting from afar doesn't count as using it", of(USED)["state"] == "off", of(USED))
do("turn 1"); began = time.time()
ok("In use turns on with the first click", until(USED, lambda s: s["state"] == "on", 5), of(USED))

look("https://firmware.esphome.io/home-assistant-voice-pe/home-assistant-voice/manifest.json")  # only looked at, never installed
ok("it reads a list of versions over a secure connection", until(FIRMWARE, lambda s: (s["attributes"].get("title") or "").startswith("Nabu"), 30), (of(FIRMWARE), log()[-4:]))
since = len(log()); look("https://espressif.github.io/esptool-js/")
ok("and trusts GitHub Pages", wait("Failed to parse JSON from https://espressif", since, 30), log()[-4:])
ok("In use turns off when it rests", until(USED, lambda s: s["state"] == "off", 25), of(USED)); print(f"        after {time.time() - began:.0f} s")

look(here + "same.json"); s = until(FIRMWARE, lambda s: s["state"] == "off")
ok("the same version is no update", versions(s) == ("off", "0.1.0", "0.1.0"), of(FIRMWARE))
for name, what in (("damaged.json", "a damaged download"), ("gone.json", "a missing file")):
    look(here + name); until(FIRMWARE, lambda s: s["state"] == "on"); since = len(log()); install()
    ok(f"{what} is refused", wait("update: Update failed", since, 60), log()[-5:]); time.sleep(6)
    ok("and the dial works as before", state().startswith("device | ") and of(FIRMWARE)["attributes"]["installed_version"] == "0.1.0", (state(), of(FIRMWARE)))

look(here + "firmware.json"); s = until(FIRMWARE, lambda s: s["state"] == "on")
ok("a new version shows in Home Assistant", versions(s) == ("on", "0.1.0", "0.1.1") and s["attributes"]["title"] == "Havelo Dial", of(FIRMWARE))
since = len(log()); start = time.time(); install()
ok("it installs", wait("update: Restarting", since, 120), log()[-5:])
print(f"        in {time.time() - start:.0f} s, showing", sorted({int(l.split()[-1]) for l in log()[since:] if "update: Updating" in l})[::4])
ok("starts the new version", wait("Project havelo.dial version 0.1.1", since, 30), log()[-5:])
ok("and finds the home again", wait("Home Assistant is connected", since, 40), log()[-5:]); time.sleep(1)
look(here + "firmware.json"); s = until(FIRMWARE, lambda s: s["attributes"]["installed_version"] == "0.1.1")
ok("Home Assistant shows it's up to date", versions(s) == ("off", "0.1.1", "0.1.1"), of(FIRMWARE))
ok("with its settings", of("select.dial_test_chip_rest_after")["state"] == "15 seconds", of("select.dial_test_chip_rest_after"))
ok("and nobody using it", of(USED)["state"] == "off", of(USED))
drawn = save("updating", 0)  # the first download that gets far enough
ok("it drew the progress", drawn and len(set(drawn)) > 8)

since = len(log()); call("/api/services/button/press", {"entity_id": RESTART})
ok("Restart restarts it", wait("rst:0x", since, 15) and wait("Home Assistant is connected", since, 60), log()[-5:]); time.sleep(3)
ok("and the new version stays", any("Project havelo.dial version 0.1.1" in l for l in log()[since:]), [l for l in log()[since:] if "Project" in l or "boot: Loaded" in l])
bad = [l for l in log() if re.search(r"Guru|abort\(\)|Backtrace|stack overflow", l)]
ok("no crashes", not bad, bad[:4])
print(f"update: {passed} of {passed + failed} passed"); web.shutdown(); sys.exit(bool(failed))
