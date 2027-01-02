# PS5 Cleanup 2.0 - Regeln für die ganze Liste statt für einzelne Fälle (da_Chris86 30.12.2026: "Das muss doch jetzt langsam mal sitzen", "PS5 und PS4-Spiele
# werden immer nach dem gleichen Schema installiert"). Was ein Spiel hinterlässt, liegt immer an denselben Stellen - dieser Test wirft zufällig Reste an diese
# Stellen (Spiele mit und ohne Kachel, mit bekanntem und unbekanntem Namen) und prüft danach JEDE Kachel in allen drei Reitern:
#   R1  ein Spiel steht unter Sonstiges in genau einer Zeile, "Reste (n)" stimmt mit der Zahl seiner Reste überein
#   R2  keine Zeile sagt "unbekannt", wenn die eingebaute Namensliste oder eine andere Zeile den Namen kennt
#   R3  hat ein Spiel eine eigene Kachel, liegen seine Reste dort und nicht unter Sonstiges
#   R6  Medien-App (Art 66048) steht unter Medien, dort heißt es "App", nie "mit dem Spiel" (F-067); bei einem Spiel, in dessen Ordner nur Bild und sce_sys liegen, steht das dabei (F-071)
#   R7  die oberste Zeile jeder Kachel und der Kasten unten links sagen dasselbe (F-070)
#   R8  keine Zeile unter Spiele oder Medien heißt nur wie ein Konto (F-072)
#   R5  was in Sonys Ordnern liegt, heißt nie "neu herunterladen" (F-064: Trophäen-Statistik)
#   R4  Farbe und Satz einer Zeile widersprechen sich nie (rot + "nichts geht verloren", grün + "endgültig weg")
# python3 -I test_regeln.py baum <w> <startwert>   |   python3 -I test_regeln.py pruefen <w> http://127.0.0.1:<port>
import json, os, random, re, sys, time, urllib.request
ART = {"http": "Web-Zwischenspeicher", "playgo": "Installationsdaten (PlayGo)", "liz": "Fake-Lizenz", "ac": "Zusatzinhalt-Infos"}
# Reste, wie sie am 30.12.2026 auf der .24 (13.60) lagen - Startwert 0 ist genau dieser Stand
FEST = {"PPSA01316": "http playgo", "PPSA14299": "http playgo", "CUSA15133": "http", "PPSA02438": "http", "PPSA02180": "http playgo", "PPSA09347": "http playgo", "PPSA19461": "http playgo",
        "PPSA05990": "http playgo", "CUSA09771": "http", "CUSA00970": "http", "PPSA32852": "http", "PPSA02633": "playgo ac", "PPSA04263": "playgo", "CUSA02356": "liz", "CUSA08519": "liz ac", "CUSA09172": "liz"}
BEKANNT = list(FEST) + ["CUSA00419", "PPSA03420", "CUSA00207", "CUSA07408", "PPSA01521"]
def installiert(W):
    d = W + "/user/app"; return sorted(x for x in (os.listdir(d) if os.path.isdir(d) else []) if re.fullmatch(r"(CUSA|PPSA)\d{5}", x) and os.listdir(d + "/" + x))
