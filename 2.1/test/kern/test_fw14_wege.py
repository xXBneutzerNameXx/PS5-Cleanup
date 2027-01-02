# NEU 1.9 (Prüfung 736 P3-6, 23.12.2026): die übrigen Wege der Firmware-Sperre - Tasten (△ auf der Startseite = Alles bereinigen,
# □ in der Liste = Auswahl löschen), Zurückholen auf der Seite "Sichern & Wiederherstellen" und "Sicherung löschen" in den Optionen.
# Auf 14.00 bzw. ohne lesbare Firmware darf keiner davon eine Rückfrage öffnen; Gegenprobe 13.60 (Testmodus aus): jeder öffnet sie -
# so ist belegt, dass der Test den Weg wirklich trifft. Im Testbaum liegt eine Sicherung (wie lauf_browser_tv.sh, Szene sichern).
# Nicht hier: Deinstallieren (nur in der App mit Kachel). Die PC-Vorschau löscht nie selbst (Simulation); keine Rückfrage wird beantwortet.
import json, re, sys, time, urllib.request
B, FW = sys.argv[1], sys.argv[2]
GESPERRT = FW.startswith("14") or FW == "leer"
def get(p, t=10):
    with urllib.request.urlopen(B + p, timeout=t) as r: return r.status, r.read()
st, s = get("/"); K = re.search(rb'name="k" content="([^"]*)"', s).group(1).decode()
def zustand():
    st, d = get("/zustand?v=0&k=" + K)
    return json.loads(d) if st == 200 else None
def befehl(o):
    r = urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(r, timeout=10) as x: return x.status
def warte_auf(f, s=20):
    bis = time.time() + s
    while time.time() < bis:
        z = zustand()
        if z and f(z): return z
        time.sleep(0.2)
    return zustand()
def protokoll():
    st, d = get("/protokoll?k=" + K)
    try: return json.loads(d).get("z", [])
    except Exception: return []
OK = 0; FEHL = 0
def pruefe(b, t):
    global OK, FEHL
    print(("OK   " if b else "FEHLT ") + FW + ": " + t); OK += bool(b); FEHL += (not b)
HINWEIS = "ist noch nicht geprüft"   # fw_hinweis() in app.c: "Firmware %s ist noch nicht geprüft – PS5 Cleanup schaut hier nur nach und sichert ..."
def hinweis(z): return ((z or {}).get("hinweis") or (z or {}).get("tv", {}).get("hinweis") or {}).get("t", "") or ""
def frage_offen(z): return bool(z["tv"].get("dialog")) or bool(z.get("frage")) or z["tv"]["s"] == "best"
def erwarte(name, z_vorher_prot):
    """nach einem Weg: gesperrt -> keine Rückfrage und der Firmware-Hinweis im Protokoll bzw. in der Leiste; sonst -> Rückfrage offen"""
    if GESPERRT:   # Prüfung 737 P3-3: auf den Hinweis dieses Wegs warten (nicht feste Zeit), dann darf keine Rückfrage offen sein
        z = warte_auf(lambda z: HINWEIS in hinweis(z) or frage_offen(z), 10)
        pruefe(HINWEIS in hinweis(z), name + ": Hinweis auf die ungeprüfte Firmware (%s)" % hinweis(z)[:80])
        time.sleep(1.0); z = zustand()
        pruefe(not frage_offen(z), name + ": keine Rückfrage")
        return z
    z = warte_auf(frage_offen, 10)
    pruefe(frage_offen(z), name + ": Rückfrage öffnet sich (Gegenprobe)")
    f = z.get("frage") or {}
    time.sleep(0.8)   # wie am Fernseher: kurz nach dem Erscheinen zählt keine Taste
    befehl({"b": "taste", "t": "KREIS", "nr": f.get("nr", -1)})   # Rückfrage mit ○ schließen - nichts beantworten
    z = warte_auf(lambda z: not frage_offen(z), 10)
    if frage_offen(z): print("   (Rückfrage noch offen:", json.dumps({k: v for k, v in z["tv"].items() if k not in ("chips", "nachher")}, ensure_ascii=False)[:600], "frage:", json.dumps(z.get("frage"), ensure_ascii=False)[:400], ")")
    return z
# --- Nachschauen, auf 13.60 den Testmodus ausschalten (dort erlaubt)
befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 60)
pruefe(z["tv"]["s"] == "nachher", "Nachschauen fertig")
if not GESPERRT:
    befehl({"b": "testmodus"}); z = warte_auf(lambda z: z.get("testmodus") is False, 5)
    pruefe(z.get("testmodus") is False, "Testmodus aus (Gegenprobe)")
