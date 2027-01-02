#!/bin/bash
# NEU 1.8 (da_Chris86 09.12.2026: "der Fehler war vermeidbar" - die Browser-Seite war seit 1.1 nie mit dem Fernseher verglichen worden):
# Fernseher und Browser zeigen dasselbe. Szenen wie lauf_anzeige.sh; je Bild schreibt der Hintergrund (PC-Vorschau) seine gezeichneten
# Texte (BILD -> *_texte.txt) und die Daten, die der Browser in genau diesem Moment bekäme (JSON -> *_z.json, *_l.json). browser_tv.py
# zeigt app/fern_seite.html mit diesen Daten in einem Browser (Chromium, ~/ps5c-pw) und vergleicht die Wörter. Jeder Unterschied, der
# nicht in browser_tv_erlaubt.txt steht (mit Grund), ist ein Fehler. Dazu je Szene ein Bild Fernseher|Browser zum Ansehen. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/browser_tv; T=$HOME/ps5c-test/browser_tv; rm -rf $T; mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/browser_tv.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
# Browser für den Vergleich (einmal einrichten, ohne Systemänderung - nichts mit sudo): python3 -m venv ~/ps5c-pw; ~/ps5c-pw/bin/pip install playwright;
# ~/ps5c-pw/bin/python -m playwright install chromium-headless-shell; libnss3/libnspr4 nur auspacken: cd ~/ps5c-pw/deb && apt-get download libnss3 libnspr4
# && for f in *.deb; do dpkg -x "$f" ~/ps5c-pw/libs; done; echo ~/ps5c-pw/libs/usr/lib/x86_64-linux-gnu > ~/ps5c-pw/libpfad
# der Gesamttest gibt jeder Gruppe ein eigenes HOME - der Browser liegt im echten Benutzerordner
RH=$(getent passwd "$(id -un)" | cut -d: -f6); PW="$RH/ps5c-pw"
[ -x "$PW/bin/python" ] && [ -f "$PW/libpfad" ] || { echo "FAIL kein Browser für den Vergleich ($PW einrichten, siehe Kopf dieser Datei)"; exit 1; }
export LD_LIBRARY_PATH="$(cat "$PW/libpfad")" PLAYWRIGHT_BROWSERS_PATH="$RH/.cache/ms-playwright"
cd "$KK/app" || exit 1
Q="app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $(ls $KK/kern/*.c | tr '\n' ' ') $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c"
L="-L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2)"
# 1.8: eigene Ports 9150-9179 (sechs Sprachen gleichzeitig, daneben laufen im Gesamttest andere Tests auf 9100-9109) - app/fern.c - 1.9: 9150-9189 (zehn Sprachen x drei Stränge = 30 gleichzeitig, Prüfung 676: mit Reserve; 9140-9149 hat lauf_fern.sh)
# 30.12.2026: feste Bauzeit für beide Programme. Testbauten zeigen sie neben dem Update-Hinweis, und je nach Uhrzeit (Ziffern sind verschieden breit) passte die Zeile
# auf Französisch am Fernseher gerade noch oder gerade nicht mehr, im Browser umgekehrt - ein Fehler, den es nur in diesem Test gab (Freigabefassungen zeigen keine Bauzeit)
export SOURCE_DATE_EPOCH=1797764400
gcc -O1 -w -DVORSCHAU -DPORT_ERSTER=9400 -DPORT_LETZTER=9479 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_hg & P1=$!
gcc -O1 -w -DVORSCHAU -DANZEIGE $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_anz & P2=$!
wait $P1 || { echo "FAIL BAU FEHLGESCHLAGEN (Hintergrund)"; exit 1; }; wait $P2 || { echo "FAIL BAU FEHLGESCHLAGEN (TV-App)"; exit 1; }
echo "OK   gebaut"
FAIL=0
grep -q 'define HALTEN_MS 2000 ' $KK/app/teile/bestaetigen.c && echo "OK   ✕ halten: 2 Sekunden" || { echo "FAIL ✕ halten: nicht mehr 2 Sekunden (die Szenen warten nur, bis gelöscht wird)"; FAIL=1; }   # Prüfung 790 P3-6
# Prüfung 783 P2-1: der Browser rechnete die Höhe der Backup-Kacheln noch nach der alten Formel - ab 21 Titeln fehlte die dritte Reihe
{ grep -q 'RW_SP0    9 ' $KK/app/rueckwahl.h && grep -q 'r.tw + 66 + RW_MEHR0(ges) : 227;' $KK/app/rueckwahl.h && grep -q 'RW_MEHR0(ges) ((ges) <= 2 \* RW_SP0 ? 44 : 0)' $KK/app/rueckwahl.h \
  && grep -q 'ges <= 2 \* sp ? tw + 110 : 227' $KK/app/fern_seite.html && grep -q 'define RT_SP11 9$' $KK/app/teile/kacheln.c && grep -q 'define RT_TH11(tw) 217$' $KK/app/teile/kacheln.c \
  && grep -q 'RT_SP = 9, RT_GAP = 14, RT_UEB = 30, RT_TH = 217, RT_BILD = 128;' $KK/app/fern_seite.html && grep -q 'define RT_BILD11 128$' $KK/app/teile/kacheln.c; } \
  && echo "OK   Kachelraster: Fernseher und Browser mit denselben Maßen" || { echo "FAIL Kachelraster: Maße von Fernseher und Browser verschieden"; FAIL=1; }