def baum(W, start):
    z = random.Random(start); reste = {k: v.split() for k, v in FEST.items()} if start == 0 else {}
    if start:
        ids = z.sample(BEKANNT, 12) + ["%s9%04d" % (z.choice(("PPSA", "CUSA")), z.randrange(8000, 9999)) for _ in range(6)]; da = installiert(W); ids += z.sample(da, min(6, len(da)))
        for i in ids: reste[i] = z.sample(list(ART), z.choice((1, 1, 2, 2, 3, 4)))
        for i in ids:
            if "liz" in reste[i] and z.random() < .5: reste[i].append("liz2")
        # Trophäen-Liste nur unter np_uds, ein Konto hat Fortschritt (Prüfung 788 P3-1) - und eine ganz ohne Fortschritt
        for n, wo in (("NPWR97001_00", "/user/np_uds/nobackup/conf/"), ("NPWR97002_00", "/user/trophy/conf/")):
            os.makedirs(W + wo + n, exist_ok=True); open(W + wo + n + "/TROPHY.TRP", "wb").write(b"x" * 64)
        os.makedirs(W + "/user/home", exist_ok=True); ko = (sorted(x for x in os.listdir(W + "/user/home") if re.fullmatch("[0-9a-f]{8}", x)) or ["10000001"])[0]
        # Trophäen-Statistik (F-064): eine zu einem Spiel, das weg ist
        os.makedirs(W + "/user/home/%s/np_uds/nobackup/stats/NPWR97003_00" % ko, exist_ok=True); open(W + "/user/home/%s/np_uds/nobackup/stats/NPWR97003_00/stats.dat" % ko, "wb").write(b"x" * 64)
        os.makedirs(W + "/user/home/%s/trophy/data/NPWR97001_00" % ko, exist_ok=True); open(W + "/user/home/%s/trophy/data/NPWR97001_00/trophy.img" % ko, "wb").write(b"x" * 64)
        cd = W + "/user/home/%s/savedata_prospero_for_cloud/sync" % ko; os.makedirs(cd, exist_ok=True); open(cd + "/PPSA97103.dat", "wb").write(b"c" * 64)   # F-072: Notiz zu einem Spiel, von dem nur noch ein Bild da ist
        bd = W + "/user/av_contents/photo/NPXS40087/PPSA97103/0a1"; os.makedirs(bd, exist_ok=True); open(bd + "/20261201_101010_00000001.png", "wb").write(b"b" * 700)
        for i, art, nm, datei in (("PPSA97101", 0, "Leerkachel Probe", None), ("PPSA97102", 66048, "Medienprobe", "app.pkg"), ("PPSA97104", 0, "Leerkachel mit Zusatz", None)):   # F-071, F-067
            os.makedirs(W + "/user/app/%s/sce_sys" % i, exist_ok=True); os.makedirs(W + "/user/appmeta/" + i, exist_ok=True); open(W + "/user/app/%s/icon0.png" % i, "wb").write(b"p" * 90)
            if datei: open(W + "/user/app/%s/%s" % (i, datei), "wb").write(b"p" * 9000)
            json.dump({"titleId": i, "applicationCategoryType": art, "localizedParameters": {"defaultLanguage": "en-US", "en-US": {"titleName": nm}}}, open(W + "/user/appmeta/%s/param.json" % i, "w"))
        os.makedirs(W + "/user/addcont/PPSA97104/DLCPROBE00000001", exist_ok=True); open(W + "/user/addcont/PPSA97104/DLCPROBE00000001/ac.pkg", "wb").write(b"d" * 500)   # Prüfung 790 P2
    for i, arten in reste.items():
        for a in arten:
            if a == "http": os.makedirs(W + "/system_data/httpcache/nobackup/" + i, exist_ok=True)
            elif a == "playgo": os.makedirs(W + "/user/playgo/app/EP0001-%s_00-ABCDEFGHIJKLMNOP" % i, exist_ok=True)
            elif a == "ac": os.makedirs(W + "/user/appmeta/addcont/" + i, exist_ok=True)
            else:   # "liz2": dazu die Lizenz eines Zusatzinhalts - zwei gleichartige Reste
                os.makedirs(W + "/user/license", exist_ok=True)
                for x in ("rif", "idx"): open(W + "/user/license/fakeEP0001-%s_00%s.%s" % (i, "-ZUSATZINHALT0001" if a == "liz2" else "", x), "wb").write(b"l" * 80)
    json.dump({"reste": reste, "start": start}, open(W + "/../regeln.json", "w"))
if sys.argv[1] == "baum": baum(sys.argv[2], int(sys.argv[3])); sys.exit(0)
W, B = sys.argv[2:4]; R = json.load(open(W + "/../regeln.json")); reste = R["reste"]; FEHL = 0
def get(p, t=10):
    with urllib.request.urlopen(B + p, timeout=t) as r: return r.read()
K = re.search(rb'name="k" content="([^"]*)"', get("/")).group(1).decode()
def zustand(): return json.loads(get("/zustand?v=0&k=" + K))
def befehl(o):
    r = urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(r, timeout=10) as x: x.read()
