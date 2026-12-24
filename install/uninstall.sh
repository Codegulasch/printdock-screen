#!/bin/sh
# PrintDock Screen – Deinstallation (Einstellungen behalten: sh uninstall.sh --behalten)
DIR=/userdata/printdock-screen
rm -f /etc/hooks/klipper.d/40-printdock-klipper.sh /etc/hooks/lmd.d/40-printdock-screen.sh /etc/init.d/S99printdock-screen
chmod a+x /usr/bin/gui 2>/dev/null
if [ "$1" = "--behalten" ]; then
  touch "$DIR/deaktiviert"
  echo "PrintDock Screen ist aus, Einstellungen bleiben in $DIR."
else
  # Das laufende Programm bleibt bis zum Neustart eingehängt, die Dateien können trotzdem weg
  rm -rf "$DIR"
  echo "PrintDock Screen ist entfernt."
fi
if [ -d /userdata/helixscreen ]; then
  echo "Nach einem Neustart kommt wieder HelixScreen bzw. die Snapmaker-Oberfläche: reboot"
else
  echo "Nach einem Neustart kommt die Snapmaker-Oberfläche zurück: reboot"
fi
