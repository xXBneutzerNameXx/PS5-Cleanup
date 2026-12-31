# PS5 Cleanup - die App (Ordner PSCL00001, echte Fassung, Medien) als ZIP fuer Selbst-Kopierer packen.
# Aufruf: python app_zip.py   -> app/ausgabe/PS5Cleanup_App_<Version>.zip (Dateirechte 0777 im ZIP, falls das Entpackprogramm sie uebernimmt)
# NEU 1.4-2.0 (da_Chris86 25.11.2026): die ELF kommt mit in den Ordner (PSCL00001/ps5cleanup.elf, fester Name) - die App startet sie selbst
import os, sys, zipfile
H = os.path.dirname(os.path.abspath(__file__))
K = os.path.abspath(os.path.join(H, ".."))
# NEU 2.0 (da_Chris86 23.12.2026 21:36): die App kommt als Grafikchip-Fassung (wie start/bauen_release.sh, APP_GPU=0 = Prozessor)
Q = os.path.join(K, "ausgabe", "kachel_echt" + ("_gpu" if os.environ.get("APP_GPU", "1") == "1" else ""), "PSCL00001")
import re
# NEU 1.6 (Codex 614): Version aus app.c (VERSION_NUMMER) statt fest - sonst packte der Packer nach einem Versionswechsel die alte ELF ein
_V = [m for m in re.findall(r'^#define VERSION_HAUPT "([0-9.]+)"', open(os.path.join(K, "app.c"), encoding="utf-8").read(), re.M)]
if len(_V) != 1: sys.exit("Fehler: Versionsnummer in app.c nicht eindeutig")
VER = _V[0]
Z = os.path.join(K, "ausgabe", "PS5Cleanup_App_" + VER + ".zip")
# NEU 1.6 (07.12.2026: in der 1.6-ZIP stand noch "PS5 Cleanup 1.5" und "ps5cleanup_v1.5.elf"): Version wird eingesetzt
LIES = open(os.path.join(H, "app_zip_liesmich.txt"), encoding="utf-8").read().replace("{VERSION}", VER)
if re.search(r"\b[0-9]+\.[0-9]+\b|\{VERSION\}", LIES.replace(VER, "")): sys.exit("Fehler: LIESMICH nennt eine feste Versionsnummer")
if not os.path.isdir(Q): sys.exit("Fehler: " + Q + " fehlt - erst bauen (bauen_app.sh)")
# NEU 1.6 (Prüfung 630): die Markierung muss Kennung und genau diese Version tragen (wie die ELF sie schreibt) - sonst hält eine ältere ELF
# die kopierte App für älter und überschreibt sie
import hashlib
_M = open(os.path.join(Q, ".ps5cleanup_app"), encoding="utf-8").read()
_AK = hashlib.sha256(open(os.path.join(Q, "eboot.bin"), "rb").read()).hexdigest()[:16]
if _M != "PS5CLEANUP-APP %s v%s\n" % (_AK, VER): sys.exit("Fehler: Markierung der App passt nicht: %r" % _M)
ELF = os.path.join(K, "..", "start", "ausgabe", "ps5cleanup_v" + VER + ".elf")
if not os.path.isfile(ELF): sys.exit("Fehler: " + ELF + " fehlt - erst die ELF bauen")
ELF_DATEN = open(ELF, "rb").read()
if ELF_DATEN[:4] != b"\x7fELF": sys.exit("Fehler: " + ELF + " ist keine ELF")
if _M.encode("utf-8") not in ELF_DATEN: sys.exit("Fehler: die ELF bringt eine andere App mit (Markierung fehlt in der ELF) - App und ELF zusammen bauen")   # Prüfung 631
B = os.path.dirname(Q)
def rel(p): return os.path.relpath(p, B).replace(os.sep, "/")
with zipfile.ZipFile(Z, "w", zipfile.ZIP_DEFLATED) as z:
    for w, ds, fs in os.walk(Q):
        for d in sorted(ds):
            i = zipfile.ZipInfo(rel(os.path.join(w, d)) + "/"); i.external_attr = (0o40777 << 16) | 0x10; z.writestr(i, b"")
        for f in sorted(fs):
            p = os.path.join(w, f); i = zipfile.ZipInfo(rel(p)); i.external_attr = 0o100777 << 16; i.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(i, open(p, "rb").read())
    i = zipfile.ZipInfo("PSCL00001/ps5cleanup.elf"); i.external_attr = 0o100777 << 16; i.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(i, ELF_DATEN)
    i = zipfile.ZipInfo("LIESMICH.txt"); i.external_attr = 0o100644 << 16; z.writestr(i, LIES.encode("utf-8"))
print("OK", Z, os.path.getsize(Z), "Byte")
