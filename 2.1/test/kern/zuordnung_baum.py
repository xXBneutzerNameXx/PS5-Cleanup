# PS5 Cleanup - Testbaum "PKG- und ELF-Dateien bei ihrem Spiel bzw. Programm" (PS5-Test 06.11.2026, Befunde 12 und 14,
# da_Chris86 17:47: "Jede ELF-Datei ... das muss ja überall sein"). Nur nachgebildete Dateien - nie eine PS5.
#   python3 zuordnung_baum.py <w>          Fälle für test_zuordnung (Lauf 0)
#   python3 zuordnung_baum.py <w> viele    2000 PKG-Dateien auf USB-Laufwerk, M.2 und intern (Lauf 2)
#   python3 zuordnung_baum.py <w> store_kaputt   NEU 1.0.9 (#145): ProsperoStore mit unlesbarem journal.json (Lauf 4)
#   python3 zuordnung_baum.py <w> store_ohne_journal   NEU 1.0.9 (Codex-Prüfung 137): ProsperoStore ohne journal.json (Lauf 5)
#   python3 zuordnung_baum.py <w> store_json_kaputt   NEU 1.0.9 (Codex-Prüfung 138): ProsperoStore mit journal.json ohne gültiges JSON (Lauf 6)
#   python3 zuordnung_baum.py <w> elnino_store   NEU 2.0 (Punkt 9 b/c): ElNino-Kachel und Store-Bilder je Spiel (Lauf 15)
import os, struct, sys

W = sys.argv[1]
art = sys.argv[2] if len(sys.argv) > 2 else "faelle"


def sfo(eintr):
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


def pkg(pfad, titel, tid, kat, ver="01.00", rest=64):
    """PS4-PKG-Kopf wie lauf_ps4.sh pkgdatei (normal), param.sfo bei 0x3000; rest = Bytes danach (Größe für "doppelt")"""
    s = sfo([("APP_VER", ver), ("CATEGORY", kat), ("TITLE", titel), ("TITLE_ID", tid)])
    so = 0x3000; tab = 0x2A80
    liste = [(0x0001, 0x2B00, 64), (0x0400, 0x2B40, 0x100), (0x1000, so, len(s)), (0x1200, 0x3800, 0x400)]
    h = bytearray(max(0x4000, so + len(s) + 16))
    h[0:4] = b"\x7FCNT"; struct.pack_into(">I", h, 0x10, len(liste)); struct.pack_into(">I", h, 0x18, tab)
    cid = ("UP0001-" + tid + "_00-PS5CLEANUPTEST01").encode(); h[0x40:0x40 + len(cid)] = cid
    for i, (eid, off, gr) in enumerate(liste): struct.pack_into(">IIIIII", h, tab + 32 * i, eid, 0, 0, 0, off, gr)
    h[so:so + len(s)] = s
    datei(pfad, bytes(h) + b"x" * rest)


def datei(pfad, inhalt=b"x"):
    p = W + pfad
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "wb") as f: f.write(inhalt if isinstance(inhalt, bytes) else inhalt.encode())


def ps4_spiel(tid, titel, kat="gd"):
    """installiert intern: App-Ordner mit app.pkg, Kachel-Infos mit param.sfo"""
    datei(f"/user/app/{tid}/app.pkg", b"p" * 100); datei(f"/user/app/{tid}/eboot.bin")
    for o in (f"/user/appmeta/{tid}/param.sfo", f"/system_data/priv/appmeta/{tid}/param.sfo"):
        datei(o, sfo([("CATEGORY", kat), ("TITLE", titel), ("TITLE_ID", tid)]))


def kachel(tid, titel, deeplink=None, kategorie=65536, content_id=None):
    dl = f',"deeplinkUri":"{deeplink}"' if deeplink else ""
    if content_id: dl += f',"contentId":"{content_id}"'
    j = f'{{"titleId":"{tid}","applicationCategoryType":{kategorie}{dl},"localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
    datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/system_data/priv/appmeta/{tid}/param.json", j); datei(f"/user/app/{tid}/eboot.bin")


ELF = b"\x7fELF\x02\x01\x01" + b"\0" * 57



