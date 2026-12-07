#!/bin/bash
# NEU 1.6 (PS5-Test da_Chris86 06.12.2026): hochgeladener Payload-Ordner (pldmgr/payloads/local/<Name>) steht beim Daten-Ordner gleichen Namens;
# /data/downloads der Stores Overdrive / Jobee'sLair ist benannt; kstuff-Dateien stehen mit ihrer Art (Kstuff-NG oder älter) im Protokoll (#76b).
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.6"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/zuordnung16; mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/zuordnung16.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -Wall -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_ablauf.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_ablauf_z16 || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
rm -rf $T; mkdir -p $T; cp -r $KK/test/ref105/root9 $T/w; W=$T/w
elf() { printf '\x7fELF\x02\x01\x01\x00%s\x00' "$2" > "$1"; head -c 400 /dev/zero >> "$1"; }
mkdir -p $W/user/data/pbc-backup-center $W/user/data/pldmgr/payloads/local/pbc-backup-center $W/user/data/downloads/homebrew $W/user/data/downloads2/homebrew $W/mnt/usb0
echo '{}' > $W/user/data/pbc-backup-center/items.json
elf $W/user/data/pldmgr/payloads/local/pbc-backup-center/pbc-engine2.elf "engine"
elf $W/mnt/usb0/kstuff.elf "kstuff-ng: args ok"$'\x00'"Welcome To Kstuff NG 1.04"$'\n'
elf $W/mnt/usb0/kstuff-1.15-dr-test6-stable.elf "old kstuff"
cp $B/test_ablauf_z16 $W/mnt/usb0/ps5cleanup_kopie.elf
# 07.12.2026: Spiele tiefer in einem eigenen Ordner (USB-Stick T/homebrew) werden erkannt wie direkt darin (M.2 T)
mkdir -p "$W/mnt/usb0/T/homebrew/[Grand Theft Auto III]-[PPSA03527]" "$W/mnt/usb0/T/ps4/CUSA09172" "$W/mnt/usb0/T/homebrew/[Spiel Ordner]-[PPSA03524]/sce_sys"
head -c 3000 /dev/zero > "$W/mnt/usb0/T/homebrew/[Grand Theft Auto Vice City]-[PPSA03530].exfat"
echo '{"titleId":"PPSA03524","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"Testspiel Ordner"}}}' > "$W/mnt/usb0/T/homebrew/[Spiel Ordner]-[PPSA03524]/sce_sys/param.json"
echo x > "$W/mnt/usb0/T/homebrew/[Spiel Ordner]-[PPSA03524]/eboot.bin"
head -c 3000 /dev/zero > "$W/mnt/usb0/T/x.pkg"
head -c 3000 /dev/zero > "$W/mnt/usb0/T/homebrew/Grand Theft Auto V BLES01807.iso"   # Codex 624: ISO mit Spielnummer, tief   # Codex 620 (P2): PS5 Cleanup selbst (hier der übersetzte Kern) ist kein Kstuff-NG
# Blindprüfung 622: entpacktes Spiel mit einer Image-Datei darin bleibt EIN Spiel
mkdir -p "$W/mnt/usb0/Spiele/[Testspiel]-[PPSA05555]/sce_sys"
echo '{"titleId":"PPSA05555","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"Testspiel Fuenf"}}}' > "$W/mnt/usb0/Spiele/[Testspiel]-[PPSA05555]/sce_sys/param.json"
echo x > "$W/mnt/usb0/Spiele/[Testspiel]-[PPSA05555]/eboot.bin"; head -c 3000 /dev/zero > "$W/mnt/usb0/Spiele/[Testspiel]-[PPSA05555]/daten.img"
# Prüfung 626: liegt darin ein Spiel mit ANDERER Kennung, wird aufgeklappt - das zweite Spiel steht für sich
mkdir -p "$W/mnt/usb0/Spiele/[Zweit]-[PPSA05556]/sce_sys"
echo '{"titleId":"PPSA05556"}' > "$W/mnt/usb0/Spiele/[Zweit]-[PPSA05556]/sce_sys/param.json"; head -c 3000 /dev/zero > "$W/mnt/usb0/Spiele/[Zweit]-[PPSA05556]/Anderes PPSA07777.exfat"
# Blindprüfung 624: Spiel direkt neben dem Ordner, aus dem PS5 Cleanup läuft (Sammelzeile "alles außer PS5 Cleanup")
mkdir -p $W/mnt/usb0/Mix/Sub/PS5Cleanup; cp $B/test_ablauf_z16 $W/mnt/usb0/Mix/Sub/PS5Cleanup/ps5cleanup.elf; echo x > $W/mnt/usb0/Mix/Sub/notiz.txt
head -c 3000 /dev/zero > "$W/mnt/usb0/Mix/Sub/Spiel PPSA06666.exfat"
# NEU 1.6 (Rückmeldungen 1.3-1.5): häufige Reste von Programmen ohne Kachel (PROG_DATEN) und Emulator-Ordner (APP_DATEN)
mkdir -p $W/user/data/ps5-lsfg $W/user/data/y2jb-installer $W/user/data/save_files $W/user/data/cemu/games $W/user/data/itemzflow/logs $W/user/data/eden/roms $W/user/data/eglantineps5/keys
mkdir -p $W/user/data/azahar/sdmc $W/user/data/melonds/roms $W/user/data/ps5dm; echo x > $W/user/data/azahar/sdmc/s.sav; mkdir -p $W/user/data/azahar/config $W/user/data/vicetuner/saves; echo x > $W/user/data/azahar/config/qt.ini; echo x > $W/user/data/vicetuner/saves/a.dat; echo x > $W/user/data/vicetuner/notiz.txt; echo x > $W/user/data/vicetuner/stand.sav; mkdir -p $W/user/data/vicetuner/roms; head -c 3000 /dev/zero > $W/user/data/vicetuner/PPSA08889.exfat; echo x > $W/user/data/azahar/bios.bin; echo x > $W/user/data/ps5dm/werkzeug.elf; head -c 3000 /dev/zero > $W/user/data/azahar/PPSA07778.exfat; echo x > $W/user/data/melonds/roms/r.nds
head -c 3000 /dev/zero > $W/user/data/ps5dm/PPSA08888.exfat; echo x > $W/user/data/ps5dm/ps5dm.txt; echo x > $W/user/data/ps5-peek.bin; ln -s ps5-golden.txt $W/user/data/ps5-fg-link.txt
# Prüfung 628/629: die Kacheln Playtendoh (PPSA99360) und EglantinePS5 (PPSA98515) installiert - ihre Emulator-Ordner bleiben trotzdem nur einzeln
for k in PPSA99360:Playtendoh PPSA98515:EglantinePS5; do i=${k%%:*}; mkdir -p $W/user/app/$i/sce_sys $W/user/appmeta/$i $W/system_data/priv/appmeta/$i; echo x > $W/user/app/$i/eboot.bin
  printf '{"titleId":"%s","applicationCategoryType":0,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' $i ${k#*:} > $W/user/appmeta/$i/param.json; done
echo x > $W/user/data/eden/roms/a.nsp; echo x > $W/user/data/eglantineps5/keys/prod.keys; echo x > $W/user/data/ps5-lsfg-dbg.txt
for x in ps5-fg-auto.pid ps5-golden.txt .orbit-drive PS5SXHelper.lock legacy_jb.log; do echo x > $W/user/data/$x; done
echo x > $W/user/data/save_files/a.bin; echo x > $W/user/data/cemu/games/spiel.wud; echo x > $W/user/data/ps5-lsfg/module.img
printf 'SPRACHE de\nMODELL CFI-2016\nEIGENER_ORT /mnt/usb0/Mix/Sub/PS5Cleanup\nZEIGE\n' > $T/sz.txt
(cd $T; ZEILEN=1 RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_z16 $T/sz.txt $T > $T/aus.txt 2>&1)
F=0
pr() { if eval "$2"; then echo "OK   $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
grep -n -i -E "pbc|downloads|kstuff" $T/aus.txt | cut -c1-220
pr "Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus.txt"
pr "hochgeladener Ordner steht direkt hinter dem Daten-Ordner gleichen Namens, eingerückt" "grep -A1 '\] pbc-backup-center ' $T/aus.txt | grep -q -- '   – pldmgr/payloads/local/pbc-backup-center'"
pr "downloads der Stores benannt" "grep -q \"downloads  – Download-Ordner der Stores Overdrive / Jobee'sLair\" $T/aus.txt"
pr "anderer Ordner mit homebrew darin nicht benannt" "! grep -q \"downloads2  – Download-Ordner\" $T/aus.txt"
pr "Kstuff-NG mit Fassung erkannt" "grep -q '/mnt/usb0/kstuff.elf – Kstuff-NG 1.04' $T/aus.txt"
pr "älteres kstuff als solches erkannt" "grep -q 'kstuff-1.15-dr-test6-stable.elf – kein Kstuff-NG (älteres kstuff)' $T/aus.txt"
pr "Spiel-Abbild zwei Ebenen tief erkannt" "grep -q 'T/homebrew/\\[Grand Theft Auto Vice City\\]-\\[PPSA03530\\].exfat' $T/aus.txt && grep 'PPSA03530' $T/aus.txt | grep -q 'ohne Kachel'"
pr "entpacktes Spiel zwei Ebenen tief erkannt" "grep 'PPSA03524' $T/aus.txt | grep -q 'Spiel-Ordner ohne Kachel'"
pr "PS3-ISO zwei Ebenen tief als Spiel erkannt" "grep 'BLES01807.iso' $T/aus.txt | grep -q 'PS3-Spiel, ISO'"
pr "Rest von T bleibt ein Eintrag (ohne die Spiele)" "grep -q 'T  (ohne PKG-Dateien)' $T/aus.txt"
grep -n -E "PPSA05555|PPSA06666|Mix" $T/aus.txt | cut -c1-220
pr "entpacktes Spiel mit Image-Datei darin bleibt ein Spiel" "grep 'PPSA05555' $T/aus.txt | grep -q 'Spiel-Ordner ohne Kachel'"
pr "dessen Teile stehen nicht einzeln da" "! grep -q 'PPSA05555\\]/eboot.bin' $T/aus.txt"
pr "fremdes Spiel in einem entpackten Spiel steht für sich" "grep 'PPSA07777.exfat' $T/aus.txt | grep -q 'ohne Kachel'"
pr "Sammelzeile neben PS5 Cleanup entsteht" "grep -q 'alles außer PS5 Cleanup' $T/aus.txt"
pr "Spiel neben PS5 Cleanup als Spiel herausgelöst" "grep 'Mix/Sub/Spiel PPSA06666.exfat' $T/aus.txt | grep -q 'ohne Kachel'"
pr "das Spiel steht nicht mehr in der Sammelzeile" "[ \$(grep -c 'PPSA06666' $T/aus.txt) -eq 1 ]"
awk '/^KOPF \[/{k=$2} /^  \[/{print k" "$0}' $T/aus.txt | grep -E 'VIVR|y2jb|orbit|save_files|cemu|PS5SX|legacy|itemzflow' | cut -c1-160
pr "VIVR-Dateien als ein Eintrag unter Apps (nur Dateien, Ordner ps5-lsfg einzeln)" "awk '/^KOPF \\[/{k=\$2} /VIVR \\(GTA VI\\) – Dateien \\(3\\)/{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "Sammel-Eintrag heißt in der App wie das Programm (nicht wie die erste Datei)" "grep -qx '    ZEILE VIVR (GTA VI) – Dateien (3) | neu einrichten' $T/aus.txt"
pr "ps5-lsfg (Ordner von VIVR) einzeln unter Apps, kein Spiel" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] ps5-lsfg /{print k}' $T/aus.txt | grep -qx '\\[6\\]' && ! grep -q 'module.img' $T/aus.txt"
pr "Treiberdatei ps5-lsfg-dbg.txt gehört nicht zu VIVR (bleibt Sonstiges)" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] ps5-lsfg-dbg.txt /{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "Verknüpfung mit VIVR-Namen wird nicht zusammengefasst" "grep -q 'ps5-fg-link.txt' $T/aus.txt"
pr "Rest eines Emulator-Ordners mit Spieldatei bleibt nur einzeln" "grep -E '^  \\[.\\] +(– )?azahar/sdmc ' $T/aus.txt | grep -q 'einzeln'"
pr "Rest eines Emulator-Ordners: eigener Pfad, was darin ist, wem er gehört" "grep -A1 -E '^  \\[.\\] +(– )?azahar/sdmc ' $T/aus.txt | grep -q 'ZEILE azahar/sdmc – deine 3DS-Spiele und Spielstände'"
pr "zweiter Rest desselben Ordners heißt anders und ist auch nur einzeln" "grep -E '^  \\[.\\] +(– )?azahar/config ' $T/aus.txt | grep -q einzeln && grep -A1 -E '^  \\[.\\] +(– )?azahar/config ' $T/aus.txt | grep -q 'ZEILE azahar/config'"
pr "Rest saves eines Programms ohne festen Hinweis (vicetuner) ist rot und nur einzeln" "grep -E '^  \\[.\\] +(– )?vicetuner/saves ' $T/aus.txt | grep -q einzeln"
pr "Spielstand-Datei als Rest (vicetuner/stand.sav) ist rot und nur einzeln" "grep -E '^  \\[.\\] +(– )?vicetuner/stand.sav ' $T/aus.txt | grep -q einzeln"
pr "gewöhnlicher Rest (vicetuner/notiz.txt) bleibt gelb und wählbar" "grep -E '^  \\[.\\] +(– )?vicetuner/notiz.txt ' $T/aus.txt | grep -qv einzeln"
pr "leerer Ordner roms als Rest ist nicht rot" "! grep -E '^  \\[.\\] +(– )?vicetuner/roms ' $T/aus.txt | grep -q einzeln"
pr "BIOS-Datei (.bin) im aufgeklappten Emulator-Ordner ist Rest des Emulators: rot, nur einzeln" "grep -E '^  \\[.\\] +(– )?azahar/bios.bin ' $T/aus.txt | grep -q einzeln"
pr "Programmdatei im Programmordner bleibt Programmdatei (kein Rest)" "! grep -A1 'ps5dm/werkzeug.elf' $T/aus.txt | grep -q 'ZEILE'"
pr "Rest von ps5dm gehört zu PS5 Download Manager" "grep -A1 'ps5dm/ps5dm' $T/aus.txt | grep -q 'ZEILE ps5dm/ps5dm.txt – gehört zu PS5 Download Manager | neu einrichten'"
pr "Spieldatei in einem anderen Programmordner bleibt ein Spiel" "grep 'PPSA08888' $T/aus.txt | grep -q 'ohne Kachel'"
for n in eden eglantineps5 melonds; do pr "Emulator-Ordner $n: nur einzeln (Kacheln installiert)" "grep -E '^  \\[.\\] +(– )?$n ' $T/aus.txt | grep -q 'einzeln'"; done   # mit Kachel steht er eingerückt in ihrem Block
for n in y2jb-installer .orbit-drive PS5SXHelper.lock legacy_jb.log itemzflow; do pr "$n nicht mehr unter Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] $n /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"; done
pr "Emulator-Ordner cemu: im Block der Kachel Playtendoh, nur einzeln (Spiele und Spielstände)" "grep -A8 'Playtendoh (PPSA99360)' $T/aus.txt | grep -E '^  \\[.\\] +– cemu ' | grep -q 'einzeln'"
pr "save_files von garlic: nur einzeln" "grep -E '^  \\[.\\] save_files ' $T/aus.txt | grep -q 'einzeln'"
pr "PS5 Cleanup selbst gilt nicht als Kstuff-NG" "! grep -q 'ps5cleanup_kopie.elf – Kstuff-NG' $T/aus.txt"
echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $F = 0 ]
