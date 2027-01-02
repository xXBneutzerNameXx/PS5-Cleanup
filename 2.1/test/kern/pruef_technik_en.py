#!/usr/bin/env python3
"""PS5 Cleanup 2.1 (31.12.2026, #3586): Im englischen Protokoll standen technische Antworten auf Deutsch. Hier: jede Antwort und jede Schritt-Angabe der
Zugriffsschicht (kern/zugriff_*.c) wird mit der Tabelle kern/technik_en.h übersetzt - danach darf kein deutsches Wort mehr darin stehen.
Aufruf: pruef_technik_en.py <Projektordner>"""
import glob, io, re, sys
W = sys.argv[1]
def lies(p): return io.open(p, encoding="utf-8").read()
def c(s): return s.replace('\\"', '"').replace("\\\\", "\\")
TAB = [(c(a), c(b)) for a, b in re.findall(r'\{ "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)" \}', lies(W + "/kern/technik_en.h"))]
WORTE = set("""der die das den dem des ein eine einer eines einem nicht nichts kein keine keiner ist sind war wurde wird und oder auf im am beim mit ohne noch schon nur aber erst nach vor von zu zum zur
aus bei als wie für über unter ordner datei dateien ziel weg rechte besitzer liste spiel spiele kachel lesbar erlaubt da fassung löschen pruefen ansehen lesen entfernen wieder inzwischen gerade eben
schritt aufruf zuerst dann gelöscht tiefe namen teile knoten sperren privat privater fremder eingebunden einbindung stelle wiedergabe laufwerk sicherung kennung""".split())
quellen = sorted(glob.glob(W + "/kern/zugriff_*.c")); texte = set()
for q in quellen:
    if q.endswith(("zugriff_sim.c", "zugriff_mitschnitt.c")): continue
    s = re.sub(r"/\*.*?\*/", " ", lies(q), flags=re.S)
    texte |= {c(t) for t in re.findall(r'"([45]\d\d (?:[^"\\]|\\.)*)"', s)}
    for z in re.findall(r"(?:schritt|schritt_r|SCHRITT_FEHLER|ohne_versuch)\((.*)", s):
        texte |= {"[Schritt: x " + c(t) if t[:1] in " :(" else "[Schritt: " + c(t) for t in re.findall(r'"((?:[^"\\]|\\.)*)"', z) if re.search(r"[A-Za-zÄÖÜäöü]{3}", t) and not re.match(r"[45]\d\d ", t)}
texte = {t for t in texte if "Test:" not in t and "(Test)" not in t}
fehl = 0
def en(t):
    t = re.sub(r"%[-0-9.l*]*[duxXoz]+", "1", t).replace("%s", "NAME")
    for a, b in TAB: t = re.sub(r"(?<=[0-9])" + re.escape(a[1:]), b, t) if a[0] == "#" else t.replace(a, b)
    return t
for t in sorted(texte):
    e = en(t); r = re.sub(r"%[-0-9.l*]*[a-zA-Z]", " ", e)
    w = [x for x in re.findall(r"[A-Za-zÄÖÜäöüß]+", r) if re.search(r"[ÄÖÜäöüß]", x) or x.lower() in WORTE]
    if w: fehl += 1; print("FAIL technische Antwort noch deutsch (%s): %s  ->  %s" % (", ".join(w[:4]), t, e))
print("%s %d technische Antworten der Zugriffsschicht, %d noch deutsch (Tabelle %d Paare)" % ("OK  " if texte and not fehl else "FAIL", len(texte), fehl, len(TAB)))
sys.exit(1 if fehl or not texte else 0)
