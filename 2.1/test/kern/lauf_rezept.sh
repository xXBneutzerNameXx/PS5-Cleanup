#!/bin/bash
# PS5 Cleanup 1.0.10 - Test "Rezept lesen" (universelle Erkennung, da_Chris86 11.11.2026). Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/rezept
mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/rezept.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_rezept.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_rezept || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
rm -rf $T; mkdir -p $T; cp -r $KK/test/ref105/root9 $T/w
python3 -I $KK/test/kern/rezept_baum.py $T/w || { echo "FAIL Testbaum"; exit 1; }
(cd $T; $B/test_rezept $T); RC=$?
# NEU 2.0 (E-3012-03): Kopien von Sonys App-Datenbank im Unterordner eines Programms (ps5-db-restore legt seine in den Ordner von PS5 Upload)
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_dbkopie.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_dbkopie || { echo "FAIL BAU FEHLGESCHLAGEN test_dbkopie"; exit 1; }
for v in kachel ohne nur leer anderes eigen viele falsch; do
  rm -rf $T/db; mkdir -p $T/db; cp -r $KK/test/ref105/root9 $T/db/w; python3 -I $KK/test/kern/dbkopie_baum.py $T/db/w $v || { echo "FAIL Testbaum dbkopie $v"; RC=1; }
  (cd $T/db; TZ=Europe/Berlin $B/test_dbkopie $T/db/w $v) || RC=1
done
# NEU 2.0 (Prüfung 792): /data/horizon von Prospero Horizon - mit der App, ohne sie neben "Horizon Forbidden West", mit umbenannter Kachel
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_horizon.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_horizon || { echo "FAIL BAU FEHLGESCHLAGEN test_horizon"; exit 1; }
for v in mit ohne umbenannt; do
  rm -rf $T/hz; mkdir -p $T/hz; cp -r $KK/test/ref105/root9 $T/hz/w; python3 -I $KK/test/kern/horizon_baum.py $T/hz/w $v || { echo "FAIL Testbaum horizon $v"; RC=1; }
  (cd $T/hz; $B/test_horizon $T/hz/w $v) || RC=1
done
# NEU 2.1 (F-147): ein Ordner verschwindet zwischen zwei Blicken
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_ordner_weg.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_ordner_weg || { echo "FAIL BAU FEHLGESCHLAGEN test_ordner_weg"; exit 1; }
rm -rf $T/ow; mkdir -p $T/ow; $B/test_ordner_weg $T/ow || RC=1
# NEU 2.1 (Wächter 02.01.2027): Ordner, die sich zwei verschiedene Apps teilen (PS5LM, triaevum, longshot)
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_geteilt.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_geteilt || { echo "FAIL BAU FEHLGESCHLAGEN test_geteilt"; exit 1; }
for v in beide eine keine; do
  rm -rf $T/gt; mkdir -p $T/gt; cp -r $KK/test/ref105/root9 $T/gt/w; python3 -I $KK/test/kern/geteilt_baum.py $T/gt/w $v || { echo "FAIL Testbaum geteilt $v"; RC=1; }
  (cd $T/gt; $B/test_geteilt $T/gt/w $v) || RC=1
done
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
