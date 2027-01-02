#!/bin/bash
# NEU 1.9 (16.12.2026): Sichern und Wiederherstellen, Kern (kern_sicherung.c) - läuft in WSL
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/sich; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/sicherung.log" 2>&1
set -o pipefail; RC=0   # Codex-Prüfung 40 (6): Rückgabewerte der Tests nicht verschlucken
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sicherung.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -DVORLAGE_19="\"$KK/test/echt/vorlage_sicherung_1.9\"" -o $B/test_sicherung || { echo BAU FEHLGESCHLAGEN; exit 1; }
$B/test_sicherung || RC=1
# FESTE REGEL (23.12.2026): die Ablagen der echten 1.9-Sicherung - jede Datei der Liste liegt im Archiv, Prüfsumme gleich
python3 - "$KK/test/echt/vorlage_sicherung_1.9" <<'PY' || RC=1
import hashlib, json, sys, tarfile, os
v = sys.argv[1]; d = json.load(open(v + '/inhalt.json', encoding='utf-8')); fehl = 0; ok = 0; vok = 0
for e in d['eintraege']:
    s = e['staende'][0]; ab = os.path.basename(s['ablage'])
    teile = sorted(n for n in os.listdir(v + '/staende') if n.startswith(ab))
    roh = b''.join(open(v + '/staende/' + n, 'rb').read() for n in teile)
    import io; t = tarfile.open(fileobj=io.BytesIO(roh))
    inhalt = {('/' + m.name): t.extractfile(m).read() for m in t.getmembers() if m.isfile()}
    for z in s['dateien_z'].split('\n'):
        if not z: continue
        f = z.split('\t')
        if f[1] != 'f': continue
        if f[0] in inhalt and hashlib.sha256(inhalt[f[0]]).hexdigest() == f[3]: ok += 1
        else: fehl += 1; print('FAIL Vorlage 1.9: ' + f[0])
        # Prüfung 729 P3-3: so holt PS5 Cleanup die Datei zurück - Versatz und Größe im Archiv (?ps5c@Versatz:Größe)
        vz, gr = int(f[4]), int(f[2])
        if vz > 0 and hashlib.sha256(roh[vz:vz + gr]).hexdigest() == f[3]: vok += 1
        else: fehl += 1; print('FAIL Vorlage 1.9 (Versatz): ' + f[0])
