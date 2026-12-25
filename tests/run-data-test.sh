#!/bin/sh
# Hintergrund-Daten gegen den Schein-Server testen. Mit PrintDock: PD_URL, PD_PRINTER (und PD_KEY) setzen.
set -e
cd "$(dirname "$0")/.."
make sim >/dev/null   # LVGL-Objekte (lodepng) aus dem Simulator-Build
[ "$(uname)" = Darwin ] && MAC="-Itests/mac -include tests/mac/mac.h" || MAC=""
gcc $MAC -O1 -Isrc -Ithird_party/cjson -Ithird_party/lvgl -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE tests/data_test.c src/data.c src/moonraker.c src/net.c src/http.c third_party/cjson/cJSON.c \
  $(find build/sim/obj/third_party/lvgl -name "*.o") src/fonts/kz_13.c -lpthread -lm -o build/data_test
python3 tests/fake_moonraker.py & FM=$!
sleep 1
./build/data_test || true
kill $FM
