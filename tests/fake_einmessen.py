# Schein-U1 für „Alles einmessen“: Schrauben (aus fake_screws.py), Düsenversatz, Bett, Resonanz. FEHL=1: Kopf 3 scheitert beim ersten Mal
import os
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "fake_screws.py")).read().split("class H(BaseHTTPRequestHandler):")[0])
base[:] = [0.2, 0.19, 0.21, 0.2]
X = {"calibration_step": "idle"}; LOG = []; G = {"fehl": os.environ.get("FEHL") == "1", "stop": False}
NAMEN = ["extruder", "extruder1", "extruder2", "extruder3"]
schrauben = run
def say(m): LOG.append({"time": time.time(), "type": "response", "message": "// " + m})
def run(c):
    if c.startswith("AUTO_SCREWS") or c.startswith("G28"): return schrauben(c)
    print("G", c, file=sys.stderr, flush=True)
    if c.endswith("_PRESTART"): M["main_state"] = "XYZ_OFFSET_CALIBRATE"
    elif c.endswith("_EXIT"):
        M["main_state"] = "IDLE"
        for n in NAMEN: X.pop(n + "_last_xyz_result", None)
    elif c.startswith("EXTRUDER_OFFSET") and M["main_state"] != "XYZ_OFFSET_CALIBRATE": raise Err("requires XYZ_OFFSET_CALIBRATE")
    elif "_HEAT " in c or "_AUTO_CLEAN " in c or "_WAIT_COOL " in c or "DETECT_PLATE" in c: time.sleep(.2)
    elif "_PROBE_CALIBRATE " in c:
        i = int(c[-1]); G["stop"] = False
        for _ in range(10):
            time.sleep(.15)
            if G["stop"]: raise Err("probe aborted")
        if i == 2 and G["fehl"]: G["fehl"] = False; raise Err('{"coded": "0003", "msg":"probe triggered prior to movement"}')
        X[NAMEN[i] + "_last_xyz_result"] = [10 + i * .1, 20 - i * .05, 1 + i * .01]
    elif c.startswith("SHAPER_CALIBRATE"):
        for a in "xy":
            say(f"Testing axis {a}")
            for f in range(10, 100, 15): say(f"Testing frequency {f} Hz"); time.sleep(.3)
        for a, f in (("x", 52.4), ("y", 41.2)): say(f"Selected shaper_type_{a} = mzv, shaper_freq_{a} = {f} Hz")
    elif c.startswith("AUTO_BED_MESH") or "DETECT_BED_PLATE" in c or c.startswith("EXTRUDER_OFFSET"): time.sleep(.5)
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, o, code=200):
        b = json.dumps(o).encode(); self.send_response(code); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if self.path.startswith("/server/gcode_store"): return self.send({"result": {"gcode_store": LOG[-80:]}})
        if self.path.startswith("/printer/objects/query"):
            mesh = {"profile_name": "default", "mesh_min": [10, 10], "mesh_max": [260, 260], "probed_matrix": [[0, .02, .04], [.01, .03, .05], [-.06, .02, .08]]}
            return self.send({"result": {"status": {"webhooks": {"state": "ready"}, "print_stats": {"state": "standby"}, "toolhead": {"extruder": "extruder", "homed_axes": "xyz"}, "machine_state_manager": M,
              "auto_screws_tilt_adjust": S, "extruder_offset_calibration": X, "bed_mesh": mesh,
              "filament_detect": {}, "print_task_config": {"filament_exist": [True] * 4}}}})
        self.send({"error": "nf"}, 404)
    def do_POST(self):
        u = urlparse(self.path)
        if u.path.endswith("/probe_abort"): print("PROBE_ABORT", file=sys.stderr, flush=True); G["stop"] = True
        if u.path == "/printer/gcode/script":
            with lock:
                try:
                    for c in parse_qs(u.query)["script"][0].split("\n"): run(c)
                except Err as e: return self.send({"error": {"code": 400, "message": str(e)}}, 400)
        self.send({"result": "ok"})
ThreadingHTTPServer(("127.0.0.1", 17132), H).serve_forever()
