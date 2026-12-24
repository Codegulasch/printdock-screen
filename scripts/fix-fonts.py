# Passt die Ausgabe von lv_font_conv 1.5.2 an LVGL 9 an (LV_VERSION_CHECK gibt es dort nicht mehr)
import re, sys
for p in sys.argv[1:]:
    s = open(p).read()
    s = re.sub(r'#if LV_VERSION_CHECK\(8, 0, 0\)\n/\*Store all the custom data of the font\*/\nstatic  lv_font_fmt_txt_glyph_cache_t cache;\n(static const lv_font_fmt_txt_dsc_t font_dsc = \{)\n#else\n.*?\n#endif', r'\1', s)
    s = re.sub(r'#if LV_VERSION_CHECK\(8, 0, 0\)\n    \.cache = &cache\n#endif\n', '', s)
    s = re.sub(r'#if LV_VERSION_CHECK\(8, 0, 0\)\n(const lv_font_t \w+ = \{)\n#else\n.*?\n#endif', r'\1', s)
    s = s.replace('#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8', '#if 1')
    assert 'LV_VERSION_CHECK' not in s, p
    open(p, 'w').write(s)
