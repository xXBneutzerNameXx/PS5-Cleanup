# NEU 1.9 (Prüfung 733 P2-2, 23.12.2026): Firmware über der höchsten selbst geprüften (14.xx) oder nicht lesbar - der Testmodus bleibt an,
# Löschen und Alles bereinigen starten nicht; Gegenprobe mit 13.60: Testmodus lässt sich ausschalten, Löschen öffnet die Rückfrage.
# Nicht hier: Deinstallieren (gibt es nur in der App mit Kachel, nicht in der PC-Vorschau), Zurückholen und Sicherung löschen (brauchen eine
# Sicherung) - diese Wege sperrt dieselbe Prüfung testmodus/fw_ungeprueft in app.c. Die PC-Vorschau löscht nie selbst (Simulation).
import json, re, sys, time, urllib.request
B, FW = sys.argv[1], sys.argv[2]   # FW "leer" = Firmware nicht lesbar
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
def protokoll():
    st, d = get("/protokoll?k=" + K)
    try: return "\n".join(json.loads(d).get("z", []))
    except Exception: return d.decode("utf-8", "replace")
OK = 0; FEHL = 0
def pruefe(b, t):
    global OK, FEHL
    print(("OK   " if b else "FEHLT ") + FW + ": " + t); OK += bool(b); FEHL += (not b)
befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 60)
pruefe(z["tv"]["s"] == "nachher", "Nachschauen fertig")
pruefe(z.get("testmodus") is True, "Testmodus ist beim Start an")
befehl({"b": "testmodus"}); time.sleep(1.0); z = zustand()
t = protokoll()
if FW.startswith("14") or FW == "leer":
    pruefe(z.get("testmodus") is True, "Testmodus bleibt an")
    pruefe("Testmodus bleibt an" in t, "Protokoll: Testmodus bleibt an")
    pruefe(("ist neuer als die höchste selbst geprüfte" if FW != "leer" else "Firmware nicht lesbar") in t, "Protokoll: Hinweis auf die ungeprüfte Firmware")
    befehl({"b": "auswahl"}); z = warte_auf(lambda z: z["tv"]["s"] == "liste")
    w = z["wahl"]; sp = z.get("sperr", "0" * len(w)); i = next(i for i in range(len(w)) if sp[i] == "0")
    befehl({"b": "wahl", "fg": z["fg"], "i": i}); z = warte_auf(lambda z: z["wahl"][i] == "1")
    befehl({"b": "auswahl_loeschen", "fg": z["fg"]}); time.sleep(1.5); z = zustand()
    pruefe(z["tv"]["s"] != "best" and not z.get("frage"), "Löschen startet nicht")
    befehl({"b": "komplett", "fg": z["fg"]}); time.sleep(1.5); z = zustand()
    pruefe(z["tv"]["s"] != "best" and not z.get("frage"), "Alles bereinigen startet nicht")
else:
    pruefe(z.get("testmodus") is False, "Testmodus lässt sich ausschalten")
    pruefe("ist neuer als die höchste selbst geprüfte" not in t, "kein Hinweis auf eine ungeprüfte Firmware")
    befehl({"b": "auswahl"}); z = warte_auf(lambda z: z["tv"]["s"] == "liste")   # Prüfung 735 P3-1: Gegenprobe - hier öffnet Löschen die Rückfrage
    w = z["wahl"]; sp = z.get("sperr", "0" * len(w)); i = next(i for i in range(len(w)) if sp[i] == "0")
    befehl({"b": "wahl", "fg": z["fg"], "i": i}); z = warte_auf(lambda z: z["wahl"][i] == "1")
    befehl({"b": "auswahl_loeschen", "fg": z["fg"]}); z = warte_auf(lambda z: z["tv"]["s"] == "best" or z.get("frage"), 10)
    pruefe(z["tv"]["s"] == "best" or bool(z.get("frage")), "Löschen öffnet die Rückfrage")
print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK))
sys.exit(1 if FEHL else 0)
