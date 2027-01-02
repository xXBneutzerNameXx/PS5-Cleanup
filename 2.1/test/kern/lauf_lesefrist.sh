#!/bin/bash
# Test Lesefrist (NEU 1.9, #2031/#2162: hängendes read() auf dem USB-Laufwerk) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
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
RC=0; (cd $T; $B/test_lesefrist $T/w) || RC=1
# NEU 2.1 (G1, #3668): große USB-Ordner ohne einzelne Abfrage je Eintrag - gleiche Liste, gleiche Größen, gleiches Ergebnis der ganzen Suche
gcc -O1 -g -Wall -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DMITSCHNITT -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_usbliste.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_usbliste || { echo "FAIL BAU FEHLGESCHLAGEN test_usbliste"; exit 1; }
rm -rf $T/g; mkdir -p $T/g; env -u TEST_LISTE_SPAETER_AB -u TEST_LISTE_SPAETER_ALLE $B/test_usbliste $T/g liste || RC=1
for b in root9 schutz_v1; do
  rm -rf $T/s; mkdir -p $T/s; cp -r $KK/test/ref105/$b $T/s/w
  env -u TEST_LISTE_SPAETER_AB -u TEST_LISTE_SPAETER_ALLE $B/test_usbliste $T/s/w suche > $T/s/einzeln.txt 2>&1; TEST_LISTE_SPAETER_AB=1 TEST_LISTE_SPAETER_ALLE=1 $B/test_usbliste $T/s/w suche > $T/s/spaeter.txt 2>&1
  n=$(wc -l < $T/s/einzeln.txt)
  if [ "$n" -gt 20 ] && cmp -s $T/s/einzeln.txt $T/s/spaeter.txt; then echo "OK   $b: ganze Suche mit und ohne einzelne Abfrage Zeile für Zeile gleich ($n Einträge)"; else echo "FAIL $b: Suche unterscheidet sich ($n Einträge)"; diff $T/s/einzeln.txt $T/s/spaeter.txt | head -20; RC=1; fi
done
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $RC = 0 ]
