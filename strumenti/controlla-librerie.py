# Controlla che ogni programma del sistema trovi le sue librerie. Uso: controlla-librerie.py <radice>
import os, subprocess, sys
r = sys.argv[1]; ci = set(); ha = {}
for d, _, ff in os.walk(r):
    if "/lib/modules" in d or "/firmware" in d: continue
    for f in ff:
        p = os.path.join(d, f)
        if ".so" in f: ci.add(f)
        if os.path.islink(p) or not os.path.isfile(p): continue
        with open(p, "rb") as h:
            if h.read(4) != b"\x7fELF": continue
        o = subprocess.run(["readelf", "-d", p], capture_output=True, text=True).stdout
        ha[p] = [l.split("[")[1].split("]")[0] for l in o.splitlines() if "(NEEDED)" in l]
male = {}
for p, v in ha.items():
    for l in v:
        if l not in ci: male.setdefault(l, []).append(p[len(r):])
for l, v in sorted(male.items()): print("MANCA", l, "per", ", ".join(v[:4]))
