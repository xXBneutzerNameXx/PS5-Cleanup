#!/bin/bash
# Test Lesefrist (NEU 1.9, #2031/#2162: hängendes read() auf dem USB-Laufwerk) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/lesefrist
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/lesefrist.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_lesefrist.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_lesefrist || { echo BAU FEHLGESCHLAGEN; exit 1; }
rm -rf $T/w; mkdir -p $T/w/mnt/usb0 $T/w/mnt/usb1 $T/w/mnt/ext1 $T/w/user/data
for f in mnt/usb0/haengt.elf mnt/usb0/gut.elf mnt/usb1/gut.elf mnt/ext1/gut.elf user/data/gut.elf; do head -c 3145728 /dev/urandom > $T/w/$f; done
(cd $T; $B/test_lesefrist $T/w)
date "+%Y-%m-%d %H:%M:%S FERTIG"
