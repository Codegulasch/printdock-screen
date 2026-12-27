# PrintDock Screen

*[Deutsch](README.de.md)*

**[See how PrintDock, Screen and Station work together, with a clickable demo](https://codegulasch.github.io/printdock/)** (German)

**A custom touchscreen UI for the Snapmaker U1.** Large, calm and visual: the part grows in 3D as it prints, all four toolheads show their spools, assistants guide you step by step. It replaces the Snapmaker UI (or HelixScreen) without modifying the firmware, and gets jobs, spools and maintenance from [PrintDock](https://github.com/Codegulasch/printdock).

![PrintDock Screen in motion](docs/live.gif)

<sub>All pictures come from the simulator, i.e. the same program that runs on the printer.</sub>

> **Version 0.18.0.** The essentials work straight from the printer (Moonraker), even without PrintDock. The new “calibrate everything” run has not been tried on a real printer yet. Endless Print moves the toolhead against parts on the bed: watch your first runs. The interface is German for now.

## Better together

PrintDock, PrintDock Screen and PrintDock Station are **built to work together**: one look, one set of colours, one shared spool inventory. Each is useful on its own (Screen and Station in part), but they are at their best as a set.

<table><tr>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock"><img src="https://raw.githubusercontent.com/Codegulasch/printdock/main/docs/screenshots/board.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock">PrintDock</a></b></td>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock-screen"><img src="docs/bilder/b1-start-druck.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock-screen">PrintDock Screen</a></b> <sub>(you are here)</sub></td>
<td width="33%" valign="top" align="center"><a href="https://github.com/Codegulasch/printdock-station"><img src="https://raw.githubusercontent.com/Codegulasch/printdock-station/main/docs/img/erkannt.png" alt="" width="100%"></a><br><b><a href="https://github.com/Codegulasch/printdock-station">PrintDock Station</a></b></td>
</tr></table>

- [PrintDock](https://github.com/Codegulasch/printdock) – **The hub.** All printers, orders, queue and spools.
- [PrintDock Screen](https://github.com/Codegulasch/printdock-screen) – **At the printer.** Touch UI for the Snapmaker U1: jobs, spools and maintenance from PrintDock.
- [PrintDock Station](https://github.com/Codegulasch/printdock-station) – **At the workbench.** Put a spool on it: identify, weigh, load.

**How they connect:** the Station identifies and weighs the spool, PrintDock keeps the inventory and schedules the print, the Screen shows the job at the printer and starts it. The Station takes its accent colour from PrintDock; on the Screen you pick it on the display.

## Screenshots

| Printing | Ready |
|---|---|
| ![Printing](docs/bilder/b1-start-druck.png) | ![Ready](docs/bilder/b2-start-bereit.png) |
| **Filament** | **PrintDock jobs** |
| ![Filament](docs/bilder/12-filament.png) | ![PrintDock jobs](docs/bilder/53-printdock.png) |
| **Prepare print** | **Change spool** |
| ![Prepare print](docs/bilder/60-druck-vorbereiten.png) | ![Change spool](docs/bilder/89-spule-6-einstecken.png) |
| **Bed levelling** | **Endless Print** |
| ![Bed levelling](docs/bilder/99-laeuft-messen.png) | ![Endless Print](docs/bilder/f4-endless-abraeumen.png) |
| **Calibrate everything** | **Accent colour** |
| ![Calibrate everything](docs/bilder/m1-einmessen-start.png) | ![Accent colour](docs/bilder/a1-akzentfarbe.png) |

## Features

**Without PrintDock:** print preparation like the stock UI (map the file's filaments to T0–T3 with auto-suggestion by material and colour, bed leveling / flow calibration / timelapse, started with `SDCARD_PRINT_FILE_WITH_PARAMETERS`), U1 messages with acknowledge, power-loss resume, print preferences (auto refill, tangle detection, LED off / unload at end), files on the printer with thumbnails (print, delete), print history (reprint), tune a running print (speed, flow, Z offset, temperatures, part fan), end-of-print notice, filament load/unload through the U1 feeder, calibration (bed mesh, XY nozzle offset, input shaping) using the U1's own routines, device info, reboot/shutdown.

**Paired with PrintDock (0.27.0+):** next jobs for this printer with start button, assign spools from the PrintDock stock to T0–T3, tick off maintenance. Pair in PrintDock: edit the printer → “PrintDock Screen koppeln” (writes `printdock-screen.json` into the printer's Klipper config; picked up within a minute).

Details:

- **Print:** the part grows in 3D as it prints, with progress, time left and finish time, a timeline showing color changes and pauses, all four toolheads with their spools, and the bed. Pause, resume, cancel (with confirmation). When idle: preheat PLA/PETG, cool down.
- **Safe start:** file check (nozzle, temperature, bed size), camera view of the plate before every start, a prompt after the first layer, start at a chosen time.
- **Endless Print:** lets the plate cool down, pushes the parts off the bed with the toolhead, checks that the plate is clear and starts the next print. The door has to stay open; watch the first run.
- **Maintenance:** condition of all four toolheads, guides for changing the hot end, cold pull and contacts, a help page with likely causes, motor vibration compensation (U1 firmware 2.2.0 or later).
- **Quiet printing** by time or by hand, optional automatic resume after a power cut while the bed is still warm.
- **Filament:** slots T0–T3 with material, colour, vendor and – if the RFID tag provides it – remaining weight. **Set filament** (material, vendor, variant, colour – like the Snapmaker UI, stored in the printer), switch tools. Locked for official Snapmaker-tagged spools and while printing.
- **Controls:** jog axes (0.1 / 1 / 10 / 50 mm), home, preheat, part fan, motors off. Locked while printing.
- **Print finished:** card with picture, time and filament used; "plate is clear" and "start next" go straight to PrintDock.
- **Skip a part:** tap a failed part of the running print to exclude it. Ships a fix for a bug in U1 firmware 1.4.0 to 2.2.0.
- **Change a spool:** illustrated step-by-step assistant, also when a spool runs out mid-print.
- **Enough filament?** Compares need and remaining weight before printing and names the backup toolhead.
- **Layer and live view:** top view of every layer, live nozzle tracking while printing, set a pause at the layer shown.
- **Bed map:** coloured height map with a hint whether the bed screws need attention.
- **Big alarm:** the whole display pulses on faults and when the printer pauses by itself.
- **Plan a pause:** stop before a chosen layer, e.g. to insert magnets.
- **Rest and night:** dim, big progress screensaver or off; off at night; the first touch only wakes.
- **Update via PrintDock:** upload the package to PrintDock, install it on the display – no SSH needed.
- **Bed screws:** guided corner by corner, with live value and turning direction.
- **AI monitoring:** switch spaghetti, dirty bed and clogged head detection individually, with sensitivity.
- **Pause with a reason:** if the printer pauses on its own (filament empty/broken, tangled), a dialog says why, with "Resume".
- **Camera:** a "Kamera" button on the print page shows the live-refreshed camera picture.
- **Colour matching** at print start uses CIEDE2000; **Pressure Advance** calibration per nozzle in Maintenance.
- **Status bar:** camera, Wi-Fi (coloured by signal) and printer; tap for Wi-Fi name, signal, IP address and camera state.
- Chamber **light** on/off.
- **Settings:** brightness, screen timeout, connection status, **Snapmaker UI** (reboots once into the stock UI, e.g. for calibration, Wi-Fi or firmware updates).
- Error page when Klipper is down, with “restart firmware”.

## Installation

Requires SSH access to the U1 (with the paxx12 firmware, enable it at `http://<printer>/firmware-config/`; user `root`).

```bash
ssh root@<u1-ip>
curl -fsSL https://github.com/Codegulasch/printdock-screen/releases/latest/download/install.sh | sh
```

Without internet on the printer: copy `printdock-screen-u1.tar.gz` and `install.sh` from the release to the printer (`scp`) and run `sh install.sh printdock-screen-u1.tar.gz`. Then reboot the printer.

What it does:
- Program in `/userdata/printdock-screen/`, hook in `/etc/hooks/lmd.d/40-printdock-screen.sh`.
- At boot the hook bind-mounts PrintDock Screen over `/usr/bin/gui` (like HelixScreen), so Snapmaker's `lmd` starts and supervises it like the stock UI and restarts it after a crash. The firmware itself is not modified.
- Wi-Fi keeps using the stock UI's configuration (`/oem/printer_data/gui/wpa_supplicant.conf`).
- **HelixScreen** stays installed; PrintDock Screen takes precedence while installed.
- Creates `/oem/.debug` if missing, so the hook survives a reboot (same as HelixScreen).
- After a **U1 firmware update**, simply run the installer again.

**Back to the stock UI:** *Einstellungen → Snapmaker-Oberfläche* (not while printing) reboots the printer once into the stock UI; the next reboot brings PrintDock Screen back. Via SSH: `/userdata/printdock-screen/printdock-screen.sh snapmaker`. Turn off permanently: `printdock-screen.sh aus` + reboot (`an` turns it back on).

**Uninstall:** `sh /userdata/printdock-screen/uninstall.sh` (add `--behalten` to keep the settings), then reboot. If HelixScreen is installed, it comes back.

## Configuration

`/userdata/printdock-screen/config.json` – created on first start: `moonraker`, `display` (`auto`/`drm`/`fb`), `rotation`, `brightness`, `accent` (accent colour, `#RRGGBB`), `sleep_min`, `light_on`/`light_off` (G-code; empty hides the light button), `preheat_pla`, `preheat_petg`. Restart after changes: `/userdata/printdock-screen/printdock-screen.sh neustart`.

## Troubleshooting

- Log: `/userdata/printdock-screen/logs/screen.log`
- Raw printer data (filament, RFID, tool): `/userdata/printdock-screen/logs/objekte.json`
- Wi-Fi: the log has a `wlan: …` line every 10 minutes and on every change.
- Status / log tail: `printdock-screen.sh status`, `printdock-screen.sh log`; raw touch events: `printdock-screen --touchtest` (while PrintDock Screen is off).

## Building

```bash
pip install ziglang==0.13.0.post1 pillow   # Zig is the aarch64 cross compiler (musl, static)
make dist     # build/printdock-screen-u1.tar.gz + build/install.sh
make shots    # simulator: screenshots of all pages in docs/bilder/
```

The Makefile fetches LVGL and cJSON into `third_party/`. A `v*` tag makes GitHub Actions build the package and attach it to the release.

C with [LVGL 9](https://lvgl.io), own DRM driver without libdrm, evdev touch, Moonraker over HTTP. Fonts are embedded – see [THIRD_PARTY.md](THIRD_PARTY.md).

## License

MIT – see [LICENSE](LICENSE). Exception: `install/klipper-fix/exclude_object.py` comes from Klipper (GPL-3.0) with fixes from [U1 Fix Pack](https://github.com/DesignMaster-Solutions/u1-fixpack) by Alan de Bortolo.
