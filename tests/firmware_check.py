# Prüft, ob die U1-Firmware jeden Befehl und jedes Statusfeld kennt, das der Screen benutzt.
#   git clone --depth 1 https://github.com/Snapmaker/u1-klipper /pfad
#   python3 tests/firmware_check.py /pfad
import glob, os, re, sys
fw = sys.argv[1]
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
src = "".join(open(f, encoding="utf-8").read() for f in glob.glob(here + "/*.c") + glob.glob(here + "/*.inc"))
py = "".join(open(f, encoding="utf-8", errors="ignore").read() for f in glob.glob(fw + "/klippy/**/*.py", recursive=True))
cfg = "".join(open(f, encoding="utf-8", errors="ignore").read() for f in glob.glob(fw + "/lava/*.cfg"))
known = set(re.findall(r"""register(?:_mux)?_command\(\s*['"]([A-Z0-9_]+)['"]""", py)) | {m.upper() for m in re.findall(r"^\[gcode_macro (\w+)\]", cfg, re.M)}
known |= set(re.findall(r"""['"]([A-Z][A-Z0-9_]{2,})['"]""", py)) | set(re.findall(r"\bcmd_([A-Z][A-Z0-9_]+)", py))
known |= {"PICK_EXTRUDER", "PARK_EXTRUDER"} if "PARK_{}" in py else set()
used = set()
for s in re.findall(r'"((?:[^"\\]|\\.)*)"', src):
    for line in s.split("\\n"):
        m = re.match(r"([A-Z][A-Z0-9]*_[A-Z0-9_]+)(?: |$)(?=[A-Z_0-9%{]*=|$|[A-Z])", line)
        if m and " " in line or m and line == m.group(1): used.add(m.group(1))
# nur, was wirklich als Befehl abgeschickt wird
cmds = set()
for call in re.findall(r"mr_gcode(?:_tag)?\((.*?)\);", src, re.S):
    for s in re.findall(r'"((?:[^"\\]|\\.)*)"', call):
        for line in s.split("\\n"):
            m = re.match(r"\s*([A-Z]\w+)", line)
            if m: cmds.add(m.group(1))
cmds |= {c for c in used if c in known}
bad = sorted(c for c in cmds if c not in known and not re.fullmatch(r"[GMT]\d*", c))
print(f"{len(cmds)} Befehle geprüft: {', '.join(sorted(cmds))}")
fields = ["switch_count", "last_maintenance_count", "retry_count", "error_count", "nozzle_volume_type", "extruder_map_table", "calibration_valid", "auto_enable", "pl_env_valid"]
miss = [f for f in fields if f not in py]
if bad or miss: print("FEHLT in dieser Firmware:", bad + miss); sys.exit(1)
print("Alles bekannt.")
