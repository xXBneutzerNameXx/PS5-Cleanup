#!/bin/bash
# 1.0.7: Vergleich Eintrag für Eintrag mit 1.0.5 - Bereiche wie 1.0.6 (6 Bereiche); die neue Einteilung prüft test_bereiche
# NEU 1.1 (15.11.2026): ohne den Vergleichsmodus 1.0.6 (PS5C_BEREICHE_106) - verglichen wird mit den festen Erwartungen von 1.1 in
# test/ref11 (erzeugt aus dem geprüften Stand, Abweichungen zu 1.0.5 einzeln durchgesehen). Gewollte Änderung: test/kern/soll11_uebernehmen.sh
# Schritt 3/4: Suche + Auswahl bauen und gegen 1.0.5 vergleichen (läuft in WSL)
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test; E=$KK/test/kern/ergebnis; RF=$KK/test/ref105; RS=$KK/test/ref11/schritt3
mkdir -p "$K/test/kern/ergebnis" $B $T $B/ps5
exec > "$K/test/kern/ergebnis/schritt3.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_schritt3.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_schritt3 || { echo BAU FEHLGESCHLAGEN; exit 1; }
export PS5_PAYLOAD_SDK=$(getent passwd "$(id -un)" | cut -d: -f6)/ps5-payload-sdk-master   # 2.0: SDK-Stand master (14.00-14.42; echtes Home, Tests setzen HOME um), doku/ARBEITSPLAN_2.0.md
for f in kern_suche kern_auswahl; do $PS5_PAYLOAD_SDK/bin/prospero-clang -c -O2 -Wall -Wno-missing-field-initializers -I$KK/bau/pcre2-ps5/include -I$KK/bau/cjson $KK/kern/$f.c -o $B/ps5/$f.o && echo "PS5-Bau $f: ok"; done
$PS5_PAYLOAD_SDK/bin/prospero-clang -c -O2 $KK/bau/cjson/cJSON.c -o $B/ps5/cJSON.o && echo "PS5-Bau cJSON: ok"
echo
for art in detail auswahl; do
 for r in root9 root10w gen1 gen2 download_v1; do
  for sp in de en; do
   rm -rf $T/$r; cp -r $RF/$r $T/$r
   case $r in root10w) export FAKELINKS=user/data/hb;; gen2) export FAKELINKS=user/data/etaHEN;; *) unset FAKELINKS;; esac
   (cd $T; $B/test_schritt3 $art $T/$r $sp > $E/${sp}_${art}_${r}_c.out)
   tr -d '\r' < $RS/${sp}_${art}_${r}.out 2>/dev/null | grep -v '^FEHLERZAHL' > $E/${sp}_${art}_${r}_soll.out
   # 1.4 (25.11.2026): die Strichart zählt beim Vergleich nicht (lange Striche seit 1.4)
   if cmp -s <(sed 's/ – / - /g' $E/${sp}_${art}_${r}_soll.out) <(sed 's/ – / - /g' $E/${sp}_${art}_${r}_c.out); then echo "$art $r $sp: GLEICH ($(wc -l < $E/${sp}_${art}_${r}_c.out) Zeilen)"; else echo "$art $r $sp: UNTERSCHIED"; diff <(sed 's/ – / - /g' $E/${sp}_${art}_${r}_soll.out) <(sed 's/ – / - /g' $E/${sp}_${art}_${r}_c.out) | head -12; fi
  done
 done
done
date "+%Y-%m-%d %H:%M:%S FERTIG"
