# NEU 2.0 (Prüfung 748 P3-14, 26.12.2026): die Browser-Befehle der Kacheln - "rt" (teil, drei, alles) und auf der Seite Sichern & Zurückholen
# "sp" (kk, kq) - samt Fall "Die Liste hat sich geändert". Prüft: ein Klick zählt nach der Kennung der Zeile/Kachel (falsche Kennung oder alter
# Listenstand -> abgelehnt, nichts angehakt; nur verrutscht -> die richtige Zeile), △ hakt alles Freie an und lässt einzeln Angehaktes stehen
# (P2-1), "rt" wirkt nicht unter der offenen Tafel Sichern & Zurückholen (P3-5). Testbaum root9, PC-Vorschau; es wird nie gelöscht.
import json, re, sys, time, urllib.request
# ui_loesch 27.12.2026: mit "--alle19" (lauf_anzeige.sh Teil 10, Testbaum mit Programmen auf dem USB-Laufwerk und 450 Aufnahmen) nur die
# Prüfungen alle19() unten - Alle an/aus wie 1.9, △ in der Kachel, aufklappbare Zeile App, ✕ "Spiel" ab, Fenster der Zeilen (TB1)
ALLE19 = len(sys.argv) > 2 and sys.argv[1] == "--alle19"
B = sys.argv[-1]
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
def alle19():
    def anz(z): return z["wahl"].count("1")
    def oeffne(r, tid):
        befehl({"b": "rt", "a": "auf", "r": r, "id": tid}); return warte_auf(lambda z: z["tv"].get("ro") == tid and z["tv"].get("rtt") is not None, 10)
    def zu(r):
        if (zustand()["tv"].get("rb", -1)) >= 0: befehl({"b": "taste", "t": "KREIS"}); warte_auf(lambda z: z["tv"].get("rb", -1) < 0, 10)
        befehl({"b": "rt", "a": "zu", "r": r}); warte_auf(lambda z: not z["tv"].get("ro"), 10)
    def teil(r, tid, rb, i, row, fg): befehl({"b": "rt", "a": "teil", "r": r, "id": tid, "rb": rb, "fg": fg, "i": i, "n": row["n"], "e": row["e"], "kl": row.get("kl", 0)})
    befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 120)
    pruefe(z["tv"]["s"] == "nachher", "Nachschauen fertig")
    warte_auf(lambda z: not z.get("hg_g"), 120)
    befehl({"b": "rt", "a": "reiter", "r": 0}); z = warte_auf(lambda z: z["tv"]["s"] == "liste", 10); fg = z["fg"]
    st, d = get("/liste?k=" + K); L = json.loads(d); LE = L["e"]
    ER = [{u["e"] for t in L["reiter"][r]["t"] for b in t["bl"] for u in b["t"]} for r in range(3)]
    usb_teile = sorted(i for i in ER[1] if LE[i].get("o") == "USB" and not LE[i].get("e") and not LE[i].get("x"))
    usb_alle = [i for i in range(len(LE)) if LE[i].get("o") == "USB"]
    pruefe(len(usb_teile) >= 1, "Testbaum: Teile von Apps auf dem USB-Laufwerk unter Medien (%d: %s)" % (len(usb_teile), [LE[i]["n"] for i in usb_teile][:4]))
    # B1/L1: △ Alle an/aus der Übersicht je Reiter - Regel 1.9 "ganzen Bereich wählen"
    for r in range(3):
        befehl({"b": "rt", "a": "reiter", "r": r}); warte_auf(lambda z: z["tv"].get("rr", 0) == r and z["tv"]["s"] == "liste", 10)
        n0 = anz(zustand()); t0 = time.time(); befehl({"b": "rt", "a": "alle", "r": r, "fg": fg}); z = warte_auf(lambda z: anz(z) != n0, 5); t1 = time.time() - t0   # Dauer im Text (F-006): ein langsamer Befehl soll auffallen, nicht eine längere Wartezeit bekommen
        an = [i for i in ER[r] if gew(z, i)]; u = [LE[i]["n"] for i in usb_alle if gew(z, i)]; rot = [LE[i]["n"] for i in an if LE[i].get("a") == "r"]; jb = [LE[i]["n"] for i in an if LE[i].get("k") == 7]   # Prüfung 753 B2: Jailbreak nie mit △ der Übersicht
        pruefe(len(an) > 0 and not u and not rot and not jb, "△ Alle an (Reiter %d): %d angehakt, nichts vom USB-Laufwerk %s, nichts Rotes %s, kein Jailbreak %s (wie 1.9), nach %.1f s" % (r, len(an), u[:3], rot[:3], jb[:3], t1))
        befehl({"b": "rt", "a": "alle", "r": r, "fg": fg}); z = warte_auf(lambda z: not any(gew(z, i) for i in an), 5)
        rest = [LE[i]["n"] for i in ER[r] if gew(z, i) and not LE[i].get("x")]
        pruefe(not rest and anz(z) == 0, "△ Alle aus (Reiter %d): alles heraus (übrig: %s, insgesamt %d)" % (r, rest[:3], anz(z)))
    # L2: △ in der Kachel = 1.9 Block-Haken: AN mit den Teilen auf dem USB-Laufwerk, AUS alles der Kachel
    befehl({"b": "rt", "a": "reiter", "r": 1}); warte_auf(lambda z: z["tv"].get("rr", 0) == 1, 10)
    kt = [t for t in L["reiter"][1]["t"] if any(u["e"] in usb_teile for b in t["bl"] for u in b["t"])]
    for t in kt[:3]:
        E = {u["e"] for b in t["bl"] for u in b["t"]}; ut = [i for i in usb_teile if i in E]
        befehl({"b": "rt", "a": "alles", "r": 1, "id": t["id"]}); z = warte_auf(lambda z: all(gew(z, i) for i in ut), 5)
        pruefe(all(gew(z, i) for i in ut), "△ in der Kachel %s (an): auch ihre Teile auf dem USB-Laufwerk %s (wie 1.9 Block-Haken)" % (t["n"], [LE[i]["n"] for i in ut][:2]))
        befehl({"b": "rt", "a": "alles", "r": 1, "id": t["id"]}); z = warte_auf(lambda z: not any(gew(z, i) for i in E), 5)
        pruefe(not [i for i in E if gew(z, i) and not LE[i].get("x")], "△ in der Kachel %s (aus): alles der Kachel heraus" % t["n"])
    # E-2712-13/17 (27.12.2026 15:29, 15:40, 16:19): alles auf einer Seite, Zusammengehöriges als EINE Zeile zum Auf- und Zuklappen (kl 1 zu, 2 auf,
    # 3 eingerückter Teil). Beim Öffnen ist alles zu (außer die Seite wäre nur ein Kopf); aufgeklappt stehen genau die Teile der Blöcke aus 1.9
    # da (reiter.bl.t), jeder einmal; die Zahlen im Kopf der Liste bleiben beim Klappen gleich
    def klapp(r, tid, i, row): befehl({"b": "rt", "a": "klapp", "r": r, "id": tid, "rb": -1, "fg": fg, "i": i, "n": row["n"], "e": row["e"], "kl": row.get("kl", 0)})
    def zeilen(z): return z["tv"].get("rtt") or []
    def alle_auf(r, t):   # jeden Kopf aufklappen
        z = zustand()
        for _ in range(400):
            rows = zeilen(z); j = next((j for j, w in enumerate(rows) if w.get("kl") == 1), -1)
            if j < 0: break
            klapp(r, t["id"], j, rows[j]); z = warte_auf(lambda z: j < len(zeilen(z)) and zeilen(z)[j].get("kl") == 2, 5)
            if zeilen(z)[j].get("kl") != 2: break
        return z
    gef = None; ls8 = None; pkg6 = None; offen0 = []; raster = []; fehlt = []; kopf = []; kacheln = koepfe = 0
    for r in (0, 1, 2):
        befehl({"b": "rt", "a": "reiter", "r": r}); warte_auf(lambda z: z["tv"].get("rr", 0) == r, 10)
        for t in L["reiter"][r]["t"][:60]:
            z = oeffne(r, t["id"]); rows = zeilen(z); kacheln += 1; k0 = z["tv"].get("rkopf")
            zu_ = [j for j, w in enumerate(rows) if w.get("kl") == 1]; koepfe += len(zu_)
            if any(w.get("kl") in (2, 3) for w in rows) and sum(1 for w in rows if w.get("kl") != 3) > 1: offen0.append(t["n"])
            raster += ["%s/%s" % (t["n"], w["n"]) for w in rows if w.get("o") and w.get("k") != 4]
            s1 = next((j for j, w in enumerate(rows) if w.get("za") == 1 and w.get("kl", 0) != 3 and not w.get("x")), -1)
            s3 = next((j for j, w in enumerate(rows) if w.get("za") == 3 and w.get("kl", 0) == 0 and not w.get("x")), -1)
            if not ls8 and r < 2 and t.get("inst") and s1 >= 0 and s3 >= 0: ls8 = (r, t, s1, s3, rows)
            p6 = next((j for j, w in enumerate(rows) if w.get("za") == 6 and w.get("kl") == 1), -1)
            if not pkg6 and p6 >= 0: pkg6 = (r, t, p6)
            z = alle_auf(r, t); rows = zeilen(z)
            soll = sorted(u["e"] for b in t["bl"] if b.get("k") != 4 and b.get("kopf", -1) >= 0 for u in b["t"]); ist = sorted(w["e"] for w in rows if w.get("k") != 4 and w.get("kl") not in (1, 2) and w.get("e", -1) >= 0)
            if len(rows) < 400 and soll != ist: fehlt.append((t["n"], len(soll), len(ist)))
            if z["tv"].get("rkopf") != k0: kopf.append((t["n"], k0, z["tv"].get("rkopf")))
            if not gef and r == 1 and zu_:
                m = zu_[0]; kinder = []
                for q in range(m + 1, len(rows)):
                    if rows[q].get("kl") != 3: break
                    if not rows[q].get("x") and not rows[q].get("sl"): kinder.append(q)
                if len(kinder) >= 2: gef = (t, m, kinder, rows)
            zu(r)
    pruefe(kacheln > 20 and koepfe > 0, "Testbaum: %d Kacheln, %d Zeilen zum Aufklappen" % (kacheln, koepfe))
    pruefe(not offen0, "beim Öffnen einer Kachel ist alles zugeklappt (%s)" % offen0[:3])
    pruefe(not raster, "ein eigenes Raster öffnen nur Aufnahmen (%s)" % raster[:3])
    pruefe(not fehlt, "aufgeklappt zeigt jede Kachel genau die Teile ihrer Blöcke, jeden einmal (%s)" % fehlt[:3])
    pruefe(not kopf, "\"n Teile · m gewählt · Größe\" ändert sich beim Klappen nicht (%s)" % kopf[:2])
    pruefe(pkg6 is not None, "Kachel mit Zeile Installationsdateien (n) da (%s)" % (pkg6[1]["n"] if pkg6 else "-"))
    if pkg6:   # Prüfung 758 P2: ✕ auf der zugeklappten Zeile nimmt alle PKG-Dateien der Kachel (bis 1.9 EINE Zeile) - und die Karte sagt nichts anderes
        r, t, m = pkg6; befehl({"b": "rt", "a": "reiter", "r": r}); z = oeffne(r, t["id"]); rows = zeilen(z)
        befehl({"b": "rt", "a": "zeile", "r": r, "id": t["id"], "rb": -1, "fg": fg, "i": m, "n": rows[m]["n"], "e": rows[m]["e"], "kl": 1}); z = warte_auf(lambda z: z["tv"].get("rtf") == m, 5)
        ka = " | ".join(str(a.get("t")) for a in (z["tv"].get("kasten") or {}).get("abs") or [])
        pruefe("lässt hier" not in ka and rows[m]["n"] in ka, "Karte zu %r: nennt die Zeile, kein \"✕ lässt hier ... aus\" (%s)" % (rows[m]["n"], ka[:90]))
        teil(r, t["id"], -1, m, rows[m], fg); z = warte_auf(lambda z: zeilen(z)[m].get("z") == 2, 5); vor = anz(z)
        klapp(r, t["id"], m, zeilen(z)[m]); z = warte_auf(lambda z: zeilen(z)[m].get("kl") == 2, 5); kk = [w for w in zeilen(z)[m + 1:] if w.get("kl") == 3]; kk = kk[:int(rows[m]["n"].split("(")[1].split(")")[0])]
        pruefe(len(kk) >= 2 and all(gew(z, w["e"]) for w in kk) and vor == len(kk), "✕ auf %r: alle %d Dateien angehakt, sonst nichts (%d)" % (rows[m]["n"], len(kk), vor))
        teil(r, t["id"], -1, m, zeilen(z)[m], fg); z = warte_auf(lambda z: anz(z) == 0, 5); pruefe(anz(z) == 0, "✕ noch einmal: alle heraus"); zu(r)
    pruefe(gef is not None, "Kopf mit mehreren frei wählbaren Teilen da (%s)" % (gef[0]["n"] if gef else "-"))
    if gef:
        t, m, kinder, rows = gef; befehl({"b": "rt", "a": "reiter", "r": 1}); z = oeffne(1, t["id"])
        befehl({"b": "rt", "a": "zeile", "r": 1, "id": t["id"], "rb": -1, "fg": fg, "i": m, "n": rows[m]["n"], "e": rows[m]["e"], "kl": 1}); warte_auf(lambda z: z["tv"].get("rtf") == m, 5)
        befehl({"b": "taste", "t": "RECHTS"}); z = warte_auf(lambda z: zeilen(z)[m].get("kl") == 2, 5); q = zeilen(z)
        pruefe(q[m].get("kl") == 2 and z["tv"].get("rtf") == m and anz(z) == 0, "→ klappt %r auf, die Markierung bleibt, nichts angehakt" % rows[m]["n"])
        befehl({"b": "taste", "t": "RECHTS"}); z = warte_auf(lambda z: z["tv"].get("rtf") == m + 1, 5); pruefe(z["tv"].get("rtf") == m + 1, "→ noch einmal: zum ersten Teil")
        alle = [w["e"] for w in q[m + 1:] if w.get("kl") == 3][:len([1 for w in q if w.get("kl") == 3])]
        k2_ = next(j for j in range(m + 1, len(q)) if q[j].get("kl") == 3 and not q[j].get("x") and not q[j].get("sl") and q[j]["e"] != q[m]["e"])
        teil(1, t["id"], -1, k2_, q[k2_], fg); z = warte_auf(lambda z: gew(z, q[k2_]["e"]), 5); an = [i for i, c in enumerate(z["wahl"]) if c == "1"]
        pruefe(an == [q[k2_]["e"]] and zeilen(z)[m].get("z") == 1, "✕ auf dem Teil %r: nur er, der Kopf zeigt teilweise (angehakt: %s)" % (q[k2_]["n"], [LE[i]["n"] for i in an][:4]))
        befehl({"b": "taste", "t": "LINKS"}); z = warte_auf(lambda z: zeilen(z)[m].get("kl") == 1, 5)
        pruefe(zeilen(z)[m].get("kl") == 1 and z["tv"].get("rtf") == m and zeilen(z)[m].get("z") == 1 and gew(z, q[k2_]["e"]), "← im Teil: zugeklappt, Markierung auf dem Kopf, der Haken bleibt und ist am Kopf zu sehen")
        teil(1, t["id"], -1, k2_, q[k2_], fg); z = ruhig(); pruefe(gew(z, q[k2_]["e"]) and anz(z) == len(an), "Klick auf einen Teil, der inzwischen zugeklappt ist: ändert nichts"); hinweis_weg()
        def voll(z): return all(gew(z, rows[j]["e"]) for j in kinder if not LE[rows[j]["e"]].get("e"))
        teil(1, t["id"], -1, m, zeilen(z)[m], fg); z = warte_auf(voll, 5); pruefe(voll(z) and zeilen(z)[m].get("z") == 2, "✕ auf dem teilweise gewählten Kopf: der Rest dazu, Kopf voll (wie 1.9 Block-Haken; %d angehakt)" % anz(z))
        teil(1, t["id"], -1, m, zeilen(z)[m], fg); z = warte_auf(lambda z: anz(z) == 0, 5); pruefe(anz(z) == 0, "✕ noch einmal: alles heraus")
        teil(1, t["id"], -1, m, zeilen(z)[m], fg); z = warte_auf(voll, 5); pruefe(voll(z), "✕ auf dem leeren Kopf: alle Teile an, die nicht nur einzeln gehen (%d)" % anz(z))
        teil(1, t["id"], -1, m, zeilen(z)[m], fg); z = warte_auf(lambda z: anz(z) == 0, 5); pruefe(anz(z) == 0, "✕ noch einmal: nichts mehr angehakt")
        klapp(1, t["id"], m, zeilen(z)[m]); warte_auf(lambda z: zeilen(z)[m].get("kl") == 2, 5); zu(1); z = oeffne(1, t["id"])
        pruefe(zeilen(z)[m].get("kl") == 1, "Kachel zu und wieder auf: alles zugeklappt"); zu(1)
    # LS8: ✕ auf "Spiel"/"App" abwählen nimmt die eigenen Zeilen desselben Blocks (Installations-/Update-/Spieldatei) mit heraus
    gef = ls8
    if gef: befehl({"b": "rt", "a": "reiter", "r": gef[0]}); oeffne(gef[0], gef[1]["id"])
    print("INFO LS8: %s" % ("Kachel %s, Zeilen %r / %r" % (gef[1]["n"], gef[4][gef[2]]["n"], gef[4][gef[3]]["n"]) if gef else "keine Kachel mit Zeile Spiel/App und eigener Einzelzeile im Testbaum"))
    if gef:
        r, t, s1, s3, rows = gef; e1, e3 = rows[s1]["e"], rows[s3]["e"]
        teil(r, t["id"], -1, s1, rows[s1], fg); warte_auf(lambda z: gew(z, e1), 5)
        teil(r, t["id"], -1, s3, rows[s3], fg); z = warte_auf(lambda z: gew(z, e3), 5)
        pruefe(gew(z, e1) and gew(z, e3), "LS8: Zeile %r und Einzelzeile %r angehakt" % (rows[s1]["n"], rows[s3]["n"]))
        teil(r, t["id"], -1, s1, rows[s1], fg); z = warte_auf(lambda z: not gew(z, e1), 5)
        pruefe(not gew(z, e1) and not gew(z, e3), "LS8: ✕ auf %r ab - die Einzelzeile geht mit heraus (wie 1.9 Block-Haken)" % rows[s1]["n"])
        zu(r)
    # TB1: Raster mit mehr als 400 Aufnahmen - Fenster rt0/rtn, Seiten wie am Fernseher, ✕ auf einer Kachel hinter Stelle 400
    befehl({"b": "rt", "a": "reiter", "r": 0}); warte_auf(lambda z: z["tv"].get("rr", 0) == 0, 10)
    t5 = next((t for t in L["reiter"][0]["t"] if t["n"] == "Echtes Spiel"), None)
    pruefe(t5 is not None, "Kachel Echtes Spiel da")
    if not t5: return
    z = oeffne(0, t5["id"]); rows = z["tv"].get("rtt") or []
    ia = next((j for j, w in enumerate(rows) if w.get("k") == 4 and w.get("o")), -1)
    if ia >= 0: teil(0, t5["id"], -1, ia, rows[ia], fg); z = warte_auf(lambda z: z["tv"].get("rb", -1) >= 0 and z["tv"].get("rtps"), 20)
    tv = z["tv"]; n = tv.get("rtn", 0); ps = tv.get("rtps") or 1
    pruefe(ia >= 0 and n >= 450 and tv.get("rt0") == 0 and len(tv.get("rtt") or []) == 400 and tv.get("rtsn") == -(-n // ps) and tv.get("rtsi") == 0,
           "TB1: Raster offen - rtn %s, rt0 %s, %d Zeilen gesendet, %s je Seite, Seiten %s" % (n, tv.get("rt0"), len(tv.get("rtt") or []), ps, tv.get("rtsn")))
    for _ in range(80):
        f = zustand()["tv"].get("rtf", 0)
        if f >= 420: break
        befehl({"b": "taste", "t": "R2"}); warte_auf(lambda z: z["tv"].get("rtf", 0) != f, 10)
    tv = zustand()["tv"]; f = tv.get("rtf", 0); r0 = tv.get("rt0", 0); q = tv.get("rtt") or []
    pruefe(f >= 420 and r0 > 0 and r0 % ps == 0 and r0 <= f < r0 + len(q) and tv.get("rtsi") == f // ps and tv.get("rts") == "Seite %d von %d" % (f // ps + 1, tv.get("rtsn", 0)),
           "TB1: nach R2 Markierung %d, Fenster ab %d (%d Zeilen), Seite %s, rts %r" % (f, r0, len(q), tv.get("rtsi"), tv.get("rts")))
    if r0 <= f < r0 + len(q):
        w = q[f - r0]; teil(0, t5["id"], tv["rb"], f, w, fg); z = warte_auf(lambda z: gew(z, w["e"]), 5); tv = z["tv"]
        pruefe(gew(z, w["e"]) and tv.get("rgw") == 1 and "1 gewählt" in (tv.get("rrz") or ""), "TB1: ✕ auf Kachel %d (hinter 400) hakt genau sie an; rgw %s, rrz %r" % (f, tv.get("rgw"), tv.get("rrz")))
        teil(0, t5["id"], tv["rb"], f, w, fg); warte_auf(lambda z: not gew(z, w["e"]), 5)
    aufnahmen_zeilen(oeffne, zu, teil, t5["id"], fg)
    # Prüfung 761 P2-1: alle Aufnahmen eines Spiels in EINEM Eintrag (unbekannte Datei im Ordner) - ✕ nimmt Bilder und Videos, die Zeile darf nicht "Bilder (1)" heißen
    ts = next((t for t in L["reiter"][0]["t"] if "CUSA00777" in t["id"]), None); z = oeffne(0, ts["id"]) if ts else zustand(); rs = [(w.get("grpn"), w["n"], w.get("za")) for w in z["tv"].get("rtt") or []]
    pruefe(ts is not None and len(rs) == 1 and rs[0][0] == "Bilder & Videos" and "2 Screenshots" in rs[0][1] and "1 Video" in rs[0][1] and rs[0][2] not in (4, 5), "Sammeleintrag aller Aufnahmen eines Spiels nennt Bilder und Videos (%s)" % rs)
    zu(0)
    # P3-2: unter Weiteres gibt es keine Überschriften - dort steht im Namen, wessen Aufnahmen es sind
    befehl({"b": "rt", "a": "reiter", "r": 2}); warte_auf(lambda z: z["tv"].get("rr", 0) == 2, 10); z = oeffne(2, "KAT4"); nw = [w["n"] for w in z["tv"].get("rtt") or [] if w.get("za") in (4, 5)]
    pruefe("Eigene Aufnahmen › Bilder (2)" in nw and "Trophäen-Aufnahmen › Bilder (2)" in nw and len(set(nw)) == len(nw), "Weiteres -> Bilder & Videos: jede Zeile sagt, wessen Aufnahmen es sind (%s)" % nw)
    zu(2)
def aufnahmen_zeilen(oeffne, zu, teil, tid, fg):
    """E-2712-22 (da_Chris86 27.12.2026 22:31/22:33): eigene Aufnahmen und Trophäen-Aufnahmen je unter ihrer Überschrift, darunter getrennt Bilder und
    Videos; was es nicht gibt, steht nicht da. Testbaum lauf_anzeige.sh Teil 10: 453 eigene Bilder, 2 eigene Videos, 2 + 2 an Trophäen, Reste, eine
    unfertige Aufnahme. Der Streifen zeigt die markierte Zeile, "Danach" beschreibt sie, der Kopf des Rasters nennt Überschrift und Zeile."""
    zu(0); z = oeffne(0, tid); rows = z["tv"].get("rtt") or []; ku = [(w.get("grpn"), w["n"], w.get("za")) for w in rows if w.get("k") == 4]
    pruefe(ku[:4] == [("Eigene Aufnahmen", "Bilder (453)", 4), ("Eigene Aufnahmen", "Videos (2)", 4), ("Trophäen-Aufnahmen", "Bilder (2)", 5), ("Trophäen-Aufnahmen", "Videos (2)", 5)],
           "Aufnahmen: vier Zeilen unter zwei Überschriften (%s)" % ku[:4])
    pruefe(len(ku) == 6 and all(g not in ("Eigene Aufnahmen", "Trophäen-Aufnahmen") for g, _, _ in ku[4:]) and any(n == "Reste ohne Aufnahme (1 Datei)" for _, n, _ in ku[4:]) and any(n.startswith("Unfertige Aufnahme") for _, n, _ in ku[4:]),
           "Reste und Unfertiges stehen nicht unter den Aufnahmen, je mit ihrem Namen (%s)" % ku[4:])
    pruefe([(w.get("grpn"), w["n"]) for w in rows if "aufb" in w] == [("Trophäen-Aufnahmen", "Videos (2)")], "der Bilderstreifen hängt an der letzten Aufnahmen-Zeile, nicht unter Resten und Unfertigem (%s)" % [w["n"] for w in rows if "aufb" in w])
    pruefe(all(w.get("ne") and w.get("o") for w in rows if w.get("za") in (4, 5)), "Aufnahmen gehen nur einzeln: die Zeilen klappen nur auf (kein Haken im Ganzen)")
    def markiert(name, gr):
        rr = zustand()["tv"].get("rtt") or []; i = next((i for i, w in enumerate(rr) if w["n"] == name and w.get("grpn") == gr), -1)
        if i < 0: return None, -1
        befehl({"b": "rt", "a": "zeile", "r": 0, "id": tid, "rb": -1, "fg": fg, "i": i, "n": rr[i]["n"], "e": rr[i]["e"]}); warte_auf(lambda z: z["tv"].get("rtf") == i, 5)
        time.sleep(0.5); return zustand()["tv"], i
    def streifen(tv): return next((w["aufb"] for w in tv.get("rtt") or [] if "aufb" in w), None)
    def text(tv): return " ".join(a.get("t", "") for a in (tv.get("kasten") or {}).get("abs") or [])
    tb, _ = markiert("Bilder (2)", "Trophäen-Aufnahmen"); sb = streifen(tb or {}); xb = text(tb or {})
    tvv, iv = markiert("Videos (2)", "Trophäen-Aufnahmen"); sv = streifen(tvv or {}); xv = text(tvv or {})
    te, _ = markiert("Bilder (453)", "Eigene Aufnahmen"); se = streifen(te or {}); xe = text(te or {})
    tsp, _ = markiert(rows[0]["n"], rows[0].get("grpn")); ss = streifen(tsp or {})
    pruefe(sb and sv and len(sb) == len(sv) == 1 and sb != sv, "Bilderstreifen: zu Trophäen-Bildern und -Videos je nur das eigene Vorschaubild (%s / %s)" % (sb, sv))
    pruefe(se and sb and sv and not set(se) & set(sb + sv) and ss and set(sb + sv + se) <= set(ss), "... zu den eigenen Bildern keins davon; ist eine andere Zeile markiert, alle zusammen (%s / %s)" % (se, ss))
    pruefe("Diese Screenshots hängen an Trophäen" in xb and "Diese Videos hängen an Trophäen" in xv and "Die Screenshots dieser Zeile" in xe and not any("Alle Screenshots und Videos" in x for x in (xb, xv, xe)),
           "\"Danach\" beschreibt genau die markierte Zeile (%r / %r / %r)" % (xb[-120:], xv[-120:], xe[-120:]))
    if iv >= 0:
        w = zustand()["tv"]["rtt"][iv]; teil(0, tid, -1, iv, w, fg); z = warte_auf(lambda z: z["tv"].get("rb", -1) >= 0, 10); tv = z["tv"]; r = tv.get("rtt") or []
        pruefe(tv.get("rbt") == "Trophäen-Aufnahmen › Videos (2)" and len(r) == 2 and all(q.get("v") and "Trophäen-Video" in q["n"] for q in r) and "1" not in z["wahl"],
               "Raster: Kopf %r, darin nur Trophäen-Videos (%s), nichts angehakt" % (tv.get("rbt"), [q["n"] for q in r]))
    zu(0)

def ordner_option(an):   # Optionsmenü "Ordner anzeigen" (OP_ORDNER = 4) auf an/aus stellen
    if bool(zustand()["tv"].get("ordner")) == an: return
    befehl({"b": "taste", "t": "OPTIONS"}); z = warte_auf(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 10)
    o = (z["tv"].get("optionen") or {}).get("z", []); ix = next((n for n, q in enumerate(o) if q.get("id") == 4), -1)
    befehl({"b": "klick", "wo": "opt", "i": ix}); warte_auf(lambda z: bool(z["tv"].get("ordner")) == an, 10)
    befehl({"b": "taste", "t": "KREIS"}); warte_auf(lambda z: not z["tv"].get("opt"), 10)
def absaetze(z): return [(a.get("f") or "", a.get("t") or "") for a in (z["tv"].get("kasten") or {}).get("abs") or []]
def ordner_zeilen(z): return next((t.split("\n") for f, t in absaetze(z) if f.upper() == "ORDNER"), None)
def verwalter():   # E-2712-18/19 (27.12.2026): Kachel des Payload Managers und des USB-Sticks (lauf_anzeige.sh Teil 13, Testbaum echt_43 + paket27)
    befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 120); warte_auf(lambda z: not z.get("hg_g"), 120)
    befehl({"b": "rt", "a": "reiter", "r": 1}); z = warte_auf(lambda z: z["tv"]["s"] == "liste" and z["tv"].get("rr", 0) == 1, 10); fg = z["fg"]
    st, d = get("/liste?k=" + K); L = json.loads(d); T1 = {t["id"]: t for t in L["reiter"][1]["t"]}
    PM = "PLDM00001"; pruefe(PM in T1 and "STICK" in T1, "Kacheln Payload Manager und USB-Stick unter Medien")
    # E-2712-20 / F-027 (27.12.2026 19:12): "Ordner anzeigen" - auch am Kopf einer aufklappbaren Zeile, zuerst, und mit allem, was dabei mitgeht
    befehl({"b": "rt", "a": "reiter", "r": 0}); warte_auf(lambda z: z["tv"].get("rr", 0) == 0 and z["tv"]["s"] == "liste", 10)
    befehl({"b": "rt", "a": "auf", "r": 0, "id": "PPSA38500"}); z = warte_auf(lambda z: z["tv"].get("ro") == "PPSA38500" and z["tv"].get("rtt"), 10)
    pruefe(ordner_zeilen(z) is None and [f.upper() for f, t in absaetze(z)][:1] == ["DAS WIRD GELÖSCHT"], "Ordner anzeigen aus: kein Absatz Ordner (%s)" % [f for f, t in absaetze(z)])
    ordner_option(True); z = warte_auf(lambda z: ordner_zeilen(z), 10); oz = ordner_zeilen(z) or []
    pruefe(z["tv"]["rtt"][0]["n"] == "Spiel" and z["tv"]["rtt"][0].get("kl") == 1 and (absaetze(z) or [("", "")])[0][0].upper() == "ORDNER", "GTA VI, Zeile Spiel (zugeklappt): Ordner stehen da, zuerst (%s)" % [f for f, t in absaetze(z)])
    pruefe("/user/app/PPSA38500" in oz and any(x.startswith("/user/addcont/PPSA38500/ – 3 Einträge") for x in oz) and not any("/mnt/usb" in x or "av_contents" in x for x in oz), "... mit den Zusatzinhalten, die mitgehen; ohne Installationsdateien und Aufnahmen (%s)" % oz)
    befehl({"b": "taste", "t": "RUNTER"}); z = warte_auf(lambda z: z["tv"].get("rtf") == 1, 10); fz = [f.upper() for f, t in absaetze(z)]
    pruefe("Zusatzinhalte" in z["tv"]["rtt"][1]["n"] and "ORDNER" in fz and "DAS WIRD GELÖSCHT" not in fz and any("nur zusammen mit dem Spiel" in t for f, t in absaetze(z)), "Zusatzinhalte: Ordner und \"nur zusammen mit dem Spiel\", kein \"Das wird gelöscht\" (%s)" % fz)
    befehl({"b": "rt", "a": "zu", "r": 0}); warte_auf(lambda z: not z["tv"].get("ro"), 10); befehl({"b": "rt", "a": "reiter", "r": 1}); warte_auf(lambda z: z["tv"].get("rr", 0) == 1, 10)
    befehl({"b": "rt", "a": "auf", "r": 1, "id": PM}); z = warte_auf(lambda z: z["tv"].get("ro") == PM and ordner_zeilen(z), 10); oz = ordner_zeilen(z) or []
    pruefe(any("/payloads/repo" in x for x in oz) and not any("/payloads/local" in x for x in oz), "Payload Manager, Zeile App: Ordner der Downloads dabei, selbst Hochgeladenes nicht (%s)" % oz)
    pruefe(len(oz) <= 12, "höchstens 12 Zeilen in der Karte (%d)" % len(oz))
    befehl({"b": "rt", "a": "zu", "r": 1}); warte_auf(lambda z: not z["tv"].get("ro"), 10); ordner_option(False); z = zustand(); fg = z["fg"]
    pruefe(T1["STICK"].get("us") and not T1["STICK"].get("i") and T1["STICK"]["n"] == "USB-Stick – Programme", "USB-Stick: eigenes Symbol statt Bild (us), Name")
    def auf(i): befehl({"b": "rt", "a": "auf", "r": 1, "id": i}); return warte_auf(lambda z: z["tv"].get("ro") == i and z["tv"].get("rtt") is not None, 10)
    def zu(): befehl({"b": "rt", "a": "zu", "r": 1}); warte_auf(lambda z: not z["tv"].get("ro"), 10)
    def tu(a, i, x, tid): befehl({"b": "rt", "a": a, "r": 1, "id": tid, "rb": -1, "fg": fg, "i": i, "n": x["n"], "e": x["e"], "kl": x.get("kl", 0)})
    def an(z): return {i for i, c in enumerate(z["wahl"]) if c == "1"}
    bl = T1[PM]["bl"]; app = {u["e"] for b in bl for u in b["t"] if not b["name"].startswith(("Herunter", "Selbst"))}; dl = {u["e"] for b in bl for u in b["t"] if b["name"].startswith("Heruntergeladene")}; up = {u["e"] for b in bl for u in b["t"] if b["name"].startswith("Selbst")}
    z = auf(PM); rr = z["tv"]["rtt"]; pruefe([(r["n"], r.get("kl")) for r in rr] == [("App", 1), ("Heruntergeladene Programme (5)", 1), ("Selbst hochgeladene Programme (3)", 1)], "Payload Manager: drei Zeilen, alle zugeklappt %s" % [(r["n"], r.get("kl")) for r in rr])
    pruefe(len(app) == 2 and len(dl) == 5 and len(up) == 3, "Einträge: App %d, heruntergeladen %d, selbst hochgeladen %d" % (len(app), len(dl), len(up)))
    tu("teil", 0, rr[0], PM); z = warte_auf(lambda z: an(z) == app | dl, 5); pruefe(an(z) == app | dl, "✕ auf App: App, Einstellungen und alle Downloads angehakt, selbst Hochgeladenes nicht (%s)" % sorted(an(z)))
    rr = z["tv"]["rtt"]; pruefe(rr[1]["z"] == 2 and rr[2]["z"] == 0, "Haken der Zeilen: Downloads voll, selbst Hochgeladenes leer (%s)" % [r["z"] for r in rr])
    tu("klapp", 1, rr[1], PM); z = warte_auf(lambda z: len(z["tv"]["rtt"]) == 8, 5); rr = z["tv"]["rtt"]; k = [r for r in rr if r.get("kl") == 3]
    pruefe(len(k) == 5 and all(" – " not in r["n"] for r in k), "Downloads aufgeklappt: 5 Zeilen, nur der Name der Datei (%s)" % [r["n"] for r in k])
    cp = {r["n"]: r.get("u") or "" for r in k}; pruefe(any("Kopie auch bei: USB-Stick" in u for n, u in cp.items() if n.startswith("ftpsrv")) and all("Kopie" not in u for n, u in cp.items() if n.startswith("werk27")), "Zeile sagt, wo es noch eine Kopie gibt (%s)" % cp)
    i = next(i for i, r in enumerate(rr) if r.get("kl") == 3); e = rr[i]["e"]; tu("teil", i, rr[i], PM); z = warte_auf(lambda z: e not in an(z), 5); pruefe(an(z) == (app | dl) - {e}, "einen Download einzeln abgewählt: der Rest bleibt angehakt")
    rr = z["tv"]["rtt"]; tu("teil", 0, rr[0], PM); z = warte_auf(lambda z: not an(z), 5); pruefe(not an(z), "✕ auf App noch einmal: alles wieder ab (%s)" % sorted(an(z)))
    # Prüfung 759 P3-2: die Einstellungen sind schon einzeln an, dann ✕ auf App - die Downloads gehen trotzdem mit
    rr = z["tv"]["rtt"]; tu("klapp", 0, rr[0], PM); ordner = lambda z: [i for i, r in enumerate(z["tv"]["rtt"]) if r.get("kl") == 3 and r["n"].startswith("pldmgr")]
    z = warte_auf(lambda z: len(ordner(z)) == 1, 5); rr = z["tv"]["rtt"]; pruefe(len(ordner(z)) == 1, "App aufgeklappt: die Zeile mit seinem Ordner ist da (%s)" % [r["n"] for r in rr]); i = (ordner(z) or [0])[0]; tu("teil", i, rr[i], PM); z = warte_auf(lambda z: len(an(z)) == 1, 5); vor = an(z)
    tu("teil", 0, z["tv"]["rtt"][0], PM); z = warte_auf(lambda z: an(z) == app | dl, 5); pruefe(len(vor) == 1 and an(z) == app | dl, "Einstellungen schon angehakt, dann ✕ auf App: die Downloads gehen mit (%s -> %s)" % (sorted(vor), sorted(an(z))))
    tu("teil", 0, z["tv"]["rtt"][0], PM); z = warte_auf(lambda z: not an(z), 5); pruefe(not an(z), "... und alles wieder ab")
    rr = z["tv"]["rtt"]; i = next(i for i, r in enumerate(rr) if r["n"].startswith("Selbst")); tu("teil", i, rr[i], PM); z = warte_auf(lambda z: an(z) == up, 5); pruefe(an(z) == up, "✕ auf Selbst hochgeladene Programme: genau diese 3 (%s)" % sorted(an(z)))
    rr = z["tv"]["rtt"]; tu("teil", i, rr[i], PM); z = warte_auf(lambda z: not an(z), 5); pruefe(not an(z), "... und wieder ab")
    zu(); befehl({"b": "rt", "a": "alles", "r": 1, "id": PM, "fg": fg}); z = warte_auf(lambda z: an(z) == app | dl, 5); pruefe(an(z) == app | dl, "ganze Kachel gewählt: App und Downloads, selbst Hochgeladenes nicht")
    befehl({"b": "rt", "a": "alles", "r": 1, "id": PM, "fg": fg}); z = warte_auf(lambda z: not an(z), 5); pruefe(not an(z), "... und wieder ab")
    z = auf("STICK"); rr = z["tv"]["rtt"]; pruefe(len(rr) == 4 and all(not r.get("kl") for r in rr), "USB-Stick: 4 Zeilen, jede für sich (%s)" % [r["n"] for r in rr])
    tu("teil", 0, rr[0], "STICK"); z = warte_auf(lambda z: an(z) == {rr[0]["e"]}, 5); pruefe(an(z) == {rr[0]["e"]}, "USB-Stick: ✕ nimmt genau diese Datei"); tu("teil", 0, z["tv"]["rtt"][0], "STICK"); z = warte_auf(lambda z: not an(z), 5); zu()
    befehl({"b": "rt", "a": "alles", "r": 1, "id": "STICK", "fg": fg}); z = ruhig(); pruefe(not an(z), "USB-Stick: im Ganzen geht nichts weg, nur einzeln (wie 1.9)")
