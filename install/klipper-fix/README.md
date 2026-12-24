# Korrektur für „Teil überspringen“

`exclude_object.py` ist die Klipper-Datei des Snapmaker U1 (Firmware 1.4.0 bis 2.2.0) mit zwei Korrekturen aus
[U1 Fix Pack](https://github.com/DesignMaster-Solutions/u1-fixpack) von Alan de Bortolo. Lizenz: GPL-3.0 (`LICENSE-GPL-3.0`),
unabhängig von der MIT-Lizenz des übrigen Projekts.

Der Start-Haken legt sie beim Start von Klipper per Bind-Mount über das Original – nur wenn dessen Prüfsumme bekannt ist.
Die Firmware-Datei selbst bleibt unverändert. Ausschalten: `printdock-screen.sh korrektur-aus`, dann neu starten.
