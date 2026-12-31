# NEU 2.0 (da_Chris86 27.12.2026 10:46): App über das PS-Menü geschlossen -> von vorn, bleibt sie zu -> Hintergrund beendet sich.
# PC-Vorschau mit VORSCHAU_APP_PROZESS=<Datei> (Prozess-Nummer der App, 0 = zu, -1 = unklar) und VORSCHAU_APP_ZU_MS=4000; Testbaum root9, nie gelöscht.
# Aufruf: test_app_zu.py <Datei> <http://127.0.0.1:Port>
import json, re, sys, time, urllib.request
D, B = sys.argv[1], sys.argv[2]
def get(p, t=10):
    with urllib.request.urlopen(B + p, timeout=t) as r: return r.status, r.read()
K = re.search(rb'name="k" content="([^"]*)"', get("/")[1]).group(1).decode()
def zustand():
    st, d = get("/zustand?v=0&k=" + K); return json.loads(d) if st == 200 else None
def befehl(o):
    r = urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(r, timeout=10) as x: return x.status
def app(n): open(D, "w").write(str(n))
leben = [True]
def warte(f, s=10, tv=True):
    bis = time.time() + s; z = None
    while time.time() < bis:
        if tv: befehl({"b": "tv"})
        z = zustand()
        if z and f(z): return z
        time.sleep(0.2)
    return z
FEHL = 0
def pruefe(b, t):
    global FEHL; print(("OK   " if b else "FEHLT ") + t); FEHL += not b
def seite(z): return z["tv"]["s"] if z else "?"
def liste_oeffnen():
    befehl({"b": "nachschauen"}); warte(lambda z: seite(z) == "nachher", 60)
    befehl({"b": "auswahl"}); return warte(lambda z: seite(z) == "liste")
def tot():
    try: get("/", 2); return False
    except Exception: return True
app(100); warte(lambda z: False, 2.5)
z = liste_oeffnen(); pruefe(seite(z) == "liste", "Liste offen")
fg = z.get("fg", z.get("such", 0))
for i, c in enumerate(z["wahl"]):   # irgendeinen freien Eintrag anhaken
    befehl({"b": "wahl", "fg": z.get("fg", -1), "i": i}); z2 = warte(lambda q: "1" in q["wahl"], 1)
    if "1" in z2["wahl"]: break
pruefe("1" in z2["wahl"], "ein Eintrag angehakt")
# 1. läuft weiter, solange es unklar ist (Ruhemodus: Prozess bleibt; -1: nicht lesbar)
app(-1); time.sleep(6); z = zustand(); pruefe(seite(z) == "liste" and "1" in z["wahl"], "unklar (-1), kein Lebenszeichen: nichts verändert")
app(100); warte(lambda z: False, 1.5); z = zustand(); pruefe(seite(z) == "liste", "Ruhemodus vorbei, derselbe Prozess: gleiche Stelle")
# 2. sofort wieder geöffnet (anderer Prozess, dazwischen nie "zu" gesehen)
app(101); z = warte(lambda z: seite(z) == "start", 5); pruefe(seite(z) == "start" and "1" not in z.get("wahl", ""), "gleich neu geöffnet: Startseite, nichts angehakt")
# 3. geschlossen und nach 2 s wieder geöffnet (die Startseite darf bis 5 s brauchen: im Gesamttest mit 49 Gruppen zugleich kam sie am 27.12.2026 16:41 einmal
#    nach mehr als 2 s; die Ende-Zeit ist 6 s)
z = liste_oeffnen(); pruefe(seite(z) == "liste" and "1" not in z["wahl"], "Liste wieder offen, nach dem neuen Nachschauen nichts angehakt")
app(0); time.sleep(2); z = warte(lambda z: seite(z) == "start", 3); pruefe(seite(z) == "start", "geschlossen: Startseite"); app(102)
z = warte(lambda z: False, 6); pruefe(seite(z) == "start" and not tot(), "wieder geöffnet: Startseite, läuft weiter (über die Ende-Zeit hinaus)")
# 4. während des Nachschauens geschlossen
befehl({"b": "nachschauen"}); time.sleep(0.1); app(0); z = warte(lambda z: seite(z) == "start", 6, tv=False); pruefe(seite(z) == "start", "während des Nachschauens geschlossen: abgebrochen, Startseite")
app(103); warte(lambda z: False, 1.5)
# 5. Seite Sichern & Zurückholen offen
z = liste_oeffnen(); befehl({"b": "taste", "t": "DREIECK"}); time.sleep(0.5); app(0); z = warte(lambda z: seite(z) == "start" and not (z.get("dialog") or z["tv"].get("si")), 6, tv=False)
pruefe(seite(z) == "start", "aus einer Unterseite geschlossen: Startseite")
app(104); warte(lambda z: False, 1.5)
# 5b. Rückfrage vor dem Löschen offen (Testmodus aus - es wird nie Ja gesagt): mit "Zurück" beantwortet, nichts gelöscht
z = liste_oeffnen(); n = len(z["wahl"])
if z.get("testmodus"): befehl({"b": "testmodus"}); z = warte(lambda q: not q.get("testmodus"), 3)
for i in range(n):
    befehl({"b": "wahl", "fg": z.get("fg", -1), "i": i}); z = warte(lambda q: "1" in q["wahl"], 0.6)
    if "1" in z["wahl"]: break
befehl({"b": "taste", "t": "QUADRAT"}); z = warte(lambda q: seite(q) in ("best", "frage"), 8)
pruefe(seite(z) in ("best", "frage"), "Rückfrage vor dem Löschen offen (%s)" % seite(z))
app(0); z = warte(lambda q: seite(q) == "start", 8, tv=False); pruefe(seite(z) == "start", "Rückfrage offen, App geschlossen: Startseite")
app(105); z = liste_oeffnen(); pruefe(len(z["wahl"]) == n, "nichts gelöscht (%d Einträge wie vorher)" % len(z["wahl"])); app(0)
# 6. bleibt zu -> beendet sich ganz
t0 = time.time(); ende = False
while time.time() - t0 < 12 and not ende: ende = tot(); time.sleep(0.3)
pruefe(ende, "bleibt zu: PS5 Cleanup beendet sich (nach %.1f s)" % (time.time() - t0))
print("ZUSAMMEN:", FEHL, "Fehler"); sys.exit(FEHL != 0)
