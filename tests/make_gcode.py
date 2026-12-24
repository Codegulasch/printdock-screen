# Erzeugt eine Beispiel-Druckdatei im Stil von (Snapmaker) Orca: zweifarbiges Teil mit Löchern, Füllung, Bögen und Reinigungsturm
import math, sys
out = open(sys.argv[1], "w"); LAYERS = int(sys.argv[2]) if len(sys.argv) > 2 else 60; FINE = float(sys.argv[3]) if len(sys.argv) > 3 else 2.4
w = out.write
w("; HEADER_BLOCK_START\n; total layer number: %d\n; HEADER_BLOCK_END\nM83\nG90\n;TYPE:Custom\nT0\nG1 X5 Y5 F9000\nG1 X200 Y5 E20\nSET_PRINT_STATS_INFO TOTAL_LAYER=%d\n" % (LAYERS, LAYERS))
pos = [0, 0]
def go(x, y): w(f"G1 X{x:.3f} Y{y:.3f} F18000\n"); pos[:] = [x, y]
def ex(x, y): d = math.hypot(x-pos[0], y-pos[1]); w(f"G1 X{x:.3f} Y{y:.3f} E{d*.033:.5f}\n"); pos[:] = [x, y]
def ring(cx, cy, r, arc=False):
    go(cx+r, cy)
    if arc:
        w(f"G3 X{cx-r:.3f} Y{cy:.3f} I{-r:.3f} J0 E{math.pi*r*.033:.5f}\nG3 X{cx+r:.3f} Y{cy:.3f} I{r:.3f} J0 E{math.pi*r*.033:.5f}\n"); return
    for i in range(1, 49): ex(cx+r*math.cos(i*math.pi/24), cy+r*math.sin(i*math.pi/24))
def rect(x0, y0, x1, y1):
    go(x0, y0); [ex(*p) for p in ((x1, y0), (x1, y1), (x0, y1), (x0, y0))]
holes = [(100, 100, 7), (170, 100, 7), (100, 170, 7), (170, 170, 7), (135, 135, 18)]
def spans(y, x0, x1, holes, pad):
    cuts = [(x0, x1)]
    for cx, cy, r in holes:
        r += pad
        if abs(y-cy) < r:
            h = math.sqrt(r*r-(y-cy)**2); new = []
            for a, b in cuts:
                if cx+h <= a or cx-h >= b: new.append((a, b)); continue
                if cx-h > a: new.append((a, cx-h))
                if cx+h < b: new.append((cx+h, b))
            cuts = new
    return cuts
for n in range(1, LAYERS+1):
    z = n*.2
    w(f";LAYER_CHANGE\n;Z:{z:.2f}\n;HEIGHT:0.2\nG1 E-.8 F1800\nG1 Z{z+.4:.2f} F1200\nSET_PRINT_STATS_INFO CURRENT_LAYER={n}\nT0\n;TYPE:Prime tower\n")
    for i in range(6): rect(205+i*.9, 82+i*.9, 225-i*.9, 102-i*.9)
    w(f"G1 Z{z:.2f}\nG1 E.8 F1800\n;TYPE:Inner wall\n"); rect(85.9, 85.9, 184.1, 184.1)
    for h in holes: ring(h[0], h[1], h[2]+.45)
    w(";TYPE:Outer wall\n"); rect(85.4, 85.4, 184.6, 184.6)
    for i, h in enumerate(holes): ring(*h, arc=i == 4)
    solid = n <= 3 or n > LAYERS-3
    w(";TYPE:Bottom surface\n" if solid else ";TYPE:Sparse infill\n")
    step, y, flip = (.45 if solid else FINE), 86.6, False
    while y < 183.4:
        for a, b in (spans(y, 86.6, 183.4, holes, .9)[::-1] if flip else spans(y, 86.6, 183.4, holes, .9)):
            if b-a > 1: go(*((b, y) if flip else (a, y))); ex(*((a, y) if flip else (b, y)))
        y += step; flip = not flip
    w("T1\n;TYPE:Prime tower\n"); rect(210, 87, 220, 97)
    w(";TYPE:Outer wall\n"); [ring(135, 135, r) for r in (12, 11.55, 6)]
    w(";TYPE:Internal solid infill\n")
    for k in range(10): ring(135, 135, 11.1-k*.45)
w("; CONFIG_BLOCK_START\n; filament_colour = #FF7A1A;#1565C0;#FFFFFF;#1B1B1B\n; CONFIG_BLOCK_END\n"); out.close()
