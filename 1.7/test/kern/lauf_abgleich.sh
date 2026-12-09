#!/bin/bash
# NEU 1.6 (06.12.2026, Fundament): Vergleichsregel des Abgleichs vor/nach dem Löschen (kern/kern_abgleich.c). Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.7"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/abgleich.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_abgleich.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_abgleich || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
$B/test_abgleich; RC=$?
date "+%Y-%m-%d %H:%M:%S FERTIG"; exit $RC
