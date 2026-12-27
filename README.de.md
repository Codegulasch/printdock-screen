# PrintDock Screen

*[English](README.md)*

**[So arbeiten PrintDock, Screen und Station zusammen, mit Demo zum Durchtippen](https://codegulasch.github.io/printdock/)**

**Eine eigene Oberfläche für das Touch-Display des Snapmaker U1.** Groß, ruhig und mit Bildern: Das Teil wächst räumlich mit, alle vier Köpfe zeigen ihre Spule, Assistenten führen Schritt für Schritt. Sie ersetzt die Snapmaker-Oberfläche (oder HelixScreen), ohne die Firmware zu verändern, und holt Aufträge, Spulen und Wartung aus [PrintDock](https://github.com/Codegulasch/printdock).

![PrintDock Screen in Bewegung](docs/live.gif)

<sub>Alle Bilder stammen aus dem Simulator, also aus demselben Programm, das auf dem Drucker läuft.</sub>

> **Stand 0.18.0.** Das Wichtigste läuft direkt über den Drucker (Moonraker), auch ohne PrintDock. „Alles einmessen“ aus 0.18.0 ist am Gerät noch nicht erprobt. Endless Print bewegt den Kopf gegen Teile auf dem Bett: die ersten Läufe nicht unbeaufsichtigt lassen. Die Oberfläche ist auf Deutsch.

## Zusammen am besten

PrintDock, PrintDock Screen und PrintDock Station sind **aufeinander abgestimmt**: gleiche Oberfläche, gleiche Farben, ein gemeinsamer Spulenbestand. Jedes läuft für sich (Screen und Station in Teilen), am besten arbeiten alle drei zusammen.

<table><tr>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock"><img src="https://raw.githubusercontent.com/Codegulasch/printdock/main/docs/screenshots/board.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock">PrintDock</a></b></td>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock-screen"><img src="docs/bilder/b1-start-druck.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock-screen">PrintDock Screen</a></b> <sub>(du bist hier)</sub></td>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock-station"><img src="https://raw.githubusercontent.com/Codegulasch/printdock-station/main/docs/img/erkannt.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock-station">PrintDock Station</a></b></td>
</tr></table>

- [PrintDock](https://github.com/Codegulasch/printdock) – **Die Zentrale.** Alle Drucker, Aufträge, Warteschlange und Spulen.
- [PrintDock Screen](https://github.com/Codegulasch/printdock-screen) – **Am Drucker.** Touch-Oberfläche für den Snapmaker U1: Aufträge, Spulen und Wartung aus PrintDock.
- [PrintDock Station](https://github.com/Codegulasch/printdock-station) – **An der Werkbank.** Spule auflegen: erkennen, wiegen, einlegen.

**So greifen sie ineinander:** Die Station erkennt und wiegt die Spule, PrintDock führt den Bestand und plant den Druck, der Screen zeigt den Auftrag am Drucker und startet ihn. Die Akzentfarbe aus PrintDock übernimmt die Station; am Screen wählst du sie direkt am Display.

## Bilder

| Druck | Bereit |
|---|---|
| ![Druck](docs/bilder/b1-start-druck.png) | ![Bereit](docs/bilder/b2-start-bereit.png) |
| **Filament** | **Aufträge aus PrintDock** |
| ![Filament](docs/bilder/12-filament.png) | ![Aufträge aus PrintDock](docs/bilder/53-printdock.png) |
| **Druck vorbereiten** | **Spule wechseln** |
| ![Druck vorbereiten](docs/bilder/60-druck-vorbereiten.png) | ![Spule wechseln](docs/bilder/89-spule-6-einstecken.png) |
| **Bett vermessen** | **Endless Print** |
| ![Bett vermessen](docs/bilder/99-laeuft-messen.png) | ![Endless Print](docs/bilder/f4-endless-abraeumen.png) |
| **Alles einmessen** | **Akzentfarbe** |
| ![Alles einmessen](docs/bilder/m1-einmessen-start.png) | ![Akzentfarbe](docs/bilder/a1-akzentfarbe.png) |

## Was drin ist

**Ohne PrintDock (direkt vom Drucker):**
- **Druck:** Das Teil wächst räumlich mit, dazu Fortschritt, Restzeit und Fertig-Uhrzeit, ein Zeitstrahl mit Farbwechseln und Pausen, alle vier Köpfe mit Spule und das Bett. Pause, Fortsetzen, Abbrechen. **Anpassen** während des Drucks: Geschwindigkeit, Fluss, Z-Offset (Babystepping), Düse, Bett, Bauteillüfter. Hinweis, wenn ein Druck fertig, abgebrochen oder mit Fehler beendet ist.
- **Sicher starten:** Datei-Check (Düse, Temperatur, Bettgröße), Kamerabild der Platte vor jedem Start, Nachfrage nach der ersten Schicht, Start zu einer gewählten Uhrzeit.
- **Endless Print:** Platte abkühlen lassen, Teile mit dem Kopf vom Bett schieben, Platte prüfen, nächsten Druck starten. Die Tür muss dabei offen sein, den ersten Lauf nicht unbeaufsichtigt lassen.
- **Wartung:** Zustand der vier Köpfe, Assistenten für Düse wechseln, Cold Pull und Kontakte, „Was ist los?“ mit Ursachen und nächstem Schritt, Vibrationsausgleich (ab U1-Firmware 2.2.0).
- **Leise drucken** nach Uhrzeit oder von Hand, auf Wunsch nach einem Stromausfall von selbst weiter.
- **Aufträge → Dateien:** alle G-Codes auf dem Drucker mit Vorschaubild, Druckzeit, Filament und Material. Details, **Drucken**, Löschen.
- **Druck vorbereiten** wie in der Snapmaker-Oberfläche: Die Filamente der Datei (Farbe, Material, Gramm) werden automatisch passenden Werkzeugen zugeordnet (gleiches Material, ähnlichste Farbe nach CIEDE2000), antippen wechselt das Werkzeug, Warnung bei falschem Material oder leerem Werkzeug. Dazu Bett vermessen, Fluss kalibrieren und Zeitraffer. Gestartet wird mit `SDCARD_PRINT_FILE_WITH_PARAMETERS` – genau wie im Original.
- **Meldungen des U1** (z. B. Filament leer, verheddert) als Dialog mit „Quittieren“; nach einem Stromausfall die Frage, ob der Druck fortgesetzt werden soll.
- **Druck-Einstellungen:** Filament automatisch nachladen (auch andere Farbe), Verheddern erkennen mit Empfindlichkeit, Licht aus und Filament entladen nach Druckende.
- **Aufträge → Verlauf:** die letzten Drucke mit Ergebnis, Dauer und Filament, **Nochmal drucken**.
- **Filament:** Slots T0–T3 mit Material, Farbe, Hersteller und Restgewicht (RFID). **Einstellen** (Material, Hersteller, Variante, Farbe), **Laden** und **Entladen** über den Einzug des U1 (mit Anzeige, was er gerade tut), Werkzeug aktivieren.
- **Steuerung:** Achsen bewegen, Referenzfahrt, Vorheizen, Bauteillüfter, Licht, Motoren aus.
- **Wartung → Kalibrieren:** Bett vermessen, Düsenversatz (XY, mit Aufforderung zum Abnehmen der Druckplatte), Resonanz (Input Shaping) und Pressure Advance je Düse – mit den Abläufen der U1-Firmware.
- **Druck fertig:** Karte mit Bild, Zeit und Verbrauch; „Platte ist frei“ und „Nächsten starten“ direkt an PrintDock.
- **Teil überspringen:** misslungenes Teil im laufenden Druck antippen und weglassen. Eine mitgelieferte Korrektur behebt dabei einen Fehler der U1-Firmware 1.4.0 bis 2.2.0.
- **Spule wechseln:** Assistent mit Bildern, auch wenn die Spule mitten im Druck leer wird.
- **Reicht die Spule?** Vor dem Druck Bedarf gegen Restgewicht, mit Reserve-Kopf.
- **Schichten und Live-Ansicht:** jede Schicht als Draufsicht, im Druck live mit Düsenposition; Pause direkt an der gezeigten Schicht setzen.
- **Bettkarte:** Höhenkarte in Farbe mit Hinweis, ob die Bettschrauben dran sind.
- **Großer Alarm:** ganzes Display pulsiert bei einer Störung oder wenn der Drucker von selbst pausiert.
- **Pause einplanen:** Druck vor einer gewählten Schicht anhalten, z. B. um Magnete einzulegen.
- **Ruhe und Nacht:** dunkler, Fortschritt groß oder aus; nachts aus; erste Berührung weckt nur. Die große Anzeige wandert jede Minute, damit nichts einbrennt.
- **Läuft gerade:** Heizt, vermisst, lädt oder kalibriert der U1 außerhalb eines Drucks, zeigt das Display, was passiert – mit Temperatur, Messpunkt und Laufzeit.
- **Update über PrintDock:** Paket in PrintDock hochladen, am Display installieren – kein SSH mehr nötig.
- **Bettschrauben einstellen:** geführt von Ecke zu Ecke, mit Live-Wert und Drehrichtung.
- **KI-Überwachung:** Spaghetti, volle Platte und verklebten Kopf einzeln ein- und ausschalten, mit Empfindlichkeit.
- **Pause mit Grund:** Pausiert der Drucker von selbst (Filament leer/gerissen, verheddert), sagt ein Dialog warum – mit „Fortsetzen“.
- **Kamera:** Knopf „Kamera“ auf der Druck-Seite zeigt das laufend erneuerte Kamerabild.
- **Statusleiste:** Kamera, WLAN (Farbe nach Signal), Drucker. Antippen zeigt WLAN-Name, Signal, IP-Adresse, Kamera und PrintDock.
- **Einstellungen:** Helligkeit, Display-Timeout, Geräteinfo (Name, Klipper, Moonraker, Speicher), Snapmaker-Oberfläche (einmalig per Neustart), Drucker neu starten oder herunterfahren.

**Mit PrintDock gekoppelt** zusätzlich:
- **Aufträge → PrintDock:** die nächsten Aufträge für diesen Drucker (fest zugewiesen oder passend), mit Material, Farben, Druckzeit und Bestellung – **Starten** direkt am Drucker.
- **Filament → Spule:** eine Spule aus dem PrintDock-Lager einem Werkzeug zuordnen oder abnehmen; Nummer und Restgewicht stehen am Slot.
- **Wartung:** fällige Wartungen aus PrintDock, **Erledigt** direkt am Drucker abhaken.

### Mit PrintDock koppeln

In PrintDock (ab 0.27.0) den U1 bearbeiten und **„PrintDock Screen koppeln“** drücken. PrintDock legt dann Adresse und Schlüssel als `printdock-screen.json` in die Klipper-Konfiguration des Druckers; PrintDock Screen findet die Datei innerhalb einer Minute. Ohne Tippen am Display. Wer es lieber fest einträgt: `printdock_url`, `printdock_key` und `printdock_printer` in der `config.json`.

## Installation

Voraussetzung: SSH-Zugang zum U1 (bei der paxx12-Firmware unter `http://<drucker>/firmware-config/` einschalten; Benutzer `root`).

```bash
ssh root@<IP-des-U1>
curl -fsSL https://github.com/Codegulasch/printdock-screen/releases/latest/download/install.sh | sh
```

Ohne Internet am Drucker: `printdock-screen-u1.tar.gz` und `install.sh` aus dem Release auf den Drucker kopieren (`scp`) und `sh install.sh printdock-screen-u1.tar.gz` ausführen. Danach den Drucker neu starten (`reboot`).

Was die Installation macht:
- Programm nach `/userdata/printdock-screen/`, Hook nach `/etc/hooks/lmd.d/40-printdock-screen.sh`.
- Beim Hochfahren legt der Hook PrintDock Screen über `/usr/bin/gui` (Bind-Mount, wie HelixScreen). Der Snapmaker-Dienst `lmd` startet und überwacht es dann wie die Original-Oberfläche – nach einem Absturz startet er es sofort neu, ein laufender Druck geht weiter. An der Firmware wird nichts verändert.
- Das WLAN läuft mit der Konfiguration der Snapmaker-Oberfläche weiter (`/oem/printer_data/gui/wpa_supplicant.conf`).
- **HelixScreen** bleibt installiert; solange PrintDock Screen installiert ist, hat es Vorrang.
- Damit der Hook einen Neustart übersteht, legt die Installation `/oem/.debug` an, falls noch nicht vorhanden (macht HelixScreen genauso).
- Nach einem **Firmware-Update des U1** die Installation einfach wiederholen.

**Zurück zur Original-Oberfläche:** in PrintDock Screen *Einstellungen → Snapmaker-Oberfläche* (nicht während eines Drucks). Der Drucker startet neu und zeigt einmal die Snapmaker-Oberfläche, beim nächsten Neustart ist PrintDock Screen wieder da. Per SSH geht das mit `/userdata/printdock-screen/printdock-screen.sh snapmaker`. Dauerhaft ausschalten: `printdock-screen.sh aus` und `reboot` (wieder an: `printdock-screen.sh an`).

**Deinstallieren:** `sh /userdata/printdock-screen/uninstall.sh` (mit `--behalten` bleiben die Einstellungen), danach `reboot`. Ist HelixScreen installiert, kommt es nach dem Neustart wieder.

## Einstellungen

`/userdata/printdock-screen/config.json` – wird beim ersten Start angelegt:

| Schlüssel | Standard | Bedeutung |
|---|---|---|
| `moonraker` | `http://127.0.0.1:7125` | Moonraker auf dem Drucker |
| `display` | `auto` | `drm`, `fb` oder `auto` (erst DRM, dann Framebuffer) |
| `rotation` | `0` | Drehung des Bildes: 0, 90, 180, 270 |
| `brightness`, `sleep_min` | `200`, `10` | Helligkeit (10–255), Display aus nach Minuten (0 = nie) |
| `accent` | `#2F7D45` | Akzentfarbe, auch am Display unter Einstellungen wählbar |
| `light_on`, `light_off` | `SET_LED LED=cavity_led WHITE=1` / `…=0` | G-Code für das Bauraumlicht |
| `preheat_pla`, `preheat_petg` | `[210,60]`, `[240,70]` | Düse und Bett beim Vorheizen |
| `printdock_url`, `printdock_key`, `printdock_printer` | leer | PrintDock fest eintragen (sonst über „Koppeln“ in PrintDock) |

Nach einer Änderung: `/userdata/printdock-screen/printdock-screen.sh neustart`.

## Fehlersuche

- Protokoll: `/userdata/printdock-screen/logs/screen.log`
- Rohdaten des Druckers (Filament, RFID, Werkzeug): `/userdata/printdock-screen/logs/objekte.json` – hilft, wenn Material oder Farbe falsch angezeigt werden.
- Status: `/userdata/printdock-screen/printdock-screen.sh status`, Protokoll-Ende: `printdock-screen.sh log`
- Touch prüfen: `printdock-screen.sh aus`, `reboot`, dann `/userdata/printdock-screen/printdock-screen --touchtest` – zeigt 15 Sekunden lang die Rohdaten des Touch-Controllers
- WLAN: Das Protokoll enthält alle 10 Minuten und bei jeder Änderung eine Zeile `wlan: …` mit Netz, IP und Signal – so lässt sich ein Abbruch zeitlich zuordnen.

## Selbst bauen

```bash
pip install ziglang==0.13.0.post1 pillow   # Zig dient als Cross-Compiler für aarch64 (musl, statisch)
make dist     # build/printdock-screen-u1.tar.gz + build/install.sh
make shots    # Simulator: Bildschirmfotos aller Seiten nach docs/bilder/
```

LVGL und cJSON holt das Makefile beim ersten Aufruf nach `third_party/`. Bei einem Tag `v*` baut GitHub Actions das Paket und hängt es an das Release.

Aufbau: C mit [LVGL 9](https://lvgl.io), eigener DRM-Treiber ohne libdrm (`src/display.c`), Touch über evdev, Moonraker per HTTP (`src/moonraker.c`). Die Schrift (Archivo) ist fest eingebaut – siehe [THIRD_PARTY.md](THIRD_PARTY.md).

## Lizenz

MIT – siehe [LICENSE](LICENSE). Ausnahme: `install/klipper-fix/exclude_object.py` stammt aus Klipper (GPL-3.0) mit Korrekturen aus [U1 Fix Pack](https://github.com/DesignMaster-Solutions/u1-fixpack) von Alan de Bortolo.
