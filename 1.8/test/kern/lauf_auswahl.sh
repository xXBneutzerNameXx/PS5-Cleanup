#!/bin/bash
# NEU 1.3 (21.11.2026): Löschliste je Auswahlweg - einzeln, Block-Haken, ganzer Bereich, Alles bereinigen (test_auswahl.c) - läuft in WSL
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.8}"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/auswahl; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/auswahl.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_auswahl.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_auswahl || { echo BAU FEHLGESCHLAGEN; exit 1; }
# Baum wie test_zuordnung (Lauf 0): Nachbau root9 + viele Programme, Kacheln, Spieldateien, Playden, erkannte Ordner, Sicherungen
rm -rf $T/w $T/t[0-9]* $T/g[0-9]*; cp -r $RF/root9 $T/w; python3 -I $KK/test/kern/zuordnung_baum.py $T/w || { echo "FAIL Testbaum"; exit 1; }
# NEU 1.8 (11.12.2026, Gesamttest schneller): die Läufe auf N gleichzeitige Teile verteilen (test_auswahl TEIL=i/N), Prüfung und
# Gegenprobe gleichzeitig. Vorher lief alles nacheinander auf einem Kern (400 s, längste Gruppe des Gesamttests).
N=${AUSWAHL_TEILE:-$(( $(nproc) / 4 ))}; [ "$N" -lt 2 ] && N=2
echo "INFO $N Teile, Prüfung und Gegenprobe gleichzeitig ($((2*N)) Prozesse)"
for i in $(seq 0 $((N-1))); do
  mkdir -p $T/t$i $T/g$i
  (cd $T/t$i; TEIL=$i/$N RMDA=1 FAKESM=1 PLAYDEN_WEB=zu $B/test_auswahl $T > $T/t$i.out 2>&1; echo $? > $T/t$i.rc) &
  (cd $T/g$i; TEIL=$i/$N GEGENPROBE=1 RMDA=1 FAKESM=1 PLAYDEN_WEB=zu $B/test_auswahl $T > $T/g$i.out 2>&1; echo $? > $T/g$i.rc) &
done
wait
RC=0
for i in $(seq 0 $((N-1))); do
  grep -v "^LOG:" $T/t$i.out | sed -E "/^(OK|FAIL)/ s/\$/ (Teil $i\/$N)/"
  [ "$(cat $T/t$i.rc 2>/dev/null)" = "0" ] || { echo "FAIL Teil $i/$N endete mit $(cat $T/t$i.rc 2>/dev/null || echo ?)"; RC=1; }
done
# Vollständigkeit: alle Teile sehen dieselbe Zahl Kandidaten, zusammen haben sie jeden genau einmal gemacht
for x in t g; do
  K=$(cat $T/$x*.out | sed -n "s/^INFO Teil [0-9]*\/$N: [0-9]* von \([0-9]*\) Kandidaten$/\1/p" | sort -u)
  M=$(cat $T/$x*.out | sed -n "s/^INFO Teil [0-9]*\/$N: \([0-9]*\) von .*/\1/p" | awk '{s+=$1} END{print s+0}')
  n=$(cat $T/$x*.out | grep -c "^INFO Teil [0-9]*/$N: ")
  w=$([ $x = t ] && echo Prüfung || echo Gegenprobe)
  if [ "$n" -eq "$N" ] && [ "$(echo "$K" | wc -l)" -eq 1 ] && [ -n "$K" ] && [ "$M" -eq "$K" ]; then echo "OK   $w: alle $N Teile zusammen $M von $K Kandidaten, keiner fehlt"
  else echo "FAIL $w: Teile unvollständig ($n von $N gemeldet, Kandidaten '$(echo $K)', gemacht $M)"; RC=1; fi
done
echo "INFO zusammen $(cat $T/t*.out | sed -n 's/^INFO \([0-9]*\) Löschläufe.*/\1/p' | awk '{s+=$1} END{print s+0}') Löschläufe, $(cat $T/t*.out | sed -n 's/^INFO [0-9]* Löschläufe, \([0-9]*\) Buchungen.*/\1/p' | awk '{s+=$1} END{print s+0}') Buchungen geprüft"
# Gegenprobe: fehlt der Prüfung ein gewählter Eintrag, muss sie anschlagen - sonst prüft der Test nichts
G=$(cat $T/g*.out | grep -c "^FAIL .*liegt in keinem gewählten Eintrag")
[ "$G" -gt 100 ] && echo "OK   Gegenprobe: ohne den ersten gewählten Eintrag schlägt die Prüfung $G Mal an" || { echo "FAIL Gegenprobe: Prüfung schlägt nur $G Mal an"; RC=1; }
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
