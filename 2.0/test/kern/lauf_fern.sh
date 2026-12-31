#!/bin/bash
# NEU 1.0.9: Test der Bedienung im Browser (app/fern.c) - Schutz, Zustand, Liste, Protokoll, Befehle, Bilder, Grenzen. Läuft in WSL, nur über 127.x.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.0"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; mkdir -p "$K/test/kern/ergebnis" $B
exec > "$K/test/kern/ergebnis/fern.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd "$KK/app" || exit 1   # fern.c bindet fern_seite.html über den Assembler ein (Pfad relativ zu app/)
# 1.8 (10.12.2026): eigene Ports 9140-9149 - im Gesamttest nahm ein gleichzeitiger Test (9100-9109) einen gerade frei gewordenen Port
# (FAIL "ausgeschaltet: keine Verbindung mehr")
gcc -DPORT_ERSTER=9140 -DPORT_LETZTER=9149 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -I$KK/bau/cjson \
   $KK/test/kern/test_fern.c $KK/bau/cjson/cJSON.c -lpthread -o $B/test_fern || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
timeout 120 $B/test_fern; RC=$?
# F-026 (27.12.2026): ein Befehl der TV-App geht in EINEM Stueck hinaus, beide Seiten ohne Sammelpause - sonst wartet auf der PS5 jeder Tastendruck rund 100 ms
AZH=$(sed -n '/^static int az_http(/,/^}/p' anzeige.h)
[ "$(echo "$AZH" | grep -c 'send(')" = 1 ] && echo "$AZH" | grep -q TCP_NODELAY && grep -q 'setsockopt(c, IPPROTO_TCP, TCP_NODELAY' fern.c && echo "OK   F-026: Befehle in einem Stueck, TCP_NODELAY auf beiden Seiten" || { echo "FAIL F-026: Befehl der TV-App wieder in mehreren Stuecken oder ohne TCP_NODELAY"; RC=1; }
date "+%Y-%m-%d %H:%M:%S FERTIG"; exit $RC
