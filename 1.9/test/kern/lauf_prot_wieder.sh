#!/bin/bash
# NEU 1.9 (Ruhemodus-Test .102, 13.12.2026): Protokoll-Datei nach einem Schreibfehler einmal neu öffnen (app/prot_wieder.h) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/prot_wieder
mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/prot_wieder.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
gcc -O2 -g -Wall -Wextra -Werror $KK/test/kern/test_prot_wieder.c -o $B/test_prot_wieder || { echo "BAU FEHLGESCHLAGEN"; exit 1; }
rm -rf $T; mkdir -p $T
$B/test_prot_wieder $T; R=$?
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $R
