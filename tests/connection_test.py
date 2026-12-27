"""Checks the dial against a throwaway Home Assistant that has the demo integration.

  connection_test.py URL TOKEN_FILE PROGRAM PORT lights|others|heat

Adds the dial, plays gestures on it, and after each one compares what the dial shows with
what Home Assistant says. Only ever use it with a test home: it changes the devices below.
Build the program with a friendly_name of "Dial test lights" (or others, or heat), and with that
part's devices in one room, in this order. The parts can run at the same time. The last one needs
a scene called scene.dial_test.
"""
import json, os, re, subprocess, sys, tempfile, threading, time, urllib.error, urllib.request
from pathlib import Path

url, token, program, port, part = sys.argv[1], Path(sys.argv[2]).read_text().strip(), sys.argv[3], int(sys.argv[4]), sys.argv[5]
assert url.startswith("http://127.0.0.1:"), "Only for a test home on this computer"
LIGHT, SHADE, FAN, SPEAKER = "light.ceiling_lights", "cover.living_room_window", "fan.living_room_fan", "media_player.living_room"
PLAYER = "media_player.walkman"
HVAC, ECOBEE, SCENE = "climate.hvac", "climate.ecobee", "scene.dial_test"
TITLE = "Dial test " + part


def call(path, data=None, method=None):
    request = urllib.request.Request(url + path, None if data is None else json.dumps(data).encode(), {"Authorization": "Bearer " + token, "Content-Type": "application/json"}, method=method)
    body = urllib.request.urlopen(request, timeout=20).read()
    return json.loads(body) if body else None


def do(action, entity, **data): call("/api/services/" + action, {"entity_id": entity, **data})


def real(name):
    entity = {"shade": SHADE, "fan": FAN, "speaker": SPEAKER, "player": PLAYER, "hvac": HVAC, "ecobee": ECOBEE, "scene": SCENE}.get(name.split()[0], LIGHT)
    s = call("/api/states/" + entity); a, now = s["attributes"], s["state"]
    if entity == LIGHT: return dict(on=now == "on", level=round((a.get("brightness") or 0) / 2.55), warm=a.get("color_temp_kelvin"), hue=(a.get("hs_color") or [None])[0], mode=a.get("color_mode"))
    if entity == SHADE: return dict(state=now, level=a["current_position"], tilt=a["current_tilt_position"])
    if entity in (HVAC, ECOBEE): return dict(state=now, level=a.get("temperature") if entity == HVAC else (a.get("target_temp_low"), a.get("target_temp_high")))
    if entity == PLAYER: return dict(state=now, level=a.get("media_title"))
    return dict(state=now, level=a.get("percentage") if entity == FAN else round((a.get("volume_level") or 0) * 100))


def allow(entry, yes):
    flow = call("/api/config/config_entries/options/flow", {"handler": entry})
    call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": yes, "subscribe_logs": False})


def mine(): return [e["entry_id"] for e in call("/api/config/config_entries/entry") if e["domain"] == "esphome" and e["title"] == TITLE]


passed = failed = 0
def ok(what, good, detail=""):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print(("  ok    " if good else "  FAIL  ") + what + ("" if good else f"   {detail}"))


def ready():
    if part == "lights":
        do("light/turn_on", LIGHT, brightness_pct=50, color_temp_kelvin=3000)
        r = real("light"); return r["level"] == 50 and r["warm"] == 3000
    if part == "heat":
        do("climate/set_hvac_mode", HVAC, hvac_mode="cool"); do("climate/set_temperature", HVAC, temperature=70)
        do("climate/set_hvac_mode", ECOBEE, hvac_mode="heat_cool"); do("climate/set_temperature", ECOBEE, target_temp_low=70, target_temp_high=75)
        call("/api/states/" + SCENE)
        return (real("hvac"), real("ecobee")) == (dict(state="cool", level=70), dict(state="heat_cool", level=(70, 75)))
    s, f, m = real("shade"), real("fan"), real("speaker")
    if s["level"] != 70: do("cover/set_cover_position", SHADE, position=70)
    if s["tilt"] != 50: do("cover/set_cover_tilt_position", SHADE, tilt_position=50)
    if f["state"] != "off": do("fan/turn_off", FAN)
    if m["state"] == "off": do("media_player/turn_on", SPEAKER)
    if real("player")["state"] != "playing": do("media_player/media_play", PLAYER)
    if m["state"] == "paused": do("media_player/media_play", SPEAKER)
    if m["level"] != 80: do("media_player/volume_set", SPEAKER, volume_level=.8)
    return (s["level"], s["tilt"], s["state"], f["state"], m["state"], m["level"]) == (70, 50, "open", "off", "playing", 80)


