// Teil von ui.c: Endless Print – Platte abkühlen lassen, Teile mit dem Kopf nach vorne vom Bett schieben, prüfen, nächster Druck
//
// Grundregeln:
// - Im Zweifel ist die Platte NICHT frei. Ohne Bild, ohne KI oder nach einem Fehler startet nichts von selbst.
// - Solange Teile liegen, wird die Höhe nicht angetastet (el_anfang). Danach nur an einem Punkt, der frei war (G28 I J): ohne Angabe tastet G28 in der Bettmitte an.
// - Nach jeder Bahn wird X/Y vorne neu eingemessen: hat der Kopf beim Schieben Schritte verloren, führe er sonst hinten in die Ablagen.
// - Kein Zustand überlebt einen Neustart: danach passiert nichts von selbst.

// Maße: Die Düse steht 5 mm tiefer als das Gehäuse, der leere Schlitten hängt bei Z 0 ebenfalls 5 mm über der Platte (gemessen). Geschoben wird mit dem leeren Schlitten, der Umriss ist großzügig angenommen.
#define EL_VORNE 67.f     // gemessen (Stefan, 26.12.2026): Schlitten bei Y 38,9, seine Vorderkante 27,5 mm vor der Plattenkante (Y 0) = 66 mm vor dem Koordinatenpunkt; passt zu den Läufen mit 45 und 60 mm
#define EL_LUFT 20.f      // so viel Luft bleibt vor dem Schieben zwischen Schlittenkante und Teil
#define EL_ENDE_Y 2.f     // weiter vorne verlangt die Firmware wegen des Versatzes („Move out of range“ bei Y −0,06)
#define EL_UMRISS (EL_VORNE + EL_LUFT) // so weit um den Koordinatenpunkt herum muss beim Absenken alles frei sein
#define EL_DUESE 1.5f     // Z beim Schieben. Der leere Schlitten hängt bei Z 0 gemessen 5 mm über der Platte, hier also 6,5 mm
#define EL_FLACH 10.f     // niedrigere Teile trifft das Gehäuse nicht sicher
#define EL_HOCH 120.f     // höhere Teile kippen eher, als dass sie rutschen
#define EL_HUB 15.f       // so weit über dem höchsten Teil fährt der Kopf zurück
#define EL_SPUR 45.f      // Abstand der Bahnen
#define EL_SCHRITT 40.f   // Teilstück einer Bahn: so lange dauert es höchstens, bis „Stopp“ wirkt (1 s)
#define EL_STROM 0.80f    // A beim Schieben, normal 1,2: der Motor gibt nach, bevor etwas bricht
#define EL_FOTO_Z 50.f    // Fotohöhe (am U1 verglichen: hier liegt die Platte am größten im Bild)
#define EL_END_Z 200.f    // so hoch stellt PRINT_END das Bett
#define EL_GRIFF 10.f     // Unterkante des Schlittens so weit unter der Oberkante: die Platte liegt tief, das Teil kommt aus der Tür
#define EL_WARTEN 30      // s bis zum nächsten Start
#define EL_MAX 20
#define EL_BAHNEN 24

// ---- Lage der Teile aus dem Höhenraster der Datei
typedef struct {
  char grund[160];        // leer = lässt sich abräumen
  float hoehe, y1;        // höchster Punkt, hinterste Kante
  float flach, y0;        // niedrigstes Teil, vorderste Kante
  float tx, ty;           // freier Punkt zum Antasten
  int n;
  float bahn[EL_BAHNEN];  // X je Bahn, Teile zuerst
} el_lage_t;

static bool el_frei_um(const uint16_t *h, float x, float y) {
  for (int cy = 0; cy < SZ_RASTER; cy++)
    for (int cx = 0; cx < SZ_RASTER; cx++)
      if (h[cy * SZ_RASTER + cx] && fabsf((cx + .5f) * SZ_FELD - x) < EL_UMRISS + SZ_FELD && fabsf((cy + .5f) * SZ_FELD - y) < EL_UMRISS + SZ_FELD) return false;
  return true;
}
static void el_bahn_dazu(el_lage_t *o, float x, float abstand) {
  x = LV_CLAMP(10.f, x, ST_MAX - 10);
  for (int i = 0; i < o->n; i++)
    if (fabsf(o->bahn[i] - x) < abstand) return;
  if (o->n < EL_BAHNEN) o->bahn[o->n++] = x;
}
static void el_lage(const uint16_t *h, el_lage_t *o) {
  static uint8_t da[SZ_RASTER * SZ_RASTER];
  static int stapel[SZ_RASTER * SZ_RASTER];
  memset(o, 0, sizeof *o);
  memset(da, 0, sizeof da);
  float x0 = 1e9f, x1 = 0, flach = 1e9f, y0 = 1e9f;
  int teile = 0;
  for (int i = 0; i < SZ_RASTER * SZ_RASTER; i++) {
    if (!h[i] || da[i]) continue;
    int n = 0, ax = SZ_RASTER, bx = 0, by = 0;
    y0 = fminf(y0, (i / SZ_RASTER) * SZ_FELD); // die erste Zeile eines Teils ist seine vorderste
    float top = 0;
    stapel[n++] = i;
    da[i] = 1;
    while (n) {
      int k = stapel[--n], x = k % SZ_RASTER, y = k / SZ_RASTER;
      top = fmaxf(top, h[k] / 10.f);
      ax = LV_MIN(ax, x), bx = LV_MAX(bx, x), by = LV_MAX(by, y);
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          int u = x + dx, v = y + dy, m = v * SZ_RASTER + u;
          if (u < 0 || v < 0 || u >= SZ_RASTER || v >= SZ_RASTER || da[m] || !h[m]) continue;
          da[m] = 1;
          stapel[n++] = m;
        }
    }
    teile++;
    flach = fminf(flach, top);
    o->hoehe = fmaxf(o->hoehe, top);
    o->y1 = fmaxf(o->y1, (by + 1) * SZ_FELD);
    x0 = fminf(x0, ax * SZ_FELD), x1 = fmaxf(x1, (bx + 1) * SZ_FELD);
    el_bahn_dazu(o, (ax + bx + 1) / 2.f * SZ_FELD, 20); // mittig schieben, sonst dreht sich das Teil weg
  }
  if (!teile) {
    snprintf(o->grund, sizeof o->grund, "Die Datei verrät nicht, wo die Teile liegen.");
    return;
  }
  for (float x = x0; x < x1 + EL_SPUR; x += EL_SPUR) el_bahn_dazu(o, x, 15); // danach die ganze Breite
  o->flach = flach, o->y0 = y0;
  char z[16];
  if (flach < 1.5f) snprintf(o->grund, sizeof o->grund, "Um das Teil liegt ein loser Rand (Skirt). Den erwischt der Kopf nicht, im Slicer abschalten.");
  else if (flach < EL_FLACH) {
    snprintf(z, sizeof z, "%.1f", flach);
    komma(z);
    snprintf(o->grund, sizeof o->grund, "Ein Teil ist nur %s mm hoch. Zum Abräumen braucht es mindestens %.0f mm.", z, EL_FLACH);
  } else if (o->hoehe > EL_HOCH) snprintf(o->grund, sizeof o->grund, "Ein Teil ist %.0f mm hoch. Über %.0f mm kippt es eher, als dass es rutscht.", o->hoehe, EL_HOCH);
  else if (o->y1 + EL_UMRISS > ST_MAX) snprintf(o->grund, sizeof o->grund, "Hinten fehlt Platz: Der Kopf muss hinter die Teile passen. Im Slicer %.0f mm weiter nach vorne schieben.", ceilf(o->y1 + EL_UMRISS - ST_MAX));
  else if (o->hoehe > EL_FOTO_Z - EL_HUB && y0 < 5 + EL_UMRISS) snprintf(o->grund, sizeof o->grund, "Vorne fehlt Platz: Für das Foto steht der Kopf dort, und das Teil ist höher als %.0f mm. Im Slicer %.0f mm weiter nach hinten schieben.", EL_FOTO_Z - EL_HUB, ceilf(5 + EL_UMRISS - y0));
  if (o->grund[0]) return;
  for (float y = 20; y <= 250; y += 23)
    for (float x = 15; x <= 255; x += 24)
      if (el_frei_um(h, x, y)) {
        o->tx = x, o->ty = y;
        return;
      }
  snprintf(o->grund, sizeof o->grund, "Die Platte ist zu voll: Zum Antasten der Höhe braucht der Kopf eine freie Stelle.");
}

