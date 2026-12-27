# Changelog

## 0.18.2

- **Geprüft wird nur noch die Druckplatte.** Bisher zählte das ganze Kamerabild, auch Gehäuse und Köpfe. Der Umriss ist auf dem Foto eingezeichnet.
- **Auch die Farbe zählt:** ein rotes Teil, das so hell ist wie die Platte, wurde sonst übersehen.
- **Das Foto nach dem Schieben wird angezeigt** (6 Sekunden), bevor es weitergeht. Vorher stand dort noch das Bild mit dem Teil.

## 0.18.1

- **Endless Print sieht die Platte:** Vor jedem Foto fährt das Bett auf Z 50. Bei Z 200 lag die Platte fast außerhalb des Bildes.
- **Geschoben wird knapp unter der Oberkante** des niedrigsten Teils, damit die Platte tief bleibt und das Teil aus der Tür kommt.
- Teile über 35 mm müssen weiter hinten liegen (ab etwa Y 92), weil der Kopf beim Foto vorne steht.

## 0.18.0

- Start und Einstellungen ohne fremde Logos: beim Start steht nur noch der Name PrintDock Screen.
- **Alles einmessen:** Ein Knopf unter Wartung geht Bettschrauben, Düsenversatz, Bettvermessung und Resonanz nacheinander durch. Schritte lassen sich abwählen, am Ende steht alles auf einer Seite.
- **Düsenversatz mit Bild:** Man sieht, welcher Kopf gerade gereinigt oder vermessen wird. Danach zeigt eine Tabelle, wie viel sich seit der letzten Messung geändert hat (ab 0,10 mm gelb).
- **Resonanz mit Bild:** Richtung und aktuelle Frequenz live, danach die Werte im Vergleich zum letzten Mal.
- Nach einem Düsenwechsel werden Düsenversatz und Bettvermessung zusammen angeboten.

## 0.17.9

- **Der Schlitten hing beim Anheben des Betts noch über dem Teil.** Gemessen am U1: Die Vorderkante des leeren Schlittens liegt 66 mm vor dem Koordinatenpunkt, nicht 25 mm. Endless Print rechnet jetzt mit 67 mm und lässt davor 20 mm Luft. Hinten müssen die Teile dafür weiter vorne liegen: höchstens bis etwa Y 180.

## 0.17.8

- **Das Abräumen funktionierte, brach aber ganz vorne ab:** Der letzte Schritt fuhr bis Y 0, die Firmware rechnet einen kleinen Versatz dazu und meldete „Move out of range on Y axis“ (Y −0,06). Jetzt endet die Fahrt bei Y 2.
- Mehr Luft vor dem Schieben: 45 mm statt 35 mm (am U1 war es noch 5–10 mm zu knapp). Die Teile dürfen dafür hinten nur noch bis etwa Y 200 reichen.

## 0.17.7

- Endless Print rechnet mit der gemessenen Schlittenkante: Sie liegt 25 mm vor dem Koordinatenpunkt (gemessen am U1, leerer Schlitten). Vorher waren 45 mm angenommen, dadurch standen nur 20 mm Luft zwischen Schlitten und Teil. Jetzt sind es 35 mm.
- Das Protokoll nennt die Lage der Schlittenkante und die Luft zum Teil.

## 0.17.6

- **Endless Print ging auf Firmware 2.0.0/2.1.x nicht:** Dort ist der Befehl `SET_KINEMATIC_POSITION` nicht freigeschaltet (erst 2.2.0). Der Drucker hat ihn stillschweigend ignoriert, deshalb kam „Must home X axis first“. Der Installer legt jetzt `extended/klipper/printdock-screen.cfg` mit `[force_move] enable_force_move: true` an (Besitzer `lava`, Rechte 644: Klipper liest die Datei als `lava`, mit Besitzer `root` startete Klipper nicht). Gilt nach dem Neustart des Druckers.
- PDS fragt den Drucker, ob er den Befehl kennt, und hält Endless Print vor dem Start mit einer klaren Meldung an, wenn nicht.