print(('OK  ' if fehl == 0 and ok > 0 else 'FAIL') + ' Sicherung aus 1.9 (Vorlage): %d Dateien im Archiv mit richtiger Prüfsumme, %d über Versatz gelesen' % (ok, vok))
sys.exit(1 if fehl or not ok else 0)
PY
# NEU 1.9 (Schritt C): Abläufe Sichern und Zurückholen am Testbaum
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson    $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sicherung_ablauf.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_sicherung_ablauf || { echo BAU FEHLGESCHLAGEN; exit 1; }
$B/test_sicherung_ablauf || RC=1
# NEU 1.9 (19.12.2026, nach dem Härtetest .102): großer Bestand, Speichergrenze 150 MB wie auf der PS5, privater Ordner
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson    $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sicherung_gross.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_sicherung_gross || { echo BAU FEHLGESCHLAGEN; exit 1; }
$B/test_sicherung_gross | grep -v "^  | " || RC=1
# NEU 2.1 (F-101, Meldung #3853): 1500 Aufnahmen in einem Lauf - der Speicher darf nicht mit jedem Eintrag wachsen
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson    $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sicherung_viele.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_sicherung_viele || { echo BAU FEHLGESCHLAGEN; exit 1; }
$B/test_sicherung_viele | grep -v "^  | " || RC=1
# NEU 2.1 (F-113, da_Chris86 1.1.2027): Trophäen in jeder Reihenfolge und Zusammenstellung löschen, sichern und zurückholen (wartet zwischen den Sicherungen, darum nebenher)
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_trophaeen.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_trophaeen || { echo BAU FEHLGESCHLAGEN test_trophaeen; exit 1; }
{ $B/test_trophaeen > $T/_trophaeen.txt 2>&1; echo $? > $T/_trophaeen.rc; } &
TRO=$!
# NEU 2.0 (E-2912-02, da_Chris86 29.12.2026): was gesichert wurde, muss auch auf einer frisch installierten PS5 zurückkommen - mit Sonys echter
# Listen-Bearbeitung (app/spielstand_db.c)
gcc -O2 -g -Wall -std=gnu11 -D_DEFAULT_SOURCE -DKZ_TESTSCHALTER -c $KK/app/spielstand_db.c -o $B/spielstand_db_f.o || { echo BAU FEHLGESCHLAGEN spielstand_db; exit 1; }
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_frische_ps5.c $B/spielstand_db_f.o -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -lm -o $B/test_frische_ps5 || { echo BAU FEHLGESCHLAGEN test_frische_ps5; exit 1; }
rm -rf $T/frisch; mkdir -p $T/frisch; python3 -I $KK/test/kern/frische_baum.py anlegen $T/frisch || RC=1
( umask 077; $B/test_frische_ps5 $T/frisch/alt $T/frisch/neu ) || RC=1
python3 -I $KK/test/kern/frische_baum.py rechte $T/frisch || RC=1
# NEU 2.1 (F-115, 1.1.2027): dasselbe mit der echten .44 - gesichert im Alltag, zurückgeholt auf ihrem Stand nach der Neuinstallation (nur lokal)
A="${ECHT_LOKAL:-}/frisch_44_alt_2026-12-24.tar.gz"; N="${ECHT_LOKAL:-}/frisch_44_neu_2027-01-01.tar.gz"
if [ -f "$A" ] && [ -f "$N" ]; then
    chmod -R u+rwX $T/frisch_echt 2>/dev/null; rm -rf $T/frisch_echt; mkdir -p $T/frisch_echt
    python3 -I $KK/test/kern/echt_frisch.py auspacken "$A" "$N" $T/frisch_echt || RC=1
    ( umask 077; $B/test_frische_ps5 $T/frisch_echt/alt $T/frisch_echt/neu ) > $T/_frisch_echt.txt 2>&1 || { RC=1; echo "FAIL echte .44: nicht alles zurück"; }
    grep -E "^(OK|FAIL|ZEILEN)" $T/_frisch_echt.txt | sed -E "s#/[0-9a-f]{8}(/|\$)#/<Konto>\1#g" | cut -c1-240
    python3 -I $KK/test/kern/echt_frisch.py rechte $T/frisch_echt || RC=1
else echo "--   echte frische Konsole: Archive fehlen (ECHT_LOKAL) - nicht gelaufen"; fi
wait $TRO; cat $T/_trophaeen.txt; [ "$(cat $T/_trophaeen.rc 2>/dev/null)" = 0 ] || { echo "FAIL test_trophaeen: Rückgabewert"; RC=1; }
# E-2912-09 (Prüfung 781 P2-1, P3-5): was ohne ui_log hinausgeht, läuft durch denselben Filter
grep -q 't = kern_ohne_identitaet_a(a, t);' "$K/app/teile/zustand.c" && grep -q 'dz = kern_ohne_identitaet_a(a, dz);' "$K/app/teile/kern_ablaeufe.c" && echo "OK   Fundliste in Protokolldatei und Ausgabe ohne Kontonummer" || { echo "FAIL Fundliste geht ungefiltert hinaus"; RC=1; }
# Kernel-Protokoll: Pfade mit Kontonummer nie direkt (29.12.2026, .44: savedata.db stand 138-mal in der Mitschrift)
grep -nE 'klog_printf\([^;]*(savedata|user/home|Spielstand-Titel)' "$K/app/plattform_ps5.c" && { echo "FAIL klog_printf mit Kontopfad, ohne Filter"; RC=1; } || echo "OK   Kernel-Protokoll: kein Kontopfad ohne Filter"
date "+%Y-%m-%d %H:%M:%S Ende"
exit $RC
