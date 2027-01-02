# PS5 Cleanup 2.0 - Abgleich 1.9 <-> 2.0 (lauf_abgleich19.sh): beide Ausgaben von test_abgleich19 nebeneinander, Datei fuer Datei des Testbaums.
#   python3 -I abgleich19_vergleich.py <wurzel> <ausgabe_1.9> <ausgabe_2.0> <gewollt.txt>
# Einheit ist jede Datei (und jeder leere Ordner) des Testbaums - so passen 1.9 und 2.0 zusammen, auch wenn eine Fassung einen Eintrag
# anders zuschneidet (2.0: jede Aufnahme ein eigener Eintrag). Je Datei verglichen:
#   ERKENNUNG  angeboten oder nicht          ZUORDNUNG  Bereich, Titel-Kennung, Block
#   SPERRE     Ampel, gesperrt + Grund       BILD       Kachelbild (Testregel), Vorschaubild
#   TEXT       Zeile in der Auswahl          HAKEN      welche Dateien ein Haken auf ihrem Eintrag loescht
#   BLOCK      welche Dateien der Haken auf dem Kopf eines gleichnamigen Blocks loescht (Bloecke nur in einer Fassung: BLOCK nur 1.9/2.0)
# Gleiche Abweichungen mehrerer Dateien stehen als EINE Zeile da (Beispieldatei + Anzahl). Jede Zeile ist entweder in gewollt.txt
# begruendet (Klasse TAB regulaerer Ausdruck auf die Zeile TAB Begruendung) oder ein FAIL. Eine Regel ohne Treffer steht als INFO da
# (z. B. eine Behebung, die erst im Arbeitsstand ist) - so bleibt die Datei aufraeumbar.
import os, re, sys
W, F19, F20, GW = sys.argv[1:5]
einheiten = []
for d, ds, fs in os.walk(W):
    r = d[len(W):] or "/"
    for f in fs: einheiten.append(r.rstrip("/") + "/" + f)
    if not ds and not fs: einheiten.append(r)
einheiten.sort(); einheiten_s = set(einheiten)
def unter(p): return [e for e in einheiten if e == p or e.startswith(p.rstrip("/") + "/")]
def lies(fn):
    E, H, B = {}, {}, {}
    for z in open(fn, encoding="utf-8", errors="replace"):
        t = z.rstrip("\n").split("\t")
        if t[0] == "E": E[t[1]] = dict(x.split("=", 1) for x in t[2:])
        elif t[0] == "H": H[t[1]] = t[-1]
        elif t[0] == "B": B[(t[1], t[2])] = t[-1]
    return E, H, B
def weg_dateien(w):
    if w == "gesperrt": return "gesperrt"
    w = w[4:] if w.startswith("weg=") else w
    if w == "-" or w.startswith("ABBRUCH"): return w
    s = set()
    for p in w.split(" ; "):
        if p.startswith("BUCH:"): s.add(p)   # andere Buchung der Simulation - wörtlich
        elif p.startswith("SONY-SPIELSTAND:"): s.update(unter(p[16:]))   # Spielstand samt Eintrag in Sonys Liste
        elif p.startswith("SONY-MEDIUM:"):   # Aufnahme ueber Sonys Loeschdienst - was die Simulation (zugriff_sim.c) dabei als weg fuehrt
            v = p[12:]; b = v.rsplit("/", 1)[-1]; st = v[:len(v) - len(b)] + (b.rsplit(".", 1)[0] if "." in b else b)
            s.update(e for e in (v, st + ".meta", st + ".dat", "/user/av_contents/thumbnails/" + v[18:] + ".jxr") if e in einheiten_s)
        elif not p.endswith(" (leer)"): s.update(unter(p))
    return frozenset(s)
def kurz(s, n=6):   # Dateiliste kurz: die ersten n, dann Anzahl
    s = sorted(s); return ", ".join(s[:n]) + (f" (+{len(s) - n} weitere)" if len(s) > n else "")
def zuordnen(E):   # Datei -> Schluessel des Eintrags (mehrere: alle, mit " | ")
    z = {}
    for k in E:
        for p in k.split(" + "):
            for e in unter(p): z.setdefault(e, []).append(k)
    return {e: " | ".join(sorted(v)) for e, v in z.items()}
