#!/usr/bin/env python3
# PS5 Cleanup 2.0 - NEU 30.12.2026 (E-3012-02, da_Chris86 10:41/10:48; Anlass Rückmeldung #3494 "PS5 Cleanup 1.9.2"): ein Eigenbau (ohne siegel.h) sagt das
# selbst und schickt keine Rückmeldungen; bei unserer Fassung ist alles wie bisher.   test_eigenbau.py echt|eigen <Adresse> <Ausgabe des Programms>
import json, os, re, sys, time, urllib.error, urllib.parse, urllib.request
eigen, B, aus = sys.argv[1] == "eigen", sys.argv[2], sys.argv[3]; f = 0
def pruefe(ok, was):
    global f; f += not ok; print(("OK   " if ok else "FEHLT ") + ("Eigenbau: " if eigen else "unsere Fassung: ") + was)
def get(p):
    with urllib.request.urlopen(B + p, timeout=10) as r: return r.read()
K = re.search(rb'name="k" content="([^"]*)"', get("/")[:20000]).group(1).decode()
def z(): return json.loads(get("/zustand?v=0&k=" + K))
def be(**o): urllib.request.urlopen(urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST"), timeout=10).read()
def warte(g, s=40):
    e = time.time() + s
    while time.time() < e:
        x = z()
        try:
            if g(x): return x
        except Exception: pass
        time.sleep(.15)
    return z()
# Das Bild "start" entsteht 3 s nach dem Programmstart. Erst danach bedienen - sonst zeigt es je nach Rechnerlast schon eine andere Seite (Gesamttest 30.12.2026)
e = time.time() + 60
while time.time() < e:
    try:
        t = open(aus, encoding="utf-8", errors="replace").read()
        if len(t) > 40: time.sleep(.3); t = open(aus, encoding="utf-8", errors="replace").read(); break
    except OSError: pass
    time.sleep(.1)
else: t = ""
pruefe(bool(t), "Startbild gezeichnet")
x = z(); pruefe((x.get("eigen") == "Eigenbau – nicht von da_Chris86") == eigen and ("eigen" in x) == eigen, "Hinweis im Browser (%s)" % x.get("eigen"))
be(b="taste", t="OPTIONS"); time.sleep(.4); be(b="klick", wo="opt", i=4); x = warte(lambda x: x["tv"]["s"] == "rm" or x.get("hinweis"), 6); h = (x.get("hinweis") or {}).get("t", "")   # Optionen: Sprache, Testmodus, Browser, Protokoll, Rückmeldung
pruefe((h.startswith("Eigenbau") and x["tv"]["s"] != "rm") if eigen else x["tv"]["s"] == "rm", "Optionen > Rückmeldung: %s" % (h or x["tv"]["s"]))
if not eigen: be(b="taste", t="KREIS"); warte(lambda x: x["tv"]["s"] != "rm", 6)
be(b="nachschauen"); x = warte(lambda x: x["seite"] == "liste"); time.sleep(.5); L = json.loads(get("/liste?k=" + K))
for i, e in enumerate(L["e"]):
    if e.get("x") or e.get("e") or e.get("j"): continue
    be(b="wahl", i=i, fg=L["fg"]); time.sleep(.3)
    if z().get("wahl", "")[i:i + 1] == "1": break
if z().get("testmodus"): be(b="testmodus"); time.sleep(.3)
be(b="auswahl_loeschen", fg=L["fg"])
for n in range(12):
    x = warte(lambda x: x.get("frage") or x["tv"]["s"] == "fertig", 40)
    if x["tv"]["s"] == "fertig" or (x.get("frage") or {}).get("art") == "fertig": break
    q = x["frage"]; time.sleep(3.2 if q.get("bestaetigen") else .3); be(b="antwort", nr=q["nr"], ja=True, geprueft=True); time.sleep(.5)
x = warte(lambda x: x["tv"]["s"] == "fertig"); q = x.get("frage") or {}
pruefe(x["tv"]["s"] == "fertig", "Ergebnisseite erreicht (%s)" % x["tv"]["s"])
pruefe(bool(q.get("rueckmeldung")) != eigen, "Link zur Rückmeldeseite %s" % ("fehlt" if eigen else "da"))
gesehen = False; weg = False
time.sleep(.8)   # das Programm nimmt in den ersten 400 ms einer Frage keine Taste an (taste_dialog) - sonst geht ○ je nach Rechnerlast verloren
try:
    be(b="taste", t="KREIS", nr=q.get("nr", 0)); e = time.time() + 5
    while time.time() < e and not gesehen: gesehen = z()["tv"]["s"] == "rm"; time.sleep(.1)
except (urllib.error.URLError, OSError): weg = True
pruefe(gesehen != eigen and (not eigen or weg or z()["tv"]["s"] != "fertig"), "nach ○ (%s) %s" % ("Programm weg" if weg else z()["tv"]["s"], "keine Rückmeldung" if eigen else "die Seite Rückmeldung"))
# NEU 2.1 (F-124): bei "Nein" geht die Liste der Funde mit - nur so lässt sich "Etwas fehlte in der Liste" nachvollziehen. Bis 2.0 fehlte sie nach jedem Löschen
if gesehen and not eigen:
    sd = os.environ["VORSCHAU_SENDEN_DATEI"]; be(b="klick", wo="rm", i=1); time.sleep(.3); be(b="klick", wo="rm", i=10); time.sleep(.3); e = time.time() + 20
    while time.time() < e and not os.path.exists(sd): be(b="klick", wo="rm", i=3); time.sleep(1.5)
    time.sleep(.5); r = urllib.parse.parse_qs(open(sd, encoding="utf-8").read().split("\n", 1)[1]) if os.path.exists(sd) else {}; pr = r.get("protokoll", [""])[0]
    pruefe(r.get("wertung") == ["problem"] and r.get("gr") == ["fehlt"], "Rückmeldung mit „Nein, etwas fehlt“ gesendet (%s, %s)" % (r.get("wertung"), r.get("gr")))
    li = pr[pr.find("===== Funde ("):] if "===== Funde (" in pr else ""; pruefe(li.count("\n  [ ] ") > 5 and li.count("\n  [x") >= 1 and " – Spiel · " in (re.findall(r"\n  \[x\] .*", li) or [""])[0], "darin die Liste der Funde mit dem, was angehakt war (%d nicht, %d angehakt)" % (li.count("\n  [ ] "), li.count("\n  [x")))
    pruefe(pr.startswith("Fassung: ") and "Technische Angaben" in pr and pr.count("===== Funde (") <= 1, "davor wie bisher der Ablauf und die technischen Angaben")
pruefe(("Eigenbau" in t) == eigen, "Pille unten rechts auf einem gezeichneten Bild")
print("ZUSAMMEN %d" % f); sys.exit(1 if f else 0)
