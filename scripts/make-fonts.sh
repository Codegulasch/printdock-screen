#!/bin/sh
# Erzeugt die eingebetteten Schriften neu (src/fonts/*.c) aus fonts-src/*.ttf
# Voraussetzung: npm install lv_font_conv@1.5.2 und LVGL in third_party/lvgl (make deps)
set -e
C=node_modules/.bin/lv_font_conv
R="0x20-0x7E,0xA0-0xFF,0x2013,0x2014,0x201C,0x201E,0x2026,0x2212,0x2022"
gen() { $C --no-compress --no-prefilter --bpp 4 --size "$2" --font "$1" -r "$R" --format lvgl --lv-include lvgl.h -o "src/fonts/$3.c"; }
gen fonts-src/Archivo-850-112.ttf 16 kz_disp_16
gen fonts-src/Archivo-850-112.ttf 20 kz_disp_20
gen fonts-src/Archivo-850-112.ttf 30 kz_disp_30
# große Ziffern für den Bildschirmschoner
$C --no-compress --no-prefilter --bpp 4 --size 72 --font fonts-src/Archivo-850-112.ttf -r "0x20,0x25,0x2D,0x30-0x3A" --format lvgl --lv-include lvgl.h -o src/fonts/kz_disp_72.c
gen fonts-src/IBMPlexSans-400.ttf 12 kz_text_12
gen fonts-src/IBMPlexSans-600.ttf 12 kz_text_12b
gen fonts-src/IBMPlexSans-600.ttf 14 kz_text_14b
gen fonts-src/JetBrainsMono-500.ttf 10 kz_mono_10
FA=third_party/lvgl/scripts/built_in_font/FontAwesome5-Solid+Brands+Regular.woff
ICONS="0xf015,0xf192,0xf0ca,0xf0b2,0xf0ad,0xf013,0xf04c,0xf04b,0xf04d,0xf0eb,0xf00c,0xf02b,0xf1eb,0xf021,0xf071,0xf067,0xf030,0xf02f,0xf00d,0xf303,0xf1e6,0xf068,0xf1f8,0xf054,0xf15b,0xf1da,0xf1de,0xf058,0xf057,0xf28b"
$C --no-compress --bpp 4 --size 22 --font "$FA" -r "$ICONS" --format lvgl --lv-include lvgl.h -o src/fonts/kz_icons_22.c
$C --no-compress --bpp 4 --size 14 --font "$FA" -r "$ICONS" --format lvgl --lv-include lvgl.h -o src/fonts/kz_icons_14.c
python3 scripts/fix-fonts.py src/fonts/*.c
