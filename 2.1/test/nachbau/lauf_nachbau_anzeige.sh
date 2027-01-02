#!/bin/bash
# PS5 Cleanup - Anzeige am Nachbau der echten .44: alle Kacheln und Zeilen gegen die festen Regeln (test/kern/test_regeln.py R1 bis R8), dazu
# abgeschnittene Texte. Läuft in WSL.   lauf_nachbau_anzeige.sh [sprachen]
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"; ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k; V=$HOME/ps5c-nachbau/44/vorlage; B=$HOME/ps5c-bau/nachbau_anz; T=$HOME/ps5c-nachbau/44/anzeige
FAIL=0; rm -rf "${T:?}"; mkdir -p $B $T; date "+%Y-%m-%d %H:%M:%S Start"; [ -d "$V/user/home" ] || { echo "--   Nachbau fehlt (nur lokal)"; exit 0; }
cd "$KK/app" || exit 1
if [ ! -x $B/vorschau_hg ] || [ -n "$(find $KK/app $KK/kern $KK/db -newer $B/vorschau_hg \( -name '*.c' -o -name '*.h' \) -print -quit)" ]; then
  gcc -O1 -w -DVORSCHAU -DPORT_ERSTER=9530 -DPORT_LETZTER=9559 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $KK/kern/*.c \
    $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2) -o $B/vorschau_hg || { echo "FAIL Bau"; exit 1; }; fi
for s in ${1:-de}; do D=$T/$s; W=$D/w; mkdir -p $D; cp -a "$V" $W; echo '{"reste": {}, "start": 0}' > $D/regeln.json; printf 'WARTE 300000\n' > $D/skript.txt
  ( cd $D; exec env -u PS5C_TITELLISTE_AUS SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=$s VORSCHAU_WURZEL=$W VORSCHAU_SKRIPT=$D/skript.txt RMDA=1 FAKESM=1 PLAYDEN_WEB=zu SICH_OHNE_BESITZER=1 VORSCHAU_MMS=$W/system_data/priv/mms timeout 240 $B/vorschau_hg $D > $D/hg.txt 2>&1 ) & HP=$!
  for i in $(seq 1 300); do grep -q "http://" $D/hg.txt 2>/dev/null && break; sleep 0.2; done
  P=$(grep -o "http://[0-9.]*:[0-9]*" $D/hg.txt | head -1 | sed 's/.*://'); [ -n "$P" ] || { echo "FAIL $s: Hintergrund ohne Browser-Bedienung"; FAIL=1; continue; }
  python3 -I $KK/test/kern/test_regeln.py pruefen $W "http://127.0.0.1:$P" > $D/erg.txt 2>&1; sed "s/^FEHLT /FAIL /; s/Regeln 0/$s/" $D/erg.txt | grep -v "^ZUSAMMEN\|genug Zeilen\|✕ auf dem Kopf\|aufgeklappt"
  pkill -f "$B/vorschau_hg $D"; wait $HP 2>/dev/null
  grep -c "^FEHLT" $D/erg.txt > /dev/null; done
. $KK/test/kern/gekuerzt.sh; date "+%Y-%m-%d %H:%M:%S Ende"
