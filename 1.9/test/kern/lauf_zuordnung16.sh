#!/bin/bash
# NEU 1.6 (PS5-Test da_Chris86 06.12.2026): hochgeladener Payload-Ordner (pldmgr/payloads/local/<Name>) steht beim Daten-Ordner gleichen Namens;
# /data/downloads der Stores Overdrive / Jobee'sLair ist benannt; kstuff-Dateien stehen mit ihrer Art (Kstuff-NG oder älter) im Protokoll (#76b).
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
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
mkdir -p $W/user/data/etaHEN/games   # 1.9 Zuordnungs-Test 2: gemeinsamer Spiele-Ordner, leer (ShadowMount+-Kachel da, trotzdem kein Besitzer)
for k in PPSA99360:Playtendoh PPSA98515:EglantinePS5 FAKE10101:ShadowMount+; do i=${k%%:*}; mkdir -p $W/user/app/$i/sce_sys $W/user/appmeta/$i $W/system_data/priv/appmeta/$i; echo x > $W/user/app/$i/eboot.bin
  printf '{"titleId":"%s","applicationCategoryType":0,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}}}' $i ${k#*:} > $W/user/appmeta/$i/param.json; done
echo x > $W/user/data/eden/roms/a.nsp; echo x > $W/user/data/eglantineps5/keys/prod.keys; echo x > $W/user/data/ps5-lsfg-dbg.txt; for x in ps5-lsfg-agc.txt ps5-isa.txt ps5-isa-all.txt ps5-devmem.txt ps5-hang-1.txt; do echo x > $W/user/data/$x; done
for x in ps5-fg-auto.pid ps5-fg-autoarm ps5-golden.txt .orbit-drive PS5SXHelper.lock legacy_jb.log; do echo x > $W/user/data/$x; done
echo x > $W/user/data/save_files/a.bin; echo x > $W/user/data/cemu/games/spiel.wud; echo x > $W/user/data/ps5-lsfg/module.img
mkdir -p $W/user/data/garlic_mnt $W/user/data/garlic_mnt_w0; echo x > $W/user/data/garlic_mnt_w0/savedata.bin   # NEU 1.9: leerer Einhaengepunkt + einer mit eingehaengtem Spielstand
mkdir -p $W/user/data/garlic_mnt_something $W/user/data/garlic_mnt_w; echo x > $W/user/data/garlic_mnt_something/x.bin; echo x > $W/user/data/garlic_mnt_w/x.bin   # Gegenproben: kein Treffer -> Sonstiges
mkdir -p $W/user/data/homebrew/kodi-psmc/.kodi/userdata $W/user/data/homebrew/kodi-psmcx $W/user/data/ps5-fg; echo x > $W/user/data/homebrew/kodi-psmc/.kodi/userdata/guisettings.xml; echo x > $W/user/data/homebrew/kodi-psmcx/n.txt; echo x > $W/user/data/ps5-fg/settings.txt   # NEU 1.9: Kodi ohne Kachel, Gegenprobe, ps5-mvfg-Ordner
mkdir -p $W/user/data/ps5-framegen-logs $W/user/data/lpz/logs $W/user/data/vi-patch $W/user/data/fileden $W/user/data/lpzx; for x in ps5-framegen-logs/ps5-fg-loader.txt lpz/LPZ_LOG.txt vi-patch/vipatch.txt fileden/a.cfg lpzx/n.txt; do echo x > $W/user/data/$x; done   # NEU 1.9: Stufe C (ohne Programmdatei)
for o in homescreenmanager prosperoweb ps5webkit console-shelf fbneo pkg-folderizer ogbox gameshop ps_play linuxdebug patchdl; do mkdir -p $W/user/data/$o; echo x > $W/user/data/$o/einst.cfg; done   # NEU 1.9: Rückmelde-Protokolle 18.12.2026 (ohne Kachel bzw. Programmdatei)
elf $W/mnt/usb0/zt_lpz.elf '/data/lpz/LPZ_LOG.txt"/data/lpz/version.txt"/data/lpz/logs"/data/lpz/auto.pid"'   # Prüfung 692/693: anders benannte Programmdatei, nennt /data/lpz mehrfach - lpz im Block (Wege enden an " - bash-Zeichenketten tragen kein NUL)
# NEU 1.9 (Wächter 18.12.2026): Ghost VR (PPSA99480) legt ghostvr und tgovr an - beide im Block der Kachel
mkdir -p $W/user/app/PPSA99480/sce_sys $W/user/appmeta/PPSA99480 $W/system_data/priv/appmeta/PPSA99480 $W/user/data/ghostvr/mods $W/user/data/tgovr; echo x > $W/user/app/PPSA99480/eboot.bin
printf '{"titleId":"PPSA99480","applicationCategoryType":0,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"Ghost VR"}}}' > $W/user/appmeta/PPSA99480/param.json
echo x > $W/user/data/ghostvr/mods/m.txt; echo x > $W/user/data/tgovr/tgovr.elf
# NEU 1.9 (da_Chris86 19.12.2026 07:47: "wieso ist der Web-Zwischenspeicher von Cleanup immer noch unter Sonstiges?"): Kachel PSCL00001
# (App PS5 Cleanup) mit Web-Zwischenspeicher - steht in ihrem Block wie bei jeder App; Gegenprobe Ghost VR mit Web-Zwischenspeicher
mkdir -p $W/user/app/PSCL00001/sce_sys $W/user/appmeta/PSCL00001 $W/system_data/httpcache/nobackup/PSCL00002 $W/system_data/httpcache/nobackup/PPSA99480; echo x > $W/user/app/PSCL00001/eboot.bin; echo 1 > $W/user/app/PSCL00001/.ps5cleanup_kachel
printf '{"titleId":"PSCL00001","applicationCategoryType":0,"localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"PS5 Cleanup"}}}' > $W/user/appmeta/PSCL00001/param.json
echo x > $W/system_data/httpcache/nobackup/PSCL00002/c.dat; echo x > $W/system_data/httpcache/nobackup/PPSA99480/c.dat
# NEU 1.9 (19.12.2026): Reste nach "Alles bereinigen" auf der .102 - Kraken-Mount-Daten eines PS4-Spiels und der Homebrew-Zwischenspeicher
mkdir -p $W/system_data/krakenmount/app/CUSA00003 $W/user/homebrew/var/cache/fontconfig; echo x > $W/system_data/krakenmount/app/CUSA00003/app.json; echo x > $W/user/homebrew/var/cache/fontconfig/a.cache-9
# NEU 1.9 (19.12.2026): Symbole der nexHEN-Toolbox im Systembereich; Sonys Datei daneben bleibt
mkdir -p $W/system_ex/vsh_asset; for n in h1 h3 nexHENic; do echo x > $W/system_ex/vsh_asset/$n.png; done; echo x > $W/system_ex/vsh_asset/Add_Mode_Active.gnf
echo x > $W/system_ex/vsh_asset/h2.png; touch -d '1980-01-01 00:00:00' $W/system_ex/vsh_asset/Add_Mode_Active.gnf $W/system_ex/vsh_asset/h2.png   # Sony-Datum (1980): nie angeboten
mkdir -p $W/system_ex/vsh_asset/h4.png; echo x > $W/system_ex/vsh_asset/h4.png/innen   # P3-8: Ordner mit Symbol-Namen (echtes Datum) - darf nie angeboten/gelöscht werden
# NEU 1.9 (da_Chris86 20.12.2026 21:30, Rückmelde-Protokolle 1.3-1.8 und .102): Namen aus "Sonstiges" gehören ihrem Programm (PROG_DATEN/HB_DATEN);
# Sonys media_event_listener auf dem erweiterten Speicher nie anbieten; Kachel-Infos eines Spiels auf dem erweiterten Speicher in seinem Block
echo PPSA85300 > $W/user/data/whitelist.txt; echo 'DEV_SERVER=127.0.0.1' > $W/user/data/homebrew/dev.conf; mkdir -p $W/user/data/poords4; echo x > $W/user/data/poords4/game-pad-bridge-last.txt
echo x > $W/user/data/kstuff-startup.log; mkdir -p $W/user/data/download0; echo x > $W/user/data/download0/d.dat
mkdir -p $W/mnt/ext0/user/app/CUSA00005/sce_sys $W/mnt/ext0/media_event_listener $W/system_data/priv/appmeta/external/CUSA00005 $W/system_data/priv/appmeta/external/CUSA00006
head -c 3000 /dev/zero > $W/mnt/ext0/user/app/CUSA00005/app.pkg; printf '\x01\x00\xfe\xca' > $W/mnt/ext0/media_event_listener/stamps
echo x > $W/system_data/priv/appmeta/external/CUSA00005/param.sfo; echo x > $W/system_data/priv/appmeta/external/CUSA00006/param.sfo
printf 'SPRACHE de\nMODELL CFI-2016\nEIGENER_ORT /mnt/usb0/Mix/Sub/PS5Cleanup\nZEIGE\n' > $T/sz.txt
(cd $T; ZEILE_MIT=/user/data/etaHEN,/homebrew/kodi-psmc,/homebrew/dev.conf,/user/data/whitelist.txt,/user/data/poords4,/user/data/kstuff-startup.log,/user/data/download0,/user/data/vi-patch,/user/data/ps5webkit,/user/data/linuxdebug ZEILEN=1 RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_z16 $T/sz.txt $T > $T/aus.txt 2>&1)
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
pr "VIVR-Dateien als ein Eintrag unter Apps (nur Dateien, Ordner ps5-lsfg einzeln)" "awk '/^KOPF \\[/{k=\$2} /VIVR \\(GTA VI\\) – Dateien \\(2\\)/{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "Sammel-Eintrag heißt in der App wie das Programm (nicht wie die erste Datei)" "grep -qx '    ZEILE VIVR (GTA VI) – Dateien (2) | neu einrichten' $T/aus.txt"
pr "ps5-lsfg (Ordner von VIVR) einzeln unter Apps, kein Spiel" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] ps5-lsfg /{print k}' $T/aus.txt | grep -qx '\\[6\\]' && ! grep -q 'module.img' $T/aus.txt"
pr "Treiberdatei ps5-lsfg-dbg.txt (Treiber von VIVR und ps5-mvfg) steht nicht mehr einzeln da (in der Zeile von VIVR / ps5-mvfg)" "! grep -q -E '^  \\[.\\] +ps5-lsfg-dbg.txt ' $T/aus.txt"
pr "alle Treiberdateien (agc, isa, isa-all, devmem, hang) in derselben Zeile, keine einzeln" "! grep -q -E '^  \\[.\\] +ps5-(lsfg-agc|isa|isa-all|devmem|hang-1)\\.txt ' $T/aus.txt"
pr "ps5-fg-* (VIVR oder ps5-mvfg, Test auf der Testkonsole 16.12.2026) eigene Sammelzeile unter Apps (mit der Treiberdatei), nicht in der VIVR-Zeile" "awk '/^KOPF \\[/{k=\$2} /VIVR \\/ ps5-mvfg \\(GTA VI\\) – Dateien \\(8\\)/{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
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
pr "garlic_mnt (leerer Einhaengepunkt) steht unter Apps, nicht Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +garlic_mnt /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "garlic_mnt (leer) ist gelb und waehlbar (garlic legt ihn neu an)" "grep -E '^  \\[.\\] +garlic_mnt ' $T/aus.txt | grep -qv einzeln"
pr "garlic_mnt_w0 mit eingehaengtem Spielstand ist rot, nur einzeln" "grep -E '^  \\[.\\] +(– )?garlic_mnt_w0 ' $T/aus.txt | grep -q einzeln"
pr "garlic_mnt_w0 steht nicht mehr unter Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?garlic_mnt_w0 /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "garlic_mnt_something trifft den Regex NICHT (bleibt Sonstiges)" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +garlic_mnt_something /{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "garlic_mnt_w ohne Ziffer trifft den Regex NICHT (bleibt Sonstiges)" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +garlic_mnt_w /{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "homebrew/kodi-psmc ohne Kodi-Kachel steht unter Apps, Zeile: gehört zu PS5MC (Kodi)" "awk '/^KOPF \[/{k=\$2} /^  \[.\] +homebrew\/kodi-psmc /{print k}' $T/aus.txt | grep -qx '\[6\]' && grep -q 'ZEILE kodi-psmc – .*deine Add-ons und Mediathek – gehört zu PS5MC (Kodi) | endgültig weg' $T/aus.txt"
pr "homebrew/kodi-psmc ist rot (Add-ons und Mediathek), nur einzeln" "grep -E '^  \\[.\\] +homebrew/kodi-psmc ' $T/aus.txt | grep -q einzeln"
pr "Gegenprobe homebrew/kodi-psmcx bleibt unter Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +homebrew\/kodi-psmcx /{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "ps5-fg (Ordner von ps5-mvfg) steht unter Apps, nicht Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?ps5-fg /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "ps5-framegen-logs ohne Programmdatei steht unter Apps, nicht Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?ps5-framegen-logs /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "lpz mit Programmdatei (Prüfung 692 P3-1) steht unter Apps im Block der anders benannten Programmdatei zt_lpz.elf (Prüfung 693 P3-3)" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?lpz /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "lpz steht direkt unter seiner Programmdatei (Rezept trotz PROG_DATEN)" "grep -B1 -E '^  \\[.\\] +– lpz ' $T/aus.txt | grep -q 'zt_lpz.elf'"
pr "Protokoll: das Rezept nennt zt_lpz -> /data/lpz (Prüfung 692 P3-1)" "grep -q 'zt_lpz -> /data/lpz' $T/aus.txt"
pr "vi-patch ohne Programmdatei: Zeile gehört zu VI-Patch, gelb, nicht nur einzeln" "grep -E '^  \\[.\\] +vi-patch ' $T/aus.txt | grep -qv einzeln && grep -q 'ZEILE vi-patch – .*gehört zu VI-Patch' $T/aus.txt"
pr "vi-patch ohne Programmdatei steht unter Apps, nicht Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?vi-patch /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "fileden ohne Programmdatei steht unter Apps, nicht Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?fileden /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "Gegenprobe lpzx bleibt unter Sonstiges" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +lpzx /{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "homescreenmanager (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?homescreenmanager /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "prosperoweb (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?prosperoweb /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "ps5webkit (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?ps5webkit /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "console-shelf (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?console-shelf /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "fbneo (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?fbneo /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "pkg-folderizer (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?pkg-folderizer /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "ogbox (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?ogbox /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "gameshop (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?gameshop /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "ps_play (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?ps_play /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "linuxdebug (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?linuxdebug /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "patchdl (Rückmelde-Protokolle 18.12.) steht ohne Kachel unter Apps" "awk '/^KOPF \\[/{k=\$2} /^  \\[.\\] +(– )?patchdl /{print k}' $T/aus.txt | grep -qx '\\[6\\]'"
pr "etaHEN nur mit leerem games: nicht in den Block von ShadowMount+ geraten" "! grep -q '^  \\[.\\] +– etaHEN ' $T/aus.txt"
pr "etaHEN nur mit leerem games heißt leerer Ordner" "grep -q 'ZEILE etaHEN – leerer Ordner' $T/aus.txt"
pr "ps5webkit nennt seine App: gehört zu Parallax Browser" "grep -q 'ZEILE ps5webkit – .*gehört zu Parallax Browser' $T/aus.txt"
pr "linuxdebug nennt sein Programm: gehört zu PS5 Linux Loader" "grep -q 'ZEILE linuxdebug – .*gehört zu PS5 Linux Loader / Bazzite Loader' $T/aus.txt"
pr "PS5 Cleanup selbst gilt nicht als Kstuff-NG" "! grep -q 'ps5cleanup_kopie.elf – Kstuff-NG' $T/aus.txt"
pr "ghostvr steht im Block der Kachel Ghost VR" "awk '/^  \\[.\\] +[^– ]/{h=\$0} /^  \\[.\\] +– ghostvr /{print h}' $T/aus.txt | grep -q 'Ghost VR'"
pr "tgovr (zweiter Ordner von Ghost VR) steht im Block der Kachel Ghost VR" "awk '/^  \\[.\\] +[^– ]/{h=\$0} /^  \\[.\\] +– tgovr /{print h}' $T/aus.txt | grep -q 'Ghost VR'"
pr "kein Web-Zwischenspeicher unter Sonstiges (auch nicht der von PS5 Cleanup)" "! awk '/^KOPF \\[/{k=\$2} /Web-Zwischenspeicher/{print k}' $T/aus.txt | grep -qx '\\[5\\]'"
pr "Kraken-Mount-Daten eines gelöschten PS4-Spiels werden angeboten (1.9)" "grep -q 'Kraken Mount – Daten einer nicht mehr installierten App: CUSA00003' $T/aus.txt"
pr "Zwischenspeicher von Homebrew-Programmen wird angeboten (1.9)" "grep -q 'Zwischenspeicher von Homebrew-Programmen (/user/homebrew/var/cache)' $T/aus.txt"
pr "Symbole von nexHEN im Systembereich werden angeboten (1.9)" "grep -q 'nexHEN – Symbole der Toolbox im Systembereich (/system_ex)' $T/aus.txt"
pr "Sonys Datei daneben wird nicht angeboten (1.9)" "! grep -q 'Add_Mode_Active' $T/aus.txt"
# P3-8: der Eintrag umfasst genau die 3 echt-datierten Dateien (logo+h1+h3 = je 2 Byte = 6 Byte) - h2.png (1980) und der Ordner h4.png bleiben draussen
pr "zweites Schloss Datum/Typ: nur die 3 echt-datierten Dateien, nicht die 1980-Datei und nicht der gleichnamige Ordner (1.9)" "grep -q 'nexHEN – Symbole der Toolbox im Systembereich (/system_ex)   6 Byte' $T/aus.txt"
grep -n -E "whitelist|dev.conf|poords4|kstuff-startup|download0|Kachel-Infos|USB-Platten|media_event" $T/aus.txt | cut -c1-200
pr "whitelist.txt gehört zu VLC / PSXS5 / ... (1.9)" "grep -q 'ZEILE whitelist.txt – gehört zu VLC / PSXS5 / SwanStationPS5 / XPSemu' $T/aus.txt"
pr "homebrew/dev.conf gehört zu MihawkOS (1.9)" "grep 'ZEILE dev.conf' $T/aus.txt | grep -q 'gehört zu MihawkOS'"
pr "poords4 gehört zu PoorDS4 (1.9)" "grep 'ZEILE poords4' $T/aus.txt | grep -q 'gehört zu PoorDS4'"
pr "kstuff-startup.log gehört zu kstuff (1.9)" "grep 'ZEILE kstuff-startup.log' $T/aus.txt | grep -q 'gehört zu kstuff'"
pr "download0 gehört zum Y2JB Installer, nicht zum Jailbreak (1.9)" "grep 'ZEILE download0' $T/aus.txt | grep -q 'gehört zu Y2JB Installer'"
pr "media_event_listener (Sony, erweiterter Speicher) wird nicht angeboten (1.9)" "! grep -q 'media_event_listener' $T/aus.txt"
pr "Kachel-Infos des Spiels auf dem erweiterten Speicher: eigene Zeile, nicht in der Sammelzeile (1.9; Block der Kachel: Konsolentest)" "grep -q 'Kachel-Infos der PS5: CUSA00005' $T/aus.txt"
pr "Infos ohne Spiel auf dem erweiterten Speicher bleiben in der Sammelzeile (1.9)" "grep -q 'Infos zu Spielen auf USB-Platten (' $T/aus.txt"
echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $F = 0 ]
