#!/bin/bash
# NEU 1.3 (Hintergrundbetrieb): Tasten der TV-App (Befehl "pad") - PC-Vorschau mit Baum root9, dann pad_halten.py. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.5"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/pad; mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/pad.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd "$KK/app" || exit 1
gcc -O1 -w -DVORSCHAU $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c \
    $(ls $KK/kern/*.c) $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c \
    -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2) -o $B/vorschau_pad || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
rm -rf $T/w; cp -r $KK/test/ref105/root9 $T/w; printf 'WARTE 300000\n' > $T/skript.txt
cd $T; SDL_VIDEODRIVER=dummy VORSCHAU_SPRACHE=de VORSCHAU_WURZEL=$T/w VORSCHAU_SKRIPT=$T/skript.txt timeout 200 $B/vorschau_pad > $T/vorschau.txt 2>&1 &
VP=$!
for i in $(seq 1 50); do grep -q "http://" $T/vorschau.txt && break; sleep 0.2; done
P=$(grep -o "http://[0-9.]*:[0-9]*" $T/vorschau.txt | head -1 | sed 's/.*://')
[ -n "$P" ] || { echo "FAIL Vorschau ohne Browser-Bedienung"; kill $VP; exit 1; }
python3 -I $KK/test/anzeige/pad_halten.py "http://127.0.0.1:$P"; RC=$?
pkill -KILL -f "$B/vorschau_pad" 2>/dev/null; wait $VP 2>/dev/null   # das Programm endet bei einer offenen Frage nicht auf SIGTERM
grep -q "FAIL=0" "$K/test/kern/ergebnis/pad.log" || RC=1
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
