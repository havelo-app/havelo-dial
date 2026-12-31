"""Checks the real firmware on a virtual ESP32-S3, connected to a throwaway Home Assistant.

  chip_test.py URL TOKEN_FILE CONTAINER PORT [folder for pictures]

CONTAINER is the Docker container the virtual chip runs in. PORT is where it answers on this computer.
The firmware needs "test: true", which turns gestures into an action.
"""
import asyncio, json, re, struct, subprocess, sys, time, urllib.request, zlib
from datetime import datetime, timedelta
from pathlib import Path
from zoneinfo import ZoneInfo
import websockets

url, token, container, port = sys.argv[1], Path(sys.argv[2]).read_text().strip(), sys.argv[3], int(sys.argv[4])
pictures = Path(sys.argv[5]) if len(sys.argv) > 5 else None
assert url.startswith("http://127.0.0.1:"), "Only for a test home on this computer"
TITLE, ACTION = "Dial test chip", "esphome/havelo_dial_chip_test"


def call(path, data=None, method=None):
    request = urllib.request.Request(url + path, None if data is None else json.dumps(data).encode(), {"Authorization": "Bearer " + token, "Content-Type": "application/json"}, method=method)
    body = urllib.request.urlopen(request, timeout=20).read()
    return json.loads(body) if body else None


def log():
    out = subprocess.run(["docker", "logs", container], capture_output=True, text=True, errors="replace")
    return [re.sub(r"\x1b\[[0-9;]*m", "", l).rstrip() for l in out.stdout.splitlines()]


def wait(what, since=0, limit=25):
    end = time.time() + limit
    while time.time() < end:
        for l in log()[since:]:
            if what in l: return l
        time.sleep(.25)
    return ""


def do(what, answer=None, limit=12):
    since = len(log())
    call("/api/services/" + ACTION, {"what": what})
    return wait(answer, since, limit) if answer else ""


def state(): return do("state", "]: state: ").split("]: state: ")[-1]
def of(entity): return call("/api/states/" + entity)


def picture(name):
    since = len(log()); call("/api/services/" + ACTION, {"what": "picture"})
    if not wait("picture: done", since, 60): return None
    end = time.time() + 40  # sending a large one takes so long that Home Assistant may have to connect again
    while time.time() < end and not answers(): time.sleep(1)
    return save(name, since)


def answers():
    try: return do("state", "]: state: ", 3)
    except OSError: return ""  # not connected


def save(name, since):
    rows = {int(m[1]): m[2] for l in log()[since:] if (m := re.search(r"picture (\d+) ([0-9a-f]+)", l))}
    wide = len(rows)  # 240, or 480 for the 2.1" dial
    if wide not in (240, 480) or any(len(r) != wide * 4 for r in rows.values()): return None
    raw = b""
    for y in range(wide):
        raw += b"\0"
        for x in range(wide):
            v = int(rows[y][x * 4:x * 4 + 4], 16); raw += bytes((round((v >> 11) * 255 / 31), round((v >> 5 & 63) * 255 / 63), round((v & 31) * 255 / 31)))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    if pictures: (pictures / f"chip-{name}.png").write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide, wide, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    return raw


passed = failed = 0
def ok(what, good, detail=""):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print(("  ok    " if good else "  FAIL  ") + what + ("" if good else f"\n        {detail}"))


# A time zone that is hours and a half away from UTC, so a wrong one can't look right.
ZONE = "Asia/Kolkata"
async def set_zone():
    async with websockets.connect(url.replace("http", "ws") + "/api/websocket") as ws:
        await ws.recv(); await ws.send(json.dumps({"type": "auth", "access_token": token})); await ws.recv()
        await ws.send(json.dumps({"id": 1, "type": "config/core/update", "time_zone": ZONE})); return json.loads(await ws.recv())
asyncio.run(set_zone())
assert call("/api/config")["time_zone"] == ZONE
for e in call("/api/config/config_entries/entry"):
    if e["domain"] == "esphome" and e["title"] == TITLE: call("/api/config/config_entries/entry/" + e["entry_id"], method="DELETE")
flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
made = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})
ok("Home Assistant adds it", made["type"] == "create_entry", made)
entry = made["result"]["entry_id"]
since = len(log())
time.sleep(1.5)
start = time.time()
flow = call("/api/config/config_entries/options/flow", {"handler": entry})
call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": True, "subscribe_logs": False})
ok("it finds the home", wait("Home Assistant is connected", since, 40), log()[-6:])
print(f"        after {time.time() - start:.1f} s:", (wait("The home has", since, 1).split("]: ") + [""])[1])
time.sleep(2)

ok("it shows a device", state().startswith("device | "), state())
drawn = picture("device")
ok("it draws", drawn and len(set(drawn)) > 8)
# settings: from the dial's page in Home Assistant to the dial, and back
settings = {e["entity_id"] for e in call("/api/states") if re.match(r"(select|number)\.dial_test_chip_", e["entity_id"])}
lights = drawn is None or len(drawn) < 480 * 480  # the 2.1" dial has none, so no glow
ok("its settings are in Home Assistant", len(settings) == (8 if lights else 7) and ("select.dial_test_chip_glow" in settings) == lights, settings)
shown = {e["entity_id"].replace("dial_test_chip_", "") for e in call("/api/states") if "dial_test_chip" in e["entity_id"]} - {e.replace("dial_test_chip_", "") for e in settings}
ok("and its firmware, timer, Restart and whether it's in use", shown == {"update.firmware", "button.restart", "binary_sensor.in_use", "sensor.timer"}, shown)
for look in ("Fill", "Shape", "Ring"):
    call("/api/services/select/select_option", {"entity_id": "select.dial_test_chip_look", "option": look}); time.sleep(1.6)
    if look != "Ring": picture("look-" + look.lower())
    ok(f"the look changes to {look}", of("select.dial_test_chip_look")["state"] == look, of("select.dial_test_chip_look")["state"])
for color in ("Green", "Multicolor", "Havelo"):
    call("/api/services/select/select_option", {"entity_id": "select.dial_test_chip_color", "option": color}); time.sleep(1)
    ok(f"the color changes to {color}", of("select.dial_test_chip_color")["state"] == color, of("select.dial_test_chip_color")["state"])
COLORS = {"color": "#ddb9f8", "on_color": "#402357", "container": "#4e4256", "person": "someone"}
def colors(action="colors", **data): return call(f"/api/services/esphome/havelo_dial_chip_{action}?return_response", data)["service_response"]
now = colors("set_colors", **COLORS); ok("it takes the colors of the app", {k: now[k] for k in COLORS} == COLORS, now); time.sleep(1)
picture("color")
call("/api/services/number/set_value", {"entity_id": "number.dial_test_chip_brightness", "value": 60}); time.sleep(1.6)
ok("the brightness changes", float(of("number.dial_test_chip_brightness")["state"]) == 60)
for _ in range(2):  # the first one may only wake it
    if not state().startswith("rooms"): do("hold"); time.sleep(.5)
picture("rooms")
for step in ("turn 40", "press"): do(step); time.sleep(.5)
picture("settings")
ok("settings open on the dial", state().startswith("settings"), state())
for step in ("turn 2", "press", "turn 1", "press"): do(step); time.sleep(.5)
time.sleep(1.5)
ok("and what is set there shows in Home Assistant", float(of("number.dial_test_chip_brightness")["state"]) == 65, of("number.dial_test_chip_brightness")["state"])
do("hold"); time.sleep(.5)

# the clock at night
def sun(where): call("/api/states/sun.sun", {"state": where, "attributes": of("sun.sun").get("attributes", {})})
def clock(where, want):  # Home Assistant puts its own sun back now and then
    for _ in range(4):
        sun(where); do("sleep"); time.sleep(4)
        if want in state(): return True
