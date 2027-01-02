#!/bin/bash
# NEU 1.6 (da_Chris86 06.12.2026 22:24: "die backports müssen sitzen je nach spiel"): /data/homebrew/backports/<Kennung> (auch t/<Kennung>)
# steht im Block seines Spiels und geht nur mit ihm; der Rest des Ordners bleibt ein eigener Eintrag; eine fremde Kennung bleibt für sich.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/backports; mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/backports.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -Wall -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_ablauf.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_ablauf_bp || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
rm -rf $T; mkdir -p $T; cp -r $KK/test/ref105/root9 $T/w
ID=PPSA11111   # Spiel in root9
BP=$T/w/user/data/homebrew/backports
# 07.12.2026: Backport ist, was ShadowMount+ anwendet - ein Ordner direkt in backports, dessen Name mit der Kennung beginnt (auch mit Zusatz);
# t/<Kennung> ist da_Chris86s Parkplatz (ShadowMount wendet ihn nie an) und gehört in den Rest
mkdir -p $BP/$ID/sce_sys "$BP/$ID Spielname" $BP/t/$ID $BP/ZZZZ99999 $BP/sonst $T/w/mnt/usb0/homebrew/backports/$ID
# Blindprüfung 622: auch die anderen Suchordner von ShadowMount+ (Wurzel von Stick und M.2, etaHEN/games)
# Prüfung 627: intern in /data/etaHEN/games/backports (etaHEN bleibt ein Eintrag) und mit Kennung in Kleinbuchstaben (Stick, exFAT)
mkdir -p $T/w/user/data/etaHEN/games/backports/$ID $T/w/user/data/etaHEN/cheats; echo x > $T/w/user/data/etaHEN/games/backports/$ID/eboot.bin; echo x > $T/w/user/data/etaHEN/config.ini
mkdir -p $T/w/mnt/usb0/homebrew/backports/ppsa11111x; echo x > $T/w/mnt/usb0/homebrew/backports/ppsa11111x/eboot.bin
# Prüfung 626: Ordnernamen in anderer Schreibweise (M.2: Backports)
mkdir -p $T/w/mnt/usb0/backports/$ID $T/w/mnt/ext1/Backports/$ID $T/w/mnt/usb0/etaHEN/games/backports/$ID
echo x > $T/w/mnt/usb0/backports/$ID/eboot.bin; echo x > $T/w/mnt/ext1/Backports/$ID/eboot.bin; echo x > $T/w/mnt/usb0/etaHEN/games/backports/$ID/eboot.bin
head -c 5000 /dev/zero > $BP/$ID/eboot.bin; echo x > "$BP/$ID Spielname/eboot.bin"; echo x > $BP/t/$ID/eboot.bin; echo x > $BP/ZZZZ99999/eboot.bin
echo x > $BP/sonst/a.txt; echo x > $BP/liesmich.txt; echo x > $T/w/mnt/usb0/homebrew/backports/$ID/eboot.bin
printf 'SPRACHE de\nMODELL CFI-2016\nZEIGE\n' > $T/sz.txt
(cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/sz.txt $T > $T/aus.txt 2>&1)
F=0
pr() { if eval "$2"; then echo "OK   $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
grep -i "backport" $T/aus.txt | cut -c1-260
pr "Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus.txt"
pr "Backport des Spiels im Block des Spiels, gesperrt solange das Spiel da ist" "grep -- '   – Backport: $ID' $T/aus.txt | grep -q 'Backport von'"
pr "Ordner mit Kennung und Zusatz ist auch ein Backport" "grep -- '   – Backport: $ID' $T/aus.txt | grep -q 'Spielname'"
NB=$(grep -c -- "Backport: $ID" $T/aus.txt); pr "acht Backports des Spiels (intern zwei + etaHEN, Stick homebrew/klein/Wurzel/etaHEN, M.2 Wurzel) - t/$ID nicht" "[ $NB -eq 8 ]"
pr "kein Backport des Spiels als gewöhnlicher Eintrag (backports/$ID)" "! grep -q -i 'backports/$ID' $T/aus.txt"
NG=$(grep -- "Backport: $ID" $T/aus.txt | grep -c 'Backport von'); pr "alle acht gesperrt (auch M.2 Backports, etaHEN intern, klein)" "[ $NG -eq 8 ]"
grep -i 'etaHEN' $T/aus.txt | cut -c1-200
pr "etaHEN intern bleibt ein Eintrag (Tool-Ordner, nur einzeln)" "grep -E '^  \[.\] etaHEN ' $T/aus.txt | grep -q 'einzeln'"
pr "Backport auf dem USB-Stick erkannt" "grep -- 'Backport: $ID' $T/aus.txt | grep -q 'USB'"
pr "fremde Kennung bleibt für sich (Spiel/App unbekannt)" "grep -q 'Backport: ZZZZ99999' $T/aus.txt"
pr "fremde Kennung (kein Spiel installiert) ist nicht gesperrt" "! grep 'Backport: ZZZZ99999' $T/aus.txt | grep -q 'Backport von'"
pr "Rest (mit t) bleibt ein Eintrag" "grep -q 'homebrew/backports  (ohne die Backports der Spiele)' $T/aus.txt"
pr "Rest steht unter Sonstiges (Bereich 5), nicht unter Apps" "awk '/^KOPF \[/{b=\$2} /ohne die Backports der Spiele/{print b}' $T/aus.txt | grep -qx '\[5\]'"
pr "kein Sammel-Eintrag homebrew/backports mehr ohne Zusatz" "! grep -q 'homebrew/backports *|\\|homebrew/backports\$' $T/aus.txt"
# Blindprüfung 617: Kachel weg, Spieldatei noch da - der Backport bleibt gesperrt (ShadowMount richtet die Kachel wieder ein)
head -c 3000 /dev/zero > "$T/w/mnt/usb0/homebrew/Fremdspiel ZZZZ99999.exfat"
(cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/sz.txt $T > $T/aus3.txt 2>&1)
rm -f "$T/w/mnt/usb0/homebrew/Fremdspiel ZZZZ99999.exfat"
# Prüfung 626: eine abgelegte Kopie außerhalb der Suchordner sperrt den Backport nicht
mkdir -p $T/w/mnt/usb0/Archiv/alt; head -c 3000 /dev/zero > "$T/w/mnt/usb0/Archiv/alt/Fremdspiel ZZZZ99999.exfat"
(cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/sz.txt $T > $T/aus4.txt 2>&1)
rm -rf $T/w/mnt/usb0/Archiv
pr "Kopie außerhalb der Suchordner: Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus4.txt"
pr "Kopie außerhalb der Suchordner: Backport nicht gesperrt" "! grep 'Backport: ZZZZ99999' $T/aus4.txt | grep -q 'Backport von'"
grep -i "ZZZZ99999" $T/aus3.txt | cut -c1-260
pr "Spieldatei ohne Kachel da: Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus3.txt"
pr "Spieldatei ohne Kachel da: Backport gesperrt" "grep 'Backport: ZZZZ99999' $T/aus3.txt | grep -q 'Spieldatei liegt noch in einem Suchordner'"
# t nicht lesbar: kein Backport darin möglich (ShadowMount schaut nicht hinein) - Lauf geht auf, nichts davon gesperrt als Backport
chmod 000 $BP/t
(cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/sz.txt $T > $T/aus2.txt 2>&1)
chmod 755 $BP/t
pr "t nicht lesbar: Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus2.txt"
pr "t nicht lesbar: kein eigener Backport-Eintrag für t" "! grep -q 'homebrew/backports/t' $T/aus2.txt"
# Prüfung 627: der Ordner backports selbst nicht lesbar - er bleibt gesperrt (nicht wählbar)
chmod 000 $BP
(cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/sz.txt $T > $T/aus5.txt 2>&1)
chmod 755 $BP
grep -i 'backports' $T/aus5.txt | cut -c1-160
pr "backports nicht lesbar: Lauf geht auf" "grep -q '^ENDE fehler=0' $T/aus5.txt"
pr "backports nicht lesbar: gesperrt" "grep 'homebrew/backports' $T/aus5.txt | grep -q 'nicht lesbar'"
# NEU 1.8 (Trockenlauf auf da_Chris86s PS5 10.12.2026: nach "Alles bereinigen" blieb der Backport von GTA VI liegen; "als ob ich bei Steam
# ein Spiel lösche ... aber trotzdem noch da ist"): der Backport geht mit, wenn sein Spiel ganz weggeht - einzeln und bei "Alles bereinigen".
# Spiel PPSA11111: Kachel intern, Spieldatei auf der M.2 (/mnt/ext1). Backports: intern 3 (zwei + etaHEN), M.2 1, USB-Stick 4.
# Ohne den Game Compressor (sonst ist das Spiel gesperrt - dann bleiben alle Backports, siehe oben).
rm -f "$T/w/mnt/ext1/homebrew/.Game A - PPSA11111.exfat.gc-compress.tmp"
bp() { printf "SPRACHE de\nMODELL CFI-2016\n$1" > $T/bp_$2.txt; (cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_bp $T/bp_$2.txt $T > $T/bp_$2.out 2>&1); }
bpn() { grep -c -E '(würde gelöscht|würde entfernt).*Backport: PPSA11111' $T/bp_$1.out; }
SP="M.2 – Spiel PPSA11111 (PPSA11111) - ShadowMount|Spiel PPSA11111 (PPSA11111) - ShadowMount"
SD="M.2 – Spiel PPSA11111 (PPSA11111) - Spieldatei|Spiel PPSA11111 (PPSA11111) - Spieldatei"
bp "ZEIGE\n" zeige
grep -- 'PPSA11111' $T/bp_zeige.out | cut -c1-200
pr "ohne Game Compressor: Backports weiter gesperrt (Spiel nicht gewählt)" "[ \$(grep -- 'Backport: PPSA11111' $T/bp_zeige.out | grep -c 'gesperrt') -eq 8 ]"
bp "WAEHLE TEXT $SP\nWAEHLE TEXT $SD\nZEIGE\nABLAUF AUSWAHL\nANTWORT J\nANTWORT J\n" einzeln
grep -E 'Backport: PPSA11111|^DIALOG|ANTWORT|^ENDE|FEHLT|UNBENUTZT' $T/bp_einzeln.out | cut -c1-200 | head -40
pr "einzeln: Spiel mit Spieldatei gelöscht - geht auf" "grep -q '^ENDE fehler=0' $T/bp_einzeln.out"
pr "einzeln: Backports intern und M.2 gehen mit (4), USB-Stick nicht" "[ \$(bpn einzeln) -eq 4 ]"
bp "WAEHLE TEXT $SP\nZEIGE\nABLAUF AUSWAHL\nANTWORT J\n" nurkachel
pr "nur Kachel (Spieldatei bleibt): geht auf" "grep -q '^ENDE fehler=0' $T/bp_nurkachel.out"
pr "nur Kachel (Spieldatei bleibt): kein Backport geht mit" "[ \$(bpn nurkachel) -eq 0 ]"
bp "ABLAUF KOMPLETT\nANTWORT J\nANTWORT N\nANTWORT BESTAETIGUNG\n" komplett_m2_bleibt
pr "Alles bereinigen, M.2 behalten: geht auf" "grep -q '^ENDE fehler=0' $T/bp_komplett_m2_bleibt.out"
pr "Alles bereinigen, M.2 behalten (Spieldatei bleibt): kein Backport geht mit" "[ \$(bpn komplett_m2_bleibt) -eq 0 ]"
bp "ABLAUF KOMPLETT\nANTWORT J\nANTWORT J\nANTWORT BESTAETIGUNG\n" komplett_m2_leer
grep -E 'Backport: PPSA11111|Gesperrt: |Bleibt \(gesperrt' $T/bp_komplett_m2_leer.out | cut -c1-200 | head -20
pr "Alles bereinigen, M.2 leeren: geht auf" "grep -q '^ENDE fehler=0' $T/bp_komplett_m2_leer.out"
pr "Alles bereinigen, M.2 leeren: Backports intern und M.2 gehen mit (4), USB-Stick nicht" "[ \$(bpn komplett_m2_leer) -eq 4 ]"
# echt gelöscht (ohne Simulation, Kopie des Baums): die Ordner sind wirklich weg, die auf dem USB-Stick bleiben
rm -rf $T/w_echt; cp -r $T/w $T/w_echt
printf "SPRACHE de\nMODELL CFI-2016\nWAEHLE TEXT $SP\nWAEHLE TEXT $SD\nABLAUF AUSWAHL\nANTWORT J\nANTWORT J\n" > $T/bp_echt.txt
mkdir -p $T/echt; rm -rf $T/echt/w; mv $T/w_echt $T/echt/w
(cd $T/echt; RMDA=1 FAKESM=1 timeout 120 $B/test_ablauf_bp $T/bp_echt.txt $T/echt > $T/bp_echt.out 2>&1)
pr "echt: geht auf" "grep -q '^ENDE fehler=0' $T/bp_echt.out"
pr "echt: Backports intern weg" "[ ! -e $T/echt/w/user/data/homebrew/backports/$ID ] && [ ! -e '$T/echt/w/user/data/homebrew/backports/$ID Spielname' ] && [ ! -e $T/echt/w/user/data/etaHEN/games/backports/$ID ]"
pr "echt: Backport auf der M.2 weg" "[ ! -e $T/echt/w/mnt/ext1/Backports/$ID ]"
pr "echt: Backports auf dem USB-Stick bleiben" "[ -e $T/echt/w/mnt/usb0/homebrew/backports/$ID ] && [ -e $T/echt/w/mnt/usb0/backports/$ID ]"
pr "echt: fremder Backport ZZZZ99999 bleibt" "[ -e $T/echt/w/user/data/homebrew/backports/ZZZZ99999 ]"
# Prüfung 654 - eigener Baum je Fall (Kopie von $T/w, Game Compressor schon entfernt); Lauf in $T/f_<Name>
fall() {   # fall <Name> <Szenario-Zeilen> [SIM=1|0]
  rm -rf $T/f_$1; mkdir -p $T/f_$1; cp -r $T/w $T/f_$1/w
  [ -n "$VORBER" ] && (cd $T/f_$1/w && eval "$VORBER")
  printf "SPRACHE de\nMODELL CFI-2016\n$2" > $T/f_$1/sz.txt
  (cd $T/f_$1; RMDA=1 FAKESM=1 SIM=${3:-1} timeout 120 $B/test_ablauf_bp $T/f_$1/sz.txt $T/f_$1 > $T/f_$1/aus.txt 2>&1)
}
fn() { grep -c -E '(würde gelöscht|würde entfernt|^  gelöscht).*Backport: PPSA11111' $T/f_$1/aus.txt; }
# B2: zweite Kopie des Spiels als entpackter Ordner OHNE Kennung im Namen auf der M.2 - nicht gewählt: der Backport bleibt
VORBER='mkdir -p mnt/ext1/homebrew/Kopie/sce_sys && printf "{\"titleId\":\"PPSA11111\",\"contentId\":\"EP0000-PPSA11111_00-0000000000000000\",\"localizedParameters\":{\"defaultLanguage\":\"en-US\",\"en-US\":{\"titleName\":\"Kopie\"}}}" > mnt/ext1/homebrew/Kopie/sce_sys/param.json && echo x > mnt/ext1/homebrew/Kopie/eboot.bin'
fall kopie "WAEHLE TEXT $SP\nWAEHLE TEXT $SD\nABLAUF AUSWAHL\nANTWORT J\nANTWORT J\n"
grep -i 'Kopie' $T/f_kopie/aus.txt | head -3 | cut -c1-200
pr "B2 Kopie ohne Kennung im Namen: geht auf" "grep -q '^ENDE fehler=0' $T/f_kopie/aus.txt"
pr "B2 Kopie ohne Kennung im Namen (bleibt): kein Backport geht mit" "[ \$(fn kopie) -eq 0 ]"
fall kopie_komplett "ABLAUF KOMPLETT\nANTWORT J\nANTWORT N\nANTWORT BESTAETIGUNG\n"
pr "B2 Alles bereinigen, M.2 mit der Kopie behalten: kein Backport geht mit" "grep -q '^ENDE fehler=0' $T/f_kopie_komplett/aus.txt && [ \$(fn kopie_komplett) -eq 0 ]"
# B1: Kachel, deren Spiel auf einem fehlenden Datenträger liegt ("nur die Kachel") - der Backport bleibt
VORBER='printf "/mnt/usb5/homebrew/Game A - PPSA11111.exfat" > user/app/PPSA11111/mount_img.lnk'
fall fehlt "WAEHLE TEXT Spiel PPSA11111 (PPSA11111) - ShadowMount|M.2 – Spiel PPSA11111\nABLAUF AUSWAHL\nANTWORT J\n"
grep -E 'PPSA11111\) - ShadowMount' $T/f_fehlt/aus.txt | head -2 | cut -c1-200
pr "B1 Spiel auf fehlendem Datenträger: geht auf" "grep -q '^ENDE fehler=0' $T/f_fehlt/aus.txt"
pr "B1 Spiel auf fehlendem Datenträger, nur Kachel: kein Backport geht mit" "[ \$(fn fehlt) -eq 0 ]"
# tote Kachel (Spieldatei wirklich weg): der Backport geht mit
VORBER='rm -f "mnt/ext1/homebrew/Game A - PPSA11111.exfat"'
fall tot "WAEHLE TEXT Spiel PPSA11111 (PPSA11111) - ShadowMount|M.2 – Spiel PPSA11111\nABLAUF AUSWAHL\nANTWORT J\n"
grep -E 'PPSA11111\) - ShadowMount' $T/f_tot/aus.txt | head -2 | cut -c1-200
pr "tote Kachel: geht auf" "grep -q '^ENDE fehler=0' $T/f_tot/aus.txt"
# Spieldatei weg: ShadowMount sucht auch in backports - der Backport-Ordner gilt als "Spiel vermutlich verschoben", die Kachel geht allein, der Backport bleibt (sicher)
pr "Spieldatei weg, Backport im Suchordner: kein Backport geht mit" "[ \$(fn tot) -eq 0 ]"
# B3: Datei mit der Kennung direkt in backports - der Rest-Eintrag (t, sonst, liesmich.txt) wird nie mit freigegeben (echt gelöscht)
VORBER='echo x > user/data/homebrew/backports/PPSA11111.zip'
fall rest "WAEHLE TEXT $SP\nWAEHLE TEXT $SD\nABLAUF AUSWAHL\nANTWORT J\nANTWORT J\n" 0
pr "B3 echt: geht auf" "grep -q '^ENDE fehler=0' $T/f_rest/aus.txt"
pr "B3 echt: Parkordner t, sonst und liesmich.txt bleiben" "[ -d $T/f_rest/w/user/data/homebrew/backports/t ] && [ -d $T/f_rest/w/user/data/homebrew/backports/sonst ] && [ -e $T/f_rest/w/user/data/homebrew/backports/liesmich.txt ]"
pr "B3 echt: Backport-Ordner des Spiels intern weg" "[ ! -e $T/f_rest/w/user/data/homebrew/backports/$ID ]"
# Prüfung 824 P1-1: Spiel ganz intern, Backport auch auf der M.2; "Alles bereinigen" ohne M.2, das Spiel bleibt übrig, "Noch einmal versuchen": der Backport auf der M.2 bleibt (E-0201-09)
VORBER='mv "mnt/ext1/homebrew/Game A - PPSA11111.exfat" user/data/homebrew/ && printf "/data/homebrew/Game A - PPSA11111.exfat" > user/app/PPSA11111/mount_img.lnk'
NS="Spiel PPSA11111 (PPSA11111) - ShadowMount|Spiel PPSA11111 (PPSA11111) - Spieldatei"
fall nochmal "ABLAUF KOMPLETT\\nANTWORT J\\nANTWORT N\\nANTWORT BESTAETIGUNG\\nNOCHMAL TEXT $NS\\nZEIGE\\nNOCHMAL ZWEI TEXT $NS\\nZEIGE\\nABWAEHLEN TEXT Spiel PPSA11111 (PPSA11111) - Spieldatei\\nWAEHLE TEXT Spiel PPSA11111 (PPSA11111) - Spieldatei\\nZEIGE\\nNOCHMAL TEXT $NS\\nKOMPLETT M2\\nZEIGE\\n"
Zn() { awk -v w=$2 '/^> ZEIGE/{n++; next} /^> /{if (n==w) exit} n==w' $T/f_$1/aus.txt; }
pr "Noch einmal versuchen nach \"Alles bereinigen\" ohne M.2: geht auf" "grep -q '^ENDE fehler=0' $T/f_nochmal/aus.txt"
pr "... Backports intern gehen mit, der auf der M.2 bleibt" "[ \$(Zn nochmal 1 | grep -- 'Backport: PPSA11111' | grep -c '\[x\]') -eq 3 ]"
pr "... auch beim zweiten Mal bleibt der auf der M.2 (Prüfung 825)" "[ \$(Zn nochmal 2 | grep -- 'Backport: PPSA11111' | grep -c '\[x\]') -eq 3 ]"
pr "... das Spiel selbst ab- und wieder angehakt: eigene Auswahl, auch der auf der M.2 geht mit" "[ \$(Zn nochmal 3 | grep -- 'Backport: PPSA11111' | grep -c '\[x\]') -eq 4 ]"
pr "... danach 'Alles bereinigen' mit M.2: alle Backports gehen mit (Prüfung 825)" "[ \$(Zn nochmal 4 | grep -- 'Backport: PPSA11111' | grep -c '\[x\]') -eq 4 ]"
# Spiel wieder abwählen: Backport wieder gesperrt; Abbruch an der Abschlussfrage: nichts gelöscht, Backport wieder gesperrt
VORBER=''
fall abwaehlen "WAEHLE TEXT $SP\nWAEHLE TEXT $SD\nZEIGE\nABWAEHLEN TEXT $SD\nABWAEHLEN TEXT $SP\nZEIGE\n"
Z1() { awk -v w=$2 '/^> ZEIGE/{n++; next} /^> /{if (n==w) exit} n==w' $T/f_$1/aus.txt; }
pr "abwählen: erst frei (Geht mit dem Spiel weg)" "[ \$(Z1 abwaehlen 1 | grep -- 'Backport: PPSA11111' | grep -c 'Geht mit dem Spiel weg') -ge 4 ]"
pr "abwählen: danach wieder alle gesperrt" "[ \$(Z1 abwaehlen 2 | grep -- 'Backport: PPSA11111' | grep -c 'Backport von') -eq 8 ]"
fall abbruch "ABLAUF KOMPLETT\nANTWORT J\nANTWORT J\nANTWORT nein\nZEIGE\n" 0
pr "Abbruch an der Abschlussfrage: geht auf, Backport intern noch da" "grep -q '^ENDE fehler=0' $T/f_abbruch/aus.txt && [ -d $T/f_abbruch/w/user/data/homebrew/backports/$ID ]"
pr "Abbruch: danach wieder gesperrt" "[ \$(Z1 abbruch 1 | grep -- 'Backport: PPSA11111' | grep -c 'Backport von') -eq 8 ]"
# Prüfung 655 (B4 echt): die Spieldatei lässt sich nicht löschen (Ordner schreibgeschützt) - das Spiel bleibt, sein Backport auch
VORBER='chmod 555 mnt/ext1/homebrew'
fall scheitert "WAEHLE TEXT $SP\nWAEHLE TEXT $SD\nABLAUF AUSWAHL\nANTWORT J\nANTWORT J\n" 0
chmod 755 $T/f_scheitert/w/mnt/ext1/homebrew
grep -E 'Backport: PPSA11111|Game A' $T/f_scheitert/aus.txt | grep -v '^\s*\[' | head -8 | cut -c1-200
pr "B4 echt: Spieldatei noch da (Löschen gescheitert)" "[ -e '$T/f_scheitert/w/mnt/ext1/homebrew/Game A - PPSA11111.exfat' ]"
pr "B4 echt: Backport intern bleibt (das Spiel ist noch da)" "[ -d $T/f_scheitert/w/user/data/homebrew/backports/$ID ] && grep -q 'das Spiel ist noch da' $T/f_scheitert/aus.txt"
# NEU 1.8 (#1468): ShadowMount lässt sich nicht anhalten - was ShadowMount betrifft, bleibt; das Ende sagt "kein Fehler", was zu tun ist,
# und bittet nicht ums Protokoll (echt, ohne Simulation)
VORBER=''
for sp in de en; do
  printf "SPRACHE $sp\nMODELL CFI-2016\nWAEHLE TEXT $SP\nABLAUF AUSWAHL\nANTWORT J\n" > $T/sm_$sp.txt
  rm -rf $T/sm_$sp; mkdir -p $T/sm_$sp; cp -r $T/w $T/sm_$sp/w
  (cd $T/sm_$sp; RMDA=1 FAKESM=1 STOPFAIL=1 timeout 120 $B/test_ablauf_bp $T/sm_$sp.txt $T/sm_$sp > $T/sm_$sp.out 2>&1)
done
grep -E '^FERTIG|kein Fehler|not an error|schick uns|send us the log' $T/sm_de.out $T/sm_en.out | cut -c1-260 | head -8
pr "ShadowMount nicht angehalten: geht auf" "grep -q '^ENDE fehler=0' $T/sm_de.out && grep -q '^ENDE fehler=0' $T/sm_en.out"
pr "ShadowMount nicht angehalten: Kopf sagt 'zur Sicherheit, weil ShadowMount noch aktiv war'" "grep -q 'zur Sicherheit, weil ShadowMount noch aktiv war' $T/sm_de.out && grep -q 'to be safe because ShadowMount was still active' $T/sm_en.out"
pr "ShadowMount nicht angehalten: Schluss sagt 'kein Fehler' und was zu tun ist" "grep -q 'Das ist kein Fehler: ShadowMount hat nicht rechtzeitig' $T/sm_de.out && grep -q 'This is not an error: ShadowMount did not confirm' $T/sm_en.out"
pr "ShadowMount nicht angehalten: keine Bitte ums Protokoll" "! grep -q 'schick mir das Protokoll' $T/sm_de.out && ! grep -q 'send me the log' $T/sm_en.out"
echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $F = 0 ]
