#!/usr/bin/env python3
# PS5 Cleanup 2.1 - F-126 (2.1.2027): PS4Mount und der Home Screen Manager legen beim Eintragen neuer Kacheln einige Sekunden lang einen fast leeren Ordner über
# /user/app. So lange darf PS5 Cleanup nichts anbieten und nichts löschen: abwarten, danach noch einmal nachschauen, sonst Meldung.
#   test_verdeckt.py kurz|bleibt|zwischen|dreimal|loeschen|spaet|danach|nochmal <Adresse> <Datei: verdeckt, solange sie da ist> <Ausgabe des Programms> <Baum>
import json, os, re, sys, time, urllib.error, urllib.request
A, B, V, aus, W = sys.argv[1:6]; f = 0
def pruefe(ok, was):
    global f; f += not ok; print(("OK   " if ok else "FEHLT ") + A + ": " + was)
def get(p):
    with urllib.request.urlopen(B + p, timeout=10) as r: return r.read()
K = re.search(rb'name="k" content="([^"]*)"', get("/")[:20000]).group(1).decode()
def z(): return json.loads(get("/zustand?v=0&k=" + K))
def be(**o): urllib.request.urlopen(urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST"), timeout=10).read()
def warte(g, s=60):
    e = time.time() + s; x = {}
    while time.time() < e:
        x = z()
        try:
            if g(x): return x
        except Exception: pass
        time.sleep(.1)
    return x
def log(t, s=5):
    e = time.time() + s
    while time.time() < e:
        if t in open(aus, encoding="utf-8", errors="replace").read(): return True
        time.sleep(.2)
    return False
def baum():
    n = 0
    for _, o, d in os.walk(W): n += len(o) + len(d)
    return n
alles = lambda x: json.dumps(x, ensure_ascii=False)
be(b="nachschauen")
if A == "kurz":
    x = warte(lambda x: "trägt gerade Spiele ein" in alles(x), 15); pruefe("trägt gerade Spiele ein" in alles(x), "Anzeige sagt, worauf gewartet wird")
    time.sleep(2); pruefe(z()["seite"] != "liste", "solange keine Liste"); os.remove(V)
    x = warte(lambda x: x["seite"] == "liste"); pruefe(x["seite"] == "liste" and not x.get("frage"), "danach ganz normal die Liste"); pruefe(log("sind wieder zu sehen"), "steht im Protokoll")
elif A == "bleibt":
    x = warte(lambda x: x.get("frage"), 20); t = alles(x.get("frage") or {})
    pruefe("blendet deine installierten Spiele gerade aus" in t and "Starte die PS5 neu" in t, "Meldung statt Liste"); pruefe((x.get("frage") or {}).get("titel") == "Installierte Spiele gerade ausgeblendet", "eigene Überschrift (%s)" % (x.get("frage") or {}).get("titel")); e = time.time() + 8
    while x.get("frage") and time.time() < e: time.sleep(1); be(b="ok", nr=x["frage"]["nr"]); time.sleep(.5); x = z()   # in den ersten 400 ms einer Meldung zählt keine Antwort
    pruefe(x["seite"] != "liste" and not x.get("frage"), "danach keine Liste (%s)" % x["seite"]); pruefe(log("bleiben ausgeblendet"), "steht im Protokoll")
    os.remove(V); be(b="nachschauen"); x = warte(lambda x: x["seite"] == "liste"); pruefe(x["seite"] == "liste", "wieder sichtbar: Nachschauen geht ohne Neustart von PS5 Cleanup")
elif A == "zwischen":
    x = warte(lambda x: x["seite"] == "liste"); pruefe(x["seite"] == "liste", "Liste da")
    pruefe(log("kurz ausgeblendet – es wird noch einmal nachgeschaut"), "während des Nachschauens ausgeblendet: es wird noch einmal nachgeschaut")
elif A == "dreimal":   # Prüfung 814: bei jedem Nachschauen kurz ausgeblendet - dann keine Liste
    x = warte(lambda x: x.get("frage"), 60); pruefe((x.get("frage") or {}).get("titel") == "Installierte Spiele gerade ausgeblendet", "dreimal hintereinander ausgeblendet: Meldung statt Liste"); e = time.time() + 8
    while x.get("frage") and time.time() < e: time.sleep(1); be(b="ok", nr=x["frage"]["nr"]); time.sleep(.5); x = z()
    pruefe(x["seite"] != "liste", "danach keine Liste (%s)" % x["seite"]); os.remove(V); be(b="nachschauen"); x = warte(lambda x: x["seite"] == "liste"); pruefe(x["seite"] == "liste", "danach geht Nachschauen wieder")
else:
    warte(lambda x: x["seite"] == "liste"); time.sleep(.5); L = json.loads(get("/liste?k=" + K))
    for i, e in enumerate(L["e"]):
        if e.get("x") or e.get("e") or e.get("j"): continue
        be(b="wahl", i=i, fg=L["fg"]); time.sleep(.3)
        if z().get("wahl", "")[i:i + 1] == "1": break
    if z().get("testmodus"): be(b="testmodus"); time.sleep(.3)
    vor = baum()
    if A != "spaet": open(V, "w").close()
    be(b="auswahl_loeschen", fg=L["fg"])
    if A == "spaet":   # Prüfung 815: erst nach dem Start, während die Abschlussfrage offen ist
        e = time.time() + 40; x = {}
        while time.time() < e:
            x = z(); q = x.get("frage")
            if q and q.get("titel") == "Installierte Spiele gerade ausgeblendet": break
            if q:
                if q.get("bestaetigen"): open(V, "w").close()
                time.sleep(3.2 if q.get("bestaetigen") else .6); be(b="antwort", nr=q["nr"], ja=True, geprueft=True)
            time.sleep(.3)
        t = alles(x.get("frage") or {})
        pruefe("blendet deine installierten Spiele gerade aus" in t and "An deinen Spielen und Daten wurde nichts verändert" in t, "ausgeblendet erst bei der Abschlussfrage: Meldung statt Löschen")
        pruefe("würde gelöscht" not in open(aus, encoding="utf-8", errors="replace").read() and log("Es wurde NICHTS gelöscht") or x.get("frage") is not None and "würde gelöscht" not in open(aus, encoding="utf-8", errors="replace").read(), "nichts gelöscht")
        print("ZUSAMMEN %d" % f); sys.exit(1 if f else 0)
    if A in ("danach", "nochmal"):   # Prüfung 814 P2-1: ausgeblendet beim Nachschauen nach dem Löschen - gelöscht wird, aber danach gibt es keine falsche Liste
        e = time.time() + 90; gesehen = fertig = zu = False; x = {}; mt = ""
        while time.time() < e:
            try: x = z()
            except (urllib.error.URLError, OSError): zu = True; break   # Programm beendet (am Ende wurde "Beenden" gewählt)
            if A == "danach" and fertig and "PS5 Cleanup beendet sich" in open(aus, encoding="utf-8", errors="replace").read(): zu = True; break   # die Vorschau bleibt danach offen
            q = x.get("frage")
            if q and q.get("titel") == "Installierte Spiele gerade ausgeblendet": gesehen = True; mt = alles(q); time.sleep(.6); be(b="ok", nr=q["nr"]); continue
            if gesehen and not q: break
            if q and q.get("art") == "fertig": fertig = True; time.sleep(.6); be(b="ende", nr=q["nr"], a="beenden" if A == "danach" else "nochmal")
            elif q: time.sleep(3.2 if q.get("bestaetigen") else .6); be(b="antwort", nr=q["nr"], ja=True, geprueft=True)
            time.sleep(.3)
        t = open(aus, encoding="utf-8", errors="replace").read(); pruefe(fertig and t.count("  würde gelöscht   ") >= 1 and baum() == vor, "der Löschlauf lief durch (die PC-Vorschau löscht nie wirklich)")
        if A == "danach": pruefe(zu and not gesehen, "Beenden gewählt: PS5 Cleanup endet ohne eine Meldung, auf die niemand mehr antworten könnte (Prüfung 815 P2)")
        else: pruefe(gesehen and "Das Löschen ist fertig" in mt and "nichts verändert" not in mt, "Noch einmal versuchen: Meldung statt neuer Liste, mit dem richtigen Text")
        pruefe(open(aus, encoding="utf-8", errors="replace").read().count("die installierten Spiele kurz ausgeblendet") == 3, "dreimal versucht, steht im Protokoll"); pruefe(x.get("seite") != "liste", "keine Liste (%s)" % x.get("seite"))
        print("ZUSAMMEN %d" % f); sys.exit(1 if f else 0)
    x = warte(lambda x: x.get("frage"), 20); t = alles(x.get("frage") or {})
    pruefe("blendet deine installierten Spiele gerade aus" in t, "Löschen beginnt nicht, die Meldung kommt"); pruefe(vor > 50 and baum() == vor, "nichts gelöscht (%d Dateien und Ordner)" % vor)
print("ZUSAMMEN %d" % f); sys.exit(1 if f else 0)
