# NEU 2.0 (da_Chris86 28.12.2026, Konsole .43): (1) Zurückholen - ein Spiel, von dem nur Aufnahmen in der Sicherung liegen, zeigt das Bild des Spiels
# (GTA III, San Andreas, Red Dead standen nur mit Buchstaben da); (2) Rückfrage vor dem Löschen nennt ein noch offenes Spiel, auch wenn nur sein
# Spielstand gewählt ist (DRIVECLUB lag offen im Hintergrund); (3) Ergebnisseite - Bilder gibt es auch dort noch (der Browser bekam endlos 503 und
# zeigte nur das Symbol). PC-Vorschau mit Testbaum echt43, es wird nie gelöscht.   test_bilder_offen.py sicherung <w> | <Adresse>
import json, os, re, sys, time, urllib.error, urllib.request
if sys.argv[1] == "sicherung":
    p = "/user/av_contents/photo/NPXS40087/PPSA94004/0aa/20261201_100000_00000001"
    d = [{"pfad": p + e, "modus": 420, "uid": 0, "gid": 0, "zeit": 1, "groesse": 10, "sha256": "a" * 64} for e in (".jxr", ".meta")]
    j = {"format": 1, "version": "2.0", "programm": "PS5 Cleanup", "konsole": "PS5", "konto": "10000001", "firmware": "14.23", "eintraege": [
        {"schluessel": "4:" + p + ".jxr|" + p + ".meta", "bereich": 4, "block": "Aufnahmen von Grand Theft Auto IV (PPSA94004)",
         "text": "Aufnahmen von Grand Theft Auto IV (PPSA94004) – Screenshot vom 01.12.2026, 10:00", "staende": [{"zeit": 1797600000, "ablage": "staende/1-20261218-120000", "zeilen": json.dumps([{"art": "konto", "id": "10000001"}]), "dateien": d}]}]}
    o = sys.argv[2] + "/mnt/usb0/PS5-Cleanup-Sicherung/PS5"; os.makedirs(o, exist_ok=True)
    with open(o + "/inhalt.json", "w", encoding="utf-8") as f: json.dump(j, f, ensure_ascii=False)
    # F-049: Sonys Liste der Aufnahmen (nachgebaut) - alle Bilder von Grand Theft Auto VI gehören Konto 10000001, dazu ein zweites Konto
    import sqlite3
    os.makedirs(sys.argv[2] + "/mms", exist_ok=True); h = sqlite3.connect(sys.argv[2] + "/mms/av_content.db"); ks = ["account%d" % i for i in range(1, 21)]
    h.executescript("CREATE TABLE tbl_PhotoVideo(mrid INTEGER PRIMARY KEY, content_path TEXT, duration_ms INTEGER, size INTEGER, %s);"
                    "CREATE TABLE tbl_ExtraData(mrid INTEGER, type INTEGER); CREATE TABLE tbl_Account(account_id INTEGER, position_of_account INTEGER);" % ", ".join(k + " INTEGER DEFAULT 0" for k in ks))
    h.executemany("INSERT INTO tbl_Account VALUES(?, ?)", [(0x10000001, 1), (0x10000002, 2)])
    for x, n in (("073", "20261226_193437_00850394"), ("36d", "20261226_193441_00168258"), ("016", "20261226_193451_00145031")):
        h.execute("INSERT INTO tbl_PhotoVideo(content_path, duration_ms, size, account1) VALUES(?, 0, 1, 1)", ("/av_contents/photo/NPXS40087/PPSA38500/%s/%s.jxr" % (x, n),))
    h.commit(); h.close()
    # F-050 (da_Chris86 30.12.2026, DRIVECLUB und DRIVECLUB BIKES): PS4-Spiel mit zwei Trophäen-Listen, jede mit eigenem Bild (320 x 176), dazu Fortschritt eines Kontos
    import struct, zlib
    W = sys.argv[2]
    def datei(p, b):
        os.makedirs(os.path.dirname(W + p), exist_ok=True); open(W + p, "wb").write(b)
    def png(w, h, a, b):
        c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
        return b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(b"".join(b"\0" + (a if y < h // 2 else b) * w for y in range(h)))) + c(b"IEND", b"")
    def trp(bild):
        return struct.pack(">IIQIII", 0xDCA24D00, 3, 0x60 + 64 + len(bild), 1, 64, 0).ljust(0x60, b"\0") + b"ICON0.PNG".ljust(32, b"\0") + struct.pack(">QQI", 0x60 + 64, len(bild), 0).ljust(32, b"\0") + bild
    def sfo(e):
        k = d = b""; ko = []; do = []; l = []
        for n, v in e: ko.append(len(k)); k += n.encode() + b"\0"; v = v.encode() + b"\0"; do.append(len(d)); l.append(len(v)); d += v + b"\0" * (-len(v) % 4)
        k += b"\0" * (-len(k) % 4); kt = 20 + 16 * len(e)
        return b"\0PSF" + struct.pack("<IIII", 0x101, kt, kt + len(k), len(e)) + b"".join(struct.pack("<HHIII", ko[i], 0x204, l[i], l[i] + (-l[i] % 4), do[i]) for i in range(len(e))) + k + d
    C = "CUSA90001"; s = sfo([("APP_VER", "01.00"), ("CATEGORY", "gd"), ("TITLE", "Zweilisten Rennen"), ("TITLE_ID", C)])
    datei("/user/app/%s/app.pkg" % C, b"\x7fCNT" + b"\0" * 5000); datei("/user/appmeta/%s/icon0.png" % C, png(64, 64, b"\x00\x00\xff", b"\x00\x00\x80"))
    for p in ("/user/appmeta/", "/system_data/priv/appmeta/"): datei(p + C + "/param.sfo", s)
    datei("/system_data/priv/appmeta/%s/npbind.dat" % C, b"xxxxNPWR90001_00" + b"\0" * 32 + b"NPWR90002_00yyy")
    for n, a in (("NPWR90001_00", b"\xff\x00\x00"), ("NPWR90002_00", b"\x00\xff\x00")):
        datei("/user/trophy/conf/%s/TROPHY.TRP" % n, trp(png(320, 176, a, b"\x20\x20\x20")) + b"\0" * 500000); datei("/user/trophy/conf/%s/TRPPARAM.INI" % n, b"x")
        datei("/user/home/10000001/trophy/data/%s/trophy.img" % n, b"i" * 3000); datei("/user/home/10000001/trophy/data/%s/sealedkey" % n, b"s" * 96)
    datei("/user/home/10000001/trophy/data/sce_trop/trophy.img", b"z" * 4000)
    # F-052: mehrere Spiele mit Liste und Fortschritt, damit die Reihenfolge etwas zu ordnen hat (Größen absichtlich nicht der Reihe nach)
    for i, (na, li, fo) in enumerate((("Ordnung Drei", 90000, 700), ("Ordnung Eins", 400000, 900), ("Ordnung Vier", 60000, 5000), ("Ordnung Zwei", 200000, 300), ("Ordnung Sechs", 20000, 800), ("Ordnung Neun", 40000, 100)), 1):
        c, n = "CUSA9010%d" % i, "NPWR9010%d_00" % i; s = sfo([("APP_VER", "01.00"), ("CATEGORY", "gd"), ("TITLE", na), ("TITLE_ID", c)])
        datei("/user/app/%s/app.pkg" % c, b"\x7fCNT" + b"\0" * 3000)
        for p in ("/user/appmeta/", "/system_data/priv/appmeta/"): datei(p + c + "/param.sfo", s)
        datei("/system_data/priv/appmeta/%s/npbind.dat" % c, b"xxxx" + n.encode() + b"yyy")
        datei("/user/trophy/conf/%s/TROPHY.TRP" % n, trp(b"\x89PNG" + b"x" * li)); datei("/user/home/10000001/trophy/data/%s/trophy.img" % n, b"i" * fo)
    # F-054: Spiele, die nicht mehr da sind, mit Aufnahmen - eines hat noch eine Trophäen-Liste (gleicher Name, Kennung nicht verknüpft), eines gar nichts mehr
    vor = open(W + "/user/av_contents/thumbnails/sdr/photo/NPXS40087/PPSA38500/073/20261226_193437_00850394.jpg.jpg", "rb").read()
    for c, na in (("PPSA90777", "Nurbild Vier"), ("PPSA90778", "Ohnebild Sechs")):
        datei("/user/av_contents/photo/NPXS40087/%s/003/20261201_101010_00000001.png" % c, b"p" * 900)
        datei("/user/av_contents/photo/NPXS40087/%s/003/20261201_101010_00000001.dat" % c, b"\x01\x00\x09\x09\x1e/x\x1d" + b"\0" * 56 + na.encode() + b"_20261201101010\0\0")
        datei("/user/av_contents/thumbnails/photo/NPXS40087/%s/003/20261201_101010_00000001.jpeg" % c, vor)
    # F-059: Spielname mit " – " darin, zwei Screenshots in derselben Minute
    for x in ("20261201_101010_00000001", "20261201_101030_00000002"):
        datei("/user/av_contents/photo/NPXS40087/PPSA90779/003/%s.png" % x, b"p" * 900)
        datei("/user/av_contents/photo/NPXS40087/PPSA90779/003/%s.dat" % x, b"\x01\x00\x09\x09\x1e/x\x1d" + b"\0" * 56 + "Strich Spiel – Die Ausgabe".encode() + b"_20261201101010\0\0")
        datei("/user/av_contents/thumbnails/photo/NPXS40087/PPSA90779/003/%s.jpeg" % x, vor)
    # E-3012-04: mehrere Reste eines Spiels, das ganz weg ist (eins mit Namen aus der eingebauten Liste, eins ohne), eins mit nur einem Rest; eine Trophäen-Liste ohne Fortschritt
    for q in ("/system_data/httpcache/nobackup/PPSA90781", "/user/playgo/app/EP1234-PPSA90781_00-ABCDEFGHIJKLMNOP", "/user/appmeta/addcont/CUSA00970", "/system_data/httpcache/nobackup/PPSA90782"): os.makedirs(W + q, exist_ok=True)
    for x in ("rif", "idx"): datei("/user/license/fakeEP1004-CUSA00970_00." + x, b"l" * 80)
    datei("/user/trophy/conf/NPWR90088_00/TROPHY.TRP", trp(png(320, 176, b"\x10\x20\x30", b"\x30\x20\x10")))
    # F-055: Trophäen-Liste nur noch in der Sicherung, im Archiv (Teil X.tar.001) - ihr Bild kommt von dort
    b = trp(png(320, 176, b"\xff\x00\xff", b"\x40\x00\x40")); n = "/user/trophy/conf/NPWR90055_00"; j = json.load(open(o + "/inhalt.json", encoding="utf-8"))
    j["eintraege"].append({"schluessel": "3:" + n, "bereich": 3, "block": "Nur Sicherung", "text": "Nur Sicherung – Trophäen-Liste", "staende": [{"zeit": 1797600000, "ablage": "staende/2-20261218-120000.tar", "zeilen": "",
        "dateien": [{"pfad": n + "/TROPHY.TRP", "modus": 420, "uid": 0, "gid": 0, "zeit": 1, "groesse": len(b), "sha256": "b" * 64, "versatz": 512}]}]})
    # F-061: derselbe Trophäen-Fortschritt von der 1.9 (ohne Statistik, älter) und von der 2.0 (mit Statistik, neuer)
    H = "/user/home/10000001"; fo = H + "/trophy2/nobackup/data/NPWR90061_00"; st = H + "/np_uds/nobackup/stats/NPWR90061_00"
    dat = lambda p: {"pfad": p, "modus": 420, "uid": 0, "gid": 0, "zeit": 1, "groesse": 10, "sha256": "d" * 64, "versatz": 512}
    for sl, zeit, dd in (("3:" + fo, 1797600000, [fo + "/trophy.img"]), ("3:" + st + "|" + fo, 1797700000, [st + "/stats.dat", fo + "/trophy.img"])):
        j["eintraege"].append({"schluessel": sl, "bereich": 3, "block": "Zweimal Gesichert", "text": "Zweimal Gesichert – dein Trophäen-Fortschritt – Konto 1", "staende": [{"zeit": zeit, "ablage": "staende/4-20261219-%d.tar" % zeit, "zeilen": "", "dateien": [dat(p) for p in dd]}]})
    # F-056: eine Aufnahme nur noch in der Sicherung - ihre Vorschau kommt aus dem Archiv
    vor = open(W + "/user/av_contents/thumbnails/sdr/photo/NPXS40087/PPSA38500/073/20261226_193437_00850394.jpg.jpg", "rb").read(); p = "photo/NPXS40087/PPSA94004/0ab/20261201_110000_00000002.png"
    j["eintraege"].append({"schluessel": "4:/user/av_contents/" + p, "bereich": 4, "block": "Aufnahmen von Grand Theft Auto IV (PPSA94004)", "text": "Aufnahmen von Grand Theft Auto IV (PPSA94004) – Screenshot vom 01.12.2026, 11:00",
        "staende": [{"zeit": 1797600000, "ablage": "staende/3-20261218-120000.tar", "zeilen": json.dumps([{"art": "konto", "id": "10000001"}]), "dateien": [
            {"pfad": q, "modus": 420, "uid": 0, "gid": 0, "zeit": 1, "groesse": g, "sha256": "c" * 64, "versatz": v} for q, g, v in (("/user/av_contents/" + p, 10, 512), ("/user/av_contents/thumbnails/" + p + ".jpeg", len(vor), 1536))]}]})
    datei("/mnt/usb0/PS5-Cleanup-Sicherung/PS5/staende/3-20261218-120000.tar.001", b"\0" * 1536 + vor + b"\0" * 1024)
    json.dump(j, open(o + "/inhalt.json", "w", encoding="utf-8"), ensure_ascii=False); datei("/mnt/usb0/PS5-Cleanup-Sicherung/PS5/staende/2-20261218-120000.tar.001", b"\0" * 512 + b + b"\0" * 1024)
    n = "NPWR90777_00"; teile = [("icon0_de-DE.png", png(64, 64, b"\xff\xff\x00", b"\x80\x80\x00")), ("icon0_en-US.png", png(64, 64, b"\xff\xff\x00", b"\x80\x80\x00")), ("tropconf.json", b"{}")]
    for sp in ("de-DE", "en-US"): teile.append(("tropmeta_%s.json" % sp, json.dumps({"schemaVersion": "0.90", "trophyNpCommId": n, "metadata": {"titleMetadata": {"name": "Nurbild Vier"}, "trophyMetadata": [{"id": "0000", "name": "Alles", "detail": "x"}]}}).encode()))
    ab = 0x60 + 0x40 * len(teile); da = tb = b""
    for x, d in teile: tb += x.encode().ljust(32, b"\0") + struct.pack(">QQ", ab + len(da), len(d)) + b"\0" * 16; da += d
    datei("/user/trophy2/nobackup/conf/%s/TROPHY.UCP" % n, (b"\xB2\x28\xC6\x0A" + b"\0" * 4 + struct.pack(">QII", ab + len(da), len(teile), 0x40)).ljust(0x60, b"\0") + tb + da)
    datei("/user/home/10000001/trophy2/nobackup/data/%s/trophy.img" % n, b"x" * 40)
    sys.exit(0)
B = sys.argv[1]
def get(p, t=10):
    with urllib.request.urlopen(B + p, timeout=t) as r: return r.status, r.read()
K = re.search(rb'name="k" content="([^"]*)"', get("/")[1]).group(1).decode()
def zustand(): return json.loads(get("/zustand?v=0&k=" + K)[1])
def befehl(o):
    r = urllib.request.Request(B + "/befehl?k=" + K, data=json.dumps(o).encode(), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(r, timeout=10) as x: return x.status
def warte(f, s=15):
    b = time.time() + s
    while time.time() < b:
        z = zustand()
        try:
            if f(z): return z
        except Exception: pass
        time.sleep(.15)
    return zustand()
def bild(i):
    try: return get("/bild?id=" + i + "&k=" + K, 15)[0]
    except urllib.error.HTTPError as e: return e.code
FEHL = 0
def pruefe(b, t):
    global FEHL
    print(("OK   " if b else "FEHLT ") + t); FEHL += not b
befehl({"b": "nachschauen"}); warte(lambda z: z["tv"]["s"] == "nachher" and "lv" in z, 120); warte(lambda z: not z.get("hg_g"), 60)
# (1) Seite Sichern & Zurückholen, Reiter Zurückholen
befehl({"b": "taste", "t": "TOUCH"}); warte(lambda z: z["tv"]["sp"]["laden"] is False and z["tv"]["sp"].get("kac"), 60)   # 28.12.: erst fertig geladen, sonst zählt der Reiterwechsel unter Last nicht
befehl({"b": "sp", "a": "tab", "k": 1}); warte(lambda z: z["tv"]["sp"]["tab"] == 1 and not z["tv"]["sp"]["laden"], 60)
def kachel(z): return [q for q in z["tv"]["sp"]["kac"]["z"] if "Theft Auto IV" in q["t"]]
z = warte(lambda z: len(z["tv"]["sp"]["kac"]["z"]) == 1 and kachel(z), 30)
q = (kachel(z) or [{}])[0]
pruefe(q.get("i") == "PPSA94004", "Zurückholen: nur Aufnahmen in der Sicherung - Kachel mit dem Bild des Spiels (%s)" % json.dumps(q, ensure_ascii=False)[:160])
# F-049 (.44, 29.12.2026): Aufnahme nur in der Sicherung - ihr Konto steht dabei; und die erste Zeile im Reiter Sichern heißt nicht bloß wie das Konto
def kac(z): return (z["tv"].get("sp") or {}).get("kac") or {}
def oeffne(name, e, tb):
    k = kac(zustand()); w = [(i, q) for i, q in enumerate(k.get("z") or []) if name in q["t"]]
    if not w: return zustand()
    befehl({"b": "sp", "a": "kk", "i": k["top"] + w[0][0], "x": w[0][1]["x"], "t": w[0][1]["t"], "e": e, "tb": tb, "r": 0}); return warte(lambda z: kac(z).get("e") == e + 1, 6)
z = oeffne("Theft Auto IV", 0, 1); u = [q.get("u") or "" for q in kac(z).get("z") or []]
pruefe(kac(z).get("e") == 1 and u and all("Konto 1" in x and "keinem Konto" not in x for x in u), "Zurückholen: Aufnahme mit dem Konto aus der Sicherung (%s)" % u)
def kennung(p):   # wie aufn_hash (lauf.c)
    h = 1469598103934665603
    for c in p.encode(): h = (h ^ c) * 1099511628211 % 2**64
    return "AUF%012x" % (h % 2**48)
vk = kennung("Sicherung:/user/av_contents/thumbnails/photo/NPXS40087/PPSA94004/0ab/20261201_110000_00000002.png.jpeg")
z = oeffne("Bilder", 1, 1); au = [q.get("au") for q in kac(z).get("z") or []]
pruefe(kac(z).get("e") == 2 and len(au) == 2 and au.count(vk) == 1 and au.count(None) == 1, "F-056: die Zeile beim Zurückholen trägt die Vorschau aus der Sicherung, die andere (ohne Vorschaubild gesichert) keine (%s)" % au)
befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: kac(z).get("e") == 1, 5)
befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: kac(z).get("e") == 0, 5); befehl({"b": "sp", "a": "kr", "r": 2}); z = warte(lambda z: any(q["t"] == "Trophäen" for q in kac(z).get("z") or []), 6); k = kac(z)
for i, q in enumerate(k.get("z") or []):
    if q["t"] == "Trophäen": befehl({"b": "sp", "a": "kk", "i": k["top"] + i, "x": q["x"], "t": q["t"], "e": 0, "tb": 1, "r": 2}); z = warte(lambda z: kac(z).get("e") == 1, 6)
zg = [(q.get("u") or "") for q in kac(z).get("z") or [] if q["t"] == "Zweimal Gesichert"]
pruefe(len(zg) == 1 and "2 Einträge" not in zg[0] and "19.12." in zg[0], "F-061: gleicher Fortschritt von 1.9 und 2.0 gesichert - nur der neuere wird angeboten (%s)" % zg)
befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: kac(z).get("e") == 0, 5); befehl({"b": "sp", "a": "kr", "r": 0}); time.sleep(0.4)
befehl({"b": "sp", "a": "tab", "k": 0}); warte(lambda z: z["tv"]["sp"].get("tab") == 0 and z["tv"]["sp"].get("laden") is False and kac(z).get("z"), 40)
oeffne("Theft Auto VI", 0, 0); z = oeffne("Bilder", 1, 0); n = [q["t"] for q in kac(z).get("z") or []]
pruefe(kac(z).get("e") == 2 and len(n) == 3 and all("vom 26.12.2026" in x and "Konto 1" in x for x in n), "Sichern: jede Aufnahme mit Namen und Konto (%s)" % n)
# F-059 (.24, 30.12.2026): Spielname mit Gedankenstrich steht ganz da, die Aufnahmen darin heißen nur "Screenshot vom ...", ohne Kennung davor
befehl({"b": "taste", "t": "KREIS"}); befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: kac(z).get("e") == 0, 5)
sn = [q["t"] for q in kac(zustand()).get("z") or [] if "Strich Spiel" in q["t"]]; pruefe(sn == ["Strich Spiel – Die Ausgabe"], "F-059: Kachel mit vollem Namen (%s)" % sn)
oeffne("Strich Spiel", 0, 0); z = oeffne("Bilder", 1, 0); au = [(q["t"], q.get("u") or "") for q in kac(z).get("z") or []]
au = [(t, u) for t, u in au if not t.startswith("Reste ohne Aufnahme")]
pruefe(kac(z).get("e") == 2 and len(au) == 2 and all(t.startswith("Screenshot vom 01.12.2026") and "PPSA90779" not in u for t, u in au), "F-059: Zeilen heißen nach der Aufnahme (%s)" % au)
# F-050/F-052: Backup-Seite, Trophäen - Liste und Fortschritt eines Spiels stehen beieinander, das Spiel mit den meisten MB zuerst; zwei Listen eines Spiels zeigen jede ihr Bild
befehl({"b": "taste", "t": "KREIS"}); befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: kac(z).get("e") == 0, 5)
befehl({"b": "sp", "a": "kr", "r": 2}); z = warte(lambda z: any(q["t"] == "Trophäen" for q in kac(z).get("z") or []), 6); k = kac(z)
i, q = next(((i, q) for i, q in enumerate(k.get("z") or []) if q["t"] == "Trophäen"), (0, {"x": 0, "t": "-"}))
befehl({"b": "sp", "a": "kk", "i": k.get("top", 0) + i, "x": q["x"], "t": q["t"], "e": 0, "tb": 0, "r": 2}); z = warte(lambda z: kac(z).get("e") == 1, 6); zl = kac(z).get("z") or []
def mb(t): w = (t or "0 Byte").split(); return float(w[0].replace(".", "").replace(",", ".")) * {"Byte": 1, "KB": 1e3, "MB": 1e6, "GB": 1e9}.get(w[1], 1)
folge = []; summe = {}
for q in zl: summe[q["t"]] = summe.get(q["t"], 0) + mb(q.get("g")); folge += [q["t"]] if not folge or folge[-1] != q["t"] else []
pruefe(len(zl) >= 4 and len(folge) == len(set(folge)) and all(summe[a] >= summe[b] * .98 for a, b in zip(folge, folge[1:])), "Backup-Seite, Trophäen: je Spiel beieinander, größte zuerst (%s)" % [(n, int(summe[n])) for n in folge])
zw = [q for q in zl if q["t"] == "Zweilisten Rennen"]
pruefe(len(zw) == 2 and all(q.get("i") == "CUSA90001" for q in zw), "zwei Trophäen-Listen zusammengefasst: Bild des Spiels (%s)" % [(q.get("u"), q.get("i")) for q in zw])
if zw:
    k = kac(z); befehl({"b": "sp", "a": "kk", "i": k["top"] + zl.index(zw[0]), "x": zw[0]["x"], "t": zw[0]["t"], "e": 1, "tb": 0, "r": 2}); z = warte(lambda z: kac(z).get("e") == 2, 6)
