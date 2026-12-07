#!/bin/bash
# NEU 1.6 (06.12.2026, "PS5 Cleanup soll über der Regel der PlayStation stehen", #899): je EIN Ordner der Testkonsole nicht lesbar
# (Rechte 000, wie "PS5 verweigert den Zugriff") - das Nachschauen darf deswegen NICHT ganz abbrechen. Erlaubt ist der Abbruch nur bei
# Sonys Grundordnern (Spiele, Lizenzen, Kachel-Infos, Benutzer, Erweiterungsspeicher): ohne sie wäre jedes Ergebnis falsch. Läuft in WSL.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.6"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; TS=$HOME/ps5c-test/zugriff; mkdir -p "$K/test/kern/ergebnis" $B $TS
exec > "$K/test/kern/ergebnis/zugriff.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
if [ "$(id -u)" = "0" ]; then echo "FAIL läuft als root - Rechte 000 wirken dann nicht"; echo "FEHLERZAHL 1"; exit 1; fi
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O1 -Wall -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_ablauf.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_ablauf_zugriff || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
# Sonys Grundordner (und alles darüber): hier ist der Abbruch richtig
GRUND=" mnt mnt/ext1 mnt/ext1/user mnt/ext1/user/app mnt/ext1/user/patch mnt/ext1/user/addcont system_data system_data/priv system_data/priv/appmeta
 system_data/priv/appmeta/external user user/app user/patch user/addcont user/appmeta user/appmeta/addcont user/appmeta/external
 user/appmeta/external/addcont user/license user/home user/download user/data user/system user/system/share "
GRUND=" $(echo $GRUND) "   # Zeilenumbrüche -> Leerzeichen
FEHLER=0; OKZ=0
for baum in root9 schutz_v1; do
  T=$TS/$baum
  [ -d $T/w ] && chmod -R u+rwx $T/w 2>/dev/null; rm -rf $T; mkdir -p $T; cp -r $KK/test/ref105/$baum $T/w
  printf 'SPRACHE de\nMODELL CFI-2016\nZEIGE\n' > $T/sz.txt
  (cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_zugriff $T/sz.txt $T > $T/basis.txt 2>&1)
  if grep -q '^NICHT VERBUNDEN' $T/basis.txt || ! grep -q '^ENDE fehler=0' $T/basis.txt; then echo "FAIL $baum: schon der Grundlauf geht nicht"; FEHLER=$((FEHLER+1)); continue; fi
  n=0; ab=0; grund=0
  while read d; do
    n=$((n+1))
    chmod 000 "$T/w/$d"
    (cd $T; RMDA=1 FAKESM=1 SIM=1 timeout 120 $B/test_ablauf_zugriff $T/sz.txt $T > $T/aus.txt 2>&1); rc=$?
    chmod 755 "$T/w/$d"
    if [ $rc -ge 124 ]; then echo "FAIL $baum /$d: Zeitüberschreitung oder Absturz (rc $rc)"; FEHLER=$((FEHLER+1)); continue; fi
    if grep -q '^NICHT VERBUNDEN' $T/aus.txt; then
      case "$GRUND" in *" $d "*) grund=$((grund+1));;
        *) ab=$((ab+1)); FEHLER=$((FEHLER+1)); echo "FAIL $baum /$d nicht lesbar: ganzes Nachschauen bricht ab ($(grep -m1 '^NICHT VERBUNDEN' $T/aus.txt | cut -c17-160))";; esac
    elif ! grep -q '^ENDE fehler=0' $T/aus.txt; then echo "FAIL $baum /$d: Lauf geht nicht auf ($(grep -m1 '^ENDE' $T/aus.txt))"; FEHLER=$((FEHLER+1))
    else OKZ=$((OKZ+1)); fi
  done < <(cd $T/w && find . -mindepth 1 -maxdepth 4 -type d -printf '%P\n' | LC_ALL=C sort)
  chmod -R u+rwx $T/w
  echo "OK   $baum: $n Ordner einzeln nicht lesbar - $((n-ab-grund)) ohne Abbruch, $grund Abbruch bei Sonys Grundordnern (richtig), $ab Abbruch an anderer Stelle"
done
echo "FEHLERZAHL $FEHLER"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $FEHLER = 0 ]
