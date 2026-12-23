#!/bin/bash
# NEU 1.9 (Rückmeldung #2308, 18.12.2026): Namen mit Steuerzeichen beim Löschen unter /user/data (test_steuer.c) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/steuer; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/steuer.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -g -fsanitize=address -fno-omit-frame-pointer -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_steuer.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_steuer || { echo BAU FEHLGESCHLAGEN; echo "FEHLERZAHL 1"; exit 1; }
rm -rf $T/w $T/asan.*; cp -r $RF/root9 $T/w
D=$T/w/user/data
# wie Sandro Store (Protokoll #2308): Einstellungen, ImageCache/covers mit Bildern, eines mit Steuerzeichen im Namen
mkdir -p $D/SandroStoreGames/ImageCache/covers; echo '{"t":1}' > $D/SandroStoreGames/settings.json
echo bild > $D/SandroStoreGames/ImageCache/covers/a.jpg; echo bild > "$D/SandroStoreGames/ImageCache/covers/b"$'\001'"c.jpg"
mkdir -p "$D/OrdnerApp/d"$'\001'"ir"; echo x > $D/OrdnerApp/x.txt; echo y > "$D/OrdnerApp/d"$'\001'"ir/y.txt"
mkdir -p $D/AbbildApp; echo x > $D/AbbildApp/x.txt; echo abbild > "$D/AbbildApp/s"$'\001'".ffpkg"
mkdir -p $D/LinkApp; echo x > $D/LinkApp/x.txt; ln -s x.txt "$D/LinkApp/l"$'\001'"nk"
mkdir -p "$D/MixApp/d"$'\001'"ir"; echo x > $D/MixApp/x.txt; echo b > "$D/MixApp/b"$'\001'"c.jpg"
mkdir -p $D/GrossApp; echo x > $D/GrossApp/x.txt; echo a > "$D/GrossApp/s"$'\001'".FFPKG"
mkdir -p $T/w/mnt/usb0/UsbApp; echo x > $T/w/mnt/usb0/UsbApp/x.txt; echo b > "$T/w/mnt/usb0/UsbApp/b"$'\001'"c.jpg"
(cd $T; ASAN_OPTIONS=detect_leaks=0:log_path=$T/asan RMDA=1 FAKESM=1 $B/test_steuer $T 2>&1; r=$?; [ $r = 0 ] || { echo "FAIL test_steuer beendet mit $r"; echo "FEHLERZAHL 1"; }) | grep -v "^LOG:"
# Speicherfehler (AddressSanitizer) zählen als Fehler - mit Rückverfolgung im Log
if ls $T/asan.* >/dev/null 2>&1; then echo "FAIL AddressSanitizer meldet einen Speicherfehler:"; cat $T/asan.* | sed "s#$KK/##g" | head -80; echo "FEHLERZAHL 1"; fi
date "+%Y-%m-%d %H:%M:%S Ende"