# after (ms), gesture, then "state" with a name: the dial prints what it shows
PLAN = [
    ("start", ["1500 state"]),
    ("not allowed", ["100 turn 1", "300 turn 1", "4600 state"]),
    ("truth again", ["3500 state"]),
    ("allowed", ["100 state"]),
    ("turned up", ["100 turn 1"] + ["200 turn 1"] * 9 + ["900 state"]),
    ("spun down", ["100 turn -1"] + ["30 turn -1"] * 5 + ["900 state"]),
    ("off", ["100 press", "900 state"]),
    ("on", ["100 press", "900 state"]),
    ("warmer", ["100 remember", "100 low", "300 turn -1"] + ["200 turn -1"] * 4 + ["900 state"]),
    ("color", ["100 low", "300 turn 1"] + ["200 turn 1"] * 9 + ["900 state"]),
    ("put back", ["100 restore color", "1500 restore level", "1200 state"]),
    ("from elsewhere", ["1200 state"]),
    ("off elsewhere", ["1200 state"]),
    ("on by turning", ["100 turn 1", "900 state"]),
] if part == "lights" else [
    ("hvac first", ["1500 state"]),
    ("hvac", ["4500 state"]),
    ("hvac warmer", ["100 turn 2", "1900 state"]),
    ("hvac pressed", ["100 press", "700 state"]),
    ("hvac left alone", ["5200 state"]),
    ("hvac heat", ["100 press", "400 turn -1", "300 press", "1200 state"]),
    ("hvac elsewhere", ["1200 state"]),
    ("hvac off", ["1200 state"]),
    ("hvac on", ["100 press", "400 turn -3", "300 press", "1200 state"]),
    ("hvac auto", ["100 press", "400 turn 2", "300 press", "1200 state"]),
    ("hvac auto warmer", ["100 turn 1", "1900 state"]),
    ("ecobee", ["100 swipe 1", "600 state"]),
    ("ecobee low", ["100 turn -2", "1900 state"]),
    ("ecobee high", ["100 low", "300 turn 1", "1900 state"]),
    ("scene", ["100 swipe 1", "600 state"]),
    ("scene run", ["100 press", "1000 state"]),
] if part == "heat" else [
    ("shade first", ["1500 state"]),
    ("shade", ["4500 state"]),
    ("shade moving", ["100 turn 10", "1100 state"]),
    ("shade there", ["2500 state"]),
    ("shade stopped", ["100 turn -60", "3200 press", "1300 state"]),
    ("shade tilted", ["1000 low", "300 turn 20", "5000 state"]),
    ("fan", ["100 remember", "100 swipe 1", "600 state"]),
    ("fan on", ["100 press", "1200 state"]),
    ("fan slower", ["100 turn -1", "1500 state"]),
    ("fan elsewhere", ["1200 state"]),
    ("fan off", ["100 press", "1200 state"]),
    ("fan by turning", ["100 turn 1", "1500 state"]),
    ("fan put back", ["100 restore speed", "1200 state"]),
    ("speaker", ["100 swipe 1", "600 state"]),
    ("speaker quieter", ["100 turn -10", "900 state"]),
    ("speaker paused", ["100 press", "900 state"]),
    ("speaker playing", ["100 press", "900 state"]),
    ("speaker put back", ["100 restore volume", "1600 state"]),
    ("speaker elsewhere", ["1200 state"]),
    ("speaker off", ["1200 state"]),
    ("speaker on", ["100 press", "1200 state"]),
    ("player", ["100 swipe 1", "600 state"]),
    ("player next", ["100 low 156", "1200 state"]),
    ("player previous", ["100 low 84", "1200 state"]),
    ("player paused", ["100 low 120", "1200 state"]),
]
# what someone else does right after a step
MEANWHILE = {
    "truth again": lambda: allow(entry, True),
    "shade first": lambda: allow(entry, True),
    "hvac first": lambda: allow(entry, True),
    "hvac heat": lambda: do("climate/set_temperature", HVAC, temperature=66),
    "hvac elsewhere": lambda: do("climate/set_hvac_mode", HVAC, hvac_mode="off"),
    "put back": lambda: do("light/turn_on", LIGHT, brightness_pct=77, color_temp_kelvin=4000),
    "from elsewhere": lambda: do("light/turn_off", LIGHT),
    "fan slower": lambda: do("fan/set_percentage", FAN, percentage=100),
    "speaker put back": lambda: do("media_player/volume_set", SPEAKER, volume_level=.55),
    "speaker elsewhere": lambda: do("media_player/turn_off", SPEAKER),
}