// ---- Fotovergleich: Helligkeit und Unruhe je Kästchen, Belichtung herausgerechnet
#define EL_KX 56
#define EL_KY 32
#define EL_PX 8
typedef struct { int w, h; float m[EL_KY][EL_KX], s[EL_KY][EL_KX], rg[EL_KY][EL_KX], bg[EL_KY][EL_KX], hell; } el_foto_t;
// Nur die Platte zählt, nicht das Gehäuse dahinter. Umriss im Kamerabild des U1 bei Bett Z 50 (EL_FOTO_Z), in Anteilen von Breite und Höhe.
static const float EL_PLATTE_UM[][2] = { { .104f, .616f }, { .469f, .546f }, { .563f, .537f }, { .948f, .639f }, { .805f, 1.f }, { .240f, 1.f } };
#define EL_ECKEN (int)(sizeof EL_PLATTE_UM / sizeof EL_PLATTE_UM[0])
static bool el_auf_platte(float x, float y) {
  bool in = false;
  for (int i = 0, k = EL_ECKEN - 1; i < EL_ECKEN; k = i++) {
    const float *a = EL_PLATTE_UM[i], *b = EL_PLATTE_UM[k];
    if ((a[1] > y) != (b[1] > y) && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) in = !in;
  }
  return in;
}
static bool el_foto_lesen(const camimg_t *c, el_foto_t *f) {
  memset(f, 0, sizeof *f);
  if (!c->ok) return false;
  int W = c->dsc.header.w, H = c->dsc.header.h, st = c->dsc.header.stride ? c->dsc.header.stride : W * 4;
  f->w = LV_MIN(W / EL_PX, EL_KX), f->h = LV_MIN(H / EL_PX, EL_KY);
  if (f->w < 10 || f->h < 10) return false;
  for (int y = 0; y < f->h; y++)
    for (int x = 0; x < f->w; x++) {
      float a = 0, q = 0, rg = 0, bg = 0;
      for (int j = 0; j < EL_PX; j++) {
        const uint8_t *p = c->dsc.data + (y * EL_PX + j) * st + x * EL_PX * 4;
        for (int i = 0; i < EL_PX; i++, p += 4) {
          float v = p[0] * .11f + p[1] * .59f + p[2] * .30f;
          a += v, q += v * v;
          rg += p[2] - p[1], bg += p[0] - p[1]; // Farbe: ein rotes Teil kann so hell sein wie die Platte
        }
      }
      a /= EL_PX * EL_PX, q = q / (EL_PX * EL_PX) - a * a;
      f->rg[y][x] = rg / (EL_PX * EL_PX), f->bg[y][x] = bg / (EL_PX * EL_PX);
      f->m[y][x] = a, f->s[y][x] = q > 0 ? sqrtf(q) : 0;
      f->hell += a / (f->w * f->h);
    }
  return true;
}
static int el_fcmp(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
// Größte zusammenhängende Abweichung in Kästchen (0 = gleich), -1 = nicht vergleichbar. wo: x0, y0, x1, y1 in Kästchen.
static int el_vergleich(const el_foto_t *ref, int nref, const el_foto_t *f, int *wo) {
  static uint8_t anders[EL_KY][EL_KX];
  static float v[EL_KY * EL_KX];
  static int stapel[EL_KY * EL_KX];
  if (nref < 1 || f->w < 10) return -1;
  memset(anders, 0, sizeof anders);
  int flaeche = 0;
  for (int y = 0; y < f->h; y++)
    for (int x = 0; x < f->w; x++)
      if (el_auf_platte((x + .5f) / f->w, (y + .5f) / f->h)) anders[y][x] = 1, flaeche++;
  for (int r = 0; r < nref; r++) { // ein Kästchen ist in Ordnung, wenn es zu einem der freigegebenen Bilder passt
    if (ref[r].w != f->w || ref[r].h != f->h) return -1;
    int n = 0;
    for (int y = 0; y < f->h; y++)
      for (int x = 0; x < f->w; x++)
        if (el_auf_platte((x + .5f) / f->w, (y + .5f) / f->h) && ref[r].m[y][x] > 8) v[n++] = f->m[y][x] / ref[r].m[y][x];
    if (n < flaeche / 4) return -1; // viel zu dunkel
    qsort(v, n, sizeof *v, el_fcmp);
    float g = v[n / 2];
    if (g < .4f || g > 2.5f) return -1; // Licht ganz anders als beim leeren Bild
    for (int y = 0; y < f->h; y++)
      for (int x = 0; x < f->w; x++)
        if (fabsf(f->m[y][x] - g * ref[r].m[y][x]) < 20 && fabsf(f->s[y][x] - g * ref[r].s[y][x]) < 13 &&
            fabsf(f->rg[y][x] - g * ref[r].rg[y][x]) < 18 && fabsf(f->bg[y][x] - g * ref[r].bg[y][x]) < 18) anders[y][x] = 0;
  }
  int best = 0;
  for (int i = 0; i < f->h * f->w; i++) {
    int x = i % f->w, y = i / f->w;
    if (!anders[y][x]) continue;
    int n = 0, zahl = 0, a = x, b = y, c = x, d = y;
    stapel[n++] = y * EL_KX + x;
    anders[y][x] = 0;
    while (n) {
      int k = stapel[--n], u = k % EL_KX, w = k / EL_KX;
      zahl++;
      a = LV_MIN(a, u), c = LV_MAX(c, u), b = LV_MIN(b, w), d = LV_MAX(d, w);
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          int p = u + dx, q = w + dy;
          if (p < 0 || q < 0 || p >= f->w || q >= f->h || !anders[q][p]) continue;
          anders[q][p] = 0;
          stapel[n++] = q * EL_KX + p;
        }
    }
    if (zahl > best) {
      best = zahl;
      if (wo) wo[0] = a, wo[1] = b, wo[2] = c + 1, wo[3] = d + 1;
    }
  }
  return best;
}
#define EL_ANDERS 3 // ab so vielen Kästchen am Stück liegt etwas da (etwa 1 cm)

// ---- Ablauf
typedef enum { EL_AUS, EL_FAHRT, EL_REF, EL_START, EL_DRUCK, EL_VORHER, EL_KUEHL, EL_HOME, EL_HOLEN, EL_BAHN, EL_FRAGE, EL_POSE, EL_FOTO, EL_KI, EL_PLATTE, EL_FREI, EL_HALT, EL_LERNEN, EL_ENDE } el_ph_t;
typedef struct { char id[48], name[96]; float est; } el_job_t;
static struct {
  el_ph_t ph, gezeigt;
  uint32_t seit, vor;     // Beginn der Phase; vor: Vorlauf für den Test
  // Auswahl
  int reiter;             // 0 PrintDock, 1 Datei
  el_job_t job[EL_MAX];
  int njob, idx;          // idx: nächster Druck
  bool letztes;           // auch das letzte Teil abräumen
  char path[200], name[96];
  jobinfo_t ji;
  int map[JI_MAX], mal;
  bool opt[3], datei;     // datei: es gibt eine übernommene Datei
  // laufender Druck
  el_lage_t lage;
  bool lage_da, sieht, geschoben, pose, nochmal, stopp, versteckt, zeigen; // zeigen: das Foto danach steht auf dem Display
  int runde, bahn, teil, kopf, tag;
  bool wartet;            // Befehl läuft
  bool leerlauf;          // die Leerlauf-Zeit des U1 ist verlängert und muss zurück
  char letzter[500];      // zuletzt gesendeter Befehl
  // Foto
  el_foto_t ref[4];
  int nref, foto_stufe, foto_fehler, wo[4], abw;
  bool will_foto;
  uint32_t foto_zeit, befehl_zeit;
  camimg_t *bild, *bild_alt; // das alte Bild lebt, bis seine Ansicht sicher weg ist
  char grund[220];
  // Bilanz
  int fertig, nachgeschoben, geraeumt, von;
  float zeit;
  // Ansicht
  lv_obj_t *gross, *klein, *bar, *stufe[4], *malerei, *anzahl;
  bild_t *b;
  int gemalt;
} EL;
static uint32_t el_ms(void) { return lv_tick_get() + EL.vor; }
static uint32_t el_dauer(void) { return el_ms() - EL.seit; }
static bool el_an(void) { return EL.ph != EL_AUS; }
static bool el_bewegt(void) { return EL.ph == EL_FAHRT || (EL.ph >= EL_HOME && EL.ph <= EL_PLATTE); }
static bool el_will_lage(void) { return (EL.ph == EL_DRUCK || EL.ph == EL_VORHER) && !EL.lage_da; }
static void el_ansicht(void);
static void el_open(lv_event_t *e);
static void el_los(void);

