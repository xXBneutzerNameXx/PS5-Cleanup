#!/bin/bash
# PS5 Cleanup - Test "nur Bibliothek" (NEU 2.1, F-081 und Namen aus Sonys Bibliothek). Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-bau/bibliothek; RC=0; unset PS5C_TITELLISTE_AUS; mkdir -p "$K/test/kern/ergebnis" $B; rm -rf $T; mkdir -p $T
exec > "$K/test/kern/ergebnis/bibliothek.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -Wall $KK/test/kern/test_db_meldung.c -o $B/test_db_meldung && $B/test_db_meldung || echo "FAIL Meldungen von integrity_check (test_db_meldung)"   # NEU 2.1 (Prüfung 799)
gcc -O1 -Wall -Wextra -fsanitize=address,undefined $KK/test/kern/test_spst_benutzt.c -o $B/test_spst_benutzt && $B/test_spst_benutzt || { echo "FAIL Spielstand in Benutzung (test_spst_benutzt)"; RC=1; }   # NEU 2.1 (F-119)
gcc -O1 -w -c $KK/db/db_sqlite.c -o $B/db_sqlite_bib.o || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/db/db_pruefen.c $KK/db/db_lesen.c $B/db_sqlite_bib.o $KK/bau/cjson/cJSON.c $KK/test/kern/test_bibliothek.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_bibliothek || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
for l in normal alt loeschen seiten weg; do
  echo "==== $l"; mkdir -p $T/$l; python3 -I $KK/test/kern/bibliothek_baum.py $T/$l $l || { echo "FAIL Testbaum $l"; RC=1; continue; }
  V=$(cd $T/$l/system_data; sha256sum priv/mms/app.db priv/mms/appinfo.db savedata*/*/db/user/savedata.db)
  (cd $T; $B/test_bibliothek $T/$l $l) > $T/$l.txt; r=$?; grep -v "^LOG:" $T/$l.txt; [ $r = 0 ] || RC=1
  [ "$V" = "$(cd $T/$l/system_data; sha256sum priv/mms/app.db priv/mms/appinfo.db savedata*/*/db/user/savedata.db)" ] && echo "OK   $l: Sonys Datenbanken Byte für Byte unverändert" || { echo "FAIL $l: Sonys Datenbank verändert"; RC=1; }
done
grep -a "an Sony vorbei\|deleted outside Sony" $T/loeschen.txt && { echo "FAIL Protokoll behauptet, die Spiele seien an Sony vorbei gelöscht"; RC=1; }
grep "^LOG:" $T/loeschen.txt | grep -a "gelöscht  \|unverändert  \|TEILWEISE\|FEHLER" | sed 's/^/INFO /' | head -40
# NEU 2.1 (Frühwarnung, da_Chris86 1.1.2027): meldet das Nachschauen einen geänderten Aufbau von Sonys Listen - und nur den?
gcc -O1 -g -Wall -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson $KERN $KK/db/db_pruefen.c $KK/db/db_lesen.c $B/db_sqlite_bib.o $KK/bau/cjson/cJSON.c $KK/test/kern/test_vorpruefung.c \
   -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_vorpruefung || { echo "FAIL BAU Frühwarnung"; RC=1; }
python3 -I $KK/test/kern/vorpruefung_baum.py $T/vp gut zweikonten spalte tabelle fremd fremdleer ausloeser kstuff
vp() { $B/test_vorpruefung $T/vp/$1 > $T/vp_$1.txt 2>&1; }
ist() { vp $1; grep -q "^VP app.db [0-9a-f]* $2\$" $T/vp_$1.txt && echo "OK   Frühwarnung $1: $2" || { echo "FAIL Frühwarnung $1"; cat $T/vp_$1.txt; RC=1; }; }
ist gut "-"; ist zweikonten "-"; ist kstuff "-"; ist fremdleer "-"; ist spalte "Spalte fehlt: tbl_contentinfo.titleId"; ist tabelle "Tabelle fehlt: tbl_conceptmetadata"
ist fremd "unbekannte Tabelle nennt Titel: tbl_neu_#"; ist ausloeser "unbekannter Auslöser fremd_# auf tbl_contentinfo"
[ "$(grep '^VP app.db' $T/vp_gut.txt)" = "$(grep '^VP app.db' $T/vp_zweikonten.txt)" ] && echo "OK   Kennzahl hängt nicht an der Zahl der Konten" || { echo "FAIL Kennzahl je Konto anders"; RC=1; }
[ "$(grep '^VP app.db' $T/vp_gut.txt | cut -d' ' -f3)" != "$(grep '^VP app.db' $T/vp_spalte.txt | cut -d' ' -f3)" ] && echo "OK   anderer Aufbau, andere Kennzahl" || { echo "FAIL Kennzahl bleibt gleich"; RC=1; }
grep -hq "1122334455\|PPSA99001" $T/vp_*.txt && { echo "FAIL Frühwarnung nennt Konto oder Spiel"; RC=1; } || echo "OK   Frühwarnung nennt weder Konto noch Spiel"
grep -hc "^OK   Fristen" $T/vp_gut.txt | grep -q 1 && echo "OK   Fristen" || { echo "FAIL Fristen"; RC=1; }
echo "FEHLERZAHL $RC"; date "+%Y-%m-%d %H:%M:%S Ende"; exit $RC
