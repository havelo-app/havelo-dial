"""Checks the dial's colors, in a throwaway Home Assistant.

  colors_test.py URL TOKEN_FILE PROGRAM PORT

The program is the same as for whole_home_test.py. Only ever use it with a test home.
"""
import asyncio, json, os, re, struct, subprocess, sys, tempfile, threading, time, urllib.error, urllib.request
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


until(lambda: call("/api/states/light.ceiling_lights"), 45)
for e in call("/api/config/config_entries/entry"):
    if e["title"] == TITLE: call("/api/config/config_entries/entry/" + e["entry_id"], method="DELETE")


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


def fnv1(text):
    h = 2166136261
    for c in text.encode(): h = (h * 16777619 & 0xFFFFFFFF) ^ c
    return h
def saved(folder, settings):  # as an older version left them on this Mac; the rest stays, such as the key for Home Assistant
    file, key, rest = Path(folder, "havelo-dial-test-4.prefs"), fnv1("havelo_dial_settings"), b""
    old, at = file.read_bytes() if file.exists() else b"", 0
    while at < len(old):
        end = at + 5 + old[at + 4]
        if struct.unpack_from("<I", old, at)[0] != key: rest += old[at:end]
        at = end
    file.write_bytes(struct.pack("<IB", key, len(settings)) + bytes(settings) + rest)


COLORS = ["Standard", "Havelo", "Multicolor", "Red", "Orange", "Amber", "Lime", "Green", "Teal", "Cyan", "Blue", "Indigo", "Purple", "Pink", "Rose"]
PURPLE = {"color": "#ddb9f8", "on_color": "#402357", "container": "#4e4256"}
def entity(what):
    return next((e["entity_id"] for e in tell({"type": "config/entity_registry/list"})[0] if e["platform"] == "esphome" and e["config_entry_id"] == entry and re.search(f"select[/-]{what}$", e["unique_id"], re.I)), None)
def is_(what, want):
    until(lambda: call("/api/states/" + entity(what))["state"] == want, 6); return call("/api/states/" + entity(what))
def choose(what, option): call("/api/services/select/select_option", {"entity_id": entity(what), "option": option})
def colors(): return until(lambda: isinstance(r := act("colors"), dict) and r, 10) or act("colors")

with tempfile.TemporaryDirectory() as folder:
    saved(folder, [2, 85, 0, 3, 1, 1, 2])  # 0.1.9: Shape, 85%, no glow, 5 minutes, Favorites, 24-hour, Same as day
    dial = Dial(folder)
    try:
        time.sleep(1.5)
        flow = call("/api/config/config_entries/flow", {"handler": "esphome"})
        entry = call("/api/config/config_entries/flow/" + flow["flow_id"], {"host": "host.docker.internal", "port": port})["result"]["entry_id"]
        flow = call("/api/config/config_entries/options/flow", {"handler": entry})
        call("/api/config/config_entries/options/flow/" + flow["flow_id"], {"allow_service_calls": True, "subscribe_logs": False})
        ok("the dial finds the home", dial.ready(), dial.log[-20:])
        until(lambda: entity("color"), 10)
        now = {w: is_(w, v)["state"] for w, v in (("look", "Shape"), ("rest[ _]after", "5 minutes"), ("wake[ _]to", "Favorites"), ("clock", "24-hour"), ("night[ _]clock", "Same as day"), ("color", "Standard"))}
        ok("the settings of 0.1.9 are still there", list(now.values()) == ["Shape", "5 minutes", "Favorites", "24-hour", "Same as day", "Standard"], now)
        ok("Home Assistant lists the colors", is_("color", "Standard")["attributes"]["options"] == COLORS, is_("color", "Standard"))
        first = colors(); ok("there are none of the app yet", {k: v for k, v in first.items() if k != "mac"} == {"choice": "Standard", "person": "", "color": "", "on_color": "", "container": ""} and re.fullmatch("[0-9A-F:]{17}", first["mac"]), first)
        me = tell({"type": "auth/current_user"})[0]["id"]
        choose("color", "Havelo"); now = is_("color", "Havelo")
        ok("Havelo can be chosen", now["state"] == "Havelo", now)
        ok("and Home Assistant knows by whom", now["context"]["user_id"] == me, now["context"])
        now = act("set_colors", **PURPLE, person=me); now = {k: v for k, v in now.items() if k != "mac"} if isinstance(now, dict) else now
        ok("the app sends its colors", now == {"choice": "Havelo", "person": me, **PURPLE}, now)
        for bad, why in (({"color": "purple"}, "#ddb9f8"), ({"container": "#12345"}, "#ddb9f8"), ({"on_color": "#12345g"}, "#ddb9f8"), ({"person": "x" * 44}, "too long")):
            now = act("set_colors", **{**PURPLE, "person": me, **bad}); ok(f"it refuses {str(bad)[:30]}", isinstance(now, str) and why in now, now)
        ok("and keeps the colors it had", colors()["color"] == PURPLE["color"] and colors()["person"] == me, colors())
        choose("color", "Teal"); ok("another color", is_("color", "Teal")["state"] == "Teal")
        act("set_colors", color="83D5C6", on_color="003731", container="334b47", person="x" * 43)
        ok("new colors don't change the choice", colors()["choice"] == "Teal" and colors()["color"] == "#83d5c6" and colors()["person"] == "x" * 43, colors())
        choose("color", "Havelo"); is_("color", "Havelo"); time.sleep(1.5)
        dial.stop(); dial = Dial(folder); dial.ready(); now = colors()
        ok("it remembers all that after a restart", (now["choice"], now["color"], now["on_color"], now["container"], now["person"]) == ("Havelo", "#83d5c6", "#003731", "#334b47", "x" * 43), now)
        ok("and the other settings", is_("look", "Shape")["state"] == "Shape")
        choose("color", "Multicolor"); ok("Multicolor can be chosen", is_("color", "Multicolor")["state"] == "Multicolor"); time.sleep(1.5)
        dial.stop(); dial = Dial(folder); dial.ready(); ok("and is remembered", colors()["choice"] == "Multicolor", colors())
        dial.stop(); saved(folder, [0, 100, 1, 1, 0, 0, 0, 13]); dial = Dial(folder); dial.ready()
        ok("a color saved by 0.1.10 stays the same", colors()["choice"] == "Rose", colors())
        dial.stop(); saved(folder, [1, 60, 2, 0, 0, 0]); dial = Dial(folder); time.sleep(1.5)  # 0.1.5 had no Night clock
        call(f"/api/config/config_entries/entry/{entry}/reload", {}); dial.ready()
        until(lambda: call("/api/states/" + entity("look"))["state"] not in ("unavailable", "unknown"), 20)
        now = {w: is_(w, v)["state"] for w, v in (("look", "Fill"), ("glow", "Bright"), ("rest[ _]after", "15 seconds"), ("night[ _]clock", "Dim"), ("color", "Standard"))}
        ok("the settings of 0.1.5 are still there", list(now.values()) == ["Fill", "Bright", "15 seconds", "Dim", "Standard"], now)
    finally: dial.stop()
    if "-v" in sys.argv: print("\n".join(dial.log))
print(f"colors: {passed} of {passed + failed} passed"); sys.exit(bool(failed))