E19, H19, B19 = lies(F19); E20, H20, B20 = lies(F20)
Z19, Z20 = zuordnen(E19), zuordnen(E20)
FELDER = {"ZUORDNUNG": ("kat", "kennung", "block"), "SPERRE": ("ampel", "gesperrt", "sperre", "folge"), "BILD": ("bild", "vorschau"), "TEXT": ("zeile",)}
gruppen = {}   # (Klasse, Text 1.9, Text 2.0) -> Dateien
def merk(kl, a, b, e): gruppen.setdefault((kl, a, b), []).append(e)
def wert(E, k, fs): return "nicht angeboten" if k is None else " ".join(f"{f}={E[k].get(f, '?')}" for f in fs) if " | " not in k else "MEHRERE EINTRAEGE: " + k
_wc = {}
def weg_c(v, H, k):   # Haken-Ergebnis je Eintrag nur einmal in Dateien umrechnen
    if (v, k) not in _wc: _wc[(v, k)] = weg_dateien(H.get(k, "-"))
    return _wc[(v, k)]
def weg_vgl(kl, w19, w20, e):
    if w19 == w20: return
    if isinstance(w19, frozenset) and isinstance(w20, frozenset):
        merk(kl, "loescht zusaetzlich: " + (kurz(w19 - w20) or "-"), "loescht zusaetzlich: " + (kurz(w20 - w19) or "-"), e)
    else: merk(kl, w19 if isinstance(w19, str) else kurz(w19), w20 if isinstance(w20, str) else kurz(w20), e)
for e in einheiten:
    k19, k20 = Z19.get(e), Z20.get(e)
    if k19 is None and k20 is None: continue
    if (k19 is None) != (k20 is None):
        merk("ERKENNUNG", "angeboten" if k19 else "nicht angeboten", "angeboten" if k20 else "nicht angeboten", e); continue
    for kl, fs in FELDER.items():
        a, b = wert(E19, k19, fs), wert(E20, k20, fs)
        if a != b: merk(kl, a, b, e)
    w19, w20 = weg_c("19", H19, k19), weg_c("20", H20, k20)
    weg_vgl("HAKEN", w19, w20, e)
for b in sorted(set(B19) | set(B20)):
    n = f"Block {b[0]}/{b[1]}"
    if b not in B19: merk("BLOCK", "kein solcher Block", f"Block da ({b[1]}), Haken loescht: " + kurz(weg_dateien(B20[b]), 3), n)
    elif b not in B20: merk("BLOCK", f"Block da ({b[1]}), Haken loescht: " + kurz(weg_dateien(B19[b]), 3), "kein solcher Block", n)
    else: weg_vgl("BLOCK", weg_dateien(B19[b]), weg_dateien(B20[b]), n)
regeln = []
for z in open(GW, encoding="utf-8"):
    z = z.rstrip("\n")
    if not z.strip() or z.startswith("#"): continue
    t = z.split("\t")
    if len(t) < 3: print(f"FAIL gewollt.txt: Zeile ohne Klasse/Ausdruck/Begruendung: {z}"); regeln.append(None); continue
    regeln.append([t[0], re.compile(t[1]), t[2], 0])
REIHE = ["ERKENNUNG", "ZUORDNUNG", "HAKEN", "BLOCK", "SPERRE", "BILD", "TEXT"]
fehler = sum(1 for r in regeln if r is None); gewollt = 0
print(f"INFO Testbaum: {len(einheiten)} Dateien/leere Ordner; 1.9: {len(E19)} Eintraege, 2.0: {len(E20)} Eintraege")
for kl in REIHE:
    for (k, a, b), fs in sorted(gruppen.items()):
        if k != kl: continue
        zeile = f"{kl} | {fs[0]}" + (f" (+{len(fs) - 1} weitere)" if len(fs) > 1 else "") + f" | 1.9: {a} | 2.0: {b}"
        r = next((r for r in regeln if r and r[0] == kl and r[1].search(zeile)), None)
        if r: r[3] += 1; gewollt += 1; print(f"GEWOLLT {zeile}\n        Grund: {r[2]}")
        else: fehler += 1; print(f"FAIL ABWEICHUNG {zeile}")
for r in regeln:
    if r and r[3] == 0: print(f"INFO gewollt.txt: Regel ohne Treffer (bei diesem Stand keine solche Abweichung): {r[0]} {r[1].pattern}")
gleich = sum(1 for e in einheiten if e in Z19 or e in Z20)
print(f"OK   {gleich} angebotene Dateien verglichen, {gewollt} gewollte Abweichung(en), {fehler} offen")
print(f"FEHLERZAHL {fehler}")
sys.exit(1 if fehler else 0)
