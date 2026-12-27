# Schein-U1 für Endless Print: nimmt die Befehle über HTTP an, führt Kopf, Bett und Teil mit und liefert ein Kamerabild.
# Schreibt FEHLT, sobald ein Druck auf eine volle Platte startet oder der Kopf ins Teil fährt. Braucht Pillow.
import io, json, re, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse
from PIL import Image, ImageDraw
PORT = 17131
S = dict(x=5.0, y=5.0, z=100.0, homed="", kopf=None, teil=False, ty=0.0, job="standby", ende=0.0, kalt=0.0, starts=0)
lock = threading.RLock()
def log(*a): print(*a, flush=True)
def fehlt(t): log("FEHLT ", t)
def bild():
    im = Image.new("RGB", (640, 360), (70, 74, 78)); d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 640, 60), fill=(130, 130, 134)); d.polygon([(120, 90), (520, 90), (600, 330), (40, 330)], fill=(96, 98, 102))
    if abs(S["z"] - 50) > 4: d.rectangle((0, 250, 640, 360), fill=(20, 20, 20)) # nur auf Fotohöhe sieht das Bild so aus wie die Referenz
    if S["teil"]: d.rectangle((270, 250, 370, 320), fill=(40, 170, 80))
    b = io.BytesIO(); im.save(b, "JPEG", quality=88); return b.getvalue()
def zeile(l):
    w = l.split(); c = w[0]; p = {k[0]: float(k[1:]) for k in w[1:] if re.fullmatch(r"[A-Z]-?[\d.]+", k)}
    if c == "G28":
        xy = "X" in w or "Y" in w
        if xy and S["teil"]: fehlt("G28 X Y bei liegendem Teil (vergisst die Höhe)")
        if not xy:
            if S["teil"]: fehlt("Höhe angetastet, solange ein Teil liegt")
            i, j = p.get("I", 135), p.get("J", 135) # mit Höhenkarte: Bettmitte
            if S["teil"] and 40 < i < 230 and 75 < j < 195: fehlt("G28 tastet im Teil an")
            S["homed"] = "xyz"; S["z"] = 10.0
            if S["kopf"] is None: S["kopf"] = 1
        if xy and "z" not in S["homed"]: S["z"] += 5; S["homed"] = "xy"  # die Firmware senkt dann das Bett
        S["x"] = S["y"] = 5.0
    elif c == "SET_KINEMATIC_POSITION": S["homed"] = "xyz"
    elif c == "G1":
        if not S["homed"]: raise ValueError("Must home axis first")
        x, y, z = p.get("X", S["x"]), p.get("Y", S["y"]), p.get("Z", S["z"])
        if S["teil"] and z < 14 and ("X" in p and "Y" in p): fehlt("quer durch das Teil")
        if S["teil"] and "Z" in p and z < 14 and S["y"] < 235: fehlt("setzt auf dem Teil auf")
        if S["teil"] and z < 6 and y < S["y"] and y <= 2: S["teil"] = False; log("ok     Teil vom Bett geschoben")
        S["x"], S["y"], S["z"] = x, y, z
    elif c == "PARK_EXTRUDER": S["kopf"] = None
    elif re.fullmatch(r"T\d", c):
        if S["teil"]: fehlt("Werkzeug geholt, solange ein Teil liegt")
        S["kopf"] = int(c[1])
    elif c == "DEFECT_DETECTION_DETECT_BED":
        S["homed"] = "xy"
        if S["teil"]: raise ValueError("detected dirty bed")
    elif c == "SDCARD_PRINT_FILE_WITH_PARAMETERS":
        S["starts"] += 1
        log("Start", S["starts"])
        if S["teil"]: fehlt("Druck startet auf voller Platte")
        S["job"] = "printing"; S["ende"] = time.time() + 5
def tick():
    if S["job"] == "printing" and time.time() > S["ende"]:
        S.update(job="complete", teil=True, z=200.0, x=5.0, y=5.0, kopf=None, homed="", kalt=time.time())
def status():
    tick()
    bett = 60.0 if S["job"] == "printing" else max(24.0, 60 - 2 * (time.time() - S["kalt"]))
    r = {"webhooks": {"state": "ready"}, "print_stats": {"state": S["job"], "filename": "kloetze.gcode" if S["starts"] else "", "print_duration": 60},
         "toolhead": {"extruder": "extruder1", "homed_axes": S["homed"]}, "heater_bed": {"temperature": bett, "target": 0},
         "gcode_move": {"gcode_position": [S["x"], S["y"], S["z"], 0], "speed_factor": 1, "extrude_factor": 1},
         "defect_detection": {"main_enable": True, "clean_bed": {"enable": True}}, "machine_state_manager": {"main_state": 0, "action_code": 0},
         "print_task_config": {"filament_type": ["PLA"] * 4, "filament_color_rgba": ["FF7A1AFF"] * 4, "filament_exist": [True] * 4}}
    for i in range(4): r["extruder" + (str(i) if i else "")] = {"temperature": 28, "target": 0, "state": "ACTIVATE" if S["kopf"] == i else "PARKED"}
    for s, a in (("left", (0, 1)), ("right", (2, 3))): r["filament_feed " + s] = {f"extruder{i}": {"module_exist": True, "filament_detected": True, "channel_state": "load_finish"} for i in a}
    return r
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, o, code=200, raw=None):
        b = raw or json.dumps(o).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        p = urlparse(self.path).path
        with lock:
            if p == "/printer/objects/query": self.send({"result": {"status": status()}})
            elif p == "/server/webcams/list": self.send({"result": {"webcams": [{"snapshot_url": f"http://127.0.0.1:{PORT}/bild.jpg"}]}})
            elif p == "/bild.jpg": self.send(None, raw=bild())
            else: self.send({"error": "nf"}, 404)
    def do_POST(self):
        u = urlparse(self.path)
        g = parse_qs(u.query).get("script", [""])[0]
        time.sleep(.05)
        try:
            with lock:
                for l in g.split("\n"):
                    if l.strip(): zeile(l.strip())
            with lock:
                if S["teil"]: S["homed"] = ""  # am U1 galten die Achsen zwischen zwei Befehlen wieder als nicht referenziert
            self.send({"result": "ok"})
        except ValueError as e: self.send({"error": {"code": 400, "message": str(e)}}, 400)
ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()