pruefe([q.get("i") for q in kac(z).get("z") or []] == ["NPWR90001_00", "NPWR90002_00"], "einzeln: jede Liste mit ihrem eigenen Bild (%s)" % [(q["t"], q.get("i")) for q in kac(z).get("z") or []])
def roh(i):
    try: return get("/bild?id=" + i + "&k=" + K, 15)[1]
    except urllib.error.HTTPError: return b""
b3 = [roh(i) for i in ("CUSA90001", "NPWR90001_00", "NPWR90002_00")]; pruefe(all(b3) and len(set(b3)) == 3, "drei verschiedene Bilder kommen an (%s)" % [len(x) for x in b3])
pruefe(roh(vk) and roh("AUB" + vk[3:]) and not roh("PPSA94004"), "F-056: Aufnahme nur in der Sicherung: Vorschau aus dem Archiv, aber nicht als Bild des Spiels (%s)" % vk)
pruefe(roh("NPWR90055_00"), "F-055: Trophäen-Liste nur in der Sicherung: Bild aus dem Archiv")
for _ in range(6):
    if not zustand()["tv"].get("sp"): break
    befehl({"b": "taste", "t": "KREIS"}); warte(lambda z: not z["tv"].get("sp"), 5)
z = warte(lambda z: not z["tv"].get("sp") and not z.get("beschaeftigt"), 20)
if z.get("testmodus"): befehl({"b": "testmodus"}); z = warte(lambda z: not z.get("testmodus"), 5)
L = json.loads(get("/liste?k=" + K)[1]); E = L["e"]; fg = L["fg"]
nn = [x["z"] for x in E if x.get("i") == "PPSA77001"]; pruefe(nn and all("PPSA77001" in x for x in nn), "Kachelbilder eines Spiels ohne Namen: die Kennung bleibt sichtbar (%s)" % nn)
# F-050: Löschseite, Trophäen - die zusammengefasste Zeile sagt Liste/Fortschritt, der Gesamtzähler nennt sein Konto einmal
befehl({"b": "rt", "a": "auf", "r": 2, "id": "KAT3"}); z = warte(lambda z: z["tv"].get("rtt"), 8); rz = z["tv"].get("rtt") or []
u = [q["u"] for q in rz if q["n"] == "Zweilisten Rennen"]; g = [q["u"] for q in rz if q["n"].startswith("Trophäen-Gesamtz")]
pruefe(len(u) == 2 and "Trophäen-Liste" in u[0] and "Trophäen-Fortschritt" in u[1] and all("2 Einträge" in x for x in u), "Löschseite: zusammengefasste Trophäen-Zeilen sagen, was sie sind (%s)" % [x[:70] for x in u])
pruefe(g and all(x.count("Konto") == 1 for x in g), "Löschseite: Gesamtzähler nennt das Konto einmal (%s)" % g)
wa = [(q["n"], q["u"]) for q in rz if "ohne Fortschritt" in q["u"]]
pruefe(any("NPWR90088" in n for n, u in wa) and not any(n in ("Zweilisten Rennen", "Ordnung Drei") for n, u in wa), "E-3012-04: eine Trophäen-Liste, zu der kein Konto Fortschritt hat, sagt das - andere nicht (%s)" % wa)
befehl({"b": "rt", "a": "zu"}); warte(lambda z: not z["tv"].get("rtt"), 5)
befehl({"b": "rt", "a": "auf", "r": 2, "id": "KAT5"}); z = warte(lambda z: z["tv"].get("rtt"), 8); so = [(q["n"], q["u"]) for q in z["tv"].get("rtt") or []]
pruefe([n for n, u in so if "90781" in n] == ["PPSA90781 (Spiel/App unbekannt)"] and [u.split(" · ")[0] for n, u in so if "CUSA00970" in n] == ["Reste (2)"], "E-3012-04: Sonstiges - ein Spiel ist eine Zeile, auch Lizenz und Zusatzinhalt-Infos (Namen: test_regeln.py) (%s)" % [n for n, u in so])
pruefe(any("PPSA90782" in n and u.startswith("Web-Zwischenspeicher") for n, u in so), "E-3012-04: ein einzelner Rest heißt nach seinem Spiel (%s)" % [x for x in so if "90782" in x[0]])
befehl({"b": "rt", "a": "zu"}); warte(lambda z: not z["tv"].get("rtt"), 5); befehl({"b": "rt", "a": "auf", "r": 2, "id": "KAT3"}); warte(lambda z: z["tv"].get("rtt"), 8)
# 30.12.2026: Gesperrtes wird nie gelöscht - unter "Warum gesperrt" steht nur der Name, kein "Das wird gelöscht" mit seinem Namen
gs = []
for _ in range(6):
    ab = [((a.get("f") or "").upper(), a.get("t") or "") for a in (zustand()["tv"].get("kasten") or {}).get("abs") or []]
    if any(f == "WARUM GESPERRT" for f, t in ab): gs.append(ab)
    vor = zustand()["tv"].get("kasten"); befehl({"b": "taste", "t": "RUNTER"}); e = time.time() + 3   # Gesamttest 121: feste 0,4 s reichten unter Volllast nicht
    while time.time() < e and zustand()["tv"].get("kasten") == vor: time.sleep(.1)