# NEU 1.0.9 (#146): Daten-Ordner bekannter Apps (aus ihrem Quellcode) - fest bei ihrer Kachel, ohne Kachel unter Apps mit "gehört zu"
def exfat_mit_eboot(eboot, kette="stueck"):
    # NEU 1.3: kleines exFAT-Abbild mit eboot.bin im Hauptverzeichnis. kette: "stueck" (am Stück, ohne FAT-Kette), "sprung" (über die
    # FAT verstreut, Kette gültig) oder "bruch" (Kette endet, bevor die Datei voll ist)
    # NEU 1.3 (Codex-Prüfung 372): "verz_bruch" - das Hauptverzeichnis füllt seinen ersten Cluster (lauter andere Einträge), die FAT zeigt
    # danach ins Leere; der Eintrag der eboot.bin stünde erst dahinter (nicht lesbar)
    import struct
    SEK, CL, FAT_OFF, HEAP_OFF = 512, 4096, 32, 64
    ecl = (len(eboot) + CL - 1) // CL; ANZ = 2 + ecl + 2
    img = bytearray(HEAP_OFF * SEK + ANZ * CL)
    b = bytearray(512); b[0:3] = b"\xEB\x76\x90"; b[3:11] = b"EXFAT   "
    struct.pack_into("<QQIIIII", b, 64, 0, len(img) // SEK, FAT_OFF, 1, HEAP_OFF, ANZ, 2)
    b[108] = 9; b[109] = 3; b[110] = 1; b[510] = 0x55; b[511] = 0xAA; img[0:512] = b
    reihe = [3 + i for i in range(ecl)] if kette == "stueck" else [3] + [3 + ecl - i for i in range(ecl - 1)]   # Sprung: 3, dann rückwärts
    fat = [0xFFFFFFF8, 0xFFFFFFFF, 0xFFFFFFFF] + [0] * (ANZ + 2)
    if kette == "verz_bruch": reihe = [3 + i for i in range(ecl)]
    if kette not in ("stueck", "verz_bruch"):
        for i, c in enumerate(reihe): fat[c] = reihe[i + 1] if i + 1 < len(reihe) else 0xFFFFFFFF
        if kette == "bruch": fat[reihe[1]] = 0xFFFFFFFF
    if kette == "verz_bruch": fat[2] = 0x7FFFFFF0
    struct.pack_into("<%dI" % len(fat), img, FAT_OFF * SEK, *fat)
    name = "eboot.bin"; d = bytearray(32 * 3)
    d[0] = 0x85; d[1] = 2; d[4] = 0x20
    d[32] = 0xC0; d[33] = 0x01 | (0x02 if kette == "stueck" else 0); d[35] = len(name)
    struct.pack_into("<Q", d, 32 + 8, len(eboot)); struct.pack_into("<I", d, 32 + 20, 3); struct.pack_into("<Q", d, 32 + 24, len(eboot))
    d[64] = 0xC1
    for i, ch in enumerate(name): struct.pack_into("<H", d, 64 + 2 + 2 * i, ord(ch))
    if kette == "verz_bruch":   # erster Cluster des Hauptverzeichnisses: nur andere Einträge (Typ 0x81), kein Ende - die eboot.bin steht nicht darin
        for o in range(0, CL, 32): img[HEAP_OFF * SEK + o] = 0x81
    else: img[HEAP_OFF * SEK: HEAP_OFF * SEK + len(d)] = d
    for i, c in enumerate(reihe):
        o = HEAP_OFF * SEK + (c - 2) * CL; t = eboot[i * CL:(i + 1) * CL]; img[o:o + len(t)] = t
    return bytes(img)

def abbild_app(tid, titel, kette, eboot):
    j = '{"titleId":"%s","applicationCategoryType":65536,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, titel)
    datei(f"/user/app/{tid}/sce_sys/param.json", j); datei(f"/user/appmeta/{tid}/param.json", j)
    datei(f"/user/app/{tid}/mount_img.lnk", f"/mnt/shadowmnt/{tid}\n/mnt/ext1/homebrew/{titel}.exfat")
    datei(f"/mnt/ext1/homebrew/{titel}.exfat", exfat_mit_eboot(eboot, kette))

def app_daten_baum():
    kachel("PPSA11018", "PC5")
    datei("/user/data/prospero-win/prefixes/spiel/drive_c/Games/spiel.exe", b"MZ" + b"\0" * 100)   # heißt nicht wie die Kachel
    datei("/user/data/savagewind/game/romfs/Actor/a.bin", b"r" * 200)                            # App nicht installiert, eigene Spieldateien
    datei("/user/data/vlc/vlcrc", b"v")                                                         # App nicht installiert, nur Einstellungen
    datei("/user/data/vlcx/notiz.txt", b"n")                                                    # Gegenprobe: unbekannt - Sonstiges
    datei("/user/data/homebrew/prospero-win/notiz.txt", b"n")   # Codex-Prüfung 137: gleichnamiger Ordner in homebrew - nicht belegt, nicht fest zu PC5
    # NEU 1.9 (Zuordnungs-Test .102 17.12.2026): PS5MC (Kodi) hat seinen Benutzerordner in /data/homebrew/kodi-psmc (HB_DATEN)
    kachel("PPSA99420", "PS5MC (Kodi)")
    datei("/user/data/homebrew/kodi-psmc/.kodi/userdata/guisettings.xml", b"<settings/>")
    kachel("ILNY26228", "Patch Manager", "http://127.0.0.1:23900")   # PS5-Test 09.11.2026: ps-patch-system, Ordner heißt "user"
    datei("/user/data/user/patches/xml_prospero/PPSA01234.xml", b"<Patch/>"); datei("/user/data/user/patch_backup/cache.bin", b"c" * 50)
    # NEU 1.0.10: ein Ordner, zwei Kennungen - nur die Spiegel-Kachel PPSA99016 ist da (nicht PPSA99008); neue App ohne Kachel
    kachel("PPSA99016", "ProsperoEden Mirror")
    datei("/user/data/prosperoeden/user/nand/system.bin", b"s" * 30)
    datei("/user/data/mupen64plus/roms/spiel.z64", b"z" * 300)
    # F-137/F-138 (Protokolle #3654, #3794; Ablageorte wie in der Anleitung von PS5Save): Spielstaende liegen tief im Ordner, der Sammelordner games steht fuer sich
    datei("/user/data/SwanStationPS5/games/spiel.cue", b"c" * 90); datei("/user/data/SwanStationPS5/config/einstellung.yml", b"a: 1")
    datei("/user/data/SwanStationPS5/dev_hdd0/home/00000001/savedata/BLES00001/PARAM.SFO", b"s" * 60)
    datei("/user/data/fbneo/config/a.ini", b"a=1"); os.makedirs(W + "/user/data/fbneo/home/savedata", exist_ok=True)   # Gegenprobe: leer
    datei("/user/data/homebrew/PPSA50011/saves/profil/stand.bin", b"s" * 40)   # Rest einer App ohne Kachel
    datei("/user/data/homebrew/PPSA50012/daten/a.bin", b"d" * 40)              # Gegenprobe
    datei("/mnt/ext1/fbneo/games/spiel.zip", b"PK" + b"z" * 50)
    datei("/user/data/Traumwerk/PSP/SAVEDATA/ULES00001/DATA.BIN", b"s" * 70)   # Programm schon geloescht (wie PS5SXP), Spielstaende noch da
    # Pruefung 823: Ordner mit Punkt im Namen, Spiel ohne Kennung im Ordnernamen, bekanntes Homebrew, eigene Dateien auf der M.2, Kopie von app.db
    datei("/user/data/Traumwerk.bak/PSP/SAVEDATA/ULES00002/DATA.BIN", b"m" * 80); datei("/user/data/Traumwerk.bak/einst.ini", b"a=1")
    datei("/user/data/Spielkiste/sce_sys/param.json", '{"titleId":"PPSA45992"}'); datei("/user/data/Spielkiste/eboot.bin", b"e" * 90)   # Pruefung 825 P2-3
    os.makedirs(W + "/user/data/homebrew/Raetselkiste/sce_sys/param.json", exist_ok=True); datei("/user/data/homebrew/Raetselkiste/eboot.bin", b"e" * 90)   # Pruefung 826 P2-1: param.json da, aber nicht lesbar
    datei("/user/data/homebrew/Werkbank/sce_sys/param.json", '{"titleId":"WRKB00001"}'); datei("/user/data/homebrew/Werkbank/eboot.bin", b"e" * 90)   # Gegenprobe P3-3: ein Programm
    datei("/user/data/Mondwerk/memcards/Mcd001.ps2", b"m" * 80)
    datei("/user/data/homebrew/Sternenjagd/sce_sys/param.json", '{"titleId":"PPSA45991"}'); datei("/user/data/homebrew/Sternenjagd/eboot.bin", b"e" * 90)
    datei("/mnt/ext1/meine_saves.7z", b"7z" + b"x" * 60); datei("/mnt/ext1/Zeugs/brief.txt", b"b" * 20)
    datei("/user/data/dbsicherung_alt/app.db", b"SQLite format 3\0" + b"d" * 90); datei("/user/data/dbsicherung_alt/notiz.txt", b"n" * 20)
    datei("/user/data/homebrew/PPSA50013/savestates/a.st", b"s" * 30)   # Pruefung 822 P3-1
    for _i in range(160): os.makedirs(W + "/user/data/Traumwerk/a%03d" % _i, exist_ok=True)   # viele Ordner vor PSP: das Budget darf nicht vorher leer sein
    datei("/mnt/usb0/PS5-Cleanup-Sicherung_alt/PS5-0123456789ab/inhalt.json", b"{}" + b" " * 30)

# NEU 1.0.9 (#145): ProsperoStore (darkxex/ProsperoStore @44ae9f6) wie auf der PS5 - Belege intern, Arbeitsordner je Laufwerk.
# journal_ok=False: journal.json lässt sich nicht lesen (Lauf 4) bzw. ist kein JSON (kaputt=True, Lauf 6) - dann wird nichts herausgelöst
def store_baum(journal_ok, journal=True, kaputt=False):
    def pj(tid, titel):
        return f'{{"titleId":"{tid}","contentVersion":"01.000.000","localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
    def beleg(tid, nennt=None):
        null64 = "0" * 64
        return f'{{"schema":1,"titleId":"{nennt or tid}","location":"/data/homebrew","contentVersion":"01.000.000","releaseTag":"v1","sha256":"{null64}","installedAt":"2026-11-08T08:00:00Z"}}\n'
    kachel("PPSA99000", "ProsperoStore"); kachel("PPSA99708", "Eichenhain"); kachel("PPSA99716", "Kieselbach")
    S, M = "/user/data/prosperostore", "/mnt/ext1/prosperostore"
    os.makedirs(W + "/mnt/ext1/user/app", exist_ok=True)
    datei("/user/data/homebrew/PPSA99708/sce_sys/param.json", pj("PPSA99708", "Eichenhain")); datei("/user/data/homebrew/PPSA99708/eboot.bin", ELF + b"k")
    # gehört der App: Beleg, aufgehobene Fassung (mit selbst hineingelegter Datei), nicht fertig gelöschte App, angefangener Download
    datei(f"{S}/receipts/PPSA99708.json", beleg("PPSA99708")); datei(f"{S}/receipts/PPSA99716.json", beleg("PPSA99716"))
    datei(f"{S}/previous/PPSA99708/sce_sys/param.json", pj("PPSA99708", "Eichenhain")); datei(f"{S}/previous/PPSA99708/eden/roms/spiel.bin", b"r" * 300)
    datei(f"{S}/trash/PPSA99708/eboot.bin", ELF + b"t")
    datei(f"{S}/previous/PPSA99716/sce_sys/param.json", pj("PPSA99716", "Kieselbach")); datei(f"{S}/previous/PPSA99716/notiz.txt", b"n")
    if journal_ok:   # Befund 12: eine PKG-Datei in der aufgehobenen Fassung steht bei ihrem Spiel
        pkg(f"{S}/previous/PPSA99716/pakete/Wolkenreise - CUSA40001 - v1.07 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.07", rest=30)
    datei(f"{S}/staging/PPSA99716.zip", b"z" * 70)
    # bleibt im Rest: falscher und kaputter Beleg, keine Kennung, Kleinschreibung, Verknüpfung, angefangene Arbeit laut journal.json
    datei(f"{S}/receipts/PPSA99710.json", beleg("PPSA99710", "PPSA99711")); datei(f"{S}/receipts/PPSA99712.json", "kaputt")
    datei(f"{S}/previous/notiz.txt", b"n"); datei(f"{S}/previous/ppsa99715/datei.txt", b"x")
    os.symlink("../trash", W + f"{S}/previous/PPSA99714")
    if journal:
        jt = '{"schema":1,"operation":"install","state":"staging","titleId":"PPSA99713","location":"/data/homebrew"}\n'
        if journal_ok: datei(f"{S}/journal.json", jt)
        elif kaputt: datei(f"{S}/journal.json", "kaputt{")   # Codex-Prüfung 138: kein JSON (Lauf 6)
        else:   # Codex-Prüfung 138: gültiger Inhalt, aber nicht lesbar - auch unter root (PS5 Cleanup öffnet nie eine Verknüpfung)
            datei(f"{S}/journal_daten.json", jt); os.symlink("journal_daten.json", W + f"{S}/journal.json")
    datei(f"{S}/staging/PPSA99713.zip", b"z" * 50); datei(f"{S}/staging/PPSA99713/eboot.bin", ELF + b"u")
    datei(f"{S}/settings.txt", b"s"); datei(f"{S}/logs/store.log", b"l"); datei(f"{S}/cache/bild.png", b"p")
    if journal_ok:   # Codex-Prüfung 137: PKG-Datei im Rest - steht bei ihrem Spiel, der Rest des Unterordners bleibt bei ProsperoStore
        pkg(f"{S}/cache/pakete/Notizbuch - CUSA40003 - v1.01 - Update.pkg", "Notizbuch", "CUSA40003", "gp", "01.01", rest=31)
        datei(f"{S}/cache/pakete/info.txt", b"i")
    # M.2: App gelöscht (keine Kachel) - ihre aufgehobene Fassung und ein angefangener Download; dazu ein Rest von ProsperoStore
    datei(f"{M}/previous/PPSA99709/sce_sys/param.json", pj("PPSA99709", "Moosgarten")); datei(f"{M}/previous/PPSA99709/saves/stand1.sav", b"v" * 40)
    datei(f"{M}/staging/PPSA99709.zip", b"z" * 60); datei(f"{M}/staging/teil.tmp", b"t")
    os.makedirs(W + f"{M}/backup", exist_ok=True)

if art == "faelle":
    # --- PKG (Befund 12) ---
    ps4_spiel("CUSA40001", "Wolkenreise")
    ps4_spiel("CUSA40003", "Notizbuch", "gde")                       # eine App (PS4), installiert
    U = "/mnt/usb0"
    pkg(f"{U}/PS4/Wolkenreise - CUSA40001 - v1.00 - EU.pkg", "Wolkenreise", "CUSA40001", "gd", rest=11)
    pkg(f"{U}/PS4/Wolkenreise - CUSA40001 - v1.02 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.02", rest=12)
    pkg(f"{U}/PS4/Nebelpfad - CUSA40002 - v1.00 - EU.pkg", "Nebelpfad", "CUSA40002", "gd", rest=500)   # dieselbe Datei auch auf der M.2
    pkg(f"{U}/PS4/Nebelpfad - CUSA40002 - v1.05 - EU - Update.pkg", "Nebelpfad", "CUSA40002", "gp", "01.05", rest=13)
    pkg(f"{U}/PS4/Notizbuch - CUSA40003 - v1.00.pkg", "Notizbuch", "CUSA40003", "gde", rest=14)
    pkg(f"{U}/PS4/Zeichenbrett - CUSA40004.pkg", "Zeichenbrett", "CUSA40004", "gde", rest=15)
    # NEU 2.0 (Konsolentest .43 26.12.2026, GTA VI hieß "00000000PREORDER" und stand unter INSTALLIERT): nicht installiertes Spiel, dessen erste
    # PKG-Datei als Namen nur das Kennwort ihrer Inhaltskennung trägt (wie im Dateinamen), die zweite den echten Namen. Gegenproben: Kennwort im
    # Kopf (pkg() schreibt UP0001-<id>_00-PS5CLEANUPTEST01) ohne Namen im Dateinamen; echter Name aus 16 Großbuchstaben bleibt ein Name.
    pkg(f"{U}/GTA/EP0001-CUSA40030_00-00000000PREORDER.pkg", "00000000PREORDER", "CUSA40030", "gd", rest=50)
    pkg(f"{U}/GTA/Sternenfall - CUSA40030 - v1.00 - EU.pkg", "Sternenfall", "CUSA40030", "gd", rest=51)
    pkg(f"{U}/GTA/CUSA40031.pkg", "PS5CLEANUPTEST01", "CUSA40031", "gd", rest=52)
    pkg(f"{U}/GTA/ABCDEFGHIJKLMNOP - CUSA40032.pkg", "ABCDEFGHIJKLMNOP", "CUSA40032", "gd", rest=53)
    datei(f"{U}/PS4/unbekannt.pkg", b"kein PKG")
    datei(f"{U}/PS4/Cover/bild.jpg", b"jpg"); datei(f"{U}/PS4/liesmich.txt", b"txt")
    # 1.0.10 (PS5-Test 12.11.2026, Bild von 1.0.9): ps4mounts Bibliothek <Laufwerk>/ps4/<Spielnummer>/app.pkg mit Notiz origin.txt
    pkg(f"{U}/ps4/CUSA40021/app.pkg", "Regennacht", "CUSA40021", "gd", rest=31)
    datei(f"{U}/ps4/CUSA40021/origin.txt", "app.pkg\tRegennacht - CUSA40021 - v1.00 - EU.pkg\n")
    datei(f"{U}/ps4/CUSA40022/origin.txt", "app.pkg\tAltlast - CUSA40022 - v1.00 - EU.pkg\n")   # PKG schon weg: ein Rest
    # Codex-Prüfung 166: ein Ordner "origin.txt" ist keine Notiz; eine Bibliothek nur mit einer Notiz ohne PKG
    pkg(f"{U}/ps4/CUSA40024/app.pkg", "Funkstille", "CUSA40024", "gd", rest=32)
    datei(f"{U}/ps4/CUSA40024/origin.txt/backup.zip", b"zip")
    datei("/mnt/usb1/ps4/CUSA40023/origin.txt", "app.pkg\tEinsam - CUSA40023 - v1.00 - EU.pkg\n")
    # Codex-Prüfung 167: auf der M.2 kommt der Spielnummer-Ordner einzeln an
    pkg("/mnt/ext1/ps4/CUSA40025/app.pkg", "Steinbruch", "CUSA40025", "gd", rest=33)
    datei("/mnt/ext1/ps4/CUSA40025/origin.txt", "app.pkg\tSteinbruch - CUSA40025 - v1.00 - EU.pkg\n")
    datei("/mnt/ext1/ps4/CUSA40026/origin.txt", "app.pkg\tFernweh - CUSA40026 - v1.00 - EU.pkg\n")
    for i in range(8):                                                   # ab 6 gleicher Art auf einem Speicher: eine Zeile
        pkg(f"{U}/DLC/EP0001-CUSA40002_00-NEBELDLC0000000{i}.pkg", f"Nebelpfad Paket {i}", "CUSA40002", "ac", rest=20 + i)
    M = "/mnt/ext1"
    os.makedirs(W + M + "/user/app", exist_ok=True)
    pkg(f"{M}/PKG/Nebelpfad - CUSA40002 - v1.00 - EU.pkg", "Nebelpfad", "CUSA40002", "gd", rest=500)
    pkg(f"{M}/PKG/EP0001-CUSA40002_00-NEBELDLC00000010.pkg", "Nebelpfad Paket 10", "CUSA40002", "ac", rest=40)
    pkg(f"{M}/PKG/EP0001-CUSA40002_00-NEBELDLC00000011.pkg", "Nebelpfad Paket 11", "CUSA40002", "ac", rest=41)
    pkg("/user/data/pkg/Wolkenreise - CUSA40001 - v1.03 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.03", rest=16)
    pkg(f"{U}/Sammlung/A/B/C/Tiefsee - CUSA40005 - v1.00.pkg", "Tiefsee", "CUSA40005", "gd", rest=17)
    pkg(f"{U}/Sammlung/A/B/C/D/Zu tief - CUSA40006.pkg", "Zu tief", "CUSA40006", "gd", rest=18)
    datei(f"{U}/Sammlung/A/notiz.txt", b"n")
    # --- Codex-Prüfung 83 ---
    # P1: tiefer als 8 Ebenen ungeprüft -> der ganze Ordner bleibt EIN Eintrag (auch die flache PKG-Datei darin)
    pkg(f"{U}/Tief/1/2/3/4/5/6/7/8/9/Grund - CUSA40007.pkg", "Grund", "CUSA40007", "gd", rest=22)
    pkg(f"{U}/Tief/1/Flach - CUSA40008.pkg", "Flach", "CUSA40008", "gd", rest=23)
    # NEU 1.0.10: Tiefe 9 wird geprüft (Grenze 64) - erst darunter bleibt ein Ordner ungeprüft
    pkg(f"{U}/Ganztief/" + "x/" * 66 + "Unten - CUSA40019.pkg", "Unten", "CUSA40019", "gd", rest=24)
    # P1: Tool-Ordner mit PKG-Datei und Spielstand-Sicherung - der Rest bleibt ein (roter) Tool-Ordner
    datei("/user/data/ps5upload/backups/spiel2/sdimg", b"Spielstand")
    pkg("/user/data/ps5upload/Wolkenreise - CUSA40001 - v1.04 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.04", rest=19)
    # P2: zweites USB-Laufwerk - eigene Zeilen, "doppelt" zwischen beiden Laufwerken
    for i in range(3):
        pkg(f"/mnt/usb1/DLC/EP0001-CUSA40002_00-NEBELDLC0000002{i}.pkg", f"Nebelpfad Paket 2{i}", "CUSA40002", "ac", rest=60 + i)
    pkg("/mnt/usb1/PS4/Wolkenreise - CUSA40001 - v1.02 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.02", rest=12)
    # P2: leerer Rest eines Spiels (/user/app ohne app.pkg und eboot.bin) ist nicht installiert
    os.makedirs(W + "/user/app/CUSA40009", exist_ok=True)
    for o in ("/user/appmeta/CUSA40009/param.sfo", "/system_data/priv/appmeta/CUSA40009/param.sfo"):
        datei(o, sfo([("CATEGORY", "gd"), ("TITLE", "Leerlauf"), ("TITLE_ID", "CUSA40009")]))
    pkg(f"{U}/PS4/Leerlauf - CUSA40009 - v1.00.pkg", "Leerlauf", "CUSA40009", "gd", rest=21)
    # P3: dieselbe Datei wie in der Zeile "Zusatzinhalte (8 PKG-Dateien)" auch auf der M.2
    pkg("/mnt/ext1/PKG/EP0001-CUSA40002_00-NEBELDLC00000000.pkg", "Nebelpfad Paket 0", "CUSA40002", "ac", rest=20)
    # --- Codex-Prüfung 85 ---
    # P1: unbekanntes Tool mit Kachel, Sicherungen und einer PKG-Datei im Daten-Ordner - der Rest bleibt rot bei der Kachel
    kachel("TEMU71030", "TestEmulator")
    datei("/user/data/TestEmulator/backups/spiel3/sdimg", b"Spielstand")
    pkg("/user/data/TestEmulator/Wolkenreise - CUSA40001 - v1.05 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.05", rest=24)
    # P2: tote ShadowMount-Kachel (Spieldatei fehlt) ist kein installiertes Spiel
    tot = "PPSA40010"
    j = f'{{"titleId":"{tot}","localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"Totenreich"}}}},"contentVersion":"01.00"}}'
    datei(f"/user/app/{tot}/sce_sys/param.json", j); datei(f"/user/appmeta/{tot}/param.json", j)
    datei(f"/user/app/{tot}/mount_img.lnk", f"/mnt/shadowmnt/{tot}\n/mnt/ext1/homebrew/Totenreich - {tot}.exfat")
    pkg(f"{U}/PS5/Totenreich - {tot} - v1.00.pkg", "Totenreich", tot, "gd", rest=25)
    # --- Codex-Prüfung 86 ---
    # P2: eine Kachel heißt wie der Unterordner im Rest eines Tool-Ordners ("backups") - der Rest bleibt bei seinem Besitzer
    kachel("BACK71031", "Backups")
    # --- Codex-Prüfung 90 ---
    # P2: Tool-Kachel mit LEEREM App-Ordner (nur noch die Kachel-Infos) ist kein installiertes Programm - ihre PKG-Datei steht unter
    # "Leerwerkzeug · nicht installiert"
    tl = "LEER71033"
    j = f'{{"titleId":"{tl}","applicationCategoryType":65536,"deeplinkUri":"http://127.0.0.1:9095/","localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"Leerwerkzeug"}}}}}}'
    datei(f"/user/appmeta/{tl}/param.json", j); datei(f"/system_data/priv/appmeta/{tl}/param.json", j)
    os.makedirs(W + f"/user/app/{tl}", exist_ok=True)
    pkg(f"{U}/Leerwerkzeug-{tl}.pkg", "Leerwerkzeug", tl, "gd", rest=26)
    # --- Codex-Prüfung 90 (P1) ---
    # Ordner mit mehr Einträgen, als die PKG-Suche je Ordner liest (10000): bleibt EIN Eintrag, kann PKG-Dateien enthalten - rot, nur einzeln
    for i in range(10001): datei(f"{U}/Viele/f{i:05d}.txt", b"v")
    pkg(f"{U}/Viele/Paket - CUSA40011.pkg", "Paket", "CUSA40011", "gd", rest=29)
    # --- Codex-Prüfung 93 ---
    # P1: PKG-Datei in einem Ordner, in dem auch eine Kopie von PS5 Cleanup liegt ("alles außer PS5 Cleanup") - auch dort bei ihrem Spiel
    datei("/user/data/pldmgr/local/ps5c/ps5c.elf", b"\x7fELF" + b"\0" * 2000 + b"PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" + b"\0" * 1100000)
    datei("/user/data/pldmgr/local/notiz.txt", b"n")
    pkg("/user/data/pldmgr/Pakete/Wolkenreise - CUSA40001 - v1.06 - EU - Update.pkg", "Wolkenreise", "CUSA40001", "gp", "01.06", rest=28)
    # Gegenprobe: dieselbe Art Kachel MIT Inhalt im App-Ordner - ihre PKG-Datei steht bei ihr
    kachel("VOLL71034", "Vollwerkzeug", "http://127.0.0.1:9096/")
    pkg(f"{U}/Vollwerkzeug-VOLL71034.pkg", "Vollwerkzeug", "VOLL71034", "gd", rest=27)
    # --- Codex-Prüfung 98 ---
    # P1: Daten-Ordner eines bekannten Tools (ps5save) mit einer Kopie von PS5 Cleanup, einer PKG-Datei und Spielstand-Sicherungen ("alles
    # außer PS5 Cleanup"): die Sammelzeile bleibt Daten des Tool-Ordners - rot, nicht "neu herunterladen"; ebenso der Rest eines dort
    # aufgeteilten Unterordners. Gegenprobe: unbekannter Ordner (sicherer) - wie der ganze Ordner "Inhalt unbekannt", nicht "neu herunterladen"
    for o in ("ps5save", "sicherer"):
        datei(f"/user/data/{o}/ps5c.elf", b"\x7fELF" + b"\0" * 2000 + b"PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" + b"\0" * 1100000)
        datei(f"/user/data/{o}/backups/spiel1/sdimg", b"Spielstand")
    pkg("/user/data/ps5save/Sternfall - CUSA40041 - v1.00.pkg", "Sternfall", "CUSA40041", "gd", rest=35)
    pkg("/user/data/ps5save/ablage/Sternfall - CUSA40041 - v1.01 - Update.pkg", "Sternfall", "CUSA40041", "gp", "01.01", rest=36)
    datei("/user/data/ps5save/ablage/notiz.txt", b"n")
    # --- PS5-Test 07.11.2026 (da_Chris86 08:46) ---
    # Entpack-Ordner von Orbit Store mit EINEM Spielordner (Spielnummer im Namen, darin halb entpackte .pak-Dateien wie auf da_Chris86s M.2):
    # gehört zu diesem Spiel. Gegenprobe: zwei verschiedene Spielnummern darin - bleibt für sich
    kachel("PPSA40042", "Sternwind", kategorie=0)
    AMPR = b"AMPR" + b"\0" * 60
    datei("/mnt/ext1/homebrew/.orbit-extract-a1b2c3d4/LIZARD  Sternwind     01.000.000 PPSA40042/ampr_assets-bulk-lane00-vol00-002.pak", AMPR)
    datei("/mnt/ext1/homebrew/.orbit-extract-a1b2c3d4/LIZARD  Sternwind     01.000.000 PPSA40042/ampr_assets-default-lane00-vol00-003.pak", AMPR)
    datei("/mnt/ext1/homebrew/.orbit-extract-e5f6a7b8/Sternwind PPSA40042/ampr_assets-bulk-lane00-vol00-001.pak", AMPR)
    datei("/mnt/ext1/homebrew/.orbit-extract-e5f6a7b8/Anderes PPSA40043/ampr_assets-bulk-lane00-vol00-001.pak", AMPR)
    # PKG-Datei im PS5-Format (Kopf "\x7FFIH", Spielnummer nicht lesbar) im Daten-Ordner eines Tools mit Kachel: gehört zu diesem Tool
    datei("/user/data/TestEmulator/TestEmulator_2.0.pkg", b"\x7fFIH" + b"\0" * 300)
    # Codex-Prüfung 102: dasselbe, wenn im Ordner NUR diese PKG-Datei liegt (kein Rest); Gegenprobe: Ordner ohne passende Kachel bleibt unter
    # Sonstiges; eine Verknüpfung .orbit-extract-... auf einen Entpack-Ordner gehört zu keinem Spiel
    kachel("NURP71035", "Nurpaket")
    datei("/user/data/Nurpaket/Nurpaket_1.0.pkg", b"\x7fFIH" + b"\1" * 300)
    datei("/user/data/Fremdablage/fremd.pkg", b"\x7fFIH" + b"\2" * 300)
    os.symlink(".orbit-extract-a1b2c3d4", W + "/mnt/ext1/homebrew/.orbit-extract-c9c9c9c9")
    # Codex-Prüfung 103: derselbe Namensvergleich wie für den Ordner, auch "ps5-" vorne (Ordner ps5-webdateien zur Kachel "Webdateien")
    kachel("WEBD71036", "Webdateien")
    datei("/user/data/ps5-webdateien/setup.pkg", b"\x7fFIH" + b"\3" * 300)
    # --- PS5-Test 07.11.2026 (da_Chris86: Orbit Store "in einem Block unter Apps") ---
    # dasselbe Programm zweimal: Tool-Kachel (ELF, Bedienung im Browser) und App über ShadowMount (.ffpkg auf der M.2), beide "Sternhafen"
    def sm_kachel(tid, titel, kategorie, groesse=100, spieldatei=True):
        j = f'{{"titleId":"{tid}","applicationCategoryType":{kategorie},"localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
        datei(f"/user/app/{tid}/sce_sys/param.json", j); datei(f"/user/appmeta/{tid}/param.json", j)
        datei(f"/user/app/{tid}/mount_img.lnk", f"/mnt/shadowmnt/{tid}\n/mnt/ext1/homebrew/{tid}.ffpkg")
        if spieldatei: datei(f"/mnt/ext1/homebrew/{tid}.ffpkg", b"F" * groesse)
    kachel("ORBT71040", "Sternhafen", "http://127.0.0.1:34177/")
    sm_kachel("PPSA71041", "Sternhafen", 0, 50000)   # Spieldatei größer als die Kachel - steht trotzdem direkt hinter ihr (Codex-Prüfung 109)
    # Gegenprobe: unter Apps zwei Kacheln "Zwilling" - die ShadowMount-Kachel gleichen Namens bleibt unter Spiele (nicht raten)
    kachel("ZWIL71042", "Zwilling", "http://127.0.0.1:9097/"); kachel("ZWIL71043", "Zwilling", "http://127.0.0.1:9098/")
    sm_kachel("PPSA71044", "Zwilling", 0)
    # App über ShadowMount ohne Tool-Kachel, laut eigenen Angaben eine App (applicationCategoryType 65536): unter Apps
    sm_kachel("PPSA71045", "Ladenfenster", 65536)
    # Codex-Prüfung 109 (P3): App über ShadowMount, deren Spieldatei fehlt (tote Kachel) - unter Apps, Art wie unter Spiele
    sm_kachel("PPSA71046", "Ladenleer", 65536, spieldatei=False)
    # Prüfer 110 (P3): dieselbe App normal installiert und zusätzlich über ShadowMount - ein Block, auch beim Zählen
    kachel("APPN71047", "Doppelapp")
    sm_kachel("PPSA71048", "Doppelapp", 65536)
    # --- ELF (Befund 14 und da_Chris86 17:47) ---
    kachel("WKAL00001", "WebKit Autoloader v0.4.0", "http://127.0.0.1:7577/")   # Jailbreak-Einstieg (itsPLK)
    # NEU 1.8 (E1): heruntergeladenes Systemupdate - wird nur gemeldet, nie angeboten
    datei("/update/PS5UPDATE.PUP", b"P" * 2048)
    # NEU 1.8 (R2): Werkzeug-, Sammel- und Patch-Ordner mit einer Datei, die eine Kachel nennt - nicht "erkannt"; ein fremder Ordner schon
    kachel("PPSA71090", "Sonnenkind")
    datei("/user/data/wfm/PPSA71090.json", "{}")
    datei("/user/data/payloads/PPSA71090.json", "{}")
    datei("/user/data/fg-patches/PPSA71090.xml", "<p/>")
    datei("/user/data/sonnenwerk/PPSA71090.json", "{}")
    datei(f"{U}/webkit-autoloader-installer_v0.6.2.elf", ELF + b"a")
    datei(f"{U}/webkit-autoloader-installer_v0.7.0-dev-3a34c3b.elf", ELF + b"b")
    datei("/user/data/ps5_autoloader/autoload.txt", b"kstuff.elf\n")
    kachel("WERK71020", "Werkzeugkiste v2.1", "http://127.0.0.1:8893")
    datei(f"{U}/werkzeugkiste_v2.0.elf", ELF + b"c"); datei(f"{U}/Werkzeugkiste-2.1.elf", ELF + b"d")
    datei(f"{U}/Zangenwerk_v0.4.4.elf", ELF + b"e"); datei(f"{U}/Zangenwerk_v0.4.9-pre.elf", ELF + b"f")
    datei(f"{U}/ps5-hammer_v1.elf", ELF + b"g"); datei(f"{U}/hammer-ps5-v2.elf", ELF + b"h")
    datei(f"{U}/einzeln_v1.elf", ELF + b"i")
    kachel("SPUR71021", "Spurensuche 3")                                   # Titel mit Zahl, aber ohne Version: bleibt
    datei(f"{U}/spurensuche_v1.elf", ELF + b"j")
    # NEU 1.5 (da_Chris86 02.12.2026, vlc_helper_0.6.1.elf neben VLC): kurzer App-Name (3 Zeichen) - die Programmdatei gehört nur dazu,
    # wenn sie selbst die Kennung der App nennt; ohne Kennung bleibt sie für sich
    kachel("KURZ71050", "Uhu")
    datei(f"{U}/uhu_helper_0.2.elf", ELF + b"..built-in: KURZ71050 PPSA00001..")
    datei(f"{U}/uhu_werkzeug.elf", ELF + b"ohne Kennung")
    datei(f"{U}/uhu_ding.elf", ELF + b"/data/KURZ710501/config.ini")   # Codex 590: nur ein Teiltreffer der Kennung
    # NEU 1.5 (da_Chris86 03.12.2026, /user/data/GTAIV stand unter Sonstiges): Kürzel-Regel - Ordnername = Kürzel des Titels oder
    # Namensteil der Content-ID, mind. 4 Zeichen, genau ein Spiel; sonst nicht raten
    kachel("KUER71061", "Grand Theft Auto IV", kategorie=0, content_id="UP9000-KUER71061_00-GTAIVPS500000000")
    kachel("KUER71062", "Grand Theft Auto V", kategorie=0)
    kachel("KUER71063", "Tekken Tag Tournament 2", kategorie=0)
    kachel("KUER71064", "Alpha Beta Chi", kategorie=0)
    kachel("KUER71065", "Super Mega Game X", kategorie=0)
    kachel("KUER71066", "Silver Moon Gate X", kategorie=0)
    kachel("KUER71067", "Ninja Ronin Saga", kategorie=0, content_id="EP0001-KUER71067_00-SHINOBIPS4000000")
    kachel("KUER71068", "Xeno Echo Moon Uprising", kategorie=0)   # Codex 594: XEMU = Ordner xemu der bekannten App XPSemu (ohne Kachel)
    datei("/user/data/xemu/config.ini", b"x")
    datei("/user/data/GTAIV/settings.cfg", b"x")
    datei("/user/data/TTT2/save.dat", b"x")
    datei("/user/data/ABC/cfg.ini", b"x")          # nur 3 Zeichen: nicht zuordnen
    datei("/user/data/SMGX/cfg.ini", b"x")         # passt zu zwei Spielen: nicht raten
    datei("/user/data/GTAVI/cfg.ini", b"x")        # kein Kürzel eines Spiels: nicht zuordnen
    datei("/user/data/GTAV/cfg.ini", b"x")         # gehört zu GTA V, nicht zu GTA IV
    datei("/user/data/Shinobi/cfg.ini", b"x")   # Namensteil der Content-ID (ohne Groß/Klein, ohne PS4 und Nullen)
    # --- Befund 2: bekannter wichtiger Ordner ohne Inhalt / mit Inhalt ---
    os.makedirs(W + "/user/data/etaHEN/cheats", exist_ok=True); os.makedirs(W + "/user/data/etaHEN/plugins", exist_ok=True)
    datei("/user/data/etaHEN/config.ini", b"")
    datei("/user/data/garlic/backups/spiel1/sdimg", b"Spielstand")
    # --- NEU 1.0.9 (#145): ProsperoStore - Beleg, aufgehobene Fassung und Reste stehen bei ihrer App, der Rest bei ProsperoStore ---
    store_baum(True)
    app_daten_baum()   # NEU 1.0.9 (#146)
    # --- NEU 1.0.10 (da_Chris86 12.11.2026, Durchsicht seiner ganzen PS5): Daten je App in /system_data ---
    # Web-Zwischenspeicher (Sony) und ps4mount-Daten je Kennung: bei der Kachel (Vollwerkzeug VOLL71034), sonst Rest; NPXS nie
    for d in ("/system_data/httpcache/nobackup/VOLL71034", "/system_data/httpcache/nobackup/PPSA79999", "/system_data/httpcache/nobackup/NPXS40002"):
        os.makedirs(W + d, exist_ok=True)
    datei("/system_data/ps4mount/stage/VOLL71034/mount.lnk", b"x")
    datei("/system_data/ps4mount/app/CUSA79998/app.json", b"{}")
    # NEU 1.5 (#587): PS4-Spiel auf der M.2 installiert, intern nur noch sein leerer App-Ordner (zwei Köpfe mit derselben Kennung);
    # sein Web-Zwischenspeicher und seine Zusatzinhalt-Infos (kein Zusatzinhalt installiert) gehören in den Block des installierten Spiels
    datei("/mnt/ext1/user/app/CUSA45870/app.pkg", b"p" * 100); datei("/mnt/ext1/user/app/CUSA45870/eboot.bin")
    os.makedirs(W + "/user/app/CUSA45870", exist_ok=True)
    for o in ("/user/appmeta/CUSA45870/param.sfo", "/system_data/priv/appmeta/CUSA45870/param.sfo"):
        datei(o, sfo([("CATEGORY", "gd"), ("TITLE", "Blutmond"), ("TITLE_ID", "CUSA45870")]))
    datei("/system_data/httpcache/nobackup/CUSA45870/cache.dat", b"c" * 10)
    datei("/user/appmeta/addcont/CUSA45870/BLUTMONDDLC00001/param.sfo", b"x")
    # NEU 1.3 (PS5-Test 21.11.2026 15:59: CUSA00003.src blieb liegen): ps4mount führt je Spiel auch addcont/<Kennung> und Dateien in /data/ps4mount
    datei("/system_data/ps4mount/addcont/CUSA79998/BONUS00000000001/ac.json", b"{}")
    datei("/user/data/ps4mount/CUSA79998.src", b"/mnt/usb0/ps4/CUSA79998\n")
    datei("/user/data/ps4mount/EP0001-CUSA79998_00-BONUS00000000001.acpg", b"x")
    # Codex-Prüfung 525: Einstellungen von ps4mount (bleiben beim Ordner) und eine Datei je Spiel für eine Jailbreak-Kachel (YouTube), sonst nichts von ihr
    datei("/user/data/ps4mount/config.txt", b"scan=1\n")
    datei("/user/data/ps4mount/PPSA01650.src", b"/mnt/usb0/x\n")
    # NEU 1.3 (letzter Durchgang, da_Chris86 21.11.2026 21:28): Programm ohne Kachel auf dem Stick und ein gleichnamiger Daten-Ordner ohne
    # Beleg im Programm; dazu ein allgemeiner Name (tmpdata -> nie per Name) und eine Datei mit der Kennung einer Kachel im Namen
    datei("/mnt/usb0/ZetaKit_v1.2.elf", ELF + b"z" * 600)
    datei("/user/data/zetakit/config.json", b"{}")
    datei("/mnt/usb0/data_v1.0.elf", ELF + b"d" * 600)
    datei("/user/data/data/x.cfg", b"1")
    # Codex-Prüfung 527: WK Store eingerichtet (wkal), dazu seine Einrichtungs-Datei und ein FREMDES Programm in einem Ordner, der nur
    # ähnlich heißt (wk_store_notes/NetworkTool.elf) - nur die echte WK-Store-Datei gehört zum Jailbreak
    datei("/user/data/wkal/reboot.elf", ELF + b"r" * 600)
    datei("/user/data/pldmgr/payloads/local/wk_store/WK_Store_V1.2.4.elf", ELF + b"w" * 600)
    datei("/user/data/pldmgr/payloads/local/wk_store_notes/NetworkTool.elf", ELF + b"n" * 600)
    # Codex-Prüfung 527 (1): Programm ohne Kachel nennt /data/ledger zweimal, darin eine Kopie von Sonys App-Datenbank
    datei("/mnt/usb0/ArchivWerk.elf", ELF + b"/data/ledger/a\0/data/ledger/b\0" + b"a" * 600)
    datei("/user/data/ledger/app.db", b"SQLite format 3\0" + b"\0" * 200)
    # Codex-Prüfung 528 (1): Ordner mit Kopie von Sonys App-Datenbank UND einer PKG-Datei - die PKG wird herausgelöst, der Rest bleibt Sicherung
    datei("/user/data/ledger2/app.db", b"SQLite format 3\0" + b"\0" * 200)
    datei("/user/data/ledger2/notiz.txt", "Kasse\n")
    # NEU 1.3 (22.11.2026): leere Datei im Kachel-Ordner = Rest unter Sonstiges; eine Datei mit Inhalt dort bleibt unangetastet
    datei("/user/app/ZZLR00007", b"")
    datei("/user/app/ZZLR00008", b"inhalt")
    pkg("/user/data/ledger2/Kassenbuch - CUSA40091 - v1.00 - EU.pkg", "Kassenbuch", "CUSA40091", "gd", rest=40)
    # Codex-Prüfung 528 (2): dieselbe WK-Store-Einrichtungsdatei zusätzlich auf dem USB-Stick (gleichnamiges Original)
    datei("/mnt/usb0/WK_Store_V1.2.4.elf", ELF + b"w" * 600)
    # NEU 1.0.10 (da_Chris86 14.11.2026 19:36): PKG eines nicht installierten Spiels und ps4mount-Daten mit derselben Kennung
    pkg("/mnt/ext1/PKG/Sternfall - CUSA40071 - v1.00 - EU.pkg", "Sternfall", "CUSA40071", "gd", rest=70)
    datei("/system_data/ps4mount/app/CUSA40071/app.json", b"{}")
    datei("/mnt/usb0/ps4/CUSA79998/app.pkg", b"Spiel")   # Codex-Prüfung 159 (5): das Ziel liegt im Testbaum und ist auflösbar
    os.symlink(W + "/mnt/usb0/ps4/CUSA79998/app.pkg", W + "/system_data/ps4mount/app/CUSA79998/app.pkg")
    # Sicherungen eines Tools neben Sonys App-Datenbank (TabShifter): zur Kachel "TabShifter"; ein Tool ohne Kachel: Rest;
    # Sonys eigene Dateien und ein namenloses app.db.bak nie
    kachel("TBSH71050", "TabShifter", "http://127.0.0.1:9099/")
    for n in ("app.db.tabshifter.bak", "appinfo.db.tabshifter.bak", "app.db.fremdtool.bak", "app.db.bak", "app.db", "app.bckdb", "addcont_backup.db"):
        datei("/system_data/priv/mms/" + n, b"S")
    # Selbst hochgeladene Programme beim Payload Manager (payloads/local, "web_upload") gehören dem Programm, nicht dem Verwalter:
    # TabShifter zur Kachel TabShifter, ein Programm ohne Kachel für sich; Downloads aus einer Quelle (payloads/repo) bleiben beim Verwalter
    datei("/user/data/pldmgr/payloads/local/tabshifter/TabShifter.elf", ELF + b"T" * 300)
    datei("/user/data/pldmgr/payloads/local/tabshifter/meta.json", b'{"kind":"local","origin":"web_upload"}')
    datei("/user/data/pldmgr/payloads/local/einzelwerk/einzelwerk.elf", ELF + b"E" * 300)
    datei("/user/data/pldmgr/payloads/repo/klogsrv@e8cce5d1/klogsrv.elf", ELF + b"K" * 300)
    # NEU 2.0 (da_Chris86 26.12.2026 22:29, .43): hochgeladen UND heruntergeladen, sonst nirgends - EINE Kachel (Block der hochgeladenen Datei)
    datei("/user/data/pldmgr/payloads/local/zweiwerk/Zweiwerk_2.5B.bin", ELF + b"Z" * 300)
    datei("/user/data/pldmgr/payloads/local/zweiwerk/meta.json", b'{"kind":"local","origin":"web_upload"}')
    datei("/user/data/pldmgr/payloads/repo/zweiwerk@e8cce5d1/Zweiwerk_2.5B.bin", ELF + b"z" * 300)
    datei("/user/data/pldmgr/payloads/repo/zweiwerk@e8cce5d1/meta.json", b'{"kind":"repo"}')
    # dazu dieselbe Programmdatei auf dem USB-Laufwerk: beide Kopien im Block der USB-Datei (Regel 1.0.10/1.3 unveraendert)
    datei(f"{U}/Dreiwerk_1.0.elf", ELF + b"D" * 300)
    datei("/user/data/pldmgr/payloads/local/dreiwerk/dreiwerk-ps5_v1.0.elf", ELF + b"e" * 300)
    datei("/user/data/pldmgr/payloads/repo/ps5-dreiwerk@e8cce5d1/dreiwerk.elf", ELF + b"r" * 300)
    # NEU 1.0.10 (da_Chris86 13.11.2026): ein Download aus einer Quelle steht beim selben Programm, wenn PS5 Cleanup es schon anzeigt -
    # neben seiner Programmdatei auf dem USB-Laufwerk, unter seiner Kachel, bei seinem Daten-Ordner ("ps5-" vorne zählt nicht);
    # sonst (klogsrv) beim Verwalter; mit einer Kopie von PS5 Cleanup darin bleibt er, wie er ist; ein verknüpfter Ordner nie
    datei(f"{U}/Schattenwerk_1.7-beta11.elf", ELF + b"S" * 300)
    datei("/user/data/pldmgr/payloads/repo/schattenwerk@e8cce5d1/Schattenwerk_1.7beta11.elf", ELF + b"s" * 300)
    datei("/user/data/pldmgr/payloads/repo/schattenwerk@e8cce5d1/meta.json", b'{"kind":"repo"}')
    kachel("KWRK71052", "Kachelwerk", "http://127.0.0.1:9101/")
    datei("/user/data/pldmgr/payloads/repo/kachelwerk@e8cce5d1/kachelwerk.elf", ELF + b"k" * 300)
    datei("/user/data/datenwerk/einstellungen.ini", b"x=1")
    datei("/user/data/pldmgr/payloads/repo/ps5-datenwerk@e8cce5d1/datenwerk.elf", ELF + b"d" * 300)
    datei("/user/data/schutzwerk/einstellungen.ini", b"x=1")
    datei("/user/data/pldmgr/payloads/repo/schutzwerk@e8cce5d1/ps5c.elf", b"\x7fELF" + b"\0" * 2000 + b"PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" + b"\0" * 1100000)
    datei(f"{U}/linkwerk_v2.elf", ELF + b"L" * 300)
    datei("/extern/linkwerk-ziel/linkwerk.elf", ELF + b"l" * 300)
    os.symlink(W + "/extern/linkwerk-ziel", W + "/user/data/pldmgr/payloads/repo/linkwerk@e8cce5d1")
    # Codex-Prüfung 174 (P2): eine PKG-Datei im Download-Ordner bzw. im Upload-Ordner bleibt eine eigene Zeile mit Warnung - der Ordner bleibt, wie er ist
    datei(f"{U}/pkgwerk_v1.elf", ELF + b"P" * 300)
    datei("/user/data/pldmgr/payloads/repo/pkgwerk@e8cce5d1/pkgwerk.elf", ELF + b"p" * 300)
    pkg("/user/data/pldmgr/payloads/repo/pkgwerk@e8cce5d1/Pkgwerk - CUSA40061 - v1.00.pkg", "Pkgwerk", "CUSA40061", "gd", rest=21)
    datei("/user/data/pldmgr/payloads/local/upkg/upkg.elf", ELF + b"u" * 300)
    pkg("/user/data/pldmgr/payloads/local/upkg/Upkg - CUSA40062 - v1.00.pkg", "Upkg", "CUSA40062", "gd", rest=22)
    # derselbe Aufbau bei einem anderen Verwalter ohne Kopie von PS5 Cleanup (der Ordner war bis hier EIN Eintrag)
    datei("/user/data/zweitlader/payloads/local/tabshifter/TabShifter.elf", ELF + b"Z" * 300)
    datei("/user/data/zweitlader/einstellungen.txt", b"e")
    # Codex-Prüfung 159: (1) Verwalter, in dem NUR das Hochgeladene liegt; (2) payloads als Verknüpfung - nie dahinter aufteilen;
    # (3) im Upload-Ordner auch eine Kopie von PS5 Cleanup (der Ordner ist schon aufgeteilt); (4) Sicherungen in gemischter Schreibweise
    datei("/user/data/nurlader/payloads/local/tabshifter/TabShifter.elf", ELF + b"N" * 300)
    datei("/user/data/linklader/einstellungen.txt", b"e")
    datei("/extern/linklader-payloads/local/tabshifter/TabShifter.elf", ELF + b"L" * 300)
    os.symlink(W + "/extern/linklader-payloads", W + "/user/data/linklader/payloads")
    datei("/user/data/pldmgr/payloads/local/mitkopie/ps5c.elf", b"\x7fELF" + b"\0" * 2000 + b"PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" + b"\0" * 1100000)
    datei("/user/data/pldmgr/payloads/local/mitkopie/werk.elf", ELF + b"W" * 300)
    datei("/user/data/pldmgr/payloads/local/mitkopie/meta.json", b'{"kind":"local"}')
    # NEU 1.1 (da_Chris86 16.11.2026 17:22): Spuren in den Programmen - Kennung einer Kachel im Programm (kennwerk), Pfad eines Daten-Ordners
    # im Programm, dessen Programm die Kennung trägt (spurlader -> /data/spurdaten -> SPRW71060), zwei Kennungen: nicht raten (doppelwerk)
    kachel("SPRW71060", "Spur Manager", "http://127.0.0.1:9102/")
    kachel("KNWK71061", "Kennungs-App", "http://127.0.0.1:9103/")
    datei("/user/data/pldmgr/payloads/repo/kennwerk@e8cce5d1/kennwerk.elf", ELF + b"\0" * 100 + b"titleId KNWK71061\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/spurlader@e8cce5d1/spurlader.elf", ELF + b"\0" * 100 + b"NPXS40112\0write /data/spurdaten/bin/kern.elf\0" + b"\0" * 100)
    datei("/user/data/spurdaten/bin/kern.elf", ELF + b"\0" * 100 + b"SPRW71060\0Spur Manager\0XKNWK71061\0" + b"\0" * 100)
    datei("/user/data/spurdaten/einstellungen.ini", b"x=1")
    datei("/user/data/pldmgr/payloads/repo/doppelwerk@e8cce5d1/doppelwerk.elf", ELF + b"SPRW71060\0KNWK71061\0" + b"\0" * 100)
    # Codex-Prüfung 582-584: Wege, die aus /data/spurdaten hinausführen, nennen den Ordner nicht (auch mit Leerzeichen, auch über die
    # Stückgrenze von 1 MB); "./" und "bin/../bin" bleiben drin und zählen
    datei("/user/data/pldmgr/payloads/repo/umweglader@e8cce5d1/umweglader.elf", ELF + b"\0" * 100 + b"/data/spurdaten/../Fremd/report.log\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/leerweglader@e8cce5d1/leerweglader.elf", ELF + b"\0" * 100 + b"/data/spurdaten/a b/../../Fremd/report.log\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/grenzweglader@e8cce5d1/grenzweglader.elf", ELF + b"\0" * (1048576 - 16 - len(ELF)) + b"/data/spurdaten/../Fremd/report.log\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/punktlader@e8cce5d1/punktlader.elf", ELF + b"\0" * 100 + b"/data/spurdaten/./bin/../bin/kern.elf\0" + b"\0" * 100)
    # NEU 1.1 (da_Chris86 16.11.2026 17:36): ein Download zeigt das Bild seiner Programmdatei (ein 512 x 512-PNG darin)
    import struct as _st, zlib as _zl
    def _teil(t, d): return _st.pack(">I", len(d)) + t + d + _st.pack(">I", _zl.crc32(t + d) & 0xffffffff)
    _png = b"\x89PNG\r\n\x1a\n" + _teil(b"IHDR", _st.pack(">IIBBBBB", 512, 512, 8, 2, 0, 0, 0)) + _teil(b"IDAT", _zl.compress(b"\0" * 64)) + _teil(b"IEND", b"")
    datei("/user/data/pldmgr/payloads/repo/bildwerk@e8cce5d1/bildwerk.elf", ELF + b"\0" * 2000 + _png + b"\0" * 500)
    # Codex-Prüfung 343: Kennung genau am Ende eines 1-MB-Stücks mit "X" dahinter (1), zwei Kennungen plus Daten-Pfad (2), über 64 Kennungen (3),
    # gleicher Bild-Schlüssel zweier Programmdateien (6: nur die erste hat ein Bild)
    datei("/user/data/pldmgr/payloads/repo/grenzwerk@e8cce5d1/grenzwerk.elf", ELF + b"\0" * (1048567 - len(ELF)) + b"KNWK71061X" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/mehrpfad@e8cce5d1/mehrpfad.elf", ELF + b"SPRW71060\0KNWK71061\0/data/spurdaten/bin/kern.elf\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/vielwerk@e8cce5d1/vielwerk.elf", ELF + b"KNWK71061\0" + b"".join(b"ZZZZ%05d\0" % i for i in range(63)) + b"SPRW71060\0" + b"\0" * 100)
    datei("/user/data/pldmgr/payloads/repo/sj6t87a50v@e8cce5d1/y5k7mt.elf", ELF + b"\0" * 2000 + _png + b"\0" * 500)
    datei("/user/data/pldmgr/payloads/repo/wz6ps3axkb@e8cce5d1/a1krqt.elf", ELF + b"\0" * 3000)
    kachel("MISC71051", "Mischwerk", "http://127.0.0.1:9100/")
    # da_Chris86 12.11.2026 06:48 (Liste auf der PS5): Zwischenspeicher von YouTube (Jailbreak-Einstieg Y2JB) bei YouTube;
    # Sperrdatei eines Payloads ohne Kachel (garlic-savemgr.instance.lock) bei seiner ELF-Datei
    kachel("PPSA01650", "YouTube")
    os.makedirs(W + "/system_data/httpcache/nobackup/PPSA01650", exist_ok=True)
    datei("/mnt/usb0/garlic-savemgr_v1.15-beta1.elf", ELF + b"G" * 300)
    datei("/user/data/garlic-savemgr.instance.lock", b"")
    # da_Chris86 12.11.2026 06:44-06:59: Spiele aus Playden stehen im Block von Playden; Spieldateien und Spielstände laut Playdens Liste
    # (runtime-state/installs.json) bei ihrer Kachel; Unsinn in der Liste wird nicht beachtet
    kachel("FAKE77031", "Playden"); kachel("FAKE78001", "3DMark"); kachel("FAKE78002", "Fallout: New Vegas")
    datei("/user/data/homebrew/FAKE78001/lapy.elf", ELF + b"A" * 100); datei("/user/data/homebrew/FAKE78002/lapy.elf", ELF + b"B" * 100)
    datei("/user/data/playden/runtime-state/trash/FAKE78012-3f2a9c1e-77aa-4b1c-9d00-1234567890ab/eboot.bin", b"e" * 300)   # NEU 1.8: abgebrochene Deinstallation
    datei("/user/data/playden/runtime-state/trash/notiz.txt", b"n")
    datei("/user/data/playden/logs/runtime.log", b"log"); datei("/user/data/playden/kits/playden-kit/wine.bin", b"wine")
    datei("/user/data/playden-games/223850/3DMark.exe", b"MZ" + b"x" * 500); datei("/user/data/playden-games/999/rest.exe", b"MZ")
    datei("/user/data/playden/games/steam-223850/save.dat", b"s" * 50); datei("/user/data/playden/games/steam-22380/save.dat", b"t" * 50)
    datei("/mnt/ext1/playden/games/22380/FalloutNV.exe", b"MZ" + b"y" * 500)
    datei("/user/data/playden/runtime-state/installs.json", (
        # NEU 12.11.2026 15:12: Einträge wie Playden sie schreibt (install_id, state, journal, Reservierungen) - für das Austragen
        '{"schema_version":1,"next_runtime_number":3000000,"reservations":[{"install_id":"steam-223850","title_id":"FAKE78001"},'
        '{"install_id":"steam-22380","title_id":"FAKE78002"},{"install_id":"steam-1010","title_id":"FAKE78010"},{"install_id":"steam-1012","title_id":"FAKE78012"},{"install_id":"steam-1013","title_id":"FAKE78013"},{"install_id":"gog-1454587428","title_id":"FAKE78014"},{"install_id":"neu-77","title_id":"FAKE78015"},{"install_id":"local-545e3a07-f56f-4bfb-b64a-b4ebf8994d21","title_id":"FAKE78016"},{"install_id":"local-9186ac93-dc58-4d8b-86fb-239563627a32","title_id":"FAKE78017"},{"install_id":"local-3c3c3c3c-0001-4222-8333-444455556666","title_id":"FAKE78018"}],"installs":['
        '{"install_id":"steam-223850","title_id":"FAKE78001","app_id":223850,"install_path":"/data/playden-games/223850","data_root":"/data/playden/games/steam-223850","state":"ready","last_failure":null,"journal":null,"size":12345678901234567890},'
        '{"install_id":"steam-22380","title_id":"FAKE78002","app_id":22380,"install_path":"/mnt/ext1/playden/games/22380","data_root":"/data/playden/games/steam-22380","state":"ready","last_failure":null,"journal":null},'
        '{"title_id":"FAKE78003","app_id":1,"install_path":"/data/homebrew","data_root":"/data/pldmgr"},'
        '{"title_id":"FAKE78004","app_id":2,"install_path":"/data/playden-games/../pldmgr","data_root":"/data/playden/games/.."},'
        '{"title_id":"PPSA01650","app_id":3,"install_path":"/data/playden-games/999","data_root":"/data/playden/logs"},'
        # Codex-Prüfung 160: (1) zwei Spiele mit demselben Ordner, (3) Spielstände mit einer Kopie von PS5 Cleanup darin, (4) Spiel ohne Kachel
        '{"title_id":"FAKE78006","app_id":6,"install_path":"/data/playden-games/777","data_root":"/data/playden/games/steam-6"},'
        '{"title_id":"FAKE78007","app_id":7,"install_path":"/data/playden-games/777","data_root":"/data/playden/games/steam-7"},'
        '{"title_id":"FAKE78008","app_id":8,"install_path":"/data/playden-games/888","data_root":"/data/playden/games/steam-888"},'
        '{"title_id":"FAKE78009","app_id":9,"install_path":"/data/playden-games/555","data_root":"/data/playden/games/steam-555"},'
        # NEU 1.0.10 (da_Chris86 12.11.2026 20:06, PS5-Test 19:49): Kachel und Spieldateien schon weg, nur noch in Playdens Listen (FAKE78010);
        # dasselbe, aber Playden arbeitet gerade daran (FAKE78011) - wird nicht angeboten
        '{"install_id":"steam-1010","title_id":"FAKE78010","app_id":1010,"install_path":"/data/playden-games/1010","data_root":"/data/playden/games/steam-1010","state":"ready","last_failure":null,"journal":null},'
        '{"install_id":"steam-1011","title_id":"FAKE78011","app_id":1011,"install_path":"/data/playden-games/1011","data_root":"/data/playden/games/steam-1011","state":"installing","last_failure":null,"journal":{"op":"install"}},'
        # Codex-Prüfung 169: (2) Sony führt die Kachel noch (FAKE78012) - Playdens Eintrag bleibt; (1) Spielstände eines solchen Spiels, dessen
        # Vorprüfung scheitert (FAKE78013, zwei Zeilen in der Spieleliste) - Eintrag und Spielstände bleiben
        '{"install_id":"steam-1012","title_id":"FAKE78012","app_id":1012,"install_path":"/data/playden-games/1012","data_root":"/data/playden/games/steam-1012","state":"ready","last_failure":null,"journal":null},'
        '{"install_id":"steam-1013","title_id":"FAKE78013","app_id":1013,"install_path":"/data/playden-games/1013","data_root":"/data/playden/games/steam-1013","state":"ready","last_failure":null,"journal":null},'
        # NEU 2.1 (F-131, #3366): ein Spiel von GOG (wird wie ein Steam-Spiel ausgetragen) und eines aus einem Laden, den es noch nicht gibt (wird nicht angeboten)
        '{"install_id":"gog-1454587428","title_id":"FAKE78014","app_id":4200000001,"store":"gog","game":"1454587428","install_path":"/data/playden-games/gog-1454587428","data_root":"/data/playden/games/gog-1454587428","state":"ready","last_failure":null,"journal":null},'
        '{"install_id":"neu-77","title_id":"FAKE78015","app_id":4200000002,"store":"neu","game":"77","install_path":"/data/playden-games/neu-77","data_root":"/data/playden/games/neu-77","state":"ready","last_failure":null,"journal":null},'
        # NEU 2.1 (F-131, PS5 .24 am 2.1.2027): importierte Spiele, wie Playden 0.14 sie einträgt - nach Playden verschoben (Kachel und Ordner schon weg) und aus dem Importordner gespielt
        '{"schema_version":1,"install_id":"local-545e3a07-f56f-4bfb-b64a-b4ebf8994d21","title_id":"FAKE78016","app_id":4026531840,"store":"local","game":"545e3a07-f56f-4bfb-b64a-b4ebf8994d21","data_root":"/data/playden/games/local-545e3a07-f56f-4bfb-b64a-b4ebf8994d21","install_path":"/data/playden-games/local-545e3a07-f56f-4bfb-b64a-b4ebf8994d21","volume_id":"internal","state":"ready","last_failure":null,"journal":null},'
        '{"schema_version":1,"install_id":"local-9186ac93-dc58-4d8b-86fb-239563627a32","title_id":"FAKE78017","app_id":4026531841,"store":"local","game":"9186ac93-dc58-4d8b-86fb-239563627a32","data_root":"/data/playden/games/local-9186ac93-dc58-4d8b-86fb-239563627a32","install_path":"/data/playden-import/Zweites Testspiel","volume_id":"internal","state":"ready","last_failure":null,"journal":null},'
        '{"schema_version":1,"install_id":"local-3c3c3c3c-0001-4222-8333-444455556666","title_id":"FAKE78018","app_id":4026531842,"store":"local","game":"3c3c3c3c-0001-4222-8333-444455556666","data_root":"/data/playden/games/local-3c3c3c3c-0001-4222-8333-444455556666","install_path":"/data/playden-import/Drittes","volume_id":"internal","state":"ready","last_failure":null,"journal":null}]}').encode())
    datei("/user/data/playden/runtime-state/imports.json", ('{"version":1,"games":[{"id":"545e3a07-f56f-4bfb-b64a-b4ebf8994d21","title":"Erstes Spiel","volume":"internal","folder":"playden-import/Erstes Spiel","program":"a.exe","state":"copied","added_at":1798892504},'
        '{"id":"9186ac93-dc58-4d8b-86fb-239563627a32","title":"Zweites \\"Ä\\"","volume":"internal","folder":"playden-import/Zweites Testspiel","program":"bin/b.exe","state":"in_place","added_at":1798892658},'
        '{"id":"3c3c3c3c-0001-4222-8333-444455556666","title":"Drittes","volume":"internal","folder":"playden-import/Drittes","program":"d.exe","state":"in_place","added_at":1798892700}],'
        '"removed":[{"id":"11111111-2222-4333-8444-555555555555","volume":"internal","folder":"playden-import/Erstes Spiel","program":"alt.exe"},{"id":"66666666-7777-4888-9999-aaaaaaaaaaaa","volume":"usb1","folder":"playden/import/X","program":"x.exe"}]}').encode())
    kachel("FAKE78018", "Drittes"); datei("/user/data/playden-import/Drittes/d.exe", b"MZ" + b"d" * 200)   # Prüfung 817 P2-2
    kachel("FAKE78017", "Zweites Testspiel"); datei("/user/data/playden-import/Zweites Testspiel/bin/b.exe", b"MZ" + b"z" * 300); datei("/user/data/playden-import/Noch nicht importiert/c.exe", b"MZ")
    kachel("FAKE78006", "Zwilling Eins"); kachel("FAKE78007", "Zwilling Zwei"); kachel("FAKE78008", "Mitkopie")
    # Playdens Spieleliste (.playden-games) und aufgehobene Spielstände eines deinstallierten Spiels (NEU 12.11.2026 15:25)
    datei("/user/data/playden-games/.playden-games", b"223850\tinternal\t10224767053\n22380\text1\t9999\n1010\tinternal\t5000\n1011\tinternal\t0\n1012\tinternal\t5000\n1013\tinternal\t5000\n1013\tinternal\t5000\ngog-14545874280\tinternal\t7\ngog-1454587428\tinternal\t5000\nneu-77\tinternal\t5000\nlocal-545e3a07-f56f-4bfb-b64a-b4ebf8994d21\tinternal\t5000\n")
    datei("/user/data/playden/games/steam-1013/drive_c/save.sav", b"3" * 20)
    # NEU 1.0.10 (20:06, TabShifter TBSH00001): Kachel ohne jede Datei (nur Sonys Eintrag, im Test über appinfo_lesen) - VERW71060 wird
    # angeboten; VERW71061 hat einen Einhängeordner eines Tools (bleibt), VERW71062 ist normal installiert
    os.makedirs(W + "/system_ex/app/VERW71061", exist_ok=True)
    kachel("VERW71062", "Normal installiert")
    datei("/user/appmeta/push_resource/VERW71064/icon0.png", b"i" * 40)   # E-2712-24: Sonys Kachel, deren Programm nie geladen wurde (wie Share Factory)
    kachel("KOPI00002", "Kopie mit Ordner", "http://127.0.0.1:9091/")   # aktive, direkt eingetragene Homebrew-Kachel (Sony lehnt im Test ab)
    # NEU 1.3 (21.11.2026, PS5-Test DRIVECLUB): PS4-Spiel, dessen Dateien an Sony vorbei gelöscht wurden - leere Ordner, der Name steht nur
    # noch in Sonys Titel-Liste (im Test über appinfo_lesen, test_zuordnung.c test_appinfo)
    os.makedirs(W + "/user/app/CUSA77001", exist_ok=True); datei("/user/patch/CUSA77001/patch.json", b"{}")
    # NEU 1.0.10 (da_Chris86 23:43): das Programm der Kachel ohne Dateien "Kopie" (KOPI00001), selbst hochgeladen beim Payload Manager - steht unter ihr
    datei("/user/data/pldmgr/payloads/local/kopie/Kopie.elf", ELF + b"K" * 300)
    datei("/user/data/pldmgr/payloads/local/kopie/meta.json", b'{"kind":"local","origin":"web_upload"}')
    datei("/user/data/playden/games/steam-400.kept/playden-kept.json", b'{"app_id":400,"install_id":"steam-400","name":"Portal","kept_at":1,"bytes":5}')
    datei("/user/data/playden/games/steam-400.kept/drive_c/save.sav", b"p" * 20)
    datei("/user/data/playden/games/steam-223850.saves/1.sav", b"b" * 20)
    datei("/user/data/playden-games/777/geteilt.exe", b"MZ"); datei("/user/data/playden/games/steam-6/s", b"6"); datei("/user/data/playden/games/steam-7/s", b"7")
    datei("/user/data/playden-games/888/spiel.exe", b"MZ"); datei("/user/data/playden/games/steam-888/save.dat", b"8" * 50)
    datei("/user/data/playden/games/steam-888/ps5c.elf", b"\x7fELF" + b"\0" * 2000 + b"PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" + b"\0" * 1100000)
    datei("/user/data/playden-games/555/ohne.exe", b"MZ"); datei("/user/data/playden/games/steam-555/s", b"5")
    datei("/system_data/priv/mms/app.db.MischWerk.bak", b"S"); datei("/system_data/priv/mms/appinfo.db.mischwerk.bak", b"S")
    # NEU 1.3 (Wächter 18.11.2026): Kraken Mount - Spiel aus PKG-Datei und aus Ordner, Zwischenspeicher je Spiel, einer ohne Spiel
    KC = "/user/data/krakenmount/caches"
    kachel("PPSA12001", "Krakentest")
    pkg("/user/data/homebrew/Krakentest_PPSA12001.pkg", "Krakentest", "PPSA12001", "gd", rest=500)
    datei(f"{KC}/PPSA12001/.done", '{"kind":"pkg","source":"/data/homebrew/Krakentest_PPSA12001.pkg","pkg_id":"x"}')
    datei(f"{KC}/PPSA12001/eboot.bin", ELF + b"e" * 300); datei(f"{KC}/PPSA12001/fakelib/libSceAmpr.sprx", b"a" * 20)
    kachel("PPSA12002", "Ordnerspiel")
    datei("/user/data/homebrew/Ordnerspiel/eboot.bin", ELF + b"o" * 400)
    datei("/user/data/homebrew/Ordnerspiel/sce_sys/param.json", '{"titleId":"PPSA12002"}')
    datei(f"{KC}/PPSA12002/.done", '{"kind":"folder","source":"/data/homebrew/Ordnerspiel/"}')
    datei(f"{KC}/PPSA12002/fakelib/libc.sprx", b"f" * 30)
    datei(f"{KC}/PPSA12003/.done", '{"kind":"pkg","source":"/mnt/usb0/homebrew/Weg_PPSA12003.pkg"}'); datei(f"{KC}/PPSA12003/eboot.bin", ELF + b"w" * 25)
    datei(f"{KC}/PPSA12004/.done", '{"kind":"pkg","source":"/data/homebrew/../x.pkg"}')   # ungewöhnliche Schreibweise: nie zugeordnet
    for n in ("PPSA12007", "PPSA12008"):   # NEU 2.1 (F-127, .44 2.1.2027): ganz normal installierte Spiele - Kraken Mount legt auch zu ihnen eine Notiz an
        kachel(n, "Installiert " + n[-1]); datei(f"{KC}/{n}/.done", '{"backport":null,"fakelib":null,"folder_id":"x","kind":"installed","size":9,"source":"/user/app/%s","v":3}' % n); datei(f"{KC}/{n}/.ampr", b"n" * 9)
    datei(f"{KC}/PPSA12009/.done", '{"kind":"installed","source":"/user/app/PPSA12009","v":3}')   # das Spiel dazu ist schon weg
    kachel("KRKN00001", "Kraken Mount", deeplink="http://127.0.0.1:8085/")
    datei("/user/data/krakenmount/config.toml", "log = true\n"); datei("/user/data/krakenmount/kraken-mount.elf", ELF + b"k" * 100)
    # NEU 1.3 (Rückmeldung #70): TITAN CORE - derselbe Kraken-Aufbau unter /data/titan-core/caches (Stempel wie src/cache.rs: v, kind, source, size)
    TC = "/user/data/titan-core/caches"
    kachel("PPSA12005", "Titantest")
    pkg("/user/data/homebrew/Titantest_PPSA12005.pkg", "Titantest", "PPSA12005", "gd", rest=400)
    datei(f"{TC}/PPSA12005/.done", '{"v":1,"kind":"pkg","source":"/data/homebrew/Titantest_PPSA12005.pkg","size":1234,"game_fakelib":"auto"}')
    datei(f"{TC}/PPSA12005/kraken.image", "kraken/x")
    datei("/user/data/titan-core/settings.json", "{}")
    # ein Ordner "caches" ohne Kraken-Stempel gehört nicht zu diesem Aufbau - nichts ändern
    kachel("PPSA12006", "Fremdcache")
    datei("/user/data/fremdtool/caches/PPSA12006/daten.bin", b"d" * 30)
    # NEU 1.3 (Wächter 18.11.2026): PS5Upload v12.6.5 - Spielstand-Sicherungen auch auf M.2 und USB
    datei("/mnt/ext1/ps5upload/save-backups/PPSA00001/20261118/sdimg_save", b"s" * 70)
    datei("/mnt/usb0/ps5upload/save-backups/PPSA00003/20261118/sdimg_save", b"s" * 50)
    # NEU 1.3 (PS5-Test 19.11.2026): Daten einer App im Ordner ihres Baukastens unter ihrer Kennung (Jobee'sLair: /data/ps5-react/PPSA99471)
    kachel("PPSA99471", "Jobee'sLair")
    datei("/user/data/ps5-react/PPSA99471/logs/jobeeslair.log", "log"); datei("/user/data/ps5-react/PPSA99471/cache/images/a.png", b"p" * 80)
    kachel("PPSA99058", "Overdrive"); datei("/user/data/ps5-react/PPSA99058/logs/overdrive.log", "log")
    datei("/user/data/ps5-react/gemeinsam.json", "{}")
    kachel("PPSA77777", "Einzelapp"); datei("/user/data/rahmenwerk/PPSA77777/stand.dat", b"r" * 40)
    # NEU 1.3 (PS5-Test da_Chris86 21.11.2026 11:17, grober Fehler): GENAU zwei Kennungs-Unterordner und sonst nichts (wie /data/ps5-react mit
    # Jobee'sLair und BlackBox) - nach dem ersten blieb nur der zweite übrig und stand unter dem Namen des Baukastens statt bei seiner Kachel
    kachel("PPSA77781", "Erste Kiste"); kachel("PPSA77782", "Zweite Kiste")
    datei("/user/data/zweibau/PPSA77781/app.log", "a" * 30); datei("/user/data/zweibau/PPSA77782/app.log", "b" * 50); datei("/user/data/zweibau/PPSA77782/cache/x.bin", b"c" * 70)
    datei("/user/data/fremdbau/PPSA86420/x.dat", "x")   # Kennung ohne Kachel: bleibt, wie es ist
    # NEU 1.3 (PS5-Test 19.11.2026): App über ShadowMount als exFAT-Abbild - ihre eboot.bin (im Abbild) nennt ihren Datenordner
    # NEU 1.3: Apps als exFAT-Abbild (ShadowMount) - ihre eboot.bin im Abbild nennt den Datenordner
    abbild_app("PPSA71050", "Abbildladen", "stueck", b"\x4F\x15\x3D\x1D" + b"\0" * 9000 + b"/data/geruest-x/%s/logs\0" + b"\0" * 9000)
    datei("/user/data/geruest-x/gemeinsam.cfg", "a=1")   # nur über das Programm im Abbild zuzuordnen
    abbild_app("PPSA71051", "Kettenladen", "sprung", b"\x7fELF" + b"\0" * 9000 + b"/data/geruest-y/a\0" + b"\0" * 9000)
    datei("/user/data/geruest-y/b.cfg", "b=1")   # Programm über die FAT verstreut: der Kette folgen
elif art == "besitzer":
    # NEU 1.8 (da_Chris86 12.12.2026 21:26, PS5 Center und PS5 Backup Center): Besitzer über die Programme - nachgebaut, keine echten Apps.
    # Zwei Apps (beide melden sich als Spiel) bringen dieselbe Programmdatei mit; sie nennt /data/gemein-dienst als ihren Ordner, eine Kopie
    # liegt im Payload Manager. Eine dritte App bringt ein Werkzeug mit, dessen Kopie im Payload Manager liegt. Gegenproben: eine eigene
    # Datei im Payload Manager ohne gleiche Datei in einer App, und ein Ordner, den zusätzlich ein fremdes Programm (Stick) als seinen nennt.
    def hb(tid, titel, kat, dateien):
        kachel(tid, titel, kategorie=kat)
        datei(f"/user/data/homebrew/{tid}/sce_sys/param.json",
              '{"titleId":"%s","applicationCategoryType":%d,"contentVersion":"01.000.000","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, kat, titel))
        for n, inhalt in dateien.items(): datei(f"/user/data/homebrew/{tid}/{n}", inhalt)
    MOTOR = ELF + b"/data/gx-gemein-dienst/a\0/data/gx-gemein-dienst/b\0" + b"m" * 70000
    WERKZEUG = ELF + b"w" * 70000
    hb("PPSA99961", "Zentrale Eins", 0, {"eboot.bin": ELF + b"z1" * 300, "motor.elf": MOTOR})
    hb("PPSA99962", "Gemein Dienst", 0, {"eboot.bin": ELF + b"z2" * 300, "motor.elf": MOTOR})
    hb("PPSA99963", "Einzelwerk Pro", 65536, {"eboot.bin": ELF + b"z3" * 300, "werkzeug.elf": WERKZEUG,
                                             "extra.elf": ELF + b"/data/streitfall/c\0/data/streitfall/d\0" + b"r" * 600})
    datei("/user/data/gx-gemein-dienst/settings.json", b"{}")
    datei("/user/data/pldmgr/payloads/local/gx-gemein-dienst/motor.elf", MOTOR)
    datei("/user/data/pldmgr/payloads/local/gx-gemein-dienst/meta.json", b'{"filename":"motor.elf"}')
    datei("/user/data/pldmgr/payloads/local/ewtool/werkzeug.elf", WERKZEUG)
    datei("/user/data/pldmgr/payloads/local/ewtool/meta.json", b'{"filename":"werkzeug.elf"}')
    datei("/user/data/pldmgr/payloads/local/fremd/fremd.elf", ELF + b"f" * 5000)
    datei("/mnt/usb0/Fremdling.elf", ELF + b"/data/streitfall/a\0/data/streitfall/b\0" + b"q" * 600)
    datei("/user/data/streitfall/x.cfg", b"1")
elif art == "selbst":
    # NEU 1.9 (Zuordnungs-Test 16.12.2026 auf der Testkonsole, nachgebaut - keine echten Programme): Ordner von Tools, deren Programmdatei
    # nicht auf der Konsole liegt. Sie nennen ihr Programm in ihren eigenen Dateien (erste Zeile wie bei LPZ Framegen, VI-Patch, ps5-fg).
    def hb(tid, titel, dateien):
        kachel(tid, titel)
        datei(f"/user/data/homebrew/{tid}/sce_sys/param.json",
              '{"titleId":"%s","applicationCategoryType":65536,"contentVersion":"01.000.000","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, titel))
        for n, inhalt in dateien.items(): datei(f"/user/data/homebrew/{tid}/{n}", inhalt)
    # Startwerk kennt den Ordner von Patchwerk (liest dessen Einstellungen) - ohne Patchwerks Programm kam er bisher zu Startwerk
    hb("PPSA99981", "Startwerk", {"eboot.bin": ELF + b"/data/startwerk/a\0/data/startwerk/b\0/data/patchwerk/einst.txt\0" + b"s" * 600})
    datei("/user/data/startwerk/x.cfg", b"1")
    datei("/user/data/patchwerk/payload.log", b"Patchwerk Payload v1.9.5 fw 13600007\nno config: wrote defaults\n")
    datei("/user/data/patchwerk/einst.txt", b"# Patchwerk Payload 1.9.5: 1 = on, 0 = off\n60 FPS=1\n")
    # ein Tool ohne Kachel: nur der Name aus seinen Dateien
    datei("/user/data/zxfr/LZ_LOG.txt", b"===== ZXFR Framegen 2.0.0 | fw 13.60 | ID - =====\n[launcher] resident\n")
    datei("/user/data/zxfr/version.txt", b"2.0.0\n")
    # zwei Ordner desselben Tools: der zweite nennt den Namen des ersten
    datei("/user/data/qq-fg/settings.txt", b"## Frame generation settings - every switch, one a line.\n")
    datei("/user/data/qq-framegen-logs/qq-fg-loader.txt", b"qq-fg: one payload (40->120) - catch the launch\n")
    # Kachel mit längerem Namen - der Ordner heißt wie sie, Wort für Wort
    hb("PPSA99982", "QX Cooling & System Center - Pro", {"eboot.bin": ELF + b"q" * 600})
    datei("/user/data/QX-Cooling-Center/app.log", b"started\n")
    # Gegenproben: Allerweltswort, Binärdatei, ein Wort (zu wenig für den Wörter-Vergleich)
    datei("/user/data/wirr-ordner/notiz.txt", b"Version 2.1 of something\nError: nothing\n")
    datei("/user/data/binaer-ordner/daten.log", b"\x00\x01\x02Binaer 1.0\x00\x00\x00\x00" * 20)
    hb("PPSA99983", "Minecraftig Dungeons", {"eboot.bin": ELF + b"m" * 600})
    # Prüfung 683 (P2-3): kurzer Name - die Kachel "Mgbx Emulator" nennt /data/mgbx, darin "mGBX 0.10.2": bleibt fest bei der Kachel
    hb("PPSA99984", "Mgbx Emulator", {"eboot.bin": ELF + b"/data/mgbx/a\0/data/mgbx/b\0" + b"x" * 600})
    datei("/user/data/mgbx/log.txt", b"mGBX 0.10.2 started\n")
    # Prüfung 683 (P3-5): Allerweltszeilen sind keine Namen - zwei fremde Ordner mit derselben ersten Zeile bleiben getrennt
    datei("/user/data/netzding/server.log", b"Listening on 0.0.0.0:9090\nConnected to 192.168.1.5\n")
    datei("/user/data/netzzeug/server.log", b"Listening on 0.0.0.0:9090\nConnected to 192.168.1.5\n")
    datei("/user/data/schalter/conf.txt", b"log_level: info\nauto_start: 1\n")
    datei("/user/data/schalter2/conf.txt", b"log_level: info\nauto_start: 1\n")
    # Prüfung 684 (C): der erste Ordner nennt den zweiten, der zweite nennt sich selbst - er behält seinen Namen
    datei("/user/data/aa-werk/x.txt", b"bb-werk: helper started\n")
    datei("/user/data/bb-werk/log.txt", b"BB Werkzeug 1.0 started\n")
    # Prüfung 684 (D): das Programm von zz-fg liegt da (nennt den Ordner zweimal), das von zz-framegen-logs nicht
    datei("/user/data/pldmgr/payloads/local/zzfg/zz-fg.elf", ELF + b"/data/zz-fg/a\0/data/zz-fg/b\0" + b"z" * 600)
    datei("/user/data/zz-fg/settings.txt", b"## settings - one switch a line\n")
    datei("/user/data/zz-framegen-logs/loader.txt", b"zz-fg: one payload - catch the launch\n")
    datei("/user/data/dungeons/a.cfg", b"1")   # ein Wort aus der Mitte des Kachelnamens
elif art == "budget":
    # NEU 1.8 (Blindtest 12.12.2026): Lauf 13 wird mit BELEG_DATEI_MAX=200000 übersetzt - die Programmdatei von "Riesenwerk" (300 KB) liest die
    # Zuordnung über die Programme nicht, das Rezept schon (sie nennt nur ihren eigenen Ordner). "Hydrowerk" nennt seinen Daten-Ordner einmal,
    # einen anderen dreimal (das Rezept wählt den anderen). Gegenprobe: "Nennwerk" ist genauso groß und nennt den Daten-Ordner von "Tauwerk".
    def hb(tid, titel, dateien):
        kachel(tid, titel)
        datei(f"/user/data/homebrew/{tid}/sce_sys/param.json",
              '{"titleId":"%s","applicationCategoryType":65536,"contentVersion":"01.000.000","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' % (tid, titel))
        for n, inhalt in dateien.items(): datei(f"/user/data/homebrew/{tid}/{n}", inhalt)
    hb("PPSA99971", "Hydrowerk", {"eboot.bin": ELF + b"/data/zk-ablage/a\0/data/hw-cache/a\0/data/hw-cache/b\0/data/hw-cache/c\0" + b"h" * 600})
    hb("PPSA99972", "Riesenwerk", {"eboot.bin": ELF + b"/data/riesen-eigen/a\0/data/riesen-eigen/b\0" + b"g" * 300000})
    hb("PPSA99973", "Tauwerk", {"eboot.bin": ELF + b"/data/qx-ablage/a\0/data/tw-cache/a\0/data/tw-cache/b\0/data/tw-cache/c\0" + b"t" * 600})
    hb("PPSA99974", "Nennwerk", {"eboot.bin": ELF + b"/data/qx-ablage/x\0/data/nenn-eigen/a\0/data/nenn-eigen/b\0" + b"n" * 300000})
    # Prüfung 668 (P2): eine große Datei nennt den Ordner in anderer Schreibweise zuerst (/data/Rx-Ablage), dann wie er heißt - das Rezept
    # merkt sich nur die erste; trotzdem gilt sie als "nennt ihn": kein fester Platz bei Rxwerk (Gleichstand)
    hb("PPSA99975", "Rxwerk", {"eboot.bin": ELF + b"/data/rx-ablage/a\0/data/rx-cache/a\0/data/rx-cache/b\0/data/rx-cache/c\0" + b"x" * 600})
    hb("PPSA99976", "Grosswerk", {"eboot.bin": ELF + b"/data/Rx-Ablage/a\0/data/rx-ablage/b\0/data/gross-eigen/a\0/data/gross-eigen/b\0/data/gross-eigen/c\0" + b"G" * 300000})
    datei("/user/data/rx-ablage/x.cfg", b"1")
    datei("/user/data/zk-ablage/x.cfg", b"1")
    datei("/user/data/qx-ablage/x.cfg", b"1")
elif art == "abbild_bruch":
    # NEU 1.3 (Lauf 7): ein Abbild, dessen FAT-Kette abbricht - nicht ganz lesbar, also offen: nichts wird über Programme zugeordnet
    abbild_app("PPSA71050", "Abbildladen", "stueck", b"\x4F\x15\x3D\x1D" + b"\0" * 9000 + b"/data/geruest-x/%s/logs\0" + b"\0" * 9000)
    datei("/user/data/geruest-x/gemeinsam.cfg", "a=1")
    abbild_app("PPSA71052", "Bruchladen", "bruch", b"\x7fELF" + b"\0" * 9000 + b"/data/geruest-z/a\0" + b"\0" * 9000)
    datei("/user/data/geruest-z/c.cfg", "c=1")
elif art == "abbild_verz":
    # NEU 1.3 (Lauf 8, Codex-Prüfung 372): das Hauptverzeichnis eines Abbilds ist nicht ganz lesbar (FAT zeigt ins Leere) - zählt als offen,
    # nicht als "kein Programm": nichts wird über Programme zugeordnet (sonst gewönne die andere App den Ordner)
    abbild_app("PPSA71050", "Abbildladen", "stueck", b"\x4F\x15\x3D\x1D" + b"\0" * 9000 + b"/data/geruest-x/%s/logs\0" + b"\0" * 9000)
    datei("/user/data/geruest-x/gemeinsam.cfg", "a=1")
    abbild_app("PPSA71053", "Verzeichnisladen", "verz_bruch", b"\x7fELF" + b"\0" * 9000 + b"/data/geruest-x/a\0" + b"\0" * 9000)
elif art == "programm_name":
    # NEU 1.4 (Lauf 10, PS5-Test da_Chris86 29.11.2026): Bild und Block über den Namen des Programms
    import struct as _st, zlib as _zl
    def _teil(t, d): return _st.pack(">I", len(d)) + t + d + _st.pack(">I", _zl.crc32(t + d) & 0xffffffff)
    _png = b"\x89PNG\r\n\x1a\n" + _teil(b"IHDR", _st.pack(">IIBBBBB", 512, 512, 8, 2, 0, 0, 0)) + _teil(b"IDAT", _zl.compress(b"\0" * 64)) + _teil(b"IEND", b"")
    # ps4mount nicht mehr da, nur sein leeres Gerüst in /system_data - daneben ps4mount.elf (mit Bild) auf dem USB-Laufwerk
    for o in ("app", "patch", "stage"): os.makedirs(W + "/system_data/ps4mount/" + o, exist_ok=True)
    datei("/mnt/usb0/ps4mount.elf", ELF + b"\0" * 2000 + _png + b"\0" * 500)
    # Programm ohne Kachel mit Daten-Ordner, dazu seine PKG-Datei (nicht installiert) unter einem Namen mit Leerzeichen
    datei("/user/data/Sternbibliothek/config.ini", b"a=1")
    datei("/mnt/usb0/Sternbibliothek_1.4.8.elf", ELF + b"\0" * 2000 + _png + b"\0" * 400)
    pkg("/mnt/usb0/PKG/Stern Bibliothek.pkg", "Stern Bibliothek", "PPSA71101", "gd")
    pkg("/mnt/usb0/PKG/Stern Bibliothek Update.pkg", "Stern Bibliothek", "PPSA71101", "gp")
    # einzelne Programmdatei ohne Daten-Ordner und ihre PKG-Datei
    datei("/mnt/usb0/Einzelwerk_2.0.elf", ELF + b"\0" * 2000 + _png + b"\0" * 300)
    pkg("/mnt/usb0/PKG/Einzelwerk.pkg", "Einzelwerk", "PPSA71102", "gd")
    # NEU 1.4 (18:16): Daten-Ordner aus der festen Liste ohne Kachel (AMPRStudio = LZGC50001) - die Programmdatei trägt die Kennung in sich
    datei("/user/data/AMPRStudio/launcher-install.log", b"Initialize result=0x00000000")
    datei("/mnt/usb0/LZ4-Game-Compressor.elf", ELF + b"\0" * 100 + b"LZGC50001\0/data/AMPRStudio/update\0" + b"\0" * 1900 + _png + b"\0" * 250)
    # Codex-Prüfung 586 (P2): ein Download mit dem Namen des nur über die Spur zugeordneten Ordners - hängt selbst nur an der Spur
    datei("/user/data/pldmgr/payloads/repo/amprstudio@e8cce5d1/amprstudio.elf", ELF + b"\0" * 300)
    # Codex-Prüfung 580 (P2) Gegenprobe: ein Programm zählt zwei Apps der festen Liste auf (und nennt deren Ordner) - gilt für keine
    datei("/user/data/GameCompressor/a.cfg", b"a=1")
    # Codex-Prüfung 581 (P2) Gegenprobe: ein Programm trägt nur PSGC50001, nennt aber einen ANDEREN Ordner (Game_Compressor) - gilt nicht
    datei("/mnt/usb0/Kompressorwerk.elf", ELF + b"\0" * 100 + b"PSGC50001\0/data/Game_Compressor/cache/x\0" + b"\0" * 2000)
    datei("/mnt/usb0/Diagnose.elf", ELF + b"\0" * 100 + b"PSGC50001\0PKGM00001\0/data/GameCompressor/x\0/data/pkgmgr/y\0" + b"\0" * 2000)
    # Gegenprobe: Ordner aus der festen Liste (pkgmgr = PKGM00001), aber kein Programm trägt die Kennung - bleibt für sich
    datei("/user/data/pkgmgr/einstellungen.ini", b"a=1"); datei("/mnt/usb0/Paketwerk.elf", ELF + b"\0" * 2000 + _png + b"\0" * 150)
    # Sperrdatei eines Programms ohne Kachel (wie garlic-savemgr.instance.lock) - zeigt das Bild des Programms
    datei("/mnt/usb0/Schlosswerk_1.0.elf", ELF + b"\0" * 2000 + _png + b"\0" * 120); datei("/user/data/Schlosswerk.instance.lock", b"")
    # Gegenprobe: kein Programm dieses Namens (bleibt "· nicht installiert")
    pkg("/mnt/usb0/PKG/Mondbibliothek.pkg", "Mondbibliothek", "PPSA71103", "gd")
    # NEU 1.5 (da_Chris86 03.12.2026, CheatRunner): Installationsdatei im eigenen Daten-Ordner eines bekannten Programms (unter Apps)
    datei("/user/data/cheatrunner/cheats/a.txt", b"c"); datei("/user/data/cheatrunner/settings.json", b"{}")
    pkg("/user/data/cheatrunner/cheatrunner-tile.pkg", "CheatRunner", "PPSA71104", "gd")
    # Gegenprobe: PKG in einem unbekannten Ordner unter /user/data (Sonstiges) - bleibt "· nicht installiert"
    datei("/user/data/Wunderkiste/x.txt", b"x"); pkg("/user/data/Wunderkiste/wunder.pkg", "Wunderkiste", "PPSA71105", "gd")
elif art == "ps4mount_rest":
    # NEU 1.4 (Lauf 11, PS5-Test da_Chris86 29.11.2026 18:16: "PS4 Mount hat unter Apps auch wieder 2 Einträge"): ps4mount ist installiert
    # (Kachel PMNT00001), dazu seine Daten einer nicht mehr installierten App (stage/LZGC50001) - gehören in seinen Block
    kachel("PMNT00001", "PS4Mount", "http://127.0.0.1:9050/")
    datei("/user/data/ps4mount/config.txt", b"scan=1\n")
    datei("/system_data/ps4mount/stage/LZGC50001/sce_sys/param.json", b"{}")
    datei("/mnt/usb0/ps4mount.elf", ELF + b"\0" * 3000)
elif art == "elnino_store":
    # NEU 2.0 (Arbeitsplan Punkt 9 b/c, Prüfungen 741/742): ElNino-Kachel (Kennung wie der WebKit Autoloader) + Browserspeicher;
    # Store-Bilder: installiertes Spiel (appmeta + conceptmeta), Schwester-Kennung als Rest mit derselben conceptId, nicht installiertes Spiel
    kachel("WKAL00001", "ElNino Autoloader v0.2", "http://127.0.0.1:7577/")
    datei("/user/home/u1/webkit/shell/local/x", b"x")
    datei("/user/data/kstuff_p3.log", b"[kstuff] start\n")   # NEU 2.0 (Punkt 9 c): Protokoll von KStuff-NG
    def spiel_mit_konzept(tid, titel, cid, installiert):
        j = f'{{"titleId":"{tid}","applicationCategoryType":0,"conceptId":"{cid}","localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
        datei(f"/user/appmeta/{tid}/param.json", j)
        if installiert: datei(f"/system_data/priv/appmeta/{tid}/param.json", j); datei(f"/user/app/{tid}/eboot.bin", b"e" * 100)
    spiel_mit_konzept("PPSA70100", "Store Spiel", "70100", True)
    spiel_mit_konzept("PPSA70102", "Schwester Rest", "70103", False)
    spiel_mit_konzept("PPSA70103", "Schwester Spiel", "70103", True)
    spiel_mit_konzept("PPSA70104", "Nur Rest", "70104", False)
    for n in ("appmeta/PPSA70100", "conceptmeta/70100", "conceptmeta/70103", "conceptmeta/70104", "appmeta/PPSA70104"):
        datei(f"/user/catalog_downloader/{n}/bild.png", b"b" * 50)
    # NEU 2.0 (Abgleich 1.9 E5): Spiel auf der M.2 (intern keine Kopie) mit Store-Bildern auf der internen SSD
    j = '{"titleId":"PPSA70105","applicationCategoryType":0,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"Fernes Spiel"}}}'
    datei("/user/appmeta/PPSA70105/param.json", j); datei("/system_data/priv/appmeta/PPSA70105/param.json", j)
    datei("/mnt/ext1/user/app/PPSA70105/eboot.bin", b"e" * 100)
    datei("/user/catalog_downloader/appmeta/PPSA70105/bild.png", b"b" * 50)
    # NEU 2.0 (Abgleich 1.9 K2): Kachelbilder (push_resource) eines Spiels, das nicht mehr da ist - und von Systemprogramm / PS5 Cleanup (nie anbieten)
    # VERW71060: Sony führt den Titel noch (app.db, test_zuordnung.c test_appinfo) - angeboten, aber nicht als "Spiel nicht mehr da" (F-031, E-2712-24)
    for n in ("PPSA70199", "NPXS40028", "PSCL00002", "VERW71060"): datei(f"/user/appmeta/push_resource/{n}/icon0.png", b"i" * 40)
    # NEU 2.0 (Abgleich 1.9 E1-E4, K1; Nachbau v1_erkennung 27.12.2026): Bilder & Videos ohne Titel, Aufnahmen aus PS5 Cleanup, Reste ohne Aufnahme
    kachel("PSCL00001", "PS5 Cleanup", kategorie=0)
    G = "/user/av_contents/photo/NPXS40087"
    for o, n in (("NPXS40140", "20261201_100000_00000002"), ("NPXS40141", "20261202_100000_00000009"), ("PSCL00002", "20261202_100000_00000009"),
                 ("PPSA70100", "20261203_100000_00000001")):
        for e in ("png", "meta", "dat"): datei(f"{G}/{o}/001/{n}.{e}", b"m" * 100)
    datei(f"{G}/NPXS40140/001/y.tmp", b"t")   # fremde Datei: Sammeleintrag "Aufnahmen von Systemmenü (NPXS40140)"
    datei("/user/av_contents/thumbnails/photo/NPXS40087/CUSA22222/001/20261201_100000_00000003.jpg.jpg", b"j" * 30)   # Vorschaubilder ohne Aufnahme
    datei("/user/av_contents/thumbnails/photo/NPXS40087/PPSA70100/009/20261203_090000_00000009.jpg.jpg", b"j" * 30)   # Rest ohne Aufnahme
    for n in ("PPSA77777", "PPSA77778"): os.makedirs(W + "/user/av_contents/content_tmp/" + n, exist_ok=True)   # leere Zwischenordner
    datei("/user/av_contents/content_tmp/PPSA70100/x.tmp", b"u")   # unfertige Aufnahme eines installierten Spiels
elif art == "store_kaputt":
    store_baum(False)   # NEU 1.0.9 (#145): journal.json nicht lesbar - nichts herauslösen (Lauf 4)
elif art == "store_json_kaputt":
    store_baum(False, kaputt=True)   # Codex-Prüfung 138: journal.json ist kein JSON - nichts herauslösen (Lauf 6)
elif art == "store_ohne_journal":
    store_baum(True, journal=False)   # Codex-Prüfung 137: keine angefangene Arbeit - auch PPSA99713 wird herausgelöst (Lauf 5)
else:
    # 2000 PKG-Dateien: 40 Spiele (10 davon installiert), je Spiel Installationsdatei, Updates, Zusatzinhalte - verteilt auf
    # USB-Laufwerk (Ordner PS4, PS5, DLC), M.2 (Ordner PKG) und intern (/data/pkg)
    for s in range(10): ps4_spiel(f"CUSA5{s:04d}", f"Spiel {s}")
    n = 0; orte = [("/mnt/usb0/PS4", 600), ("/mnt/usb0/DLC", 600), ("/mnt/ext1/PKG", 500), ("/user/data/pkg", 300)]
    os.makedirs(W + "/mnt/ext1/user/app", exist_ok=True)
    for ort, anz in orte:
        for i in range(anz):
            s = (n * 7) % 40; tid = f"CUSA5{s:04d}"
            k = "ac" if "DLC" in ort or i % 5 >= 2 else ("gp" if i % 5 == 1 else "gd")
            name = f"Spiel {s} - {tid} - {'DLC' if k == 'ac' else 'Update' if k == 'gp' else 'Basis'} {n}.pkg"
            pkg(f"{ort}/{name}", f"Spiel {s}", tid, k, f"01.{n % 100:02d}", rest=n % 97)
            n += 1
    print(n, "PKG-Dateien")