def warte(f, s=15):
    b = time.time() + s
    while time.time() < b:
        z = zustand()
        try:
            if f(z): return z
        except Exception: pass
        time.sleep(0.1)
    return zustand()
def pruefe(ok, was):
    global FEHL
    if not ok: FEHL += 1
    print(("OK   " if ok else "FEHLT ") + "Regeln %d: %s" % (R["start"], was))
KENN = re.compile(r"(?:CUSA|PPSA)\d{5}")
warte(lambda z: z["tv"]["s"] in ("start", "nachher", "liste"), 30); befehl({"b": "nachschauen"}); z = warte(lambda z: z["tv"]["s"] == "liste" and z.get("fg"), 60)
E = []
for _ in range(100):   # Größen fertig gezählt
    try: L = json.loads(get("/liste?k=" + K))
    except Exception: time.sleep(0.2); continue
    if L.get("reiter") and "…" not in json.dumps([t.get("g") for r in L["reiter"] for t in r["t"]], ensure_ascii=False): break
    time.sleep(0.2)
zeilen = []; f7 = []   # (Reiter, Kachel, Zeile)
for r, re_ in enumerate(L["reiter"]):
    for t in re_["t"]:
        befehl({"b": "rt", "a": "auf", "r": r, "id": t["id"]}); z = warte(lambda z: z["tv"].get("rtt"), 8)
        zeilen += [(r, t["id"], q) for q in z["tv"].get("rtt") or []]
        q0, ks = (z["tv"].get("rtt") or [{}])[0], z["tv"].get("kasten") or {}
        if ks.get("st_art") in (1, 2, 3) and q0.get("c") in ("g", "y", "r") and ks["st_art"] != {"g": 1, "y": 2, "r": 3}[q0["c"]]: f7.append((t["n"], q0["n"], q0["u"], q0["c"], ks.get("st")))
        befehl({"b": "rt", "a": "zu"}); warte(lambda z: not z["tv"].get("rtt"), 5)
kacheln = {t["id"] for r in L["reiter"][:2] for t in r["t"]}
print("INFO Regeln %d: %d Kacheln, %d Zeilen, %d Spiele mit Resten, davon %d mit eigener Kachel" % (R["start"], sum(len(r["t"]) for r in L["reiter"]), len(zeilen), len(reste), len(set(reste) & kacheln)))
so = [q for r, t, q in zeilen if t == "KAT5" and q.get("kl") != 3]
f1, f3 = [], []; da = set(installiert(W))
for i, arten in sorted(reste.items()):
    zs = [q for q in so if i in q["n"]]
    if i in kacheln:
        if zs: f3.append((i, [q["n"] for q in zs]))
        continue
    if not zs and i in da: continue   # installiert, seine Kachel trägt eine andere Kennung (zweite Fassung desselben Spiels) - die Reste liegen dort
    soll = "Reste (%d)" % len(arten) if len(arten) > 1 else ART[arten[0]]   # "liz2" steht nie allein
    if len(zs) != 1 or zs[0]["u"].split(" · ")[0] != soll: f1.append((i, soll, [(q["n"], q["u"]) for q in zs]))
pruefe(not f1, "R1 ein Spiel ist unter Sonstiges eine Zeile, die Zahl der Reste stimmt %s" % (f1[:4] or ""))
doppelt = sorted({q["n"] for q in so if sum(1 for x in so if x["n"] == q["n"]) > 1}); pruefe(not doppelt, "R1 keine zwei Zeilen unter Sonstiges heißen gleich %s" % (doppelt[:4] or ""))
name = {i: "Namensliste" for i in BEKANNT}   # Kennung -> Zeile, die ihren Namen nennt ("Name (PPSA01234)")
for r, t, q in zeilen:
    for m in re.finditer(r"(.+?) \(((?:CUSA|PPSA)\d{5})\)", q["n"]):
        if "unbekannt" not in q["n"]: name.setdefault(m.group(2), q["n"])
