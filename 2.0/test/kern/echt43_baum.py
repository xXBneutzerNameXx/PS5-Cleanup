# PS5 Cleanup 2.0 - Testbaum "echt_43": Nachbau der PS5 Pro .43 (FW 14.23) vom 26.12.2026 fuer den Abgleich 1.9 <-> 2.0 (lauf_abgleich19.sh).
# Quellen (ohne PS5-Zugriff): Ordnerliste der Aufnahmen (av43.txt), Sonys av_content.db der .43 (nur gelesen), Liste der 2.0-Suche auf der .43
# (liste.json: Titel, Kennungen, Orte). Keine Kontonamen (Konto 1 = 10000001, Konto 2 = 10000002), keine echten Bilder (Platzhalter mit
# gueltigem Kopf, echte Groessen bei den Aufnahmen). Nur nachgebildete Dateien - nie eine PS5.   python3 -I echt43_baum.py <w>
import os, struct, sys
W = sys.argv[1]
K1, K2 = "10000001", "10000002"
def datei(p, inhalt=b"x"):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True)
    open(q, "wb").write(inhalt if isinstance(inhalt, bytes) else inhalt.encode())
def gross(kopf, n, ende=b""): return kopf + b"\0" * max(0, n - len(kopf) - len(ende)) + ende
PNG = lambda n=2048: gross(b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\2\0\0\0\2\0\x08\x06\0\0\0", n, b"IEND\xaeB\x60\x82")
JPG = lambda n: gross(b"\xff\xd8\xff\xe0\0\x10JFIF\0", n, b"\xff\xd9")
JXR = lambda n: gross(b"II\xbc\x01", n)
import base64   # zwei echte kleine JPEG (64 x 36): bunt und ganz schwarz - fuer die Vorschaubilder der Aufnahmen (F-030, test_kachel_befehle.py --pm)
BUNT = base64.b64decode("/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBTmCNl4x9lnN+gXz/2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHz/wAARCAAkAEADASIAAhEBAxEB/8QAFwABAQEBAAAAAAAAAAAAAAAAAgQABf/EABYQAQEBAAAAAAAAAAAAAAAAAAEAA//EABcBAQEBAQAAAAAAAAAAAAAAAAQCBQP/xAAWEQEBAQAAAAAAAAAAAAAAAAACAAH/2gAMAwEAAhEDEQA/AAaTNKM0kaXLRY5FaaTNKI0maUaJJFYaTNKM0maUaJJFYaTNKM0maUaJJFwTSZpRmkzS09EAisNJmlGaSNKNEkitNJmlEaTNKNEoisNJmlGaTNKNEki4YsxbWtDbMMxZC2tRskzFmLa1GyTMWYtrUbJN/9k=")
SCHWARZ = base64.b64decode("/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBTmCNl4x9lnN+gXz/2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHz/wAARCAAkAEADASIAAhEBAxEB/8QAFQABAQAAAAAAAAAAAAAAAAAAAAb/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAFAEBAAAAAAAAAAAAAAAAAAAAAP/EABQRAQAAAAAAAAAAAAAAAAAAAAD/2gAMAwEAAhEDEQA/AIwAAAAAAAAAAAAAAAAAAAAAAAH/2Q==")
ELF = b"\x7fELF\x02\x01\x01" + b"\0" * 57
def pj(tid, titel, kat=0, extra=""):
    return ('{"titleId":"%s","applicationCategoryType":%d%s,"contentId":"UP0001-%s_00-ECHT43TESTDATEN0",'
            '"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, kat, extra, tid, titel))
def kachel(tid, titel, kat=0, deeplink=None, app=True, bild=True):
    j = pj(tid, titel, kat, ',"deeplinkUri":"%s"' % deeplink if deeplink else "")
    datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/system_data/priv/appmeta/{tid}/param.json", j)
    if bild: datei(f"/user/appmeta/{tid}/icon0.png", PNG())
    if app: datei(f"/user/app/{tid}/sce_sys/param.json", j); datei(f"/user/app/{tid}/eboot.bin", b"\x4f\x15\x3d\x1d" + b"e" * 4000)
def sm_kachel(tid, titel, spieldatei, groesse=6000):
    j = pj(tid, titel, 0)
    datei(f"/user/app/{tid}/sce_sys/param.json", j); datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/user/appmeta/{tid}/icon0.png", PNG())
    ziel = spieldatei[5:] if spieldatei.startswith("/user/data") else spieldatei
    datei(f"/user/app/{tid}/mount_img.lnk", f"/mnt/shadowmnt/{tid}\n{ziel}")
    datei(spieldatei, b"F" * groesse)
def sfo(eintr):   # wie zuordnung_baum.py
    keys = b""; offs = []
    for k, _ in eintr: offs.append(len(keys)); keys += k.encode() + b"\0"
    while len(keys) % 4: keys += b"\0"
    daten = b""; doffs = []; laengen = []
    for _, v in eintr:
        d = v.encode() + b"\0"; doffs.append(len(daten)); laengen.append(len(d)); d += b"\0" * ((-len(d)) % 4); daten += d
    kt = 20 + 16 * len(eintr); dt = kt + len(keys)
    kopf = b"\0PSF" + struct.pack("<IIII", 0x0101, kt, dt, len(eintr))
    tab = b"".join(struct.pack("<HHIII", offs[i], 0x0204, laengen[i], laengen[i] + ((-laengen[i]) % 4), doffs[i]) for i in range(len(eintr)))
    return kopf + tab + keys + daten
def cnt(liste, cid, groesse):   # innerer Behaelter "\x7FCNT": Eintraege (Kennung, Inhalt)
    tab = 0x2A80; h = bytearray(groesse); off = 0x3000
    h[0:4] = b"\x7FCNT"; struct.pack_into(">I", h, 0x10, len(liste)); struct.pack_into(">I", h, 0x18, tab)
    h[0x40:0x40 + len(cid)] = cid.encode()
    for i, (eid, inhalt) in enumerate(liste):
        struct.pack_into(">IIIIII", h, tab + 32 * i, eid, 0, 0, 0, off, len(inhalt)); h[off:off + len(inhalt)] = inhalt; off += (len(inhalt) + 15) & ~15
    return bytes(h)
def pkg4(pfad, titel, tid, kat, ver="01.00", rest=64):   # PS4-PKG wie zuordnung_baum.py pkg
    s = sfo([("APP_VER", ver), ("CATEGORY", kat), ("TITLE", titel), ("TITLE_ID", tid)])
    datei(pfad, cnt([(0x0001, b"\0" * 64), (0x1000, s)], f"UP0001-{tid}_00-ECHT43TESTDATEN0", 0x4000) + b"x" * rest)
def pkg5(pfad, titel, tid, rest=64):   # PS5-PKG: Kopf "\x7FFIH", innerer CNT ab Feld 0x58, darin param.json (0x2000)
    basis = 0x1000; h = bytearray(basis); h[0:4] = b"\x7FFIH"; struct.pack_into("<Q", h, 0x58, basis)
    datei(pfad, bytes(h) + cnt([(0x2000, pj(tid, titel).encode())], f"UP0001-{tid}_00-ECHT43TESTDATEN0", 0x4000) + b"x" * rest)
# ---- Grand Theft Auto VI (PPSA38500): installiert, 3 HDR-Screenshots wie auf der .43 (av43.txt: .jxr/.meta/.dat, thumbnails/..jxr.jxr,
#      SDR-Fassung sdr/..jpg, SDR-Vorschau thumbnails/sdr/..jpg.jpg - echte Groessen), Spielstaende zweier Konten, Trophaeen, PKG auf USB
G6 = "PPSA38500"
kachel(G6, "Grand Theft Auto VI")
datei(f"/system_data/priv/appmeta/{G6}/trophy2/npbind.dat", b"xxxxNPWR99001_00yyy")
for dlc in ("00000000PREORDER", "ULTIMATEPACK0000", "STORY00000000001"): datei(f"/user/addcont/{G6}/{dlc}/ac.pkg", b"a" * 3000)
datei(f"/system_data/httpcache/nobackup/{G6}/x", b"")
datei(f"/user/home/{K1}/savedata_prospero/{G6}/sdimg_SAVEDATA00", b"s" * 9000)
datei(f"/user/home/{K2}/savedata_prospero/{G6}/sdimg_SAVEDATA00", b"s" * 5000)
datei(f"/user/home/{K1}/trophy2/nobackup/data/NPWR99001_00/TRPTITLE.DAT", b"t" * 500)
datei("/user/trophy2/nobackup/conf/NPWR99001_00/TROPHY.UCP", b"\xb2\x28\xc6\x0a" + b"\0" * 2000)
for i in (1, 2): pkg5(f"/mnt/usb0/PS5/Grand Theft Auto VI/GTA6-part{i}.pkg", "Grand Theft Auto VI", G6, rest=5000)
# ---- NEU 2.0 (Abgleich 1.9 T2, O2 Befunde .24 25.12.2026): Trophaeen-Statistik, Cloud-Notizen der Spielstaende, Kachelbilder (push_resource)
#      - je eine erlaubte Form und knapp daneben (bleibt in 2.0 wie in 1.9 unangeboten)
datei(f"/user/home/{K1}/np_uds/nobackup/stats/NPWR99001_00/stats.dat", b"u" * 300)   # mit Fortschritt: geht mit ihm
datei(f"/user/home/{K1}/np_uds/nobackup/stats/NPWR99002_00/stats.dat", b"u" * 200)   # ohne Fortschritt: eigener Eintrag je Konto
datei(f"/user/home/{K1}/np_uds/nobackup/stats/liesmich.txt", b"x")                    # knapp daneben
datei(f"/user/home/{K1}/savedata_prospero_for_cloud/sync/{G6}.dat", b"c" * 64)
datei(f"/user/home/{K2}/savedata_prospero_for_cloud/auto_sync/{G6}_local.dat", b"c" * 64)
datei(f"/user/home/{K1}/savedata_prospero_for_cloud/sync/{G6}.dat.bak", b"x")        # knapp daneben
datei("/user/appmeta/push_resource/PPSA77001/icon0.png", PNG())                       # Spiel nicht mehr da: angeboten
for n in (G6, "NPXS40028", "PSCL00002"): datei(f"/user/appmeta/push_resource/{n}/icon0.png", PNG())   # nie angeboten
A = "/user/av_contents"; S = "photo/NPXS40087/" + G6
for x, name, g in (("073", "20261226_193437_00850394", (642227, 246695, 309783, 598635)),
                   ("36d", "20261226_193441_00168258", (642535, 247235, 309778, 598952)),
                   ("016", "20261226_193451_00145031", (24562, 11505, 33546, 133027))):
    datei(f"{A}/{S}/{x}/{name}.jxr", JXR(g[0]))
    datei(f"{A}/{S}/{x}/{name}.meta", gross(b"Grand Theft Auto VI", 954)); datei(f"{A}/{S}/{x}/{name}.dat", b"\0" * 1024)
    datei(f"{A}/thumbnails/{S}/{x}/{name}.jxr.jxr", JXR(g[1]))
    datei(f"{A}/thumbnails/sdr/{S}/{x}/{name}.jpg.jpg", gross(SCHWARZ if x == "016" else BUNT, g[2]))
    datei(f"{A}/sdr/{S}/{x}/{name}.jpg", JPG(g[3]))
for o in ("video", "extra"): os.makedirs(f"{W}{A}/{o}", exist_ok=True)
# ---- Grand Theft Auto IV (PPSA94004): installiert unter /user/app UND ein Ordner /user/data/homebrew/PPSA94004 (wie auf der .43), PKG auf USB
G4 = "PPSA94004"
kachel(G4, "Grand Theft Auto IV")
datei(f"/user/data/homebrew/{G4}/eboot.bin", b"\x4f\x15\x3d\x1d" + b"h" * 3000)
datei(f"/user/data/homebrew/{G4}/sce_sys/param.json", pj(G4, "Grand Theft Auto IV"))
pkg5(f"/mnt/usb0/PS5/Grand Theft Auto IV [{G4}].pkg", "Grand Theft Auto IV", G4, rest=7000)
# ---- ShadowMount: FileDen (Spieldatei intern, Einstellungen), vier Spiele mit Spieldatei auf dem USB-Laufwerk
sm_kachel("PPSA99923", "FileDen", "/user/data/homebrew/FileDen.ffpkg", 10000)
datei("/user/data/fileden/settings.json", "{}")
for tid, t in (("PPSA03524", "Grand Theft Auto: San Andreas \u2013 The Definitive Edition"), ("PPSA03527", "Grand Theft Auto III \u2013 The Definitive Edition"),
               ("PPSA03530", "Grand Theft Auto: Vice City \u2013 The Definitive Edition"), ("PPSA30528", "Red Dead Redemption")):
    sm_kachel(tid, t, f"/mnt/usb0/homebrew/{tid}.exfat", 20000)
# ---- PKG-Dateien ohne installiertes Spiel (nur auf dem USB-Laufwerk) - PS4-Spiele wie auf der .43
U4 = "/mnt/usb0/PS4"
pkg4(f"{U4}/DRIVECLUB [CUSA00003].pkg", "DRIVECLUB\u2122", "CUSA00003", "gd", rest=9000)
pkg4(f"{U4}/DRIVECLUB Update 01.28 [CUSA00003].pkg", "DRIVECLUB\u2122", "CUSA00003", "gp", "01.28", rest=8000)
pkg4(f"{U4}/HEAVY RAIN [CUSA02356].pkg", "HEAVY RAIN\u2122", "CUSA02356", "gd", rest=9500)
pkg4(f"{U4}/Red Dead Redemption 2 [CUSA08519].pkg", "Red Dead Redemption 2", "CUSA08519", "gd", rest=9900)
pkg4(f"{U4}/Red Dead Redemption 2 Update 01.32 [CUSA08519].pkg", "Red Dead Redemption 2", "CUSA08519", "gp", "01.32", rest=8800)
pkg4(f"{U4}/RDR2 Pre-Order Bonuses [CUSA08519].pkg", "Red Dead Redemption 2:  Pre-Order Bonuses", "CUSA08519", "ac", rest=100)
pkg4(f"{U4}/L.A. Noire [CUSA09172].pkg", "L.A. Noire", "CUSA09172", "gd", rest=9200)
pkg4(f"{U4}/L.A. Noire Update 01.04 [CUSA09172].pkg", "L.A. Noire", "CUSA09172", "gp", "01.04", rest=8100)
# ---- PS4-Trophaeen: auf der .43 fehlt /user/trophy ganz (kein Ordner) - absichtlich NICHT angelegt
# ---- Apps und Programme wie auf der .43: Payload Manager, ShadowMount+, PS5 Cleanup selbst (eigener Ort /data/homebrew/PSCL00001),
#      Programmdateien auf dem USB-Laufwerk, Jailbreak-Start ElNino mit Browserspeicher, Fehlerberichte, Autoloader, kstuff-Protokoll
kachel("PLDM00001", "Payload Manager", 65536, "http://127.0.0.1:9090/")
datei("/user/data/pldmgr/config.json", "{}")
kachel("FAKE10101", "ShadowMount+", 65536)
datei("/user/data/shadowmount/config.ini", "scan=1\n")
datei("/mnt/usb0/ShadowMountPlus_1.7beta13.elf", ELF + b"s" * 5000)
sm_kachel("PSCL00001", "PS5 Cleanup", "/user/data/homebrew/PS5Cleanup.ffpkg", 9000)
datei("/user/data/homebrew/PSCL00001/ps5cleanup.elf", ELF + b"c" * 6000)
datei("/system_data/httpcache/nobackup/PSCL00001/x", b"")
datei("/mnt/usb0/nanoDNS_0.4.elf", ELF + b"n" * 1300); datei("/user/data/nanodns/config.json", "{}")
for i, n in enumerate(("kstuff-ng-p2k-1.05.2.elf", "ftpsrv_v0.22.elf", "WK_Store_V1.2.5.elf", "ps5-app-dumper_v2.10.elf")):
    datei(f"/mnt/usb0/{n}", ELF + bytes([65 + i]) * (1000 + 100 * i))
kachel("ELNA00001", "ElNino eymenhuda's Fork v1.0.5", 65536, "http://127.0.0.1:7577/")
datei("/user/data/elnino_autoloader/config.json", "{}")
datei(f"/user/home/{K1}/webkit/shell/local/x", b"w" * 480)
for i in range(7): datei(f"/system_data/priv/error/history/0000013{i}.json", "{}")
datei("/mnt/usb0/ps5_autoloader/autoload.txt", b"kstuff.elf\n"); datei("/mnt/usb0/ps5_autoloader/kstuff.elf", ELF + b"k" * 1800)
datei("/user/data/kstuff_p3.log", b"[kstuff] start\n")
print("echt_43: Testbaum angelegt")
