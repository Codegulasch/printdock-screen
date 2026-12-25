# Beispiel-Druckdatei für die Bilder: Winkel mit zwei Stützen, Farbwechsel in der Mitte
import math, sys
N = int(sys.argv[2]) if len(sys.argv) > 2 else 230
W = open(sys.argv[1], "w").write
W(f"M83\nG90\n;TYPE:Custom\nT0\nG1 X5 Y5\nG1 X200 Y5 E20\nSET_PRINT_STATS_INFO TOTAL_LAYER={N}\n")
P = [0, 0]
def go(x, y): W(f"G1 X{x:.2f} Y{y:.2f}\n"); P[:] = x, y
def ex(x, y): W(f"G1 X{x:.2f} Y{y:.2f} E{math.hypot(x-P[0], y-P[1])*.033:.4f}\n"); P[:] = x, y
def rect(x, y, a, b, holes=(), solid=True):
    for typ, o in (("Inner wall", .45), ("Outer wall", 0)):
        W(f";TYPE:{typ}\n"); go(x+o, y+o)
        for q in ((x+a-o, y+o), (x+a-o, y+b-o), (x+o, y+b-o), (x+o, y+o)): ex(*q)
        for cx, cy, r in holes:
            go(cx+r, cy)
            for i in range(1, 37): ex(cx+(r+o)*math.cos(i*math.pi/18), cy+(r+o)*math.sin(i*math.pi/18))
    W(";TYPE:%s\n" % ("Top surface" if solid else "Sparse infill")); yy = y+.9
    while yy < y+b-.8:
        cuts = [(x+.9, x+a-.9)]
        for cx, cy, r in holes:
            if abs(yy-cy) < r+.5:
                h = math.sqrt((r+.5)**2-(yy-cy)**2); cuts = [c for s, e in cuts for c in ((s, min(e, cx-h)), (max(s, cx+h), e)) if c[1] > c[0]]
        for s, e in cuts: go(s, yy); ex(e, yy)
        yy += .45 if solid else 3
X, Y, B, T = 75, 90, 120, 75  # Platte; hinten steht die Wand
for n in range(1, N+1):
    z = n*.4
    W(f"M73 P{int(100*n/N)} R{round(222*(1-(n-1)/N))}\n;LAYER_CHANGE\n;Z:{z:.2f}\nG1 Z{z:.2f}\nSET_PRINT_STATS_INFO CURRENT_LAYER={n}\nT{1 if N*.66 < n <= N*.77 else 0}\n")
    if n <= 30: rect(X, Y, B, T, ((X+45, Y+27, 6), (X+75, Y+27, 6)), n < 4 or n > 27); continue
    rect(X, Y+T-14, B, 14, solid=n > N-3)
    t = 58*(1-(z-12)/76)
    if t > 2:
        for x in (X+14, X+94): rect(x, Y+T-14-t, 12, t, solid=n % 8 > 5)
W("; filament_colour = #FF7A1A;#FFFFFF;#1B1B1B;#1565C0\n")
