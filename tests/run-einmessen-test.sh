#!/bin/sh
# „Alles einmessen“ gegen einen Schein-U1: kompletter Ablauf, Kopf 3 scheitert einmal, Abbruch beim Vermessen
cd "$(dirname "$0")/.." || exit 1
R=0
for a in "1 0 kompletter Ablauf" "1 1 Fehler an Kopf 3" "2 0 Abbruch"; do
  set -- $a
  M=$1 F=$2; shift 2
  echo "=== $*"
  FEHL=$F python3 tests/fake_einmessen.py 2>/tmp/fake_einmessen.log & P=$!
  sleep 1
  OUT=$(PDS_FLOW=http://127.0.0.1:17132 PDS_EINMESSEN=$M ./build/sim/printdock-screen --config /dev/null --sim /tmp)
  echo "$OUT"
  kill $P; wait $P 2>/dev/null
  case $M$F in
    10) echo "$OUT" | grep -q "ERGEBNIS 3 1 X 52 Hz, Y 41 Hz" && echo "$OUT" | grep -q "ERGEBNIS 2 1 Unterschied 0,14 mm" || R=1 ;;
    11) echo "$OUT" | grep -q "Kopf 3 ließ sich nicht" && echo "$OUT" | grep -q "ERGEBNIS 1 1 gemessen" || R=1 ;;
    20) echo "$OUT" | grep -q "ERGEBNIS 1 3 nicht gemacht" && grep -q PROBE_ABORT /tmp/fake_einmessen.log || R=1 ;;
  esac
done
[ $R = 0 ] && echo ALLES OK || echo FEHLGESCHLAGEN
exit $R
