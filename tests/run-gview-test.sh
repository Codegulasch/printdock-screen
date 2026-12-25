#!/bin/sh
# Schicht-Ansicht: Beispieldatei erzeugen, zeichnen und live verfolgen (Bilder in build/gview)
cd "$(dirname "$0")/.." && mkdir -p build/gview
[ "$(uname)" = Darwin ] && MAC="-Itests/mac -include tests/mac/mac.h" || MAC=""
gcc $MAC -O2 -g -fsanitize=address,undefined -std=gnu11 -Isrc -Ithird_party/cjson tests/gview_test.c src/gview.c src/http.c third_party/cjson/cJSON.c -lm -lpthread -o build/gview/test || exit 1
python3 tests/make_gcode.py build/gview/a.gcode 60
python3 tests/fake_live.py build/gview/a.gcode 7199 30 & P=$!
sleep 1; PDS_GCODES=build/gview build/gview/test a.gcode build/gview http://127.0.0.1:7199; R=$?
kill $P; exit $R
