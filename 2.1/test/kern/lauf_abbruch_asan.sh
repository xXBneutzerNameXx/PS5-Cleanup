#!/bin/bash
# PS5 Cleanup 2.0 - NEU 29.12.2026 (F-042, Absturz auf der .44: Nachschauen abgebrochen, das nächste griff auf den Speicher des abgebrochenen zu):
# die PC-Fassung mit AddressSanitizer - Nachschauen an zufälligen Stellen abbrechen und neu beginnen, danach zufällige Tasten. Läuft in WSL.
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1}"
mkdir -p $HOME; ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k; T=$HOME/ps5c-test/abbruch_asan; B=$HOME/ps5c-bau/abbruch_asan
E=$KK/test/kern/ergebnis; mkdir -p $B "$E"; rm -rf $T; mkdir -p $T
exec > "$E/abbruch_asan.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd $KK/app || { echo "FAIL Ordner app fehlt"; exit 1; }
Q="app.c plattform_pc.c qrcodegen.c fern.c upd_suche.c $(ls $KK/kern/*.c | tr '\n' ' ') $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c"
gcc -O1 -g -w -fsanitize=address -fno-omit-frame-pointer -DVORSCHAU -DPORT_ERSTER=9300 -DPORT_LETZTER=9319 $(pkg-config --cflags sdl2) -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $Q -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -ldl $(pkg-config --libs sdl2) -o $B/hg_asan || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
cp -r $KK/test/ref105/root9 $T/w && python3 -I $KK/test/kern/zuordnung_baum.py $T/w > $T/baum.txt 2>&1; mkdir -p $T/w/mnt/usb0
python3 -I $KK/test/kern/test_abbruch_asan.py $B/hg_asan $T/w $T ${RUNDEN:-24} ${TASTEN:-1500} ${START:-7}; RC=$?
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