def aufnahme_bilder():
    """F-030 (27.12.2026, Testkonsole .43): eine schwarze Aufnahme zeigte nach dem Laden das Vorschaubild einer anderen Aufnahme desselben Spiels"""
    def ids(): return [(x["z"], x.get("i") or "") for x in json.loads(get("/liste?k=" + K)[1])["e"] if x.get("k") == 4 and "Grand Theft Auto VI" in x["z"]]
    a = ids(); st = []
    for _, i in a:
        s = 0
        for _n in range(40):
            try: s, d = get("/bild?id=" + i + "&k=" + K)
            except urllib.error.HTTPError as e: s = e.code
            if s in (200, 404): break
            time.sleep(0.25)
        st.append(s)
    ohne = [(z, i) for z, i in a if "26.12.2026, 20:00" in z]   # Prüfung 761 P3-3: ganz ohne Vorschaubild
    pruefe(len(a) == 4 and len(ohne) == 1, "Aufnahme ganz ohne Vorschaubild da (%s, Antwort %s)" % (ohne, [s for q, s in zip(a, st) if q in ohne]))
    paare = [(q, s) for q, s in zip(a, st) if q not in ohne]; a = [q for q, _ in paare]; st = [s for _, s in paare]
    pruefe(len(a) == 3 and all(i.startswith("AUF") for _, i in a) and sorted(st) == [200, 200, 404], "Aufnahmen: zwei mit Vorschaubild, eine schwarze ohne (%s, Antworten %s)" % ([i for _, i in a], st))
    time.sleep(1.0); b = ids(); nach = [i for z, i in b if "26.12.2026, 20:00" in z]; b = [q for q in b if "26.12.2026, 20:00" not in q[0]]
    pruefe(len(nach) == 1 and not nach[0].startswith("AUF"), "... und zeigt auch nach dem Laden (das Spiel hat kein Bild) nicht das Bild einer anderen (%s)" % nach)
    for (z, i), s, (_, j) in zip(a, st, b):
        if s == 404: pruefe(not j.startswith("AUF") or j == i, "schwarze Aufnahme zeigt danach nicht das Bild einer anderen Aufnahme (%s -> %s)" % (i, j))