static void el_phase(el_ph_t p) {
  EL.ph = p;
  EL.seit = el_ms();
  EL.wartet = false;
  EL.will_foto = false;
  EL.zeigen = false;
  static const char *const n[] = { "aus", "Platte anfahren", "Foto leere Platte", "Start", "Druck", "Foto mit Teil", "abkühlen", "Kopf holen", "Kopf noch einmal holen", "schieben", "Frage: steht der Kopf richtig?", "Fotostellung", "Foto danach", "KI", "Druckplatte", "frei", "angehalten", "Aussehen merken", "fertig" };
  if (p != EL_AUS) pds_log("endless: Phase %s", n[p]);
}
static void el_befehl(const char *fmt, ...) {
  va_list a;
  va_start(a, fmt);
  vsnprintf(EL.letzter, sizeof EL.letzter, fmt, a);
  va_end(a);
  EL.tag = EL.tag < TAG_EL || EL.tag >= TAG_EL + 49 ? TAG_EL : EL.tag + 1; // so zählt eine späte Antwort von vorher nicht mit
  char p[sizeof EL.letzter];
  snprintf(p, sizeof p, "%s", EL.letzter);
  for (char *c = p; *c; c++) if (*c == '\n') *c = '|';
  pds_log("endless: sendet %s", p);
  EL.wartet = true;
  EL.befehl_zeit = el_ms();
  mr_gcode_tag(EL.tag, "%s", EL.letzter);
}
static void el_strom(char *t, size_t n, float a) {
  snprintf(t, n, "SET_TMC_CURRENT STEPPER=stepper_x CURRENT=%.2f\nSET_TMC_CURRENT STEPPER=stepper_y CURRENT=%.2f", a, a);
}
static void el_foto_holen(void) {
  EL.will_foto = true;
  EL.foto_stufe = EL.foto_fehler = 0;
  EL.foto_zeit = el_ms();
  data_want_camera(EL_KX * EL_PX, EL_KY * EL_PX);
}
static void el_beenden(void) {
  if (EL.geschoben) { // Strom zurück, egal wo der Ablauf stand
    char s[160];
    el_strom(s, sizeof s, 1.2f);
    mr_gcode("%s", s);
    EL.geschoben = false;
  }
  if (EL.ph == EL_KUEHL || EL.ph == EL_VORHER) mr_gcode("M107\nM106 P2 S0");
  if (EL.leerlauf) mr_gcode("SET_IDLE_TIMEOUT TIMEOUT=300");
  EL.leerlauf = false;
  el_phase(EL_AUS);
  EL.gezeigt = EL_AUS;
  if (OV.root && OV.kind == 24) ov_close(NULL);
}
static void el_abbruch(const char *grund) {
  if (!el_an()) return;
  char t[300];
  snprintf(t, sizeof t, "%s Es startet nichts mehr von selbst.", grund);
  pds_log("endless: beendet: %s", grund);
  el_beenden();
  alarm_show(false, "Endless Print beendet", t);
  notice("Endless Print beendet", t);
}
static void el_halt(bool nochmal, const char *fmt, ...) { // wartet auf den Menschen
  va_list a;
  va_start(a, fmt);
  vsnprintf(EL.grund, sizeof EL.grund, fmt, a);
  va_end(a);
  if (EL.geschoben) {
    char s[160];
    el_strom(s, sizeof s, 1.2f);
    mr_gcode("%s", s);
    EL.geschoben = false;
  }
  EL.nochmal = nochmal;
  el_phase(EL_HALT);
  pds_log("endless: angehalten: %s", EL.grund);
  alarm_show(false, "Platte prüfen", EL.grund);
}

// Bahn: über den Teilen nach hinten, absetzen, in Stücken nach vorne, anheben, vorne neu einmessen
static float el_y0(void) { return EL.lage.y1 + EL_UMRISS; }
static float el_hoch(void) { return fmaxf(EL.lage.hoehe + EL_HUB, ST_HUB); }
static float el_tief(void) { return fmaxf(EL_DUESE, EL.lage.flach - 5 - EL_GRIFF); } // das niedrigste Teil bestimmt die Höhe
static int el_stuecke(void) { return (int)ceilf(el_y0() / EL_SCHRITT); }
static int el_heben(void) { return el_stuecke() + 2; } // Teil 0 anfahren, 1 absetzen, dann die Stücke, zuletzt anheben
static void el_schieben(void) {
  char s[160];
  if (EL.teil == 0) el_befehl("SET_KINEMATIC_POSITION\nG90\nG1 Z%.1f F900\nG1 X%.1f Y%.1f F6000\nM400", el_hoch(), EL.lage.bahn[EL.bahn], el_y0()); // erst das Bett, dann fahren: auf Fotohöhe ragen Teile in den Fahrweg
  else if (EL.teil == 1) {
    el_strom(s, sizeof s, EL_STROM);
    EL.geschoben = true;
    el_befehl("SET_KINEMATIC_POSITION\nG90\nG1 Z%.1f F600\nM400\n%s", el_tief(), s);
  } else if (EL.teil < el_heben()) {
    float y = el_y0() - (EL.teil - 1) * EL_SCHRITT;
    el_befehl("SET_KINEMATIC_POSITION\nG90\nG1 Y%.1f F2400\nM400", y < EL_ENDE_Y ? EL_ENDE_Y : y);
  } else {
    el_strom(s, sizeof s, 1.2f);
    el_befehl("SET_KINEMATIC_POSITION\nG90\nG1 Z%.1f F900\nM400\n%s\nM400", el_hoch(), s); // kein G28 X Y: das vergisst in der Firmware auch die Höhe
  }
}
// Solange Teile auf der Platte liegen, wird die Höhe nie angetastet: PRINT_END stellt das Bett auf Z 200 und schaltet nur die Motoren ab.
// SET_KINEMATIC_POSITION ohne Werte erklärt die letzte bekannte Position wieder für gültig. Am U1 galten die Achsen schon beim nächsten Befehl wieder als nicht referenziert, darum steht er vor jeder Fahrt. Sackt das Bett etwas ab, wird der Abstand nur größer.
static bool el_bett_bei(float soll, const char *sonst) { // Köpfe geparkt und Bett dort, wo es sein muss?
  state_lock();
  bool da = g_state.has_pos && fabsf(g_state.pos[2] - soll) < 4;
  float z = g_state.pos[2];
  int t = g_state.active_tool;
  bool geparkt = true;
  for (int i = 0; i < PDS_TOOLS; i++) geparkt &= g_state.halter[i] == 1;
  state_unlock();
  if (!geparkt) {
    el_halt(false, "Ein Kopf hängt nicht in seiner Ablage. Bitte Köpfe prüfen und von Hand abräumen.");
    return false;
  }
  if (!da) {
    el_halt(false, "%s (Z %.0f statt %.0f). Bitte von Hand abräumen.", sonst, z, soll);
    return false;
  }
  EL.kopf = t < 0 ? 0 : t;
  return true;
}
// Nach dem Druck steht das Bett unten: für das Foto mit Teil hoch auf die Fotohöhe, ohne zu referenzieren
static void el_foto_hoehe(void) {
  if (!el_bett_bei(EL_END_Z, "Das Bett steht nicht da, wo es nach dem Druck sein sollte")) return;
  EL.leerlauf = true;
  ui_wake();
  el_befehl("SET_IDLE_TIMEOUT TIMEOUT=3600\nSET_KINEMATIC_POSITION\nG90\nG1 Z%.0f F900\nM400", EL_FOTO_Z);
}
static void el_anfang(void) {
  if (!el_bett_bei(EL_FOTO_Z, "Das Bett steht nicht mehr auf der Fotohöhe")) return;
  EL.pose = false;
  el_phase(EL_HOME);
  EL.teil = 0;
  pds_log("endless: Teile bis Y %.0f, %.0f mm hoch, %d Bahnen, erste bei X %.0f, absetzen bei Y %.0f (Schlittenkante bei Y %.0f, Luft %.0f mm)", EL.lage.y1, EL.lage.hoehe, EL.lage.n, EL.lage.bahn[0], el_y0(), el_y0() - EL_VORNE, EL_LUFT);
  // Kopf (X5 Y5) und Bett (Fotohöhe) stehen fest. Kein G28: der setzt in der Firmware die Höhe zurück.
  // Nach 5 Minuten Leerlauf schaltet der U1 die Motoren wieder ab, dann wären alle Achsen verloren: Zeit verlängern.
  EL.leerlauf = true;
  el_befehl("M107\nM106 P2 S0\nSET_IDLE_TIMEOUT TIMEOUT=3600\nSET_KINEMATIC_POSITION\nM400");
}
static void el_platte_ok(void) {
  EL.leerlauf = false; // der Befehl zur Plattenprüfung stellt die Zeit zurück
  EL.geraeumt++;
  S.weg = true;
  el_phase(EL.idx >= EL.njob ? EL_ENDE : EL_FREI);
}
static void el_start_kuehlen(void) {
  el_phase(EL_KUEHL);
  mr_gcode("M106 S255\nM106 P2 S255");
}

