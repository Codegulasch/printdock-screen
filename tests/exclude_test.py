# Vergleicht die Original- und die korrigierte exclude_object.py: Teil B überspringen, parken (Pause), dann nur Filament fördern
import importlib.util, sys
def load(p):
    s = importlib.util.spec_from_file_location("eo", p); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); return m
class Ext:
    def __init__(s, n): s.n = n; s.last_position = 0.
    def get_name(s): return s.n
class TH:
    max_physical_extruder_num = 4
    def __init__(s): s.pos = [0.]*4; s.log = []; s.ex = Ext("extruder")
    def get_extruder(s): return s.ex
    def get_position(s): return list(s.pos)
    def move(s, p, v): s.pos = list(p); s.log.append(tuple(round(x, 3) for x in p))
class GM:  # wie gcode_move: merkt sich last_position, liest sie nach manual_move neu
    def __init__(s, th): s.t = th; s.last = [0.]*4
    def set_move_transform(s, t, force=False): o = s.t; s.t = t; return o
    def reset_last_position(s): s.last = s.t.get_position()
    def g1(s, **k):
        for i, a in enumerate("xyz"):
            if a in k: s.last[i] = float(k[a])
        s.last[3] += k.get("e", 0); s.t.move(list(s.last), 100)
class G:
    def register_command(s, *a, **k): pass
class TT:
    def is_active(s): return False
class P:
    def __init__(s): s.th = TH(); s.gm = GM(s.th); s.o = {"gcode": G(), "toolhead": s.th, "tuning_tower": TT()}
    def get_printer(s): return s
    def lookup_object(s, n, d=None): return s.th.ex if n.startswith("extruder") else s.o.get(n, d)
    def load_object(s, c, n): return s.gm
    def register_event_handler(s, *a): pass
def run(path):
    p = P(); m = load(path); eo = m.ExcludeObject(p); eo._handle_connect(); g = p.gm; th = p.th
    g.g1(x=40, y=40, z=2); eo._register_transform(); g.reset_last_position()
    eo.current_object = "A"
    for x in range(20, 71, 5): g.g1(x=x, y=50, e=1)  # der Umrechner lernt erst fünf Fördermoves
    a_end = list(th.pos); eo.excluded_objects = ["B"]; eo.current_object = "B"
    for x in (200, 210, 220): g.g1(x=x, y=240, e=1)
    assert th.pos[:2] == a_end[:2], "übersprungenes Teil wurde angefahren"
    # Pause: Makro parkt mit manual_move, danach fördert es Filament (G1 E30 ohne XY)
    th.move([45, 300.5, 7, th.pos[3]], 100); g.reset_last_position()
    eo.current_object = None; g.g1(e=30)
    parked = [round(v, 3) for v in th.pos[:2]]
    # weiter mit Teil A auf nächster Schicht
    eo.current_object = "A"; g.g1(x=50, y=50, z=2.2); g.g1(x=60, y=50, e=1)
    return parked, [round(v, 3) for v in th.pos[:3]]
ok = True
for name, f, want in (("Original", sys.argv[1], None), ("korrigiert", sys.argv[2], [45, 300.5])):
    parked, end = run(f); print(f"{name}: beim Fördern in der Parkposition steht der Kopf bei {parked} (geparkt war [45, 300.5]), danach {end}")
    if want: ok = parked == want and end == [60, 50, 2.2]
sys.exit(0 if ok else 1)
