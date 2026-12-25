#!/bin/sh
# Erzeugt die eingebetteten Schriften neu (src/fonts/*.c) aus fonts-src/*.ttf
# Voraussetzung: npm install --no-save lv_font_conv@1.5.2 und LVGL in third_party/lvgl (make deps)
set -e
C=node_modules/.bin/lv_font_conv
R="0x20-0x7E,0xA0-0xFF,0x2013,0x2014,0x201C,0x201E,0x2026,0x2212,0x2022"
Z="0x20,0x25,0x2C-0x3A,0xB0"
gen() { $C --no-compress --no-prefilter --bpp 4 --size "$2" --font "fonts-src/Archivo-$1.ttf" -r "${4:-$R}" --format lvgl --lv-include lvgl.h -o "src/fonts/$3.c"; }
gen 450 12 kz_12
gen 450 13 kz_13
gen 650 13 kz_13b
gen 650 15 kz_15b
gen 650 18 kz_18b
gen 650 22 kz_22b
gen 650 30 kz_30b
gen 650 48 kz_48b "$Z"
gen 650 72 kz_72b "$Z"
FA=third_party/lvgl/scripts/built_in_font/FontAwesome5-Solid+Brands+Regular.woff
ICONS="0xf015,0xf192,0xf0ca,0xf0b2,0xf0ad,0xf013,0xf04c,0xf04b,0xf04d,0xf0eb,0xf00c,0xf02b,0xf1eb,0xf021,0xf071,0xf067,0xf030,0xf02f,0xf00d,0xf303,0xf1e6,0xf068,0xf1f8,0xf054,0xf15b,0xf1da,0xf1de,0xf058,0xf057,0xf28b,0xf053,0xf077,0xf078"
$C --no-compress --bpp 4 --size 22 --font "$FA" -r "$ICONS" --format lvgl --lv-include lvgl.h -o src/fonts/kz_icons_22.c
$C --no-compress --bpp 4 --size 14 --font "$FA" -r "$ICONS" --format lvgl --lv-include lvgl.h -o src/fonts/kz_icons_14.c
python3 scripts/fix-fonts.py src/fonts/*.c
