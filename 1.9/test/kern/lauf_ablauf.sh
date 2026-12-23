#!/bin/bash
# 1.0.7: Vergleich Eintrag für Eintrag mit 1.0.5 - Bereiche wie 1.0.6 (6 Bereiche); die neue Einteilung prüfen test_download/test_sony/test_bereiche
export PLAYDEN_WEB=zu   # NEU 1.0.10 (12.11.2026): Playden gilt im Test als geschlossen (zugriff_datei.c d_playden_web)
# NEU 1.1 (15.11.2026): ohne den Vergleichsmodus 1.0.6 (PS5C_BEREICHE_106) - verglichen wird mit den festen Erwartungen von 1.1 in
# test/ref11 (erzeugt aus dem geprüften Stand, Abweichungen zu 1.0.5 einzeln durchgesehen). Gewollte Änderung: test/kern/soll11_uebernehmen.sh
# Vergleich F: Bedienabläufe (kern/ablauf.c) gegen die festen Erwartungen von 1.1 (läuft in WSL)
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/ab; E=$KK/test/kern/ergebnis/ablauf; RF=$KK/test/ref105; RS=$KK/test/ref11/ablauf
mkdir -p "$K/test/kern/ergebnis/ablauf" $B $T
exec > "$K/test/kern/ergebnis/ablauf.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_ablauf.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_ablauf || { echo BAU FEHLGESCHLAGEN; exit 1; }
# 1.0.5-Protokoll: Uhrzeit weg, nur ab "=== ABLAUF"
norm_ref() { tr -d '\r' < "$1" | sed -E 's/^\[[0-9]{2}:[0-9]{2}:[0-9]{2}\] //' | sed -n '/^=== ABLAUF$/,$p' | grep -v -x -E 'Ende\.|End\.'; }
# 1.4 (25.11.2026): die Strichart zählt beim Vergleich nicht (lange Striche seit 1.4)
ab_weg() { grep -v -E 'Abgleich vorher/nachher nur teilweise möglich: |Check before/after only partly possible: |Abgleich vorher/nachher: .*(sonst nichts verändert|nicht möglich)|Check before/after: .*(nothing else changed|not possible)|Abgleich: [0-9]+ Ordner ließen sich nachher nicht lesen|Check: [0-9]+ folders could not be read afterwards|^L.schen fertig: Arbeitsspeicher |^deleting finished: memory |^(LOG: )?Store-Bildercache: [0-9]+ Ordner, davon passen |^(LOG: )?Store image cache: [0-9]+ folders, '; }   # 1.9 (20.12.2026): Zuordnung des Store-Bildercaches fürs Protokoll (GitHub #9)   # 1.8: Speicher-Zeile nach dem Löschen (Arbeitsplan Punkt 1)   # NEU 1.6 (Fundament): Abgleich-Zeilen gehören nicht zur alten Soll-Ausgabe
etik() { sed -E 's/(Store-Bildercache \(|Store image cache \(|Infos zu Spielen auf USB-Platten \(|Info on games on USB drives \()([0-9.,]+), (lädt die PS5 neu|re-downloaded by the PS5|legt die PS5 neu an|recreated by the PS5)\)/\1\2)/g'; }   # 1.9 (20.12.2026): kürzere Bezeichnung (GitHub #9)
norm_c() { tr -d '\r' < "$1" | sed 's/ – / - /g' | sed -n '/^=== ABLAUF$/,$p' | ab_weg | etik; }
# NEU 1.1 (U11, gewollt): Einzahl "1 Eintrag"/"1 entry" statt "1 Einträge"/"1 entries" wie in 1.0.5.
# Nur diese Stellen werden in der 1.0.5-Ausgabe auf die Einzahl gebracht, alles andere bleibt Zeichen für Zeichen verglichen.
EZ='s/(^|[^0-9.,])1 Einträge/\11 Eintrag/g; s/(^|[^0-9.,])1 entries/\11 entry/g; s/(^|[^0-9.,])1 M\.2 SSD entries/\11 M.2 SSD entry/g'
# 1.0.6 Fix (30.10.2026, gewollt): Schritt 3 der Schluss-Anleitung nennt jetzt genau die Menünamen von Sony
DBT="s/3\\. Controller per USB anstecken und 'Datenbank neu erstellen' wählen\\./3. Controller per USB anstecken: „Cache leeren und Datenbank neu erstellen“ → „Datenbank neu aufbauen“./; s/3\\. Connect the controller via USB and choose 'Rebuild Database'\\./3. Connect the controller via USB: 'Clear Cache and Rebuild Database' → 'Rebuild Database'./"
norm_ez() { sed -E "$EZ" | sed -E "$DBT"; }
ez_zahl=0
# Testumgebung (wie Schritt 5): Das nachgestellte ShadowMount schreibt nach dem Stopp seine debug.log - unter
# Windows mit \r\n, unter Linux mit \n (1 Byte je Zeile). Nach dem Löschen werden darum nur die Byte-Zahlen
# von "shadowmount" und der Kopf von Bereich 6 ausgeblendet (Anzahl der Einträge bleibt verglichen).
norm_sm() { awk '/^FERTIG /{nach=1} nach && /^KOPF \[6\]/{sub(/ · [0-9.,]+ [A-Za-z]+\)/," · N)")} nach && /^  \[.\] shadowmount   /{sub(/   [0-9.,]+ [A-Za-z]+$/,"   N")} {print}'; }
norm_baum() { tr -d '\r' < "$1" | awk '$1=="d"{$2=0} $3=="user/data/shadowmount/debug.log"{$2="X"} {print}' | LC_ALL=C sort; }
f=0; n=0
# 1.0.10 (da_Chris86 12.11.2026: Rechenleistung des Mini-PCs nutzen): jedes Szenario läuft gleichzeitig mit eigenem Arbeitsordner
# ($TS/<Teil>_<Name>_...); Ausgabe und Zählung danach in der bisherigen Reihenfolge. Inhalt der Prüfungen unverändert.
TS=$T
a1() {
  local s=$1 baum=$2 sp=$3 name=$(basename $1 .txt) f=0 n=0; local T=$TS/a1_${name}_${baum}_$sp; mkdir -p $T
      n=$((n+1))
      (echo "SPRACHE $sp"; cat $s) > $T/sz.txt
      rm -rf $T/w; cp -r $RF/$baum $T/w
      (cd $T; RMDA=1 FAKESM=1 timeout 600 $B/test_ablauf $T/sz.txt $T > $E/${sp}_${baum}_${name}.out 2>&1)
      (cd $T/w && find . -printf '%y %s %P\n') > $E/${sp}_${baum}_${name}.baum
      a=GLEICH; cmp -s <(norm_c "$RS/${sp}_${baum}_${name}.out" | norm_sm) <(norm_c $E/${sp}_${baum}_${name}.out | norm_sm) || a=UNTERSCHIED
      b=GLEICH; cmp -s <(norm_baum "$RS/${sp}_${baum}_${name}.baum") <(norm_baum $E/${sp}_${baum}_${name}.baum) || b=UNTERSCHIED
      echo "$baum $name $sp: Ablauf $a, Endzustand $b  ($(grep -c '^DIALOG' $E/${sp}_${baum}_${name}.out) Fragen)"
      if [ $a != GLEICH ]; then f=$((f+1)); diff <(norm_c "$RS/${sp}_${baum}_${name}.out" | norm_sm) <(norm_c $E/${sp}_${baum}_${name}.out | norm_sm) | head -30; fi
      if [ $b != GLEICH ]; then f=$((f+1)); diff <(norm_baum "$RS/${sp}_${baum}_${name}.baum") <(norm_baum $E/${sp}_${baum}_${name}.baum) | head -10; fi
      # NEU 1.1: jedes Szenario muss genau aufgehen (alle Antworten verbraucht, nichts fehlt) - bis 1.0.10 sicherte das der Vergleich mit 1.0.5
      grep -q "^ENDE fehler=0" $E/${sp}_${baum}_${name}.out || { echo "FAIL $baum $name $sp: Szenario geht nicht auf ($(grep -E '^ENDE|^FEHLT|^UNBENUTZTE' $E/${sp}_${baum}_${name}.out | head -3 | tr '\n' ' '))"; f=$((f+1)); }
  echo "$n $f 0" > $T/_z
}
a2() {
  local name=$1 sp=$2 f=0; local T=$TS/a2_${name}_$sp; mkdir -p $T
    (echo "SPRACHE $sp"; cat $KK/test/ablauf/$name.txt) > $T/sz.txt
    rm -rf $T/w; cp -r $RF/root9 $T/w
    (cd $T/w && find . -printf '%y %s %P\n' | LC_ALL=C sort) > $T/vorher.baum
    (cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 600 $B/test_ablauf $T/sz.txt $T > $E/sim_${sp}_${name}.out 2>&1)
    (cd $T/w && find . -printf '%y %s %P\n' | LC_ALL=C sort) > $T/nachher.baum
    ok=1
    cmp -s $T/vorher.baum $T/nachher.baum || { echo "FAIL $name $sp: Platte verändert"; ok=0; }
    grep -q "^  | SIMULATION" $E/sim_${sp}_${name}.out || { echo "FAIL $name $sp: Abschlussfrage ohne SIMULATION"; ok=0; }
    grep -q "^FERTIG SIMULATION" $E/sim_${sp}_${name}.out || { echo "FAIL $name $sp: Fertig-Meldung ohne SIMULATION"; ok=0; }
    if grep -E "^  (gelöscht|deleted) " $E/sim_${sp}_${name}.out | head -1 | grep -q .; then echo "FAIL $name $sp: Protokoll sagt 'gelöscht'"; ok=0; fi
    grep -q "^STAND SIMULATION" $E/sim_${sp}_${name}.out || { echo "FAIL $name $sp: Statuszeile ohne SIMULATION"; ok=0; }
    grep -q "^> ABLAUF ENDE verbunden=True" $E/sim_${sp}_${name}.out || { echo "FAIL $name $sp: nach der Simulation keine gültige Liste (neue Verbindung + Suche)"; ok=0; }
    if [ $name = b1_auswahl_kacheln ]; then
      # nach der Simulation zeigt die Liste wieder den echten Stand (dieselben Einträge wie vorher)
      awk '/^> ZEIGE/{z++} z==1 && /^  \[/' $E/sim_${sp}_${name}.out | cut -c7- | sed -E 's/  \[gesperrt\]  \{(Geht mit dem Spiel weg.|Goes with the game.|Geht nur zusammen mit dem Spiel weg – wähle dafür das Spiel.|Goes only together with the game – select the game for that.)\}//' > $T/l1; awk '/^> ZEIGE/{z++} z==2 && /^  \[/' $E/sim_${sp}_${name}.out | cut -c7- | sed -E 's/  \[gesperrt\]  \{(Geht mit dem Spiel weg.|Goes with the game.|Geht nur zusammen mit dem Spiel weg – wähle dafür das Spiel.|Goes only together with the game – select the game for that.)\}//' > $T/l2
      cmp -s $T/l1 $T/l2 && [ -s $T/l1 ] || { echo "FAIL $name $sp: Liste nach der Simulation nicht wie vorher"; ok=0; }
    fi
    [ $ok = 1 ] && echo "OK   $name $sp: Platte unverändert, SIMULATION in Frage/Statuszeile/Fertig, kein 'gelöscht' ($(grep -c -E '^  (würde gelöscht|would be deleted)' $E/sim_${sp}_${name}.out) x 'würde gelöscht')" || f=$((f+1))
  echo "0 $f 0" > $T/_z
}
# NEU 1.0.8 (Arbeitsplan 5.1a, Codex-Prüfung 76): die Frage "Außerhalb der internen SSD" mit den Bereichen von 1.0.8 (F2) - die Vergleiche
# oben liefen bis 1.0.10 mit den Bereichen von 1.0.6 und kamen an dieser Stelle nie vorbei. Szenarien in test/ablauf_108: nur eine
# Datei, ein Ordner, ohne gezählte Größen, eine ShadowMount-Spieldatei. Was in der Frage stehen muss (und was nicht), steht im Szenario
# (# ERWARTET_DE/_EN, # NICHT_DE/_EN). Jedes Szenario bricht an der Frage ab - die Platte muss danach unverändert sein.
a3() {
  local s=$1 sp=$2 name=$(basename $1 .txt) f=0; local T=$TS/a3_${name}_$sp SP=$(echo $2 | tr a-z A-Z); mkdir -p $T
    (echo "SPRACHE $sp"; cat $s) > $T/sz.txt
    rm -rf $T/w; cp -r $RF/root9 $T/w
    (cd $T/w && find . -printf '%y %s %P\n' | LC_ALL=C sort) > $T/vorher.baum
    (cd $T; RMDA=1 FAKESM=1 timeout 600 $B/test_ablauf $T/sz.txt $T > $E/f2_${sp}_${name}.out 2>&1)
    (cd $T/w && find . -printf '%y %s %P\n' | LC_ALL=C sort) > $T/nachher.baum
    ok=1; ne=0
    while IFS= read -r z; do ne=$((ne+1)); grep -q -F -- "$z" $E/f2_${sp}_${name}.out || { echo "FAIL f2 $name $sp: fehlt: $z"; ok=0; }; done < <(sed -n "s/^# ERWARTET_$SP: //p" $s)
    while IFS= read -r z; do grep -q -F -- "$z" $E/f2_${sp}_${name}.out && { echo "FAIL f2 $name $sp: steht da: $z"; ok=0; }; done < <(sed -n "s/^# NICHT_$SP: //p" $s)
    [ $ne -gt 0 ] || { echo "FAIL f2 $name $sp: keine erwarteten Sätze im Szenario"; ok=0; }
    cmp -s $T/vorher.baum $T/nachher.baum || { echo "FAIL f2 $name $sp: Platte verändert (abgebrochen - darf nichts löschen)"; ok=0; }
    grep -q "^ENDE fehler=0" $E/f2_${sp}_${name}.out || { echo "FAIL f2 $name $sp: $(grep -E '^ENDE|^FEHLT|^NICHT WÄHLBAR|^UNBENUTZTE' $E/f2_${sp}_${name}.out | head -3 | tr '\n' ' ')"; ok=0; }
    [ $ok = 1 ] && echo "OK   f2 $name $sp ($ne erwartete Sätze, Platte unverändert)" || f=$((f+1))
  echo "0 $f 0" > $T/_z
}
# alle Szenarien gleichzeitig starten, danach in der bisherigen Reihenfolge ausgeben und zählen
# NEU 1.1: welche Szenarien auch auf gen1 laufen, stand bis 1.0.10 in den 1.0.5-Ausgaben - jetzt hier fest
baeume() { case $1 in a3_komplett|a4_komplett_m2) echo "root9 gen1";; *) echo root9;; esac; }
L1=""; for s in $KK/test/ablauf/*.txt; do for baum in $(baeume $(basename $s .txt)); do for sp in de en; do L1="$L1 a1_$(basename $s .txt)_${baum}_$sp"; a1 $s $baum $sp > $TS/_aus_a1_$(basename $s .txt)_${baum}_$sp.txt 2>&1 & done; done; done
L2=""; for name in a3_komplett a4_komplett_m2 b1_auswahl_kacheln; do for sp in de en; do L2="$L2 a2_${name}_$sp"; a2 $name $sp > $TS/_aus_a2_${name}_$sp.txt 2>&1 & done; done
L3=""; for s in $KK/test/ablauf_108/*.txt; do for sp in de en; do L3="$L3 a3_$(basename $s .txt)_$sp"; a3 $s $sp > $TS/_aus_a3_$(basename $s .txt)_$sp.txt 2>&1 & done; done
wait
zaehlen() { local z; z=$(cat $TS/$1/_z 2>/dev/null) || z="0 1 0"; set -- $z; n=$((n+$1)); f=$((f+$2)); ez_zahl=$((ez_zahl+$3)); }
for j in $L1; do cat $TS/_aus_$j.txt; zaehlen $j; done
echo "Szenarien: $n"
# Simulation: dieselben Abläufe mit SIM=1 -> Platte unverändert, überall SIMULATION
echo "== Simulation"
for j in $L2; do cat $TS/_aus_$j.txt; zaehlen $j; done
# NEU 1.0.8 (Arbeitsplan 5.1a, Codex-Prüfung 76): die Frage "Außerhalb der internen SSD" mit den Bereichen von 1.0.8 (F2), siehe a3
echo "== Frage außerhalb der internen SSD (1.0.8)"
for j in $L3; do cat $TS/_aus_$j.txt; zaehlen $j; done
echo "FEHLERZAHL $f"
date "+%Y-%m-%d %H:%M:%S FERTIG"
