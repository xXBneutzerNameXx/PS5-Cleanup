#!/bin/bash
# NEU 1.9 (Arabisch): app/arabisch.h - Formen der Buchstaben und Richtung gemischter Texte (test_arabisch.c) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test
mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/arabisch.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
gcc -O2 -g -Wall -Wextra -Werror -Wno-unused-function $KK/test/kern/test_arabisch.c -o $B/test_arabisch || { echo "BAU FEHLGESCHLAGEN"; exit 1; }
$B/test_arabisch; R=$?
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $R
