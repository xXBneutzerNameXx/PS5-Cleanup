#!/bin/bash
# NEU 2.0 (26.12.2026, da_Chris86 22:03: "Schau doch mal nach, was in 1.9 funktioniert hat"): Abgleich 1.9 <-> 2.0 auf DENSELBEN echten
# Konsolendaten (Testbaum echt_43 = PS5 Pro .43, FW 14.23, echt43_baum.py + Zeilen aus Sonys Listen echt43_db.txt). test_abgleich19.c wird
# zweimal gebaut - mit dem Kern aus git-Tag v1.9 (git archive, nur lesen) und mit dem Kern dieses Stands - beide laufen auf demselben Baum;
# abgleich19_vergleich.py meldet jede Abweichung (Erkennung, Zuordnung, Haken/Block-Haken = was gelöscht wird, Sperre/Ampel, Bilder, Text).
# Gewollte stehen mit Begründung in abgleich19_gewollt.txt, jede andere ist ein FAIL. Läuft in WSL.
#   ABGLEICH19_REPO    git-Archiv mit dem Tag v1.9 (lauf_alle_schnell.sh gibt es vor; sonst der Ordner über dem Projekt)
#   ABGLEICH19_KERN20  anderer 2.0-Kern (Ordner, z. B. ein committeter Stand aus git archive) - sonst kern/ dieses Projekts
#   ABGLEICH19_ERG     anderer Ergebnisordner (sonst test/kern/ergebnis): abgleich19.log, Rohausgaben abgleich19_19.txt / abgleich19_20.txt
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.0}"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/abgleich19; T=$HOME/ps5c-test/abgleich19
EG="${ABGLEICH19_ERG:-$K/test/kern/ergebnis}"   # Ergebnisordner (eigener Lauf: anderswohin)
mkdir -p "$EG" $B $T
exec > "$EG/abgleich19.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
export PS5C_TITELLISTE_AUS=1 PLAYDEN_WEB=zu RMDA=1 FAKESM=1 MEDIEN=1 SPIELSTAND=1
R="${ABGLEICH19_REPO:-$(dirname "$K")}"
rm -rf $T/k19 $T/w $T/r19 $T/r20; mkdir -p $T/k19 $T/r19 $T/r20
git -C "$R" archive v1.9 1.9/kern | tar -x -C $T/k19 && [ -f $T/k19/1.9/kern/kern.h ] || { echo "FAIL Kern 1.9 nicht aus git-Tag v1.9 holbar (ABGLEICH19_REPO=$R)"; exit 1; }
K19=$T/k19/1.9/kern; K20="${ABGLEICH19_KERN20:-$KK/kern}"
echo "INFO Kern 1.9: git-Tag v1.9 ($(git -C "$R" rev-parse --short v1.9)), Kern 2.0: $K20"
python3 -I $KK/test/kern/echt43_baum.py $T/w || { echo "FAIL Testbaum"; exit 1; }
F="-O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson"
bau() { gcc $F $3 -I"$1" $(ls "$1"/*.c | tr "\n" " ") $KK/bau/cjson/cJSON.c $KK/test/kern/test_abgleich19.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/$2; }
bau $K19 t19 "" & P1=$!; bau "$K20" t20 -DV20 & P2=$!
wait $P1 || { echo "BAU KERN19 FEHLGESCHLAGEN"; exit 1; }
wait $P2 || { echo "BAU KERN20 FEHLGESCHLAGEN"; exit 1; }
for v in 19 20; do (cd $T/r$v; $B/t$v $T/w $KK/test/kern/echt43_db.txt > $T/o$v.txt 2> $T/e$v.txt; echo $? > $T/rc$v) & done; wait
RC=0
for v in 19 20; do
  [ "$(cat $T/rc$v)" = 0 ] || { echo "FAIL Lauf mit Kern $v endete mit $(cat $T/rc$v)"; grep -a "^FAIL" $T/o$v.txt; tail -3 $T/e$v.txt; RC=1; }
  echo "INFO Kern $v: $(grep -c "^E" $T/o$v.txt) Einträge, $(grep -c "^H" $T/o$v.txt) Haken, $(grep -c "^B" $T/o$v.txt) Block-Haken"
done
cp $T/o19.txt "$EG/abgleich19_19.txt"; cp $T/o20.txt "$EG/abgleich19_20.txt"
python3 -I $KK/test/kern/abgleich19_vergleich.py $T/w $T/o19.txt $T/o20.txt $KK/test/kern/abgleich19_gewollt.txt || RC=1
# Selbstprüfung: ein aus der 2.0-Ausgabe entfernter Eintrag (Spiel GTA VI) muss als Abweichung auffallen
grep -v -P '^E	/system_data/priv/appmeta/PPSA38500 ' $T/o20.txt > $T/o20_falle.txt
f=$(python3 -I $KK/test/kern/abgleich19_vergleich.py $T/w $T/o19.txt $T/o20_falle.txt $KK/test/kern/abgleich19_gewollt.txt | grep -c "^FAIL ABWEICHUNG ERKENNUNG.*PPSA38500.*2.0: nicht angeboten")
if [ "$f" -ge 1 ]; then echo "OK   Selbstprüfung: ein fehlender Eintrag fällt als Abweichung auf"; else echo "FAIL Selbstprüfung: fehlender Eintrag NICHT erkannt"; RC=1; fi
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
