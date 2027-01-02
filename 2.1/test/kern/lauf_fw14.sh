#!/bin/bash
# NEU 1.9 (Prüfung 733 P2-2, 23.12.2026): Firmware über der höchsten selbst geprüften - nur anschauen und sichern. PC-Vorschau mit Baum root9,
# mit Firmware 14.43 (seit 2.0/O7; vorher 14.00), ohne lesbare Firmware und mit 13.60 (Gegenprobe), dann test_fw14.py. Eigene Ports 9190-9199 (browser_tv hat 9150-9189, fern 9140-9149). Läuft in WSL.
# NEU 1.9 (Prüfung 736 P3-6): zusätzlich test_fw14_wege.py - △ auf der Startseite, □ in der Liste, Sicherung löschen und Zurückholen, mit einer
# Sicherung im Testbaum (wie lauf_browser_tv.sh, Szene sichern); je Prüfskript eine eigene Vorschau, damit keine offene Rückfrage stört.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/fw14; mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/fw14.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd "$KK/app" || exit 1
gcc -O1 -w -DVORSCHAU -DPORT_ERSTER=9190 -DPORT_LETZTER=9199 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c \
    $(ls $KK/kern/*.c) $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c \
    -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2) -o $B/vorschau_fw14 || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
RC=0
lauf() {   # $1 Firmware-Name (leer = nicht lesbar), $2 Prüfskript, $3 = 1: Sicherung im Testbaum
  local FW=$1 PY=$2 SI=$3 FWW=$1; [ "$FW" = leer ] && FWW=""
  rm -rf $T/w $T/vorschau.txt; cp -r $KK/test/ref105/root9 $T/w; printf 'WARTE 300000\n' > $T/skript.txt   # Prüfung 735 P2-1: alte Ausgabe weg
  local SO=""
  if [ "$SI" = 1 ]; then mkdir -p $T/w/mnt/usb0/PS5-Cleanup-Sicherung/PS5 && cp $KK/test/kern/sicherung_vorschau.json $T/w/mnt/usb0/PS5-Cleanup-Sicherung/PS5/inhalt.json; SO=1; fi
  (cd $T; unset SICH_OHNE_BESITZER; [ -n "$SO" ] && export SICH_OHNE_BESITZER=1; SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_FIRMWARE=$FWW VORSCHAU_WURZEL=$T/w VORSCHAU_SKRIPT=$T/skript.txt timeout 400 $B/vorschau_fw14 > $T/vorschau.txt 2>&1) &
  local VP=$!
  for i in $(seq 1 600); do grep -q "http://" $T/vorschau.txt 2>/dev/null && break; sleep 0.2; done   # bis 120 s (Gesamttest: viel Last, 30 s reichten am 23.12. einmal nicht)
  local P=$(grep -o "http://[0-9.]*:[0-9]*" $T/vorschau.txt | head -1 | sed 's/.*://')
  if [ -z "$P" ]; then echo "FAIL $FW: Vorschau ohne Browser-Bedienung ($PY)"; RC=1; else python3 -I $KK/test/kern/$PY "http://127.0.0.1:$P" $FW $T/w || { RC=1; echo "FAIL $FW: Prüfungen fehlgeschlagen in $PY (FEHLT oben)"; }; fi
  pkill -KILL -f "$B/vorschau_fw14" 2>/dev/null; wait $VP 2>/dev/null; sleep 1
}
for FW in 14.43 leer 13.60; do   # 2.0 (O7): geprüft bis 14.42 - 14.43 steht für "neuer als geprüft"
  lauf $FW test_fw14.py 0
  lauf $FW test_fw14_wege.py 1
done
[ $RC = 0 ] && echo "FEHLERZAHL 0" || echo "FEHLERZAHL 1"
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
