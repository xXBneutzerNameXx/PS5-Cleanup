#!/bin/bash
# NEU 1.3 (Hintergrundbetrieb, Plan S7): die TV-App (Fassung ANZEIGE) gegen die heutige App. PC-Vorschau: die normale App läuft als
# Hintergrund (Browser-Bedienung), die TV-App verbindet sich mit ihr und zeichnet aus deren Daten. Beide bekommen dieselben Tasten; an
# denselben Stellen speichern beide ein Bild (die TV-App gibt dem Hintergrund mit einer Zeichen-Datei Bescheid). Verglichen wird Pixel für
# Pixel (test/anzeige/bild_vergleich.py) - ausgenommen nur die Versions-Pille (Bauzeit) und, wo genannt, durchlaufende bzw. wechselnde
# Hinweise (ihr Zeitpunkt ist in zwei Programmen nie gleich). Dazu: Tasten halten (pad_halten.py), Bilder/Videos an die TV-App
# (Auftrag "md"), TV-App endet, wenn der Hintergrund endet. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/anzeige; T=$HOME/ps5c-test/anzeige; mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/anzeige.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
FAIL=0; f() { echo "FAIL $*"; FAIL=$((FAIL+1)); }
cd "$KK/app" || exit 1
Q="app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $(ls $KK/kern/*.c | tr '\n' ' ') $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c"
L="-L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2)"
# ui_loesch 27.12.2026: eigener Bereich der Browser-Bedienung (9200-9219) - seit Teil 10/11 laufen elf Teile gleichzeitig, 9100-9109 reichte nicht
gcc -O1 -w -DVORSCHAU -DPORT_ERSTER=9480 -DPORT_LETZTER=9529 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_hg || { echo "FAIL BAU FEHLGESCHLAGEN (Hintergrund)"; exit 1; }
gcc -O1 -w -DVORSCHAU -DANZEIGE -DPORT_ERSTER=9480 -DPORT_LETZTER=9529 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_anz || { echo "FAIL BAU FEHLGESCHLAGEN (TV-App)"; exit 1; }
echo "OK   gebaut: Hintergrund und TV-App (PC-Vorschau)"
# F-051 (Prüfung 784 P3-2): Bilder nie verzerrt und nie über den Speicher hinaus - die echte Funktion aus zeichnen.c
sed -n '/^static SDL_Surface \*bild_verkleinert_wh(.*[^;]$/,/^}/p' teile/zeichnen.c > $B/bild_rand_fkt.h
if gcc -O1 -g -w -fsanitize=address,undefined $(pkg-config --cflags sdl2) -I$B $KK/test/kern/test_bild_rand.c $(pkg-config --libs sdl2) -o $B/test_bild_rand; then SDL_VIDEODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 $B/test_bild_rand || f "F-051: Bild verzerrt oder Lesefehler"; else f "F-051: Test nicht gebaut"; fi
weg() { pkill -KILL -f "vorschau_[a-z]* $1\$" 2>/dev/null; sleep 0.3; }   # nur die Programme dieses Teils (letztes Argument = sein Ordner)
# ein Paar: $1 Name, $2 Umgebung des Hintergrunds, $3 Umgebung der TV-App; Skripte aus HG und AZ (bild hängt an)
# NEU 2.0 (Prüfung 751 Nr. 6, wie lauf_browser_tv.sh): die TV-App drückt die nächste Taste erst, wenn der Hintergrund sein Bild hat (ok_N) - vorher fest 1,5 s
bild() { AZ="${AZ}WARTE 2000\nBILD $D/anz_$1\nDATEI $D/sig_$1\nWARTEDATEI $D/ok_$1\n"; HG="${HG}WARTEDATEI $D/sig_$1\nBILD $D/ref_$1\nDATEI $D/ok_$1\n"; }
neu() { D=$T/$1; rm -rf $D; mkdir -p $D; HG="WARTE 1000\n"; AZ="WARTE 2500\n"; }
paar() {
  W=$T/w_$1; rm -rf $W; cp -r ${PAAR_BAUM:-$KK/test/ref105/root9} $W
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
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE L1\nTASTE L1\nTASTE R1\nWARTE 500\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE frage\n"; bild 7   # 2.0 (27.12.2026, E-2712-14): Testmodus aus, L1 L1 R1 = immer Medien, 4. Kachel = "homebrew/anderes.txt" (Programm ohne Kachel, M.2), ✕ öffnet sie, ✕ hakt ihre Zeile direkt an -> □ Rückfrage "Außerhalb der internen SSD"
AZ="${AZ}TASTE RUNTER\nTASTE RECHTS\n"; bild 8
AZ="${AZ}TASTE X\nWARTESEITE best\nWARTE 1500\n"; bild 9
paar seiten "" ""; vergleich $D 2:1080-1380,985-1035 4:100-560,520-880 5:100-270,425-455 6:100-270,425-455 9:1000-1790,610-810   # 5/6 (ui_loesch 27.12.2026, F9): langer Name der markierten Kachel läuft durch (Zeitpunkt in zwei Programmen nie gleich)   # 4: der Erklärtext der Info-Karte läuft von selbst durch (2.0, geöffnete Kachel)   # 2: die Browser-Adresse rückt mit der Breite der Versions-Pille (Bauzeit)   # 9: der Hinweiskasten rollt von selbst; seit 16.12.2026 ist "Bleibt unangetastet" niedriger (Spalten stapeln für sich), der Kasten steht höher
}
t2() {
echo "== 2. Wird gelöscht und Fertig (Simulation, langsam)"
neu loeschen
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE frage\nWARTE 800\nTASTE RECHTS\nTASTE X\nWARTESEITE best\n"; bild 1   # 2.0 (Kacheln, 26.12.2026): der angehakte M.2-Eintrag bringt erst die Rückfrage "Außerhalb der internen SSD" (frage) - → Weiter, ✕
# 30.12.2026: ✕ halten, bis "Wird gelöscht" da ist, statt fest 2,6 s - unter Last (60 Paare zugleich) kam der Druck beim Hintergrund später an als das Loslassen, dann war es zu kurz gehalten (de/ru/pl, Testbau 89 und 94)
AZ="${AZ}HALTE X\nWARTESEITE loeschen\nLASSE X\nWARTE 100\n"; bild 2
AZ="${AZ}WARTESEITE fertig\n"; bild 3
paar loeschen "VORSCHAU_LANGSAM=2000" ""; vergleich $D 1:1000-1790,540-810 2:840-1820,395-470   # 1: Hinweiskasten der Bestätigung rollt von selbst (wie Szene seiten Bild 9) - Gesamttest 12.12.2026 00:45: 50330 Pixel nur dort
echo "== 2b. Auf- und Zuklappen in der geöffneten Kachel (E-2712-17): zu, auf, im Teil, wieder zu"
neu klapp
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE X\nWARTE 1500\n"; bild 1   # 1. Kachel = Altes Spiel (Spiel, Update, Zusatzinhalt)
AZ="${AZ}TASTE RECHTS\nWARTE 800\n"; bild 2
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 800\n"; bild 3
AZ="${AZ}TASTE LINKS\nWARTE 800\n"; bild 4
paar klapp "" ""; vergleich $D 1:100-560,520-880 2:100-560,520-880 3:100-560,520-880 4:100-560,520-880   # der Erklärtext der Info-Karte läuft von selbst durch (wie seiten 4)
}
t3() {
echo "== 3. Alles bereinigen (LÖSCHEN eintippen wie mit Sonys Tastatur)"
neu komplett
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE DREIECK\nWARTESEITE komplett\n"; bild 1
AZ="${AZ}TASTE RUNTER\nTASTE X\n"; bild 2
AZ="${AZ}TEXT @WORT\n"; bild 3
AZ="${AZ}TASTE DREIECK\nWARTESEITE fertig\n"; bild 4
paar komplett "" ""; vergleich $D 4:100-1230,740-950   # der Hinweiskasten der Ergebnisseite rollt von selbst, sobald sein Text länger ist als der Kasten (wie Szene seiten Bild 9) - Gesamttest 126, 1.1.2027: 64353 Pixel nur dort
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
echo "== 5b. TV-App schläft, während der Hintergrund neu startet - danach holt sie seine Aufträge ab"
# Konsole .43, 28.12.2026 18:17: die TV-App (seit 17:21 offen, 12 Aufnahmen gelöscht) lag hinter einem Spiel, der Hintergrund war seit 18:08 ein neuer. Er zählte
# seine Aufträge wieder ab 1 - die TV-App hielt sie für schon erledigt, jede der 8 Aufnahmen blieb nach 15 s stehen ("hat den Auftrag nicht abgeholt")
neu wechsel; W=$T/w_wechsel; rm -rf $W; cp -r $KK/test/ref105/root9 $W; local H1 H2 A1 i
printf 'WARTE 2000\nMEDIUM /av_contents/a1.mp4\nWARTE 12000\nMEDIUM /av_contents/a2.mp4\nWARTE 2000\nMEDIUM /av_contents/a3.mp4\nWARTE 3000\nENDE\n' > $D/hg1.skript
printf 'WARTE 1000\nMEDIUM /av_contents/b1.mp4\nWARTE 17000\nMEDIUM /av_contents/b2.mp4\nWARTE 17000\nENDE\n' > $D/hg2.skript; printf 'WARTE 170000\nENDE\n' > $D/anz.skript
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_PORT=9231 VORSCHAU_SKRIPT=$D/hg1.skript timeout 150 $B/vorschau_hg $D > $D/hg1.txt 2>&1 ) & H1=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg1.txt 2>/dev/null && break; sleep 0.2; done
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de PS5C_HINTERGRUND_ADRESSE=127.0.0.1:9231 VORSCHAU_MEDIEN=0 VORSCHAU_SKRIPT=$D/anz.skript timeout 170 $B/vorschau_anz $D > $D/anz.txt 2>&1 ) & A1=$!
for i in $(seq 1 400); do grep -q "MEDIUM /av_contents/a3.mp4" $D/hg1.txt && break; sleep 0.2; done
pkill -STOP -f "vorschau_anz $D\$"; wait $H1   # wie auf der PS5: hinter einem Spiel steht die TV-App still
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_PORT=9231 VORSCHAU_SKRIPT=$D/hg2.skript timeout 150 $B/vorschau_hg $D > $D/hg2.txt 2>&1 ) & H2=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg2.txt 2>/dev/null && break; sleep 0.2; done
pkill -CONT -f "vorschau_anz $D\$"; wait $H2
[ "$(grep -c "MEDIUM /av_contents/a[123].mp4: r=1 e=0 " $D/hg1.txt)" = 3 ] && echo "OK   erster Hintergrund: 3 Aufträge abgeholt" || f "5b erster Hintergrund: $(grep MEDIUM $D/hg1.txt | tr '\n' ' ')"
[ "$(grep -c "MEDIUM /av_contents/b[12].mp4: r=1 e=0 " $D/hg2.txt)" = 2 ] && echo "OK   neuer Hintergrund: dieselbe TV-App holt seine Aufträge ab" || f "5b neuer Hintergrund: $(grep MEDIUM $D/hg2.txt | tr '\n' ' ')"
weg $D; { wait $A1; } 2>/dev/null
echo "== 5d. Viele Aufnahmen hintereinander (F-146): jeder Auftrag läuft genau einmal - auch wenn die TV-App mittendrin neu startet"
neu direkt; W=$T/w_direkt; rm -rf $W; cp -r $KK/test/ref105/root9 $W; local A2
printf 'WARTE 6000\nMEDIUM /av_contents/d1.mp4\nWARTE 700\nMEDIUM /av_contents/d2.mp4\nWARTE 700\nMEDIUM /av_contents/d3.mp4\nWARTE 700\nMEDIUM /av_contents/d4.mp4\nWARTE 900\nMEDIUM /av_contents/d5.mp4\nWARTE 15000\nMEDIUM /av_contents/d6.mp4\nWARTE 700\nMEDIUM /av_contents/d7.mp4\nWARTE 3000\nENDE\n' > $D/hg1.skript; printf 'WARTE 170000\nENDE\n' > $D/anz.skript
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_PORT=9235 VORSCHAU_SKRIPT=$D/hg1.skript timeout 150 $B/vorschau_hg $D > $D/hg1.txt 2>&1 ) & H1=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg1.txt 2>/dev/null && break; sleep 0.2; done
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de PS5C_HINTERGRUND_ADRESSE=127.0.0.1:9235 VORSCHAU_MEDIEN=0 VORSCHAU_SKRIPT=$D/anz.skript timeout 170 $B/vorschau_anz $D > $D/anz.txt 2>&1 ) & A1=$!
for i in $(seq 1 400); do grep -q "MEDIUM /av_contents/d4.mp4" $D/hg1.txt && break; sleep 0.05; done
pkill -KILL -f "vorschau_anz $D\$"; mv $D/anz.txt $D/anz_a.txt   # abgestürzt, bevor d5 kommt; gleich danach ist eine neue da
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de PS5C_HINTERGRUND_ADRESSE=127.0.0.1:9235 VORSCHAU_MEDIEN=0 VORSCHAU_SKRIPT=$D/anz.skript timeout 170 $B/vorschau_anz $D > $D/anz_b.txt 2>&1 ) & A2=$!
wait $H1
[ "$(grep -c "MEDIUM /av_contents/d[1-7].mp4: r=1 e=0 " $D/hg1.txt)" = 7 ] && echo "OK   alle 7 Aufträge erledigt" || f "5d: $(grep MEDIUM $D/hg1.txt | tr '\n' ' ')"
MS=$(grep "^MD fertig .*/d[2347].mp4" $D/hg1.txt | awk '{print $3}' | sort -n | head -2 | tail -1); [ "${MS:-9999}" -le 2000 ] && echo "OK   Übergabe (nur gemessen, im Gesamttest unter Last; allein 50 bis 70 ms): $(grep "^MD fertig" $D/hg1.txt | awk '{print $3}' | tr '\n' ' ')ms" || f "5d Übergabe zu langsam: $(grep "^MD fertig" $D/hg1.txt | tr '\n' ' ')"
for i in 1 2 3 4 5 6 7; do [ "$(cat $D/anz_a.txt $D/anz_b.txt | grep -c "Mediengalerie /av_contents/d$i.mp4")" = 1 ] || f "5d Auftrag d$i lief $(cat $D/anz_a.txt $D/anz_b.txt | grep -c "Mediengalerie /av_contents/d$i.mp4")-mal"; done
weg $D; { wait $A1 $A2; } 2>/dev/null
echo "== 5c. Neuer Hintergrund, sein erster Stand kommt spät: bis dahin schickt die TV-App nichts in seinem Namen (Prüfung 771 P2-1)"
# die TV-App zeigte bis zu 8 s die alte Seite, nahm Tasten an und schickte sie mit dem neuen Schlüssel und den alten Nummern - ein Haken oder eine Bestätigung konnte
# damit im neuen Hintergrund etwas anderes treffen
neu wechsel2; local PX
for i in 1 2; do W=$T/w_wechsel2_$i; rm -rf $W; cp -r $KK/test/ref105/root9 $W; printf 'WARTE 170000\nENDE\n' > $D/hg$i.skript
  ( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_PORT=923$((i+1)) VORSCHAU_SKRIPT=$D/hg$i.skript timeout 150 $B/vorschau_hg $D > $D/hg$i.txt 2>&1 ) & done
