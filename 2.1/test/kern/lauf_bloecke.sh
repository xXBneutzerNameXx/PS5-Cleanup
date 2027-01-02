#!/bin/bash
# Test "ein Block pro Kachel", Trophäen-Listen, Aufnahmen-Kopien, alte Sicherungen, gesperrte Einzeldateien (PS5-Test 02.11.2026) - läuft in WSL
export PLAYDEN_WEB=zu   # NEU 1.0.10 (12.11.2026): Playden gilt im Test als geschlossen (zugriff_datei.c d_playden_web)
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/blo; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/bloecke.log" 2>&1
set -o pipefail; RC=0   # Codex-Prüfung 40 (6): Rückgabewerte der Tests nicht verschlucken
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_bloecke.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_bloecke || { echo BAU FEHLGESCHLAGEN; exit 1; }
W=$T/w
rm -rf $T/ref; mkdir -p $T/ref; cp -r $RF/root9 $T/ref/root9; cp $RF/dl_baum.sh $T/ref/; (cd $T/ref; bash dl_baum.sh > /dev/null); rm -rf $W; cp -r $T/ref/download_v1 $W
# Kachel mit param.json: pj <ID> <Kategorie> <Titel> [deeplink]
pj() { mkdir -p $W/user/app/$1/sce_sys $W/user/appmeta/$1 $W/system_data/priv/appmeta/$1
  if [ -n "$4" ]; then dl=",\"deeplinkUri\":\"$4\""; else dl=""; fi
  printf '{"titleId":"%s","applicationCategoryType":%s%s,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' "$1" "$2" "$dl" "$3" > $W/user/appmeta/$1/param.json
  echo x > $W/user/app/$1/eboot.bin; }
