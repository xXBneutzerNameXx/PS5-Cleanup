#!/bin/bash
# NEU 1.8 (da_Chris86 09.12.2026: "der Fehler war vermeidbar" - die Browser-Seite war seit 1.1 nie mit dem Fernseher verglichen worden):
# Fernseher und Browser zeigen dasselbe. Szenen wie lauf_anzeige.sh; je Bild schreibt der Hintergrund (PC-Vorschau) seine gezeichneten
# Texte (BILD -> *_texte.txt) und die Daten, die der Browser in genau diesem Moment bekäme (JSON -> *_z.json, *_l.json). browser_tv.py
# zeigt app/fern_seite.html mit diesen Daten in einem Browser (Chromium, ~/ps5c-pw) und vergleicht die Wörter. Jeder Unterschied, der
# nicht in browser_tv_erlaubt.txt steht (mit Grund), ist ein Fehler. Dazu je Szene ein Bild Fernseher|Browser zum Ansehen. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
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
gcc -O1 -w -DVORSCHAU -DPORT_ERSTER=9150 -DPORT_LETZTER=9189 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_hg & P1=$!
gcc -O1 -w -DVORSCHAU -DANZEIGE $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q $L -o $B/vorschau_anz & P2=$!
wait $P1 || { echo "FAIL BAU FEHLGESCHLAGEN (Hintergrund)"; exit 1; }; wait $P2 || { echo "FAIL BAU FEHLGESCHLAGEN (TV-App)"; exit 1; }
echo "OK   gebaut"
FAIL=0
weg() { pkill -KILL -f "vorschau_[a-z]* $1\$" 2>/dev/null; sleep 0.3; }
bild() { NB=$((NB+1)); AZ="${AZ}WARTE 2000\nBILD $D/anz_$1\nDATEI $D/sig_$1\nWARTE 1500\n"; HG="${HG}WARTEDATEI $D/sig_$1\nBILD $D/ref_$1\nJSON $D/ref_$1\n"; }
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
  ( cd $D; env SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=$SP PS5C_HINTERGRUND_ADRESSE=127.0.0.1:$P VORSCHAU_SKRIPT=$D/anz.skript $3 timeout 280 $B/vorschau_anz $D > $D/anz.txt 2>&1 ) || { echo "FAIL $1: TV-App endete mit $?"; FAIL=$((FAIL+1)); }
  weg $D; { wait $HP; } 2>/dev/null
  echo "INFO $1: $(( $(date +%s) - T0 )) s"
  # 1.8 (09.12.2026: der Hintergrund stürzte nach Bild 6 ab, die TV-App endete still - die Bilder 7-9 fehlten, der Vergleich sah sie nie):
  # jedes Bild der Szene muss es von beiden Seiten geben
  for i in $(seq 1 $NB); do
    [ -s $D/ref_${i}_z.json ] && [ -s $D/anz_$i.bmp ] || { echo "FAIL $1: Bild $i fehlt (Hintergrund oder TV-App vorzeitig beendet)"; FAIL=$((FAIL+1)); }
  done
}
printf '### Neu in 1.9\n\n- **Live-Hinweise:** auf der Startseite\n- **Browser und Fernseher:** zeigen dasselbe\n' > $T/neu19.md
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
AZ="${AZ}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE L1\nTASTE DREIECK\nWARTE 500\nTASTE QUADRAT\nWARTESEITE frage\n"; bild 7
AZ="${AZ}TASTE RUNTER\nTASTE RECHTS\n"; bild 8
AZ="${AZ}TASTE X\nWARTESEITE best\nWARTE 1500\n"; bild 9
paar seiten_$SP "" ""
}
sz_loeschen() {
neu loeschen_$SP
AZ="${AZ}TASTE X\nWARTESEITE nachher\nWARTE 3000\nTASTE X\nWARTESEITE liste\nWARTE 2500\n${OPT}TASTE RUNTER\nTASTE X\nWARTE 1500\nTASTE R1\nTASTE R1\nTASTE X\nTASTE RUNTER\nTASTE X\nWARTE 800\nTASTE QUADRAT\nWARTESEITE best\n"; bild 1
AZ="${AZ}HALTE X\nWARTE 2600\nLASSE X\nWARTESEITE loeschen\nWARTE 100\n"; bild 2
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
sz_update() {
neu update_$SP; bild 1
AZ="${AZ}${OPT}"; bild 2
AZ="${AZ}TASTE DREIECK\nWARTE 800\n"; bild 3
paar update_$SP "VORSCHAU_NEUESTE=1.9 VORSCHAU_NEUESTE_TEXT=$T/neu19.md" "VORSCHAU_NEUESTE=1.9"
}
sz_karte() {
# NEU 1.8 (Live-Kästchen): Text vom Rückmelde-Server - ohne Update (Punkte zu dieser Version) und mit Update (auch der Streifen im Update-Fenster)
neu karte_$SP; AZ="${AZ}WARTE 3000\n"; bild 1   # 1.9: unter Last (Gesamttest) kam der Text vom Server manchmal erst danach
paar karte_$SP "VORSCHAU_KARTE=$T/karte_eigen.json" ""
neu karte_upd_$SP; AZ="${AZ}WARTE 3000\n"; bild 1
AZ="${AZ}${OPT}TASTE DREIECK\nWARTE 800\n"; bild 2
paar karte_upd_$SP "VORSCHAU_NEUESTE=1.9 VORSCHAU_NEUESTE_TEXT=$T/neu19.md VORSCHAU_KARTE=$T/karte_upd.json" "VORSCHAU_NEUESTE=1.9"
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
# Szenen je Sprache nacheinander. 11.12.2026 versucht: 2-3 Szenen je Sprache gleichzeitig (12-18 Paare) - dann blieb eine TV-App ohne
# Bild 1 hängen (endete mit 124) und lauf_anzeige.sh zählte unter der Last zu langsam hoch. Zurück zu 6 Paaren gleichzeitig.
szenen() { sz_seiten; sz_loeschen; sz_komplett; sz_update; sz_karte; sz_sichern; }
# NEU 12.12.2026 (neuer Mini-PC, 32 Threads; Gesamttest: browser_tv 320 von 329 s, CPU 49 %): je Sprache zwei Stränge -
# drei Stränge: _a = loeschen (~80 s), _b = seiten (~70 s), _c = komplett, update, karte (~75 s); 18 Paare gleichzeitig statt 6
# (Hintergrund-Ports 9150-9189 reichen für 30). BTV_STRAENGE=1 = wie vorher (alle Szenen einer Sprache nacheinander).
szenen_1() { szenen; }
szenen_a() { sz_loeschen; }
szenen_b() { sz_seiten; sz_sichern; }   # 1.9 (D4): Sichern dazu
szenen_c() { sz_komplett; sz_update; sz_karte; }
if [ "${BTV_STRAENGE:-3}" = 1 ]; then STR="_1"; else STR="_a _b _c"; fi
# Grundvorgabe Rechenleistung (Gesamttest 09.12.2026: browser_tv 542 s von 550 s, CPU im Mittel 32 %): Deutsch und Englisch gleichzeitig -
# jede Szene hat ihren eigenen Ordner, der Hintergrund nimmt den nächsten freien Port (hier 9150-9189). Ausgabe je Sprache am Stück.
# NEU 1.8 (Arbeitsplan: Vergleiche auch für es/pt/fr/it, doku/BEFUNDE_1.8.md V10): alle sechs Sprachen gleichzeitig - je Sprache ein
# Hintergrund (eigene Ports 9150-9189, siehe Bau oben). BTV_SPRACHEN="de en" prüft nur einen Teil (zur Fehlersuche).
SPRACHEN="${BTV_SPRACHEN:-de en es pt fr it ar ru pl tr}"
T1=$(date +%s)
for SP in $SPRACHEN; do for S in $STR; do ( FAIL=0; szenen$S; echo $FAIL > $T/fail_$SP$S ) > $T/log_$SP$S 2>&1 & done; done; wait
echo "INFO Szenen aller Sprachen: $(( $(date +%s) - T1 )) s"
for SP in $SPRACHEN; do for S in $STR; do cat $T/log_$SP$S; FAIL=$((FAIL + $(cat $T/fail_$SP$S 2>/dev/null || echo 1))); done; done
T2=$(date +%s)
"$PW/bin/python" -I $KK/test/kern/browser_tv.py $T $KK/app $KK/test/kern/browser_tv_erlaubt.txt "$K/test/kern/ergebnis/browser_tv"; R=$?
[ $R = 0 ] || FAIL=$((FAIL+R))
echo "INFO Vergleich im Browser: $(( $(date +%s) - T2 )) s"
echo "FEHLERZAHL $FAIL"
date "+%Y-%m-%d %H:%M:%S FERTIG"; [ $FAIL = 0 ]