## 0.17.5

- **Endless Print brach beim Schieben mit „Must home X axis first“ ab.** Die Firmware hatte die Achsen zwischen zwei Befehlen wieder als nicht referenziert angesehen. Jeder Fahrbefehl beginnt jetzt mit `SET_KINEMATIC_POSITION`.
- Das Protokoll zeigt nach jedem Befehl, ob der Drucker die Achsen als referenziert meldet und wo der Kopf steht.

## 0.17.4

- **Endless Print hielt vor dem Schieben mit „Schlitten nicht leer“ an, obwohl alles in Ordnung war.** Ursache war das Referenzieren von X und Y: Dabei vergisst die Firmware die Höhe des Betts. PDS referenziert jetzt gar nicht mehr, solange Teile auf der Platte liegen, und verlängert die Leerlauf-Zeit des U1, damit die Motoren nicht ausgehen. Erst bei leerer Platte wird richtig referenziert.
- Hängt ein Kopf nicht in seiner Ablage, sagt PDS das jetzt vor dem Start.

## 0.17.3

- **Endless Print schiebt mit dem leeren Schlitten, ohne Werkzeug.** Bei Z 0 hängt er 5 mm über der Platte, so tief wie das Gehäuse mit Werkzeug. Beim Schieben steht das Bett auf Z 1,5, der Abstand ist 6,5 mm. Die Düse ist dabei nie in Plattennähe. Ein Werkzeug holt PDS erst für die KI-Prüfung, wenn die Platte leer ist.

## 0.17.2

- **Endless Print tastet die Höhe nicht mehr an, solange Teile auf der Platte liegen.** Das Bett steht nach dem Druck auf bekannter Höhe, PDS rechnet damit weiter. Steht es woanders, bewegt sich nichts.
- **Halt beim ersten Abräumen:** Der Kopf fährt hinter die Teile und bleibt darüber stehen. Erst nach „Ja, abräumen“ kommt das Bett hoch.
- Alle Befehle von Endless Print stehen im Protokoll.

## 0.17.1

- **Endless Print** blieb nach dem Anfahren der leeren Platte bei „Einen Moment …“ stehen, weil das Display die Antwort des Druckers nicht zuordnete. Behoben.
- Endet Endless Print vorzeitig, steht der Grund jetzt auch im Protokoll.

## 0.17.0

- **Endless Print:** Drucke nacheinander, ohne dass jemand die Platte leert. Nach jedem Druck kühlt die Platte ab, der Kopf schiebt die Teile nach vorne vom Bett, PDS prüft die Platte und startet nach 30 Sekunden den nächsten Druck. Zu finden unter Aufträge → Endless, mit Aufträgen aus PrintDock oder einer Datei, die sich wiederholt.
- **Frei nur, wenn alles zustimmt:** Vergleich mit einem Foto der leeren Platte, KI des U1 und Abtasten der Druckplatte. Ohne Bild, ohne KI oder bei einem Fehler startet nichts. Erkennt die Kamera die Teile schon vor dem Abräumen nicht, zählt ihr Ergebnis nicht.
- **Grenzen:** Teile zwischen 10 und 120 mm Höhe, ohne losen Rand (Skirt), hinten 45 mm Platz für den Kopf. Was nicht passt, lehnt PDS beim Aussuchen ab, bei Aufträgen aus PrintDock hält es nach dem Druck an.
- **Schonend:** Der Kopf schiebt langsam, mit weniger Motorstrom, und misst nach jeder Bahn neu ein. „Stopp“ wirkt beim Schieben nach etwa einer Sekunde und hebt den Kopf an.
- **Braucht:** offene Tür, Karton davor, Kamera und KI-Überwachung. In PrintDock muss „Platte frei bestätigen“ eingeschaltet sein. Nach einem Neustart des Displays läuft nichts von selbst weiter.

## 0.16.1