if "--pm" in sys.argv[1:-1]:
    verwalter(); aufnahme_bilder(); print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK)); sys.exit(1 if FEHL else 0)
if ALLE19:
    alle19(); print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK)); sys.exit(1 if FEHL else 0)
# --- Nachschauen, Kachel ASTRO PLAYROOM (PPSA01326: Spiel) öffnen. NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:43): die Spielstände stehen
# nicht mehr in der Spiel-Kachel, sondern in der Kachel "Spielstände" unter Weiteres (KAT2) - die Klick-Fälle 1-4 laufen dort (Zeile ASTRO PLAYROOM
# und eine zweite Zeile), △ (5/6) in der Spiel-Kachel: das Spiel kommt dazu, die einzeln angehakten Spielstände (andere Kachel) bleiben
befehl({"b": "nachschauen"}); z = warte_auf(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 60)
pruefe(z["tv"]["s"] == "nachher", "Nachschauen fertig")
befehl({"b": "rt", "a": "reiter", "r": 0}); z = warte_auf(lambda z: z["tv"]["s"] == "liste")
fg = z["fg"]; ID = "PPSA01326"
befehl({"b": "rt", "a": "auf", "r": 0, "id": ID}); z = warte_auf(lambda z: z["tv"].get("ro") == ID and z["tv"].get("rtt"))
rows = z["tv"].get("rtt") or []
isp = next((i for i, r in enumerate(rows) if r.get("k") == 1), -1)
pruefe(isp >= 0 and not any(r.get("k") in (2, 3) for r in rows), "Spiel-Kachel offen: Zeile Spiel, keine Spielstände/Trophäen mehr (22:43)")
befehl({"b": "rt", "a": "zu", "r": 0}); warte_auf(lambda z: not z["tv"].get("ro"))
st, d = get("/liste?k=" + K); L = json.loads(d)
befehl({"b": "rt", "a": "reiter", "r": 2}); warte_auf(lambda z: z["tv"].get("rr", 0) == 2 and z["tv"]["s"] == "liste", 10)
befehl({"b": "rt", "a": "auf", "r": 2, "id": "KAT2"}); z = warte_auf(lambda z: z["tv"].get("ro") == "KAT2" and z["tv"].get("rtt"))
rows2 = z["tv"].get("rtt") or []
tn = next((t["n"] for t in L["reiter"][0]["t"] if t["id"] == ID), "")   # die Zeile heißt unter Weiteres wie das Spiel
isv = next((i for i, r in enumerate(rows2) if r.get("e", -1) >= 0 and r["n"] == tn), -1)
iso = next((i for i, r in enumerate(rows2) if i != isv and r.get("e", -1) >= 0 and r["n"] != (rows2[isv]["n"] if isv >= 0 else None)), -1)
pruefe(isp >= 0 and isv >= 0 and iso >= 0 and all("e" in r for r in rows2), "Weiteres -> Spielstände offen: Zeile ASTRO PLAYROOM und eine zweite, mit Kennung (e)")
if isp < 0 or isv < 0 or iso < 0: print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL + 1, OK)); sys.exit(1)
esp, esv, eso = rows[isp]["e"], rows2[isv]["e"], rows2[iso]["e"]
wo2 = {"b": "rt", "r": 2, "id": "KAT2", "rb": -1, "fg": fg}
def teil(i, n, e, fg2=None): o = dict(wo2, a="teil", i=i, n=n, e=e); o["fg"] = fg if fg2 is None else fg2; befehl(o)
# 1. falsche Kennung (Eintrag der zweiten Zeile, Name und Stelle der Zeile ASTRO PLAYROOM) -> abgelehnt
teil(isv, rows2[isv]["n"], eso); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
pruefe(GEAEND in hinweis(z), "teil, falsche Kennung: \"Die Liste hat sich geändert\"")
z = ruhig(); pruefe(not gew(z, esv) and not gew(z, eso), "teil, falsche Kennung: nichts angehakt")
hinweis_weg()
# 2. alter Listenstand (fg) -> abgelehnt
teil(isv, rows2[isv]["n"], esv, fg + 1); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
pruefe(GEAEND in hinweis(z), "teil, alter Listenstand: \"Die Liste hat sich geändert\"")
z = ruhig(); pruefe(not gew(z, esv) and not gew(z, eso), "teil, alter Listenstand: nichts angehakt")
hinweis_weg()
# 3. falscher Name (richtige Kennung) -> abgelehnt
teil(isv, rows2[isv]["n"] + "x", esv); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
pruefe(GEAEND in hinweis(z) and not gew(ruhig(), esv), "teil, falscher Name: abgelehnt, nichts angehakt")
# 4. verrutscht: Stelle der zweiten Zeile, aber Kennung und Name der Zeile ASTRO PLAYROOM -> genau diese Spielstände
teil(iso, rows2[isv]["n"], esv); z = warte_auf(lambda z: gew(z, esv), 5)
pruefe(gew(z, esv) and not gew(z, eso) and not gew(z, esp), "teil, verrutschte Stelle: die Spielstände ASTRO PLAYROOM angehakt, nicht die zweite Zeile")
befehl({"b": "rt", "a": "zu", "r": 2}); warte_auf(lambda z: not z["tv"].get("ro"))
befehl({"b": "rt", "a": "reiter", "r": 0}); warte_auf(lambda z: z["tv"].get("rr", 0) == 0 and z["tv"]["s"] == "liste", 10)
befehl({"b": "rt", "a": "auf", "r": 0, "id": ID}); warte_auf(lambda z: z["tv"].get("ro") == ID and z["tv"].get("rtt"))
wo = {"b": "rt", "r": 0, "id": ID, "rb": -1, "fg": fg}
# 5. △ in der geöffneten Kachel: Spiel dazu, die einzeln angehakten Spielstände bleiben (Prüfung 748 P2-1)
befehl(dict(wo, a="drei")); z = warte_auf(lambda z: gew(z, esp), 5)
pruefe(gew(z, esp) and gew(z, esv), "△ in der Kachel: Spiel angehakt, Spielstände bleiben angehakt")
z2 = zustand(); rr = z2["tv"].get("rtt") or []
pruefe(len(rr) > isp and rr[isp].get("z") == 2, "△: die Zeile Spiel zeigt den Haken (rtt.z)")
# 6. noch einmal △: alles Freie (das Spiel) wieder ab, die Spielstände bleiben
befehl(dict(wo, a="drei")); z = warte_auf(lambda z: not gew(z, esp), 5)
pruefe(not gew(z, esp) and gew(z, esv), "△ noch einmal: Spiel wieder ab, Spielstände bleiben")
# 7. △ auf der Kachel in der Übersicht ("alles") - wie 5.
befehl({"b": "rt", "a": "zu", "r": 0}); warte_auf(lambda z: not z["tv"].get("ro"))
befehl({"b": "rt", "a": "alles", "r": 0, "id": ID}); z = warte_auf(lambda z: gew(z, esp), 5)
pruefe(gew(z, esp) and gew(z, esv), "△ in der Übersicht: Spiel angehakt, Spielstände bleiben")
# 7a. NEU 2.0 (da_Chris86 26.12.2026 18:50, wie 1.9 "Alle an/aus"): △ in der Übersicht schaltet alles Freie ALLER Kacheln des Reiters an bzw.
# wieder ab - nie "nur einzeln" (die einzeln angehakten Spielstände bleiben in beiden Richtungen), nie Gesperrtes
def anz(z): return z["wahl"].count("1")
z = zustand(); n0 = anz(z)
befehl({"b": "taste", "t": "DREIECK"}); z = warte_auf(lambda z: anz(z) > n0, 5); n1 = anz(z)
pruefe(n1 > n0 and gew(z, esp) and gew(z, esv), "△ Alle an/aus (Übersicht): mehr angehakt (%d -> %d), auch andere Kacheln; Spiel und Spielstände angehakt" % (n0, n1))
befehl({"b": "taste", "t": "DREIECK"}); z = warte_auf(lambda z: anz(z) < n1, 5); n2 = anz(z)
pruefe(n2 < n1 and not gew(z, esp) and gew(z, esv), "△ Alle an/aus noch einmal: alles Freie wieder ab (%d -> %d), die einzeln angehakten Spielstände bleiben" % (n1, n2))
# 7a2. NEU 2.0 (h2, Browser): derselbe Weg als Befehl {"b":"rt","a":"alle","r":0,"fg":Listenstand} (Fußleiste △ im Browser) - alter
# Listenstand wird abgelehnt (nichts ändert sich)
z = zustand(); n0 = anz(z)
befehl({"b": "rt", "a": "alle", "r": 0, "fg": fg + 1}); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
pruefe(GEAEND in hinweis(z) and anz(ruhig()) == n0, "rt alle, alter Listenstand: abgelehnt, Auswahl unverändert (%d)" % n0)
hinweis_weg()
befehl({"b": "rt", "a": "alle", "r": 0, "fg": fg}); z = warte_auf(lambda z: anz(z) > n0, 5); n1 = anz(z)
pruefe(n1 > n0 and gew(z, esp) and gew(z, esv), "rt alle (Browser): mehr angehakt (%d -> %d), Spiel und Spielstände angehakt" % (n0, n1))
befehl({"b": "rt", "a": "alle", "r": 0, "fg": fg}); z = warte_auf(lambda z: anz(z) < n1, 5)
pruefe(anz(z) < n1 and not gew(z, esp) and gew(z, esv), "rt alle noch einmal: alles Freie wieder ab, die einzeln angehakten Spielstände bleiben")
# 7a3. NEU 2.0 (h2): Kachelfelder der Übersicht - "gn" (Größe ohne Gesperrtes, wie am Fernseher) an jeder Kachel, "np" nur bei nicht installierten
st, d = get("/liste?k=" + K); L0 = json.loads(d); tt0 = L0["reiter"][0]["t"]
pruefe(all("gn" in q for q in tt0) and not any(q.get("np") and q.get("inst") for q in tt0), "Kacheln: gn an allen %d Kacheln, np nie bei installierten" % len(tt0))
# Prüfung 750 P3-12: der WERT von gn wie am Fernseher - der Kopf der geöffneten Kachel (rkopf = rt_liste_kopf mit rt_netto) endet mit
# derselben Größe. Geprüft: bis zu 3 Kacheln mit Gesperrtem (gn != g) aus allen Reitern und ASTRO PLAYROOM; vorher fertig zählen
warte_auf(lambda z: not z.get("hg_g"), 60); st, d = get("/liste?k=" + K); L0 = json.loads(d)
mg = [(r["r"], q) for r in L0["reiter"] for q in r["t"] if q.get("gn") != q.get("g")]
print("INFO 7a3: %d Kacheln mit Gesperrtem (gn != g): %s" % (len(mg), [q["n"] for r, q in mg][:8]))
for r, q in mg[:3] + [(0, q) for q in L0["reiter"][0]["t"] if q["id"] == ID]:
    befehl({"b": "rt", "a": "reiter", "r": r}); warte_auf(lambda z: z["tv"].get("rr", 0) == r and z["tv"]["s"] == "liste", 10)
    befehl({"b": "rt", "a": "auf", "r": r, "id": q["id"]}); z = warte_auf(lambda z: z["tv"].get("ro") == q["id"] and z["tv"].get("rkopf"), 10)
    kopf = z["tv"].get("rkopf") or ""
    pruefe(z["tv"].get("ro") == q["id"] and kopf.endswith(" · " + q["gn"]), "gn wie am Fernseher: %s - Browser %r (g %r), Kopf am Fernseher %r" % (q["n"], q["gn"], q["g"], kopf))
    befehl({"b": "rt", "a": "zu", "r": r}); warte_auf(lambda z: not z["tv"].get("ro"), 10)
