# NEU 2.0 (Prüfung 748 P3-7, 26.12.2026) - Kopf wie test_kachel_befehle.py; eigentlicher Fall unten.
# (Prüfung 748 P3-14, 26.12.2026): die Browser-Befehle der Kacheln - "rt" (teil, drei, alles) und auf der Seite Sichern & Zurückholen
# "sp" (kk, kq) - samt Fall "Die Liste hat sich geändert". Prüft: ein Klick zählt nach der Kennung der Zeile/Kachel (falsche Kennung oder alter
# Listenstand -> abgelehnt, nichts angehakt; nur verrutscht -> die richtige Zeile), △ hakt alles Freie an und lässt einzeln Angehaktes stehen
# (P2-1), "rt" wirkt nicht unter der offenen Tafel Sichern & Zurückholen (P3-5). Testbaum root9, PC-Vorschau; es wird nie gelöscht.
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
def warte_auf(f, s=10):
    bis = time.time() + s
    while time.time() < bis:
        z = zustand()
        try:
            if z and f(z): return z
        except Exception: pass
        time.sleep(0.2)
    return zustand()
OK = 0; FEHL = 0
def pruefe(b, t):
    global OK, FEHL
    print(("OK   " if b else "FEHLT ") + t); OK += bool(b); FEHL += (not b)
def hinweis(z): return ((z or {}).get("hinweis") or (z or {}).get("tv", {}).get("hinweis") or {}).get("t", "") or ""
GEAEND = "Die Liste hat sich geändert"
def gew(z, e): return z["wahl"][e] == "1"
def ruhig(): time.sleep(1.5); return zustand()   # abgelehnter Befehl: kurz warten, dann darf sich nichts geändert haben
def hinweis_weg():   # der Hinweis eines früheren Falls darf den nächsten nicht vortäuschen
    warte_auf(lambda z: GEAEND not in hinweis(z), 12)
# Prüfung 748 P3-7: auf Russisch passt fj_s die Wortform im Namen an ("(3 файлов)" -> "(3 файла)") - der Klick mit diesem Namen muss gelten
befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 60)
befehl({"b": "rt", "a": "reiter", "r": 0}); z = warte_auf(lambda z: z["tv"]["s"] == "liste"); fg = z["fg"]
st, d = get("/liste?k=" + K); L = json.loads(d)
ID = next((t["id"] for t in L["reiter"][0]["t"] if "PPSA55555" in t["id"] or t["id"] == "PPSA55555"), None) or next(t["id"] for t in L["reiter"][0]["t"] if any(b.get("i") == "PPSA55555" for b in t.get("bl", [])))
befehl({"b": "rt", "a": "auf", "r": 0, "id": ID}); z = warte_auf(lambda z: z["tv"].get("ro") == ID and z["tv"].get("rtt"))
rows = z["tv"]["rtt"]; print([(r["e"], r["n"]) for r in rows])
i = next((i for i, r in enumerate(rows) if "3 файла" in r["n"]), -1)
pruefe(i >= 0, "Zeile mit angepasster Wortform \"3 файла\" vorhanden")
if i >= 0:
    befehl({"b": "rt", "a": "teil", "r": 0, "id": ID, "rb": -1, "fg": fg, "i": i, "n": rows[i]["n"], "e": rows[i]["e"]}); z = warte_auf(lambda z: z["wahl"][rows[i]["e"]] == "1", 5)
    pruefe(z["wahl"][rows[i]["e"]] == "1", "Klick auf \"%s\" gilt (angehakt)" % rows[i]["n"])
print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK))
sys.exit(1 if FEHL else 0)