- **Sicherheitsfehler behoben:** Die Pfeile für das Bett waren vertauscht, „hoch“ fuhr nach unten und umgekehrt. Jetzt fährt das Bett in die Richtung, die der Pfeil zeigt.
- **Grenzen beim Verfahren:** Große Schritte halten 5 mm vor der Düse an, tiefer als 0 geht es nie. Hinten stoppt der Kopf vor den Ablagen.
- **Köpfe holen und ablegen:** Kopf 1 bis 4 und „Ablegen“ auf der Seite Steuern. Das Bett senkt sich vorher auf mindestens 20 mm Abstand. Klappt es nicht, steht der Grund da.
- **Seite Steuern mit Bild des Druckers:** Bett, Kopf und Ablagen stehen dort, wo sie wirklich sind. Vorheizen, Lüfter, Licht und Motoren aus liegen unter „Mehr“.

## 0.16.0

- **Später starten:** Beim Vorbereiten eine Uhrzeit wählen. Vorher bestätigst du mit Kamerabild, dass die Platte frei ist. Läuft bis dahin etwas anderes, ist ein Kopf leer oder meldet der U1 ein Problem, fällt der Start aus, und das Display sagt warum. Der Plan gilt bis zum Neustart des Displays.
- **Ruhe-Anzeige** zeigt das Teil räumlich, es wächst mit.
- **Leise drucken:** halbes Tempo, von Hand unter „Anpassen“ oder nach Uhrzeit in den Einstellungen. Ein von Hand geändertes Tempo bleibt unangetastet.
- **Nach Stromausfall von selbst weiter:** abschaltbar und ab Werk aus. Nur solange das Bett noch mindestens 45 °C hat, nach zwei Minuten Wartezeit. Sonst fragt der Screen und nennt die Temperatur des Betts.

## 0.15.0

- **Köpfe:** Übersicht unter Wartung mit Düse, Kopfwechseln seit der letzten Wartung, Fehlgriffen und geschätztem Verschleiß je Düse. Raues Material zählt mehrfach.
- **Düse wechseln:** Assistent vom Entladen bis zum Einmessen. Nach dem Ausschalten geht er beim Einschalten von selbst weiter und trägt die neue Größe am U1 ein.
- **Anleitungen:** Cold Pull mit gesteuerter Temperatur, Kontakte reinigen, Führungen und Spindeln pflegen.
- **Was ist los?** Zu jeder Störung die wahrscheinlichen Ursachen und der nächste Schritt, direkt über „Hilfe“ auf der Startseite.
- **Motorvibration ausgleichen:** messen, ein- und ausschalten, ab U1-Firmware 2.2.0.

## 0.14.0

- **Druck vorbereiten** zeigt das Teil räumlich, mit Druckzeit, Gewicht und Maßen.
- **Datei-Check vor dem Druck:** Passt die Düse, ist die Temperatur richtig für das Material im Kopf, bleibt alles auf dem Bett? Bei Problemen fragt der Screen noch einmal nach.
- **Ist die Platte frei?** Vor jedem Start zeigt das Display das Kamerabild.
- **Erste Schicht:** Danach fragt der Screen einmal mit Kamerabild nach. Der Druck läuft weiter, die Ansicht schließt sich nach 90 Sekunden. Abschaltbar in den Einstellungen.
- Alle Befehle sind mit dem Quellcode der U1-Firmware 2.2.0 abgeglichen (`tests/firmware_check.py`).

## 0.13.1

- **Jeder Zustand mit eigener Ansicht:** Beim Aufheizen färbt sich das Bett, und das Ziel steht groß da. In der Pause steht der Grund als Überschrift, bei einer Störung markiert ein Ring die Stelle, an der der Druck steht. Fertige Drucke zeigen das ganze Teil mit Druckzeit; die eigene Karte „Druck fertig“ entfällt.
- **Abkühlen nach dem Druck:** Bett-Temperatur und Hinweis, sobald sich das Teil abnehmen lässt.
- **Zeit bis zum nächsten Farbwechsel und zur nächsten Pause**, aus den Restzeiten des Slicers.
- Die Zuordnung der Köpfe kommt jetzt aus der Firmware. Spulenwarnung und Kopfnummern stimmen damit auch bei Drucken, die nicht am Display gestartet wurden.