befehl({"b": "rt", "a": "reiter", "r": 0}); warte_auf(lambda z: z["tv"].get("rr", 0) == 0 and z["tv"]["s"] == "liste", 10)
# 7a4. NEU 2.0 (h2, da_Chris86 26.12.2026 18:51): Sortierung per Klick in der Kopfzeile {"b":"sort","s":"az"|"gr"} - wie Optionen → Reihenfolge
s0 = zustand()["tv"].get("sort"); s1 = "az" if s0 != "az" else "gr"
befehl({"b": "sort", "s": s1}); z = warte_auf(lambda z: z["tv"].get("sort") == s1, 5)
pruefe(z["tv"].get("sort") == s1, "sort: Reihenfolge umgeschaltet (%s -> %s)" % (s0, z["tv"].get("sort")))
befehl({"b": "sort", "s": s1}); z = ruhig(); pruefe(z["tv"].get("sort") == s1, "sort doppelt geklickt: bleibt %s" % s1)
befehl({"b": "sort", "s": s0}); z = warte_auf(lambda z: z["tv"].get("sort") == s0, 5); pruefe(z["tv"].get("sort") == s0, "sort zurück (%s)" % s0)
# 7a5. ui_loesch 27.12.2026 (Befunde B1/L1/L2, Ziel "2.0 genau wie 1.9"): △ "Alle an/aus" der Übersicht nach der Regel von 1.9 "ganzen Bereich
# wählen" (ablauf_bereich_setzen): AN hakt nie Rotes/"nur einzeln" an (einzeln Angehaktes bleibt dabei), AUS nimmt ALLES im Reiter heraus -
# auch einzeln Angehaktes; andere Reiter bleiben. △ in der Kachel (wie 1.9 Block-Haken): AUS nimmt ebenso alles der Kachel heraus.
st, d = get("/liste?k=" + K); L5 = json.loads(d); LE = L5["e"]
def eintraege(r, tid=None): return {u["e"] for t in L5["reiter"][r]["t"] if tid is None or t["id"] == tid for b in t["bl"] for u in b["t"]}
E0 = eintraege(0); ID5 = next((t["id"] for t in L5["reiter"][0]["t"] if t["n"] == "Echtes Spiel"), None); E5 = eintraege(0, ID5) if ID5 else set()
ee = sorted(i for i in E5 if LE[i].get("e") and not LE[i].get("x"))   # nur einzeln wählbar, nicht gesperrt (Aufnahmen ...)
pruefe(len(ee) >= 1 and esv not in E0, "7a5: Kachel \"Echtes Spiel\" mit einem nur einzeln wählbaren Eintrag (%s), Spielstände nicht im Reiter Spiele" % ee[:3])
if ee:
    e1 = ee[0]
    befehl({"b": "wahl", "i": e1, "fg": fg}); z = warte_auf(lambda z: gew(z, e1), 5)
    pruefe(gew(z, e1), "7a5: einzeln angehakt: %s" % LE[e1]["n"])
    n0 = anz(z); befehl({"b": "rt", "a": "alle", "r": 0, "fg": fg}); z = warte_auf(lambda z: anz(z) > n0, 5)
    rot_an = [LE[i]["n"] for i in E0 if gew(z, i) and i != e1 and LE[i].get("a") == "r"]
    usb_an = [LE[i]["n"] for i in E0 if gew(z, i) and LE[i].get("o") == "USB"]
    pruefe(anz(z) > n0 and gew(z, e1) and not rot_an and not usb_an, "△ Alle an (Übersicht): mehr angehakt (%d -> %d), einzeln Angehaktes bleibt, nichts Rotes (%s) und nichts vom USB-Laufwerk (%s) dazu" % (n0, anz(z), rot_an[:3], usb_an[:3]))
    befehl({"b": "rt", "a": "alle", "r": 0, "fg": fg}); z = warte_auf(lambda z: not gew(z, e1), 5)
    rest = [LE[i]["n"] for i in E0 if gew(z, i) and not LE[i].get("x")]
    pruefe(not rest and gew(z, esv), "△ Alle aus (Übersicht): ALLES im Reiter heraus, auch das einzeln Angehakte (wie 1.9; übrig: %s); Spielstände (Weiteres) bleiben" % rest[:3])
    befehl({"b": "wahl", "i": e1, "fg": fg}); warte_auf(lambda z: gew(z, e1), 5)
    befehl({"b": "rt", "a": "alles", "r": 0, "id": ID5}); z = warte_auf(lambda z: sum(gew(z, i) for i in E5) > 1, 5)
    pruefe(gew(z, e1) and sum(gew(z, i) for i in E5) > 1, "△ in der Kachel (an): alles Freie dazu, das einzeln Angehakte bleibt")
    befehl({"b": "rt", "a": "alles", "r": 0, "id": ID5}); z = warte_auf(lambda z: not gew(z, e1), 5)
    rest = [LE[i]["n"] for i in E5 if gew(z, i) and not LE[i].get("x")]
    pruefe(not rest and not gew(z, e1), "△ in der Kachel (aus): alles der Kachel heraus, auch das einzeln Angehakte (wie 1.9 Block-Haken; übrig: %s)" % rest[:3])
