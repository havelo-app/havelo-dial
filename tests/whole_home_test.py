"""Checks that the dial finds a whole home by itself, in a throwaway Home Assistant with the demo integration.

  whole_home_test.py URL TOKEN_FILE PROGRAM PORT

Needs the websockets package, and a program built with no devices listed and a friendly_name of
"Dial test home". Only ever use it with a test home: it puts the demo devices in rooms.
"""
import asyncio, json, os, re, subprocess, sys, tempfile, threading, time, urllib.request
from pathlib import Path
import websockets

url, token, program, port = sys.argv[1], Path(sys.argv[2]).read_text().strip(), sys.argv[3], int(sys.argv[4])
assert url.startswith("http://127.0.0.1:"), "Only for a test home on this computer"
TITLE = "Dial test home"


def call(path, data=None, method=None):
    request = urllib.request.Request(url + path, None if data is None else json.dumps(data).encode(), {"Authorization": "Bearer " + token, "Content-Type": "application/json"}, method=method)
    body = urllib.request.urlopen(request, timeout=20).read()
    return json.loads(body) if body else None


def tell(*messages):
    async def go():
        async with websockets.connect(url.replace("http", "ws") + "/api/websocket", max_size=None) as ws:
            await ws.recv(); await ws.send(json.dumps({"type": "auth", "access_token": token})); await ws.recv()
            out = []
            for i, m in enumerate(messages, 1):
                await ws.send(json.dumps({"id": i, **m})); r = json.loads(await ws.recv())
                if not r.get("success"): print("  Home Assistant:", m, r.get("error"))
                out.append(r.get("result"))
            return out
    return asyncio.run(go())


def put(entity, **what): return {"type": "config/entity_registry/update", "entity_id": entity, **what}
def move(entity, area, **what): return {"type": "config/device_registry/update", "device_id": known[entity]["device_id"], "area_id": area, **what}


def make(kind, name):  # an area or a label, once
    for x in tell({"type": f"config/{kind}_registry/list"})[0]:
        if x["name"] == name: return x[kind + "_id"]
    return tell({"type": f"config/{kind}_registry/create", "name": name})[0][kind + "_id"]


passed = failed = 0
def ok(what, good, detail=""):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print(("  ok    " if good else "  FAIL  ") + what + ("" if good else f"\n{detail}"))


for _ in range(45):  # a home that just started may not have its devices yet
    try:
        if call("/api/states/light.ceiling_lights") and call("/api/states/cover.living_room_window") and call("/api/states/scene.dial_test"): break
    except urllib.error.HTTPError: pass
    time.sleep(1)
else: sys.exit("The test home isn't ready")
for e in call("/api/config/config_entries/entry"):
    if e["title"] == TITLE: call("/api/config/config_entries/entry/" + e["entry_id"], method="DELETE")

den, porch, cafe = make("area", "Den"), make("area", "Front Porch"), make("area", "Café")
favorite, hidden = make("label", "Dial favorite"), make("label", "Dial hidden")
known = {e["entity_id"]: e for e in tell({"type": "config/entity_registry/list"})[0]}
rooms = {"light.bed_light": den, "light.office_rgbw_lights": den, "cover.bedroom_curtains": den, "climate.ecobee": den, "cover.garage_door": den,
         "light.entrance_color_white_lights": porch, "fan.ceiling_fan": cafe}
mine = [e for e in known if e.split(".")[0] in ("light", "cover", "climate", "fan", "media_player")]
tell(*(put(e, labels=[favorite] if e == "climate.ecobee" else [], **({} if known[e]["device_id"] else {"area_id": rooms.get(e)}), hidden_by=None) for e in mine))
tell(*(move(e, rooms.get(e), labels=[]) for e in mine if known[e]["device_id"]))
NORTH, SOUTH = "weather.demo_weather_north", "weather.demo_weather_south"
tell(*(put(e, labels=[]) for e in (NORTH, SOUTH)))
def weather(entity, state, **more): return call("/api/states/" + entity, {"state": state, "attributes": {**call("/api/states/" + entity)["attributes"], **more}})
call("/api/states/scene.dial_test", {"state": call("/api/states/scene.dial_test")["state"], "attributes": {**call("/api/states/scene.dial_test")["attributes"], "icon": "mdi:movie-open"}})
weather(NORTH, "rainy", temperature=54); weather(SOUTH, "sunny", temperature=71); weather("sun.sun", "above_horizon")

FIRST = """# Favorites
climate.ecobee = Ecobee
# Café
fan.ceiling_fan = Ceiling Fan
# Den
all lights
climate.ecobee = Ecobee
light.bed_light = Bed Light
light.office_rgbw_lights = Office RGBW Lights
cover.bedroom_curtains = Bedroom Curtains
# Front Porch
light.entrance_color_white_lights = Entrance Color + White Lights
# Other
""".splitlines()