pruefe(len(gs) >= 2 and all(t.startswith("Nichts") for ab in gs for f, t in ab if f == "DAS WIRD GELÖSCHT") and any(all(f != "DAS WIRD GELÖSCHT" for f, t in ab) for ab in gs), "Löschseite: gesperrte Zeile sagt nicht, dass sie gelöscht wird (%s)" % [[f for f, t in ab] for ab in gs])
# F-058 (da_Chris86 30.12.2026, .44: Anno 1800 und Need for Speed zeigten in der Info-Karte Forza Horizon): unter Weiteres nie das Bild der Kachel, nur das der Zeile
kt = []
for _ in range(40):
    inf = zustand()["tv"].get("info") or {}; kt.append((inf.get("zn") or "", inf.get("zi"), inf.get("i"), inf.get("ib")))
    befehl({"b": "taste", "t": "RUNTER"}); time.sleep(.15)
pruefe(all(not i and not ib for n, zi, i, ib in kt) and any(zi for n, zi, i, ib in kt) and any(not zi for n, zi, i, ib in kt), "F-058: Weiteres, Zeile ohne eigenes Bild zeigt kein fremdes Spiel (%s)" % sorted({(n[:24], zi or "-", i or "-") for n, zi, i, ib in kt})[:8])
befehl({"b": "rt", "a": "zu"}); warte(lambda z: not z["tv"].get("rtt"), 5)
befehl({"b": "rt", "a": "auf", "r": 0, "id": "PPSA38500"}); z = warte(lambda z: z["tv"].get("rtt"), 8); inf = z["tv"].get("info") or {}
pruefe(inf.get("ib") and inf.get("i") == "PPSA38500", "F-058: unter Spiele bleibt das Bild der Kachel (%s)" % inf.get("i"))
befehl({"b": "rt", "a": "zu"}); warte(lambda z: not z["tv"].get("rtt"), 5); L = json.loads(get("/liste?k=" + K)[1]); E = L["e"]; fg = L["fg"]
# F-054: Bild eines Spiels, das nicht mehr da ist - seine Trophäen-Liste (gleicher Name), sonst Buchstaben, nie eine Aufnahme (E-2612-09)
ka = {q["id"]: q.get("i") for q in L["reiter"][0]["t"]}
pruefe(ka.get("PPSA90777") == "NPWR90777_00" and roh("NPWR90777_00"), "Spiel weg, Trophäen-Liste gleichen Namens da: Kachel mit deren Bild (%s)" % ka.get("PPSA90777"))
pruefe("PPSA90778" in ka and not ka["PPSA90778"] and not roh("PPSA90778") and not roh("PPSA90777"), "Spiel weg, nur Aufnahmen da: kein Bild einer Aufnahme als Bild des Spiels (%s)" % ka.get("PPSA90778", "fehlt"))
def waehle(ix):
    for i in ix: befehl({"b": "wahl", "fg": fg, "i": i})
    return warte(lambda z: z["wahl"].count("1") >= len(ix), 5)