befehl({"b": "rt", "a": "alles", "r": 0, "id": ID}); z = warte_auf(lambda z: gew(z, esp), 5)   # Stand wie nach 7 für die folgenden Schritte
# 7b. Markierung folgt beim Neusortieren (Prüfung 748 P2-4): Kachel "Echtes Spiel", Zeile "Unfertige Aufnahme" markieren, Reihenfolge
# (Optionen) umschalten - die Markierung bleibt auf derselben Zeile, auch wenn sie an eine andere Stelle rückt. Der Lauf vergrößert dafür im
# Testbaum die unfertige Aufnahme (lauf_browser_tv.sh), sonst stünde sie in beiden Reihenfolgen an derselben Stelle.
st, d = get("/liste?k=" + K); L = json.loads(d)
ID2 = next((t["id"] for t in L["reiter"][0]["t"] if t["n"] == "Echtes Spiel"), None)
befehl({"b": "rt", "a": "auf", "r": 0, "id": ID2}); z = warte_auf(lambda z: z["tv"].get("ro") == ID2 and z["tv"].get("rtt"))
rows2 = z["tv"].get("rtt") or []; eu = next((r["e"] for r in rows2 if r["n"].startswith("Unfertige")), None)
def markiere(passt):   # Prüfung 749: je Tastendruck warten, bis die Markierung wirklich weitergerückt ist (unter Last kam die Anzeige zu spät)
    for _ in range(40):
        z = zustand(); rr = z["tv"].get("rtt") or []; f = z["tv"].get("rtf", 0)
        if f < len(rr) and passt(rr[f]): return True
        ziel = next((i for i, r in enumerate(rr) if passt(r)), -1)
        if ziel < 0: return False
        befehl({"b": "taste", "t": "RUNTER" if ziel > f else "HOCH"}); warte_auf(lambda z: z["tv"].get("rtf", 0) != f, 10)
    return False
