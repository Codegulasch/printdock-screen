# Schein-U1 für den Assistenten „Spule wechseln“ (Verhalten nach filament_feed.py). MODE: 0 fest (mit einem Fehlversuch), 1 TPU, 2 Spule im Druck leer, 3 Original-Spule mit Tag
# Wie im Original: Herausziehen löscht die Sorte, Einstecken liest den Tag
import json, os, sys, time, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
MODE = int(os.environ.get("MODE", "0")); lock = threading.Lock()
F = {"module_exist": True, "filament_detected": MODE != 2, "disable_auto": False, "channel_state": "load_finish" if MODE != 2 else "wait_insert", "channel_error": "ok"}
C = {"filament_type": ["PLA", "NONE", "NONE", "NONE"], "filament_sub_type": ["Matte", "", "", ""], "filament_vendor": ["Snapmaker", "", "", ""], "filament_color_rgba": ["FF7A1AFF"] * 4,
     "filament_soft": [False] * 4, "filament_official": [False] * 4, "filament_exist": [True, False, False, False]}
H0 = {"temperature": 25, "target": 0, "nozzle_diameter": .4}; R = {"head": MODE != 2, "main": "IDLE", "job": "paused" if MODE == 2 else "standby", "exc": [], "fails": 1 if MODE == 0 else 0, "printing": MODE == 2}
if MODE == 1: C["filament_type"][0] = "TPU"; C["filament_soft"][0] = True; F["filament_detected"] = False; F["disable_auto"] = True
if MODE == 2: R["exc"] = [{"id": 523, "index": 0, "code": 0, "level": 2, "message": "e0_filament runout"}]
def st(s, t=.4): F["channel_state"] = s; time.sleep(t)
def person():  # zieht heraus und steckt ein, wenn der Ablauf so weit ist
    if MODE == 1: return
    if MODE in (0, 3):
        while F["channel_state"] != "unload_finish": time.sleep(.1)
        time.sleep(1.5); F["filament_detected"] = False; F["channel_state"] = "wait_insert"; C["filament_type"][0] = "NONE"; C["filament_vendor"][0] = "NONE"; time.sleep(5)
    else: C["filament_type"][0] = "PLA"; time.sleep(4); C["filament_type"][0] = "NONE"; time.sleep(4)
    F["filament_detected"] = True; st("preload_prepare"); st("preload_feeding", 1.2); st("preload_finish")
    if MODE == 3: time.sleep(1.5); C["filament_type"][0] = "PLA"; C["filament_sub_type"][0] = "Silk"; C["filament_vendor"][0] = "Snapmaker"; C["filament_official"][0] = True
def heat(v): H0["target"] = v; time.sleep(.5); H0["temperature"] = v
def run(c):
    print("G", c, file=sys.stderr, flush=True); a = dict(x.split("=", 1) for x in c.split()[1:] if "=" in x)
    if c.startswith("SET_PRINT_FILAMENT_CONFIG"):
        C["filament_type"][0] = a["FILAMENT_TYPE"]; C["filament_sub_type"][0] = a["FILAMENT_SUBTYPE"]; C["filament_vendor"][0] = a["VENDOR"]; C["filament_color_rgba"][0] = a["FILAMENT_COLOR_RGBA"]; C["filament_soft"][0] = a["FILAMENT_TYPE"] == "TPU"
    elif c.startswith("AUTO_FEEDING") and "AUTO" in a: F["disable_auto"] = a["AUTO"] == "0"
    elif c.startswith("AUTO_FEEDING") and a.get("UNLOAD") == "1":
        g = a.get("STAGE")
        if g != "doing": st("unload_homing"); st("unload_picking"); st("unload_heating", 0); heat(230); st("unload_heat_finish", .1)
        if g in (None, "doing"):
            assert F["channel_state"] == "unload_heat_finish"; st("unload_doing"); R["head"] = False; H0["target"] = 0; st("unload_finish", .1)
    elif c.startswith("AUTO_FEEDING") and a.get("LOAD") == "1":
        st("load_prepare"); st("load_feeding")
        if R["fails"]: R["fails"] -= 1; F["channel_error"] = "wheel_speed"; st("load_fail", 0); return "extruder[0]: state: load_feeding, error: wheel_speed!"
        heat(230); st("load_flushing"); F["channel_error"] = "ok"; R["head"] = True; H0["target"] = 0; st("load_finish", 0)
    elif c.startswith("MANUAL_FEEDING"):
        g = a["STAGE"]
        if g == "prepare": st("manual_sta_homing"); st("manual_sta_prepare_finish", 0)
        elif g == "extrude": heat(230); st("manual_sta_extruding"); st("manual_sta_extrude_finish", 0)
        elif g == "flush": st("manual_sta_flushing"); st("manual_sta_flush_finish", 0)
        else: H0["target"] = 0; R["head"] = True; st("manual_sta_finish"); st("load_finish", 0)
    elif c.startswith("CLEAR_EXCEPTION"): R["exc"] = []
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, o, code=200):
        b = json.dumps(o).encode(); self.send_response(code); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if self.path.startswith("/printer/objects/query"):
            C["filament_exist"][0] = R["head"] or F["filament_detected"]
            if R["printing"]: R["printing"] = False; job = "printing"
            else: job = R["job"]
            self.send({"result": {"status": {"webhooks": {"state": "ready"}, "print_stats": {"state": job, "filename": "x.gcode"}, "toolhead": {"extruder": "extruder", "homed_axes": "xyz"}, "extruder": H0, "print_task_config": C,
              "machine_state_manager": {"main_state": R["main"], "action_code": "IDLE"}, "filament_feed left": {"extruder0": F}, "filament_motion_sensor e0_filament": {"enabled": True, "filament_detected": R["head"]}, "exception_manager": {"exceptions": R["exc"] if job != "printing" else []}}}})
        else: self.send({"error": "nf"}, 404)
    def do_POST(self):
        u = urlparse(self.path)
        if u.path == "/printer/print/resume": print("RESUME", file=sys.stderr, flush=True); R["job"] = "printing"
        if u.path == "/printer/gcode/script":
            with lock:
                for c in parse_qs(u.query)["script"][0].split("\n"):
                    e = run(c)
                    if e: return self.send({"error": {"code": 400, "message": e}}, 400)
        self.send({"result": "ok"})
threading.Thread(target=person, daemon=True).start()
ThreadingHTTPServer(("127.0.0.1", 17127), H).serve_forever()