# --- 1. △ auf der Startseite = Alles bereinigen
befehl({"b": "taste", "t": "DREIECK"}); z = erwarte("△ auf der Startseite (Alles bereinigen)", None)
# --- 2. □ in der Liste = Auswahl löschen
befehl({"b": "auswahl"}); z = warte_auf(lambda z: z["tv"]["s"] == "liste")
w = z["wahl"]; sp = z.get("sperr", "0" * len(w)); i = next(i for i in range(len(w)) if sp[i] == "0")
befehl({"b": "wahl", "fg": z["fg"], "i": i}); z = warte_auf(lambda z: z.get("wahl", "")[i:i + 1] == "1")
befehl({"b": "taste", "t": "QUADRAT"}); z = erwarte("□ in der Liste (Auswahl löschen)", None)
befehl({"b": "wahl", "fg": z["fg"], "i": i}); warte_auf(lambda z: z.get("wahl", "")[i:i + 1] == "0")   # Haken wieder weg (unter Last kommt der Zustand einmal ohne Liste: weiter warten)
# --- 3. Sicherung löschen (Optionen) - nur da, wenn eine Sicherung gefunden wurde
befehl({"b": "taste", "t": "OPTIONS"}); z = warte_auf(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 5)
opts = (z["tv"].get("optionen") or {}).get("z", [])
ix = next((n for n, o in enumerate(opts) if "Sicherung löschen" in o.get("t1", "")), -1)
pruefe(ix >= 0, "Optionen: \"Sicherung löschen\" ist da")
if ix >= 0:
    befehl({"b": "klick", "wo": "opt", "i": ix}); z = erwarte("Sicherung löschen", None)
if zustand()["tv"].get("opt"): befehl({"b": "taste", "t": "KREIS"}); time.sleep(0.5)
# --- 4. Zurückholen auf der Seite "Sichern & Wiederherstellen"
befehl({"b": "taste", "t": "OPTIONS"}); z = warte_auf(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 5)
opts = (z["tv"].get("optionen") or {}).get("z", [])
ix = next((n for n, o in enumerate(opts) if o.get("id") == 9), -1)
befehl({"b": "klick", "wo": "opt", "i": ix}); z = warte_auf(lambda z: z["tv"].get("si_offen"), 5)
# NEU 2.0 (neue Oberfläche 26.12.2026): die Seite zeigt Kacheln ("kac") statt der Zeilenliste - Titel-Kachel mit fehlendem Teil öffnen (✕),
# dann □ = ganze Kachel anhaken; angehakt = Zahl am Knopf "Zurückholen (n)"
def kac(z): return (z["tv"].get("sp") or {}).get("kac") or {}
befehl({"b": "sp", "a": "tab", "k": 1}); z = warte_auf(lambda z: (z["tv"].get("sp") or {}).get("tab") == 1 and (kac(z).get("z") or []), 10)
kc = kac(z); zl = kc.get("z", [])
j = next((n for n, r in enumerate(zl) if r.get("zu") == 1), -1)   # eine Kachel mit einem Eintrag, der auf der PS5 fehlt
pruefe(j >= 0, "Zurückholen: Sicherung mit fehlendem Eintrag geladen")
if j >= 0:
    befehl({"b": "sp", "a": "kk", "e": 0, "i": (kc.get("top") or 0) + j, "t": zl[j].get("t", ""), "x": zl[j].get("x", -1)}); z = warte_auf(lambda z: kac(z).get("e") == 1, 5)   # Prüfung 748 P3-6: mit Kennung
    befehl({"b": "sp", "a": "kq", "e": 1, "x": kac(z).get("fx", -1)}); z = warte_auf(lambda z: "(0)" not in ((z["tv"].get("sp") or {}).get("kn") or "(0)"), 5)
    pruefe("(0)" not in ((z["tv"].get("sp") or {}).get("kn") or "(0)"), "Zurückholen: Eintrag angehakt (%s)" % (z["tv"].get("sp") or {}).get("kn"))
    befehl({"b": "klick", "wo": "si", "i": 1})   # △ Zurückholen
    if GESPERRT:
        z = warte_auf(lambda z: HINWEIS in hinweis(z) or frage_offen(z), 10)
        pruefe(HINWEIS in hinweis(z), "Zurückholen: Hinweis auf die ungeprüfte Firmware (%s)" % hinweis(z)[:80])
        time.sleep(1.0); z = zustand()
        pruefe(not frage_offen(z) and not (z["tv"].get("sp") or {}).get("laden"), "Zurückholen: keine Rückfrage, nichts geladen")
    else:
        z = warte_auf(lambda z: frage_offen(z) or bool((z["tv"].get("sp") or {}).get("laden")), 10)
        pruefe(frage_offen(z) or bool((z["tv"].get("sp") or {}).get("laden")), "Zurückholen: startet (Gegenprobe)")
import os
def lies(p):
    try: return open(p, "rb").read()
    except Exception: return None
vorlage = lies(os.path.join(os.path.dirname(os.path.abspath(__file__)), "sicherung_vorschau.json"))
pruefe(vorlage is not None and lies(sys.argv[3] + "/mnt/usb0/PS5-Cleanup-Sicherung/PS5/inhalt.json") == vorlage, "Sicherung liegt danach unverändert da (Inhalt wie vorher)")
t = "\n".join(protokoll())
if GESPERRT:
    pruefe(("ist neuer als die höchste selbst geprüfte" if FW != "leer" else "Firmware nicht lesbar") in t, "Protokoll: Hinweis auf die ungeprüfte Firmware")
print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK))
sys.exit(1 if FEHL else 0)
