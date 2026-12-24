#!/bin/sh
# Geführtes Einstellen der Bettschrauben gegen einen Schein-U1: Platte fehlt → auflegen → drehen → fertig; danach Abbruch
cd "$(dirname "$0")/.." || exit 1
for a in "" 1; do
  echo "=== ${a:+Abbruch}${a:-kompletter Ablauf}"
  PLATE=${a:-0} python3 tests/fake_screws.py & P=$!
  sleep 1
  PDS_FLOW=http://127.0.0.1:17126 ${a:+env PDS_ABORT=1} ./build/sim/printdock-screen --sim /tmp
  kill $P; wait $P 2>/dev/null
done
