#!/bin/sh
# Alles, was ohne Zutun etwas auslöst: geplanter Start, Leise-Modus, weiter nach Stromausfall
cd "$(dirname "$0")/.." || exit 1
PDS_KOMFORT=1 PDS_FLOW=http://127.0.0.1:9 ./build/sim/printdock-screen --config /dev/null --sim /tmp