# NEU 2.0 (h2): "zeile" (Bildlaufleiste im Browser) markiert nur - kein Haken; falsche Kennung abgelehnt
w0 = zustand()["wahl"]; iz = len(rows2) - 1
befehl({"b": "rt", "a": "zeile", "r": 0, "id": ID2, "rb": -1, "fg": fg, "i": iz, "n": rows2[iz]["n"], "e": rows2[iz]["e"]}); z = warte_auf(lambda z: z["tv"].get("rtf") == iz, 5)
pruefe(z["tv"].get("rtf") == iz and z["wahl"] == w0, "zeile: letzte Zeile markiert (%s), nichts angehakt" % z["tv"].get("rtf"))
# Prüfung 750 P3-12: Stelle und Name der Zeile 0, Kennung einer DRITTEN Zeile m - würde der Befehl fälschlich gelten, stünde die Markierung
# danach auf 0 oder m, nie auf iz (vorher Kennung von iz: der Teil "Markierung bleibt" konnte nie fehlschlagen)
im = next((m for m in range(1, iz) if rows2[m]["n"] != rows2[0]["n"] and rows2[m]["e"] != rows2[iz]["e"]), -1)
pruefe(im > 0, "zeile: dritte Zeile für den Fall \"falsche Kennung\" vorhanden (%d Zeilen)" % len(rows2))
befehl({"b": "rt", "a": "zeile", "r": 0, "id": ID2, "rb": -1, "fg": fg, "i": 0, "n": rows2[0]["n"], "e": rows2[im]["e"]}); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
pruefe(GEAEND in hinweis(z) and ruhig()["tv"].get("rtf") == iz, "zeile, falsche Kennung: abgelehnt, Markierung bleibt (Zeile %s, erwartet %d)" % (zustand()["tv"].get("rtf"), iz))
hinweis_weg()
markiere(lambda r: r.get("e") == eu)
z = zustand(); pruefe(eu is not None and z["tv"]["rtt"][z["tv"].get("rtf", 0)]["e"] == eu, "Echtes Spiel: Zeile \"Unfertige Aufnahme\" markiert")
def sort_um():
    befehl({"b": "taste", "t": "OPTIONS"}); z = warte_auf(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 10)
    o = (z["tv"].get("optionen") or {}).get("z", []); ix = next((n for n, q in enumerate(o) if q.get("id") == 3), -1)
    vor = z["tv"].get("sort"); befehl({"b": "klick", "wo": "opt", "i": ix}); warte_auf(lambda z: z["tv"].get("sort") != vor, 10)
    befehl({"b": "taste", "t": "KREIS"}); return warte_auf(lambda z: not z["tv"].get("opt"), 10)
