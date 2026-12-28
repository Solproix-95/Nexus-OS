# Prepara i caratteri di Nexus OS da quelli dell'app: dai file "variabili" ricava i pesi che servono (piu' leggeri da caricare).
# Uso: python3 0-caratteri.py <cartella Nexus_code>
import sys, os
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
n = sys.argv[1]; qui = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "caratteri")
def fai(origine, assi, nome):
    f = TTFont(origine)
    if "fvar" in f: f = instancer.instantiateVariableFont(f, {a.axisTag: assi.get(a.axisTag, a.defaultValue) for a in f["fvar"].axes})
    f.flavor = None; f.save(os.path.join(qui, nome)); print(nome, os.path.getsize(os.path.join(qui, nome)), len(f.getBestCmap()))
A = f"{n}/nexus/static/font/"
fai(A + "Geist_wght_.ttf", {"wght": 400}, "sans.ttf")
fai(A + "Geist_wght_.ttf", {"wght": 550}, "medio.ttf")
fai(A + "Geist_wght_.ttf", {"wght": 700}, "forte.ttf")
fai(A + "BricolageGrotesque_opsz_wdth_wght_.ttf", {"wght": 800, "opsz": 48}, "titoli.ttf")
fai(A + "InstrumentSerif-Italic.ttf", {}, "serif.ttf")
fai(A + "SourceCodePro_wght_.ttf", {"wght": 400}, "mono.ttf")
fai(A + "OpenSans_wdth_wght_.ttf", {"wght": 400}, "riserva.ttf")