// Antwort auf einen Befehl
static void el_antwort(const state_t *st) {
  if (!EL.wartet || st->done_tag != EL.tag) return;
  EL.wartet = false;
  const char *m = st->done_msg[0] ? st->done_msg : "keine Angabe";
  pds_log("endless: Antwort %s, referenziert %d, Position %.1f %.1f %.1f, Meldung: %.100s", st->done_ok ? "ok" : "FEHLER", st->homed_xyz, st->pos[0], st->pos[1], st->pos[2], m);
  if (!st->done_ok) {
    if (EL.ph == EL_KI && strstr(m, "dirty")) el_halt(false, "Die KI des U1 sieht noch etwas auf der Platte.");
    else if (EL.ph == EL_PLATTE) el_halt(false, "Die Druckplatte liegt nicht richtig. Meldung: %s", m);
    else if (EL.ph == EL_FAHRT) {
      char t[260];
      snprintf(t, sizeof t, "Der Drucker konnte die Platte nicht anfahren (%s).", m);
      el_abbruch(t);
    } else el_halt(false, "Beim Abräumen gab es einen Fehler. Meldung: %s", m);
    return;
  }
  switch (EL.ph) {
    case EL_FAHRT: el_phase(EL_REF); break;
    case EL_VORHER: EL.pose = true; break; // Bett ist oben, jetzt das Foto
    case EL_HOME: el_phase(EL_BAHN); EL.bahn = EL.teil = 0; el_schieben(); break;
    case EL_HOLEN: el_phase(EL_BAHN); EL.bahn = EL.teil = 0; el_schieben(); break;
    case EL_BAHN:
      if (EL.stopp && EL.teil < el_heben()) EL.teil = el_heben() - 1; // nur noch anheben
      else if (EL.stopp) {
        EL.geschoben = false;
        el_beenden();
        notice("Endless Print beendet", "Der Kopf ist angehoben. Sieh nach der Platte, bevor du wieder druckst.");
        return;
      }
      if (EL.teil == 0 && !g_cfg.endless_geprueft) { // beim allerersten Mal schaut ein Mensch, ob der Kopf richtig steht
        el_phase(EL_FRAGE);
        break;
      }
      if (EL.teil++ >= el_heben()) {
        EL.geschoben = false;
        EL.teil = 0;
        if (++EL.bahn >= EL.lage.n) {
          el_phase(EL_POSE);
          el_befehl("SET_KINEMATIC_POSITION\nG90\nG1 X5 Y5 F6000\nG1 Z%.0f F1200\nM400", EL_FOTO_Z); // wie beim Foto der leeren Platte: erst zurück, dann das Bett
          break;
        }
      }
      el_schieben();
      break;
    case EL_POSE: EL.pose = true; el_phase(EL_FOTO); break;
    case EL_KI: el_phase(EL_PLATTE); el_befehl("G28 I%.0f J%.0f\nDETECT_BED_PLATE PRESENCE=1\nG90\nG1 Z50 F900\nPARK_EXTRUDER\nM400\nSET_IDLE_TIMEOUT TIMEOUT=300", EL.lage.tx, EL.lage.ty); break;
    case EL_PLATTE: el_platte_ok(); break;
    default: break;
  }
}

#define EL_ZEIGEN 6000 // ms bleibt das Foto danach stehen
static void el_urteil(const state_t *st);
// Bild ist da (oder endgültig nicht: f NULL)
static void el_foto_da(const state_t *st, const el_foto_t *f) {
  EL.will_foto = false;
  if (EL.ph == EL_REF) {
    if (!f) el_abbruch("Die Kamera liefert kein Bild.");
    else if (f->hell < 25) el_abbruch("Das Kamerabild ist zu dunkel zum Vergleichen. Licht im Drucker einschalten.");
    else {
      EL.ref[0] = *f;
      EL.nref = 1;
      EL.pose = false;
      el_los();
    }
    return;
  }
  if (EL.ph == EL_LERNEN) {
    if (f) EL.ref[EL.nref < 4 ? EL.nref++ : 3] = *f;
    el_platte_ok();
    return;
  }
  EL.abw = f ? el_vergleich(EL.ref, EL.nref, f, EL.wo) : -1;
  pds_log("endless: Foto weicht um %d Kästchen ab", EL.abw);
  if (EL.ph == EL_VORHER) { // das fertige Teil liegt sicher noch da: erkennt das Foto es auch?
    EL.sieht = EL.abw >= EL_ANDERS;
    if (EL.abw < 0) el_halt(false, "Das Kamerabild lässt sich nicht mit der leeren Platte vergleichen. Bitte von Hand abräumen.");
    else el_start_kuehlen();
    return;
  }
  if (EL.ph == EL_FOTO && EL.abw >= 0) { // erst ansehen lassen, dann weiter (el_schritt)
    EL.zeigen = true;
    EL.seit = el_ms();
    EL.gezeigt = EL_AUS;
    ui_wake();
    return;
  }
  el_urteil(st);
}
static void el_urteil(const state_t *st) {
  if (EL.abw < 0) el_halt(false, "Ohne brauchbares Kamerabild lässt sich nicht prüfen, ob die Platte frei ist.");
  else if (!EL.sieht) el_halt(false, "Die Kamera hat die Teile schon vor dem Abräumen nicht erkannt. Sieh selbst nach, ob alles weg ist.");
  else if (EL.abw >= EL_ANDERS) {
    if (EL.runde == 0) {
      EL.runde++;
      EL.nachgeschoben++;
      EL.pose = false;
      el_phase(EL_BAHN); // der Schlitten ist leer, es braucht nichts zu wechseln
      EL.bahn = EL.teil = 0;
      el_schieben();
    } else el_halt(true, "Auch nach dem zweiten Schieben liegt noch etwas auf der Platte.");
  } else if (!st->ai.present || !st->ai.main || !st->ai.on[1]) el_halt(false, "Die KI-Prüfung „Platte nicht leer“ ist aus. Ohne sie startet nichts von selbst.");
  else {
    EL.pose = false;
    el_phase(EL_KI);
    el_befehl("G28 I%.0f J%.0f\nDEFECT_DETECTION_DETECT_BED\nM400", EL.lage.tx, EL.lage.ty); // jetzt ist die Platte leer: richtig referenzieren (holt den Kopf selbst), dann die KI fragen
  }
}
// Aus cam_tick: true = Bild ist verbraucht
static bool el_kamera(camimg_t *c) {
  if (!EL.will_foto) return false;
  if (!c->ok) {
    data_free_camera(c);
    if (++EL.foto_fehler < 6) {
      EL.foto_zeit = el_ms(); // el_tick fragt gleich noch einmal
      EL.foto_stufe = LV_MIN(EL.foto_stufe, 0) - 1;
      return true;
    }
    c = NULL;
  } else if (EL.foto_stufe < 2) { // die ersten Bilder können noch von vorher stammen
    data_free_camera(c);
    EL.foto_stufe = LV_MAX(EL.foto_stufe, 0) + 1;
    data_want_camera(EL_KX * EL_PX, EL_KY * EL_PX);
    EL.foto_zeit = el_ms();
    return true;
  }
  static el_foto_t f;
  bool ok = c && el_foto_lesen(c, &f);
  if (c) {
    EL.gezeigt = EL_AUS; // Ansicht mit dem neuen Bild aufbauen
    data_free_camera(EL.bild_alt);
    EL.bild_alt = EL.bild;
    EL.bild = c;
  }
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  el_foto_da(&st, ok ? &f : NULL);
  return true;
}

// ---- Nächsten Druck starten
static void el_los(void) {
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  if (EL.idx >= EL.njob) {
    el_phase(EL_ENDE);
    return;
  }
  if (!printer_ready()) {
    el_abbruch("Der Drucker ist nicht bereit.");
    return;
  }
  if (st.nexc > 0) {
    el_halt(false, "Der U1 meldet ein Problem. Danach geht es mit „Platte ist frei“ weiter.");
    return;
  }
  if (data_kinpos() == 2) {
    el_abbruch("Der Drucker kennt den Befehl SET_KINEMATIC_POSITION nicht. PrintDock Screen neu installieren (legt die nötige Einstellung an) und den Drucker neu starten.");
    return;
  }
  memset(&EL.lage, 0, sizeof EL.lage);
  EL.lage_da = EL.sieht = EL.pose = EL.stopp = EL.versteckt = false;
  EL.runde = 0;
  if (EL.reiter == 0) {
    const pd_job_t *j = NULL;
    for (int i = 0; SP && SP->online && i < SP->njobs; i++)
      if (!strcmp(SP->jobs[i].id, EL.job[EL.idx].id) && !strcmp(SP->jobs[i].status, "queued")) j = &SP->jobs[i];
    if (!j) {
      char t[220];
      snprintf(t, sizeof t, "„%s“ wartet nicht mehr in PrintDock, oder PrintDock antwortet nicht.", EL.job[EL.idx].name);
      el_abbruch(t);
      return;
    }
    EL.idx++;
    el_phase(EL_START);
    data_pd_start(j->id, true); // bestätigt die freie Platte gleich mit
    ov_close(NULL);
    toast("Wird an PrintDock geschickt …");
    return;
  }
  for (int i = 0; i < EL.ji.n; i++)
    if (EL.ji.f[i].used && !st.slot[EL.map[i]].loaded) {
      el_halt(false, "Kopf %d ist leer. Filament einlegen, dann „Platte ist frei“.", EL.map[i] + 1);
      return;
    }
  static sz_info_t z;
  memset(&z, 0, sizeof z);
  befund_t b[6];
  int n = datei_check(&EL.ji, EL.map, &st, &z, b);
  for (int i = 0; i < n; i++)
    if (b[i].art == 2) {
      el_halt(false, "%s", b[i].text);
      return;
    }
  free(PR.ji);
  PR.ji = malloc(sizeof *PR.ji);
  if (!PR.ji) return;
  *PR.ji = EL.ji;
  snprintf(PR.path, sizeof PR.path, "%s", EL.path);
  snprintf(PR.name, sizeof PR.name, "%s", EL.name);
  memcpy(PR.map, EL.map, sizeof PR.map);
  memcpy(PR.opt, EL.opt, sizeof PR.opt);
  PR.pause = 0;
  PR.pause_z = 0;
  int vorher = druck_starts;
  EL.idx++;
  el_phase(EL_START); // vor dem Start: prep_start_do ruft über ui_show auch el_tick auf
  prep_start_do();
  if (druck_starts == vorher) el_abbruch("Der Druck ließ sich nicht starten.");
}

