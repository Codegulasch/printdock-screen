# Schein-U1 beim Bettvermessen: Zustand und Tätigkeit als Zahl, wie ihn machine_state_manager.py meldet
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        b = json.dumps({"result": {"status": {"webhooks": {"state": "ready"}, "print_stats": {"state": "standby", "filename": ""},
            "heater_bed": {"temperature": 54.0, "target": 56.0}, "machine_state_manager": {"main_state": 3, "action_code": 258}}}}).encode()
        self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
ThreadingHTTPServer(("127.0.0.1", 17129), H).serve_forever()
