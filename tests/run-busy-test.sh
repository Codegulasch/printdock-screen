#!/bin/sh
# Anzeige „läuft gerade“ gegen einen Schein-U1, der Zahlen meldet
cd "$(dirname "$0")/.." || exit 1
python3 tests/fake_busy.py & P=$!
sleep 1
PDS_FLOW=http://127.0.0.1:17129 PDS_BUSY=1 ./build/sim/printdock-screen --config /dev/null --sim /tmp; R=$?
kill $P; wait $P 2>/dev/null
exit $R
