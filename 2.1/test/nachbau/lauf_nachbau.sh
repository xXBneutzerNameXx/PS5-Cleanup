#!/bin/bash
# PS5 Cleanup - Tests am Nachbau der echten .44 (da_Chris86 31.12.2026 15:42) - läuft in WSL. Der Nachbau liegt nur lokal: nachbau_anlegen.sh
#   lauf_nachbau.sh [anzahl loeschen] [anzahl sichern/löschen/zurückholen] [startwert]
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"; ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
V=$HOME/ps5c-nachbau/44/vorlage; B=$HOME/ps5c-bau/nachbau; T=$HOME/ps5c-nachbau/44/laeufe; EC="$(dirname "$K")/Testdateien/echt/ps5pro_1442_original_2026-12-24"
NL=${1:-64}; NR=${2:-24}; START=${3:-1}; RC=0; mkdir -p $B $T; date "+%Y-%m-%d %H:%M:%S Start"
[ -d "$V/user/home" ] || { echo "--   Nachbau fehlt (nur lokal): nachbau_anlegen.sh"; exit 0; }
EN="$EC.erwartet"; [ -f "$EC.erwartet_nachbau" ] && EN="$EC.erwartet_nachbau"   # 2.1: der Nachbau hat Sonys Bibliothek (Namen), die Aufzeichnung der Konsole von 2.0 noch nicht
F="-O1 -g -w -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson ${ASAN:+-fsanitize=address,undefined -fno-omit-frame-pointer}"
( cd $B; ls $KK/kern/*.c $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/bau/cjson/cJSON.c $KK/test/nachbau/test_nachbau.c | xargs -P 16 -I{} sh -c 'gcc '"$F"' -c "{}" -o '$B'/$(basename "{}" .c).o' || exit 1
  gcc -O1 -w -c $KK/db/db_sqlite.c -o db_sqlite.o & gcc -O2 -g -w -std=gnu11 -D_DEFAULT_SOURCE -DKZ_TESTSCHALTER -c $KK/app/spielstand_db.c -o spielstand_db.o & wait
  gcc ${ASAN:+-fsanitize=address,undefined} $(ls *.o | grep -v test_mitschnitt) -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o test_nachbau ) || { echo "FAIL Bau"; exit 1; }
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -w -DKERN_LOESCHEN -DMITSCHNITT -DMIT_DB -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $KERN $KK/db/db_pruefen.c $KK/db/db_lesen.c $B/db_sqlite.o $KK/bau/cjson/cJSON.c $KK/test/kern/test_mitschnitt.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_mitschnitt || { echo "FAIL Bau test_mitschnitt"; exit 1; }
# 1. Zeigt die Suche am Nachbau dasselbe wie an der echten Konsole? (geprüfte Aufstellung der .44)
unset PS5C_TITELLISTE_AUS; $B/test_mitschnitt aufnahme "$V" $T/m.txt "CFI-7121 B01Y" 14.42 1 1 > $T/aufnahme.txt 2>&1; tail -1 $T/aufnahme.txt
$B/test_mitschnitt zeige $T/m.txt 1 > $T/zeige.txt 2>&1; python3 -I $KK/test/kern/echt_bloecke.py $T/zeige.txt > $T/ist.txt
for d in "$EN:soll" "$T/ist.txt:ist2"; do sed -E "s/\xc2\xa0/ /g; s/ +/ /g" "${d%:*}" > $T/${d##*:}.txt; done   # besondere Leerzeichen in Sonys Namen zählen nicht
if diff -u $T/soll.txt $T/ist2.txt > $T/diff.txt; then echo "OK   Suche am Nachbau: alle $(wc -l < $T/ist.txt) Blöcke wie auf der echten .44"; else echo "FAIL Suche am Nachbau: $(grep -c '^[-+][^-+]' $T/diff.txt) Zeilen anders als auf der echten .44"; grep '^[-+][^-+]' $T/diff.txt | head -20 | cut -c1-220; RC=1; fi
# Gegenprobe: ein absichtlicher Schaden muss auffallen, sonst taugt die Prüfung nichts
for g in datei inhalt zeile; do GEGENPROBE=$g NACHBAU_ART=0 python3 $KK/test/nachbau/nachbau_pruefen.py $V $T $B/test_nachbau loeschen 7 1 1 > $T/gegen_$g.txt 2>&1
  if grep -q "^FAIL loeschen 7: " $T/gegen_$g.txt; then echo "OK   Gegenprobe ($g) bemerkt: $(grep '^FAIL loeschen 7' $T/gegen_$g.txt | cut -c18-140)"; else echo "FAIL Gegenprobe ($g): Schaden nicht bemerkt"; RC=1; fi; done
# 2. zufällig auswählen und löschen, 3. sichern, löschen, zurückholen
P=$(( $(nproc) * 3 / 4 )); python3 -I $KK/test/nachbau/nachbau_pruefen.py $V $T $B/test_nachbau loeschen $START $NL $P || RC=1
[ $NR -gt 0 ] && { python3 -I $KK/test/nachbau/nachbau_pruefen.py $V $T $B/test_nachbau rund $START $NR $(( P / 2 )) || RC=1; }
date "+%Y-%m-%d %H:%M:%S Ende"; exit $RC