# PS4-Spiel mit param.sfo
sfo() { mkdir -p $W/user/app/$1/sce_sys $W/user/appmeta/$1 $W/system_data/priv/appmeta/$1; echo x > $W/user/app/$1/eboot.bin; python3 - "$W/user/appmeta/$1/param.sfo" "$2" "$3" <<'PY'
import struct, sys
ziel, cat, title = sys.argv[1], sys.argv[2], sys.argv[3]
eintr = [("CATEGORY", cat), ("TITLE", title)]
keys = b""; offs = []
for k, _ in eintr: offs.append(len(keys)); keys += k.encode() + b"\0"
while len(keys) % 4: keys += b"\0"
daten = b""; doffs = []; laengen = []
for _, v in eintr:
    d = v.encode() + b"\0"; doffs.append(len(daten)); laengen.append(len(d)); d += b"\0" * ((-len(d)) % 4); daten += d
kt = 20 + 16 * len(eintr); dt = kt + len(keys)
kopf = b"\0PSF" + struct.pack("<IIII", 0x0101, kt, dt, len(eintr))
tab = b"".join(struct.pack("<HHIII", offs[i], 0x0204, laengen[i], laengen[i] + ((-laengen[i]) % 4), doffs[i]) for i in range(len(eintr)))
open(ziel, "wb").write(kopf + tab + keys + daten)
PY
}
D=$W/user/data
sfo CUSA31001 gd "Rennspiel"
printf 'xx\001NPWR31001_00\000yy\001NPWR31002_00\000zz' > $W/system_data/priv/appmeta/CUSA31001/npbind.dat
pj FAKE71001 0 "Playden"
pj PPSA71002 0 "BlackBox"
pj PPSA71003 0 "ProsperoStore"
pj PPSA71004 0 "ProsperoEden Switch UI"
pj SLIB71005 65536 "Spectrum Library"
pj ORBT71006 65536 "Orbit Store" "http://127.0.0.1:12801"   # 1.0.8 (07.11.2026): wie das echte Orbit Store (ORBT00001) eine App (65536)
printf 'xx\001NPWR31009_00\000' > $W/system_data/priv/appmeta/PPSA71002/npbind.dat
# Daten, Ordner, Dateien
for o in playden playden-games playden-import blackbox-v2 prosperostore prosperoeden SpectrumLibrary orbit-store play prospero tmp MeinOrdner; do mkdir -p $D/$o; echo inhalt > $D/$o/datei.txt; done
head -c 300000 /dev/urandom > $D/orbit-store/gross.dat   # NEU 1.0.8 (2.6): kleine Kachel, große Daten - der Block zählt
mkdir -p $D/homebrew/FAKE71001 $D/homebrew/PPSA71003; echo x > $D/homebrew/FAKE71001/eboot.bin; echo x > $D/homebrew/PPSA71003/eboot.bin
mkdir -p $W/mnt/ext1/playden/games/Spiel1; echo x > $W/mnt/ext1/playden/games/Spiel1/a.exe
U=$W/mnt/usb0; mkdir -p $U/playden; echo x > $U/playden/b.txt
mkdir -p $U/orbit-store; echo c > $U/orbit-store/cache.dat   # NEU 1.4: Daten einer App auf dem USB-Stick (geht mit dem Block mit)
mkdir -p $U/SpectrumLibrary/sicherung/tief; echo s > $U/SpectrumLibrary/einst.txt; echo e > $U/SpectrumLibrary/sicherung/backup.elf; echo i > $U/SpectrumLibrary/sicherung/tief/Spiel.exfat   # Codex-Prüfung 567: Sammlung darin
echo pkg > "$U/Rennspiel - CUSA31001 - v1.00 - EU.pkg"; echo pkg > "$U/Rennspiel - CUSA31001 - v1.04 - EU - Update.pkg"
echo pkg > "$U/Anderes Spiel - CUSA39999 - v1.00 - EU.pkg"
echo elf > $U/orbit_store_v1.2.elf
echo db > $U/ps5cleanup_db_2026-11-01_233441_FW12.00_CFI-7021_B01Y_appinfo.db; echo db > $U/ps5cleanup_db_2026-11-01_233441_FW12.00_CFI-7021_B01Y_app.db
# Trophäen: zwei Listen für CUSA31001 (Fortschritt nur für die erste), eine für PPSA71002
for n in NPWR31001_00 NPWR31002_00; do mkdir -p $W/user/trophy/conf/$n; echo t > $W/user/trophy/conf/$n/TROPHY.TRP; done
mkdir -p $W/user/home/1234abcd/trophy/data/NPWR31001_00; echo t > $W/user/home/1234abcd/trophy/data/NPWR31001_00/TROPUSR.DAT
mkdir -p $W/user/trophy2/nobackup/conf/NPWR31009_00; echo t > $W/user/trophy2/nobackup/conf/NPWR31009_00/TROPHY.UCP
# Aufnahmen samt zweiter Fassung (sdr)
mkdir -p $W/user/av_contents/photo/NPXS40087/CUSA31001/aaa $W/user/av_contents/sdr/photo/NPXS40087/CUSA31001/aaa
echo j > $W/user/av_contents/photo/NPXS40087/CUSA31001/aaa/bild.jpg; echo j > $W/user/av_contents/sdr/photo/NPXS40087/CUSA31001/aaa/bild.jpg
mkdir -p $W/user/av_contents/sdr/photo/NPXS40087/PPSA79999/bbb; echo j > $W/user/av_contents/sdr/photo/NPXS40087/PPSA79999/bbb/nur_sdr.jpg
# Codex-Prüfung 40: PKG mit Spielnummer in einem Ordner, der wie eine App heißt (Ordner wird aufgeklappt, weil ein Spiel-Abbild darin liegt)
mkdir -p "$W/mnt/ext1/OrbitStore"; echo pkg > "$W/mnt/ext1/OrbitStore/Rennspiel - CUSA31001 - v1.00 - EU.pkg"; echo img > "$W/mnt/ext1/OrbitStore/Fremd - PPSA31555.exfat"
# Codex-Prüfung 40: anderes Produkt, dessen Name mit dem einer App beginnt (mit Leerzeichen bzw. ohne Trenner)
mkdir -p "$D/Playden Dungeons" "$D/PlaydenDungeons"; echo x > "$D/Playden Dungeons/a.txt"; echo x > "$D/PlaydenDungeons/a.txt"
# Codex-Prüfung 40: zweites Konto hat nur Liste 2 gespielt - sein Fortschritt steht nicht unter dem des ersten Kontos
mkdir -p $W/user/home/5678efgh/trophy/data/NPWR31002_00; echo t > $W/user/home/5678efgh/trophy/data/NPWR31002_00/TROPUSR.DAT
# NEU 1.9 (Befund PS4-Trophäen 15.12.2026): Gesamtzähler des ersten Kontos, ein PS4-Spiel ohne Installation mit Fortschritt beider Konten
mkdir -p $W/user/home/1234abcd/trophy/data/sce_trop; echo t > $W/user/home/1234abcd/trophy/data/sce_trop/trophy.img; echo '{"format":1}' > $W/user/home/1234abcd/trophy/data/sce_trop/trpsummary.dat
mkdir -p $W/user/trophy/conf/NPWR31003_00; echo t > $W/user/trophy/conf/NPWR31003_00/TROPHY.TRP
for u in 1234abcd 5678efgh; do mkdir -p $W/user/home/$u/trophy/data/NPWR31003_00; echo t > $W/user/home/$u/trophy/data/NPWR31003_00/trophy.img; done
# 03.11.2026: Fortschritt eines Spiels mit nur einer Liste (BlackBox), Fortschritt ohne Liste bei zwei Konten
for u in 1234abcd; do mkdir -p $W/user/home/$u/trophy2/nobackup/data/NPWR31009_00; echo t > $W/user/home/$u/trophy2/nobackup/data/NPWR31009_00/TRPTITLE.DAT; done
for u in 1234abcd 5678efgh; do mkdir -p $W/user/home/$u/trophy2/nobackup/data/NPWR39998_00; echo t > $W/user/home/$u/trophy2/nobackup/data/NPWR39998_00/TRPTITLE.DAT; done
# Codex-Prüfung 62: dieselbe Liste an zwei Orten (trophy/conf und trophy2/nobackup/conf) - ein Eintrag mit zwei Pfaden, trotzdem Kopf
mkdir -p $W/user/trophy/conf/NPWR39997_00 $W/user/trophy2/nobackup/conf/NPWR39997_00 $W/user/home/1234abcd/trophy2/nobackup/data/NPWR39997_00
echo t > $W/user/trophy/conf/NPWR39997_00/TROPHY.TRP; echo t > $W/user/trophy2/nobackup/conf/NPWR39997_00/TROPHY.UCP; echo t > $W/user/home/1234abcd/trophy2/nobackup/data/NPWR39997_00/TRPTITLE.DAT
# Codex-Prüfung 41: Payload eines anderen Tools im App-Ordner, App-Ordner mit Spielnummer im Namen, Titel mit ™, zweite Fassung ohne Original
pj PLDM00001 65536 "Payload Manager" "http://127.0.0.1:12800"   # 1.0.8 (07.11.2026): wie der echte Payload Manager eine App (65536)
# NEU 1.0.8 (PS5-Test 07.11.2026, Spielekompressor PSGC50001): eine Tool-Kachel, die sich bei Sony als Spiel meldet (applicationCategoryType 0)
# steht wie im PS5-Menü unter Spiele - mit ihrem ganzen Block (Daten-Ordner /data/GameCompressor, Programmdatei auf dem USB-Laufwerk)
pj PSGC50001 0 "Spielekompressor" "http://127.0.0.1:5910/"; mkdir -p $D/GameCompressor; echo x > $D/GameCompressor/einstellungen.json; printf '\177ELF' > $U/game-compressor_v1.0.4.elf
echo p > $U/ps5cleanup_protokoll_2026-11-02_210000.txt; echo p > $U/ps5cleanup_protokoll_2026-11-01_120000.txt   # laufendes und altes Protokoll
echo elf > "$W/mnt/ext1/OrbitStore/pldmgr_v0.6.3.elf"
mkdir -p "$W/mnt/ext1/playden/cache-CUSA31001"; echo x > "$W/mnt/ext1/playden/cache-CUSA31001/c.dat"
pj PPSA71007 0 "Lumen™ Forge"; mkdir -p $D/lumen; echo x > $D/lumen/a.txt
mkdir -p $W/user/av_contents/photo/NPXS40087/PPSA71002/bbb $W/user/av_contents/sdr/photo/NPXS40087/PPSA71002/bbb $W/user/av_contents/sdr/photo/NPXS40087/PPSA71002/ccc
echo j > $W/user/av_contents/photo/NPXS40087/PPSA71002/bbb/b.jpg; echo j > $W/user/av_contents/sdr/photo/NPXS40087/PPSA71002/bbb/b.jpg; echo j > $W/user/av_contents/sdr/photo/NPXS40087/PPSA71002/ccc/c.jpg
# NEU 03.11.2026 (da_Chris86 16:15/16:22: jede Kachel bekommt alles, was sie selbst anlegt - allgemein, nicht nur für seine Programme):
# erfundene Apps, damit die Regeln für jede Konsole gelten
pjm() { mkdir -p $W/user/appmeta/$1 $W/system_data/priv/appmeta/$1; if [ -n "$4" ]; then dl=",\"deeplinkUri\":\"$4\""; else dl=""; fi
  printf '{"titleId":"%s","applicationCategoryType":%s%s,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' "$1" "$2" "$dl" "$3" > $W/user/appmeta/$1/param.json; }
