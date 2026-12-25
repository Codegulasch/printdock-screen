// Zeichnet die Liniensymbole als Bilder mit Deckung (src/img/symbole.c). Voraussetzung: npm install --no-save @resvg/resvg-js
import { writeFileSync } from 'node:fs';
import { Resvg } from '@resvg/resvg-js';
const I = {
  home: 'M4 11L12 4l8 7v9h-5v-6H9v6H4z',
  spule: 'M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18zM12 9a3 3 0 1 0 0 6a3 3 0 0 0 0-6z',
  liste: 'M9 6h11M9 12h11M9 18h11M4 6h1M4 12h1M4 18h1',
  bewegen: 'M12 3v18M3 12h18M9 6l3-3l3 3M9 18l3 3l3-3M6 9l-3 3l3 3M18 9l3 3l-3 3',
  wartung: 'M14.5 6.5a4 4 0 0 1 5-3l-2.6 2.8l.8 2l2 .8L22 6.4a4 4 0 0 1-5.6 4.6L8 19.5a2.1 2.1 0 0 1-3-3L13.5 8z',
  regler: 'M4 7h9M17 7h3M4 17h3M11 17h9M15 5v4M9 15v4',
  hoch: 'M12 19V5M6 11l6-6l6 6', runter: 'M12 5v14M6 13l6 6l6-6', links: 'M19 12H5M11 6l-6 6l6 6', rechts: 'M5 12h14M13 6l6 6l-6 6',
};
let out = '// Erzeugt mit scripts/make-icons.mjs\n#include "lvgl.h"\n';
for (const [n, d] of Object.entries(I)) {
  const s = 26;
  const r = new Resvg(`<svg xmlns="http://www.w3.org/2000/svg" width="${s}" height="${s}" viewBox="0 0 24 24" fill="none" stroke="#000" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="${d}"/></svg>`).render();
  const a = [...r.pixels].filter((_, i) => i % 4 === 3);
  out += `static const uint8_t d_${n}[] = {${a.join(',')}};\nconst lv_image_dsc_t sym_${n} = { .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = ${s}, .h = ${s}, .stride = ${s} }, .data_size = sizeof d_${n}, .data = d_${n} };\n`;
}
writeFileSync(new URL('../src/img/symbole.c', import.meta.url), out);