for runde in (1, 2):
    vorher = [r["e"] for r in zustand()["tv"]["rtt"]]
    z = sort_um(); nach = [r["e"] for r in z["tv"]["rtt"]]; f = z["tv"].get("rtf", 0)
    pruefe(vorher != nach, "Reihenfolge umgeschaltet (%s): die Zeilen stehen anders (%s -> %s)" % (z["tv"].get("sort"), vorher, nach))
    pruefe(z["tv"].get("ro") == ID2 and nach[f] == eu, "... die Markierung ist mitgewandert (Zeile %d = Eintrag %s, erwartet %s)" % (f, nach[f], eu))
# ... ebenso ein geöffneter Teil: "Bilder & Videos" öffnen, 2. Aufnahme markieren, Reihenfolge umschalten - Teil und Markierung bleiben
z = zustand(); rows2 = z["tv"]["rtt"]; ia = next((i for i, r in enumerate(rows2) if r.get("k") == 4 and r.get("o")), -1)
befehl({"b": "rt", "a": "teil", "r": 0, "id": ID2, "rb": -1, "fg": fg, "i": ia, "n": rows2[ia]["n"], "e": rows2[ia]["e"]}); z = warte_auf(lambda z: z["tv"].get("rb", -1) >= 0)
befehl({"b": "taste", "t": "RECHTS"}); z = warte_auf(lambda z: z["tv"].get("rtf") == 1, 10)
ea = [r["e"] for r in z["tv"]["rtt"]]; em = ea[1] if len(ea) > 1 else None; rb0 = z["tv"].get("rb")
for runde in (1, 2):
    z = sort_um(); tv = z["tv"]; e2 = [r["e"] for r in tv.get("rtt") or []]
    pruefe(tv.get("rb", -1) >= 0 and e2 == ea and e2[tv.get("rtf", 0)] == em, "geöffneter Teil nach Umschalten (%s): derselbe Teil, dieselbe Aufnahme markiert (Teil %s -> %s)" % (tv.get("sort"), rb0, tv.get("rb")))
befehl({"b": "taste", "t": "KREIS"}); warte_auf(lambda z: z["tv"].get("rb", -1) < 0)
befehl({"b": "rt", "a": "zu", "r": 0}); warte_auf(lambda z: not z["tv"].get("ro"))
# 7c. Nach Konto geteilte Zeile (Prüfung 749 P3-1): Kachel ASTRO's PLAYROOM (PPSA01325), Trophäen-Fortschritt NPWR20188_00 auf zwei Konten,
# Konto 2 hat dazu die größere Kopie NPWR20188_00_BK (Testbaum in lauf_browser_tv.sh kb_lauf). Die Zeile "Konto 2" hat als Kopf ihren ersten
# Eintrag; wenn das Zählen fertig wird, ordnet der Kern die Teile nach Größe und der erste Eintrag wechselt. Dafür zählt dieser Hintergrund
# langsam (VORSCHAU_ZAEHLEN): neu nachschauen, das Warten auf die Größen abbrechen -> die Liste ist da, während weiter gezählt wird.
ID3 = "KAT3"; R3 = 2   # ui19 (Entscheidung 22:43): Trophäen unter Weiteres -> Kachel "Trophäen" (vorher Kachel PPSA01325)
def zaehlt(z): return bool(z.get("hg_g"))
def k2(r): return r.get("k") == 3 and r.get("kl", 0) in (1, 2) and "Konto 2" in (r.get("u") or "")
# F-032 (Gesamttests 27.12.2026 21:03 und 21:52): beim nächsten Nachschauen stand im ersten Augenblick noch der Stand der letzten Suche da (über 60 %) - der Test
# hielt die Suche deshalb für fertig und brach sie selbst ab. Ein neues Nachschauen muss bei 0 anfangen
pz_anfang = []
def nachschauen_neu():
    befehl({"b": "nachschauen"})
    z = warte_auf(lambda z: z["tv"]["s"] == "suche", 10); pz_anfang.append((z["tv"].get("suche") or {}).get("pz", 0))
def zyklus():
    nachschauen_neu()
    warte_auf(lambda z: z["tv"]["s"] == "suche" and (z["tv"].get("suche") or {}).get("pz", 0) > 60, 60)   # über 60 % = Suche fertig, Größen zählen
    befehl({"b": "abbrechen"}); warte_auf(lambda z: z["tv"]["s"] == "nachher", 30)
    befehl({"b": "rt", "a": "reiter", "r": R3}); warte_auf(lambda z: z["tv"]["s"] == "liste" and z["tv"].get("rr", 0) == R3, 10)
    befehl({"b": "rt", "a": "auf", "r": R3, "id": ID3})
    return warte_auf(lambda z: z["tv"].get("ro") == ID3 and any(k2(r) for r in z["tv"].get("rtt") or []), 10)
def zu():
    if zustand()["tv"].get("rb", -1) >= 0: befehl({"b": "taste", "t": "KREIS"}); warte_auf(lambda z: z["tv"].get("rb", -1) < 0, 10)
    befehl({"b": "rt", "a": "zu", "r": R3}); warte_auf(lambda z: not z["tv"].get("ro"), 10)
# a) Zeile "Konto 2" markiert, das Zählen wird fertig - die Markierung bleibt auf ihr. Wird schon vor dem Markieren fertig gezählt (Last),
#    ist der Fall nicht geprüft: dann noch einmal (höchstens 3-mal)
ok = False; e_vor = None
for versuch in range(3):
    z = zyklus(); e_vor = next((r["e"] for r in z["tv"].get("rtt") or [] if k2(r)), None)
    ok = e_vor is not None and markiere(k2) and zaehlt(zustand())
    if ok: break
    print("INFO 7c a: nicht geprüft (Versuch %d: Zählen schon fertig oder Zeile nicht markiert) - noch einmal" % (versuch + 1)); zu()
pruefe(ok, "7c: Zeile \"Trophäen – Konto 2\" markiert, während noch gezählt wird")
z = warte_auf(lambda z: not zaehlt(z), 60); rr = z["tv"].get("rtt") or []; f = z["tv"].get("rtf", 0)
e_nach = next((r["e"] for r in rr if k2(r)), None)
pruefe(e_vor is not None and e_nach is not None and e_nach != e_vor, "Zählen fertig: der erste Eintrag der Zeile Konto 2 hat gewechselt (%s -> %s)" % (e_vor, e_nach))
pruefe(z["tv"].get("ro") == ID3 and f < len(rr) and k2(rr[f]), "... die Markierung steht weiter auf der Zeile Konto 2 (Zeile %d)" % f)
zu()
# b) Zeile "Konto 2" aufgeklappt, der erste Teil markiert; das Zählen wird fertig und tauscht die beiden Teile - die Zeile bleibt aufgeklappt, die
#    Markierung folgt ihrem Eintrag
ok = False; teile_vor = []; em = None
def kinder(z): return [r for r in z["tv"].get("rtt") or [] if r.get("kl") == 3]
for versuch in range(3):
    z = zyklus(); rr = z["tv"].get("rtt") or []; i2 = next((i for i, r in enumerate(rr) if k2(r)), -1)
    if i2 >= 0:
        befehl({"b": "rt", "a": "klapp", "r": R3, "id": ID3, "rb": -1, "fg": z["fg"], "i": i2, "n": rr[i2]["n"], "e": rr[i2]["e"], "kl": 1})
        z = warte_auf(lambda z: len(kinder(z)) == 2, 10); teile_vor = [r["e"] for r in kinder(z)]
        befehl({"b": "taste", "t": "RUNTER"}); z = warte_auf(lambda z: z["tv"].get("rtf") == i2 + 1, 10)
    zz = zustand(); rr = zz["tv"].get("rtt") or []; f = zz["tv"].get("rtf", 0); em = rr[f]["e"] if f < len(rr) and rr[f].get("kl") == 3 else None
    ok = len(teile_vor) == 2 and em == teile_vor[0] and zaehlt(zz)
    if ok: break
    print("INFO 7c b: nicht geprüft (Versuch %d: Teile %s, markiert %s, zählt %s) - noch einmal" % (versuch + 1, teile_vor, em, zaehlt(zz))); zu()
