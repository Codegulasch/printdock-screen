# Schein-U1 im Leerlauf: nennt den Ordner mit den G-Code-Dateien und schreibt jeden G-Code-Befehl mit
import json, sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, o):
        b = json.dumps(o).encode(); self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if self.path.startswith("/server/files/roots"): return self.send({"result": [{"name": "gcodes", "path": sys.argv[1]}]})
        self.send({"result": {"status": {"webhooks": {"state": "ready"}, "print_stats": {"state": "standby", "filename": ""}}}})
    def do_POST(self):
        u = urlparse(self.path)
        if u.path == "/printer/gcode/script": print("GCODE", parse_qs(u.query)["script"][0][:60], file=sys.stderr, flush=True)
        self.send({"result": "ok"})
ThreadingHTTPServer(("127.0.0.1", 17128), H).serve_forever()