pjm LUMI71008 65536 "Lumina Library" "http://127.0.0.1:7577/"      # Kachel ohne App-Ordner mit Verweis auf ein Programm
pjm REST71016 0 "Alter Rest"                                        # Kachel-Infos ohne App-Ordner, ohne Verweis: bleibt Rest
mkdir -p $D/LuminaLibrary; echo x > $D/LuminaLibrary/tile.version; echo elf > $U/LuminaLibrary_2.0.elf
pj SPMP71009 65536 "Spiegel Mount+" "http://127.0.0.1:10109"; echo elf > $U/SpiegelMountPlus_2.0-beta1.elf; mkdir -p $D/spiegelmount; echo x > $D/spiegelmount/config.ini
head -c 5000 /dev/urandom > $W/user/app/SPMP71009/medien.dat   # NEU 1.0.8 (2.6): diese Kachel allein ist größer als die von Orbit Store
pj KIST71010 65536 "Kiste Manager" "http://127.0.0.1:8890"; echo elf > $U/ps5-kiste-manager_v1.0.elf
pj ABLG71011 65536 "Ablage" "http://127.0.0.1:8891"; mkdir -p $D/ablage; echo x > $D/ablage/a.txt; echo log > $D/ablage_startup.log
pj STRN71012 65536 "Stern Laden" "http://127.0.0.1:8892"; pj PPSA71013 0 "Stern Laden"; mkdir -p $D/sternladen
elf() { python3 - "$1" "$2" <<'PY'
import sys
inhalt = b"\x7fELF\x02\x01\x01" + b"\0" * 57 + b"".join(x.encode() + b"\0" for x in sys.argv[2].split("|")) + b"\0" * 64
open(sys.argv[1], "wb").write(inhalt)
PY
}
elf $D/sternladen/stern.elf ".stern-drive|/data/sternladen/state.json"; echo m > $W/mnt/ext1/.stern-drive
pj PPSA71014 0 "Emu Neun"; pj PPSA71015 0 "Disc Neun"; mkdir -p $D/homebrew/PPSA71014 $D/homebrew/PPSA71015
elf $D/homebrew/PPSA71014/eboot.bin "/data/EMU9DATA/bios|/data/emu9.lock|/data/homebrew/PPSA71015|/data/ZWEIDATA/x|/data/garlic/backups"
cp $D/homebrew/PPSA71014/eboot.bin $D/homebrew/PPSA71015/eboot.bin
elf $D/homebrew/PPSA71014/helper.elf "/data/EMU9DATA/games|/data/emu9.lock"
mkdir -p $D/EMU9DATA $D/garlic $D/ZWEIDATA; head -c 300 /dev/urandom > $D/EMU9DATA/Mcd001.ps2; echo x > $D/garlic/a.txt; echo x > $D/ZWEIDATA/a.txt; echo x > $D/emu9.lock
# NEU 1.3 (PS5-Test 21.11.2026, PS5 Medic): ein Prüf-Tool mit Kachel nennt den Ordner eines anderen Tools, das ihn als eigenen hat (lose ELF)
pj PPSA71030 65536 "Pruef Doktor"; mkdir -p $D/pruefdoktor $D/kuehlzentrale/savexport; echo x > $D/pruefdoktor/a; echo x > $D/kuehlzentrale/app.log; echo s > $D/kuehlzentrale/savexport/spielstand.bin   # NEU 1.7: savexport (Cooling Center)
elf $W/user/app/PPSA71030/eboot.bin "/data/pruefdoktor/a|/data/pruefdoktor/b|/data/kuehlzentrale/app.log"
elf $U/Kuehl_Zentrale_v1.2.elf "/data/kuehlzentrale/app.log|/data/kuehlzentrale/profile|/data/kuehlzentrale/payloads"
head -c 400 /dev/zero >> $U/Kuehl_Zentrale_v1.2.elf   # das Rezept liest Programme erst ab 256 Byte (rez_datei)
# PS5-Test 21.11.2026 (Kraken Mount): eine zweite Kopie des Programms mit anderem Namen hat den Ordner auch als eigenen - er bleibt trotzdem fremd
mkdir -p $D/kuehlzentrale/payloads; elf $D/kuehlzentrale/payloads/kuehlhelfer.elf "/data/kuehlzentrale/app.log|/data/kuehlzentrale/profile|/data/kuehlzentrale/x"
head -c 400 /dev/zero >> $D/kuehlzentrale/payloads/kuehlhelfer.elf
# NEU 1.3 (PS5-Test 21.11.2026, Kraken Mount): eine leere DATEI mit Spielnummer im Spiele-Ordner ist kein Spiel
: > $W/user/app/KRKN71040
# PS5-Test 21.11.2026 11:49 (PS5 Cooling & System Center - Pro): das Prüf-Tool nennt den Ordner in ZWEI Programmdateien, die Kachel seines Besitzers
# (über ihre ELF auf dem Stick) nur in einer - er gehört trotzdem zu ihr
pj PPSA71032 65536 "Kuehl Station"; mkdir -p $D/kszentrale; echo x > $D/kszentrale/app.log
elf $U/Kuehl_Station_v1.0.elf "/data/kszentrale/app.log|/data/kszentrale/profile|/data/kszentrale/payloads"; head -c 400 /dev/zero >> $U/Kuehl_Station_v1.0.elf
elf $W/user/app/PPSA71030/helfer.elf "/data/kszentrale/app.log|/data/pruefdoktor/c"
python3 - "$W/user/app/PPSA71030/eboot.bin" <<'PY'
import sys
p = sys.argv[1]; b = open(p, "rb").read(); open(p, "wb").write(b + b"/data/kszentrale/profile\0" + b"\0" * 16)
PY
# PS5-Test 21.11.2026 11:48 (Kraken Mount): im Ordner liegt sein gleichnamiges Programm, dessen Wege das Rezept nicht lesen kann - fremd für das Prüf-Tool
mkdir -p $D/krakenkiste; echo x > $D/krakenkiste/config.toml
python3 - "$D/krakenkiste/kraken-kiste.elf" <<'PY'
import sys
open(sys.argv[1], "wb").write(b"\x7fELF\x02\x01\x01" + b"\0" * 57 + b"abc/data/krakenkiste/config.tomlxyz/data/krakenkiste/cachesq" + b"\0" * 400)
PY
elf $W/user/app/PPSA71030/kraken_lesen.elf "/data/krakenkiste/config.toml|/data/krakenkiste/kraken.log"
# Gegenstück: Kachel und lose ELF desselben Programms nennen denselben Ordner - er bleibt bei der Kachel
pj PPSA71031 65536 "Lager Haus"; mkdir -p $D/lagerhaus; echo x > $D/lagerhaus/x
elf $W/user/app/PPSA71031/eboot.bin "/data/lagerhaus/x|/data/lagerhaus/y"
elf $U/lagerhaus_v2.elf "/data/lagerhaus/x|/data/lagerhaus/y|/data/lagerhaus/z"
head -c 400 /dev/zero >> $U/lagerhaus_v2.elf
# NEU 1.3 (PS5-Test 21.11.2026, gt7p): kurzer Datenordner, den nur die lose ELF der Kachel als eigenen hat - er gehört zur Kachel "ZP Patcher"
pj PPSA71033 65536 "ZP Patcher"; mkdir -p $D/zp; echo x > $D/zp/settings.json
elf $U/zp-patcher.elf "/data/zp/settings.json|/data/zp/log.txt|/data/zp/cache"; head -c 400 /dev/zero >> $U/zp-patcher.elf
# NEU 1.3 (21.11.2026, Beleg 2): eine Datei im Ordner nennt die Kachel - der Ordner gehört zu ihr; nennen zwei Dateien zwei Kacheln: nicht raten
pj PPSA71034 65536 "Bunte Kiste"; mkdir -p $D/bkdaten $D/gemischt; echo x > $D/bkdaten/BunteKiste.cfg; echo x > $D/bkdaten/a.bin
echo x > $D/gemischt/BunteKiste.cfg; echo x > $D/gemischt/zppatcher.log
# Codex-Prüfung 56: linke Grenze, "+" beim Namensanfang, einzelne Spielstand-Datei, zwei verschiedene Apps gleichen Namens, Verknüpfung
elf $D/homebrew/PPSA71014/links.elf "/mnt/usb0/data/LINKSDATA/x|/mnt/usb0/user/data/LINKSDATA/y|/data/emu9.sav"; mkdir -p $D/LINKSDATA; echo x > $D/LINKSDATA/a.txt; head -c 50 /dev/urandom > $D/emu9.sav
mkdir -p "$D/SpiegelMount+-cache"; echo x > "$D/SpiegelMount+-cache/c.bin"
pj FTPA71017 65536 "Datei Server" "http://127.0.0.1:2122"; pj FTPB71018 65536 "Datei Server" "http://127.0.0.1:2123"; mkdir -p $D/dateiserver; echo x > $D/dateiserver/a.ini
mkdir -p $D/kisteziel; elf $D/kisteziel/k.elf "/data/SYMDATA/x"; ln -sfn kisteziel $D/kiste-manager; mkdir -p $D/SYMDATA; echo x > $D/SYMDATA/a.txt
# Codex-Prüfung 59: Weg genau über der Grenze zweier Lese-Stücke (1 MB) und eine Datei voller "/data/"-Stellen (Laufzeit)
pj PPSA71019 0 "Grenz App"; mkdir -p $D/homebrew/PPSA71019 $D/GRENZDATA; echo x > $D/GRENZDATA/a.txt
python3 - "$D/homebrew/PPSA71019/grenz.elf" "$D/homebrew/PPSA71019/viel.elf" <<'PY'
import sys
k = b"\x7fELF\x02\x01\x01"
open(sys.argv[1], "wb").write(k + b"\0" * (1048576 - len(k) - 7) + b"\0/data/GRENZDATA/x\0" + b"\0" * 64)
open(sys.argv[2], "wb").write(k + (b"\0/data/" + b"a/" * 300 + b"\0" + b"\0/user/data/x\0/.y\0") * 12000)
PY
# NEU 1.0.8 (Arbeitsplan 2.3): Tools ohne Kachel - Payload-Datei und Daten-Ordner (wie nanoDNS und zftpd auf da_Chris86s PS5), dazu
# ein unbekannter Ordner mit passender Datei, "ps5-" vorne, zwei gleich gut passende Ordner und ein zu kurzer Name
for o in nanodns zftpd Werkbank Werkbank-Archiv Spielwiese alpha alphabeta abc kompass nexHEN; do mkdir -p $D/$o; echo x > $D/$o/einstellungen.ini; done
for e in nanoDNS_0.4.elf zftpd-ps5-v1.6.0.elf garlic-savemgr_v1.14.elf Werkbank_v2.elf Spielwiese-ps5_v1.elf Spielwiese-tool_v1.elf nexHEN-PS5.elf alpha-beta-tool_v1.elf abc.elf ps5-kompass_v1.0.elf; do printf '\177ELF' > "$U/$e"; done
# NEU 1.0.8 (Arbeitsplan 2.4): das installierte Rennspiel (CUSA31001) liegt zusätzlich als Spieldatei auf dem Stick, ein fremdes Spiel zweimal als Spieldatei
echo img > "$U/CUSA31001.exfat"; mkdir -p $W/mnt/ext1/games; echo img > "$U/Zweimal - PPSA31777.exfat"; echo img > "$W/mnt/ext1/Zweimal - PPSA31777.exfat"
(cd $T; RMDA=1 FAKESM=1 $B/test_bloecke $T 0) | grep -v "^LOG:" || RC=1
# NEU 1.0.8 (Arbeitsplan 2.7): Mitschnitt und PC-Nachbau - dieselbe Suche auf demselben Testbaum, einmal mitgeschnitten, einmal wiedergegeben
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DMITSCHNITT -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_mitschnitt.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_mitschnitt || { echo BAU FEHLGESCHLAGEN; exit 1; }
echo "== Mitschnitt und PC-Nachbau (Testbaum der Blöcke)"
(cd $T; RMDA=1 FAKESM=1 $B/test_mitschnitt rund $T/w $T/mitschnitt.txt) | grep -v "^LOG:" || RC=1
# NEU 03.11.2026 (da_Chris86 17:51): alte Protokolle auf der Konsole (intern) - Lauf 2 löscht sie, das laufende und fremde Dateien bleiben
P=$D/PS5-Cleanup-Protokolle; mkdir -p $P; for z in 2026-11-03_063508 2026-11-03_145321 2026-11-03_174254; do echo p > $P/ps5cleanup_protokoll_$z.txt; done; echo f > $P/andere.txt
ln -sfn ps5cleanup_protokoll_2026-11-03_063508.txt $P/ps5cleanup_protokoll_2026-11-03_000000.txt
# Lauf 2 mit Selbstschutz: nicht lesbare Einzeldateien in einem Daten-Ordner
mkdir -p $D/prosperoeden/user/cache/native-opengl; head -c 200 /dev/urandom > $D/prosperoeden/user/cache/native-opengl/1570.bin
head -c 200 /dev/urandom > $D/prosperoeden/user/cache/native-opengl/lesbar.bin; chmod 000 $D/prosperoeden/user/cache/native-opengl/1570.bin
(cd $T; RMDA=1 FAKESM=1 $B/test_bloecke $T 1) | grep -v "^LOG:" || RC=1
chmod 644 $D/prosperoeden/user/cache/native-opengl/1570.bin
# NEU 1.9 (16.12.2026, Test auf der .102): PS4-Spiele einzeln (SITE PS4TR) - eigener kleiner Testbaum je Lauf
mk_ps4tr() { local E=$1/w; rm -rf $1; mkdir -p $E/user/app
  for u in 1234abcd 5678efgh; do mkdir -p $E/user/home/$u/trophy/data/sce_trop; echo t > $E/user/home/$u/trophy/data/sce_trop/trophy.img; echo k > $E/user/home/$u/trophy/data/sce_trop/sealedkey; done
  printf '{"format":1,"earnedTrophies":{"platinum":0,"gold":0,"silver":1,"bronze":3}}' > $E/user/home/1234abcd/trophy/data/sce_trop/trpsummary.dat
  printf '{"format":2,"earnedTrophies":{}}' > $E/user/home/5678efgh/trophy/data/sce_trop/trpsummary.dat
  for n in NPWR31003_00 NPWR31004_00 NPWR31005_00; do mkdir -p $E/user/trophy/conf/$n $E/user/home/1234abcd/trophy/data/$n; echo t > $E/user/trophy/conf/$n/TROPHY.TRP; echo t > $E/user/home/1234abcd/trophy/data/$n/trophy.img; done
  for n in NPWR31003_00 NPWR31006_00 NPWR31007_00; do mkdir -p $E/user/trophy/conf/$n $E/user/home/5678efgh/trophy/data/$n; echo t > $E/user/trophy/conf/$n/TROPHY.TRP; echo t > $E/user/home/5678efgh/trophy/data/$n/trophy.img; done; }
