# Schein-Moonraker für tests/mr_test.c und tests/data_test.c
# Kopplung an PrintDock testen: PD_URL=http://127.0.0.1:3399 PD_PRINTER=<id> PD_KEY=<key> python3 tests/fake_moonraker.py
import io, json, os, sys, time
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import urlparse, parse_qs, unquote
STATUS = {
 "webhooks": {"state": "ready", "state_message": "Printer is ready"},
 "print_stats": {"state": "printing", "filename": "Halterung_v3.gcode", "print_duration": 600, "message": "", "info": {"current_layer": 12, "total_layer": 80}},
 "virtual_sdcard": {"progress": 0.25}, "display_status": {"progress": 0.0},
 "toolhead": {"extruder": "extruder2", "homed_axes": "xyz"}, "fan": {"speed": 0.5},
 "extruder": {"temperature": 214.7, "target": 215}, "extruder1": {"temperature": 25, "target": 0},
 "extruder2": {"temperature": 240.1, "target": 240}, "extruder3": {"temperature": 24, "target": 0},
 "heater_bed": {"temperature": 60.2, "target": 60},
 "print_task_config": {"filament_type": ["PLA", "PETG", "NONE", "TPU"], "filament_sub_type": ["Matte", "Basic", "", "95A"], "filament_vendor": ["Snapmaker", "eSun", "", "NONE"], "filament_color_rgba": ["FF7A1AFF", "FFFFFFFF", "00000000", "1565C0FF"]},
 "filament_detect": {"info": [{"MAIN_TYPE": "PLA", "SUB_TYPE": "Matte", "MANUFACTURER": "Snapmaker", "RGB_1": 16742938, "WEIGHT": 750}, {"MAIN_TYPE": "NONE"}, {"MAIN_TYPE": "NONE"}, {"MAIN_TYPE": "NONE"}]},
 "gcode_move": {"speed_factor": 1.1, "extrude_factor": 0.98, "homing_origin": [0, 0, -0.03, 0]},
 "machine_state_manager": {"main_state": "PRINTING", "action_code": "IDLE"},
 "filament_feed left": {"extruder0": {"module_exist": True, "filament_detected": True, "channel_state": "load_finish"}, "extruder1": {"module_exist": True, "filament_detected": False, "channel_state": "wait_insert"}},
 "filament_feed right": {"extruder2": {"module_exist": True, "filament_detected": True, "channel_state": "unload_doing"}, "extruder3": {"module_exist": True, "filament_detected": True, "channel_state": "preload_finish"}},
}
def png(color):
    from PIL import Image
    b = io.BytesIO(); Image.new("RGB", (48, 48), color).save(b, "PNG"); return b.getvalue()
FILES = [("teile/Halterung_v3.gcode", 3600, "PLA", 41.5), ("Kalibrierwuerfel.gcode", 900, "PLA;PETG", 8.1), ("alt.gcode", 7200, "PETG", 120)]
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, obj, code=200, raw=None, ctype="application/json"):
        b = raw if raw is not None else json.dumps(obj).encode(); self.send_response(code); self.send_header("Content-Type", ctype); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        u = urlparse(self.path); q = parse_qs(u.query); p = unquote(u.path)
        if p == "/printer/objects/query": self.send({"result": {"eventtime": 1, "status": STATUS}})
        elif p == "/server/files/list": self.send({"result": [{"path": f, "modified": time.time() - i * 3600, "size": 1000} for i, (f, *_r) in enumerate(FILES)] + [{"path": ".thumbs/x.png", "modified": 0, "size": 1}]})
        elif p == "/server/files/metadata":
            fn = q.get("filename", [""])[0]
            f = next((x for x in FILES if x[0] == fn), None)
            if not f: return self.send({"error": "nf"}, 404)
            self.send({"result": {"estimated_time": f[1], "filament_type": f[2], "filament_weight_total": f[3], "layer_height": 0.2, "thumbnails": [{"width": 32, "height": 32, "relative_path": ".thumbs/a-32.png"}, {"width": 300, "height": 300, "relative_path": ".thumbs/a-300.png"}]}})
        elif p.startswith("/server/files/gcodes/") and p.endswith(".gcode"):
            body = ("; HEADER_BLOCK_START\n; filament used [g] = 41.20, 0.00, 3.10\n; HEADER_BLOCK_END\nG28\n" + "G1 X1\n" * 2000 +
                    "; CONFIG_BLOCK_START\n; filament_colour = #FF7A1A;#FFFFFF;#1565C0\n; filament_type = PLA;PETG;PLA\n; nozzle_temperature = 220,240,215\n; filament_flow_ratio = 0.98,0.95,1\n; CONFIG_BLOCK_END\n").encode()
            rng = self.headers.get("Range", "")
            if rng.startswith("bytes=-"): part = body[-int(rng[7:]):]
            elif rng.startswith("bytes="):
                a, b = rng[6:].split("-"); part = body[int(a):int(b) + 1]
            else: part = body
            self.send(None, code=206 if rng else 200, raw=part, ctype="text/plain")
        elif p.startswith("/server/files/gcodes/"):
            self.send(None, raw=png((46, 125, 69) if "teile/" in p else (30, 136, 229)), ctype="image/png")
        elif p == "/server/history/list":
            self.send({"result": {"count": 2, "jobs": [{"filename": "teile/Halterung_v3.gcode", "status": "completed", "start_time": time.time() - 9000, "end_time": time.time() - 5000, "print_duration": 3900, "filament_used": 5120, "exists": True}, {"filename": "weg.gcode", "status": "cancelled", "start_time": time.time() - 99000, "end_time": time.time() - 98000, "print_duration": 300, "filament_used": 100, "exists": False}]}})
        elif p == "/printer/info": self.send({"result": {"software_version": "v0.12.0-test", "hostname": "lava", "state": "ready"}})
        elif p == "/server/info": self.send({"result": {"moonraker_version": "v0.9.3-test", "klippy_state": "ready"}})
        elif p == "/server/files/directory": self.send({"result": {"disk_usage": {"total": 27.9e9, "used": 6.5e9, "free": 21.4e9}}})
        elif p == "/server/files/config/printdock-screen.json" and os.environ.get("PD_URL"):
            self.send({"url": os.environ["PD_URL"], "key": os.environ.get("PD_KEY", ""), "printerId": os.environ["PD_PRINTER"], "name": "U1"})
        else: self.send({"error": "nf"}, 404)
    def do_POST(self):
        n = int(self.headers.get("Content-Length") or 0)
        if n: self.rfile.read(n)
        print("POST", self.path, file=sys.stderr, flush=True); self.send({"result": "ok"})
    def do_DELETE(self):
        print("DELETE", self.path, file=sys.stderr, flush=True); self.send({"result": "ok"})
HTTPServer(("127.0.0.1", 17125), H).serve_forever()
