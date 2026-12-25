#!/bin/sh
# Assistent „Spule wechseln“ gegen einen Schein-U1: festes Filament mit Fehlversuch, TPU, Spule im Druck leer, Original-Spule
cd "$(dirname "$0")/.." || exit 1
R=0
for m in 0 1 2 3; do
  echo "=== Ablauf $m"
  MODE=$m python3 tests/fake_spool.py & P=$!
  sleep 1
  PDS_FLOW=http://127.0.0.1:17127 PDS_SPOOL=$m ./build/sim/printdock-screen --config /dev/null --sim /tmp || R=1
  kill $P; wait $P 2>/dev/null
done
exit $R
