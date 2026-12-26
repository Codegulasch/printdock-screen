#!/bin/sh
# PrintDock Screen – Installation auf dem Snapmaker U1 (per SSH als root ausführen)
#
#   curl -fsSL https://github.com/Codegulasch/printdock-screen/releases/latest/download/install.sh | sh
#   sh install.sh /pfad/zu/printdock-screen-u1.tar.gz      (ohne Internet, Paket vorher kopiert)
set -e
REPO=Codegulasch/printdock-screen
DIR=/userdata/printdock-screen
HOOK=/etc/hooks/lmd.d/40-printdock-screen.sh

say() { printf '\033[1m%s\033[0m\n' "$*"; }

[ "$(uname -m)" = "aarch64" ] || { echo "Dieses Paket ist für den Snapmaker U1 (aarch64)."; exit 1; }
[ -d /userdata ] || { echo "/userdata fehlt – ist das ein Snapmaker U1?"; exit 1; }
[ "$(id -u)" = "0" ] || { echo "Bitte als root ausführen (ssh root@<drucker>)."; exit 1; }
[ -d /etc/hooks/lmd.d ] || { echo "/etc/hooks/lmd.d fehlt – PrintDock Screen braucht die paxx12-Firmware."; exit 1; }

TMP=/tmp/pds-install
rm -rf "$TMP"
mkdir -p "$TMP"
if [ -n "$1" ] && [ -f "$1" ]; then
  cp "$1" "$TMP/pkg.tgz"
else
  URL="https://github.com/$REPO/releases/latest/download/printdock-screen-u1.tar.gz"
  say "Lade $URL"
  if command -v curl >/dev/null 2>&1; then curl -fsSL -o "$TMP/pkg.tgz" "$URL"
  else wget -q -O "$TMP/pkg.tgz" "$URL"; fi
fi
tar -xzf "$TMP/pkg.tgz" -C "$TMP"
SRC="$TMP/printdock-screen"
[ -x "$SRC/printdock-screen" ] || { echo "Paket unvollständig."; exit 1; }

# Reste von 0.1/0.2 (eigenes Startskript, das die Snapmaker-Oberfläche gesperrt hat)
if [ -f /etc/init.d/S99printdock-screen ]; then
  say "Entferne das alte Startskript"
  touch "$DIR/.stop" 2>/dev/null || true
  [ -f /var/run/printdock-screen.pid ] && kill "$(cat /var/run/printdock-screen.pid)" 2>/dev/null || true
  killall printdock-screen 2>/dev/null || true
  rm -f /etc/init.d/S99printdock-screen /var/run/printdock-screen.pid "$DIR/.stop" "$DIR/printdock-screen.init"
fi
chmod a+x /usr/bin/gui 2>/dev/null || true

say "Installiere nach $DIR"
mkdir -p "$DIR/logs"
# Neues Programm unter neuem Namen ablegen und umbenennen – das laufende bleibt bis zum Neustart eingehängt
cp "$SRC/printdock-screen" "$DIR/printdock-screen.neu"
chmod 755 "$DIR/printdock-screen.neu"
mv -f "$DIR/printdock-screen.neu" "$DIR/printdock-screen"
for f in printdock-screen.sh 40-printdock-screen.sh uninstall.sh README.md LICENSE; do
  [ -f "$SRC/$f" ] && cp "$SRC/$f" "$DIR/$f"
done
chmod 755 "$DIR/printdock-screen.sh" "$DIR/uninstall.sh"
cp "$DIR/40-printdock-screen.sh" "$HOOK"
chmod 644 "$HOOK"
# Korrektur für „Teil überspringen“: wird beim nächsten Start von Klipper über das Original gelegt (siehe klipper-fix/README.md)
if [ -d /etc/hooks/klipper.d ] && [ -f "$SRC/klipper-fix/exclude_object.py" ]; then
  mkdir -p "$DIR/klipper-fix"
  for f in README.md LICENSE-GPL-3.0; do cp "$SRC/klipper-fix/$f" "$DIR/klipper-fix/$f"; done
  # umbenennen statt überschreiben: eine gerade eingehängte Datei bleibt unberührt
  cp "$SRC/klipper-fix/exclude_object.py" "$DIR/klipper-fix/exclude_object.py.neu"
  chmod 644 "$DIR/klipper-fix/exclude_object.py.neu"
  mv -f "$DIR/klipper-fix/exclude_object.py.neu" "$DIR/klipper-fix/exclude_object.py"
  cp "$SRC/40-printdock-klipper.sh" /etc/hooks/klipper.d/40-printdock-klipper.sh
  chmod 644 /etc/hooks/klipper.d/40-printdock-klipper.sh
  say "Korrektur für „Teil überspringen“ liegt bereit (aktiv nach dem Neustart)"
fi
rm -f "$DIR/deaktiviert" "$DIR/snapmaker-einmal"

# Änderungen unter /etc bleiben nur mit dieser Datei über einen Neustart erhalten
if [ ! -f /oem/.debug ]; then
  touch /oem/.debug 2>/dev/null && say "Hinweis: /oem/.debug angelegt, damit die Einrichtung einen Neustart übersteht."
fi
rm -rf "$TMP"

# Endless Print braucht SET_KINEMATIC_POSITION. Die Firmware 2.0.0/2.1.x hat den Befehl nicht freigeschaltet (2.2.0 schon).
# Klipper liest die Datei als Benutzer lava, darum gehört sie lava und ist für alle lesbar.
KCFG=/oem/printer_data/config/extended/klipper
if [ -d "$KCFG" ] && ! grep -rqs "enable_force_move *: *true" /oem/printer_data/config --include=*.cfg --exclude=printdock-screen.cfg; then
  printf '# PrintDock Screen: schaltet SET_KINEMATIC_POSITION frei (für Endless Print)\n[force_move]\nenable_force_move: true\n' > "$KCFG/printdock-screen.cfg"
  chown lava:lava "$KCFG/printdock-screen.cfg" 2>/dev/null || true
  chmod 644 "$KCFG/printdock-screen.cfg"
  say "Einstellung für Endless Print angelegt (gilt nach dem Neustart)"
fi

say "Fertig: PrintDock Screen $("$DIR/printdock-screen" --version 2>/dev/null)"
echo "Jetzt den Drucker neu starten, dann erscheint PrintDock Screen:   reboot"
echo "Snapmaker-Oberfläche:  Einstellungen → Snapmaker-Oberfläche (Neustart, einmalig)"
echo "Ausschalten:           $DIR/printdock-screen.sh aus   (danach reboot)"
echo "Deinstallieren:        sh $DIR/uninstall.sh"
