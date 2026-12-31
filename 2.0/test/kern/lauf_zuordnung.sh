#!/bin/bash
# Test "PKG- und ELF-Dateien bei ihrem Spiel bzw. Programm" (PS5-Test 06.11.2026, Befunde 2, 12, 14; da_Chris86 17:47) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.0"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/zuo; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/zuordnung.log" 2>&1
set -o pipefail; RC=0
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
# NEU 1.0.10: die echte Bereinigung von Sonys Datenbank (app/spielstand_db.c) - gleiche Schalter wie in lauf_sauber.sh (nur einmal übersetzt)
gcc -O2 -g -Wall -std=gnu11 -D_DEFAULT_SOURCE -c $KK/app/spielstand_db.c -o $B/spielstand_db_zuo.o || { echo BAU FEHLGESCHLAGEN spielstand_db; exit 1; }
# NEU 2.0 (27.12.2026): seit der Entscheidung E-2712-13 stehen bis 40 PKG-Dateien je Art einzeln da. Das Zusammenfassen selbst (Zeile mit mehreren
# Dateien, doppelt, Reihenfolge, 2000 Dateien) prüfen die Läufe 0-12 weiter unverändert mit der alten Grenze 5; Lauf 27 läuft mit der echten Grenze.
# NEU 1.8: beide Programme gleichzeitig übersetzen (das zweite mit höchstens 1000 PKG-Dateien je Suche, für Lauf 3)
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DPKG_EINZELN_MAX=5 -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_zuordnung.c $B/spielstand_db_zuo.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_zuordnung & P1=$!
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DPKG_EINZELN_MAX=5 -DPKG_DATEIEN_MAX=1000 -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_zuordnung.c $B/spielstand_db_zuo.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_zuordnung_1000 & P2=$!
# NEU 1.8: drittes Programm für Lauf 13 - Zuordnung über die Programme liest höchstens 200 KB je Datei
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DBELEG_DATEI_MAX=200000 -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_zuordnung.c $B/spielstand_db_zuo.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_zuordnung_beleg & P3=$!
# Prüfung 758: viertes Programm mit der echten Grenze (wie ausgeliefert) für Lauf 0e
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_zuordnung.c $B/spielstand_db_zuo.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_zuordnung_echt & P4=$!
wait $P4 || { echo BAU FEHLGESCHLAGEN; exit 1; }; wait $P1 || { echo BAU FEHLGESCHLAGEN; exit 1; }; wait $P2 || { echo BAU FEHLGESCHLAGEN; exit 1; }; wait $P3 || { echo BAU FEHLGESCHLAGEN; exit 1; }
# NEU 1.8 (11.12.2026, Gesamttest schneller): die Läufe gleichzeitig statt nacheinander (zuordnung war mit ~300 s die drittlängste Gruppe).
# Jeder Lauf bekommt seinen eigenen Testbaum (<ordner>/w2) und sein eigenes Arbeitsverzeichnis; Lauf 2 und 3 bleiben nacheinander auf
# demselben Baum (wie vorher). Ausgabe je Lauf am Stück, in der alten Reihenfolge.
l0() {   # $1 Ordner, $2 Programm
local T=$1; mkdir -p $T
rm -rf $T/w; cp -r $RF/root9 $T/w; python3 -I $KK/test/kern/zuordnung_baum.py $T/w || { echo "FAIL Testbaum"; RC=1; return; }
rm -rf $T/kz $T/kz_vorher; python3 -I $KK/test/kern/kachel_db_baum.py $T/kz normal || { echo "FAIL Test-Datenbank"; RC=1; return; }; cp -r $T/kz $T/kz_vorher
(cd $T; RMDA=1 FAKESM=1 PLAYDEN_WEB=zu $B/$2 $T 0) | grep -v "^LOG:" || RC=1
V=$(python3 -I $KK/test/kern/kachel_db_vergleich.py $T/kz_vorher $T/kz KOPI0000); echo "$V" | sed 's/^/INFO   /'
[ "$(echo "$V" | grep -c '^GLEICH')" = 3 ] && echo "OK   ganzer Ablauf: Sonys Test-Datenbank danach - KOPI00001/KOPI00002 überall weg, jede andere Zeile gleich, beide heil" || { echo "FAIL ganzer Ablauf: Sonys Test-Datenbank"; RC=1; }
}
l23() {
  local D=$T/l2; rm -rf $D; mkdir -p $D
  # Lauf 2: 2000 PKG-Dateien
  cp -r $RF/root9 $D/w2; python3 -I $KK/test/kern/zuordnung_baum.py $D/w2 viele || { echo "FAIL Testbaum 2000"; RC=1; return; }
  (cd $D; RMDA=1 FAKESM=1 $B/test_zuordnung $D 2) | grep -v "^LOG:" || RC=1
  # Lauf 3 (Codex-Prüfung 96): dieselben 2000 PKG-Dateien, aber höchstens 1000 PKG-Dateien aus Ordnern je Suche
  (cd $D; RMDA=1 FAKESM=1 $B/test_zuordnung_1000 $D 3) | grep -v "^LOG:" || RC=1
  rm -rf $D
}
# einzeln <Lauf> <Baum-Variante> [Umgebung]: frischer Baum je Lauf
einzeln() {
  local D=$T/l$1; rm -rf $D; mkdir -p $D
  cp -r $RF/root9 $D/w2; python3 -I $KK/test/kern/zuordnung_baum.py $D/w2 $2 || { echo "FAIL Testbaum Lauf $1"; RC=1; return; }
  (cd $D; env $3 RMDA=1 FAKESM=1 $B/test_zuordnung $D $1) | grep -v "^LOG:" || RC=1
  rm -rf $D
}
einzeln13() {
  local D=$T/l13; rm -rf $D; mkdir -p $D
  cp -r $RF/root9 $D/w2; python3 -I $KK/test/kern/zuordnung_baum.py $D/w2 budget || { echo "FAIL Testbaum Lauf 13"; RC=1; return; }
  (cd $D; RMDA=1 FAKESM=1 $B/test_zuordnung_beleg $D 13) | grep -v "^LOG:" || RC=1
  rm -rf $D; mkdir -p $D   # Prüfung 668: dasselbe ohne das Wissen des Rezepts - dann darf nichts fest zugeordnet werden
  cp -r $RF/root9 $D/w2; python3 -I $KK/test/kern/zuordnung_baum.py $D/w2 budget || { echo "FAIL Testbaum Lauf 13b"; RC=1; return; }
  (cd $D; TEST_OHNE_NENNT=1 RMDA=1 FAKESM=1 $B/test_zuordnung_beleg $D 13) | grep -v "^LOG:" || RC=1
  rm -rf $D
}
strang() { local n=$1; shift; ( RC=0; a=$(date +%s); "$@"; echo $RC > $T/rc_$n; echo "INFO Lauf $n: $(( $(date +%s) - a )) s" ) > $T/o_$n.txt 2>&1 & }   # Dauer je Strang: 12.12.2026
rm -f $T/rc_* $T/o_*.txt
strang 0 l0 $T test_zuordnung
strang 0e l0 $T/l0e test_zuordnung_echt   # Prüfung 758: derselbe Lauf mit der Grenze 40
strang 2 l23
# Lauf 27 (NEU 2.0, 27.12.2026): Testbaum echt_43 mit den PKG-Dateien von GTA VI und Programmen ohne Kachel - Grenze und Erkennung wie ausgeliefert
paket27() {
  local D=$T/l27; rm -rf $D; mkdir -p $D/w2
  python3 -I $KK/test/kern/echt43_baum.py $D/w2 && python3 -I $KK/test/kern/paket27_baum.py $D/w2 || { echo "FAIL Testbaum Lauf 27"; RC=1; return; }
  (cd $D; RMDA=1 FAKESM=1 $B/test_zuordnung_beleg $D 27) | grep -v "^LOG:" || RC=1
  rm -rf $D
}
strang 27 paket27
# Lauf 4 (NEU 1.0.9, #145): ProsperoStore mit unlesbarem journal.json - nichts wird herausgelöst (wie bis 1.0.8)
# (Codex-Prüfung 138: gültiger Inhalt hinter einer Verknüpfung, die PS5 Cleanup nie öffnet - ein Lesefehler auch unter root)
strang 4 einzeln 4 store_kaputt
# Lauf 5 (Codex-Prüfung 137): ProsperoStore ohne journal.json - auch die Teile von PPSA99713 werden herausgelöst
strang 5 einzeln 5 store_ohne_journal
# Lauf 6 (Codex-Prüfung 138): ProsperoStore mit journal.json, das kein JSON ist - ebenfalls nichts herausgelöst
strang 6 einzeln 6 store_json_kaputt
# Lauf 7 (NEU 1.3): App als exFAT-Abbild mit abgebrochener FAT-Kette - nichts über Programme zugeordnet
strang 7 einzeln 7 abbild_bruch
# Lauf 8 (NEU 1.3, Codex-Prüfung 372): Hauptverzeichnis eines Abbilds nicht ganz lesbar - nichts über Programme zugeordnet
strang 8 einzeln 8 abbild_verz
# Lauf 10 (NEU 1.4, PS5-Test 29.11.2026): Bild und Block über den Namen des Programms (ps4mount, Spectrum Library)
strang 10 einzeln 10 programm_name
# Lauf 11 (NEU 1.4, PS5-Test 29.11.2026 18:16): ps4mount-Daten einer nicht mehr installierten App im Block von ps4mount
strang 11 einzeln 11 ps4mount_rest
# Lauf 12 (NEU 1.8, da_Chris86 12.12.2026 21:26): Besitzer über die Programme - gemeinsame Programmdatei zweier Apps, Kopie im Payload Manager
strang 12 einzeln 12 besitzer
# Lauf 13 (NEU 1.8, Blindtest 12.12.2026): eine hier nicht gelesene, große Programmdatei einer anderen App verhindert die Zuordnung nicht mehr
strang 13 einzeln13
# Lauf 14 (NEU 1.9, Zuordnungs-Test 16.12.2026): Ordner nennen ihr Programm selbst; Ordnername Wort für Wort im Kachelnamen
strang 14 einzeln 14 selbst
# Lauf 15 (NEU 2.0, Arbeitsplan Punkt 9 b/c): ElNino-Kachel und Store-Bilder je Spiel
strang 15 einzeln 15 elnino_store
# Lauf 9 (NEU 1.3, da_Chris86 21.11.2026 11:29): ohne Herauslösen der Kennungs-Unterordner - die Schlussprüfung muss die Daten der Apps schützen
strang 9 einzeln 9 "" TEST_OHNE_KENNUNG_UNTERORDNER=1
wait
for n in 0 0e 27 2 4 5 6 7 8 10 11 12 13 14 15 9; do   # 27.12.2026: 27 fehlte hier - sein Ergebnis zählte nicht
  cat $T/o_$n.txt
  [ "$(cat $T/rc_$n 2>/dev/null)" = "0" ] || { echo "FAIL Lauf $n meldet Fehler oder fehlt (rc $(cat $T/rc_$n 2>/dev/null || echo fehlt))"; RC=1; }
done
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $RC -ne 0 ] && echo "FAIL Testprogramm meldet Fehler (Rückgabewert)"
exit $RC