for e in mine(): call("/api/config/config_entries/entry/" + e, method="DELETE")
for _ in range(45):  # a home that just started may not have its devices yet
    try:
        if ready(): break
    except (urllib.error.HTTPError, KeyError): pass
    time.sleep(1)
else: sys.exit("The test home isn't ready")

with tempfile.TemporaryDirectory() as folder:
    steps = Path(folder, "steps.txt"); steps.write_text("\n".join(s for _, g in PLAN for s in g) + "\n1000 end\n")
    dial = subprocess.Popen([program], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env={**os.environ, "HAVELO_HIDDEN": "1", "HAVELO_STEPS": str(steps), "ESPHOME_PREFDIR": folder})
    log, seen, entry = [], {}, None
    names = [n for n, _ in PLAN]

    def follow():
        for line in dial.stdout:
            line = re.sub(r"\x1b\[[0-9;]*m", "", line)
            log.append(line.rstrip())
            if "]: state: " in line and len(seen) < len(names):
                name = names[len(seen)]
                seen[name] = (line.split("]: state: ")[1].strip(), real(name))
                if name in MEANWHILE: MEANWHILE[name]()
    thread = threading.Thread(target=follow)
    time.sleep(1.5)
    flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
    result = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})
    print("  added:", result["type"], result.get("title") or result.get("errors") or result.get("reason"))
    entry = result["result"]["entry_id"] if result["type"] == "create_entry" else next(iter(mine()), None)
    thread.start()
    try: dial.wait(70)
    except subprocess.TimeoutExpired: dial.terminate(); print("  the dial did not finish")
    thread.join(5)

if "-v" in sys.argv or len(seen) < len(names): print("\n".join(log[-60:]))
for n, (shown, truth) in seen.items(): print(f"  {n:17} {shown}   |   {truth}")
S = lambda n: seen.get(n, ("", dict(on=None, state="", level=-1, tilt=-1, warm=0, hue=0, mode="")))
def shows(n):
    text, r = S(n)
    if not r["on"]: return " off" in text
    p = text.split(" | ")[-1].split()
    return " on" in text and {"level": abs(float(p[1]) - r["level"]) < 1.01, "warm": abs(float(p[1]) - (r["warm"] or 0)) < 60, "color": abs(float(p[1]) - (r["hue"] or 0)) < 2}[p[0]]
# the dial's text, and what Home Assistant said
def is_(n, text, state, level): return text in S(n)[0] and "no response" not in S(n)[0] and S(n)[1]["state"] == state and (level is None or S(n)[1]["level"] == level)

if part == "lights":
    L = lambda n: S(n)[1]
    ok("the dial finds the light", L("start")["level"] == 50 and shows("start"), S("start"))
    ok("without permission it says No response", "no response" in S("not allowed")[0] and L("not allowed")["level"] == 50, S("not allowed"))
    ok("and goes back to the truth", shows("truth again") and "no response" not in S("truth again")[0], S("truth again"))
    ok("the log says what to turn on", any("Allow the device" in l for l in log))
    ok("ten clicks add 10%", L("turned up")["level"] == 60 and shows("turned up"), S("turned up"))
    ok("a quick spin moves more", 0 < L("spun down")["level"] < 53 and shows("spun down"), S("spun down"))
    ok("a press turns it off", L("off")["on"] is False and shows("off"), S("off"))
    ok("and on at the same brightness", L("on")["on"] is True and abs(L("on")["level"] - L("spun down")["level"]) <= 1 and shows("on"), S("on"))
    ok("warmth changes", L("warmer")["mode"] == "color_temp" and abs(L("warmer")["warm"] - 2750) < 60 and shows("warmer"), S("warmer"))
    ok("color changes", L("color")["mode"] == "hs" and shows("color"), S("color"))
    ok("remember and restore put it back", all(L("put back")[k] == L("on")[k] for k in ("on", "level", "warm", "mode")), (S("on"), S("put back")))
    ok("a change from elsewhere shows up", L("from elsewhere")["level"] == 77 and (shows("from elsewhere") or "color" in S("from elsewhere")[0]), S("from elsewhere"))
    ok("off from elsewhere shows up", L("off elsewhere")["on"] is False and shows("off elsewhere"), S("off elsewhere"))
    ok("turning an off light turns it on at 5%", L("on by turning")["on"] is True and L("on by turning")["level"] == 5 and shows("on by turning"), S("on by turning"))
