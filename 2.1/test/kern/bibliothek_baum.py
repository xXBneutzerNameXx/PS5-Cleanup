"""PS5 Cleanup - Testbaum "nur Bibliothek" (NEU 2.1, F-081): gekaufte oder gespielte Titel, die Sony selbst deinstalliert hat.
Aufbau wie auf der .44 (14.42, 24.12.2026): app.db kennt sie nur in tbl_iconinfo_<Konto> (installStatus 0, dispLocation ohne 0x80), /user/app/<Kennung>
ist leer stehen geblieben. Alle Kennungen, Namen und das Konto sind erfunden.
  bibliothek_baum.py <ordner> [alt|seiten]      alt = Firmware ohne die Spalten installStatus/dispLocation, seiten = Sonys Datenbanken enthalten unbenutzte Seiten (F-088)
Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later"""
import os, sqlite3, struct, sys
W = sys.argv[1]; ALT = len(sys.argv) > 2 and sys.argv[2] == "alt"
U = "0111222333"; KONTO = "0a1b2c3d"
def ordner(p): os.makedirs(W + p, exist_ok=True)
def datei(p, t=b"x"):
    ordner(os.path.dirname(p))
    with open(W + p, "wb") as f: f.write(t if isinstance(t, bytes) else t.encode())
def sfo(**w):
    k = sorted(w); keys = b"".join(x.encode() + b"\0" for x in k); keys += b"\0" * (-len(keys) % 4)
    werte = b""; idx = b""; ko = 0
    for x in k:
        v = w[x].encode() + b"\0"; m = (len(v) + 3) & ~3
        idx += struct.pack("<HHIII", ko, 0x0204, len(v), m, len(werte)); werte += v.ljust(m, b"\0"); ko += len(x) + 1
    kt = 20 + len(idx)
    return struct.pack("<4sIIII", b"\0PSF", 0x101, kt, kt + len(keys), len(k)) + idx + keys + werte
for p in ("/user/system/share", "/user/home/" + KONTO, "/user/appmeta/addcont", "/user/app", "/user/patch", "/user/addcont", "/system_data/priv/appmeta", "/system_data/priv/mms", "/mnt/usb0", "/user/data", "/user/download"): ordner(p)
a = sqlite3.connect(W + "/system_data/priv/mms/app.db"); i = sqlite3.connect(W + "/system_data/priv/mms/appinfo.db")
a.execute("CREATE TABLE tbl_contentinfo (titleId TEXT PRIMARY KEY, titleName TEXT, uninstallable INTEGER, contentLocation INTEGER, appType INTEGER, hddLocation INTEGER, externalHddAppStatus INTEGER, localConceptId TEXT, contentStatus INTEGER)")
a.execute(f"CREATE TABLE tbl_iconinfo_{U} (titleId TEXT PRIMARY KEY, titleName TEXT, utmTitleName TEXT, localConceptId TEXT, installedDate TEXT" + ("" if ALT else ", installStatus INTEGER, dispLocation INTEGER") + ")")
a.execute(f"CREATE TABLE tbl_playlist_{U} (playlistId TEXT, titleId TEXT, itemIndex INTEGER)")
a.execute(f"CREATE TABLE tbl_addon_{U} (entitlementId TEXT NOT NULL, titleId TEXT, PRIMARY KEY(entitlementId))")
i.execute("CREATE TABLE tbl_appinfo(titleId TEXT NOT NULL,metaDataId TEXT,key INT NOT NULL,val,PRIMARY KEY(titleId, metaDataId, key))")
i.execute("CREATE TABLE tbl_conceptinfo(local_concept_id TEXT NOT NULL,metadata_id TEXT,key INT NOT NULL,val,PRIMARY KEY(local_concept_id, key))")
def kennt(t, n, status=0, disp=10, utm=None):
    z = (t, n, utm if utm is not None else n, "cid:scp:" + t[4:].rjust(16, "0"), "2026-10-01 10:00:00.000" if status else None)
    a.execute(f"INSERT INTO tbl_iconinfo_{U} VALUES ({','.join('?' * (5 if ALT else 7))})", z if ALT else z + (status, disp))
def installiert(t, n, **mehr):
    a.execute("INSERT INTO tbl_contentinfo VALUES (?,?,1,2,0,0,0,?,0)", (t, n, "cid:scp:" + t[4:].rjust(16, "0"))); kennt(t, n, 2, 138)
    i.execute("INSERT INTO tbl_appinfo VALUES (?,'prior:internal:0','TITLE',?)", (t, n))
    datei(f"/user/app/{t}/app.pkg", b"p" * 5000); datei(f"/user/appmeta/{t}/param.sfo", sfo(TITLE=n, TITLE_ID=t, CATEGORY="gd", **mehr))
