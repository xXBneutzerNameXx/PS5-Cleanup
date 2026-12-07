#!/bin/bash
# NEU 1.6 (da_Chris86 06.12.2026 22:24: "die backports müssen sitzen je nach spiel"): /data/homebrew/backports/<Kennung> (auch t/<Kennung>)
# steht im Block seines Spiels und geht nur mit ihm; der Rest des Ordners bleibt ein eigener Eintrag; eine fremde Kennung bleibt für sich.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.6"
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
# t/<Kennung> ist Christians Parkplatz (ShadowMount wendet ihn nie an) und gehört in den Rest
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
echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $F = 0 ]