## 0.13.0

- **Neue Startseite im Druck:** Das Teil wächst räumlich mit, Schicht für Schicht in den Farben aus dem Slicer; was noch kommt, ist blass. Der Druckkopf zeigt, wo gerade gedruckt wird. Bis die Datei gelesen ist, steht das Vorschaubild da.
- **Zeitstrahl:** Farbwechsel und geplante Pause im Fortschrittsbalken, darunter was als Nächstes kommt. Antippen plant eine Pause.
- **Köpfe mit Spule:** Farbe, Temperatur und Restgewicht je Kopf, dazu das Bett. Bei Drucken, die am Display gestartet wurden, warnt der Screen, wenn eine Spule nicht bis zum Ende reicht.
- **Neue Startseite in Ruhe:** nächster Auftrag aus PrintDock zum direkten Starten, sonst die neueste Datei. Dazu heute gedruckt, fällige Wartung oder weitere Aufträge.
- **Vorheizen:** ein Knopf mit Auswahl PLA, PETG und Abkühlen.
- **Antippen führt weiter:** Teil zu den Schichten, Kopf zum Filament, Bett zum Vorheizen.
- **Slicer-Hinweise in der Pause:** Ein Text per M117 steht im Pause-Dialog, etwa „Magnete einlegen“.

## 0.12.0

- **Neues Aussehen:** ruhiger grauer Grund, weiße Kästen, dunkle Leiste links und dunkle Kopfzeilen, eine Schrift für alles, größere Knöpfe. Zustände haben Farbe und Form: Dreieck druckt, zwei Balken wartet, Ring frei, Warndreieck Störung.
- **Akzentfarbe wählbar:** Einstellungen → Akzentfarbe, acht Farben. Jede andere Farbe geht über `"accent": "#RRGGBB"` in der `config.json`. Statusfarben bleiben gleich.
- **Räumliche Bilder:** Spulen in ihrer Farbe und so voll, wie sie noch sind, auf der Filament-Seite und im Assistenten. „Läuft gerade“ zeigt Druckbett oder Druckkopf und hakt gemessene Punkte ab.
- **Druck-Seite:** Vorschaubild des Teils, Antippen zeigt die Schichten.
- **Steuern:** Pfeile statt X und Y, Lüfter mit 50 %.
- Köpfe heißen überall „Kopf 1“ bis „Kopf 4“ statt T0 bis T3.

## 0.11.1

- **Fehler behoben:** Der U1 meldet seinen Zustand als Zahl. PDS hat ihn deshalb auf dem echten Gerät nie erkannt.
- **Läuft gerade:** Alles, was der U1 außerhalb eines Drucks tut, hat eine eigene Anzeige: was passiert, Temperatur, Messpunkt und Laufzeit. Im Druck steht die Vorbereitung über dem Dateinamen.

## 0.11.0

- **Pause schon beim Vorbereiten:** Zeile „Pause einlegen“ unter den Druckoptionen. Die Schicht wird in der Schicht-Ansicht ausgesucht, mit Höhe in mm. Die Pause wird vor dem Start gesetzt.
- **Gegen Einbrennen:** Die Ruhe-Anzeige wandert jede Minute ein Stück. Bei „nur dunkler“ übernimmt sie nach 10 Minuten Ruhe.

