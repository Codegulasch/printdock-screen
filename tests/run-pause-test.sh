#!/bin/sh
# Pause beim Druck vorbereiten und wandernde Ruhe-Anzeige gegen einen Schein-U1
cd "$(dirname "$0")/.." || exit 1
[ -f build/gcodes/Halterung_Werkbank_v3.gcode ] || { mkdir -p build/gcodes; python3 tests/make_gcode.py build/gcodes/Halterung_Werkbank_v3.gcode; }
python3 tests/fake_pause.py "$PWD/build/gcodes" 2>build/pause-gcode.log & P=$!
sleep 1
PDS_FLOW=http://127.0.0.1:17128 PDS_PAUSE=Halterung_Werkbank_v3.gcode ./build/sim/printdock-screen --config /dev/null --sim /tmp; R=$?
kill $P; wait $P 2>/dev/null
cat build/pause-gcode.log
grep -q "SET_PAUSE_AT_LAYER ENABLE=1 LAYER=" build/pause-gcode.log && grep -A1 "SET_PAUSE_AT_LAYER ENABLE=1" build/pause-gcode.log | grep -q SDCARD_PRINT_FILE || { echo "FEHLT  Befehle in der richtigen Reihenfolge"; R=1; }
exit $R
