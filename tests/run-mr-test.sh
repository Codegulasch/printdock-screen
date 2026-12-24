#!/bin/sh
# Moonraker-Anbindung gegen den Schein-Server testen (auf dem Entwicklungsrechner)
set -e
cd "$(dirname "$0")/.."
mkdir -p build
gcc -O1 -Isrc -Ithird_party/cjson tests/mr_test.c src/moonraker.c src/net.c src/http.c third_party/cjson/cJSON.c -lpthread -o build/mr_test
python3 tests/fake_moonraker.py & FM=$!
sleep 1
./build/mr_test || true
kill $FM
