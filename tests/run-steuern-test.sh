#!/bin/sh
# Handsteuerung: Pfeile fahren in die gezeigte Richtung, Grenzen halten, Kopfwechsel senkt vorher das Bett
cd "$(dirname "$0")/.." || exit 1
PDS_STEUERN=1 PDS_FLOW=http://127.0.0.1:9 ./build/sim/printdock-screen --config /dev/null --sim /tmp
