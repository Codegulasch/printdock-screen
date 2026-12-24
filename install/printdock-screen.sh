#!/bin/sh
# PrintDock Screen – Hilfsbefehle auf dem Snapmaker U1
#   printdock-screen.sh status      läuft es, ist es eingehängt?
#   printdock-screen.sh neustart    PrintDock Screen neu starten (lmd startet es sofort wieder)
#   printdock-screen.sh snapmaker   Drucker neu starten und einmal die Snapmaker-Oberfläche zeigen
#   printdock-screen.sh aus | an    dauerhaft aus- bzw. wieder einschalten (wirkt nach einem Neustart)
#   printdock-screen.sh korrektur-aus | korrektur-an   Klipper-Korrektur für „Teil überspringen“ (wirkt nach einem Neustart)
#   printdock-screen.sh log         die letzten Zeilen des Protokolls
DIR=/userdata/printdock-screen
LOG="$DIR/logs/screen.log"
GUI=/usr/bin/gui
log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG"; }

case "$1" in
  status)
    if grep -q " $GUI " /proc/mounts && [ "$(readlink /proc/$(pidof gui 2>/dev/null | cut -d' ' -f1)/exe 2>/dev/null)" = "$GUI" ] \
       && cmp -s "$DIR/printdock-screen" "$GUI"; then
      echo "PrintDock Screen läuft ($("$DIR/printdock-screen" --version))"
    elif cmp -s "$DIR/printdock-screen" "$GUI" 2>/dev/null; then
      echo "PrintDock Screen ist eingehängt, läuft aber gerade nicht"
    else
      echo "PrintDock Screen ist nicht aktiv (Snapmaker-Oberfläche oder HelixScreen)"
    fi
    echo "Korrektur für „Teil überspringen“: $(cat "$DIR/klipper-fix/status" 2>/dev/null || echo "nach dem nächsten Neustart")"
    [ -f "$DIR/deaktiviert" ] && echo "dauerhaft ausgeschaltet ($DIR/deaktiviert)"
    ;;
  neustart)
    log "Neustart von Hand"
    killall gui 2>/dev/null
    echo "Neustart angestoßen."
    ;;
  snapmaker)
    touch "$DIR/snapmaker-einmal"
    log "Neustart mit Snapmaker-Oberfläche"
    sync
    reboot
    ;;
  aus)
    touch "$DIR/deaktiviert"
    log "Ausgeschaltet"
    echo "Ausgeschaltet – nach einem Neustart (reboot) kommt die Snapmaker-Oberfläche."
    ;;
  an)
    rm -f "$DIR/deaktiviert"
    log "Eingeschaltet"
    echo "Eingeschaltet – nach einem Neustart (reboot) ist PrintDock Screen da."
    ;;
  korrektur-aus)
    touch "$DIR/korrektur-aus"
    echo "Klipper-Korrektur aus – wirkt nach einem Neustart (reboot)."
    ;;
  korrektur-an)
    rm -f "$DIR/korrektur-aus"
    echo "Klipper-Korrektur an – wirkt nach einem Neustart (reboot)."
    ;;
  log)
    tail -n "${2:-40}" "$LOG"
    ;;
  *)
    echo "Aufruf: $0 {status|neustart|snapmaker|aus|an|korrektur-aus|korrektur-an|log}"
    exit 1
    ;;
esac
