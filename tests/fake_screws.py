# Schein-U1 für den Bettschrauben-Ablauf (Verhalten nach auto_screws_tilt_adjust.py); PLATE=0: Platte fehlt beim ersten Prüfen
import json, os, sys, time, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
S = {"probe_step": "adjust_idle", "current_point": 0, "adjust_tolerance": 0.025, "screw_adjust_threshold": 0.05, "target_z": None, "need_adjusted_z": None, **{f"base_point{i}": None for i in range(1, 5)}}
M = {"main_state": "IDLE", "action_code": "IDLE"}
base = [0.31, 0.12, 0.19, 0.16]; F = {"abort": False, "plate": os.environ.get("PLATE", "1") == "1"}; lock = threading.Lock()
class Err(Exception): pass
class Abort(Exception): pass
def pub(t=None):
    for i in range(4): S[f"base_point{i+1}"] = round(base[i], 5)
    S["target_z"] = t if t is not None else sum(base) / 4
def run(c):
    print("G", c, file=sys.stderr, flush=True)
    if c.endswith("_ENTRY"): M["main_state"] = "SCREWS_TILT_ADJUST"; F["abort"] = False; S["probe_step"] = "adjust_start"
    elif c.endswith("_EXIT"): M["main_state"] = "IDLE"; S["probe_step"] = "adjust_idle"
    elif c.startswith("AUTO_SCREWS") and M["main_state"] != "SCREWS_TILT_ADJUST": raise Err("requires SCREWS_TILT_ADJUST mode")
    elif c.endswith("_HOMING"): S["probe_step"] = "adjust_homing"; time.sleep(.5); S["probe_step"] = "adjust_homing_done"
    elif c.endswith("_DETECT_PLATE"):
        S["probe_step"] = "adjust_plate_detecting"; time.sleep(.5)
        if not F["plate"]: F["plate"] = True; S["probe_step"] = "adjust_plate_detection_error"; raise Err('{"coded": "0003-0530-0000-0010", "msg":"The plate has been removed"}')
    elif c.endswith("_REFERENCE_POINTS"):
        S["probe_step"] = "adjust_probe_refpoint"
        for i in range(4):
            time.sleep(.4); S["current_point"] = i + 1
            if F["abort"]: S["probe_step"] = "adjust_aborted"; return
        pub(); S["probe_step"] = "adjust_complete" if max(base) - min(base) < .05 else "adjust_refpoint_done"
    elif c.endswith("_MANUAL_TUNING"):
        if S["probe_step"] != "adjust_refpoint_done": raise Err("Must complete probing refpoint")
        try:
            while True:
                for n in (2, 3, 4, 1):
                    if F["abort"]: raise Abort
                    S["probe_step"] = "adjust_wait_manual"; S["current_point"] = n
                    while S["probe_step"] == "adjust_wait_manual":
                        S["need_adjusted_z"] = S["target_z"] - base[n-1]
                        if F["abort"]: raise Abort
                        time.sleep(.3); base[n-1] += (S["target_z"] - base[n-1]) * .5; pub(S["target_z"])  # jemand dreht
                S["probe_step"] = "adjust_verify"; time.sleep(.6)
                if max(base) - min(base) < .05: S["probe_step"] = "adjust_complete"; return
        except Abort: S["probe_step"] = "adjust_aborted"
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, o, code=200):
        b = json.dumps(o).encode(); self.send_response(code); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if self.path.startswith("/printer/objects/query"):
            self.send({"result": {"status": {"webhooks": {"state": "ready"}, "print_stats": {"state": "standby"}, "toolhead": {"extruder": "extruder", "homed_axes": "xyz"}, "machine_state_manager": M, "auto_screws_tilt_adjust": S,
              "defect_detection": {"main_enable": True, "noodle": {"enable": True, "sensitivity": "low"}, "clean_bed": {"enable": True, "sensitivity": "high"}, "wraphead": {"enable": False, "sensitivity": "medium"}}}}})
        else: self.send({"error": "nf"}, 404)
    def do_POST(self):
        u = urlparse(self.path)
        if u.path.endswith("/next_point_adjust"):
            print("NEXT", S["current_point"], file=sys.stderr, flush=True)
            if S["probe_step"] == "adjust_wait_manual": S["probe_step"] = "adjust_next_point_adjust"; return self.send({"result": {"state": "success"}})
            return self.send({"result": {"state": "error", "message": "Not in wait manual adjust screws state"}})
        if u.path.endswith("/abort_screws_adjust"): print("ABORT", file=sys.stderr, flush=True); F["abort"] = True; return self.send({"result": {"state": "success"}})
        if u.path == "/printer/gcode/script":
            with lock:
                try:
                    for c in parse_qs(u.query)["script"][0].split("\n"): run(c)
                except Err as e: return self.send({"error": {"code": 400, "message": str(e)}}, 400)
        self.send({"result": "ok"})
ThreadingHTTPServer(("127.0.0.1", 17126), H).serve_forever()
