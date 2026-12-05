# NEU 1.3 (Hintergrundbetrieb): Befehl "pad" der TV-App am laufenden Programm (PC-Vorschau) - Halten ohne Puls = Loslassen, mit Puls = Bestätigen
import json, re, sys, time, urllib.request
B = sys.argv[1]
def get(p, t=10):
    with urllib.request.urlopen(B + p, timeout=t) as r: return r.status, r.read()
st, s = get("/"); K = re.search(rb'name="k" content="([^"]*)"', s).group(1).decode()
def zustand():
    st, d = get("/zustand?v=0&k=" + K)
    return json.loads(d) if st == 200 else None
def befehl(o):
    r = urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(r, timeout=10) as x: return x.status
def warte_auf(f, s=30):
    bis = time.time() + s
    while time.time() < bis:
        z = zustand()
        if z and f(z): return z
        time.sleep(0.2)
    return zustand()
OK = 0; FEHL = 0
def pruefe(b, t):
    global OK, FEHL
    print(("OK   " if b else "FAIL ") + t); OK += b; FEHL += (not b)
z = zustand(); print("Seite:", z["tv"]["s"], "testmodus", z.get("testmodus"))
befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 60)
pruefe(z["tv"]["s"] == "nachher", "Nachschauen fertig")
if z.get("testmodus"): befehl({"b": "testmodus"}); z = warte_auf(lambda z: not z.get("testmodus"))
befehl({"b": "auswahl"}); z = warte_auf(lambda z: z["tv"]["s"] == "liste")
w = z["wahl"]; sp = z.get("sperr", "0" * len(w)); i = next(i for i in range(len(w)) if sp[i] == "0")
befehl({"b": "wahl", "fg": z["fg"], "i": i}); z = warte_auf(lambda z: z["wahl"][i] == "1")
pruefe(z["wahl"][i] == "1", "ein Eintrag angehakt")
befehl({"b": "auswahl_loeschen", "fg": z["fg"]}); z = warte_auf(lambda z: z["tv"]["s"] == "best")
pruefe(z["tv"]["s"] == "best", "Seite Bestätigen")
NR = z["frage"]["nr"]   # Codex-Prüfung 372: jeder Druck nennt die Frage, zu der er gehört (wie die TV-App)
time.sleep(0.6)
befehl({"b": "pad", "t": "RECHTS", "ab": True, "nr": NR}); befehl({"b": "pad", "t": "RECHTS", "ab": False, "nr": NR})   # Fokus auf "Löschen"
time.sleep(0.3)
# 1. Halten ohne Puls: nach 400 ms gilt es als losgelassen
befehl({"b": "pad", "t": "X", "ab": True, "nr": NR}); t0 = time.time(); z1 = zustand()
while "xh" not in z1["tv"] and time.time() - t0 < 1.2:   # unter Last kann der Zustand etwas brauchen - so lange mit Puls halten (bleibt unter 2 s)
    befehl({"b": "pad", "t": "X", "halt": True, "nr": NR}); time.sleep(0.1); z1 = zustand()
pruefe("xh" in z1["tv"], "✕ auf Löschen: Halten beginnt (xh %s)" % z1["tv"].get("xh"))
time.sleep(2.5); z = zustand()
pruefe(z["tv"]["s"] == "best" and "xh" not in z["tv"], "ohne Puls nach 400 ms losgelassen - nichts bestätigt (Seite %s)" % z["tv"]["s"])
befehl({"b": "pad", "t": "X", "ab": False, "nr": NR})
# 2. (Codex-Prüfung 372) Druck und Puls zu einer anderen (alten) Frage: zählen nicht
time.sleep(0.5)
befehl({"b": "pad", "t": "X", "ab": True, "nr": NR - 1}); t0 = time.time()
while time.time() - t0 < 2.6:
    time.sleep(0.15); befehl({"b": "pad", "t": "X", "halt": True, "nr": NR - 1})
befehl({"b": "pad", "t": "X", "ab": False, "nr": NR - 1}); time.sleep(0.5); z = zustand()
pruefe(z["tv"]["s"] == "best" and "xh" not in z["tv"], "Druck mit der Nummer einer alten Frage: nichts gehalten, nichts bestätigt (Seite %s)" % z["tv"]["s"])
# 3. Puls zur richtigen Frage, aber ohne Nummer gedrückt (wie ein alter Befehl): zählt nicht
befehl({"b": "pad", "t": "X", "ab": True}); time.sleep(0.15); z = zustand()
pruefe("xh" not in z["tv"], "Druck ohne Fragennummer: kein Halten")
befehl({"b": "pad", "t": "X", "ab": False})
# 4. Halten mit Puls alle 150 ms: nach 2 s bestätigt
time.sleep(0.5)
befehl({"b": "pad", "t": "X", "ab": True, "nr": NR}); t0 = time.time()
while time.time() - t0 < 2.6:
    time.sleep(0.15); befehl({"b": "pad", "t": "X", "halt": True, "nr": NR})
befehl({"b": "pad", "t": "X", "ab": False, "nr": NR})
z = warte_auf(lambda z: z["tv"]["s"] != "best", 10)
pruefe(z["tv"]["s"] != "best", "mit Puls 2 s gehalten: bestätigt (Seite jetzt %s)" % z["tv"]["s"])
print("ERGEBNIS OK=%d FAIL=%d" % (OK, FEHL))
sys.exit(1 if FEHL else 0)