# 1. installiertes Spiel - bleibt ein Spiel
installiert("CUSA20001", "Installiertes Testspiel", SERVICE_ID_ADDCONT_ADD_1="EP0000-CUSA20014_00")
kennt("CUSA20014", "Installiertes Testspiel"); ordner("/user/app/CUSA20014"); datei("/user/addcont/CUSA20014/ABCDEFGH00000003/ac.pkg", b"z" * 1500)   # Schwester-Fassung
# 2. nur Bibliothek, leerer Ordner - je eine andere Kleinigkeit daneben
kennt("CUSA20002", "Reiner Rest");                      ordner("/user/app/CUSA20002")
kennt("CUSA20003", "Rest mit Freigaben");               ordner("/user/app/CUSA20003"); datei("/user/system/share/CUSA20003/share.dat")
kennt("PPSA20004", "Rest mit Zusatzinhalt-Infos");      ordner("/user/app/PPSA20004"); datei("/user/appmeta/addcont/PPSA20004/ABCDEFGH00000001/param.json", "{}")
kennt("CUSA20005", "Rest mit App-Daten");               ordner("/user/app/CUSA20005"); datei("/user/download/CUSA20005/download0.dat", b"d" * 3000)
kennt("CUSA20006", "Rest mit Update");                  ordner("/user/app/CUSA20006"); datei("/user/patch/CUSA20006/patch.pkg", b"u" * 4000)
kennt("CUSA20007", "Rest mit Zusatzinhalt");            ordner("/user/app/CUSA20007"); datei("/user/addcont/CUSA20007/ABCDEFGH00000002/ac.pkg", b"z" * 2000)
kennt("CUSA20008", "Rest aus der Spieleliste");         ordner("/user/app/CUSA20008"); datei("/user/system/share/CUSA20008/share.dat"); a.execute(f"INSERT INTO tbl_playlist_{U} VALUES ('Liste', 'CUSA20008', 0)")
ordner("/user/app/CUSA20009"); datei("/user/system/share/CUSA20009/share.dat")      # Sony kennt ihn gar nicht mehr (nie gekauft)
# 2b. NEU 2.1 (F-120, #4215: nur noch ein leerer Ordner auf der M.2): dasselbe auf der M.2 (ext1) und dem erweiterten USB-Speicher (ext0)
for o in ("/mnt/ext1", "/mnt/ext0"):
    for p in ("app", "patch", "addcont"): ordner(f"{o}/user/{p}")