f2 = [(q["n"], name[i]) for r, t, q in zeilen if "unbekannt" in q["n"] for i in KENN.findall(q["n"]) if i in name]
pruefe(not f2, "R2 kein \"unbekannt\", wo der Name bekannt ist %s" % (f2[:4] or ""))
pruefe(not f3, "R3 Reste eines Spiels mit eigener Kachel liegen nicht unter Sonstiges %s" % (f3[:4] or ""))
f4 = [(t, q["n"], q["u"], q.get("c")) for r, t, q in zeilen if (q.get("c") == "r" and re.search("nichts geht verloren|neu installieren|neu laden", q["u"])) or (q.get("c") == "g" and re.search("endgültig weg|neu installieren", q["u"]))]
pruefe(not f4, "R4 Farbe und Satz jeder Zeile passen zusammen %s" % (f4[:4] or ""))
f5a = [(e["z"], e.get("pf")) for e in L["e"] if e["s"] == "neu herunterladen" and e["k"] in (3, 4, 5) and e.get("pf") and all(p.startswith(("/user/", "/system_data/")) and not p.startswith("/user/data/") for p in e["pf"])]
pruefe(not f5a, "R5 nichts aus Sonys Ordnern heißt \"neu herunterladen\" %s" % (f5a[:3] or ""))
pruefe(not f7, "R7 Zeile und Kasten sagen dasselbe %s" % (f7[:4] or ""))
f6a = [(t, q["n"], q["u"]) for r, t, q in zeilen if r == 1 and re.search("mit dem Spiel|das Spiel", q["u"])]
pruefe(not f6a, "R6 unter Medien steht nichts vom Spiel %s" % (f6a[:4] or ""))
kn = set()
for u in (os.listdir(W + "/user/home") if os.path.isdir(W + "/user/home") else []):
    try: kn.add(open(W + "/user/home/%s/username.dat" % u, "rb").read().split(b"\0")[0].decode("utf-8", "replace").strip().lower())
    except OSError: pass
f8 = [(t, q["n"], q["u"]) for r, t, q in zeilen if r < 2 and t != "PSCL00001" and (re.fullmatch(r"Konto \d+", q["n"]) or (q["n"].lower() in kn - {""}))]
pruefe(not f8, "R8 keine Zeile heißt nur wie ein Konto %s" % (f8[:4] or ""))
if R["start"]:
    cl = [q["n"] for r, t, q in zeilen if t == "PPSA97103"]; pruefe("Notiz zum Cloud-Abgleich" in cl, "R8 Notiz zum Cloud-Abgleich steht mit ihrem Namen beim Spiel %s" % cl)
    wo = {t["id"]: (r, t["n"]) for r, re_ in enumerate(L["reiter"]) for t in re_["t"]}; lk = [q for r, t, q in zeilen if t == "PPSA97101"]
    pruefe(wo.get("PPSA97102", (9,))[0] == 1, "R6 Medien-App der Art 66048 steht unter Medien %s" % (wo.get("PPSA97102"),))
    pruefe(lk and "keine Spieldatei im Ordner" in lk[0]["u"] and lk[0]["c"] == "y", "R6 Spiel, in dessen Ordner nur Bild und sce_sys liegen: \"keine Spieldatei im Ordner\" %s" % [(q["n"], q["u"], q["c"]) for q in lk])
    pruefe(not [q for r, t, q in zeilen if "keine Spieldatei im Ordner" in q["u"] and t != "PPSA97101" and os.path.exists(W + "/user/app/%s/app.pkg" % t)], "R6 \"keine Spieldatei\" steht nie bei einem Spiel mit app.pkg")
    lz = [q for r, t, q in zeilen if t == "PPSA97104"]; pruefe(lz and not any("keine Spieldatei im Ordner" in q["u"] for q in lz), "R6 mit Zusatzinhalt heißt es nicht mehr, dass nur die Kachel weggeht %s" % [(q["n"], q["u"]) for q in lz])
    tl = {n: [q["u"] for r, t, q in zeilen if n in q["n"]] for n in ("NPWR97001", "NPWR97002")}
    pruefe(tl["NPWR97002"] and all("ohne Fortschritt" in u for u in tl["NPWR97002"]) and tl["NPWR97001"] and not any("ohne Fortschritt" in u for u in tl["NPWR97001"]), "Trophäen-Liste: \"ohne Fortschritt\" nur, wenn kein Konto welchen hat %s" % tl)
