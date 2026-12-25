# PrintDock Screen
#   make u1     – Programm für den Snapmaker U1 (aarch64, statisch gegen musl, Zig als Compiler)
#   make sim    – Simulator für den eigenen Rechner (erzeugt Bildschirmfotos aller Seiten)
#   make shots  – Simulator laufen lassen und PNGs nach docs/bilder schreiben
#   make dist   – Paket für den Drucker: build/printdock-screen-u1.tar.gz und build/install.sh
#   make deps   – LVGL und cJSON nach third_party/ holen (passiert bei Bedarf automatisch)

LVGL_TAG := v9.2.2
CJSON_TAG := v1.7.18
$(shell test -d third_party/lvgl || git clone -q --depth 1 --branch $(LVGL_TAG) https://github.com/lvgl/lvgl.git third_party/lvgl >&2)
$(shell test -d third_party/cjson || git clone -q --depth 1 --branch $(CJSON_TAG) https://github.com/DaveGamble/cJSON.git third_party/cjson >&2)

VERSION := $(shell sed -n 's/.*PDS_VERSION "\(.*\)"/\1/p' src/state.h)
ZIG ?= python3 -m ziglang

LVGL_SRC := $(shell find third_party/lvgl/src -name '*.c')
APP_SRC := $(wildcard src/*.c src/fonts/*.c src/img/*.c) third_party/cjson/cJSON.c
SRC := $(APP_SRC) $(LVGL_SRC)

CFLAGS := -O2 -std=gnu11 -Isrc -Ithird_party/lvgl -Ithird_party/cjson \
          -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -Wall -Wno-unused-function
LDLIBS := -lpthread -lm
SIM_CFLAGS :=
ifeq ($(shell uname),Darwin)
SIM_CFLAGS := -Itests/mac -include tests/mac/mac.h
endif

U1_OBJ := $(SRC:%.c=build/u1/obj/%.o)
SIM_OBJ := $(SRC:%.c=build/sim/obj/%.o)

.PHONY: u1 sim shots dist deps clean
deps:
	@echo "LVGL $(LVGL_TAG), cJSON $(CJSON_TAG) in third_party/"
u1: build/u1/printdock-screen
sim: build/sim/printdock-screen

# Eigene Dateien neu übersetzen, wenn sich eine Kopfdatei ändert (Version, Einstellungen)
$(filter build/u1/obj/src/%,$(U1_OBJ)) $(filter build/sim/obj/src/%,$(SIM_OBJ)): $(wildcard src/*.h src/*.inc)

build/u1/obj/%.o: %.c src/lv_conf.h
	@mkdir -p $(dir $@)
	@$(ZIG) cc -target aarch64-linux-musl $(CFLAGS) -c $< -o $@

build/u1/printdock-screen: $(U1_OBJ)
	$(ZIG) cc -target aarch64-linux-musl -static -s -o $@ $^ $(LDLIBS)

build/sim/obj/%.o: %.c src/lv_conf.h
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) $(SIM_CFLAGS) -c $< -o $@

build/sim/printdock-screen: $(SIM_OBJ)
	$(CC) -o $@ $^ $(LDLIBS)

shots: build/sim/printdock-screen
	@rm -rf build/shots docs/bilder && mkdir -p build/shots docs/bilder
	@mkdir -p build/gcodes && python3 tests/make_teil.py build/gcodes/Halterung_Werkbank_v3.gcode 230
	PDS_GCODES=build/gcodes ./build/sim/printdock-screen --config /dev/null --sim build/shots
	python3 scripts/ppm2png.py build/shots docs/bilder

dist: build/u1/printdock-screen
	@rm -rf build/pkg && mkdir -p build/pkg/printdock-screen
	cp build/u1/printdock-screen install/40-printdock-screen.sh install/printdock-screen.sh install/uninstall.sh build/pkg/printdock-screen/
	cp install/40-printdock-klipper.sh build/pkg/printdock-screen/
	cp -r install/klipper-fix build/pkg/printdock-screen/
	cp install/install.sh build/install.sh
	cp install/install.sh build/pkg/printdock-screen/
	cp README.md LICENSE build/pkg/printdock-screen/
	echo "$(VERSION)" > build/pkg/printdock-screen/VERSION
	COPYFILE_DISABLE=1 tar -C build/pkg -czf build/printdock-screen-u1.tar.gz printdock-screen
	@echo "→ build/printdock-screen-u1.tar.gz ($(VERSION))"

clean:
	rm -rf build
