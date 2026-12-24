# Moonraker-Ersatz für die Live-Ansicht: fährt eine G-Code-Datei ab; Klipper liest 40 Zeilen voraus, Kopfversatz 1,5/-0,8 mm
import http.server, json, re, sys, time
lines = open(sys.argv[1], "rb").read().split(b"\n"); start = int(sys.argv[3]); off = 0; pts = []; x = y = 0.
n = 0
for l in lines:
    off += len(l)+1
    m = re.search(rb"CURRENT_LAYER=(\d+)", l); n = int(m[1]) if m else n
    if l.startswith(b"G1 "):
        a = re.search(rb"X([\d.]+)", l); b = re.search(rb"Y([\d.]+)", l)
        if a: x = float(a[1])
        if b: y = float(b[1])
        if n >= start and (a or b): pts.append((off, x, y))
t0 = time.time()
class H(http.server.BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_GET(s):
        i = min(int((time.time()-t0)*12), len(pts)-41); p = pts[i]
        b = json.dumps({"result": {"status": {"motion_report": {"live_position": [p[1]+1.5, p[2]-.8, 5, 0]}, "virtual_sdcard": {"file_position": pts[i+40][0], "is_active": True}, "gcode_move": {"homing_origin": [1.5, -.8, 0, 0]}}}}).encode()
        s.send_response(200); s.send_header("Content-Length", str(len(b))); s.end_headers(); s.wfile.write(b)
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), H).serve_forever()
