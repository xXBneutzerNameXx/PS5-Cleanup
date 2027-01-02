# PS5 Cleanup 2.0 - Zusatz zum Testbaum echt_43 für test_zuordnung Lauf 27 (Paket vom 27.12.2026 15:40): die 14 PKG-Dateien von GTA VI wie auf dem
# USB-Stick der .43 (Art des Inhalts im Kopf, Feld 0x74: Spiel 0x20, Zusatzinhalt 0x21 - dort gelesen), dazu 41 Updates eines Spiels
# (Grenze PKG_EINZELN_MAX) und Programme ohne Kachel (ELF, Daten-Ordner).   python3 -I paket27_baum.py <w>
import os, struct, sys
W = sys.argv[1]
def datei(p, b):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True); open(q, "wb").write(b if isinstance(b, bytes) else b.encode())
def pkg5(pfad, tid, kennwort, typ, titel, app):
    basis = 0x1000; h = bytearray(basis); h[0:4] = b"\x7FFIH"; struct.pack_into("<Q", h, 0x58, basis)
    cid = "EP1004-%s_00-%s" % (tid, kennwort)
    js = '{"titleId":"%s",%s"contentId":"%s","contentVersion":"01.000.000","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, '"applicationCategoryType":0,' if app else "", cid, titel)
    tab = 0x2A80; c = bytearray(0x4000); c[0:4] = b"\x7FCNT"; struct.pack_into(">I", c, 0x10, 1); struct.pack_into(">I", c, 0x18, tab); c[0x40:0x40 + len(cid)] = cid.encode(); struct.pack_into(">I", c, 0x74, typ)
    struct.pack_into(">IIIIII", c, tab, 0x2000, 0, 0, 0, 0x3000, len(js)); c[0x3000:0x3000 + len(js)] = js.encode()
    datei(pfad, bytes(h) + bytes(c) + b"x" * 64)
H = "/mnt/usb0/homebrew/"
pkg5(H + "Grand Theft Auto VI - PPSA38500 - v1.2.1 - EU.pkg", "PPSA38500", "GRANDTHEFTAUTO00", 0x20, "Grand Theft Auto VI", True)
for k in ("00000000PREORDER", "0000PROMOTRACKER", "CONTENTPACK00001", "EXTRA00000000001", "EXTRA00000000002", "EXTRA00000000003", "EXTRA00000000004", "EXTRA00000000005",
          "GP00000000008580", "GTAPLUS00001T01M", "SAVEDATASARC0015", "STORY00000000001", "ULTIMATEPACK0000"): pkg5(H + "EP1004-PPSA38500_00-%s.pkg" % k, "PPSA38500", k, 0x21, k, False)
pkg5(H + "EP1004-PPSA38500_00-FREISCHALTUNG001.pkg", "PPSA38500", "FREISCHALTUNG001", 0x22, "Goldpaket", False)   # nach dem Muster der PS4: Zusatzinhalt ohne Daten, mit eigenem Namen
pkg5(H + "Gegenprobe - PPSA38501 - v1.0.pkg", "PPSA38501", "GEGENPROBE000000", 0x22, "Gegenprobe", True)            # Art unbekannt, aber ein Programm: Installationsdatei
for i in range(41): pkg5("/mnt/usb0/Updates/Wolkenreise 27 - PPSA38502 - v1.%02d - Update.pkg" % i, "PPSA38502", "WOLKENREISE27000", 0x20, "Wolkenreise 27", True)
ELF = b"\x7fELF\x02\x01\x01" + b"\0" * 57
for n, g in (("steinwerk27", 9000), ("nebelwerk27", 5000)): datei("/mnt/usb0/%s_v1.0.elf" % n, ELF + n.encode() + b"e" * g); datei("/user/data/%s/config.json" % n, '{"a":1}')
# E-2712-18 (27.12.2026 17:54): was der Payload Manager aufbewahrt - heruntergeladen (repo) und selbst hochgeladen (local); ftpsrv liegt auch auf dem Stick,
# nanoDNS hat eigene Einstellungen, ShadowMount+ eine eigene App. "fremdlader" ist ein zweiter Verwalter, von dem nur noch ein Programm da ist (kein Ordner, keine App).
PM = "/user/data/pldmgr/payloads/"
for n, d, g in (("ftpsrv", "ftpsrv_v0.23.elf", 1500), ("nanoDNS", "nanoDNS_0.4a.elf", 1400), ("shadowmountplus", "ShadowMountPlus_1.7.elf", 1300), ("werk27a", "werk27a_v1.0.elf", 7000), ("werk27b", "werk27b_v2.0.elf", 1200)):
    datei(PM + "repo/%s@e8cce5d1/%s" % (n, d), ELF + n.encode() + b"r" * g); datei(PM + "repo/%s@e8cce5d1/meta.json" % n, '{"kind":"repo"}')
for n, d, g in (("ftpsrv", "ftpsrv_v0.23.elf", 1100), ("werk27a", "werk27a_v0.9.elf", 1000), ("werk27c", "werk27c_v1.0.elf", 900)):
    datei(PM + "local/%s/%s" % (n, d), ELF + n.encode() + b"l" * g); datei(PM + "local/%s/meta.json" % n, '{"kind":"local","origin":"web_upload"}')
datei("/user/data/fremdlader/payloads/local/werk27d/werk27d_v1.0.elf", ELF + b"werk27d" + b"d" * 800)
datei(PM + "repo/katalog.json", "{}"); datei(PM + ".layout", "2")   # Prüfung 759 P3-1: lose Dateien neben den Programmen (.layout wie auf der .43)
