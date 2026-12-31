"""Checks this dial's own favorites, in a throwaway Home Assistant with the demo integration.

  favorites_test.py URL TOKEN_FILE PROGRAM PORT

The program is the same as for whole_home_test.py. Only ever use it with a test home.
"""
import asyncio, json, os, re, subprocess, sys, tempfile, threading, time, urllib.error, urllib.request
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
                out.append(r["result"] if r.get("success") else r["error"])
            return out
    return asyncio.run(go())


def act(name, **data):  # an action of the dial, with its answer or what went wrong
    r = tell({"type": "call_service", "domain": "esphome", "service": "havelo_dial_test_4_" + name, "service_data": data, "return_response": True})[0]
    return r.get("response") or r.get("message")


def make(kind, name):
    for x in tell({"type": f"config/{kind}_registry/list"})[0]:
        if x["name"] == name: return x[kind + "_id"]
    return tell({"type": f"config/{kind}_registry/create", "name": name})[0][kind + "_id"]


passed = failed = 0
def ok(what, good, detail=""):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print(("  ok    " if good else "  FAIL  ") + what + ("" if good else f"\n{detail}"), flush=True)


def until(what, seconds=12):  # the first useful answer
    end = time.time() + seconds
    while time.time() < end:
        try:
            if got := what(): return got
        except (urllib.error.URLError, OSError): pass
        time.sleep(.1)
    return what()


until(lambda: call("/api/states/light.ceiling_lights") and call("/api/states/scene.dial_test"), 45)
for e in call("/api/config/config_entries/entry"):
    if e["title"] == TITLE: call("/api/config/config_entries/entry/" + e["entry_id"], method="DELETE")
den, cafe, favorite = make("area", "Den"), make("area", "Café"), make("label", "Dial favorite")
known = {e["entity_id"]: e for e in tell({"type": "config/entity_registry/list"})[0]}
rooms = {"light.bed_light": den, "light.office_rgbw_lights": den, "climate.ecobee": den, "fan.ceiling_fan": cafe, "light.ceiling_lights": cafe}
mine = [e for e in known if e.split(".")[0] in ("light", "cover", "climate", "fan", "media_player", "weather")]
for e in mine:
    device = known[e]["device_id"]
    tell({"type": "config/entity_registry/update", "entity_id": e, "labels": [favorite] if e in ("climate.ecobee", "fan.ceiling_fan") else [], "hidden_by": None, **({} if device else {"area_id": rooms.get(e)})},
         *([{"type": "config/device_registry/update", "device_id": device, "area_id": rooms.get(e), "labels": []}] if device else []))


class Dial:
    def __init__(self, folder):
        self.steps, self.log = Path(folder, "steps.txt"), []
        self.steps.write_text("")
        self.run = subprocess.Popen([program], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env={**os.environ, "HAVELO_HIDDEN": "1", "HAVELO_STEPS": str(self.steps), "HAVELO_STEPS_ANYTIME": "1", "HAVELO_ASK_AGAIN": "60000", "ESPHOME_PREFDIR": folder})
        threading.Thread(target=lambda: [self.log.append(re.sub(r"\x1b\[[0-9;]*m", "", l).rstrip()) for l in self.run.stdout], daemon=True).start()
    def do(self, *steps):
        with self.steps.open("a") as f: f.write("".join(f"60 {s}\n" for s in steps))
        time.sleep(.45 + .06 * len(steps))
    def state(self):
        n = len(self.log); self.do("state")
        return next((l.split("]: state: ")[1] for l in self.log[n:] if "]: state: " in l), "")
    def home(self):
        n = len(self.log); self.do("home")
        return "\n".join(l.split("]: home: ")[1] for l in self.log[n:] if "]: home: " in l)
    def ready(self): return until(lambda: any("Home Assistant is connected" in l for l in self.log), 25)
    def stop(self): self.run.terminate(); self.run.wait(5)


def number(want):  # what the Favorites entity says, whatever it is called here
    def now():
        found = [e["entity_id"] for e in tell({"type": "config/entity_registry/list"})[0] if e["platform"] == "esphome" and e["config_entry_id"] == entry and re.search("sensor[/-]favorites$", e["unique_id"], re.I)]
        return call("/api/states/" + found[0])["state"].removesuffix(".0") if found else "no entity"
    until(lambda: now() == want, 6)
    return now()
def shows(dial, want): until(lambda: want in dial.state(), 6); return dial.state()