weg() { pkill -KILL -f "vorschau_[a-z]* $1\$" 2>/dev/null; sleep 0.3; }
# NEU 2.0 (Prüfung 751 Nr. 6, Gesamttest 751: seiten_ar/ref_2 - Bild vom Fernseher noch Startseite, Daten für den Browser schon die Liste): die TV-App
# wartete nach ihrem Bild fest 1,5 s und drückte dann die nächste Taste. Kam der Hintergrund unter Last später zu seinem Bild, landete die Taste
# zwischen BILD und JSON (BILD endet einen Durchlauf der Hauptschleife). Jetzt wartet die TV-App, bis der Hintergrund beides hat (ok_N).
bild() { NB=$((NB+1)); AZ="${AZ}WARTE 2000\nBILD $D/anz_$1\nDATEI $D/sig_$1\nWARTEDATEI $D/ok_$1\n"; HG="${HG}WARTEDATEI $D/sig_$1\nBILD $D/ref_$1\nJSON $D/ref_$1\nDATEI $D/ok_$1\n"; }
neu() { D=$T/$1; rm -rf $D; mkdir -p $D; HG="WARTE 1000\n"; AZ="WARTE 2500\n"; NB=0; }
paar() {
  local T0=$(date +%s)   # NEU 1.8 (11.12.2026): Dauer je Szene, um den Gesamttest gezielt zu beschleunigen
  W=$T/w_$1; rm -rf $W; cp -r $KK/test/ref105/root9 $W
  [ -n "$VORB" ] && eval "$VORB"   # NEU 1.9: Testbaum einer Szene ergänzen (sz_sichern)
  printf "${HG}WARTE 120000\n" > $D/hg.skript; printf "${AZ}ENDE\n" > $D/anz.skript
  ( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=$SP VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/hg.skript $2 timeout 300 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
  local HP=$!
  for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
  P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://')
  [ -n "$P" ] || { echo "FAIL $1: Hintergrund ohne Browser-Bedienung"; FAIL=$((FAIL+1)); weg $D; return 1; }
  ( cd $D; env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=$SP PS5C_HINTERGRUND_ADRESSE=127.0.0.1:$P VORSCHAU_SKRIPT=$D/anz.skript $3 timeout 280 $B/vorschau_anz $D > $D/anz.txt 2>&1 ) || {
    local RW=$? H=$(grep -h "^VORSCHAU Halten beendet" $D/hg.txt | head -1)
    # 1.1.2027 (Gesamttest 124): war der Rechner so ausgelastet, dass die TV-App sich beim Halten von X über 400 ms nicht meldete, bricht das Halten zu
    # Recht ab, der Test drückt aber nicht neu wie ein Mensch. Nur mit diesem Beleg läuft die Szene einmal neu, und das steht im Protokoll.
    if [ -n "$H" ] && [ -z "$WDH" ]; then echo "INFO $1: ${H#VORSCHAU } - Szene einmal neu"; weg $D; { wait $HP; } 2>/dev/null; rm -f "$D"/*; WDH=1 paar "$@"; return $?; fi
    echo "FAIL $1: TV-App endete mit $RW${H:+ ($H)}"; FAIL=$((FAIL+1)); }
  weg $D; { wait $HP; } 2>/dev/null
  echo "INFO $1: $(( $(date +%s) - T0 )) s"
  # NEU 2.0 (Prüfung 751 Nr. 3): Fernseher und TV-App schreiben je gezeichnete Statusleiste "VORSCHAU STATUSLEISTE links= reiter_ende= luft= stufe="
  # (seiten_11.h statusleiste11_d) - negative Luft = die Leiste zeichnet über R1/Reiter
  local U=$(grep -h "VORSCHAU STATUSLEISTE" $D/hg.txt $D/anz.txt 2>/dev/null | grep "luft=-" | sort -u | head -3 | tr '\n' ';')
  [ -n "$U" ] && { echo "FAIL $1: Statusleiste über R1/Reitern: $U"; FAIL=$((FAIL+1)); }
  case $1 in eng_*) echo "INFO $1 Statusleiste (Hintergrund/TV-App): $(grep -h 'VORSCHAU STATUSLEISTE' $D/hg.txt $D/anz.txt 2>/dev/null | sed 's/VORSCHAU STATUSLEISTE //' | sort -u | tr '\n' ';')";; esac
  # 1.8 (09.12.2026: der Hintergrund stürzte nach Bild 6 ab, die TV-App endete still - die Bilder 7-9 fehlten, der Vergleich sah sie nie):
  # jedes Bild der Szene muss es von beiden Seiten geben
  for i in $(seq 1 $NB); do
    [ -s $D/ref_${i}_z.json ] && [ -s $D/anz_$i.bmp ] || { echo "FAIL $1: Bild $i fehlt (Hintergrund oder TV-App vorzeitig beendet)"; FAIL=$((FAIL+1)); }
  done
}
# 29.12.2026: die neuere Version ist 99.0 - mit 1.9 war sie für 2.0 kein Update mehr, die Szenen zeigten keins und der Vergleich prüfte nichts
printf '### Neu in 99.0\n\n- **Live-Hinweise:** auf der Startseite\n- **Browser und Fernseher:** zeigen dasselbe\n' > $T/neu99.md
OPT="TASTE OPTIONS\nWARTE 500\n"
printf '{"titel":"Neu","punkte":["Serverpunkt eins: kurz","Serverpunkt zwei: etwas länger, damit er umbricht","Serverpunkt drei"],"sprache":"de","hinweis":"Serverhinweis: bekanntes Problem mit Firmware 4.03 - Lösung folgt."}' > $T/karte_eigen.json
printf '{"titel":"Neu","punkte":["Serverpunkt Update eins","Serverpunkt Update zwei","Serverpunkt Update drei"],"sprache":"de","hinweis":"Serverhinweis zum Update."}' > $T/karte_upd.json
sz_seiten() {
neu seiten_$SP; bild 1
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n"; bild 2
AZ="${AZ}TASTE X\nWARTESEITE liste\nWARTE 2500\n"; bild 3
AZ="${AZ}TASTE RUNTER\nTASTE RUNTER\nTASTE X\n"; bild 4
AZ="${AZ}TASTE R1\n"; bild 5
AZ="${AZ}${OPT}"; bild 6
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE L1\nTASTE L1\nTASTE R1\nWARTE 500\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE frage\n"; bild 7   # 2.0 (27.12.2026, E-2712-14): Testmodus aus, L1 L1 R1 = immer Medien, 4. Kachel = "homebrew/anderes.txt" (Programm ohne Kachel, M.2), ✕ öffnet sie, ✕ hakt ihre Zeile direkt an -> □ Rückfrage "Außerhalb der internen SSD"
AZ="${AZ}TASTE RUNTER\nTASTE RECHTS\n"; bild 8
AZ="${AZ}TASTE X\nWARTESEITE best\nWARTE 1500\n"; bild 9
paar seiten_$SP "" ""
}
sz_loeschen() {
neu loeschen_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE frage\nWARTE 800\nTASTE RECHTS\nTASTE X\nWARTESEITE best\n"; bild 1   # 2.0 (Kacheln, 26.12.2026): der angehakte M.2-Eintrag bringt erst die Rückfrage "Außerhalb der internen SSD" (frage) - → Weiter, ✕
# 30.12.2026: ✕ halten, bis "Wird gelöscht" da ist, statt fest 2,6 s - unter Last (60 Paare zugleich) kam der Druck beim Hintergrund später an als das Loslassen, dann war es zu kurz gehalten (de/ru/pl, Testbau 89 und 94)
AZ="${AZ}HALTE X\nWARTESEITE loeschen\nLASSE X\nWARTE 100\n"; bild 2
AZ="${AZ}WARTESEITE fertig\n"; bild 3
paar loeschen_$SP "VORSCHAU_LANGSAM=2000" ""
}
sz_komplett() {
neu komplett_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE DREIECK\nWARTESEITE komplett\n"; bild 1
AZ="${AZ}TASTE RUNTER\nTASTE X\n"; bild 2
AZ="${AZ}TEXT @WORT\n"; bild 3
AZ="${AZ}TASTE DREIECK\nWARTESEITE fertig\n"; bild 4
paar komplett_$SP "" ""
}
sz_troph() {   # NEU 2.1 (F-116): Sonys Liste der PS4-Spiele passt nicht zu den Trophäen - die Frage nach dem Nachschauen und die Antwort danach
neu troph_$SP
AZ="${AZ}TASTE X\nWARTESEITE frage\nWARTE 800\n"; bild 1
AZ="${AZ}TASTE RECHTS\nTASTE X\nWARTE 1200\n"; bild 2
VORB='mkdir -p $W/user/home/1000000a/trophy/data/NPWR90007_00 && echo t > $W/user/home/1000000a/trophy/data/NPWR90007_00/trophy.img'
paar troph_$SP "SICH_OHNE_BESITZER=1 PS4TR=ok PS4TR_LAGE=2,1,0" ""; VORB=""
grep -q "PS4" $T/troph_$SP/ref_1_texte.txt 2>/dev/null || { echo "FAIL troph_$SP: die Frage ist nicht zu sehen"; FAIL=$((FAIL+1)); }
}
sz_update() {
neu update_$SP; bild 1
AZ="${AZ}${OPT}"; bild 2
AZ="${AZ}TASTE DREIECK\nWARTE 800\n"; bild 3
paar update_$SP "VORSCHAU_NEUESTE=99.0 VORSCHAU_NEUESTE_TEXT=$T/neu99.md" "VORSCHAU_NEUESTE=99.0"
update_zu_sehen update_$SP 1 2 3
}
update_zu_sehen() {   # $1 Szene, dann ihre Bilder: das Update steht wirklich da, und keine Zeile davon ist abgeschnitten
  local s=$1 k; shift
  for k in "$@"; do grep -q "99\.0" $T/$s/ref_${k}_texte.txt 2>/dev/null || { echo "FAIL $s: Bild $k zeigt kein Update"; FAIL=$((FAIL+1)); }; done
  local z; z=$(grep -h "^ZU LANG" $T/$s/hg.txt $T/$s/anz.txt 2>/dev/null | sort -u | head -3 | tr '\n' ';'); [ -z "$z" ] || { echo "FAIL $s: abgeschnitten: $z"; FAIL=$((FAIL+1)); }
}
sz_karte() {
# NEU 1.8 (Live-Kästchen): Text vom Rückmelde-Server - ohne Update (Punkte zu dieser Version) und mit Update (auch der Streifen im Update-Fenster)
neu karte_$SP; AZ="${AZ}WARTE 3000\n"; bild 1   # 1.9: unter Last (Gesamttest) kam der Text vom Server manchmal erst danach
paar karte_$SP "VORSCHAU_KARTE=$T/karte_eigen.json" ""
neu karte_upd_$SP; AZ="${AZ}WARTE 3000\n"; bild 1
AZ="${AZ}${OPT}TASTE DREIECK\nWARTE 800\n"; bild 2
paar karte_upd_$SP "VORSCHAU_NEUESTE=99.0 VORSCHAU_NEUESTE_TEXT=$T/neu99.md VORSCHAU_KARTE=$T/karte_upd.json" "VORSCHAU_NEUESTE=99.0"
for k in karte_$SP/ref_1 karte_upd_$SP/ref_1 karte_upd_$SP/ref_2; do   # der Text vom Server muss wirklich zu sehen sein, sonst prüft der Vergleich nichts
  grep -q "Serverpunkt" $T/$k"_texte.txt" 2>/dev/null || { echo "FAIL $k: Punkte vom Rückmelde-Server fehlen am Fernseher"; FAIL=$((FAIL+1)); }
done
for k in karte_$SP/ref_1 karte_upd_$SP/ref_1; do
  grep -q "Serverhinweis" $T/$k"_texte.txt" 2>/dev/null || { echo "FAIL $k: Hinweis vom Rückmelde-Server fehlt am Fernseher"; FAIL=$((FAIL+1)); }
done
}
# NEU 1.9 (Sichern & Wiederherstellen, Umbau 19.12.2026): EINE Seite mit zwei Reitern. Touchpad öffnet "Sichern" (ohne Nachschauen schaut die
# Seite selbst nach), Haken umschalten, → "Zurückholen" (Liste aus der Sicherung: USB-Laufwerk mit test/kern/sicherung_vorschau.json - fehlt,
# auf der PS5 neuer, Block mit zwei Teilen), Haken umschalten, ← zurück und △ Sichern (das wartende Zurückholen endet zuerst), Meldung, OK
sz_sichern() {
neu sichern_$SP
AZ="${AZ}TASTE TOUCH\nWARTE 5000\n"; bild 1
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 600\n"; bild 2
AZ="${AZ}TASTE TOUCH\nWARTE 4000\n"; bild 3   # 20.12.2026: Touchpad wechselt den Reiter (← → gehören den Teilen)
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 600\n"; bild 4
AZ="${AZ}TASTE TOUCH\nWARTE 600\nTASTE DREIECK\nWARTE 6000\n"; bild 5   # 20.12.2026: nach dem Sichern ohne Meldung zur Startseite
AZ="${AZ}TASTE X\nWARTE 1500\n"; bild 6
VORB='mkdir -p $W/mnt/usb0/PS5-Cleanup-Sicherung/PS5 && cp $KK/test/kern/sicherung_vorschau.json $W/mnt/usb0/PS5-Cleanup-Sicherung/PS5/inhalt.json'
paar sichern_$SP "SICH_OHNE_BESITZER=1" ""; VORB=""
}
# NEU 2.0 (Prüfung 751 Nr. 3): engster Fall der Statusleiste - Seite Sichern, drei Reiter mit "123 von 456" (VORSCHAU_REITER_ZAHL), vier Laufwerke
# (VORSCHAU_LAUFWERKE, plattform_pc.c); je Reiter ein Bild. paar prüft die Luft zu R1/Reitern am Fernseher und in der TV-App, browser_tv.py im Browser
sz_eng() {
neu eng_$SP
AZ="${AZ}TASTE TOUCH\nWARTE 5000\n"; bild 1
AZ="${AZ}TASTE R1\nWARTE 800\n"; bild 2
AZ="${AZ}TASTE R1\nWARTE 800\n"; bild 3
paar eng_$SP "SICH_OHNE_BESITZER=1 VORSCHAU_REITER_ZAHL=1 VORSCHAU_LAUFWERKE=4" ""
}
# NEU 2.0 (Prüfung 748 P3-14): △ in der geöffneten Kachel - Spielstände einzeln anhaken, △ (ganzes Spiel dazu, Spielstände bleiben), △ (Spiel wieder ab)
sz_drei() {
neu drei_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\nTASTE DREIECK\nWARTE 800\n"; bild 1   # 5. Kachel = ASTRO PLAYROOM (PPSA01326). ui19 (22:43): Spielstände stehen unter Weiteres - △ hakt das Spiel an, △ wieder ab (dass einzeln Angehaktes bleibt, prüft test_kachel_befehle.py)
AZ="${AZ}TASTE DREIECK\nWARTE 800\n"; bild 2
paar drei_$SP "" ""
python3 -I -c '
import json, sys
def rows(n):
    z = json.load(open(sys.argv[1] + "/ref_%d_z.json" % n)); tv = z.get("tv") or {}
    return tv.get("ro"), {r.get("k"): r.get("z") for r in (tv.get("rtt") or [])}
o1, r1 = rows(1); o2, r2 = rows(2)
f = 0
if o1 != "PPSA01326" or r1.get(1) != 2 or 2 in r1 or 3 in r1: print("FAIL drei: nach △ nicht das Spiel angehakt bzw. Spielstände/Trophäen noch in der Spiel-Kachel (%s %s)" % (o1, r1)); f += 1
if r2.get(1) != 0: print("FAIL drei: nach △ noch einmal das Spiel nicht ab (%s)" % r2); f += 1
sys.exit(f)' $D || FAIL=$((FAIL+1))
}
# NEU 2.0 (Konsolentest .43 26.12.2026): geöffnete Kachel mit Aufnahmen - Zeile "nur aufklappen" (Pfeil statt Kästchen), Bilderstreifen,
# Raster der Aufnahmen mit Zeichen je Art (Bild/Video) und der Zeile mit Art und Datum
sz_aufn() {
neu aufn_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE RECHTS\nTASTE X\nWARTE 800\n"; bild 1   # 7. Kachel = Echtes Spiel (PPSA55555, Aufnahmen) - ui19 (22:43): ohne Spielstände/Trophäen, L.A. Noire mit Kachelbild davor
AZ="${AZ}TASTE RUNTER\nTASTE RUNTER\nTASTE X\nWARTE 1000\n"; bild 2   # Zeilen Spiel (mit Update), Zusatzinhalt, Eigene Aufnahmen
AZ="${AZ}TASTE KREIS\nWARTE 500\nTASTE HOCH\nTASTE HOCH\nTASTE RECHTS\nWARTE 800\n"; bild 3   # 27.12.2026 (E-2712-17): Zeile "Spiel" aufgeklappt - eingerückte Teile, Pfeil, "Zuklappen" in der Leiste
paar aufn_$SP "" ""
}
# NEU 2.0 (ui19, Entscheidung da_Chris86 26.12.2026 22:43): Weiteres -> Spielstände (Liste über alle Spiele, je Zeile Bild des Spiels; Zeile mit
# EINEM Eintrag angehakt: Warnung "Danach endgültig weg" an der Zeile und in der Info-Karte), Übersicht Weiteres (teilweise gewählt: Ring mit
# Strich; Reiter "1 von 5"; Pille mit Größe), Weiteres -> Trophäen, Info-Karte mit langem Text (alle Absätze, am Fernseher Laufschrift)
sz_weiteres() {
neu weiteres_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\nTASTE R1\nTASTE R1\nWARTE 600\nTASTE X\nWARTE 800\n"; bild 1   # 27.12.2026: Spielstände ist die erste Kachel (Programme ohne Kachel stehen unter Medien)
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 800\n"; bild 2
AZ="${AZ}TASTE KREIS\nWARTE 800\n"; bild 3
AZ="${AZ}TASTE RECHTS\nTASTE X\nWARTE 800\n"; bild 4
paar weiteres_$SP "" ""
python3 -I -c '
import json, sys
def z(n): return (json.load(open(sys.argv[1] + "/ref_%d_z.json" % n)).get("tv") or {})
f = 0
t1 = z(1); r1 = t1.get("rtt") or []
if t1.get("ro") != "KAT2" or not r1 or not all(r.get("zb") and r.get("k") == 2 for r in r1): print("FAIL weiteres: Spielstände nicht unter Weiteres bzw. Zeilen ohne Bild des Spiels (%s %s)" % (t1.get("ro"), [(r.get("n"), r.get("zb")) for r in r1])); f += 1
t2 = z(2); m = (t2.get("rtt") or [{}])[t2.get("rtf", 0)]; ab = [a.get("t", "") for a in ((t2.get("kasten") or {}).get("abs") or [])]
if m.get("z") != 2 or m.get("c") != "r" or not ab or (t2.get("kasten") or {}).get("abs", [{}])[0].get("sym") != "WARNUNG": print("FAIL weiteres: angehakte Zeile mit einem Eintrag ohne Warnung (Zeile %s, Kasten %s)" % (m, ab[:2])); f += 1
if not (t2.get("info") or {}).get("zo"): print("FAIL weiteres: Info-Karte ohne Größe/Ort der markierten Zeile (zo)"); f += 1
sys.exit(f)' $D || FAIL=$((FAIL+1))
}
# Szenen je Sprache nacheinander. 11.12.2026 versucht: 2-3 Szenen je Sprache gleichzeitig (12-18 Paare) - dann blieb eine TV-App ohne
# Bild 1 hängen (endete mit 124) und lauf_anzeige.sh zählte unter der Last zu langsam hoch. Zurück zu 6 Paaren gleichzeitig.
szenen() { sz_seiten; sz_loeschen; sz_troph; sz_komplett; sz_update; sz_karte; sz_sichern; sz_drei; sz_eng; sz_aufn; sz_weiteres; }
# NEU 12.12.2026 (neuer Mini-PC, 32 Threads; Gesamttest: browser_tv 320 von 329 s, CPU 49 %): je Sprache zwei Stränge -
# drei Stränge: _a = loeschen (~80 s), _b = seiten (~70 s), _c = komplett, update, karte (~75 s); 18 Paare gleichzeitig statt 6
# (Hintergrund-Ports 9150-9189 reichen für 30). BTV_STRAENGE=1 = wie vorher (alle Szenen einer Sprache nacheinander).
szenen_1() { szenen; }
szenen_a() { sz_loeschen; sz_eng; sz_aufn; }   # .43 26.12.2026: Aufnahmen dazu   # 2.0 (Prüfung 751 Nr. 3): engster Fall der Statusleiste dazu
szenen_b() { sz_seiten; sz_sichern; sz_troph; }   # 1.9 (D4): Sichern dazu
# NEU 2.0 (27.12.2026, gemessen: 30 Paare gleichzeitig lasten den PC nur zu 15-20 % aus, die Szenen warten auf feste Pausen): sechs statt drei Stränge
# je Sprache = 60 Paare (Ports 9400-9479). Nur mit BTV_STRAENGE=6: unter Last fielen Bilder zu früh (27.12.2026, komplett_ru/tr Bild 4).
szenen_d() { sz_loeschen; }
szenen_e() { sz_eng; sz_aufn; }
szenen_f() { sz_seiten; }
szenen_g() { sz_sichern; sz_troph; }
szenen_h() { sz_komplett; sz_update; }
szenen_i() { sz_karte; sz_drei; sz_weiteres; }
szenen_c() { sz_komplett; sz_update; sz_karte; sz_drei; sz_weiteres; }   # ui19 (22:43): Weiteres -> Spielstände/Trophäen   # 2.0 (Prüfung 748): drei dazu
case "${BTV_STRAENGE:-3}" in 1) STR="_1";; 3) STR="_a _b _c";; *) STR="_d _e _f _g _h _i";; esac
# Grundvorgabe Rechenleistung (Gesamttest 09.12.2026: browser_tv 542 s von 550 s, CPU im Mittel 32 %): Deutsch und Englisch gleichzeitig -
# jede Szene hat ihren eigenen Ordner, der Hintergrund nimmt den nächsten freien Port (hier 9150-9189). Ausgabe je Sprache am Stück.
# NEU 1.8 (Arbeitsplan: Vergleiche auch für es/pt/fr/it, doku/BEFUNDE_1.8.md V10): alle sechs Sprachen gleichzeitig - je Sprache ein
# Hintergrund (eigene Ports 9150-9189, siehe Bau oben). BTV_SPRACHEN="de en" prüft nur einen Teil (zur Fehlersuche).
SPRACHEN="${BTV_SPRACHEN:-de en es pt fr it ar ru pl tr}"
T1=$(date +%s)
# NEU 2.0 (Prüfung 748 P3-14): die Browser-Befehle der Kacheln ("rt" teil/drei/alles, "sp" kk/kq, "Die Liste hat sich geändert") - eigener
# Hintergrund (Port aus 9150-9189) neben den Szenen
kb_lauf() {   # $1 Name, $2 Sprache, $3 Prüfskript, $4 = 1: drei Dateien in der unfertigen Aufnahme (Wortform "3 файла")
  local D=$T/$1 W=$T/$1/w ZL=0; rm -rf $D; mkdir -p $D; cp -r $KK/test/ref105/root9 $W; printf 'WARTE 300000\n' > $D/skript.txt
  printf '%5000s' x > $W/user/av_contents/content_tmp/PPSA55555/clip.mp4   # größer als die Bilder & Videos: steht je nach Reihenfolge an anderer Stelle (P2-4)
  if [ "$1" = kachel_befehle ]; then   # Prüfung 749 P3-1 (Teil 7c): zwei Konten mit Trophäen-Fortschritt NPWR20188_00, Konto 2 dazu die größere
    local H=$W/user/home u                # Kopie _BK -> Zeile "Konto 2" mit zwei Einträgen, deren Reihenfolge beim Fertigzählen wechselt; langsam zählen,
    for u in 1000000a 1000000b; do mkdir -p $H/$u/trophy2/nobackup/data/NPWR20188_00; printf '%300s' x > $H/$u/trophy2/nobackup/data/NPWR20188_00/TRPTITLE.DAT; done
    mkdir -p $H/1000000b/trophy2/nobackup/data/NPWR20188_00_BK; printf '%9000s' x > $H/1000000b/trophy2/nobackup/data/NPWR20188_00_BK/TRPTITLE.DAT
    ZL=150                                # damit die Liste schon da ist, während noch gezählt wird (nur dieser Hintergrund)
  fi
  [ "$4" = 1 ] && { printf ab > $W/user/av_contents/content_tmp/PPSA55555/clip2.mp4; printf ab > $W/user/av_contents/content_tmp/PPSA55555/clip3.mp4; }
  ( cd $D; exec env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=$2 VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt VORSCHAU_ZAEHLEN=$ZL timeout 200 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) &
  local HP=$!
  for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
  local P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://') R=1
  echo "== Browser-Befehle der Kacheln ($3, $2)"
  if [ -z "$P" ]; then echo "FAIL $1: Hintergrund ohne Browser-Bedienung"; else
    python3 -I $KK/test/kern/$3 "http://127.0.0.1:$P"; R=$?; [ $R = 0 ] || echo "FAIL $1: Prüfungen fehlgeschlagen (FEHLT oben)"; fi
  weg $D; { wait $HP; } 2>/dev/null
  return $R
}
kachel_befehle() { local f=0 t=$(date +%s); kb_lauf kachel_befehle de test_kachel_befehle.py 0 || f=1; kb_lauf kachel_ru ru test_kachel_ru.py 1 || f=1; echo $f > $T/fail_kb; echo "INFO Strang Browser-Befehle: $(( $(date +%s) - t )) s"; }
kachel_befehle > $T/log_kb 2>&1 &
for SP in $SPRACHEN; do for S in $STR; do ( FAIL=0; t=$(date +%s); szenen$S; echo $FAIL > $T/fail_$SP$S; echo "INFO Strang $SP$S: $(( $(date +%s) - t )) s" ) > $T/log_$SP$S 2>&1 & done; done; wait
cat $T/log_kb; FAIL=$((FAIL + $(cat $T/fail_kb 2>/dev/null || echo 1)))
echo "INFO Szenen aller Sprachen: $(( $(date +%s) - T1 )) s"
for SP in $SPRACHEN; do for S in $STR; do cat $T/log_$SP$S; FAIL=$((FAIL + $(cat $T/fail_$SP$S 2>/dev/null || echo 1))); done; done
T2=$(date +%s)
"$PW/bin/python" -I $KK/test/kern/browser_tv.py $T $KK/app $KK/test/kern/browser_tv_erlaubt.txt "$K/test/kern/ergebnis/browser_tv"; R=$?
[ $R = 0 ] || FAIL=$((FAIL+R))
echo "INFO Vergleich im Browser: $(( $(date +%s) - T2 )) s"
# NEU 2.0 (Prüfung 751 Nr. 5): Maus-Logik der Bildlaufleiste wirklich ausführen (Prüfung 750 Nr. 6/11, 751 Nr. 4) - Daten der Übersicht aus seiten_de
if [ -s $T/seiten_de/ref_3_l.json ]; then "$PW/bin/python" -I $KK/test/kern/test_leiste_maus.py $T/seiten_de $KK/app; R=$?; [ $R = 0 ] || FAIL=$((FAIL+R))
elif [[ " $SPRACHEN " == *" de "* ]]; then echo "FAIL leiste_maus: keine Daten der Übersicht (seiten_de/ref_3) - nicht geprüft"; FAIL=$((FAIL+1))
else echo "INFO leiste_maus: ohne Deutsch (BTV_SPRACHEN) nicht geprüft"; fi
# NEU 2.0 (Abgleich 1.9 TB1/TB2/B4, 27.12.2026): Maus in der geöffneten Kachel - Zeile/Streifen/Rasterfeld markiert nur, Hakenfeld hakt an;
# Fenster über 400 Zeilen (rt0/rtn) und Markierung außerhalb des Fensters (kein Haken). Daten aus aufn_de
if [ -s $T/aufn_de/ref_2_z.json ]; then "$PW/bin/python" -I $KK/test/kern/test_rt_klick.py $T/aufn_de $KK/app; R=$?; [ $R = 0 ] || FAIL=$((FAIL+R))
elif [[ " $SPRACHEN " == *" de "* ]]; then echo "FAIL rt_klick: keine Daten der geöffneten Kachel (aufn_de/ref_2) - nicht geprüft"; FAIL=$((FAIL+1))
else echo "INFO rt_klick: ohne Deutsch (BTV_SPRACHEN) nicht geprüft"; fi
. $KK/test/kern/gekuerzt.sh
echo "FEHLERZAHL $FAIL"
date "+%Y-%m-%d %H:%M:%S FERTIG"; [ $FAIL = 0 ]