kennt("PPSA20021", "Rest auf der M.2");                 ordner("/mnt/ext1/user/app/PPSA20021")
kennt("CUSA20022", "Rest auf der M.2 mit Update");      ordner("/mnt/ext1/user/app/CUSA20022"); datei("/mnt/ext1/user/patch/CUSA20022/patch.pkg", b"u" * 4000)
kennt("CUSA20023", "Rest an zwei Orten");               ordner("/mnt/ext1/user/app/CUSA20023"); ordner("/user/app/CUSA20023")
kennt("CUSA20024", "Rest auf dem USB-Speicher");        ordner("/mnt/ext0/user/app/CUSA20024"); ordner("/mnt/ext0/user/patch/CUSA20024")
datei("/user/download/CUSA20024/download0.dat", b"d" * 3000); datei("/system_data/httpcache/nobackup/CUSA20024/x", b"x")                       # Prüfung 812 (P3-1): blieb unsichtbar
ordner("/mnt/ext1/user/app/CUSA20025")                                              # Sony kennt ihn gar nicht mehr
kennt("CUSA20026", "Ordner auf der M.2 nicht leer");    datei("/mnt/ext1/user/app/CUSA20026/rest.bin", b"r" * 100)
if not ALT: kennt("CUSA20027", "Laut Sony auf der M.2", 2, 138); ordner("/mnt/ext1/user/app/CUSA20027")
kennt("CUSA20028", "Intern leer, auf der M.2 nicht");   ordner("/user/app/CUSA20028"); datei("/mnt/ext1/user/app/CUSA20028/rest.bin", b"r" * 100)
datei("/mnt/ext1/user/app/CUSA20029", b"")                                          # eine Datei, kein Ordner
kennt("CUSA20030", "Verknüpfung statt Ordner")                                       # Prüfung 812 (P3-3): an allen drei Orten
for o in ("", "/mnt/ext1", "/mnt/ext0"): ordner("/user/leer_ziel"); os.symlink(W + "/user/leer_ziel", W + o + "/user/app/CUSA20030")
# 3. bleibt der bisherige Weg: im Ordner liegt noch etwas bzw. Sony führt ihn als installiert
kennt("CUSA20010", "Ordner nicht leer");                datei("/user/app/CUSA20010/rest.bin", b"r" * 100)
if not ALT: kennt("CUSA20011", "Laut Sony installiert", 2, 138); ordner("/user/app/CUSA20011")
# 4. Namen: Sonys Spielstand-Liste trägt oft nicht den Spielnamen ("RebelSettings"), die Bibliothek schon
kennt("PPSA20012", "Der richtige Spielname");           datei("/user/download/PPSA20012/d.dat")
kennt("PPSA20013", "", utm="Name nur im Katalog");      datei("/user/download/PPSA20013/d.dat")
for p, zeilen in (("savedata_prospero", (("PPSA20012", "RebelSettings"), ("PPSA28000", "RebelSettings"), ("PPSA24702", "#00 Unused text"), ("PPSA19534", "Battlefield™ 2042"), ("ZZZZ00001", "Nur dieser Name"))), ("savedata", (("CUSA09216", "Die Sims™ 4"),))):
    # 5. nie gekauft (Sony kennt sie nicht mehr): die eingebaute Namensliste schlägt eine Beschriftung, die nicht passt - eine übersetzte darf bleiben
    d = W + f"/system_data/{p}/{KONTO}/db/user"; os.makedirs(d, exist_ok=True); s = sqlite3.connect(d + "/savedata.db")
    s.execute("CREATE TABLE savedata (id INTEGER PRIMARY KEY, title_id TEXT, dir_name TEXT, main_title TEXT, sub_title TEXT, detail TEXT)")
    for t, n in zeilen: s.execute("INSERT INTO savedata(title_id,dir_name,main_title,sub_title,detail) VALUES (?,'Settings',?,'','')", (t, n)); datei(f"/user/download/{t}/d.dat")
    s.commit(); s.close()
for d in (a, i): d.commit(); d.close()
# NEU 2.1 (F-088, #3674, Firmware 4.50): Seiten, die zu keiner Tabelle gehören und nicht als frei vermerkt sind - integrity_check: "Page 90: never used"
def unbenutzt(p, n):
    b = bytearray(open(p, "rb").read()); s = struct.unpack(">H", b[16:18])[0]; z = struct.unpack(">I", b[28:32])[0]
    b[28:32] = struct.pack(">I", z + n); open(p, "wb").write(bytes(b) + bytes(n * s))
    g = sqlite3.connect(p).execute("pragma integrity_check(100000)").fetchall(); assert "never used" in g[0][0], g
if "seiten" in sys.argv[2:]:
    import shutil
    M = W + "/system_data/priv/mms"
    for x in ("viele", "defekt"): os.makedirs(M + "_" + x); shutil.copy(M + "/app.db", M + "_" + x)
    # ein echter Fehler (Zeile fehlt im Verzeichnis), versteckt hinter mehr als 100 unbenutzten Seiten: SQLite hört ohne Angabe nach 100 Meldungen auf
    p = M + "_defekt/app.db"; c = sqlite3.connect(p); c.execute("CREATE INDEX ix_name ON tbl_contentinfo(titleName)"); c.commit()
    z = c.execute("SELECT type,name,tbl_name,rootpage,sql FROM sqlite_master WHERE name='ix_name'").fetchone()
    c.execute("PRAGMA writable_schema=ON"); c.execute("DELETE FROM sqlite_master WHERE name='ix_name'"); c.commit(); c.close()
    c = sqlite3.connect(p); c.execute("INSERT INTO tbl_contentinfo(titleId,titleName) VALUES ('CUSA20099','nicht im Verzeichnis')"); c.commit()
    c.execute("PRAGMA writable_schema=ON"); c.execute("INSERT INTO sqlite_master VALUES (?,?,?,?,?)", z); c.commit(); c.close()
    assert "index ix_name" in sqlite3.connect(p).execute("pragma integrity_check").fetchall()[0][0]
    unbenutzt(M + "_viele/app.db", 150); unbenutzt(p, 150)
    for q in [M + "/app.db", M + "/appinfo.db"] + [W + f"/system_data/{x}/{KONTO}/db/user/savedata.db" for x in ("savedata", "savedata_prospero")]: unbenutzt(q, 3)