# after (ms), what to do. "state" and "home" print what the dial shows.
PLAN = [
    ("before", ["12000 state"]),
    ("found", ["7000 state", "50 home"]),
    ("fan on", ["100 hold", "300 turn 1", "300 press", "300 press", "1200 state"]),
    ("moved", ["7000 state", "50 home"]),
    ("new light", ["100 state"]),
    ("the clock", ["100 sleep", "400 state"]),
    ("other weather", ["2000 state"]),
    ("a favorite", ["5500 state", "50 home"]),
]
with tempfile.TemporaryDirectory() as folder:
    steps = Path(folder, "steps.txt"); steps.write_text("\n".join(s for _, g in PLAN for s in g) + "\n1500 end\n")
    dial = subprocess.Popen([program], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env={**os.environ, "HAVELO_HIDDEN": "1", "HAVELO_STEPS": str(steps), "HAVELO_STEPS_ANYTIME": "1", "HAVELO_ASK_AGAIN": "1500", "ESPHOME_PREFDIR": folder})
    log, states, homes, truth, entry = [], [], {}, {}, None

    def follow():
        for line in dial.stdout:
            line = re.sub(r"\x1b\[[0-9;]*m", "", line).rstrip(); log.append((time.time(), line))
            if "]: state: " in line:
                states.append(line.split("]: state: ")[1]); n = len(states)
                if n == 1:
                    for d in tell({"type": "config/device_registry/list"})[0]:  # Home Assistant remembers its room from the last time, even after it was removed
                        if entry in d["config_entries"]: tell({"type": "config/device_registry/update", "device_id": d["id"], "area_id": None})
                    flow = call("/api/config/config_entries/options/flow", {"handler": entry})
                    call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": True, "subscribe_logs": False})
                if n == 3:
                    mine_ = [d for d in tell({"type": "config/device_registry/list"})[0] if entry in d["config_entries"]]
                    tell(*({"type": "config/device_registry/update", "device_id": d["id"], "area_id": den} for d in mine_))
                    truth["fan"] = call("/api/states/fan.ceiling_fan")["state"]
                    tell(move("light.ceiling_lights", cafe), move("light.bed_light", den, labels=[hidden]), put("light.entrance_color_white_lights", hidden_by="user"), put("climate.ecobee", labels=[]))
                if n == 5: weather("sun.sun", "above_horizon")  # Home Assistant puts its own sun back now and then
                if n == 6: weather(NORTH, "partlycloudy", temperature=-3.6); weather("sun.sun", "below_horizon")
                if n == 7: tell(put(SOUTH, labels=[favorite]))
            if "]: home: " in line:
                line = line.split("]: home: ")[1]
                homes.setdefault(len(states), []).append(line)
    thread = threading.Thread(target=follow)
    time.sleep(1.5)
    flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
    result = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})
    print("  added:", result["type"], result.get("title") or result.get("errors") or result.get("reason"))
    entry = result["result"]["entry_id"]
    thread.start()
    try: dial.wait(75)
    except subprocess.TimeoutExpired: dial.terminate(); print("  the dial did not finish")
    thread.join(5)

if "-v" in sys.argv: print("\n".join(l for _, l in log))
print("  shown:", *states, sep="\n    ")
first, second, third = (["\n".join(h) for h in homes.values()] + ["", "", ""])[:3]
S = lambda i: states[i] if i < len(states) else ""
ok("without permission it says what to do", S(0) == "wait | Allow actions", S(0))
ok("then it finds every room", first.splitlines()[:len(FIRST)] == FIRST, first)
ok("without rooms' garages and gates, groups and lone players", not re.search("garage|gate|walkman", first), first)
ok("a scene brings its icon", re.search(r"scene.dial_test = Dial test \(icon \d+\)", first), first)
ok("it starts on the favorite", S(1).startswith("device | Favorites | Ecobee | low 70 on 2"), S(1))
ok("a device in it can be used", "Ceiling Fan" in S(2) and " on" in S(2) and truth.get("fan") == "on", (S(2), truth))
ok("a light that moved to another room moves here too", "# Café\nfan.ceiling_fan = Ceiling Fan\nlight.ceiling_lights = Ceiling Lights\n" in second, second)
ok("it knows which room it is in", "# This room\nDen" in second and "# This room" not in first, second)
ok("hidden devices go away", "bed_light" not in second and "entrance" not in second and "Front Porch" not in second, second)
ok("and so do favorites", bool(second) and "Favorites" not in second, second)
ok("the dial stays where it was", "Café | Ceiling Fan" in S(3), S(3))
ok("the clock shows the first weather there is", "# Clock\n" + NORTH in first and S(5).startswith("idle ") and S(5).endswith("| weather 5 54"), S(5))
ok("it changes along, also after sunset", S(6).endswith("| weather 3 -3.6 dark"), S(6))
ok("a favorite weather replaces it", "# Clock\n" + SOUTH in third and "Favorites" not in third and S(7).endswith("| weather 1 71 dark"), (S(7), third))
gone = [l for _, l in log if "Home Assistant is gone" in l]
ok("changes arrive without losing the connection", len([l for _, l in log if "Home Assistant is connected" in l]) == 1 and not gone, gone)
print(f"home: {passed} of {passed + failed} passed"); sys.exit(bool(failed))