with tempfile.TemporaryDirectory() as folder:
    dial = Dial(folder)
    try:
        time.sleep(1.5)
        flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
        entry = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})["result"]["entry_id"]
        flow = call("/api/config/config_entries/options/flow", {"handler": entry})
        call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": True, "subscribe_logs": False})
        ok("the dial finds the home", dial.ready(), dial.log[-20:])
        labels = {"devices": ["fan.ceiling_fan", "climate.ecobee"], "all_rooms": True, "labels": True, "labeled": 2}
        now = until(lambda: (r := act("favorites")) and isinstance(r, dict) and r.get("labeled") and r)
        ok("at first the labels decide", isinstance(now, dict) and re.fullmatch("[0-9A-F:]{17}", now.pop("mac", "")) and now == labels, now)
        ok("Home Assistant shows how many there are", (now := number("2")) == "2", now)

        want = {"devices": ["light.bed_light", "scene.dial_test", "climate.ecobee"], "all_rooms": True, "labels": False, "labeled": 2}
        now = act("set_favorites", devices=want["devices"], all_rooms=True); now = {k: v for k, v in now.items() if k != "mac"} if isinstance(now, dict) else now
        ok("a list replaces them", now == want, now)
        until(lambda: dial.home().startswith("# Favorites\nlight.bed_light"), 6); home = dial.home()
        ok("in its own order", re.match(r"# Favorites\nlight.bed_light = Bed Light\nscenes\nclimate.ecobee = Ecobee\nscene.dial_test = .*\n# Café", home), home)
        ok("and its number is right", (now := number("3")) == "3", now)
        act("set_favorites", devices=[*want["devices"], "light.ceiling_lights"], all_rooms=True)
        ok("the dial shows what was just added", "Favorites | Ceiling Lights" in shows(dial, "Ceiling Lights"), dial.state())
        act("set_favorites", devices=["climate.ecobee", "light.bed_light", "scene.dial_test", "light.ceiling_lights"], all_rooms=True)
        ok("or just moved", "Favorites | Ecobee" in shows(dial, "Ecobee"), dial.state())
        for list_, why in ((["switch.ac"], "A dial can't show switch.ac"), (["lamp"], "isn't an entity ID"), (["light.x" + "y" * 200] * 20, "too long")):
            now = act("set_favorites", devices=list_, all_rooms=True); ok("it refuses " + why, isinstance(now, str) and why in now, now)
        ok("and keeps its list then", act("favorites")["devices"][0] == "climate.ecobee" and len(act("favorites")["devices"]) == 4, act("favorites"))
        dial.do("sleep"); act("set_favorites", devices=[f"lights.{den}", "climate.ecobee"], all_rooms=False); time.sleep(2.5)
        ok("a resting dial stays that way", dial.state().startswith("idle "), dial.state())
        home = dial.home()
        ok("a whole room, and no other rooms", home.startswith("# Favorites\nall lights\nclimate.ecobee") and "# Only Favorites" in home, home)

        dial.stop(); dial = Dial(folder); dial.ready()
        home = until(lambda: (h := dial.home()) and "# Only Favorites" in h and h, 8) or dial.home()
        ok("it remembers all that after a restart", home.startswith("# Favorites\nall lights\nclimate.ecobee") and "# Only Favorites" in home, home)
        now = until(lambda: (r := act("favorites")) and isinstance(r, dict) and r, 10)
        ok("and says so", isinstance(now, dict) and (now["devices"], now["all_rooms"], now["labels"]) == ([f"lights.{den}", "climate.ecobee"], False, False), now)
        dial.do("press"); act("set_favorites", devices=[], all_rooms=False)
        until(lambda: "Favorites" not in dial.home(), 6); home = dial.home()
        ok("an empty list has every room and no Favorites", home.startswith("# Café") and "# Only" not in home, home)
        ok("and none are counted", (now := number("0")) == "0", now)
        now = act("use_favorite_labels"); now = {k: v for k, v in now.items() if k != "mac"} if isinstance(now, dict) else now
        ok("the labels can come back", now == labels, now)
        until(lambda: dial.home().startswith("# Favorites"), 6); home = dial.home()
        ok("and the dial shows them", home.startswith("# Favorites\nfan.ceiling_fan = Ceiling Fan\nclimate.ecobee = Ecobee\n# Café"), home)
        dial.stop(); dial = Dial(folder); dial.ready()
        ok("also after a restart", (until(lambda: (r := act("favorites")) and isinstance(r, dict) and r.get("labeled") and r, 10) or {}).get("labels") is True, act("favorites"))
    finally: dial.stop()
    if "-v" in sys.argv: print("\n".join(dial.log))
print(f"favorites: {passed} of {passed + failed} passed"); sys.exit(bool(failed))