mk_ps4tr $T/e2; (cd $T; PS4TR=ok PS4TR_WURZEL=$T/e2/w $B/test_bloecke $T/e2 2) | grep -v "^LOG:" || RC=1
mk_ps4tr $T/e3; (cd $T; PS4TR=ablehnen PS4TR_WURZEL=$T/e3/w $B/test_bloecke $T/e3 3) | grep -v "^LOG:" || RC=1
# NEU 2.0 (28.12.2026, .43 DRIVECLUB): Spiel bzw. Trophäen-Menü noch offen - vorher schließen, sonst bleiben die Trophäen ganz
mk_ps4tr $T/e4; (cd $T; PS4TR=ok PS4TR_WURZEL=$T/e4/w $B/test_bloecke $T/e4 4) | grep -v "^LOG:" || RC=1
mk_ps4tr $T/e5; (cd $T; PS4TR=belegt PS4TR_WURZEL=$T/e5/w $B/test_bloecke $T/e5 5) | grep -v "^LOG:" || RC=1
mk_ps4tr $T/e6; (cd $T; PS4TR=regel PS4TR_WURZEL=$T/e6/w $B/test_bloecke $T/e6 6) | grep -v "^LOG:" || RC=1   # NEU 2.1 (Prüfungen 802/803)
mk_ps4tr $T/e7; (cd $T; PS4TR=fehler PS4TR_WURZEL=$T/e7/w $B/test_bloecke $T/e7 7) | grep -v "^LOG:" || RC=1
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $RC -ne 0 ] && echo "FAIL Testprogramm meldet Fehler (Rückgabewert)"
exit $RC