## 0.10.0
- **Spule wechseln, Schritt für Schritt:** neuer Assistent auf der Filament-Seite mit Bild und kurzen Sätzen: altes Filament raus, Spule abnehmen, neue Sorte antippen, einstecken, laden. Springt von selbst weiter, wenn das Filament draußen oder eingesteckt ist. Original-Spulen erkennt der U1 am Tag, PrintDock-Spulen werden gleich zugeordnet. TPU mit eigenem Ablauf von Hand.
- **Spule im Druck leer:** Der Dialog bietet „Neue Spule einlegen“ an und führt bis zum Weiterdrucken. Die Sorte wird dabei wieder eingetragen, weil der U1 sie vergisst.
- Fehler beim Laden stehen in verständlichen Worten da, mit dem passenden nächsten Schritt.
- **Reicht die Spule?** „Druck vorbereiten“ vergleicht den Bedarf je Kopf mit dem Rest auf der Spule (PrintDock oder Tag) und sagt, welcher Kopf einspringt oder warum keiner.
- Filament-Seite aufgeräumt: „Spule wechseln“, „Sorte ändern“, einzelne Schritte unter „Mehr“.

## 0.9.0
- **Schichten ansehen:** Draufsicht jeder Schicht mit Schieberegler, in den Farben aus dem Slicer. Als Vorschau bei jeder Datei („Schichten“) und im laufenden Druck. „Hier pausieren“ setzt die Pause direkt vor die gezeigte Schicht. Antippen vergrößert vierfach.
- **Live-Ansicht:** im laufenden Druck zeichnet das Display mit, was die Düse gerade druckt; was in der Schicht noch kommt, ist blass. Zu öffnen über das Farbfeld auf der Druck-Seite oder unter „Anpassen“.
- **Bettkarte:** Wartung → Bett vermessen → „Karte“ zeigt Höhen und Tiefen in Farbe mit Messwerten und sagt, ob sich das Einstellen der Schrauben lohnt. Erscheint nach dem Vermessen von selbst.
- **Großer Alarm:** Bei einer Störung (rot) oder wenn der Drucker von selbst pausiert (gelb, auch bei einer eingeplanten Pause) pulsiert das ganze Display, bis jemand tippt oder der Druck weiterläuft. Abschaltbar in den Einstellungen.