def frage_text(z): return ((z.get("frage") or {}).get("text") or "")
# (2) nur ein Spielstand gewählt, sein Spiel ist offen (LAEUFT=PPSA38500)
sv = [i for i, e in enumerate(E) if e["k"] == 2 and "Theft Auto VI" in e["z"]][:1]; waehle(sv)
befehl({"b": "auswahl_loeschen", "fg": fg}); z = warte(lambda z: z.get("frage"), 15); t = frage_text(z)
pruefe(sv and "Noch offen: Grand Theft Auto VI" in t and "würde vor dem Löschen geschlossen" in t and "Im Testmodus wird nichts geschlossen" in t, "Rückfrage nennt das offene Spiel, gewählt ist nur sein Spielstand (%s)" % t[:130].replace("\n", " "))
time.sleep(.8); befehl({"b": "taste", "t": "KREIS", "nr": z["frage"]["nr"]}); z = warte(lambda z: not z.get("frage") and "wahl" in z and not z.get("beschaeftigt"), 20)
time.sleep(1); L = json.loads(get("/liste?k=" + K)[1]); E = L["e"]; fg = L["fg"]; z = zustand()   # nach "Abbrechen" wieder die Liste
for i in [i for i, c in enumerate(z["wahl"]) if c == "1"]: befehl({"b": "wahl", "fg": fg, "i": i})
warte(lambda z: z["wahl"].count("1") == 0, 5)
# (3) Aufnahmen "löschen" (Simulation), Ergebnisseite; und: für Aufnahmen allein wird kein Spiel geschlossen
au = [i for i, e in enumerate(E) if e["k"] == 4 and "Theft Auto VI" in e["z"] and (e.get("i") or "").startswith("AUF")]
waehle(au[:1]); befehl({"b": "protokoll_stick"}); time.sleep(1.5); waehle(au[1:]); warte(lambda z: z["wahl"].count("1") >= len(au), 5)
befehl({"b": "protokoll_stick"}); time.sleep(1.5)   # F-079: die Simulation gibt dabei die Fundliste aus (lauf_anzeige.sh prüft sie), solange die Liste steht
# F-080: Rückmeldung aus den Optionen, solange die Liste steht - jeder Eintrag der Fundliste ist dabei (lauf_anzeige.sh prüft, was gesendet würde)
befehl({"b": "taste", "t": "OPTIONS"}); z = warte(lambda z: z["tv"].get("opt") and z["tv"].get("optionen"), 5)
ix = next((n for n, q in enumerate((z["tv"].get("optionen") or {}).get("z", [])) if q.get("id") == 7), -1)
befehl({"b": "klick", "wo": "opt", "i": ix}); z = warte(lambda z: z["tv"]["s"] == "rm", 6); time.sleep(1.5)
pruefe(ix >= 0 and z["tv"]["s"] == "rm", "F-080: Rückmeldung aus den Optionen geöffnet (%s, %s)" % (ix, z["tv"]["s"]))
befehl({"b": "taste", "t": "X"}); time.sleep(.4); befehl({"b": "taste", "t": "X"}); time.sleep(2.5)
befehl({"b": "taste", "t": "KREIS"}); z = warte(lambda z: z["tv"]["s"] != "rm" and "wahl" in z, 6); L = json.loads(get("/liste?k=" + K)[1]); fg = L["fg"]
befehl({"b": "auswahl_loeschen", "fg": fg}); z = warte(lambda z: z.get("frage"), 15)
pruefe(au and "Noch offen" not in frage_text(z), "nur Aufnahmen gewählt: kein Hinweis auf ein offenes Spiel")
time.sleep(2); befehl({"b": "antwort", "nr": z["frage"]["nr"], "ja": True, "geprueft": True})   # die Rückfrage nimmt Antworten erst kurz nach dem Erscheinen an
z = warte(lambda z: z["tv"]["s"] == "fertig" or "auch entfernen" in frage_text(z), 60)
if z["tv"]["s"] != "fertig": time.sleep(1); befehl({"b": "antwort", "nr": z["frage"]["nr"], "ja": False}); z = warte(lambda z: z["tv"]["s"] == "fertig", 30)
erg = [e["i"] for e in (z["tv"].get("fertig") or {}).get("e", []) if (e.get("i") or "").startswith("AUF")]
codes = {i[-4:]: (bild("AUB" + i[3:]), bild(i)) for i in erg}
pruefe(len(erg) >= 2 and all(a in (200, 404) and b in (200, 404) for a, b in codes.values()) and any(a == 200 for a, b in codes.values()),
       "Ergebnisseite: Bilder der Aufnahmen werden geliefert (ganzes Bild, Ausschnitt): %s" % codes)
# F-079 (da_Chris86 31.12.2026): Protokoll ohne Datum und Uhrzeit der Aufnahmen; die Fundliste prüft lauf_anzeige.sh in der Ausgabe
zl = []; ab = 0
while True:
    d = json.loads(get("/protokoll?ab=%d&k=%s" % (ab, K))[1]); zl += d["z"]; ab = d["bis"]
    if ab >= d["n"]: break
au = [q for q in zl if "Aufnahmen von " in q or "av_contents/" in q]
pruefe(len(au) >= 2 and not [q for q in au if re.search(r"\d\d\.\d\d\.20\d\d, \d\d:|20\d{6}_\d{6}|20\d{12}", q)] and any("[Zeit]" in q for q in au), "F-079: Zeilen zu Aufnahmen ohne Datum und Uhrzeit (%d Zeilen, z. B. %s)" % (len(au), au[:1]))
print("ZUSAMMEN:", FEHL, "Fehler"); sys.exit(FEHL != 0)
