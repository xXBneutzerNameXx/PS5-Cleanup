# PS5 Cleanup 1.0.10 - Testbaum "Rezept lesen" (da_Chris86 11.11.2026, universelle Erkennung): die Wege, auf denen Programme an die Konsole
# kommen, je mit einem UNBEKANNTEN Programm (in keiner Liste). Nur nachgebildete Dateien - nie eine PS5.  python3 -I rezept_baum.py <w>
import os, sys, random
W = sys.argv[1]
def datei(p, inhalt=b"x"):
    q = W + p; os.makedirs(os.path.dirname(q), exist_ok=True)
    open(q, "wb").write(inhalt if isinstance(inhalt, bytes) else inhalt.encode())
def kachel(tid, titel, deeplink=None):
    dl = f',"deeplinkUri":"{deeplink}"' if deeplink else ""
    j = f'{{"titleId":"{tid}","applicationCategoryType":65536{dl},"localizedParameters":{{"defaultLanguage":"en-US","en-US":{{"titleName":"{titel}"}}}}}}'
    datei(f"/user/appmeta/{tid}/param.json", j); datei(f"/system_data/priv/appmeta/{tid}/param.json", j)
def prog(kopf, *pfade):
    b = kopf + b"\0" * 300
    for p in pfade: b += p.encode() + b"\0" + b"\x90" * 29 + b"\0"
    return b + b"\0" * 300
ELF = b"\x7fELF\x02\x01\x01" + b"\0" * 57
FSELF = b"\x4f\x15\x3d\x1d" + b"\0" * 60
zufall = bytes(random.Random(7).getrandbits(8) for _ in range(8192))
# 1 PKG-App (Programm verschlüsselt): Ordner bleibt ein Rest - Grenze
kachel("PPSA77001", "Paketapp"); datei("/user/app/PPSA77001/app.pkg", zufall); datei("/user/data/pakdaten/x.json", "{}")
# 2 Ordner-App (mount.lnk), Programm lose: Ordner gehört zur Kachel
kachel("PPSA77002", "Ordnerapp"); datei("/user/app/PPSA77002/mount.lnk", "/data/homebrew/PPSA77002")
datei("/user/data/homebrew/PPSA77002/eboot.bin", prog(FSELF, "/data/ordner-daten", "/data/ordner-daten/config.json", "/data/homebrew"))
datei("/user/data/homebrew/PPSA77002/sce_sys/param.json", "{}"); datei("/user/data/ordner-daten/config.json", "{}")
# 3 ELF-Payload im Payload Manager
datei("/user/data/pldmgr/payloads/repo/meinwz@ab12/meinwerkzeug_v1.0.elf", prog(ELF, "/data/meinwz", "/data/meinwz/log.txt", "/data/meinwz/ini", "/data/fremdordner"))
datei("/user/data/meinwz/log.txt", "l"); datei("/user/data/fremdordner/a", "a")
# 4 ELF auf dem USB-Stick in einem Unterordner
datei("/mnt/usb0/payloads/stickwerkzeug_v1.2.elf", prog(ELF, "/data/stickwz", "/data/stickwz/log.txt", "/data/etaHEN/payloads"))
datei("/user/data/stickwz/log.txt", "l")
# 5 etaHEN-Plugin (Kopf etaHEN_PLUGIN + Klartext-ELF)
datei("/user/data/etaHEN/plugins/plugwerk.plugin", prog(b"etaHEN_PLUGIN" + b"PLUG00001" + b"\0" * 7 + ELF, "/data/plugdat", "/data/plugdat/a.cfg"))
datei("/user/data/plugdat/a.cfg", "c")
# 6 etaHEN-Plugin-App: homebrew.elf im Systemordner
kachel("ETAP00001", "Pluginapp"); datei("/system_ex/app/ETAP00001/eboot.bin", zufall)
datei("/system_ex/app/ETAP00001/homebrew.elf", prog(ELF, "/data/plugindaten", "/data/plugindaten/a.cfg")); datei("/user/data/plugindaten/a.cfg", "c")
# 7 Web-Kachel, Programm nicht auf der Konsole: Rest - Grenze
kachel("WEBZ00009", "Webwerkzeug", "http://127.0.0.1:9999/"); datei("/user/app/WEBZ00009/sce_sys/param.json", "{}"); datei("/user/data/webwz/x.json", "{}")
# 8 (NEU 1.9, Rückmeldungen #2308/#2514): Ordner-App, deren Ordner "<Kennung>-<Version>.zip-app" heißt - Daten-Ordner gehört zur Kachel
kachel("PPSA77008", "Zipapp"); datei("/user/app/PPSA77008/mount.lnk", "/data/homebrew/PPSA77008-v1.2.zip-app")
datei("/user/data/homebrew/PPSA77008-v1.2.zip-app/eboot.bin", prog(FSELF, "/data/zipdaten", "/data/zipdaten/config.json"))
datei("/user/data/homebrew/PPSA77008-v1.2.zip-app/sce_sys/param.json", "{}"); datei("/user/data/zipdaten/config.json", "{}")
# Gegenproben: Gleichstand (keiner), Sammelordner (nie), verschlüsselte "ELF" (nichts), Reste
datei("/user/data/payloads/gleich.elf", prog(ELF, "/data/gleich-a", "/data/gleich-a/x", "/data/gleich-b", "/data/gleich-b/y"))
datei("/user/data/gleich-a/x", "x"); datei("/user/data/gleich-b/y", "y")
datei("/user/data/payloads/sammler.elf", prog(ELF, "/data/homebrew", "/data/homebrew/a", "/data/homebrew/b", "/data/games/x"))
datei("/user/data/payloads/geheim.elf", zufall); datei("/user/data/geheimdaten/x", "x")
datei("/user/data/altrest/x.dat", "r")
# Codex-Prüfung 155: zwei Programme wählen denselben Ordner (keins), ein Ordner nur einmal genannt (zu wenig)
datei("/user/data/payloads/streit_a.elf", prog(ELF, "/data/streit", "/data/streit/a.cfg"))
datei("/user/data/payloads/streit_b.elf", prog(ELF, "/data/streit", "/data/streit/b.cfg")); datei("/user/data/streit/a.cfg", "a")
datei("/user/data/payloads/einmal.elf", prog(ELF, "/data/einmal")); datei("/user/data/einmal/x", "x")
# NEU 2.0 (Wächter 26.12.2026): NextPort Store (PPSA13099) - eigener Ordner /data/nextport, Downloads im GEMEINSAMEN /data/pkg; das Programm
# nennt beide (src/np_types.h NP_DATA_DIR, NP_PKG_DIR). /data/pkg darf nie bei NextPort stehen (wäre mit ihrem Block gelöscht worden)
kachel("PPSA13099", "NextPort Store"); datei("/user/app/PPSA13099/mount.lnk", "/data/homebrew/PPSA13099")
datei("/user/data/homebrew/PPSA13099/eboot.bin", prog(FSELF, "/data/nextport", "/data/nextport/config.json", "/data/nextport/catalog_cache.json",
      "/data/pkg", "/data/pkg/x.pkg", "/data/pkg/y.pkg", "/data/homebrew/PPSA13099/assets/np_bgft_helper.elf"))