def night(option): call("/api/services/select/select_option", {"entity_id": "select.dial_test_chip_night_clock", "option": option}); time.sleep(1)
ok("the clock dims at night", clock("below_horizon", " | light 12 | "), state())  # a fifth or so of 65
night("Off"); ok("or goes dark", clock("below_horizon", " | light 0 | "), state())
ok("and is bright by day", clock("above_horizon", " | light 65 | "), state())
night("Dim")

# the weather on the clock
do("sleep"); time.sleep(1)
here = datetime.now(ZoneInfo(ZONE)); shown_time = (re.search(r"^idle (\d+:\d\d) ", state()) or ["", ""])[1]
ok("the clock has the home's own time", shown_time in {f"{(t.hour + 11) % 12 + 1}:{t:%M}" for t in (here, here - timedelta(minutes=1), here + timedelta(minutes=1))}, (shown_time, str(here)))
sky = [e for e in call("/api/states") if e["entity_id"].startswith("weather.") and e["state"] != "unavailable"]
ok("the clock shows the weather", re.search(r"^idle .*\| weather \d+ (\S+)", state()) and any(abs(float(state().split("weather ")[1].split()[1]) - e["attributes"]["temperature"]) < .1 for e in sky), state())
since = len(log()); picture("clock")
wait("Drew ", since, 14); print("        resting:", *[l.split("]: ", 1)[1] for l in log()[since:] if "Drew " in l][:1])
do("press"); time.sleep(.5); do("hold"); time.sleep(.5)
ok("and a press only wakes it", state().startswith("rooms"), state())

# the timer
def timer(): return of("sensor.dial_test_chip_timer")["state"]
for step in ("turn 40", "turn -1", "press"): do(step); time.sleep(.4)
ok("the timer opens", state().startswith("timer | Off"), state())
for step in ("turn -1",) * 12 + ("press",): do(step); time.sleep(.35)
time.sleep(1.5); ok("it runs, and Home Assistant knows", state().startswith("timer | Running 0:5") and timer() == "Running", (state(), timer()))
picture("timer"); time.sleep(1)
if not state().startswith("timer"): do("press"); time.sleep(.5)  # a large picture takes longer than the dial waits before it rests
do("press"); time.sleep(1.5); ok("it pauses", timer() == "Paused", (state(), timer()))
do("press"); end = time.time() + 75
while time.time() < end and timer() != "Done": time.sleep(.5)
ok("it goes off by itself", timer() == "Done" and state().startswith("timer | Done"), (state(), timer()))
picture("done"); do("press"); time.sleep(1.5); ok("and a press stops it", timer() == "Off" and state().startswith("device"), (state(), timer()))
do("hold"); time.sleep(.5)

# drawing everything there is: turn through all rooms, twice, quickly
since = len(log())
for _ in range(3):
    for step in ("turn 5",) * 5 + ("turn -5",) * 5: do(step); time.sleep(.12)
do("progress 42"); time.sleep(.5)
picture("progress")
wait("Drew ", since, 14)
for l in log()[since:]:
    if "Drew " in l: print("       ", l.split("]: ", 1)[1])
bad = [l for l in log() if re.search(r"\[E\]\[(havelo|api)|Guru|abort\(\)|Backtrace|rst:0x(?!1 )|stack overflow", l)]
ok("no crashes or restarts", not bad, bad[:4])

# the power goes out: what was set is still there
subprocess.run(["docker", "restart", "-t", "0", container], capture_output=True); time.sleep(5)
call(f"/api/config/config_entries/entry/{made['result']['entry_id']}/reload", {}); end, now = time.time() + 40, {}
while time.time() < end and not now:
    try: now = colors()
    except OSError: time.sleep(.5)
ok("after a power cut it still has its colors", {k: now.get(k) for k in COLORS} == COLORS and now["choice"] == "Havelo", now)
while time.time() < end and of("number.dial_test_chip_brightness")["state"] in ("unavailable", "unknown"): time.sleep(.5)  # the actions are back before the states
bright = of("number.dial_test_chip_brightness")["state"]; ok("and its brightness", bright in ("65", "65.0"), bright)
print(f"chip: {passed} of {passed + failed} passed"); sys.exit(bool(failed))