# Kopf eines Spiels mit mehreren Resten: aufgeklappt sind alle Zeilen unterscheidbar, ✕ nimmt genau seine Reste, noch einmal ✕ nimmt sie wieder heraus
befehl({"b": "rt", "a": "auf", "r": 2, "id": "KAT5"}); warte(lambda z: z["tv"].get("rtt"), 8); f5, f6 = [], []; geprueft = 0
def rtt(): return zustand()["tv"].get("rtt") or []
def wahl(): return (zustand().get("wahl") or "").count("1")
for i, arten in sorted(reste.items()):
    if len(arten) < 2 or i in kacheln or geprueft >= 5: continue
    rz = rtt(); pos = [n for n, q in enumerate(rz) if i in q["n"] and q.get("kl") != 3]
    if len(pos) != 1: continue
    q = rz[pos[0]]; geprueft += 1; vor = wahl()
    for _ in range(60):   # je Taste warten, bis die Markierung weiterrückt - unter Last (Gesamttests 130/131) lief sonst eine zweite, noch nicht verarbeitete Taste hinterher und die Markierung am Ziel vorbei
        st = zustand()["tv"].get("rtf", 0)
        if st == pos[0]: break
        befehl({"b": "taste", "t": "RUNTER" if st < pos[0] else "HOCH"}); warte(lambda z: z["tv"].get("rtf", 0) != st, 5)
    if zustand()["tv"].get("rtf", 0) != pos[0]: f6.append((i, "nicht markiert")); continue
    if rtt()[pos[0]].get("kl") == 1: befehl({"b": "taste", "t": "RECHTS"}); warte(lambda z: (z["tv"].get("rtt") or [])[pos[0] + 1:][:1] and z["tv"]["rtt"][pos[0] + 1].get("kl") == 3, 8); time.sleep(0.2)   # unter Last (Gesamttest 130) war nach 0,4 s noch nichts aufgeklappt
    kinder = []; rz = rtt()
    for x in rz[pos[0] + 1:]:
        if x.get("kl") != 3: break
        kinder.append((x["n"], x["u"]))
    if len(kinder) != len(arten) or len(set(kinder)) != len(kinder): f5.append((i, arten, kinder, "Markierung auf %s statt %d" % (zustand()["tv"].get("rtf"), pos[0])))
    def n_wahl(z): return (z.get("wahl") or "").count("1")
    befehl({"b": "taste", "t": "X"}); warte(lambda z: n_wahl(z) != vor, 5); time.sleep(0.2); an = wahl(); befehl({"b": "taste", "t": "X"}); warte(lambda z: n_wahl(z) != an, 5); time.sleep(0.2); aus = wahl()
    if an - vor != len(arten) or aus != vor: f6.append((i, len(arten), vor, an, aus))
    befehl({"b": "taste", "t": "LINKS"}); warte(lambda z: not [q for q in (z["tv"].get("rtt") or [])[pos[0] + 1:][:1] if q.get("kl") == 3], 5)   # wieder zu, bevor die nächste Stelle gesucht wird
befehl({"b": "rt", "a": "zu"})
pruefe(not f5, "Reste eines Spiels aufgeklappt: jede Zeile unterscheidbar %s" % (f5[:3] or ""))
pruefe(geprueft > 0 and not f6, "✕ auf dem Kopf nimmt genau die Reste dieses Spiels, noch einmal ✕ nimmt sie heraus (%d Spiele) %s" % (geprueft, f6[:3] or ""))
pruefe(len(zeilen) > 20 and len(so) > 5, "genug Zeilen geprüft (%d, davon %d unter Sonstiges)" % (len(zeilen), len(so)))
print("ZUSAMMEN:", FEHL, "Fehler"); sys.exit(FEHL != 0)