datei("/user/data/homebrew/PPSA13099/sce_sys/param.json", "{}")
datei("/user/data/homebrew/PPSA13099/assets/np_bgft_helper.elf", prog(ELF, "/data/nextport", "/data/nextport/bgft_helper.log"))
datei("/user/data/nextport/config.json", "{}"); datei("/user/data/nextport/bgft_helper.log", "l")
datei("/user/data/pkg/PPSA99000.pkg.part0", b"\0" * 64); datei("/user/data/pkg/notiz.txt", "n")
# NEU 2.0 (Wächter 30.12.2026): Prospero Horizon mit Kachel (Ordner heißt nur "horizon"), PartyLink und BuzzCast ohne Kachel. Gegenprobe: ein
# Ordner, der nur so ähnlich heißt
kachel("PPSA99364", "Prospero Horizon"); datei("/user/app/PPSA99364/mount.lnk", "/data/homebrew/PPSA99364")
datei("/user/data/horizon/title.log", "l"); datei("/user/data/horizon/saves/Welt1/level.dat", "w"); datei("/user/data/horizon/accounts/a.json", "{}")
datei("/user/data/partylink/config.json", "{}"); datei("/user/data/buzzcast-installer/eboot.bin", "o"); datei("/user/data/horizonx/a.txt", "x")
# NEU 2.1 (Wächter 01.01.2027): Exiled Kingdoms Recompiled mit Kachel (Ordner ek-java, lose Protokolle in /data), Majora's Mask 3D Recompiled und
# FruityStation ohne Kachel, der alte Switch Store (PPSA99420) mit seinem Ordner, der neue heißt ActionSTORE Switch. Gegenproben: ähnliche Namen
kachel("PPSA99879", "Exiled Kingdoms Recompiled"); datei("/user/app/PPSA99879/mount.lnk", "/data/homebrew/PPSA99879")
datei("/user/data/ek-java/exiledkingdoms.exe", "e"); datei("/user/data/ek-java/user/spiel1.sav", "s"); datei("/user/data/JEK004-20270101.log", "l")
datei("/user/data/triaevum/mm3d/reports/a.txt", "r"); datei("/user/data/fruitystation/prefix/a.flp", "p")
kachel("PPSA99420", "Switch Store"); datei("/user/app/PPSA99420/mount.lnk", "/data/homebrew/PPSA99420")
datei("/user/data/switchstore/service.log", "l"); datei("/user/data/switchstore.conf", "c"); datei("/user/data/ps3store.conf", "c"); datei("/user/data/actionstore/app.conf", "c")
datei("/user/data/ek-javax/a.txt", "x"); datei("/user/data/JEK005-a.log", "x")
# NEU 2.0 (Wächter 26.12.2026, PS5Upload 14.0.6 helper_copies_api.rs): "Update for the next restart" legt die alte Helfer-Datei als
# <Name>.prev daneben (ELF-Inhalt). Gegenproben: .prev ohne Programmdatei daneben, .prev ohne Programmkopf
UPL = prog(ELF, "/data/ps5upload", "/data/ps5upload/config.ini", "/data/ps5upload/a")
datei("/mnt/usb0/ps5upload.elf", UPL + b"neu"); datei("/mnt/usb0/ps5upload.elf.prev", UPL + b"alt")
datei("/user/data/pldmgr/payloads/local/ps5upload/ps5upload.elf", UPL + b"neu"); datei("/user/data/pldmgr/payloads/local/ps5upload/ps5upload.elf.prev", UPL + b"alt")
datei("/mnt/usb1/alleinwerk.elf.prev", UPL + b"alt")
datei("/mnt/usb1/textwerk.elf", prog(ELF, "/data/textwerk")); datei("/mnt/usb1/textwerk.elf.prev", "kein Programm")
# Prüfung 750 Befund 12: .prev neben einer GESPERRTEN Programmdatei (Kopie von PS5 Cleanup auf dem USB-Laufwerk, test_rezept.c schützt sie) -
# sie kommt in deren Zeile und ist damit genauso gesperrt (nie für sich löschbar)
datei("/mnt/usb2/ps5cleanup.elf", UPL + b"neu"); datei("/mnt/usb2/ps5cleanup.elf.prev", UPL + b"alt")
# Prüfung 750 Befund 4: einzelne Programmdatei ohne Kachel mit .prev - steht weiter bei den einzelnen Programmdateien
# NEU 2.0 (28.12.2026): Programme auch auf M.2 und erweitertem USB-Speicher (test_rezept.c gleichzeitig)
for i in range(4):
    datei("/mnt/ext1/homebrew/m2werk%d.elf" % i, prog(ELF, "/data/m2werk%d-nichts" % i) + b"m" * (70000 * (i + 1)))
    datei("/mnt/ext0/homebrew/extwerk%d.elf" % i, prog(ELF, "/data/extwerk%d-nichts" % i) + b"e" * (50000 * (i + 1)))
EZ = prog(ELF, "/data/einzelwerk-nichts"); datei("/mnt/usb2/einzelwerk.elf", EZ + b"neu"); datei("/mnt/usb2/einzelwerk.elf.prev", EZ + b"alt")
# Prüfung 750 Befund 5: gemeinsame Ablagen /data/games und /data/music kommen nie über den Namen fest an eine Kachel, auch wenn deren Titel
# mit dem Wort beginnt ("Games Hub") oder genau so heißt ("Music")
kachel("PPSA77051", "Games Hub"); datei("/user/app/PPSA77051/mount.lnk", "/data/homebrew/PPSA77051")
datei("/user/data/homebrew/PPSA77051/eboot.bin", prog(FSELF, "/data/hubdaten")); datei("/user/data/homebrew/PPSA77051/sce_sys/param.json", "{}")
kachel("PPSA77052", "Music"); datei("/user/app/PPSA77052/mount.lnk", "/data/homebrew/PPSA77052")
datei("/user/data/homebrew/PPSA77052/eboot.bin", prog(FSELF, "/data/musikdaten")); datei("/user/data/homebrew/PPSA77052/sce_sys/param.json", "{}")
datei("/user/data/games/liste.txt", "l"); datei("/user/data/music/lied.txt", "m")