for i in $(seq 1 300); do grep -q "http://" $D/hg1.txt 2>/dev/null && grep -q "http://" $D/hg2.txt 2>/dev/null && break; sleep 0.2; done
python3 -I $KK/test/anzeige/wechsel_proxy.py 9234 9232 9233 $D/signal $D/proxy.txt > $D/proxy.aus 2>&1 & PX=$!
for i in $(seq 1 50); do grep -q bereit $D/proxy.aus && break; sleep 0.1; done
printf "WARTESEITE start\nWARTE 3000\nTASTE OPTIONS\nWARTE 700\nTASTE KREIS\nWARTE 700\nDATEI $D/signal\nWARTE 1200\nHALTE X\nWARTE 300\nLASSE X\nWARTE 6000\nHALTE OPTIONS\nWARTE 200\nLASSE OPTIONS\nWARTE 1500\nENDE\n" > $D/anz.skript
( cd $D; env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de PS5C_HINTERGRUND_ADRESSE=127.0.0.1:9234 VORSCHAU_SKRIPT=$D/anz.skript timeout 100 $B/vorschau_anz $D > $D/anz.txt 2>&1 )
grep -q "^STAND2" $D/proxy.txt && grep -q "^BEFEHL k1 eins 200 .*pad" $D/proxy.txt || f "5c: Wechsel nicht zustande gekommen ($(tail -3 $D/proxy.txt | tr '\n' ' '))"
grep -q "^BEFEHL k2 vor" $D/proxy.txt && f "5c: Befehl an den neuen Hintergrund, bevor sein Stand da war: $(grep '^BEFEHL k2 vor' $D/proxy.txt | head -2 | tr '\n' ' ')" || echo "OK   bis zum ersten Stand kein Befehl mit dem neuen Schlüssel"
grep -q "^BEFEHL k2 nach 200 .*pad" $D/proxy.txt && echo "OK   danach gelten die Tasten wieder" || f "5c: nach dem ersten Stand kommt keine Taste an ($(tail -3 $D/proxy.txt | tr '\n' ' '))"
grep "^BEFEHL.*pad\|^STAND2" $D/proxy.txt | cut -c1-90 | sed 's/^/     /'
kill $PX 2>/dev/null; weg $D; { wait; } 2>/dev/null
}
t6() {
echo "== 6. Hintergrund endet - die TV-App endet auch"
neu ende; HG="WARTE 8000\nENDE\n"; AZ="WARTE 60000\n"   # 28.12.: 60 s und Grenze 50 s - unter voller Last dauerte allein der Start länger; endet sie von selbst, sind es immer über 60 s
# 28.12.: eigener Port - unter Last startete ein anderer Teil erst, als dieser Hintergrund schon beendet war, bekam dessen Port, und die TV-App verband sich mit ihm
S=$(date +%s); paar ende "VORSCHAU_PORT=9230" ""; S=$(( $(date +%s) - S ))
grep -q "127.0.0.1:9230\|:9230" $D/hg.txt || f "6: Hintergrund nicht auf dem eigenen Port"
grep -q "lauscht nicht mehr" $D/anz.txt && [ $S -lt 50 ] && echo "OK   TV-App endete nach dem Hintergrund (Lauf $S s)" || f "TV-App endete nicht mit dem Hintergrund (Lauf $S s)"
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
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE frage\nWARTE 800\nTASTE RECHTS\nTASTE X\nWARTESEITE best\nWARTE 1500\nTASTE TOUCH\nWARTE 3000\n"; bild 1   # 2.0 (Kacheln, 26.12.2026): der angehakte M.2-Eintrag bringt erst die Rückfrage "Außerhalb der internen SSD" (frage) - → Weiter, ✕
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
t9() {
echo "== 9. △ in der geöffneten Kachel (Prüfung 748 P2-1/P3-14): △ = ganzes Spiel an, △ noch einmal = wieder ab"
# root9, Spiele größte zuerst: die 5. Kachel ist ASTRO PLAYROOM (PPSA01326: nur das Spiel - Spielstände und Trophäen stehen seit der Entscheidung
# da_Chris86 26.12.2026 22:43 unter Weiteres; dass einzeln Angehaktes bei △ bleibt, prüft test_kachel_befehle.py über die Browser-Befehle)
neu drei
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE DREIECK\nWARTE 800\n"; bild 1
AZ="${AZ}TASTE DREIECK\nWARTE 800\n"; bild 2
paar drei "" ""; vergleich $D 1:100-560,520-880 2:100-560,520-880   # der Erklärtext der Info-Karte läuft von selbst durch (wie Szene 1 Bild 4)
grep -q "ASTRO PLAYROOM" $D/ref_1_texte.txt && grep -q "1 von 1 gewählt" $D/ref_1_texte.txt && echo "OK   △: das Spiel angehakt (1 von 1 gewählt)" || f "△ in der Kachel: nicht \"1 von 1 gewählt\" ($(grep -o '[0-9] von [0-9] gewählt' $D/ref_1_texte.txt | head -1))"
grep -q "0 von 1 gewählt" $D/ref_2_texte.txt && echo "OK   △ noch einmal: das Spiel wieder ab (0 von 1 gewählt)" || f "△ noch einmal: nicht \"0 von 1 gewählt\" ($(grep -o '[0-9] von [0-9] gewählt' $D/ref_2_texte.txt | head -1))"
}
t10() {
echo "== 10. ui_loesch 27.12.2026: Alle an/aus wie 1.9 (USB-App-Teile), △ in der Kachel, Zeile Spiel/App aufklappen, Fenster der Zeilen (TB1)"
# Testbaum wie lauf_auswahl.sh (root9 + zuordnung_baum.py: Programme mit Teilen auf dem USB-Laufwerk) und 450 weitere Screenshots von "Echtes
# Spiel" (PPSA55555) - so hat das Raster der Aufnahmen mehr als 400 Kacheln (fern_tv.h schickte vorher nur die ersten 400)
local D=$T/kb10 W=$T/kb10/w; rm -rf $D; mkdir -p $D; cp -r $KK/test/ref105/root9 $W
python3 -I $KK/test/kern/zuordnung_baum.py $W > $D/baum.txt 2>&1 || { f "10: Testbaum (zuordnung_baum.py)"; return; }
# App mit Kachel und Daten auf dem USB-Laufwerk (wie lauf_bloecke.sh: Orbit Store ORBT71006, /mnt/usb0/orbit-store geht mit dem Block mit)
mkdir -p $W/user/app/ORBT71006/sce_sys $W/user/appmeta/ORBT71006 $W/system_data/priv/appmeta/ORBT71006 $W/user/data/orbit-store $W/mnt/usb0/orbit-store
printf '{"titleId":"ORBT71006","applicationCategoryType":65536,"deeplinkUri":"http://127.0.0.1:12801","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"Orbit Store"}}}' > $W/user/appmeta/ORBT71006/param.json
echo x > $W/user/app/ORBT71006/eboot.bin; echo inhalt > $W/user/data/orbit-store/datei.txt; echo c > $W/mnt/usb0/orbit-store/cache.dat; echo elf > $W/mnt/usb0/orbit_store_v1.2.elf
local A=$W/user/av_contents/photo/NPXS40087/PPSA55555/03b
for i in $(seq -w 1 450); do cp $A/2026_a.jxr $A/2026_n$i.jxr; cp $A/2026_a.meta $A/2026_n$i.meta; done
# E-2712-22 (27.12.2026): alle vier Arten - dazu ein zweites eigenes Video, je zwei Trophäen-Bilder und -Videos (Begleitdatei .ext), je eines davon
# mit Vorschaubild, und ein Vorschaubild ohne Aufnahme (Reste)
local AV=$W/user/av_contents SP=NPXS40087/PPSA55555 q
mkdir -p $AV/photo/$SP/05a $AV/video/$SP/5bc $AV/thumbnails/photo/$SP/05a $AV/thumbnails/video/$SP/5bc
cp $AV/video/$SP/1cd/y.mp4 $AV/video/$SP/1cd/y2.mp4
for q in t1 t2; do cp $A/2026_a.jxr $AV/photo/$SP/05a/$q.jxr; echo x > $AV/photo/$SP/05a/$q.ext; cp $AV/video/$SP/1cd/y.mp4 $AV/video/$SP/5bc/v$q.mp4; echo x > $AV/video/$SP/5bc/v$q.ext; done
cp $AV/thumbnails/photo/$SP/03b/2026_a.jxr.jxr $AV/thumbnails/photo/$SP/05a/t1.jxr.jxr; cp $AV/thumbnails/video/NPXS40087/PPSA12121/1cd/z.mp4.jpeg $AV/thumbnails/video/$SP/5bc/vt1.mp4.jpeg
echo x > $AV/thumbnails/photo/$SP/03b/weg.jxr.jxr
# Prüfung 761: P2-1 Spiel mit einer unbekannten Datei im Aufnahme-Ordner = EIN Eintrag für alle Aufnahmen (wie 1.9); P3-2 Aufnahmen aus dem Systemmenü (Weiteres, ohne Überschriften)
local SG=NPXS40087/CUSA00777 SY=NPXS40087/NPXS40140; mkdir -p $AV/photo/$SG/07a $AV/video/$SG/07b $AV/photo/$SY/08a $AV/video/$SY/08b
cp $A/2026_a.jxr $AV/photo/$SG/07a/s1.jxr; cp $A/2026_a.jxr $AV/photo/$SG/07a/s2.jxr; cp $AV/video/$SP/1cd/y.mp4 $AV/video/$SG/07b/v1.mp4; echo x > $AV/photo/$SG/07a/notiz.unbekannt
for q in m1 m2; do cp $A/2026_a.jxr $AV/photo/$SY/08a/$q.jxr; done; for q in m3 m4; do cp $A/2026_a.jxr $AV/photo/$SY/08a/$q.jxr; echo x > $AV/photo/$SY/08a/$q.ext; done
printf 'WARTE 300000\n' > $D/skript.txt
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu timeout 280 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
local HP=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
local P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
if [ -z "$P" ]; then f "10: Hintergrund ohne Browser-Bedienung"; else
  python3 -I $KK/test/kern/test_kachel_befehle.py --alle19 "http://127.0.0.1:$P" > $D/erg.txt 2>&1; R=$?
  sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
weg $D; { wait $HP; } 2>/dev/null
}
t13() {
echo "== 13. E-2712-18/19: Kachel des Payload Managers (Downloads, selbst Hochgeladenes) und des USB-Sticks"
local D=$T/kb13 W=$T/kb13/w; rm -rf $D; mkdir -p $W
python3 -I $KK/test/kern/echt43_baum.py $W > $D/baum.txt 2>&1 && python3 -I $KK/test/kern/paket27_baum.py $W >> $D/baum.txt 2>&1 || { f "13: Testbaum"; return; }
# Prüfung 761 P3-3: eine Aufnahme ganz ohne Vorschaubild, und das Spiel hat kein Kachelbild
cp $W/user/av_contents/photo/NPXS40087/PPSA38500/073/20261226_193437_00850394.jxr $W/user/av_contents/photo/NPXS40087/PPSA38500/073/20261226_200000_00000001.jxr
rm -f $W/user/appmeta/PPSA38500/icon0.png $W/system_data/priv/appmeta/PPSA38500/icon0.png $W/user/app/PPSA38500/sce_sys/icon0.png $W/user/appmeta/push_resource/PPSA38500/icon0.png
printf 'WARTE 300000\n' > $D/skript.txt
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu timeout 200 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
local HP=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
local P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
if [ -z "$P" ]; then f "13: Hintergrund ohne Browser-Bedienung"; else
  python3 -I $KK/test/kern/test_kachel_befehle.py --pm "http://127.0.0.1:$P" > $D/erg.txt 2>&1; R=$?
  sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
weg $D; { wait $HP; } 2>/dev/null
}
t15() {
echo "== 15. F-041 (da_Chris86 29.12.2026, .44): Raster mit mehr als acht Aufnahmen - alle Bilder da, keins flackert"
neu raster15; local M=$D W15=$T/raster15_baum; rm -rf $W15; cp -r $KK/test/ref105/root9 $W15
python3 -I $KK/test/anzeige/raster_bilder.py anlegen $W15 25 || { f "15: Testbaum"; return; }
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE X\nWARTE 800\n"; bild 1
AZ="${AZ}TASTE RUNTER\nTASTE RUNTER\nTASTE X\nWARTE 6000\n"; bild 2; AZ="${AZ}TASTE RECHTS\nWARTE 700\n"; bild 3; AZ="${AZ}TASTE LINKS\nWARTE 300\n"; bild 4
PAAR_BAUM=$W15 paar raster15 "" ""; D=$M
grep -q "Bilder (" $D/ref_2_texte.txt && echo "OK   Raster offen" || f "15: Raster nicht offen ($(head -c 200 $D/ref_2_texte.txt | tr '\n' ' '))"
python3 -I $KK/test/anzeige/raster_bilder.py zaehlen 20 $D/anz_2 $D/anz_3 $D/anz_4 $D/ref_2 $D/ref_3 $D/ref_4 > $D/erg15.txt 2>&1; R=$?; cat $D/erg15.txt; [ $R = 0 ] || FAIL=$((FAIL+1))
}
t11() {
echo "== 11. Szene △ Übersicht → □ → Rückfrage, mit Tasten (Prüfbericht v2_tests T5)"
neu drei_q
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE DREIECK\nWARTE 1000\n"; bild 1   # Testmodus aus wie Teil 2 (Optionen ↓ ✕), dann △
AZ="${AZ}TASTE QUADRAT\nWARTE 2500\n"; bild 2
paar drei_q "" ""; vergleich $D 2:1000-1790,540-810   # 2: Hinweiskasten der Rückfrage/Bestätigung rollt von selbst (wie Szene seiten Bild 9)
grep -q "ausgewählt" $D/ref_1_texte.txt && ! grep -q "Nichts ausgewählt" $D/ref_1_texte.txt && echo "OK   △ Übersicht: etwas ausgewählt" || f "△ Übersicht: nichts ausgewählt"
grep -q -E "Außerhalb der internen SSD|Das wird gelöscht" $D/ref_2_texte.txt && echo "OK   □: Rückfrage bzw. Bestätigung erreicht" || f "□ nach △: weder Rückfrage noch Bestätigung ($(head -c 200 $D/ref_2_texte.txt | tr '\n' ' '))"
}
t12() {
echo "== 12. App über das PS-Menü geschlossen (da_Chris86 27.12.2026 10:46): von vorn, bleibt sie zu -> PS5 Cleanup beendet sich"
local D=$T/zu12; rm -rf $D; mkdir -p $D; cp -r $KK/test/ref105/root9 $D/w; printf 'WARTE 300000\n' > $D/skript.txt; echo 0 > $D/app
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$D/w VORSCHAU_SKRIPT=$D/skript.txt VORSCHAU_APP_PROZESS=$D/app VORSCHAU_APP_ZU_MS=4000 RMDA=1 timeout 200 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
local HP=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
local P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
if [ -z "$P" ]; then f "12: Hintergrund ohne Browser-Bedienung"; else
  python3 -I $KK/test/kern/test_app_zu.py $D/app "http://127.0.0.1:$P" > $D/erg.txt 2>&1; R=$?
  sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
weg $D; { wait $HP; } 2>/dev/null
}
t14() {
echo "== 14. da_Chris86 28.12.2026: Bild beim Zurückholen, Hinweis auf ein offenes Spiel, Bilder auf der Ergebnisseite"
local D=$T/bo14 W=$T/bo14/w; rm -rf $D; mkdir -p $W
python3 -I $KK/test/kern/echt43_baum.py $W > $D/baum.txt 2>&1 && python3 -I $KK/test/kern/test_bilder_offen.py sicherung $W >> $D/baum.txt 2>&1 || { f "14: Testbaum"; return; }
mkdir -p $W/mnt/usb0/Annaleinordner/savestates $W/mnt/usb0/PS5-Cleanup-Sicherung_Heinzelname; echo s > $W/mnt/usb0/Annaleinordner/savestates/a.st; echo s > $W/mnt/usb0/PS5-Cleanup-Sicherung_Heinzelname/x.bin   # Prüfung 822 P3-2
printf 'WARTE 300000\n' > $D/skript.txt
( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu SICH_OHNE_BESITZER=1 LAEUFT=PPSA38500 VORSCHAU_MMS=$W/mms VORSCHAU_NETZ=1 VORSCHAU_SENDEN_DATEI=$D/gesendet.txt timeout 200 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
local HP=$!
for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
local P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
if [ -z "$P" ]; then f "14: Hintergrund ohne Browser-Bedienung"; else
  python3 -I $KK/test/kern/test_bilder_offen.py "http://127.0.0.1:$P" > $D/erg.txt 2>&1; R=$?
  sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1))
  # F-079: Fundliste im Protokoll - je Spiel eine Zeile Aufnahmen mit Anzahl, ohne Datum, Uhrzeit und Dateiname
  awk '/^FUNDLISTE =====/{s=""} /^FUNDLISTE /{s=s $0 "\n"} END{printf "%s",s}' $D/hg.txt | grep "av_contents" > $D/fl.txt   # die letzte Liste
  if [ $(grep -c "PPSA38500" $D/fl.txt) = 1 ] && grep -q "Aufnahmen von Grand Theft Auto VI (PPSA38500): [0-9]* Screenshots.* · /user/av_contents/[a-z]*/NPXS40087/PPSA38500 (+[0-9]*)" $D/fl.txt && ! grep -qE "[0-9]{2}:[0-9]{2}|20[0-9]{6}|\[Zeit\]" $D/fl.txt
  then echo "OK   F-079: Fundliste nennt Aufnahmen je Spiel in einer Zeile ($(wc -l < $D/fl.txt) Spiele)"; sed 's/^FUNDLISTE/INFO/' $D/fl.txt; else f "14: F-079 Fundliste: $(head -c 600 $D/fl.txt)"; fi
  python3 -I - $D/gesendet.txt <<'EOP' || FAIL=$((FAIL+1))
import sys, urllib.parse as u
try: p = u.parse_qs(open(sys.argv[1], encoding='utf-8').read().split('\n', 1)[1])['protokoll'][0].split('\n')
except Exception as e: print("FAIL F-080: nichts gesendet (%r)" % e); sys.exit(1)
i = next((n for n, z in enumerate(p) if z.startswith("===== Funde (")), -1); n = int(p[i].split("(")[1].split(")")[0]) if i >= 0 else 0
z = [q for q in p[i:] if q.startswith("  [")]; a = [q for q in z if "Aufnahmen von" in q]
import re; an = sum(int(x) for q in a for x in re.findall(r"(\d+) (?:Screenshots?|Videos?)\b", q)) + sum("Rest-Datei" in q for q in a)
ok = p[0].startswith("Fassung: ") and i > 0 and len(z) - len(a) + an == n and not any("gekürzt" in q for q in p)
print("%s F-080: Rückmeldung mit ganzem Protokoll (%d Zeilen, %d Einträge, davon %d Aufnahmen in %d Zeilen; erste Zeile %r)" % ("OK  " if ok else "FAIL", len(p), n, an, len(a), p[0][:40]))
sys.exit(not ok)
EOP
  # Prüfung 822 P3-2: eigene Ordner auf dem USB-Laufwerk sind mit Spielständen darin seit F-138 rot - ihr Name steht trotzdem nie im Protokoll oder in der Rückmeldung
  awk '/^FUNDLISTE =====/{s=""} /^FUNDLISTE /{s=s $0 "\n"} END{printf "%s",s}' $D/hg.txt | grep "/mnt/usb0/" > $D/fu.txt
  if [ $(grep -c "\[eigener Ordner oder eigene Datei\] · .* · /mnt/usb0/\[…\]" $D/fu.txt) -ge 2 ] && ! grep -aqi "Annalein\|Heinzelname" $D/fu.txt && ! python3 -I -c "import sys, urllib.parse as u; t = u.unquote_plus(open(sys.argv[1], encoding='utf-8').read()).lower(); sys.exit(not ('annalein' in t or 'heinzelname' in t))" $D/gesendet.txt && ! grep -a "^PROT\|^LOG\|^FUNDLISTE" $D/hg.txt | grep -qi "Annalein\|Heinzelname"
  then echo "OK   822 P3-2: eigene Ordner vom USB-Laufwerk ohne Namen in Protokoll und Rückmeldung"; sed 's/^FUNDLISTE/INFO/' $D/fu.txt; else f "14: 822 P3-2 eigener Ordnername im Protokoll: $(head -c 700 $D/fu.txt)"; fi
  grep -qE "^FUNDLISTE   \[x 1/[0-9]+\] Aufnahmen von Grand Theft Auto VI" $D/hg.txt && echo "OK   F-079: eine von mehreren gewählt steht als [x 1/n] da" || f "14: F-079 teilweise gewählt: $(grep -a 'Theft Auto VI' $D/hg.txt | grep FUNDLISTE | head -c 500)"; fi
weg $D; { wait $HP; } 2>/dev/null
}
t16() {
echo "== 16. E-3012-02: Eigenbau sagt es selbst und schickt keine Rückmeldung; unsere Fassung wie bisher"
if [ -f "$KK/app/siegel.h" ]; then
  [ "$(sed -n 's/^#define SIEGEL_VERSION "\(.*\)"$/\1/p' $KK/app/siegel.h)" = "$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' $KK/app/app.c | head -1)" ] && echo "OK   siegel.h passt zur Version" || f "16: siegel.h gehört zu einer anderen Version (VERSION_HAUPT geändert?)"
  grep -q '^siegel.h export-ignore' "$KK/app/.gitattributes" && echo "OK   siegel.h bleibt beim Veröffentlichen draußen" || f "16: app/.gitattributes fehlt - siegel.h ginge mit auf GitHub"
fi
local A D W HP P R
for A in echt eigen; do
  [ $A = echt ] && [ ! -f "$KK/app/siegel.h" ] && { echo "INFO ohne siegel.h gebaut (Eigenbau)"; continue; }
  D=$T/eb_$A; W=$D/w; rm -rf $D; mkdir -p $W; python3 -I $KK/test/kern/echt43_baum.py $W > $D/baum.txt 2>&1
  printf "WARTE 3000\nBILD $D/start\nWARTE 300000\n" > $D/skript.txt
  ( cd $D; [ $A = eigen ] && export VORSCHAU_EIGENBAU=1; exec env VORSCHAU_NETZ=1 VORSCHAU_SENDEN_DATEI=$D/gesendet.txt SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu timeout 200 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
  HP=$!
  for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
  P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
  if [ -z "$P" ]; then f "16: Hintergrund ohne Browser-Bedienung ($A)"; else
    VORSCHAU_SENDEN_DATEI=$D/gesendet.txt python3 -I $KK/test/kern/test_eigenbau.py $A "http://127.0.0.1:$P" $D/start_texte.txt > $D/erg.txt 2>&1; R=$?
    sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
  weg $D; { wait $HP; } 2>/dev/null
done
}
t17() {
echo "== 17. Regeln für die ganze Liste (E-3012-04): zufällige Reste an den festen Stellen, jede Kachel in allen Reitern"
local n; for n in ${REGELN_WERTE:-0 1 2 3 4 5 6 7 8 9}; do ( FAIL=0; t17_eins $n > $T/regeln_$n.txt 2>&1; echo $FAIL > $T/regeln_$n.fail ) & sleep 0.3; done; wait
for n in ${REGELN_WERTE:-0 1 2 3 4 5 6 7 8 9}; do cat $T/regeln_$n.txt; FAIL=$((FAIL + $(cat $T/regeln_$n.fail 2>/dev/null || echo 1))); done
}
t17_eins() {
local n=$1 D=$T/regeln$1 W=$T/regeln$1/w HP P R i; rm -rf $D; mkdir -p $W   # gerade: Nachbau der .43 (14.23), ungerade: Testbaum mit allen Bereichen
if [ $((n % 2)) = 0 ]; then python3 -I $KK/test/kern/echt43_baum.py $W > $D/baum.txt 2>&1 && python3 -I $KK/test/kern/paket27_baum.py $W >> $D/baum.txt 2>&1
else python3 -I $KK/test/kern/zuordnung_baum.py $W > $D/baum.txt 2>&1; fi || { f "17: Testbaum $n"; return; }
python3 -I $KK/test/kern/test_regeln.py baum $W $n >> $D/baum.txt 2>&1 || { f "17: Reste $n"; return; }
printf 'WARTE 300000\n' > $D/skript.txt
( cd $D; exec env -u PS5C_TITELLISTE_AUS SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu SICH_OHNE_BESITZER=1 VORSCHAU_MMS=$W/mms timeout 240 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
HP=$!; for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
if [ -z "$P" ]; then f "17: Hintergrund ohne Browser-Bedienung ($n)"; else
  python3 -I $KK/test/kern/test_regeln.py pruefen $W "http://127.0.0.1:$P" > $D/erg.txt 2>&1; R=$?
  sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
weg $D; { wait $HP; } 2>/dev/null
}
t18() {
echo "== 18. F-126: ein anderes Programm blendet die installierten Spiele aus (PS4Mount, Home Screen Manager)"
local A V D W HP P R
for A in kurz bleibt zwischen dreimal loeschen spaet danach nochmal; do
  D=$T/vd_$A; W=$D/w; rm -rf $D; mkdir -p $W; python3 -I $KK/test/kern/echt43_baum.py $W > $D/baum.txt 2>&1; printf 'WARTE 300000\n' > $D/skript.txt
  V=$D/verdeckt; [ $A = zwischen ] && V='#2'; case $A in dreimal|danach|nochmal) V=@$D/verdeckt;; esac; [ $A = kurz ] || [ $A = bleibt ] || [ $A = dreimal ] && touch $D/verdeckt
  ( cd $D; [ $A = nochmal ] && export VORSCHAU_ERG_FEHLER=1; exec env VORSCHAU_VERDECKT=$V VORSCHAU_VERDECKT_MS=$([ $A = kurz ] && echo 20000 || echo 2500) SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu timeout 240 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
  HP=$!; for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
  P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
  if [ -z "$P" ]; then f "18: Hintergrund ohne Browser-Bedienung ($A)"; else
    python3 -I $KK/test/kern/test_verdeckt.py $A "http://127.0.0.1:$P" $D/verdeckt $D/hg.txt $W > $D/erg.txt 2>&1; R=$?
    sed 's/^FEHLT /FAIL /' $D/erg.txt | grep -v "^ZUSAMMEN"; [ $R = 0 ] || FAIL=$((FAIL+1)); fi
  weg $D; { wait $HP; } 2>/dev/null
done
}
# NEU (Tempo): die sieben Teile laufen gleichzeitig - jeder mit eigenen Programmen (eigener Port 9100-9109, eigener Ordner, nur seine
# Programme werden beendet). Ausgabe und Fehlerzahl je Teil in eine Datei, danach in fester Reihenfolge ins Protokoll.
TEILE="${ANZ_TEILE:-1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18}"   # ANZ_TEILE="15": nur einzelne Teile (Fehlersuche)
for n in $TEILE; do ( FAIL=0; t$n > $T/teil_$n.txt 2>&1; echo $FAIL > $T/teil_$n.fail ) & sleep 1; done
wait
for n in $TEILE; do cat $T/teil_$n.txt; FAIL=$((FAIL + $(cat $T/teil_$n.fail 2>/dev/null || echo 1))); done
. $KK/test/kern/gekuerzt.sh
echo "ZUSAMMEN: $FAIL Fehler"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $FAIL = 0 ]
