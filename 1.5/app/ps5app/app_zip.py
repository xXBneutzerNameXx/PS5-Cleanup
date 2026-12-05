# PS5 Cleanup 1.5 - die App (Ordner PSCL00001, echte Fassung, Medien) als ZIP fuer Selbst-Kopierer packen.
# Aufruf: python app_zip.py   -> app/ausgabe/PS5Cleanup_App_1.5.zip (Dateirechte 0777 im ZIP, falls das Entpackprogramm sie uebernimmt)
# NEU 1.4-2.0 (da_Chris86 25.11.2026): die ELF kommt mit in den Ordner (PSCL00001/ps5cleanup.elf, fester Name) - die App startet sie selbst
import os, sys, zipfile
H = os.path.dirname(os.path.abspath(__file__))
K = os.path.abspath(os.path.join(H, ".."))
Q = os.path.join(K, "ausgabe", "kachel_echt", "PSCL00001")
Z = os.path.join(K, "ausgabe", "PS5Cleanup_App_1.5.zip")
LIES = open(os.path.join(H, "app_zip_liesmich.txt"), encoding="utf-8").read()
if not os.path.isdir(Q): sys.exit("Fehler: " + Q + " fehlt - erst bauen (bauen_app.sh)")
ELF = os.path.join(K, "..", "start", "ausgabe", "ps5cleanup_v1.5.elf")
if not os.path.isfile(ELF): sys.exit("Fehler: " + ELF + " fehlt - erst die ELF bauen")
ELF_DATEN = open(ELF, "rb").read()
if ELF_DATEN[:4] != b"\x7fELF": sys.exit("Fehler: " + ELF + " ist keine ELF")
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
