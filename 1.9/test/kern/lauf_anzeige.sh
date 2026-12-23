#!/bin/bash
# NEU 1.3 (Hintergrundbetrieb, Plan S7): die TV-App (Fassung ANZEIGE) gegen die heutige App. PC-Vorschau: die normale App läuft als
# Hintergrund (Browser-Bedienung), die TV-App verbindet sich mit ihr und zeichnet aus deren Daten. Beide bekommen dieselben Tasten; an
# denselben Stellen speichern beide ein Bild (die TV-App gibt dem Hintergrund mit einer Zeichen-Datei Bescheid). Verglichen wird Pixel für
# Pixel (test/anzeige/bild_vergleich.py) - ausgenommen nur die Versions-Pille (Bauzeit) und, wo genannt, durchlaufende bzw. wechselnde
# Hinweise (ihr Zeitpunkt ist in zwei Programmen nie gleich). Dazu: Tasten halten (pad_halten.py), Bilder/Videos an die TV-App
# (Auftrag "md"), TV-App endet, wenn der Hintergrund endet. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/anzeige; T=$HOME/ps5c-test/anzeige; mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/anzeige.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
FAIL=0; f() { echo "FAIL $*"; FAIL=$((FAIL+1)); }
cd "$KK/app" || exit 1
Q="app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $(ls $KK/kern/*.c | tr '\n' ' ') $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c"
L="-L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2)"
gcc -O1 -w -DVORSCHAU $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_hg || { echo "FAIL BAU FEHLGESCHLAGEN (Hintergrund)"; exit 1; }
gcc -O1 -w -DVORSCHAU -DANZEIGE $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_anz || { echo "FAIL BAU FEHLGESCHLAGEN (TV-App)"; exit 1; }
echo "OK   gebaut: Hintergrund und TV-App (PC-Vorschau)"
weg() { pkill -KILL -f "vorschau_[a-z]* $1\$" 2>/dev/null; sleep 0.3; }   # nur die Programme dieses Teils (letztes Argument = sein Ordner)
# ein Paar: $1 Name, $2 Umgebung des Hintergrunds, $3 Umgebung der TV-App; Skripte aus HG und AZ (bild hängt an)
bild() { AZ="${AZ}WARTE 2000\nBILD $D/anz_$1\nDATEI $D/sig_$1\nWARTE 1500\n"; HG="${HG}WARTEDATEI $D/sig_$1\nBILD $D/ref_$1\n"; }
neu() { D=$T/$1; rm -rf $D; mkdir -p $D; HG="WARTE 1000\n"; AZ="WARTE 2500\n"; }
paar() {
  W=$T/w_$1; rm -rf $W; cp -r $KK/test/ref105/root9 $W
  printf "${HG}WARTE 120000\n" > $D/hg.skript; printf "${AZ}ENDE\n" > $D/anz.skript
  ( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/hg.skript $2 timeout 300 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
  local HP=$!
  for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done   # 1.6: bis 60 s (unter Last im Gesamttest brauchte der Hintergrundteil länger als 10 s -> Seite hing, Zeitüberschreitung)
  P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
  [ -n "$P" ] || { f "$1: Hintergrund ohne Browser-Bedienung"; weg $D; return 1; }
  ( cd $D; env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de PS5C_HINTERGRUND_ADRESSE=127.0.0.1:$P VORSCHAU_SKRIPT=$D/anz.skript $3 timeout 280 $B/vorschau_anz $D > $D/anz.txt 2>&1 ); R=$?
  [ $R = 0 ] || f "$1: TV-App endete mit $R (Skript nicht durchgelaufen?)"
  [ "$4" = warten ] && wait $HP   # der Hintergrund endet mit seinem Skript (ENDE)
  weg $D; { wait $HP; } 2>/dev/null   # (ohne die Meldung "Killed" der Shell)
}
vergleich() { local o; o=$(python3 -I $KK/test/anzeige/bild_vergleich.py "$@"); local r=$?; echo "$o" | grep -v "^FAIL=" | sed "s/^OK   /OK     /"; [ $r = 0 ] || FAIL=$((FAIL+1)); }
OPT="TASTE OPTIONS\nWARTE 500\n"
t1() {
echo "== 1. Startseite, Nachschauen fertig, Auswahl, Optionen, Rückfrage, Bestätigen"
neu seiten; bild 1
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n"; bild 2
AZ="${AZ}TASTE X\nWARTESEITE liste\nWARTE 2500\n"; bild 3
AZ="${AZ}TASTE RUNTER\nTASTE RUNTER\nTASTE X\n"; bild 4
AZ="${AZ}TASTE R1\n"; bild 5
AZ="${AZ}${OPT}"; bild 6
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE L1\nTASTE DREIECK\nWARTE 500\nTASTE QUADRAT\nWARTESEITE frage\n"; bild 7
AZ="${AZ}TASTE RUNTER\nTASTE RECHTS\n"; bild 8
AZ="${AZ}TASTE X\nWARTESEITE best\nWARTE 1500\n"; bild 9
paar seiten "" ""; vergleich $D 2:1080-1380,985-1035 9:1000-1790,610-810   # 2: die Browser-Adresse rückt mit der Breite der Versions-Pille (Bauzeit)   # 9: der Hinweiskasten rollt von selbst; seit 16.12.2026 ist "Bleibt unangetastet" niedriger (Spalten stapeln für sich), der Kasten steht höher
}
t2() {
echo "== 2. Wird gelöscht und Fertig (Simulation, langsam)"
neu loeschen
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE R1\nTASTE X\nTASTE RUNTER\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE best\n"; bild 1
AZ="${AZ}HALTE X\nWARTE 2600\nLASSE X\nWARTESEITE loeschen\nWARTE 100\n"; bild 2
AZ="${AZ}WARTESEITE fertig\n"; bild 3
paar loeschen "VORSCHAU_LANGSAM=2000" ""; vergleich $D 1:1000-1790,540-810 2:840-1820,395-470   # 1: Hinweiskasten der Bestätigung rollt von selbst (wie Szene seiten Bild 9) - Gesamttest 12.12.2026 00:45: 50330 Pixel nur dort
}
t3() {
echo "== 3. Alles bereinigen (LÖSCHEN eintippen wie mit Sonys Tastatur)"
neu komplett
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE DREIECK\nWARTESEITE komplett\n"; bild 1
AZ="${AZ}TASTE RUNTER\nTASTE X\n"; bild 2
AZ="${AZ}TEXT @WORT\n"; bild 3
AZ="${AZ}TASTE DREIECK\nWARTESEITE fertig\n"; bild 4
paar komplett "" ""; vergleich $D
}
t4() {
echo "== 4. Bedienung im Browser, Protokoll, Rückmeldung (ohne Internet)"
neu tafeln
AZ="${AZ}${OPT}TASTE RUNTER\nTASTE RUNTER\nTASTE X\n"; bild 1
AZ="${AZ}TASTE KREIS\nWARTE 500\n${OPT}TASTE RUNTER\nTASTE RUNTER\nTASTE RUNTER\nTASTE QUADRAT\n"; bild 2
AZ="${AZ}TASTE HOCH\nTASTE HOCH\nTASTE HOCH\n"; bild 3
AZ="${AZ}TASTE KREIS\nWARTE 500\n${OPT}TASTE RUNTER\nTASTE RUNTER\nTASTE RUNTER\nTASTE RUNTER\nTASTE X\nWARTESEITE rm\nWARTE 2000\n"; bild 4
paar tafeln "" ""; vergleich $D
}
t5() {
echo "== 5. Bilder/Videos: Auftrag an die TV-App (md)"
# 1.5 (Rückmeldung #510): der Hintergrund wartet bis zu 15 s auf ein Lebenszeichen der TV-App, statt sofort aufzugeben - der erste Auftrag
# kommt, bevor die TV-App sich gemeldet hat, und wird trotzdem abgegeben. Ohne TV-App (nach ihrem Ende) bleibt die Aufnahme nach 15 s mit Grund.
neu medien; HG="WARTE 500\nMEDIUM /av_contents/ohne_tv.mp4\nWARTE 6000\nMEDIUM /av_contents/mit_tv.mp4\nWARTE 12000\nMEDIUM /av_contents/tv_weg.mp4\nWARTE 20000\nENDE\n"; AZ="WARTE 11000\n"
paar medien "" "VORSCHAU_MEDIEN=0" warten
grep -q "MEDIUM /av_contents/ohne_tv.mp4: r=1 e=0 " $D/hg.txt && echo "OK   TV-App meldet sich erst später (#510): wartet und gibt trotzdem ab" || f "TV-App später: $(grep ohne_tv $D/hg.txt)"
[ "$(grep -c 'Mediengalerie /av_contents/ohne_tv.mp4' $D/anz.txt)" = 1 ] || f "verspäteter Auftrag nicht genau einmal ausgeführt"
grep -q "MEDIUM /av_contents/mit_tv.mp4: r=1 e=0 " $D/hg.txt && echo "OK   mit TV-App: abgegeben, Antwort 0" || f "mit TV-App: $(grep mit_tv $D/hg.txt)"
grep -q "Mediengalerie /av_contents/mit_tv.mp4 -> 0" $D/anz.txt && echo "OK   die TV-App hat den Auftrag genau einmal ausgeführt ($(grep -c 'Mediengalerie /av_contents/mit_tv.mp4' $D/anz.txt)x)" || f "TV-App hat den Auftrag nicht ausgeführt"
[ "$(grep -c 'Mediengalerie /av_contents/mit_tv.mp4' $D/anz.txt)" = 1 ] || f "TV-App hat den Auftrag mehrfach ausgeführt"
grep -q "MEDIUM /av_contents/tv_weg.mp4: r=0 " $D/hg.txt && echo "OK   TV-App beendet: nicht mehr abgegeben" || f "TV-App beendet: $(grep tv_weg $D/hg.txt)"
}
t6() {
echo "== 6. Hintergrund endet - die TV-App endet auch"
neu ende; HG="WARTE 8000\nENDE\n"; AZ="WARTE 30000\n"
S=$(date +%s); paar ende "" ""; S=$(( $(date +%s) - S ))
grep -q "lauscht nicht mehr" $D/anz.txt && [ $S -lt 25 ] && echo "OK   TV-App endete nach dem Hintergrund (Lauf $S s)" || f "TV-App endete nicht mit dem Hintergrund (Lauf $S s)"
}
t7() {
echo "== 7. Tasten der TV-App halten (Befehl pad)"
W=$T/w_pad; rm -rf $W; cp -r $KK/test/ref105/root9 $W; printf 'WARTE 300000\n' > $T/pad.skript
( cd $T; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$T/pad.skript timeout 200 $B/vorschau_hg $T/pad > $T/pad.txt 2>&1 ) &
HP=$!
for i in $(seq 1 300); do grep -q "http://" $T/pad.txt && break; sleep 0.2; done   # 1.6: bis 60 s (siehe oben)
P=$(grep -o "http://[0-9.]*:[0-9]*" $T/pad.txt | head -1 | sed 's/.*://')
if [ -n "$P" ]; then python3 -I $KK/test/anzeige/pad_halten.py "http://127.0.0.1:$P" > $T/pad.erg 2>&1; R=$?; sed 's/^/   /;s/^   FAIL/FAIL/;s/^   OK/OK  /' $T/pad.erg | grep -v "^   FAIL=" ; [ $R = 0 ] && grep -q "FAIL=0" $T/pad.erg || FAIL=$((FAIL+1)); else f "pad: Hintergrund ohne Browser-Bedienung"; fi
weg $T/pad; { wait $HP; } 2>/dev/null
}
t8() {
echo "== 8. Touchpad (Backup) auf der Bestätigungsseite und beim Eintippen - TV-App -> Hintergrund (NEU 1.9, Prüfung 683 P2-1/P2-2/P2-4)"
local D1 D2
neu touch; D1=$D
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE R1\nTASTE X\nTASTE RUNTER\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE best\nWARTE 1500\nTASTE TOUCH\nWARTE 3000\n"; bild 1
paar touch "" ""; vergleich $D
neu touch2; D2=$D
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE DREIECK\nWARTESEITE komplett\nTASTE RUNTER\nTASTE X\nWARTE 1500\n"; bild 1
AZ="${AZ}TASTE TOUCH\nWARTE 3000\n"; bild 2
paar touch2 "" ""; vergleich $D
grep -q "Abgebrochen – nichts verändert" $D1/hg.txt && echo "OK   Touchpad auf der Bestätigung: abgebrochen wie mit ○" || f "Touchpad auf der Bestätigung: kein Abbruch im Protokoll"
grep -q "Sichern & Wiederherstellen" $D1/ref_1_texte.txt && echo "OK   ... danach ist die Tafel Sichern & Wiederherstellen offen" || f "Touchpad auf der Bestätigung: Tafel nicht offen"
grep -q "LÖSCHEN" $D2/ref_1_texte.txt && ! grep -q "Sichern & Wiederherstellen" $D2/ref_1_texte.txt && echo "OK   Eintipp-Seite erreicht (LÖSCHEN eintippen)" || f "Eintipp-Seite nicht erreicht"
grep -q "Sichern & Wiederherstellen" $D2/ref_2_texte.txt && echo "OK   Touchpad auf der Eintipp-Seite: Ablauf beendet, Tafel offen" || f "Touchpad auf der Eintipp-Seite: Tafel nicht offen"
for d in $D1 $D2; do grep -q "Gelöscht\\|gelöscht:" $d/hg.txt && f "Touchpad: im Protokoll steht etwas Gelöschtes ($d)" || echo "OK   ... nichts gelöscht"; done
}
# NEU (Tempo): die sieben Teile laufen gleichzeitig - jeder mit eigenen Programmen (eigener Port 9100-9109, eigener Ordner, nur seine
# Programme werden beendet). Ausgabe und Fehlerzahl je Teil in eine Datei, danach in fester Reihenfolge ins Protokoll.
for n in 1 2 3 4 5 6 7 8; do ( FAIL=0; t$n > $T/teil_$n.txt 2>&1; echo $FAIL > $T/teil_$n.fail ) & sleep 1; done
wait
for n in 1 2 3 4 5 6 7 8; do cat $T/teil_$n.txt; FAIL=$((FAIL + $(cat $T/teil_$n.fail 2>/dev/null || echo 1))); done
echo "ZUSAMMEN: $FAIL Fehler"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $FAIL = 0 ]