static void el_druck_fertig(const state_t *st) {
  EL.fertig++;
  EL.zeit += st->print_duration;
  bool weg = false;
  for (int i = 0; i < st->nobj && i < 24; i++) weg |= st->obj[i].excluded;
  if (EL.idx >= EL.njob && !EL.letztes) el_phase(EL_ENDE);
  else if (weg) el_halt(false, "Im Druck wurde ein Teil übersprungen, ein Rest davon kann flach auf der Platte liegen. Bitte von Hand abräumen.");
  else {
    el_phase(EL_VORHER);
    EL.pose = false; // das Bett muss erst auf die Fotohöhe
  }
}
static void el_schritt(const state_t *st);
static void el_tick(const state_t *st) {
  static bool drin; // Dialoge und Seitenwechsel aktualisieren die Oberfläche und kämen sonst hier wieder an
  if (drin || !el_an()) return;
  drin = true;
  el_schritt(st);
  drin = false;
}
static void el_schritt(const state_t *st) {
  if (EL.ph == EL_ENDE) {
    if (st->job == JOB_PRINTING) el_beenden();
    else el_ansicht();
    return;
  }
  if (st->klippy != KLIPPY_READY) { // auch „Moonraker weg“ während einer Fahrt endet hier oder an der Zeitgrenze unten
    if (st->mr_online) {
      EL.geschoben = false; // nach einem Neustart von Klipper gilt wieder der normale Strom
      el_abbruch("Der Drucker hat angehalten.");
    }
    return;
  }
  if (EL.ph != EL_START && EL.ph != EL_DRUCK && (st->job == JOB_PRINTING || st->job == JOB_PAUSED)) {
    el_abbruch("Es läuft ein anderer Druck.");
    return;
  }
  if (EL.wartet && el_ms() - EL.befehl_zeit > 10 * 60000u) {
    el_halt(false, "Der Drucker antwortet seit 10 Minuten nicht.");
    return;
  }
  if (EL.will_foto && EL.foto_stufe < 0 && el_ms() - EL.foto_zeit > 1000) EL.foto_stufe = 0, EL.foto_zeit = el_ms(), data_want_camera(EL_KX * EL_PX, EL_KY * EL_PX);
  if (EL.will_foto && el_ms() - EL.foto_zeit > 30000) {
    el_foto_da(st, NULL);
    return;
  }
  if (el_will_lage()) {
    static sz_info_t z;
    static uint16_t h[SZ_RASTER * SZ_RASTER];
    sz_info(&z);
    if (z.ok && sz_raster(h)) el_lage(h, &EL.lage), EL.lage_da = true;
    else if (z.fehler) snprintf(EL.lage.grund, sizeof EL.lage.grund, "Die Datei enthält keine Schichten, darum ist die Lage der Teile unbekannt."), EL.lage_da = true;
  }
  switch (EL.ph) {
    case EL_START:
      if (st->job == JOB_PRINTING) {
        el_phase(EL_DRUCK);
        char t[64];
        snprintf(t, sizeof t, "Endless Print: Druck %d von %d", EL.idx, EL.njob);
        toast(t);
      } else if (st->done_tag == TAG_PRINT && !st->done_ok && EL.reiter == 1 && st->done_seq == M.seen_seq && el_dauer() > 3000 && st->job != JOB_PRINTING) {
        el_abbruch("Der U1 hat den Start abgelehnt.");
      } else if (el_dauer() > 15 * 60000u) el_abbruch("Der nächste Druck ist nicht gestartet.");
      break;
    case EL_DRUCK:
      if (st->job == JOB_COMPLETE) el_druck_fertig(st);
      else if (st->job != JOB_PRINTING && st->job != JOB_PAUSED) el_abbruch("Der Druck ist nicht fertig geworden, die Platte bleibt, wie sie ist.");
      break;
    case EL_REF:
      if (!EL.will_foto && el_dauer() > 4000) el_foto_holen();
      break;
    case EL_VORHER:
      if (EL.lage_da && EL.lage.grund[0]) el_halt(false, "%s Bitte von Hand abräumen.", EL.lage.grund);
      else if (!EL.lage_da) {
        if (el_dauer() > 5 * 60000u) el_halt(false, "Die Lage der Teile ließ sich nicht aus der Datei lesen. Bitte von Hand abräumen.");
      } else if (!EL.pose) {
        if (!EL.wartet && el_dauer() > 15000) el_foto_hoehe();
      } else if (!EL.will_foto) {
        if (st->light != 1 && g_cfg.light_on[0]) mr_gcode("%s", g_cfg.light_on);
        el_foto_holen();
      }
      break;
    case EL_KUEHL: {
      bool kalt = true;
      for (int i = 0; i < PDS_TOOLS; i++) kalt &= !st->ext[i].present || st->ext[i].temp < 60;
      if (st->bed.temp > g_cfg.endless_temp || !kalt) break;
      ui_wake(); // jetzt bewegt sich etwas, „Stopp“ muss zu sehen sein
      el_anfang();
      break;
    }
    case EL_HOME: break; // die Antwort des Druckers geht weiter
    case EL_FOTO:
      if (EL.zeigen) {
        if (el_dauer() >= EL_ZEIGEN) el_urteil(st);
      } else if (!EL.will_foto && el_dauer() > 4000) el_foto_holen();
      break;
    case EL_LERNEN:
      if (!EL.will_foto) el_foto_holen();
      break;
    case EL_FREI:
      if (el_dauer() >= EL_WARTEN * 1000u && !dlg) {
        el_los();
        if (!el_an()) return;
      }
      break;
    default: break;
  }
  if (el_an()) el_ansicht();
}

// ---- Knöpfe
static void el_stopp_cb(lv_event_t *e) {
  (void)e;
  if (EL.ph == EL_BAHN && EL.wartet) {
    if (!EL.stopp) toast("Hält an und hebt den Kopf an …");
    EL.stopp = true;
    return;
  }
  bool kopf = el_bewegt();
  el_beenden();
  notice("Endless Print beendet", kopf ? "Der Drucker macht seinen angefangenen Schritt noch fertig. Sieh nach der Platte, bevor du wieder druckst." : "Es startet nichts mehr von selbst. Sieh nach der Platte, bevor du wieder druckst.");
}
static void el_jetzt_ja(void) {
  if (EL.ph == EL_KUEHL) el_anfang();
}
static void el_jetzt_cb(lv_event_t *e) {
  (void)e;
  bool kalt = true;
  state_lock();
  for (int i = 0; i < PDS_TOOLS; i++) kalt &= !g_state.ext[i].present || g_state.ext[i].temp < 60;
  state_unlock();
  if (!kalt) toast("Die Düsen sind noch zu heiß");
  else confirm("Jetzt schon abräumen?", "Auf der warmen Platte haften die Teile noch. Der Kopf könnte hängen bleiben.", "Abräumen", B_RED, el_jetzt_ja);
}
static void el_frei_cb(lv_event_t *e) {
  (void)e;
  if (EL.ph != EL_HALT) return;
  EL.geraeumt--; // von Hand
  if (EL.pose) el_phase(EL_LERNEN); // so darf die Platte ab jetzt aussehen
  else el_platte_ok();
}
static void el_nochmal_cb(lv_event_t *e) {
  (void)e;
  if (EL.ph != EL_HALT || !EL.nochmal) return;
  EL.nachgeschoben++;
  EL.pose = false;
  el_phase(EL_BAHN);
  EL.bahn = EL.teil = 0;
  el_schieben();
}
static void el_steht_cb(lv_event_t *e) {
  (void)e;
  if (EL.ph != EL_FRAGE) return;
  g_cfg.endless_geprueft = 1;
  config_save();
  el_phase(EL_BAHN);
  EL.teil = 1;
  el_schieben();
}
static void el_sofort_cb(lv_event_t *e) { (void)e; if (EL.ph == EL_FREI) el_los(); }
static void el_ende_cb(lv_event_t *e) { (void)e; el_beenden(); }
static void el_auch_cb(lv_event_t *e) {
  (void)e;
  if (EL.ph != EL_ENDE) return;
  EL.letztes = true;
  el_phase(EL_VORHER);
  EL.pose = true;
}
static void el_verstecken_cb(lv_event_t *e) { (void)e; EL.versteckt = true; ov_close(NULL); }

