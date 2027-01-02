#!/bin/bash
# PS5 Cleanup 2.0 - NEU 29.12.2026: packen (start/packen.py) und auspacken (start/gepackt.c) - Byte für Byte, beschädigte Dateien, wenig Speicher.
# Mit Speicher- und Rechenprüfung (ASan, UBSan). Läuft in WSL.
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1}"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
T=$HOME/ps5c-test/gepackt; B=$HOME/ps5c-bau/gepackt; rm -rf $T; mkdir -p $B $T "$K/test/kern/ergebnis"
exec > "$K/test/kern/ergebnis/gepackt.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"; RC=0
gcc -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all $KK/start/gepackt.c $KK/test/start/test_gepackt.c -o $B/test_asan || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
gcc -O2 -Wall $KK/start/gepackt.c $KK/test/start/test_gepackt.c -o $B/test || { echo "FAIL BAU FEHLGESCHLAGEN"; exit 1; }
# gepackt.c rechnet nur: kein Dateizugriff, kein Netz
X=$(gcc -O2 -U_FORTIFY_SOURCE -c $KK/start/gepackt.c -o $B/gepackt.o && nm -u $B/gepackt.o | awk '{print $2}' | grep -v -x -E 'malloc|free|memcpy|memcmp|memset|__stack_chk_fail|_GLOBAL_OFFSET_TABLE_' | tr '\n' ' ')
[ -z "$X" ] && echo "OK   gepackt.c ruft nichts außer Speicher und Vergleich auf" || { echo "FAIL gepackt.c ruft auf: $X"; RC=1; }
python3 -I - $T <<'PY'
import os, random, sys
t = sys.argv[1]; random.seed(20261229)
w = lambda n, d: open(os.path.join(t, n), "wb").write(d)
w("eins", b"x"); w("zwei", b"ab"); w("null", bytes(300000)); w("zufall", random.randbytes(70000))
w("folge", bytes(i % 251 for i in range(200000)))
z = bytearray()
while len(z) < 600000:   # Mischung: Neues, nahe und weite Wiederholungen, einzelne Zeichen
    r = random.random()
    if r < .3 or len(z) < 10: z += random.randbytes(random.randint(1, 40))
    elif r < .9: a = random.randint(1, min(len(z), random.choice((8, 300, 70000, 600000)))); n = random.randint(1, 400); s = len(z) - a; z += (bytes(z[s:s + n]) * (n // max(1, len(z[s:s + n])) + 1))[:n]
    else: z += bytes([z[-1]]) * random.randint(1, 600)
w("misch", bytes(z))
PY
cp "$KK/kern/kern_entpacken.c" $T/text; cp "$(command -v bash)" $T/programm
for f in eins zwei null zufall folge misch text programm; do
  python3 -I $KK/start/packen.py $T/$f $T/$f.gp > /dev/null && $B/test_asan gut $T/$f $T/$f.gp || RC=1
done
[ "$(python3 -I $KK/start/packen.py $T/misch $T/misch2.gp >/dev/null; cmp $T/misch.gp $T/misch2.gp && echo ja)" = ja ] && echo "OK   zweimal gepackt = dieselbe Datei" || { echo "FAIL zweimal gepackt ergibt Verschiedenes"; RC=1; }
$B/test_asan kaputt $T/text $T/text.gp 6000 || RC=1
$B/test_asan kaputt $T/misch $T/misch.gp 900 || RC=1
$B/test_asan kaputt $T/zufall $T/zufall.gp 900 || RC=1
$B/test_asan teile $T/text.gp $T/misch.gp $T/zufall.gp || RC=1
$B/test_asan laengen $T/misch > $T/laengen_c.txt; python3 -I - $T <<'PY'
import hashlib, sys; d = open(sys.argv[1] + "/misch", "rb").read()
gleich = open(sys.argv[1] + "/laengen_c.txt").read().split() == [hashlib.sha256(d[:l]).hexdigest() for l in range(201)]
print("OK   Prüfsumme für 0 bis 200 Byte wie Python" if gleich else "FAIL Prüfsumme weicht ab")
PY
python3 -I - $T <<'PY'
import sys; open(sys.argv[1] + "/gross", "wb").write(bytes(64 << 20))
PY
python3 -I $KK/start/packen.py $T/gross $T/gross.gp > /dev/null && $B/test eng $T/gross.gp || RC=1
: > $T/leer; python3 -I $KK/start/packen.py $T/leer $T/leer.gp > /dev/null 2>&1 && { echo "FAIL leere Datei gepackt"; RC=1; } || echo "OK   leere Datei: der Packer lehnt ab"
F=$(grep -c '^FAIL' "$K/test/kern/ergebnis/gepackt.log"); echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $RC = 0 ] && [ $F = 0 ]
