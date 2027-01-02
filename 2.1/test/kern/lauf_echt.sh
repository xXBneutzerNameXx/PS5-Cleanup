#!/bin/bash
# NEU 1.3 (21.11.2026, Prüfstand): echte PS5-Mitschnitte (test/echt/*.txt) mit dem aktuellen Kern nachbauen und die Blöcke mit der
# geprüften Aufstellung (<mitschnitt>.erwartet) vergleichen. Jede Abweichung ist ein FAIL und steht als Unterschied im Log - so fällt sofort
# auf, wenn eine Änderung an der Erkennung auf der echten Konsole etwas anders zuordnet. Mitschnitte ohne .erwartet zählen nicht. Läuft in WSL.
# NEU 2.0 (25.12.2026, Arbeitsplan Punkt 10): zusätzlich die Mitschnitte in Werkzeuge/PS5/Testdateien/echt (nur lokal, nicht in git - echte
# Konto- und Lizenzdaten, z. B. die Original-.24 mit FW 14.42 aus ihrer Sicherung). Liegt neben einem Mitschnitt eine <mitschnitt>.geschuetzt
# (Liste der geschützten Dateien dieser Konsole), läuft die Dauerprüfung "fasst nie private Daten an" (test/kern/pruef_geschuetzt.py):
# kein angebotener Eintrag darf eine dieser Dateien sein oder enthalten. Eine Selbstprüfung zeigt jedes Mal, dass sie Verstöße erkennt.
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1}"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/echt; T=$HOME/ps5c-test/echt
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/echt.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
# lokale Mitschnitte: den Ort gibt lauf_alle_schnell.sh vor (ECHT_LOKAL, neben dem Projekt in Testdateien/echt) - Testskripte selbst nennen
# keinen Projektordner (Prüfung FREMD_SKRIPTE). Ohne ECHT_LOKAL laufen nur die Mitschnitte aus test/echt.
ECHT_LOKAL="${ECHT_LOKAL:-}"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DMITSCHNITT -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_mitschnitt.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_mitschnitt || { echo BAU FEHLGESCHLAGEN; exit 1; }
RC=0; N=0; G=0
LISTE=("$K"/test/echt/*.txt); [ -n "$ECHT_LOKAL" ] && LISTE+=("$ECHT_LOKAL"/ps5*.txt)
for m in "${LISTE[@]}"; do
    [ -f "$m" ] || continue
    e="${m%.txt}.erwartet"; [ -f "$e" ] || { echo "--   $(basename "$m"): keine geprüfte Aufstellung, zählt nicht"; continue; }
    N=$((N+1)); n=$(basename "$m" .txt)
    # NEU 2.0: lokale Mitschnitte laufen wie auf der Konsole MIT der eingebauten Namensliste (lauf_alle_schnell.sh schaltet sie für die
    # älteren Tests ab, PS5C_TITELLISTE_AUS) - die Mitschnitte in test/echt bleiben unverändert ohne
    TL=""; [ -n "$ECHT_LOKAL" ] && case "$m" in "$ECHT_LOKAL"/*) TL="-u PS5C_TITELLISTE_AUS";; esac
    env $TL $B/test_mitschnitt zeige "$m" 1 > "$T/$n.zeige" 2>&1 || { echo "FAIL $n: Nachbau gescheitert"; RC=1; continue; }
    python3 -I "$KK/test/kern/echt_bloecke.py" "$T/$n.zeige" > "$T/$n.ist"
    if diff -u "$e" "$T/$n.ist" > "$T/$n.diff"; then echo "OK   $n: alle $(wc -l < "$e") Blöcke wie auf der Konsole"
    else echo "FAIL $n: Blöcke anders als auf der Konsole"; grep "^[-+][^-+]" "$T/$n.diff"; RC=1; fi
    gs="${m%.txt}.geschuetzt"
    if [ -f "$gs" ]; then
        G=$((G+1))
        env $TL $B/test_mitschnitt detail "$m" 1 > "$T/$n.detail" 2>&1 || { echo "FAIL $n: Nachbau (detail) gescheitert"; RC=1; continue; }
        python3 -I "$KK/test/kern/pruef_geschuetzt.py" pruefe "$T/$n.detail" "$gs" > "$T/$n.geschuetzt_erg"; r=$?
        sed "s/^\(OK  \|FAIL\) /\1 $n: /" "$T/$n.geschuetzt_erg"; [ $r = 0 ] || RC=1
        # Selbstprüfung: ein Eintrag mit der ersten geschützten Datei (und einer mit ihrem Ordner) muss als Verstoß erkannt werden
        p=$(grep -v "^#" "$gs" | head -1 | cut -f1)
        { cat "$T/$n.detail"; echo "DETAIL 5 | Selbstprüfung Datei | x :: $p || $p"; echo "DETAIL 5 | Selbstprüfung Ordner | x :: ${p%/*} || ${p%/*}"; } > "$T/$n.detail_falle"
        f=$(python3 -I "$KK/test/kern/pruef_geschuetzt.py" pruefe "$T/$n.detail_falle" "$gs" | grep -c "Selbstprüfung")
        if [ "$f" -ge 2 ]; then echo "OK   $n: Selbstprüfung - eingeschleuste geschützte Datei und ihr Ordner werden erkannt"
        else echo "FAIL $n: Selbstprüfung - eingeschleuster Verstoß NICHT erkannt ($f von 2)"; RC=1; fi
    fi
    # NEU 2.1 (1.1.2027, E-0101-14): was Sony auf einer frisch installierten Konsole selbst anlegt, darf nie angeboten werden - auf keiner Konsole
    if [ -f "$ECHT_LOKAL/sony_grundbestand_14.42.txt" ]; then
        [ -f "$T/$n.detail" ] && [ -f "$gs" ] || env $TL $B/test_mitschnitt detail "$m" 1 > "$T/$n.detail" 2>&1
        python3 -I "$KK/test/kern/pruef_geschuetzt.py" sony "$T/$n.detail" "$ECHT_LOKAL/sony_grundbestand_14.42.txt" > "$T/$n.sony_erg"; r=$?
        sed "s/^\(OK  \|FAIL\) /\1 $n: /" "$T/$n.sony_erg"; [ $r = 0 ] || RC=1
        echo "DETAIL 5 | Selbstprüfung | x :: /user/license/act.dat || /user/license/act.dat" > "$T/$n.sony_falle"
        python3 -I "$KK/test/kern/pruef_geschuetzt.py" sony "$T/$n.sony_falle" "$ECHT_LOKAL/sony_grundbestand_14.42.txt" | grep -q "^FAIL" || { echo "FAIL $n: Selbstprüfung Grundbestand - Verstoß NICHT erkannt"; RC=1; }
    fi
done
[ $N -gt 0 ] || echo "--   kein echter Mitschnitt mit geprüfter Aufstellung vorhanden"
[ $G -gt 0 ] || echo "--   keine Liste geschützter Dateien (ECHT_LOKAL nicht gesetzt oder Testdateien/echt fehlt) - Dauerprüfung nicht gelaufen"
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