pruefe(ok, "7c: Zeile \"Konto 2\" aufgeklappt (%s, markiert: erster Teil), während noch gezählt wird" % teile_vor)
z = warte_auf(lambda z: not zaehlt(z), 60); tv = z["tv"]; rr = tv.get("rtt") or []; e2 = [r["e"] for r in kinder(z)]; f = tv.get("rtf", 0)
pruefe(tv.get("ro") == ID3 and len(e2) == 2, "Zählen fertig: die Zeile Konto 2 bleibt aufgeklappt (%d Teile)" % len(e2))
pruefe(e2 == teile_vor[::-1] and f < len(rr) and rr[f].get("kl") == 3 and rr[f]["e"] == em,
       "... die Teile haben getauscht (%s -> %s), die Markierung steht weiter auf Eintrag %s (Zeile %s)" % (teile_vor, e2, em, f))
zu()
# 7d. NEU 2.0 (da_Chris86 26.12.2026): nach "Nochmal nachschauen" bzw. jedem neuen Nachschauen immer die Übersicht - nicht die zuletzt
# geöffnete Kachel
befehl({"b": "rt", "a": "reiter", "r": R3}); warte_auf(lambda z: z["tv"].get("rr", 0) == R3, 10)
befehl({"b": "rt", "a": "auf", "r": R3, "id": ID3}); z = warte_auf(lambda z: z["tv"].get("ro") == ID3, 10)
pruefe(z["tv"].get("ro") == ID3, "7d: Kachel %s geöffnet" % ID3)
nachschauen_neu()
warte_auf(lambda z: z["tv"]["s"] == "suche" and (z["tv"].get("suche") or {}).get("pz", 0) > 60, 60)
befehl({"b": "abbrechen"}); warte_auf(lambda z: z["tv"]["s"] == "nachher", 30)
befehl({"b": "rt", "a": "reiter", "r": 0}); z = warte_auf(lambda z: z["tv"]["s"] == "liste", 10)
pruefe(z["tv"]["s"] == "liste" and not z["tv"].get("ro"), "7d: nach neuem Nachschauen die Übersicht (ro = %r)" % z["tv"].get("ro"))
pruefe(len(pz_anfang) >= 3 and max(pz_anfang) < 50, "Nochmal nachschauen beginnt vorn, nicht beim Stand der letzten Suche (erste Anzeige: %s %%)" % pz_anfang)
# 8. Tafel Sichern & Zurückholen offen: "rt" ändert nichts darunter (P3-5)
befehl({"b": "taste", "t": "OPTIONS"}); z = warte_auf(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 5)
opts = (z["tv"].get("optionen") or {}).get("z", []); ix = next((n for n, o in enumerate(opts) if o.get("id") == 9), -1)
befehl({"b": "klick", "wo": "opt", "i": ix}); z = warte_auf(lambda z: z["tv"].get("si_offen"), 5)
pruefe(bool(z["tv"].get("si_offen")), "Tafel Sichern & Zurückholen offen")
z = z if "wahl" in z else warte_auf(lambda z: "wahl" in z, 10)   # unter Last fehlt "wahl" kurz nach dem Öffnen der Tafel (Gesamttest 749)
w0 = z["wahl"]
for o in ({"b": "rt", "a": "alles", "r": 0, "id": ID}, {"b": "rt", "a": "auf", "r": 0, "id": ID}, {"b": "rt", "a": "reiter", "r": 1}): befehl(o)
z = ruhig(); z = z if "wahl" in z else warte_auf(lambda z: "wahl" in z, 10); pruefe(z.get("wahl") == w0 and not z["tv"].get("ro") and z["tv"].get("rr", 0) == 0, "Tafel offen: \"rt\" (alles, auf, reiter) ändert nichts")
# 9. "sp": Kachel öffnen (kk) und □ (kq) nur mit passender Kennung (x bzw. fx)
def kac(z): return (z["tv"].get("sp") or {}).get("kac") or {}
befehl({"b": "sp", "a": "tab", "k": 0}); z = warte_auf(lambda z: kac(z).get("z") and kac(z).get("e") == 0, 15)
kc = kac(z); zl = kc.get("z") or []; top = kc.get("top") or 0
pruefe(len(zl) >= 2 and all("x" in k for k in zl) and "fx" in kc, "Sichern: Kacheln mit Kennung (x, fx)")
if len(zl) >= 2:
    j = 1
    befehl({"b": "sp", "a": "kk", "e": 0, "i": top + j, "t": zl[j].get("t", ""), "x": zl[0]["x"]}); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
    pruefe(GEAEND in hinweis(z) and kac(ruhig()).get("e") == 0, "kk, falsche Kennung: abgelehnt, bleibt in der Übersicht")
    hinweis_weg()
    befehl({"b": "sp", "a": "kk", "e": 0, "i": top + j, "t": zl[j].get("t", ""), "x": -1}); z = ruhig()
    pruefe(kac(z).get("e") == 0, "kk ohne Kennung: abgelehnt")
    hinweis_weg()
    def an(z): return (z["tv"].get("sp") or {}).get("an") or 0
    z = zustand(); a0 = an(z); kc = kac(z)
    befehl({"b": "sp", "a": "kq", "e": 0, "x": (kc.get("fx") or 0) + 1}); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
    pruefe(GEAEND in hinweis(z) and an(ruhig()) == a0, "kq, falsche Kennung: abgelehnt, Auswahl unverändert (%d)" % a0)
    hinweis_weg()
    # Prüfung 750 P3-7: kk/kq/kv nur für die Liste, die der Browser zeigte - Seite Sichern/Zurückholen "tb" und Reiter "r" (wie fern_seite.html spReiter)
    def spr(z):
        o = z["tv"].get("sp") or {}; b = o.get("ber") or []; bi = o.get("bi") or 0; k = b[bi].get("k") if 0 <= bi < len(b) else 1
        return {"tb": o.get("tab") or 0, "r": 1 if k == 6 else 2 if k == 5 else 0}
    z = zustand(); kc = kac(z); sr = spr(z); fk0 = kc.get("fok")
    for name, falsch in (("andere Seite (Zurückholen)", {"tb": 1 - sr["tb"]}), ("anderer Reiter", {"r": (sr["r"] + 1) % 3})):
        befehl(dict({"b": "sp", "a": "kq", "e": 0, "x": kc.get("fx")}, **dict(sr, **falsch))); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
        pruefe(GEAEND in hinweis(z) and an(ruhig()) == a0, "kq, %s: abgelehnt, Auswahl unverändert (%d)" % (name, a0))
        hinweis_weg()
    befehl(dict({"b": "sp", "a": "kv", "e": 0, "x": kc.get("fx")}, **dict(sr, tb=1 - sr["tb"]))); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
    pruefe(GEAEND in hinweis(z) and kac(ruhig()).get("fok") == fk0, "kv, andere Seite: abgelehnt, Markierung bleibt (%s)" % fk0)
    hinweis_weg()
    befehl(dict({"b": "sp", "a": "kk", "e": 0, "i": top + j, "t": zl[j].get("t", ""), "x": zl[j]["x"]}, **dict(sr, r=(sr["r"] + 1) % 3))); z = warte_auf(lambda z: GEAEND in hinweis(z), 5)
    pruefe(GEAEND in hinweis(z) and kac(ruhig()).get("e") == 0, "kk, anderer Reiter: abgelehnt, bleibt in der Übersicht")
    hinweis_weg()
    z = zustand(); kc = kac(z)
    befehl(dict({"b": "sp", "a": "kq", "e": 0, "x": kc.get("fx")}, **spr(z))); z = warte_auf(lambda z: an(z) != a0, 5)
    pruefe(an(z) != a0, "kq mit Kennung, Seite und Reiter: alle Kacheln des Reiters umgeschaltet (%d -> %d)" % (a0, an(z)))
    befehl(dict({"b": "sp", "a": "kq", "e": 0, "x": kac(z).get("fx")}, **spr(z))); warte_auf(lambda z: an(z) == a0, 5)   # wieder wie vorher
    pruefe(an(zustand()) == a0, "kq noch einmal: wieder wie vorher (%d)" % a0)
    z = zustand(); kc = kac(z); zl = kc.get("z") or []; top = kc.get("top") or 0
    # verrutscht: Stelle top, aber Kennung und Name der Kachel j -> öffnet Kachel j; zurück (○) steht die Markierung auf ihr
    befehl(dict({"b": "sp", "a": "kk", "e": 0, "i": top, "t": zl[j].get("t", ""), "x": zl[j]["x"]}, **spr(z))); z = warte_auf(lambda z: kac(z).get("e") == 1, 5)
    pruefe(kac(z).get("e") == 1, "kk, verrutschte Stelle mit Kennung: Kachel geöffnet")
    befehl({"b": "taste", "t": "KREIS"}); z = warte_auf(lambda z: kac(z).get("e") == 0, 5)
    pruefe(kac(z).get("e") == 0 and kac(z).get("fok") == top + j, "... und zwar die gemeinte Kachel (Markierung %s, erwartet %d)" % (kac(z).get("fok"), top + j))
print("ZUSAMMEN: %d Fehler, %d OK" % (FEHL, OK))
sys.exit(1 if FEHL else 0)
