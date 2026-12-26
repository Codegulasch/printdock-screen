#!/bin/sh
# Endless Print: Lage der Teile, Fotovergleich, ganzer Ablauf und alle Störungen, nach denen nichts von selbst starten darf
cd "$(dirname "$0")/.." || exit 1
D=$(mktemp -d) || exit 1
trap 'rm -rf "$D"' EXIT
awk 'BEGIN {
  print "M83\n;TYPE:Custom\nG1 X10 Y3 Z0.2\nG1 X50 Y3 E15"
  for (i = 1; i <= 60; i++) {
    printf ";LAYER_CHANGE\n;Z:%.1f\nG1 Z%.1f\n", i * .2, i * .2
    for (k = 0; k < 2; k++) {
      x = k ? 155 : 85
      printf ";TYPE:Outer wall\nG1 X%d Y120\nG1 X%d Y120 E1\nG1 X%d Y150 E1\nG1 X%d Y150 E1\nG1 X%d Y120 E1\n", x, x + 30, x + 30, x, x
    }
  }
}' > "$D/kloetze.gcode"
PDS_GCODES="$D" PDS_ENDLESS=1 PDS_FLOW=http://127.0.0.1:9 ./build/sim/printdock-screen --config /dev/null --sim /tmp || exit 1
# ganzer Ablauf über HTTP gegen einen Schein-U1 (braucht python3 mit Pillow)
${PYTHON:-python3} tests/fake_endless.py > "$D/u1.log" 2>&1 & P=$!
sleep 1
PDS_GCODES="$D" PDS_ENDLESS_LIVE=1 PDS_FLOW=http://127.0.0.1:17131 ./build/sim/printdock-screen --config /dev/null --sim /tmp; R=$?
kill $P; wait $P 2>/dev/null
cat "$D/u1.log"
[ $R = 0 ] && ! grep -q "FEHLT\|Traceback" "$D/u1.log" && [ "$(grep -c '^Start' "$D/u1.log")" = 3 ]