// ---- Ansichten
static lv_obj_t *el_text(lv_obj_t *p, const char *t, const lv_font_t *f, uint32_t c) {
  lv_obj_t *l = label(p, t, f, c);
  lv_obj_set_width(l, lv_pct(100));
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  return l;
}
static lv_obj_t *el_fuss(const char *t, btn_kind_t k, lv_event_cb_t cb, int breit) {
  lv_obj_t *b = button(OV.foot, t, k, cb, NULL);
  lv_obj_set_flex_grow(b, breit);
  return b;
}
// Bett schräg von oben; art 0 Teile liegen, 1 Kopf schiebt (p 0..1), 2 leer. Vorne ist links unten.
static void el_malen(int art, float p) {
  const float c = .8660254f, X = 103, Y = 34;
  bild_leeren(EL.b);
  ac_bett(EL.b, false, 0, 1);
  if (art < 2) {
    float v = 34 + (art ? p * 72 : 0);
    if (art) bild_quader(EL.b, X + (36 - v + 24) * c, Y + (36 + v - 24) / 2 - 40, 32, 20, 36, 0x8C948D);
    if (v < 88) bild_quader(EL.b, X + (40 - v) * c, Y + (40 + v) / 2 - 22, 24, 24, 22, C_AKZENT);
    else bild_quader(EL.b, X + (40 - 100) * c, Y + 70 + 8, 24, 24, 22, C_AKZENT);
  }
  lv_obj_invalidate(EL.malerei);
}
static void el_seiten(lv_obj_t *b, lv_obj_t **links, lv_obj_t **rechts) {
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *r = row(b, 14);
  *links = card(r);
  lv_obj_set_size(*links, 206, 162);
  *rechts = col(r, 6);
  lv_obj_set_flex_grow(*rechts, 1);
  lv_obj_set_height(*rechts, 162);
}
static void el_kamerabild(lv_obj_t *k, bool marke) {
  lv_obj_set_size(k, 268, 162);
  if (!EL.bild || !EL.bild->ok) {
    lv_obj_center(label(k, "Kein Bild", &kz_13, C_MATT));
    return;
  }
  int W = EL.bild->dsc.header.w, H = EL.bild->dsc.header.h, w = 268, h = H * 268 / W;
  if (h > 162) h = 162, w = W * 162 / H;
  lv_obj_t *im = lv_image_create(k);
  lv_image_set_src(im, &EL.bild->dsc);
  lv_image_set_pivot(im, 0, 0);
  lv_image_set_scale(im, 256 * w / W);
  lv_obj_set_pos(im, (268 - w) / 2, (162 - h) / 2);
  static lv_point_precise_t um[EL_ECKEN + 1]; // was verglichen wird, sieht man auf dem Bild
  for (int i = 0; i <= EL_ECKEN; i++) um[i].x = (268 - w) / 2 + EL_PLATTE_UM[i % EL_ECKEN][0] * (w - 1), um[i].y = (162 - h) / 2 + EL_PLATTE_UM[i % EL_ECKEN][1] * (h - 1);
  lv_obj_t *li = lv_line_create(k);
  lv_line_set_points(li, um, EL_ECKEN + 1);
  lv_obj_set_style_line_width(li, 1, 0);
  lv_obj_set_style_line_color(li, C(C_AKZENT), 0);
  if (!marke || EL.abw < EL_ANDERS) return;
  float f = EL_PX * (float)w / W;
  lv_obj_t *m = box(k);
  lv_obj_set_pos(m, (268 - w) / 2 + (int)(EL.wo[0] * f) - 4, (162 - h) / 2 + (int)(EL.wo[1] * f) - 4);
  lv_obj_set_size(m, (int)((EL.wo[2] - EL.wo[0]) * f) + 8, (int)((EL.wo[3] - EL.wo[1]) * f) + 8);
  lv_obj_set_style_border_width(m, 3, 0);
  lv_obj_set_style_border_color(m, C(0xF2B705), 0);
  lv_obj_set_style_radius(m, 6, 0);
}
static void el_werte(void) {
  char t[80];
  state_lock();
  float bett = g_state.bed.temp;
  state_unlock();
  if (EL.ph == EL_KUEHL) {
    snprintf(t, sizeof t, "%.0f°", bett);
    lv_label_set_text(EL.gross, t);
    lv_bar_set_value(EL.bar, LV_CLAMP(0, (int)(100 * (60 - bett) / (60 - g_cfg.endless_temp)), 100), LV_ANIM_OFF);
  } else if (EL.ph == EL_BAHN) {
    snprintf(t, sizeof t, "Bahn %d von %d", EL.bahn + 1, EL.lage.n);
    lv_label_set_text(EL.gross, t);
    int p = LV_CLAMP(0, 100 * (EL.teil - 1) / el_stuecke(), 100);
    if (p != EL.gemalt) el_malen(1, (EL.gemalt = p) / 100.f);
    lv_bar_set_value(EL.bar, 100 * (EL.bahn * (el_heben() + 1) + EL.teil) / (EL.lage.n * (el_heben() + 1)), LV_ANIM_OFF);
  } else if (EL.ph == EL_FREI) {
    int s = EL_WARTEN - (int)(el_dauer() / 1000);
    snprintf(t, sizeof t, "Startet in %d s", s < 0 ? 0 : s);
    lv_label_set_text(EL.klein, t);
  }
}
static void el_ansicht(void) {
  if (EL.ph == EL_START || (EL.ph == EL_DRUCK && EL.versteckt)) return;
  if (EL.ph == EL_DRUCK && !(OV.root && OV.kind == 24)) return; // nur auf Wunsch
  if (dlg && !(OV.root && OV.kind == 24)) return;
  if (EL.gezeigt == EL.ph && OV.root && OV.kind == 24) {
    el_werte();
    return;
  }
  char t[260], d[32];
  bool kuehlt = EL.ph == EL_KUEHL || EL.ph == EL_VORHER;
  snprintf(t, sizeof t, "%s", EL.ph == EL_FAHRT || EL.ph == EL_REF ? "Leere Platte fotografieren" : EL.ph == EL_DRUCK ? "Endless Print läuft" : kuehlt ? "Platte kühlt ab" : EL.ph == EL_FRAGE ? "Steht der Kopf richtig?" : EL.ph == EL_HOME || EL.ph == EL_HOLEN || EL.ph == EL_BAHN ? "Teile abräumen"
           : EL.ph == EL_FREI ? "Platte ist frei" : EL.ph == EL_HALT ? "Platte prüfen" : EL.ph == EL_ENDE ? "Endless Print fertig" : "Platte wird geprüft");
  lv_obj_t *b = ov_open(24, t, true), *l, *r;
  EL.gezeigt = EL.ph;
  EL.gross = EL.klein = EL.bar = EL.malerei = NULL;
  EL.gemalt = -1;
  el_seiten(b, &l, &r);
  if (EL.ph == EL_KUEHL || EL.ph == EL_VORHER || EL.ph == EL_HOME || EL.ph == EL_HOLEN || EL.ph == EL_BAHN || EL.ph == EL_FRAGE || EL.ph == EL_FAHRT || EL.ph == EL_DRUCK || EL.ph == EL_ENDE || EL.ph == EL_POSE || (EL.ph == EL_FOTO && !EL.zeigen)) {
    EL.malerei = bild_neu(l, 206, 162, &EL.b);
    el_malen(EL.ph == EL_FAHRT || (EL.ph == EL_ENDE && EL.letztes) ? 2 : EL.ph == EL_HOLEN || EL.ph == EL_BAHN || EL.ph == EL_FRAGE ? 1 : 0, 0);
  } else el_kamerabild(l, (EL.ph == EL_HALT && EL.pose) || EL.zeigen);

  if (EL.ph != EL_FAHRT && EL.ph != EL_REF && EL.ph != EL_ENDE && EL.ph != EL_FREI) {
    snprintf(t, sizeof t, "%d von %d fertig", EL.fertig, EL.njob);
    label(r, t, &kz_13, C_MATT);
  }
  switch (EL.ph) {
    case EL_FAHRT:
    case EL_REF:
      el_text(r, "Einen Moment …", &kz_18b, C_TINTE);
      el_text(r, "PDS merkt sich, wie die leere Platte aussieht. Danach startet der erste Druck.", &kz_13, C_TINTE);
      el_fuss("Stopp", B_RED, el_stopp_cb, 1);
      break;
    case EL_DRUCK:
      snprintf(t, sizeof t, "Druck %d von %d", EL.idx, EL.njob);
      el_text(r, t, &kz_18b, C_TINTE);
      if (EL.lage_da && EL.lage.grund[0]) snprintf(t, sizeof t, "Danach musst du von Hand abräumen. %s", EL.lage.grund), el_text(r, t, &kz_13, C_WARN);
      else el_text(r, EL.idx >= EL.njob && !EL.letztes ? "Das ist der letzte. Er bleibt auf der Platte liegen." : "Danach kühlt die Platte ab, und der Kopf räumt sie leer.", &kz_13, C_TINTE);
      el_fuss("Endless beenden", B_RED, el_stopp_cb, 1);
      el_fuss("Schließen", B_NORMAL, el_verstecken_cb, 1);
      break;
    case EL_VORHER:
    case EL_KUEHL:
      EL.gross = label(r, EL.ph == EL_VORHER ? "…" : "", &kz_30b, C_TINTE);
      snprintf(t, sizeof t, "Abräumen ab %d°", g_cfg.endless_temp);
      label(r, t, &kz_13, C_TINTE);
      EL.bar = lv_bar_create(r);
      lv_obj_set_size(EL.bar, lv_pct(100), 8);
      lv_obj_set_style_bg_color(EL.bar, C(C_SPUR), 0);
      lv_obj_set_style_bg_opa(EL.bar, LV_OPA_COVER, 0);
      lv_obj_set_style_bg_color(EL.bar, C(C_AKZENT), LV_PART_INDICATOR);
      el_text(r, "Danach bewegt sich der Kopf von selbst. Tür offen lassen, davor steht nur der Karton.", &kz_13, C_MATT);
      el_fuss("Stopp", B_RED, el_stopp_cb, 1);
      if (EL.ph == EL_KUEHL) el_fuss("Jetzt abräumen", B_NORMAL, el_jetzt_cb, 1);
      break;
    case EL_HOME:
    case EL_HOLEN:
    case EL_BAHN:
      EL.gross = el_text(r, EL.ph == EL_HOME ? "Kopf fährt an" : EL.ph == EL_HOLEN ? "Noch einmal" : "", &kz_18b, C_TINTE);
      el_text(r, "Der Kopf schiebt die Teile nach vorne. Bitte nicht hineingreifen.", &kz_13, C_TINTE);
      if (EL.ph == EL_BAHN) {
        EL.bar = lv_bar_create(r);
        lv_obj_set_size(EL.bar, lv_pct(100), 8);
        lv_obj_set_style_bg_color(EL.bar, C(C_SPUR), 0);
        lv_obj_set_style_bg_opa(EL.bar, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(EL.bar, C(C_AKZENT), LV_PART_INDICATOR);
      }
      el_fuss("Stopp", B_RED, el_stopp_cb, 1);
      break;
    case EL_FRAGE:
      el_text(r, "Hängt er ganz hinter den Teilen?", &kz_18b, C_TINTE);
      snprintf(t, sizeof t, "Der Schlitten ist leer. Als Nächstes kommt das Bett hoch, bis er 6,5 mm über der Platte hängt, dann schiebt er nach vorne. Hinter dem Teil sind %.0f mm Luft geplant.", EL_LUFT);
      el_text(r, t, &kz_13, C_TINTE);
      el_text(r, "Wird nur beim ersten Mal gefragt.", &kz_13, C_MATT);
      el_fuss("Nein, Stopp", B_RED, el_stopp_cb, 1);
      el_fuss("Ja, abräumen", B_GO, el_steht_cb, 1);
      break;
    case EL_POSE:
    case EL_FOTO:
    case EL_KI:
    case EL_PLATTE:
    case EL_LERNEN: {
      el_text(r, "Ist alles weg?", &kz_18b, C_TINTE);
      if (EL.zeigen) el_text(r, EL.abw < EL_ANDERS ? "Die Platte sieht leer aus." : EL.runde == 0 ? "Da liegt noch etwas. Gleich wird noch einmal geschoben." : "Da liegt noch etwas.", &kz_13b, EL.abw < EL_ANDERS ? C_GUT : C_WARN);
      static const char *was[3] = { "Vergleich mit leerer Platte", "KI des U1", "Druckplatte liegt richtig" };
      int fertig = EL.ph == EL_KI ? 1 : EL.ph == EL_PLATTE ? 2 : 0;
      for (int i = 0; i < 3; i++) {
        lv_obj_t *z = row(r, 6);
        lv_obj_set_width(label(z, i < fertig ? ICON_OK : i == fertig ? ICON_NEXT : "", &kz_icons_14, i < fertig ? C_GUT : C_TINTE), 16);
        lv_obj_t *x = label(z, was[i], i == fertig ? &kz_13b : &kz_13, i <= fertig ? C_TINTE : C_MATT);
        lv_obj_set_flex_grow(x, 1);
        lv_label_set_long_mode(x, LV_LABEL_LONG_WRAP);
      }
      el_fuss("Stopp", B_RED, el_stopp_cb, 1);
      break;
    }
    case EL_FREI:
      label(r, "Als Nächstes", &kz_13, C_MATT);
      el_text(r, EL.reiter ? EL.name : EL.job[EL.idx].name, &kz_18b, C_TINTE);
      EL.klein = label(r, "", &kz_15b, C_TINTE);
      snprintf(t, sizeof t, "Druck %d von %d", EL.idx + 1, EL.njob);
      label(r, t, &kz_13, C_MATT);
      el_fuss("Stopp", B_RED, el_stopp_cb, 1);
      el_fuss("Sofort starten", B_GO, el_sofort_cb, 2);
      break;
    case EL_HALT:
      el_text(r, EL.grund, &kz_13b, C_WARN);
      snprintf(t, sizeof t, EL.njob - EL.idx == 1 ? "Noch %d Druck wartet." : "Noch %d Drucke warten.", EL.njob - EL.idx);
      if (EL.njob > EL.idx) label(r, t, &kz_13, C_MATT);
      el_fuss("Beenden", B_RED, el_stopp_cb, 1);
      if (EL.nochmal) el_fuss("Nochmal", B_NORMAL, el_nochmal_cb, 1);
      el_fuss("Platte ist frei", B_GO, el_frei_cb, 2);
      break;
    default:
      snprintf(t, sizeof t, EL.fertig == 1 ? "%d Druck fertig" : "%d Drucke fertig", EL.fertig);
      el_text(r, t, &kz_18b, C_TINTE);
      fmt_dur(d, sizeof d, EL.zeit);
      snprintf(t, sizeof t, "Druckzeit %s\n%d-mal abgeräumt, %d-mal nachgeschoben", d, EL.geraeumt, EL.nachgeschoben);
      el_text(r, t, &kz_13, C_TINTE);
      if (!EL.letztes) {
        el_text(r, "Das letzte Teil liegt noch auf der Platte.", &kz_13, C_MATT);
        el_fuss("Auch abräumen", B_NORMAL, el_auch_cb, 1);
      }
      el_fuss("Fertig", B_GO, el_ende_cb, 1);
  }
  el_werte();
}
static void el_x_cb(void) { // Kreuz oben rechts, solange etwas läuft
  if (EL.ph == EL_DRUCK) el_verstecken_cb(NULL);
  else if (EL.ph == EL_ENDE) el_beenden();
  else el_stopp_cb(NULL);
}

// ---- Einrichten
static int el_gewaehlt(const char *id) {
  for (int i = 0; i < EL.njob; i++)
    if (!strcmp(EL.job[i].id, id)) return i;
  return -1;
}
static void el_reiter_cb(lv_event_t *e) {
  EL.reiter = (int)(intptr_t)lv_event_get_user_data(e);
  EL.njob = 0;
  el_open(NULL);
}
static void el_job_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e), k;
  if (!SP || i >= SP->njobs) return;
  const pd_job_t *j = &SP->jobs[i];
  if ((k = el_gewaehlt(j->id)) >= 0) memmove(&EL.job[k], &EL.job[k + 1], (size_t)(--EL.njob - k) * sizeof *EL.job);
  else if (EL.njob < EL_MAX) {
    el_job_t *n = &EL.job[EL.njob++];
    snprintf(n->id, sizeof n->id, "%s", j->id);
    snprintf(n->name, sizeof n->name, "%s", j->name);
    n->est = j->est;
  }
  int y = lv_obj_get_scroll_y(lv_obj_get_parent(lv_event_get_current_target_obj(e)));
  el_open(NULL);
  if (EL.anzahl) lv_obj_scroll_to_y(EL.anzahl, y, LV_ANIM_OFF);
}
static void el_datei_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!SF || i >= SF->n) return;
  char p[200], n[96];
  snprintf(p, sizeof p, "%s", SF->items[i].path);
  snprintf(n, sizeof n, "%s", SF->items[i].name);
  el_prep_kommt = true;
  prep_open(p, n);
  el_prep_kommt = false;
}
// Aus „Druck vorbereiten“: Datei mit Zuordnung übernehmen, wenn sie sich abräumen lässt
static void el_uebernehmen(void) {
  static sz_info_t z;
  static uint16_t h[SZ_RASTER * SZ_RASTER];
  static el_lage_t l;
  sz_info(&z);
  if (PR.schwer) {
    notice("Datei passt nicht", PR.schwer_text);
    return;
  }
  if (PR.pause) {
    notice("Pause geplant", "Bei Endless Print ist niemand da, der weiterdrucken lässt. Nimm die Pause heraus.");
    return;
  }
  if (!z.ok || !sz_raster(h)) {
    toast(z.fehler ? "Die Datei enthält keine Schichten" : "Datei wird noch geprüft …");
    return;
  }
  el_lage(h, &l);
  if (l.grund[0]) {
    notice("Lässt sich nicht abräumen", l.grund);
    return;
  }
  EL.ji = *PR.ji;
  snprintf(EL.path, sizeof EL.path, "%s", PR.path);
  snprintf(EL.name, sizeof EL.name, "%s", PR.name);
  memcpy(EL.map, PR.map, sizeof EL.map);
  memcpy(EL.opt, PR.opt, sizeof EL.opt);
  EL.datei = true;
  if (EL.mal < 2) EL.mal = 2;
  el_prep = false;
  EL.reiter = 1;
  el_open(NULL);
}
static void el_andere_cb(lv_event_t *e) { (void)e; EL.datei = false; el_open(NULL); }
static void el_mal_cb(lv_event_t *e) {
  EL.mal = LV_CLAMP(2, EL.mal + (int)(intptr_t)lv_event_get_user_data(e), EL_MAX);
  el_open(NULL);
}
static void el_temp_cb(lv_event_t *e) {
  g_cfg.endless_temp = g_cfg.endless_temp >= 45 ? 25 : g_cfg.endless_temp + 5;
  config_save();
  char t[32];
  snprintf(t, sizeof t, "Räumt ab %d°", g_cfg.endless_temp);
  btn_text(lv_event_get_current_target_obj(e), t);
}
static void el_letztes_cb(lv_event_t *e) {
  EL.letztes = !EL.letztes;
  btn_text(lv_event_get_current_target_obj(e), EL.letztes ? "Letztes auch" : "Letztes bleibt");
  toast(EL.letztes ? "Auch das letzte Teil wird abgeräumt" : "Das letzte Teil bleibt auf der Platte");
}
static void el_beginnen(void) {
  if (!printer_ready() || M.running || K.busy) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (SPT.an) sp_absagen(NULL); // zwei Automatiken nebeneinander gibt es nicht
  EL.idx = EL.fertig = EL.nachgeschoben = EL.geraeumt = EL.nref = 0;
  EL.zeit = 0;
  EL.stopp = EL.versteckt = EL.geschoben = false;
  EL.gezeigt = EL_AUS;
  state_lock();
  bool ki = g_state.ai.main && g_state.ai.on[1];
  state_unlock();
  char licht[120] = "";
  if (g_cfg.light_on[0]) snprintf(licht, sizeof licht, "%s\n", g_cfg.light_on);
  el_phase(EL_FAHRT);
  el_befehl("%s%sG28\nG90\nG1 Z%.0f F1200\nPARK_EXTRUDER\nG90\nG1 X5 Y5 F6000\nM400", ki ? "" : "DEFECT_DETECTION_CONFIG MAIN_ENABLE=1 CLEAN_BED_ENABLE=1\n", licht, EL_FOTO_Z);
  el_ansicht();
}
static void el_beginnen_cb(lv_event_t *e) { (void)e; ov_close(NULL); el_beginnen(); }
static void el_zurueck_cb(lv_event_t *e) { (void)e; el_open(NULL); }
static void el_weiter_cb(lv_event_t *e) {
  (void)e;
  if (EL.reiter == 1) { // jede Wiederholung ist ein eigener Eintrag
    EL.njob = EL.datei ? EL.mal : 0;
    for (int i = 0; i < EL.njob; i++) snprintf(EL.job[i].name, sizeof EL.job[i].name, "%s", EL.name), EL.job[i].id[0] = 0, EL.job[i].est = EL.ji.est;
  }
  state_lock();
  bool kam = g_state.camera >= 0, ki = g_state.ai.present;
  state_unlock();
  if (!EL.njob) toast(EL.reiter ? "Erst eine Datei aussuchen" : "Erst Aufträge antippen");
  else if (!kam || !ki) notice("Geht hier nicht", kam ? "Die KI-Überwachung des U1 fehlt. Endless Print braucht sie, um die Platte zu prüfen." : "Ohne Kamera lässt sich nicht prüfen, ob die Platte frei ist.");
  else if (SP && SP->paired && !SP->online) notice("PrintDock nicht erreichbar", "PrintDock könnte selbst Drucke starten, während die Platte noch voll ist. Warte, bis die Verbindung steht.");
  else if (SP && SP->paired && !SP->plate_check) notice("Erst in PrintDock umstellen", "Schalte dort „Platte frei bestätigen“ ein. Sonst startet PrintDock den nächsten Druck, während hier noch Teile liegen.");
  else {
    cam_frage(17, "Alles bereit?", "Platte leer und sauber? Tür vorne offen, Karton davor? Die Tür bleibt den ganzen Ablauf über offen.");
    el_fuss("Zurück", B_NORMAL, el_zurueck_cb, 1);
    el_fuss("Ja, starten", B_GO, el_beginnen_cb, 2);
  }
}
static lv_obj_t *el_zeile(lv_obj_t *p, const char *name, const char *sub, int nr, lv_event_cb_t cb, int i) {
  lv_obj_t *c = card(p);
  lv_obj_set_size(c, lv_pct(100), 46);
  lv_obj_set_style_pad_hor(c, 10, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(c, 10, 0);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_style(c, &st_btn_pr, LV_STATE_PRESSED);
  lv_obj_add_event_cb(c, cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  if (nr >= -1) {
    lv_obj_t *k = box(c);
    lv_obj_set_size(k, 26, 26);
    lv_obj_set_style_radius(k, 6, 0);
    lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(k, C(nr >= 0 ? C_AKZENT : C_GRUND), 0);
    char t[8];
    snprintf(t, sizeof t, "%d", nr + 1);
    if (nr >= 0) lv_obj_center(label(k, t, &kz_13b, 0xFFFFFF)); // die Zahl ist die Reihenfolge
  }
  lv_obj_t *n = label(c, name, &kz_13b, C_TINTE);
  lv_obj_set_flex_grow(n, 1);
  lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
  lv_obj_set_height(n, 18);
  label(c, sub, &kz_13, C_MATT);
  return c;
}
static void el_open(lv_event_t *e) {
  if (e && el_an()) { // läuft schon: Stand zeigen
    if (EL.ph == EL_START) toast("Der nächste Druck wird gerade gestartet");
    EL.versteckt = false;
    EL.gezeigt = EL_AUS;
    if (EL.ph == EL_DRUCK) ov_open(24, "", true);
    el_ansicht();
    return;
  }
  if (e && !printer_ready()) {
    toast("Erst wenn der Drucker frei ist");
    return;
  }
  if (e) {
    EL.njob = 0;
    EL.reiter = SP && SP->paired ? 0 : 1;
    data_want_pd();
  }
  char t[120], d[32];
  lv_obj_t *b = ov_open(25, "Endless Print", true);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *r = row(b, 6);
  static const char *reiter[2] = { "Aus PrintDock", "Datei wiederholen" };
  for (int i = 0; i < 2; i++) wahl_btn(r, reiter[i], el_reiter_cb, (void *)(intptr_t)i);
  lv_obj_add_style(lv_obj_get_child(r, EL.reiter), &st_btn_go, 0);
  lv_obj_t *l = EL.anzahl = scroll_col(b, 5);
  lv_obj_set_width(l, lv_pct(100));
  lv_obj_set_flex_grow(l, 1);
  if (EL.reiter == 0) {
    int n = 0;
    for (int i = 0; SP && SP->online && i < SP->njobs; i++) {
      const pd_job_t *j = &SP->jobs[i];
      if (strcmp(j->status, "queued")) continue;
      if (j->est > 0) fmt_dur(d, sizeof d, j->est);
      else d[0] = 0;
      el_zeile(l, j->name, d, el_gewaehlt(j->id), el_job_cb, i);
      n++;
    }
    if (n) el_text(l, "In der gewünschten Reihenfolge antippen. Ob sich ein Teil abräumen lässt, prüft PDS, sobald der Druck läuft: Es muss mindestens 10 mm hoch sein.", &kz_13, C_MATT);
    else el_text(l, SP && SP->paired ? SP->online ? "In PrintDock wartet gerade nichts für diesen Drucker." : "PrintDock ist nicht erreichbar." : "Nicht mit PrintDock gekoppelt. „Datei wiederholen“ geht trotzdem.", &kz_13, C_MATT);
  } else if (EL.datei) {
    fmt_dur(d, sizeof d, EL.ji.est * EL.mal);
    snprintf(t, sizeof t, "passt, zusammen %s", d);
    el_zeile(l, EL.name, t, -2, el_andere_cb, 0);
    lv_obj_t *m = row(l, 10);
    lv_obj_set_flex_align(m, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *x = small_btn(m, ICON_MINUS, B_NORMAL, el_mal_cb, (void *)(intptr_t)-1, 56, 46);
    lv_obj_set_style_text_font(lv_obj_get_child(x, 0), &kz_icons_22, 0);
    snprintf(t, sizeof t, "%d-mal", EL.mal);
    x = label(m, t, &kz_30b, C_TINTE);
    lv_obj_set_width(x, 140);
    lv_obj_set_style_text_align(x, LV_TEXT_ALIGN_CENTER, 0);
    x = small_btn(m, ICON_PLUS, B_NORMAL, el_mal_cb, (void *)(intptr_t)1, 56, 46);
    lv_obj_set_style_text_font(lv_obj_get_child(x, 0), &kz_icons_22, 0);
  } else {
    if (!SF) data_want_files();
    for (int i = 0; SF && i < SF->n && i < 40; i++) {
      fmt_dur(d, sizeof d, SF->items[i].est_time);
      el_zeile(l, SF->items[i].name, SF->items[i].est_time > 0 ? d : "", -2, el_datei_cb, i);
    }
    if (!SF || !SF->n) el_text(l, "Auf dem Drucker liegen keine Dateien.", &kz_13, C_MATT);
  }
  snprintf(t, sizeof t, "Räumt ab %d°", g_cfg.endless_temp);
  el_fuss(t, B_NORMAL, el_temp_cb, 4);
  el_fuss(EL.letztes ? "Letztes auch" : "Letztes bleibt", B_NORMAL, el_letztes_cb, 4);
  if (EL.reiter == 0 && EL.njob) snprintf(t, sizeof t, "Weiter mit %d", EL.njob);
  else snprintf(t, sizeof t, "Weiter");
  el_fuss(t, B_GO, el_weiter_cb, 5);
}