## 0.8.0
- **Teil überspringen, Korrektur für den U1:** Nach dem Überspringen konnte der Kopf bei der nächsten Pause oder beim nächsten Kopfwechsel an eine falsche Stelle fahren (Abbruch mit „Move out of range“ oder Düse über dem Bett). Das ist ein Fehler in der U1-Firmware bis einschließlich 2.2.0. Der Installer bringt eine korrigierte Klipper-Datei mit, die beim Start über das Original gelegt wird; die Firmware selbst bleibt unverändert. Bei unbekannter Firmware passiert nichts, dann warnt das Display vor dem Überspringen. Stand unter Einstellungen, abschaltbar mit `printdock-screen.sh korrektur-aus`. Korrektur von Alan de Bortolo ([U1 Fix Pack](https://github.com/DesignMaster-Solutions/u1-fixpack), GPL-3.0).
- **Pause einplanen:** unter „Anpassen“ eine Schicht wählen, vor der der Druck anhält, etwa für Magnete, Muttern oder einen Farbwechsel. Braucht Schichtangaben vom Slicer.

## 0.7.0
- **Bettschrauben einstellen:** geführter Ablauf unter Wartung. Der U1 misst die vier Ecken, das Display zeigt je Schraube live, wie viel noch fehlt und in welche Richtung zu drehen ist. Danach wird nachgemessen, bis alles passt, und auf Wunsch gleich das Bett vermessen. Fehlt die Druckplatte, bittet das Display darum.
- **KI-Überwachung:** unter Einstellungen insgesamt und einzeln schaltbar (Spaghetti, Platte nicht leer, Kopf verklebt), jeweils mit Empfindlichkeit.
- Hält die KI-Überwachung den Druck an, nennt der Pause-Dialog jetzt den Grund auf Deutsch.
- „Beenden“ unter Wartung löst auch ein hängendes Einstellen der Bettschrauben.

## 0.6.1
- **Fehler behoben:** Beim Kalibrieren konnte „Druckplatte abnehmen“ verloren gehen, wenn gerade ein anderer Hinweis offen war; danach blieben alle Kalibrier-Knöpfe gesperrt. Dialoge warten jetzt hintereinander.
- Dialoge wecken das Display; solange die Kalibrierung auf die Druckplatte wartet, bleibt es an.
- **Düsenversatz:** Liegt die Druckplatte noch, lässt sich die Prüfung wiederholen, ohne die Düsen neu vorzubereiten.
- **Bett vermessen:** prüft zuerst, ob die Druckplatte liegt, und bittet sonst, sie aufzulegen.
- Steckt der U1 noch in der Düsenkalibrierung (z. B. nach einem Neustart der Oberfläche), gibt es unter Wartung „Beenden“.

## 0.6.0
- **Druck fertig:** Am Ende erscheint eine Karte mit Bild, Druckzeit und Filamentverbrauch. Mit PrintDock gekoppelt: „Platte ist frei“ meldet die geräumte Platte an PrintDock, „Nächsten starten“ startet direkt den nächsten Auftrag aus der Warteschlange.
- **Teil überspringen:** Unter „Anpassen“ zeigt eine Draufsicht alle Teile des laufenden Drucks; ein Tipp lässt ein misslungenes Teil weg, die anderen laufen weiter (Klipper `EXCLUDE_OBJECT`, braucht „Label objects“ im Slicer).
- **Ruhe:** Nach einstellbarer Zeit wird das Display dunkler, zeigt Fortschritt und Restzeit groß (Bildschirmschoner) oder geht aus; nachts optional ganz aus. Die erste Berührung weckt nur. Druckende, Pause und Fehler wecken das Display von selbst. Die Helligkeit wird regelmäßig neu gesetzt, damit das Display nicht dunkel hängen bleibt.
- **Update über PrintDock:** Neue Versionen lädt man einmal in PrintDock hoch (Drucker bearbeiten → Paket hochladen); das Display bietet sie unter Einstellungen → „Neue Version“ an, lädt, installiert und startet sich neu – ohne SSH. Braucht PrintDock 0.36.0.

## 0.5.0
- **Pause mit Grund:** Pausiert der Drucker von selbst (Filament leer oder gerissen, verheddert, Makro), erscheint ein Dialog mit dem Grund und „Fortsetzen“; der Grund steht auch auf der Druck-Seite. Ausgewertet werden die Filament-Bewegungssensoren der vier Köpfe und die letzte Meldung in der Klipper-Konsole (das Verheddern meldet der U1 nur dort, nicht als Fehlermeldung).
- **Kamera am Display:** Knopf „Kamera“ auf der Druck-Seite zeigt das Bild der Druckerkamera, erneuert etwa jede Sekunde.
- **Farbzuordnung wie das Auge:** Beim Druck vorbereiten wird die Farbe nach CIEDE2000 verglichen statt nach RGB-Abstand; „andere Farbe als im Slicer“ erst ab deutlich sichtbarem Unterschied.
- **Pressure Advance messen:** neue Karte in Wartung → Kalibrieren, misst jede Düse mit geladenem Filament (`FLOW_CALIBRATE` der U1-Firmware) und speichert den Wert zum Material.

## 0.4.1
- Scrollen funktioniert jetzt überall in Listen und Menüs, nicht nur, wenn der Finger auf einem Knopf startet (die Listen waren nicht „klickbar“, LVGL hat das Wischen dann an der Liste vorbeigeleitet).

## 0.4.0
- **Druck vorbereiten** wie im Original: Filamente der Datei (aus den Moonraker-Metadaten und dem Slicer-Block der G-Code-Datei) werden Werkzeugen zugeordnet – Vorschlag nach Material und Farbe, antippen wechselt, Warnung bei falschem Material/leerem Werkzeug. Optionen Bett vermessen, Fluss kalibrieren, Zeitraffer. Start mit `SDCARD_PRINT_FILE_WITH_PARAMETERS` (MAP_TABLE, Filamenttypen, Düsentemperaturen, Flussfaktoren).
- **Meldungen des U1** (exception_manager) als Dialog mit „Quittieren“ (`CLEAR_EXCEPTION`).
- **Fortsetzen nach Stromausfall** (`SDCARD_PRINT_PL_RESTORE` / verwerfen).
- **Druck-Einstellungen** in den Einstellungen (`SET_PRINT_PREFERENCES`): automatisch nachladen, auch andere Farbe, Verheddern erkennen + Empfindlichkeit, Licht aus und Filament entladen nach Druckende.

## 0.3.0
- **Aufträge → Dateien:** G-Codes auf dem Drucker mit Vorschaubild, Druckzeit, Filament, Material; Details, Drucken, Löschen.
- **Aufträge → Verlauf:** letzte Drucke mit Ergebnis, Dauer, Filament; Nochmal drucken.
- **Druck anpassen:** Geschwindigkeit, Fluss, Z-Offset, Düse, Bett, Bauteillüfter während des Drucks.
- **Hinweis bei Druckende** (fertig, abgebrochen, Fehler).
- **Filament laden und entladen** über den Einzug des U1 (`AUTO_FEEDING`), Zustand des Einzugs am Slot.
- **Kalibrieren:** Bett vermessen, Düsenversatz (zweistufig, mit Druckplatte abnehmen), Resonanz.
- **Geräteinfo** und **Drucker neu starten / herunterfahren** in den Einstellungen.
- **PrintDock-Kopplung:** Aufträge starten, Spulen zuordnen, Wartung abhaken. Kopplung per Knopf in PrintDock (Datei in der Klipper-Konfiguration) oder fest in `config.json`.
- Befehle laufen in einem eigenen Thread – lange Abläufe halten die Anzeige nicht mehr an.

## 0.2.1
- **Start über `lmd`** wie HelixScreen: Ein Hook (`/etc/hooks/lmd.d/40-printdock-screen.sh`) legt PrintDock Screen beim Hochfahren über `/usr/bin/gui`. Die Snapmaker-Oberfläche wird nicht mehr beendet oder gesperrt – das hat das Display belegt, das WLAN unterbrochen und den Autostart verhindert. Das alte Startskript entfernt die Installation.
- WLAN startet mit der Konfiguration der Snapmaker-Oberfläche.
- „Snapmaker-Oberfläche“: Merker setzen und Drucker neu starten, der Hook lässt dann einmal die Original-Oberfläche laufen.
- Display: mehrere Versuche beim Hochfahren, genaue Meldungen im Protokoll.
- Leichteres Scrollen (Wischen wird früher erkannt, läuft länger nach).
- WLAN-Signal in Prozent aus dBm (zeigte vorher immer 7 %).
- Protokoll schreibt das Programm selbst; neue Hilfsbefehle `printdock-screen.sh status|neustart|snapmaker|aus|an|log`, Touch-Test `printdock-screen --touchtest`.

## 0.2.0
- **Filament einstellen** direkt am Drucker: Material, Hersteller, Variante und Farbe pro Slot (U1-Befehl `SET_PRINT_FILAMENT_CONFIG`, gespeichert im Drucker). Gesperrt für Original-Spulen mit Snapmaker-Tag und während eines Drucks.
- **Statusleiste:** Kamera, WLAN mit Signal und Drucker; Antippen öffnet die Verbindungsübersicht (WLAN-Name, Signal, IP, Kamera).
- **Licht** des Bauraums (`cavity_led`) an/aus, mit Anzeige des Zustands.
- **Snapmaker-Oberfläche** startet den Drucker jetzt einmal mit der Original-Oberfläche neu, statt sie von Hand zu starten (dabei fehlten ihr Einstellungen wie das WLAN). Nicht während eines Drucks.
- Absturz: PrintDock Screen startet sich mit wachsender Pause neu, statt die Oberfläche zu wechseln.
- Protokoll mit Zeitstempeln und WLAN-Zeilen (alle 10 Minuten und bei jeder Änderung).
- Fußzeile aufgeräumt.

## 0.1.0
- Erste Version: Druck, Filament (Anzeige), Steuerung, Einstellungen, Installer.