elif part == "heat":
    for what, n, text, state, level in [
        ("the dial finds the thermostat", "hvac", "temp 70 on 1", "cool", 70), ("turning changes the target", "hvac warmer", "temp 72 on 1", "cool", 72),
        ("a press only opens the modes", "hvac pressed", "mode", "cool", 72), ("left alone, they close and nothing changes", "hvac left alone", "temp 72 on 1", "cool", 72),
        ("another mode can be picked", "hvac heat", "on 0", "heat", 72), ("a target from elsewhere shows up", "hvac elsewhere", "temp 66 on 0", "heat", 66),
        ("off from elsewhere shows up", "hvac off", " off", "off", None), ("it can be turned on again", "hvac on", "on 0", "heat", None),
        ("auto with one target", "hvac auto", "temp", "auto", None), ("and that target changes", "hvac auto warmer", "temp", "auto", (S("hvac auto")[1]["level"] or 0) + 1),
        ("the dial finds two targets", "ecobee", "low 70 on 2", "heat_cool", (70, 75)), ("the low one changes alone", "ecobee low", "low 68 on 2", "heat_cool", (68, 75)),
        ("and the high one", "ecobee high", "high 76 on 2", "heat_cool", (68, 76))]: ok(what, is_(n, text, state, level), S(n))
    ok("a press runs the scene", S("scene")[1]["state"] != S("scene run")[1]["state"] and "no response" not in S("scene run")[0], (S("scene"), S("scene run")))
else:
    stopped = S("shade stopped")[1]["level"]
    for what, n, text, state, level in [
        ("the dial finds the shade", "shade", "level 70 70", "open", 70), ("it shows where the shade is heading", "shade moving", "level 80", "opening", None),
        ("the shade gets there", "shade there", "level 80 80", "open", 80), ("a press stops it on the way", "shade stopped", f"level {stopped} {stopped}", "open", None),
        ("it tilts", "shade tilted", "tilt 70", "open", stopped), ("the dial finds the fan", "fan", " off", "off", None),
        ("a press turns the fan on", "fan on", "level 67 on", "on", 67), ("a click makes it slower", "fan slower", "level 33 on", "on", 33),
        ("a fan change from elsewhere shows up", "fan elsewhere", "level 100 on", "on", 100), ("a press turns the fan off", "fan off", " off", "off", None),
        ("turning an off fan starts it slowly", "fan by turning", "level 33 on", "on", 33), ("the fan is put back", "fan put back", " off", "off", None),
        ("the dial finds the speaker", "speaker", "level 80 on playing", "playing", 80), ("ten clicks make it quieter", "speaker quieter", "level 70 on playing", "playing", 70),
        ("a press pauses", "speaker paused", "level 70 on", "paused", 70), ("and plays again", "speaker playing", "level 70 on playing", "playing", 70),
        ("the volume is put back", "speaker put back", "level 80 on playing", "playing", 80), ("a volume change from elsewhere shows up", "speaker elsewhere", "level 55 on", "playing", 55),
        ("off from elsewhere shows up", "speaker off", " off", "off", None), ("a press turns the speaker on", "speaker on", " on", "playing", None)]: ok(what, is_(n, text, state, level), S(n))
    song = lambda n: seen.get(n, ("", {}))[1].get("level")
    ok("the right button is the next song", "playing" in S("player next")[0] and song("player") and song("player next") not in (None, song("player")), (song("player"), song("player next"), S("player next")))
    ok("the left one is the song before", song("player previous") == song("player"), (song("player"), song("player previous")))
    ok("the middle one pauses", " on" in S("player paused")[0] and "playing" not in S("player paused")[0] and seen["player paused"][1]["state"] == "paused", S("player paused"))
    ok("the shade stopped partway", 20 < stopped < 80, stopped)
touched = {m[1] for l in log if (m := re.search(r"\]: (?:light\.turn_|cover\.(?:set|stop|open|close)_|fan\.(?:turn|set)_|media_player\.(?:turn|media|volume)_|climate\.set_|scene\.turn_)\w+ (\S+)", l))}
ok("nothing else was touched", touched == {"lights": {LIGHT}, "others": {SHADE, FAN, SPEAKER, PLAYER}, "heat": {HVAC, ECOBEE, SCENE}}[part], touched)
print(f"{part}: {passed} of {passed + failed} passed"); sys.exit(bool(failed))
