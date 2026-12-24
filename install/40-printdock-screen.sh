# PrintDock Screen – übernimmt das Touch-Display des Snapmaker U1
# (liegt als /etc/hooks/lmd.d/40-printdock-screen.sh auf dem Drucker)
#
# `lmd` startet und überwacht `/usr/bin/gui` und prüft dabei `/proc/<pid>/exe`. Wie HelixScreen
# wird deshalb das Programm per Bind-Mount über diesen Pfad gelegt, statt die Oberfläche zu beenden.
# Die Datei wird von /etc/init.d/S90lmd eingelesen (nach 30-helixscreen.sh – PrintDock Screen hat Vorrang).
if [ "$1" = start ]; then
	PDS_DIR=/userdata/printdock-screen
	PDS_GUI=/usr/bin/gui
	PDS_LOG=$PDS_DIR/logs/screen.log
	mkdir -p "$PDS_DIR/logs"

	if [ ! -x "$PDS_DIR/printdock-screen" ] || [ -f "$PDS_DIR/deaktiviert" ]; then
		:
	elif [ -f "$PDS_DIR/snapmaker-einmal" ]; then
		# Dieses eine Mal die Original-Oberfläche (über „Einstellungen → Snapmaker-Oberfläche“ angefordert)
		rm -f "$PDS_DIR/snapmaker-einmal"
		echo "$(date '+%Y-%m-%d %H:%M:%S') Start mit Snapmaker-Oberfläche (einmalig)" >> "$PDS_LOG"
	else
		# WLAN mit der Konfiguration der Snapmaker-Oberfläche – das macht sonst die Oberfläche selbst
		PDS_WPA=/oem/printer_data/gui/wpa_supplicant.conf
		PDS_N=
		for PDS_P in $(pidof wpa_supplicant); do
			tr '\0' ' ' < /proc/$PDS_P/cmdline 2>/dev/null | grep -q "$PDS_WPA" && PDS_N=1
		done
		if [ -z "$PDS_N" ]; then
			mkdir -p "$(dirname "$PDS_WPA")"
			cp -n /etc/wpa_supplicant.conf "$PDS_WPA"
			chown -R lava:lava "$PDS_WPA"
			killall wpa_supplicant 2>/dev/null
			sleep 1
			wpa_supplicant -B -i wlan0 -c "$PDS_WPA"
		fi

		# Was auch immer über /usr/bin/gui liegt (z. B. HelixScreen) ablösen und PrintDock Screen einhängen
		PDS_N=0
		while grep -q " $PDS_GUI " /proc/mounts && [ $PDS_N -lt 5 ]; do
			umount "$PDS_GUI" 2>/dev/null || umount -l "$PDS_GUI"
			PDS_N=$((PDS_N + 1))
		done
		if mount -o ro --bind "$PDS_DIR/printdock-screen" "$PDS_GUI"; then
			logger -p user.info -t "lmd[$$]" -- "PrintDock Screen bound over $PDS_GUI"
			echo "$(date '+%Y-%m-%d %H:%M:%S') Start über lmd" >> "$PDS_LOG"
		else
			echo "$(date '+%Y-%m-%d %H:%M:%S') Einhängen fehlgeschlagen – Snapmaker-Oberfläche bleibt" >> "$PDS_LOG"
		fi
	fi
	unset PDS_DIR PDS_GUI PDS_LOG PDS_WPA PDS_N PDS_P
fi
