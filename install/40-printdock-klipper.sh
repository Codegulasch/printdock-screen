# PrintDock Screen – Korrektur für „Teil überspringen“ (liegt als /etc/hooks/klipper.d/40-printdock-klipper.sh auf dem U1)
#
# Wird von /etc/init.d/S60klipper eingelesen, bevor Klipper startet: legt die korrigierte exclude_object.py per
# Bind-Mount über das Original. Nur bei bekannter Prüfsumme; nach einem Firmware-Update mit anderer Datei passiert nichts.
if [ "$1" = start ] || [ "$1" = restart ]; then
	PDS_DIR=/userdata/printdock-screen
	PDS_ORIG=${PDS_KLIPPER:-/home/lava/klipper}/klippy/extras/exclude_object.py
	PDS_ORIG=$(readlink -f "$PDS_ORIG" 2>/dev/null || echo "$PDS_ORIG") # /proc/mounts nennt den echten Pfad
	PDS_FIX=$PDS_DIR/klipper-fix/exclude_object.py
	PDS_NOTE=nicht-aktiv
	if grep -q " $PDS_ORIG " /proc/mounts; then
		umount "$PDS_ORIG" 2>/dev/null || umount -l "$PDS_ORIG" 2>/dev/null
	fi
	if [ -f "$PDS_DIR/korrektur-aus" ] || [ ! -f "$PDS_FIX" ] || [ ! -f "$PDS_ORIG" ]; then
		:
	elif [ "$(md5sum < "$PDS_ORIG" | cut -c1-32)" != 64588c5ecc53a6eae4eebba1e9e6ecbb ]; then
		PDS_NOTE=unbekannte-version
	elif mount -o ro --bind "$PDS_FIX" "$PDS_ORIG" 2>/dev/null; then
		PDS_NOTE=aktiv
	fi
	echo "$PDS_NOTE" > "$PDS_DIR/klipper-fix/status" 2>/dev/null
	unset PDS_DIR PDS_ORIG PDS_FIX PDS_NOTE
fi
