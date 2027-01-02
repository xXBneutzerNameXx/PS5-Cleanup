#!/bin/bash
# NEU 1.0.7 (da_Chris86 01.11.2026): Bilder/Videos und Spielstände ohne leere Einträge, Reste ohne Kachel - läuft in WSL
#  Teil 1: Ablauf im Kern (test_sauber.c) mit nachgestellten Diensten (MEDIEN, SPIELSTAND, UNINSTALL_FEHLT)
#  Teil 2: app/spielstand_db.c gegen echte SQLite-Dateien mit dem Aufbau von Sonys savedata.db (PS5 Pro FW 12.00)
#  Teil 3: appinfo_zusatz_reparieren gegen eine SQLite-Datei im Aufbau von Sonys appinfo.db (Befund Red Dead 01.11.2026)
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/sauber; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/sauber.log" 2>&1
set -o pipefail
RC=0
date "+%Y-%m-%d %H:%M:%S Start"
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sauber.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_sauber || { echo BAU FEHLGESCHLAGEN; exit 1; }
# NEU 1.1.1: derselbe Test mit den Dateisystem-Aufrufen wie auf der PS5 (bau/ps5_systemaufrufe.h, nachgestellt) - Fall wegzu
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -DPS5C_SDK_NACHBILDUNG -include $KK/bau/ps5_systemaufrufe.h -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_sauber.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_sauber_nb || { echo BAU FEHLGESCHLAGEN test_sauber_nb; exit 1; }
gcc -O2 -g -Wall -std=gnu11 -D_DEFAULT_SOURCE -DKZ_TESTSCHALTER -c $KK/app/spielstand_db.c -o $B/spielstand_db.o || { echo BAU FEHLGESCHLAGEN spielstand_db; exit 1; }
gcc -O2 -g -Wall $B/spielstand_db.o $KK/test/kern/test_spielstand_db.c -lm -o $B/test_spielstand_db || { echo BAU FEHLGESCHLAGEN test_spielstand_db; exit 1; }
gcc -O2 -g -Wall $B/spielstand_db.o $KK/test/kern/test_appinfo_db.c -lm -o $B/test_appinfo_db || { echo BAU FEHLGESCHLAGEN test_appinfo_db; exit 1; }
gcc -O2 -g -Wall $B/spielstand_db.o $KK/test/kern/test_kachel_db.c -lm -o $B/test_kachel_db || { echo BAU FEHLGESCHLAGEN test_kachel_db; exit 1; }
gcc -O2 -g -Wall -Wextra -std=gnu11 -D_DEFAULT_SOURCE $KK/test/kern/test_rest_ordner.c -o $B/test_rest_ordner || { echo BAU FEHLGESCHLAGEN test_rest_ordner; exit 1; }   # NEU 1.8 (#1443)
gcc -O2 -g -Wall -Wextra $B/spielstand_db.o $KK/test/kern/test_aufn_konto.c -lm -o $B/test_aufn_konto || { echo BAU FEHLGESCHLAGEN test_aufn_konto; exit 1; }   # NEU 2.0 (28.12.2026)
rm -rf $T/aufnkonto; mkdir -p $T/aufnkonto; python3 -I $KK/test/kern/aufn_konto.py $B/test_aufn_konto $T/aufnkonto || echo "FAIL aufn_konto.py"
G=$(nm -g --defined-only $B/spielstand_db.o | awk '{print $3}' | tr '\n' ' ')
if [ "$G" = "appinfo_zusatz_reparieren kachel_db_austragen kachel_db_rest_austragen sicherung_db_eintragen sicherung_db_zeilen spielstand_db_anders spielstand_db_austragen " ]; then echo "OK   spielstand_db.o: nach außen nur appinfo_zusatz_reparieren, kachel_db_austragen, kachel_db_rest_austragen, sicherung_db_* (1.9) und spielstand_db_austragen (eigene SQLite-Kopie ganz intern)"; else echo "FAIL spielstand_db.o zeigt nach außen: $G"; RC=1; fi

app() {  # id titel
  mkdir -p "$T/w/user/app/$1/sce_sys" "$T/w/user/appmeta/$1" "$T/w/system_data/priv/appmeta/$1"
  printf '{"titleId":"%s","localizedParameters":{"defaultLanguage":"en-US","en-US":{"titleName":"%s"}},"contentVersion":"01.00"}' "$1" "$2" > "$T/w/user/app/$1/sce_sys/param.json"
  echo x > "$T/w/user/app/$1/eboot.bin"; echo '{}' > "$T/w/user/appmeta/$1/param.json"; echo '{}' > "$T/w/system_data/priv/appmeta/$1/param.json"
}
baum() {
  rm -rf $T/w; cp -r $RF/schutz_v1 $T/w
  U=$T/w/user/home/1a2b3c4d
  mkdir -p $U/savedata_prospero/PPSA03530 $U/savedata_prospero_meta/user/PPSA03530 $U/savedata/CUSA09172
  echo s > $U/savedata_prospero/PPSA03530/sdimg_GameUserSettingsini; echo b > $U/savedata_prospero/PPSA03530/GameUserSettingsini.bin
  echo p > $U/savedata_prospero_meta/user/PPSA03530/GameUserSettingsini_icon0.png
  echo s > $U/savedata/CUSA09172/sdimg_SAVEGAMEfinal1.lanoire
  mkdir -p $U/savedata/CUSA16074; echo s > $U/savedata/CUSA16074/sdimg_SAVEDATA00   # Lua-Jailbreak-Spiel (Raspberry Cube): Spielstand ist ein Jailbreak-Eintrag
  AV=$T/w/user/av_contents
  mkdir -p $AV/photo/NPXS40087/PPSA03530/318 $AV/video/NPXS40087/PPSA03530/0bd $AV/thumbnails/photo/NPXS40087/PPSA03530/318 $AV/thumbnails/video/NPXS40087/PPSA03530/0bd
  F=$AV/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999; echo j > $F.jxr; echo m > $F.meta; echo d > $F.dat
  V=$AV/video/NPXS40087/PPSA03530/0bd/20261101_174353_00523513; echo w > $V.webm; echo m > $V.meta; echo d > $V.dat
  echo e > $V.ext   # NEU 1.3 (Rückmeldung #53): Begleitdatei .ext neben dem Video (PS4-Spiel, Trophäe)
  mkdir -p $AV/video/NPXS40087/PPSA03530/234; echo e > $AV/video/NPXS40087/PPSA03530/234/20251229_143740_00278638.ext   # .ext allein (Aufnahme nie fertig) - alphabetisch vor allem anderen
  echo t > $AV/thumbnails/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999.jxr.jxr
  echo t > $AV/thumbnails/video/NPXS40087/PPSA03530/0bd/20261101_174353_00523513.webm.jxr
  echo t > $AV/thumbnails/photo/NPXS40087/PPSA03530/318/alt_ohne_aufnahme.jxr.jxr   # Vorschaubild ohne Aufnahme (Rest)
  app PPSA68888 "Reste Spiel"   # App-Ordner, aber nicht (mehr) im PS5-Menü (UNINSTALL_FEHLT)
}
# 1.0.10 (da_Chris86 12.11.2026: Rechenleistung des Mini-PCs nutzen): die drei Teile sind voneinander unabhängig (eigene Ordner
# $T/f_*, $T/db, $T/ai) und laufen gleichzeitig; Ausgabe danach in der bisherigen Reihenfolge, Fehler zählen wie bisher.
teil1() {
echo "== Teil 1: Ablauf im Kern"
# 1.0.10 (da_Chris86 12.11.2026: Rechenleistung des Mini-PCs nutzen): die Fälle laufen gleichzeitig, jeder mit eigenem Arbeitsordner;
# Ausgabe danach in der bisherigen Reihenfolge, ein Fehler eines Falls zählt wie bisher
TS=$T
fall_s() {
  local fall=$1 T=$TS/f_$1; mkdir -p $T
  baum
  local M= S= N= L= UN=ok
  local P= TB=test_sauber NP=
  case $fall in ok|sim) M=ok; S=ok;; ohne) UN=;; ablehnen) M=ablehnen; S=ablehnen;; belegt) M=ok; S=belegt;; belegtteil) M=ok; S=belegt; N=20261101_174353_00523513.webm;; teil) M=ok; S=ok; N=20261101_174353_00523513.webm;;
                teilv) M=ok; S=ok; N=20261101_174354_00830999.jxr;;   # NEU 1.5 (#796): Sony lehnt das Bild ab - das Video geht trotzdem
                langsam1) M=ok; S=ok; L=20261101_174354_00830999.jxr;;   # NEU 1.5 (#796): Sony beim Bild zu langsam (551) - das Video geht trotzdem
                wegzu) M=ok; S=ok; P="openat:savedata_prospero:13,openat:savedata:13"; TB=test_sauber_nb;;   # NEU 1.1.1: Weg zu den Spielständen wie FW 13.x
                ok13) M=ok; S=ok; TB=test_sauber_nb; NP=1;;   # NEU 18.11.2026: wie ok, alles über den zweiten Weg (FW 13.x)
                ok13b) M=ok; S=ok; TB=test_sauber_nb; NP=2;;   # NEU 18.11.2026 (#22): Löschen mit anderer Ablehnung als EINVAL
                hdr) M=ok; S=ok   # Konsole .43 26.12.2026: HDR-Screenshot mit SDR-Fassung (.jpg) und deren Vorschaubild unter thumbnails/sdr
                  local AV=$T/w/user/av_contents; mkdir -p $AV/sdr/photo/NPXS40087/PPSA03530/318 $AV/thumbnails/sdr/photo/NPXS40087/PPSA03530/318
                  echo s > $AV/sdr/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999.jpg; echo t > $AV/thumbnails/sdr/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999.jpg.jpg;;
                einzeln) M=ok; S=ok   # Prüfung 748 P3-14: zweites Bild im selben Ordner, zwei selbst kopierte Videos mit gleichem Stamm (P3-11)
                  local AV=$T/w/user/av_contents F2=$T/w/user/av_contents/photo/NPXS40087/PPSA03530/318/20261101_174400_00111111
                  echo j > $F2.jxr; echo m > $F2.meta; echo t > $AV/thumbnails/photo/NPXS40087/PPSA03530/318/20261101_174400_00111111.jxr.jxr
                  echo v > $AV/video/NPXS40087/PPSA03530/0bd/clip.mp4; echo v > $AV/video/NPXS40087/PPSA03530/0bd/clip.webm;; esac
  (cd $T; PS5C_NUR_PFAD=$NP PS5C_FEHLER=$P MEDIEN=$M MEDIEN_NIE=$N MEDIEN_LANGSAM=$L SPIELSTAND=$S UNINSTALL=$UN UNINSTALL_FEHLT=PPSA68888 UNINSTALL_NIE=PSCL00002 RMDA=1 $B/$TB $T $fall) | grep -v "^LOG:" || { echo "FAIL Testprogramm meldet Fehler (Rückgabewert, Fall $fall)"; return 1; }
}
for fall in ok ohne ablehnen belegt belegtteil teil teilv langsam1 sim wegzu ok13 ok13b einzeln hdr; do { fall_s $fall > $TS/_aus_$fall.txt 2>&1; echo $? > $TS/_rc_$fall; } & done
wait
for fall in ok ohne ablehnen belegt belegtteil teil teilv langsam1 sim wegzu ok13 ok13b einzeln hdr; do cat $TS/_aus_$fall.txt; [ "$(cat $TS/_rc_$fall 2>/dev/null)" = 0 ] || RC=1; done

echo $RC > $T/_rc_teil1
}
teil2() {
echo "== Teil 2: app/spielstand_db.c gegen SQLite-Dateien im Aufbau von Sonys savedata.db"
D=$T/db; rm -rf $D; mkdir -p $D   # seit 02.11.2026 ohne Sicherung (da_Chris86: auf dem USB-Stick nur das Protokoll)
mkdb() {  # datei - Aufbau wie /system_data/savedata_prospero/<Benutzer>/db/user/savedata.db (PS5 Pro FW 12.00, Rollback-Journal)
python3 -I - "$1" <<'EOF'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.executescript("""
CREATE TABLE savedata (id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,title_id NOT NULL, dir_name NOT NULL, main_title NOT NULL, sub_title , detail , tmp_dir_name , is_broken , user_param , blocks , free_blocks , size_kib , mtime NOT NULL, fake_broken , account_id , user_id , faked_owner , cloud_icon_url , cloud_revision , game_title_id NOT NULL, system_blocks , convert_performance , account_id_in_usb_path );
CREATE INDEX savedata_index on savedata(title_id, dir_name, user_param, size_kib, mtime, game_title_id);
""")
for t, d in [("PPSA03530", "GameUserSettingsini"), ("PPSA03530", "Zweiter"), ("CUSA09172", "SAVEGAMEfinal1.lanoire"), ("PPSA01650", "STARBOARD")]:
    c.execute("INSERT INTO savedata (title_id, dir_name, main_title, mtime, game_title_id) VALUES (?,?,?,?,?)", (t, d, "Titel " + t, 1761980000, t))
c.commit(); c.close()
EOF
}
zeilen() { python3 -I -c "import sqlite3,sys; c=sqlite3.connect('file:'+sys.argv[1]+'?mode=ro',uri=True); print(c.execute('select count(*) from savedata').fetchone()[0], c.execute('select count(*) from savedata where title_id=?',(sys.argv[2],)).fetchone()[0], c.execute('pragma integrity_check').fetchone()[0])" "$1" "$2"; }
fall() {  # name erwartung(0|-1) db titel [gleich]  - gleich: auch bei 0 muss die Liste Byte für Byte gleich bleiben
  local name=$1 soll=$2 gleich=$5; shift 2
  local vorher=$(sha256sum "$1" 2>/dev/null | cut -c1-16)
  local aus=$($B/test_spielstand_db "$1" "$2")
  local nachher=$(sha256sum "$1" 2>/dev/null | cut -c1-16)
  echo "INFO $name: $aus"
  case "$aus" in "ERGEBNIS r=$soll "*) echo "OK   $name: Rückgabe $soll";; *) echo "FAIL $name: Rückgabe nicht $soll"; RC=1;; esac
  if [ "$soll" = "-1" ] || [ "$gleich" = "gleich" ]; then
    if [ "$vorher" = "$nachher" ]; then echo "OK   $name: Spielstand-Liste unverändert"; else echo "FAIL $name: Spielstand-Liste verändert"; RC=1; fi
  fi
}
# 1. normaler Fall: zwei Einträge eines Titels
mkdb $D/a.db
fall "zwei Einträge austragen" 0 $D/a.db PPSA03530
z=$(zeilen $D/a.db PPSA03530); [ "$z" = "2 0 ok" ] && echo "OK   danach 2 Einträge übrig, keiner von PPSA03530, integrity ok" || { echo "FAIL danach: $z"; RC=1; }
[ ! -e $D/a.db-journal ] && echo "OK   kein Journal übrig" || { echo "FAIL Journal übrig"; RC=1; }
[ "$(ls $D)" = "a.db" ] && echo "OK   keine weitere Datei angelegt (keine Sicherung)" || { echo "FAIL weitere Dateien: $(ls $D)"; RC=1; }
# 2. Titel ohne Einträge: nichts ändern
fall "keine Einträge" 0 $D/a.db XXXX00000 gleich
mkdb $D/b.db
# 5. Liste gerade belegt (anderer Prozess schreibt) -> nach 3 s aufgeben, nichts ändern
python3 -I -c "import sqlite3,time,sys; c=sqlite3.connect(sys.argv[1],isolation_level=None); c.execute('BEGIN EXCLUSIVE'); open(sys.argv[2],'w').close(); time.sleep(8)" $D/b.db $D/belegt.flag &
BP=$!; for i in $(seq 50); do [ -e $D/belegt.flag ] && break; sleep 0.1; done
t0=$(date +%s); fall "Liste belegt" -1 $D/b.db PPSA03530; t1=$(date +%s)
[ $((t1 - t0)) -ge 2 ] && [ $((t1 - t0)) -le 6 ] && echo "OK   etwa 3 s gewartet ($((t1 - t0)) s)" || { echo "FAIL Wartezeit $((t1 - t0)) s"; RC=1; }
wait $BP
# 6. keine Datenbank / fehlt / falscher Aufbau
head -c 16384 /dev/urandom > $D/kaputt.db
fall "keine SQLite-Datei" -1 $D/kaputt.db PPSA03530
fall "Liste fehlt" -1 $D/fehlt.db PPSA03530
[ ! -e $D/fehlt.db ] && echo "OK   fehlende Liste nicht angelegt" || { echo "FAIL fehlende Liste wurde angelegt"; RC=1; }
python3 -I -c "import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); c.execute('create table andere (x)'); c.commit()" $D/fremd.db
fall "falscher Aufbau (keine Tabelle savedata)" -1 $D/fremd.db PPSA03530
# 7. beschädigte Liste (Seite überschrieben) -> quick_check, nichts ändern
mkdb $D/d.db; python3 -I -c "import sys; f=open(sys.argv[1],'r+b'); f.seek(4096+8); f.write(b'\xff'*200); f.close()" $D/d.db
fall "beschädigte Liste" -1 $D/d.db PPSA03530

echo $RC > $T/_rc_teil2
}
teil3() {
echo "== Teil 3: appinfo_zusatz_reparieren gegen SQLite-Dateien im Aufbau von Sonys appinfo.db (Befund Red Dead 01.11.2026)"
E=$T/ai; rm -rf $E; mkdir -p $E   # seit 02.11.2026 ohne Sicherung
mkai() {  # datei - Aufbau wie /system_data/priv/mms/appinfo.db (PS5 Pro FW 12.00, Rollback-Journal), Werte wie dort gefunden
python3 -I - "$1" <<'EOF'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.executescript("""
CREATE TABLE tbl_version(category TEXT NOT NULL,status INT,PRIMARY KEY(category));
CREATE TABLE tbl_appinfo(titleId TEXT NOT NULL,metaDataId TEXT,key INT NOT NULL,val,PRIMARY KEY(titleId, metaDataId, key));
""")
m = 'prior:internal:0'
rows = []
for i in range(1, 8): rows.append(('CUSA08519', m, 'SERVICE_ID_ADDCONT_ADD_%d' % i, '\r\n  '))        # Red Dead mit umgebautem Patch
rows.append(('CUSA09172', m, 'SERVICE_ID_ADDCONT_ADD_1', 'EP1004-CUSA15490_00'))                     # L.A. Noire: echte Kennung
for i in range(2, 8): rows.append(('CUSA09172', m, 'SERVICE_ID_ADDCONT_ADD_%d' % i, 0))             # unbenutzt = 0
for i in range(1, 8): rows.append(('PPSA01650', m, 'SERVICE_ID_ADDCONT_ADD_%d' % i, ''))             # leer
for i in range(1, 8): rows.append(('PPSA03524', m, 'SERVICE_ID_ADDCONT_ADD_%d' % i, ' ' * 19))       # 03.11.2026: Platzhalter aus Leerzeichen (unbenutzt)
rows.append(('CUSA77778', m, 'SERVICE_ID_ADDCONT_ADD_1', '  0'))                                      # Codex 47 (2): kein genaues "0" -> kaputt
rows += [('CUSA08519', m, 'TITLE', 'Red Dead Redemption 2'), ('CUSA08519', m, 'APP_VER', '01.32'), ('CUSA09172', m, 'TITLE', 'L.A. Noire'),
         ('CUSA77777', m, 'SERVICE_ID_ADDCONT_ADD_1', 'EP1004-CUSA1549'), ('CUSA77777', m, 'SERVICE_ID_ADDCONT_ADD_2', 'ep1004-cusa15490_00')]
c.executemany("INSERT INTO tbl_appinfo VALUES (?,?,?,?)", rows)
c.commit(); c.close()
EOF
}
werte() { python3 -I -c "import sqlite3,sys; c=sqlite3.connect('file:'+sys.argv[1]+'?mode=ro',uri=True); print(repr(sorted(set((r[0],r[1]) for r in c.execute(\"select typeof(val), val from tbl_appinfo where titleId=? and key glob 'SERVICE_ID_ADDCONT_ADD_*'\",(sys.argv[2],))))), c.execute('pragma integrity_check').fetchone()[0])" "$1" "$2"; }
afall() {  # name erwartung(0|-1|-2) zeilen db titel
  local name=$1 soll=$2 sz=$3; shift 3
  local vorher=$(sha256sum "$1" 2>/dev/null | cut -c1-16)
  local aus=$($B/test_appinfo_db "$1" "$2")
  local nachher=$(sha256sum "$1" 2>/dev/null | cut -c1-16)
  echo "INFO $name: $aus"
  case "$aus" in "ERGEBNIS r=$soll zeilen=$sz "*) echo "OK   $name: Rückgabe $soll, $sz Werte";; *) echo "FAIL $name: nicht r=$soll zeilen=$sz"; RC=1;; esac
  if [ "$soll" != "0" ] || [ "$sz" = "0" ]; then
    if [ "$vorher" = "$nachher" ]; then echo "OK   $name: App-Datenbank unverändert"; else echo "FAIL $name: App-Datenbank verändert"; RC=1; fi
  fi
}
# 1. Red Dead: 7 kaputte Werte -> 0 (ohne Sicherung, seit 02.11.2026)
mkai $E/a.db
afall "Red Dead: 7 kaputte Werte reparieren" 0 7 $E/a.db CUSA08519
w=$(werte $E/a.db CUSA08519); [ "$w" = "[('integer', 0)] ok" ] && echo "OK   danach alle 7 Werte = 0 (Zahl), integrity ok" || { echo "FAIL danach: $w"; RC=1; }
w=$(werte $E/a.db CUSA09172); [ "$w" = "[('integer', 0), ('text', 'EP1004-CUSA15490_00')] ok" ] && echo "OK   L.A. Noire unverändert" || { echo "FAIL L.A. Noire: $w"; RC=1; }
w=$(werte $E/a.db PPSA01650); [ "$w" = "[('text', '')] ok" ] && echo "OK   YouTube (leer) unverändert" || { echo "FAIL YouTube: $w"; RC=1; }
[ ! -e $E/a.db-journal ] && echo "OK   kein Journal übrig" || { echo "FAIL Journal übrig"; RC=1; }
[ "$(ls $E)" = "a.db" ] && echo "OK   keine weitere Datei angelegt (keine Sicherung)" || { echo "FAIL weitere Dateien: $(ls $E)"; RC=1; }
# 2. nochmal: nichts mehr kaputt -> nichts ändern
afall "Red Dead nochmal" 0 0 $E/a.db CUSA08519
# 3. gültige Werte (Kennung, 0, leer) bleiben
afall "L.A. Noire (gültig)" 0 0 $E/a.db CUSA09172
afall "YouTube (leer)" 0 0 $E/a.db PPSA01650
# 3b. NEU 03.11.2026 (Codex-Prüfung 47): Platzhalter aus Leerzeichen bleiben unverändert, "  0" ist kaputt
afall "Platzhalter aus 19 Leerzeichen (unbenutzt)" 0 0 $E/a.db PPSA03524
w=$(werte $E/a.db PPSA03524); [ "$w" = "[('text', '                   ')] ok" ] && echo "OK   Platzhalter unverändert" || { echo "FAIL Platzhalter: $w"; RC=1; }
afall "\"  0\" (Leerzeichen vor der 0) ist kaputt" 0 1 $E/a.db CUSA77778
# 4. kaputt (zu kurz, Kleinbuchstaben) -> repariert, wie bei Red Dead (da_Chris86 02.11.2026: gilt für alle Spiele)
afall "kaputt (zu kurz, Kleinbuchstaben)" 0 2 $E/a.db CUSA77777
w=$(werte $E/a.db CUSA77777); [ "$w" = "[('integer', 0)] ok" ] && echo "OK   danach beide Werte = 0, integrity ok" || { echo "FAIL danach: $w"; RC=1; }
# 5. kaputte Werte da, aber die Datenbank ist beschädigt (Prüfung unter der Sperre schlägt fehl) -> -1, nichts geändert (Prüfung p8, Befund 8)
mkai $E/c.db
python3 -I - $E/c.db <<'EOF'
import sqlite3, sys
p = sys.argv[1]; c = sqlite3.connect(p)
c.execute("CREATE TABLE fueller (x)"); c.executemany("INSERT INTO fueller VALUES (?)", [(b'\x00' * 3000,) for _ in range(20)]); c.commit()
ps = c.execute("pragma page_size").fetchone()[0]; root = c.execute("select rootpage from sqlite_master where name='fueller'").fetchone()[0]; c.close()
f = open(p, 'r+b'); f.seek((root - 1) * ps + 8); f.write(b'\xff' * 200); f.close()
EOF
afall "beschädigte Datenbank (kaputte Werte da)" -1 0 $E/c.db CUSA08519
mkai $E/b.db
# 6. Datenbank belegt (anderer Prozess schreibt) -> nach ~3 s aufgeben, nichts ändern
python3 -I -c "import sqlite3,time,sys; c=sqlite3.connect(sys.argv[1],isolation_level=None); c.execute('BEGIN EXCLUSIVE'); open(sys.argv[2],'w').close(); time.sleep(8)" $E/b.db $E/belegt.flag &
BP=$!; for i in $(seq 50); do [ -e $E/belegt.flag ] && break; sleep 0.1; done
afall "Datenbank belegt" -2 0 $E/b.db CUSA08519
wait $BP
# 7. fehlt / keine SQLite-Datei / falscher Aufbau -> nicht prüfbar, nichts anlegen
afall "Datenbank fehlt" -2 0 $E/fehlt.db CUSA08519
[ ! -e $E/fehlt.db ] && echo "OK   fehlende Datenbank nicht angelegt" || { echo "FAIL fehlende Datenbank angelegt"; RC=1; }
head -c 16384 /dev/urandom > $E/kaputt.db
afall "keine SQLite-Datei" -2 0 $E/kaputt.db CUSA08519
python3 -I -c "import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); c.execute('create table andere (x)'); c.commit()" $E/fremd.db
afall "falscher Aufbau (keine Tabelle tbl_appinfo)" -2 0 $E/fremd.db CUSA08519
echo $RC > $T/_rc_teil3
}
teil4() {
echo "== Teil 4: kachel_db_austragen - direkt eingetragene Kachel aus app.db und appinfo.db (NEU 1.0.10, TabShifter TBSH00001)"
local RC=0 Q=$T/kz; rm -rf $Q; mkdir -p $Q
kfall() {  # name fall kennung erwartung(0|-1|-2) nur_pruefen [grund-text] [rest] [bleiben: Zeilen anderer Titel, die die Kennung danach noch nennen]
  local name=$1 fall=$2 id=$3 soll=$4 np=$5 gt=$6 art=$7 bl=${8:-0} ex=${9:-}
  rm -rf $Q/v $Q/n; python3 -I $KK/test/kern/kachel_db_baum.py $Q/v $fall; cp -r $Q/v $Q/n
  local aus=$($B/test_kachel_db $Q/n $id $np $art)
  echo "INFO $name: $aus"
  case "$aus" in "ERGEBNIS r=$soll "*) echo "OK   $name: Rückgabe $soll";; *) echo "FAIL $name: nicht r=$soll"; RC=1;; esac
  [ -n "$gt" ] && { case "$aus" in *"$gt"*) echo "OK   $name: Grund nennt \"$gt\"";; *) echo "FAIL $name: Grund ohne \"$gt\""; RC=1;; esac; }
  if [ "$soll" = -1 ]; then   # NEU 2.1 (E-0101-02): bewusst in Ruhe gelassen nur, wenn die Datenbank anders ist als bekannt - nicht bei gewöhnlichen Gründen
    local an=0; case "$aus" in *"unbekannten Stelle"*|*Auslöser*|*"änderten sich"*|*"Verweise zwischen"*|*"unbenutzte Seiten"*|*"beschädigt"*|*"Aufbau"*"unbekannt"*) an=1;; esac
    case "$aus" in *" anders=$an") echo "OK   $name: anders=$an";; *) echo "FAIL $name: nicht anders=$an"; RC=1;; esac
  fi
  if [ "$soll" != 0 ] || [ "$np" = 1 ]; then
    if [ "$(cd $Q/v; sha256sum app.db appinfo.db)" = "$(cd $Q/n; sha256sum app.db appinfo.db)" ]; then echo "OK   $name: beide Dateien unverändert"; else echo "FAIL $name: Datei verändert"; RC=1; fi
  else
    local v=$(python3 -I $KK/test/kern/kachel_db_vergleich.py $Q/v $Q/n $id $bl $ex)
    echo "$v" | sed 's/^/INFO   /'
    [ "$(echo "$v" | grep -c '^GLEICH')" = 3 ] && echo "OK   $name: $id weg (bis auf $bl unangetastete Vermerke anderer Titel), jede andere Zeile gleich (samt rowid), Aufbau gleich, beide heil" || { echo "FAIL $name: Vergleich"; RC=1; }
  fi
  ls $Q/n | grep -q -- '-journal' && { echo "FAIL $name: Journal-Datei übrig"; RC=1; }
}
kfall "direkt eingetragene Kachel: nur prüfen" normal KOPI00001 0 1 "austragbar"
kfall "direkt eingetragene Kachel: austragen" normal KOPI00001 0 0 "ausgetragen"
# NEU 2.1 (F-107): unbenutzte Seiten verhindern das Austragen nicht mehr - alle Zeilen gleich, danach nicht mehr Seiten als vorher
kfall "app.db mit unbenutzten Seiten (F-107): ausgetragen" unbenutzt_app KOPI00001 0 0 "unbenutzte Seiten schon vorher: 3"
kfall "appinfo.db mit unbenutzten Seiten (F-107): ausgetragen" unbenutzt_ai KOPI00001 0 0 "unbenutzte Seiten schon vorher: 3"
kfall "Spielgruppe mit anderem Titel geteilt" teilt KOPI00001 -1 0 "Spielgruppe"
kfall "Kennung an unbekannter Stelle (Playlist)" fremd KOPI00001 -1 0 "unbekannten Stelle"
kfall "Unbekannte Stelle: Protokoll nennt die Spalte (#1098)" fremd KOPI00001 -1 0 "Spalten: item 1"
kfall "Zeile eines anderen Titels verweist auf die Kennung (#1277): nichts geändert, anderer Titel genannt" fremdtitel KOPI00001 -1 0 "gehört auch zu: ORIG00001"
kfall "Auslöser beim Löschen in der Datenbank" ausloeser KOPI00001 -1 0 "Auslöser"
kfall "Lösch-Auslöser nur auf fremder Tabelle (#1290): nicht blockiert" ausloeser_fremd KOPI00001 0 1 "austragbar"
kfall "Lösch-Auslöser, Tabellenname groß (Prüfung 646)" ausloeser_gross KOPI00001 -1 0 "Auslöser"
kfall "Lösch-Auslöser, begin im Namen (Prüfung 646)" ausloeser_begin KOPI00001 -1 0 "Auslöser"
kfall "Lösch-Auslöser, Kommentar zwischen DELETE und ON (Prüfung 646)" ausloeser_kommentar KOPI00001 -1 0 "Auslöser"
kfall "UPDATE-Auslöser mit DELETE im Rumpf (#1290): ausgetragen, Netz zählt richtig" ausloeser_update_rumpf KOPI00001 0 0 "ausgetragen"
kfall "Lösch-Auslöser, Name in Anführungszeichen mit update on (Prüfung 647)" ausloeser_name KOPI00001 -1 0 "Auslöser"
export KZ_VORPRUEFUNG_AUS=1   # nur im Test gebaut: Vorprüfung aus - das Netz selbst muss den feuernden Auslöser abfangen (Prüfung 647 B2)
kfall "Netz: Lösch-Auslöser feuert beim Austragen - zurückgenommen (Prüfung 647)" ausloeser KOPI00001 -1 0 "änderten sich"
unset KZ_VORPRUEFUNG_AUS
kfall "Verweis aus appinfo.db wäre danach kaputt (Codex-Prüfung 171)" verweis KOPI00001 -1 0 "Verweise zwischen Tabellen"
kfall "Systemkennung" normal NPXS40037 -1 0 "Systemkennung"
kfall "nicht deinstallierbar" normal FEST00001 -1 0 "nicht deinstallierbar"
kfall "Original des Kopierten (steht in Sonys Katalog-Liste)" normal ORIG00001 -1 0 "unbekannten Stelle"
kfall "Kennung nicht in Sonys Liste" normal NICH00001 -1 0 "nicht genau einmal"
kfall "mit Sony-Paket installiert (contentId)" normal PPSA99177 -1 0 "Paket-Kennung"
kfall "K8 (1.7): Paket-Kennung, aber nachweislich ohne Dateien - ausgetragen" normal PPSA99177 0 2 "ausgetragen"
# NEU 1.3 (da_Chris86 21.11.2026, Meldung #87): Reste eines PS4-Spiels, dessen Dateien an Sony vorbei gelöscht wurden
kfall "PS4-Rest als Homebrew-Kachel: abgelehnt (Sony-Paket)" normal CUSA08877 -1 0 "Paket-Kennung"
kfall "PS4-Rest: nur prüfen nennt die Stellen" normal CUSA08877 0 1 "tbl_contentinfo 1" rest
kfall "PS4-Rest: austragen" normal CUSA08877 0 0 "ausgetragen" rest
kfall "PS4-Rest ohne Zeile in Sonys Titel-Liste: austragen" ohneliste CUSA08877 0 0 "ausgetragen" rest
kfall "PS4-Rest teilt die Spielgruppe: nichts geändert" ps4teilt CUSA08877 -1 0 "Spielgruppe" rest
kfall "PS4-Rest, Gruppen-Bild einer fremden Gruppe nennt ihn: nichts geändert" ps4gruppe CUSA08877 -1 0 "Spielgruppe" rest
kfall "PS4-Rest laut Sony auf dem erweiterten Speicher: nichts geändert" ps4extern CUSA08877 -1 0 "erweiterten Speicher" rest
kfall "PS4-Rest laut Sony auf der Festplatte (_hdd_location): nichts geändert" ps4hdd CUSA08877 -1 0 "erweiterten Speicher" rest
kfall "PS4-Rest an unbekannter Stelle: nichts geändert" fremd ORIG00001 -1 0 "unbekannten Stelle" rest
kfall "PS4-Rest: Systemkennung nie" normal NPXS40037 -1 0 "Systemkennung" rest
kfall "PS4-Rest: Kennung nirgends" normal NICH00001 -1 0 "in keiner Tabelle" rest
kfall "PS4-Rest: Auslöser beim Löschen" ausloeser CUSA08877 -1 0 "Auslöser" rest
# NEU 1.8 (#1443/#1277/#1098, da_Chris86 10.12.2026 "welche 2 ausgezogen sind"): Kaufvermerke ANDERER Titel blockieren nicht mehr -
# die eigenen Zeilen gehen, die Zeilen der anderen Titel bleiben Byte für Byte (samt rowid) wie sie waren
kfall "Kaufvermerk anderer Titel (#1443): nur prüfen nennt ihn" kaufvermerk CUSA08877 0 1 "Vermerke anderer Titel bleiben unangetastet: 2" rest
kfall "Kaufvermerk anderer Titel (#1443): ausgetragen, Zeilen der anderen Titel unangetastet" kaufvermerk CUSA08877 0 0 "Vermerke anderer Titel bleiben unangetastet: 2" rest 2
kfall "Kaufvermerk, aber Kennung auch in anderer Spalte: nichts geändert" kaufvermerk_mehr CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "Kaufvermerk, Protokoll nennt, ob der andere Titel in Sonys Liste steht" kaufvermerk_mehr CUSA08877 -1 0 "ORIG00001 (in Sonys Titel-Liste)" rest
kfall "Startreihenfolge nennt den Titel (#1098): ausgetragen, Liste unangetastet" startliste CUSA08877 0 0 "Vermerke anderer Titel bleiben unangetastet: 1" rest 1
kfall "PS4-Rest mit Zusatzinhalt-Kaufdaten des Kontos (#1585): ausgetragen, DLC-Zeilen bleiben" zusatzinhalt CUSA08877 0 0 "ausgetragen" rest 2
# NEU 2.1 (F-104, seit 1.5 vierzehn Rückmeldungen): Vermerke außerhalb der Kachel-, Gruppen- und Paket-Tabellen blockieren nicht mehr - sie bleiben und stehen im Protokoll
kfall "Zusatzinhalt-Zeile nennt die Kennung auch in anderer Spalte: ausgetragen, Zeilen bleiben (F-104)" zusatzinhalt_mehr CUSA08877 0 0 "weitere Vermerke bleiben unangetastet: 1" rest 2
kfall "Zusatzinhalt-Tabelle ohne Spalte entitlementId (anderer Aufbau): ausgetragen, Zeile bleibt (F-104)" zusatzinhalt_ohne_ent CUSA08877 0 0 "weitere Vermerke bleiben unangetastet: 1" rest 1
kfall "derselbe Text unter anderem Schlüssel in tbl_info: nur prüfen nennt ihn (F-104)" startliste_anders CUSA08877 0 1 "weitere Vermerke bleiben unangetastet: 1" rest
kfall "derselbe Text unter anderem Schlüssel in tbl_info: ausgetragen, Zeile bleibt (F-104)" startliste_anders CUSA08877 0 0 "weitere Vermerke bleiben unangetastet: 1" rest 1
kfall "unbekannter Schlüssel in tbl_info: Protokoll nennt ihn (#3322)" startliste_anders CUSA08877 0 0 "Schlüssel: irgendwas" rest 1
# NEU 2.0 (28.12.2026): in der Bibliothek ausgeblendeter Titel (hidden_item_<Kennung>) - die tote Kachel geht, die Einstellung bleibt
kfall "Titel in der Bibliothek ausgeblendet: nur prüfen" ausgeblendet CUSA08877 0 1 "bleiben unangetastet: 1" rest
kfall "Titel in der Bibliothek ausgeblendet: ausgetragen, Einstellung unangetastet" ausgeblendet CUSA08877 0 0 "bleiben unangetastet: 1" rest 1
kfall "hidden_item mit anderem Wert: ausgetragen, Einstellung bleibt (F-104)" ausgeblendet_anders CUSA08877 0 0 "weitere Vermerke bleiben unangetastet: 1" rest 1
# NEU 2.0 (#2910): Paket-Angaben eines anderen installierten Titels nennen den toten Titel - die tote Kachel geht, die Zeilen bleiben
kfall "Paket-Angaben eines anderen Titels (#2910): nur prüfen nennt sie" paketangabe CUSA08877 0 1 "Vermerke anderer Titel bleiben unangetastet: 2" rest
kfall "Paket-Angaben eines anderen Titels (#2910): ausgetragen, Zeilen des anderen Titels unangetastet" paketangabe CUSA08877 0 0 "Vermerke anderer Titel bleiben unangetastet: 2" rest 2
kfall "Paket-Angabe mit Pfad in den Ordner der Kennung: nichts geändert" paketangabe_pfad CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "Paket-Angaben, Kennung auch im Namen des anderen Titels: nichts geändert" paketangabe_mehr CUSA08877 -1 0 "unbekannten Stelle" rest
# NEU 1.9 (#2181, Tennis World Tour 2): verwaiste Spielgruppen-Zeile einer nicht installierten anderen Fassung geht mit, samt ihren Angaben
# (cid:scp:TENNIS in tbl_conceptmetadata und ai.tbl_conceptinfo - der Vergleich verlangt, dass sie weg sind, und alles andere gleich)
kfall "Spielgruppe nennt die nicht installierte PS5-Fassung (#2181): nur prüfen" konzept CUSA08877 0 1 "tbl_concepticoninfo_0437918234 1" rest
kfall "#2181: nur prüfen nennt die verwaiste Spielgruppe" konzept CUSA08877 0 1 "nicht installierten anderen Fassung: 1" rest
kfall "Spielgruppe nennt die nicht installierte PS5-Fassung (#2181): ausgetragen samt Angaben, sonst alles gleich" konzept CUSA08877 0 0 "nicht installierten anderen Fassung: 1" rest 0 cid:scp:TENNIS
kfall "dasselbe mit derselben Spielgruppe wie der Eintrag: ausgetragen" konzept_gleich CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "Eintrag nicht mehr in Sonys Titel-Liste (Spielgruppe unbekannt): ausgetragen" konzept_ohneliste CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "Kennung im zweiten Bild (ucmPic0Info): ausgetragen" konzept_pic CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "Kennung im Bild pic0Info: ausgetragen" konzept_pic0 CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "zweiter Benutzer ohne Bezug: ausgetragen, seine Tabellen unangetastet" konzept_zwei_leer CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "zweiter Benutzer hat die PS5-Fassung als Kachel (Prüfung 687): nichts geändert" konzept_zwei CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "zweiter Benutzer führt dieselbe Spielgruppe (Prüfung 687): nichts geändert" konzept_zwei_gruppe CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "eine Angabe der Spielgruppe nennt die Kennung: nichts geändert" konzept_angabe_kennung CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "beide Benutzer mit derselben verwaisten Zeile (Prüfung 688): beide ausgetragen samt Angaben" konzept_zwei_beide CUSA08877 0 0 "nicht installierten anderen Fassung: 2" rest 0 cid:scp:TENNIS
kfall "zweiter Benutzer: Kachel eines dritten Titels mit dieser Spielgruppe: nichts geändert, Grund genannt" konzept_zwei_dritter CUSA08877 -1 0 "noch bei einem Benutzer eingetragen" rest
kfall "zweiter Benutzer führt den Haupttitel unter anderer Spielgruppe: nichts geändert" konzept_zwei_haupt CUSA08877 -1 0 "noch bei einem Benutzer eingetragen" rest
kfall "zweiter Benutzer hat die PS5-Fassung als Kachel: Grund genannt" konzept_zwei CUSA08877 -1 0 "noch bei einem Benutzer eingetragen" rest
kfall "Wiedergabeliste (echter Aufbau) nennt die Spielgruppe mit anderem Titel: nichts geändert" konzept_liste CUSA08877 -1 0 "noch bei einem Benutzer eingetragen" rest
kfall "Wiedergabeliste ohne Bezug: ausgetragen" konzept_liste_leer CUSA08877 0 0 "ausgetragen" rest 0 cid:scp:TENNIS
kfall "Wiedergabeliste anderen Aufbaus mit Zeilen (Prüfung 689): nichts geändert, Grund genannt" konzept_liste_anders CUSA08877 -1 0 "nicht anwendbar" rest
kfall "Wiedergabeliste nennt den Haupttitel: nichts geändert" konzept_liste_haupt CUSA08877 -1 0 "noch bei einem Benutzer eingetragen" rest
kfall "zweiter Benutzer trägt die Kennung im Namen (Prüfung 689): nichts geändert" konzept_zwei_name CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "beide Benutzer mit derselben verwaisten Zeile: nur prüfen" konzept_zwei_beide CUSA08877 0 1 "nicht installierten anderen Fassung: 2" rest
kfall "Kachel-Tabelle anders aufgebaut: Grund genannt" konzept_ohne_spalte CUSA08877 -1 0 "nicht anwendbar" rest
kfall "direkt eingetragene Kachel (Weg ohne rest): ausgetragen samt Spielgruppe" konzept_homebrew KOPI00001 0 0 "nicht installierten anderen Fassung: 1" "" 0 cid:scp:KOPIE
kfall "andere Fassung installiert: nichts geändert" konzept_installiert CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "andere Fassung hat noch eine Kachel: nichts geändert, Protokoll sagt es" konzept_kachel CUSA08877 -1 0 "noch als Kachel eingetragen" rest
kfall "Spielgruppe von einem installierten Titel benutzt: nichts geändert" konzept_geteilt CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "Spielgruppe von der Kachel eines dritten Titels benutzt (Prüfung 686): nichts geändert" konzept_dritter CUSA08877 -1 0 "Spielgruppe benutzt noch ein anderer Titel" rest
kfall "Kennung in der fremden Zeile nicht im Bild: nichts geändert" konzept_andere_spalte CUSA08877 -1 0 "unbekannten Stelle" rest
# NEU 2.1 (F-082): PS5-Spiele mit Sonys Konzeptnummer - nur wenige Angaben der Spielgruppe nennen die Kennung
kfall "PS5-Spiel mit Konzeptnummer (F-082): nur prüfen" scp PPSA77001 0 1 "ai.tbl_conceptinfo 30" rest
kfall "PS5-Spiel mit Konzeptnummer (F-082): ausgetragen" scp PPSA77001 0 0 "ausgetragen" rest 0 cid:scp:0000000010001234
kfall "PS5-Spiel mit Konzeptnummer, Kennung in einer Spieleliste: ausgetragen, Liste bleibt (F-104, #3643/#3870)" scp_fremd PPSA77001 0 0 "weitere Vermerke bleiben unangetastet: 1" rest 1 cid:scp:0000000010001234
kfall "PS5-Spiel mit Konzeptnummer, Kennung in den Angaben einer anderen Spielgruppe: nichts geändert" scp_fremd_angabe PPSA77001 -1 0 "unbekannten Stelle" rest
bibfall() {   # name fall
  rm -rf $Q/v $Q/n; python3 -I $KK/test/kern/kachel_db_baum.py $Q/v $2; cp -r $Q/v $Q/n; aus=$($B/test_kachel_db $Q/n PPSA77001 0 rest); echo "INFO $1: $aus"
  v=$(python3 -I $KK/test/kern/kachel_db_bib.py $Q/v $Q/n PPSA77001); echo "$v" | sed 's/^/INFO   /'
  case "$aus" in "ERGEBNIS r=0 "*"Bibliothek"*) [ "$(echo "$v" | grep -c '^GLEICH')" = 3 ];; *) false;; esac && echo "OK   $1: Kachel weg, Bibliothek wie nach Sonys Deinstallieren, Schwester-Fassung unberührt" || { echo "FAIL $1"; RC=1; }
}
bibfall "gekauftes PS5-Spiel, Kachel tot (F-082)" scp_bib
kfall "gekauftes PS5-Spiel: nur prüfen (Datenbank nur zum Lesen offen, Prüfung 798)" scp_bib PPSA77001 0 1 "davon 2 nur zurückgesetzt" rest
kfall "Spielgruppe benutzt die Kachel einer anderen Fassung, beide nicht in der Titel-Liste (Prüfung 798): nichts geändert" scp_bib_ohneliste_kachel PPSA77001 -1 0 "unbekannten Stelle" rest
bibfall "dasselbe, Auslöser nur für eine Spalte, die wir nie ändern (Prüfung 797)" scp_bib_ausloeser_fremd
bibfall "dasselbe ohne Zeile in der Titel-Liste (Prüfung 797): auch die Spielgruppe" scp_bib_ohneliste
bibfall "dasselbe, Spielgruppe eines installierten Titels: die bleibt" scp_bib_ohneliste_teilt
kfall "Auslöser feuert beim Zurücksetzen der Spielgruppe (Prüfung 797): nichts geändert, Protokoll nennt ihn" scp_bib_ausloeser PPSA77001 -1 0 "(t_jede), der beim Zurücksetzen" rest
kfall "Auslöser für eine Spalte, die wir setzen: nichts geändert, Protokoll nennt ihn" scp_bib_ausloeser_spalte PPSA77001 -1 0 "(t_spalte), der beim Zurücksetzen" rest
export KZ_VORPRUEFUNG_AUS=1
kfall "Netz: Auslöser feuert beim Zurücksetzen - zurückgenommen" scp_bib_ausloeser PPSA77001 -1 0 "änderten sich" rest
unset KZ_VORPRUEFUNG_AUS
kfall "Kennung im Bild UND im Namen (Prüfung 686): nichts geändert" konzept_auch_name CUSA08877 -1 0 "unbekannten Stelle" rest
kfall "Kachel-Tabelle anders aufgebaut (ohne Spielgruppe): nichts geändert" konzept_ohne_spalte CUSA08877 -1 0 "unbekannten Stelle" rest
# zwei tote Titel nennen sich gegenseitig (#1443 Miles Morales <-> Spider-Man Remastered): nacheinander austragen, danach beide weg,
# der Vermerk der installierten Titel bleibt
rm -rf $Q/v $Q/n; python3 -I $KK/test/kern/kachel_db_baum.py $Q/v kaufvermerk_gegenseitig; cp -r $Q/v $Q/n
a1=$($B/test_kachel_db $Q/n CUSA08877 0 rest); rm -rf $Q/m; cp -r $Q/n $Q/m; a2=$($B/test_kachel_db $Q/n CUSA08878 0 rest)
echo "INFO gegenseitig 1: $a1"; echo "INFO gegenseitig 2: $a2"
case "$a1|$a2" in "ERGEBNIS r=0 "*"|ERGEBNIS r=0 "*) echo "OK   gegenseitige Vermerke zweier toter Titel: beide ausgetragen";; *) echo "FAIL gegenseitige Vermerke"; RC=1;; esac
v=$(python3 -I $KK/test/kern/kachel_db_vergleich.py $Q/v $Q/m CUSA08877 3); echo "$v" | sed 's/^/INFO   /'
[ "$(echo "$v" | grep -c '^GLEICH')" = 3 ] && echo "OK   gegenseitig Schritt 1: CUSA08877 weg bis auf 3 unangetastete Vermerke, sonst alles gleich" || { echo "FAIL gegenseitig Schritt 1"; RC=1; }
v=$(python3 -I $KK/test/kern/kachel_db_vergleich.py $Q/m $Q/n CUSA08878 0); echo "$v" | sed 's/^/INFO   /'
[ "$(echo "$v" | grep -c '^GLEICH')" = 3 ] && echo "OK   gegenseitig Schritt 2: CUSA08878 nirgends mehr, sonst alles gleich" || { echo "FAIL gegenseitig Schritt 2"; RC=1; }
n=$(python3 -I -c "import sqlite3,sys; c=sqlite3.connect('file:'+sys.argv[1]+'?mode=ro',uri=True); print(c.execute(\"select count(*) from tbl_iconinfo_0437918234 where titleId in ('CUSA08877','CUSA08878')\").fetchone()[0], c.execute(\"select count(*) from tbl_iconinfo_0437918234 where entRelatedTitles1='CUSA08877' and titleId='ORIG00001'\").fetchone()[0])" $Q/n/app.db)
[ "$n" = "0 1" ] && echo "OK   gegenseitig: eigene Zeilen beider weg, Vermerk des installierten Titels steht noch" || { echo "FAIL gegenseitig: $n"; RC=1; }
# NEU 1.8 (#1443, God of War Ragnarök PPSA08330): Ordner mit nur Update-Arbeitsdateien zählt als "kein Spiel" (app/rest_ordner.h)
rm -rf $Q/ro; mkdir -p $Q/ro; $B/test_rest_ordner $Q/ro || RC=1
# Sony schreibt gerade (hält appinfo.db): nichts geändert, auch app.db nicht
rm -rf $Q/v $Q/n; python3 -I $KK/test/kern/kachel_db_baum.py $Q/v normal; cp -r $Q/v $Q/n
python3 -I -c "import sqlite3,time,sys; c=sqlite3.connect(sys.argv[1],isolation_level=None); c.execute('BEGIN EXCLUSIVE'); open(sys.argv[2],'w').close(); time.sleep(6)" $Q/n/appinfo.db $Q/belegt.flag &
BP=$!; for i in $(seq 1 50); do [ -f $Q/belegt.flag ] && break; sleep 0.1; done
aus=$($B/test_kachel_db $Q/n KOPI00001 0); wait $BP; echo "INFO belegt: $aus"
case "$aus" in "ERGEBNIS r=-1 "*|"ERGEBNIS r=-2 "*) echo "OK   appinfo.db belegt: nichts geändert (Rückgabe negativ)";; *) echo "FAIL appinfo.db belegt: $aus"; RC=1;; esac
[ "$(cd $Q/v; sha256sum app.db appinfo.db)" = "$(cd $Q/n; sha256sum app.db appinfo.db)" ] && echo "OK   appinfo.db belegt: beide Dateien unverändert" || { echo "FAIL appinfo.db belegt: verändert"; RC=1; }
echo $RC > $T/_rc_teil4
}
teil5() {   # NEU 2.0 (F-028): JPEG-XR-Leser für HDR-Aufnahmen, unter ASAN, mit absichtlich beschädigten Dateien
echo "== Teil 5: kern/jxr_lesen.c"
local RC=0
gcc -O1 -g -Wall -Wextra -fsanitize=address $KK/kern/jxr_lesen.c $KK/test/kern/test_jxr.c -Wl,--wrap=malloc,--wrap=calloc -o $B/test_jxr || { echo "FAIL Bau test_jxr"; RC=1; }
ASAN_OPTIONS=detect_leaks=1 $B/test_jxr $KK/test/kern/jxr/hdr_probe.jxr $KK/test/kern/jxr/sdr_probe.jxr $KK/test/kern/jxr/bgra_probe.jxr 3000 2>&1 | grep -v "^Insufficient memory" | head -60; [ "${PIPESTATUS[0]}" = 0 ] || { echo "FAIL test_jxr"; RC=1; }
echo $RC > $T/_rc_teil5
}
teil6() {   # NEU 2.1 (Prüfung 802 P3-2): Lesefehler und Speichermangel an jeder Stelle - nie "anders als bekannt", nie etwas Halbes
echo "== Teil 6: app/spielstand_db.c bei Speichermangel und unterbrochenem Lesen"
local RC=0 Q=$T/stoer f; rm -rf $Q; mkdir -p $Q
gcc -O2 -g -Wall -std=gnu11 -D_DEFAULT_SOURCE -DKZ_TESTSCHALTER $KK/test/kern/test_db_stoerung.c -lm -o $B/test_db_stoerung || { echo "FAIL Bau test_db_stoerung"; echo 1 > $T/_rc_teil6; return; }
python3 -I $KK/test/kern/kachel_db_baum.py $Q/a normal; python3 -I $KK/test/kern/kachel_db_baum.py $Q/b scp_bib; python3 -I $KK/test/kern/kachel_db_baum.py $Q/c konzept
python3 -I - $Q/savedata.db <<'EOP'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.execute("CREATE TABLE savedata (id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL, title_id NOT NULL, dir_name NOT NULL, main_title NOT NULL, size_kib, mtime NOT NULL, game_title_id NOT NULL)")
c.execute("CREATE INDEX savedata_index on savedata(title_id, dir_name, size_kib, mtime, game_title_id)")
c.executemany("INSERT INTO savedata (title_id, dir_name, main_title, mtime, game_title_id) VALUES (?,?,?,?,?)", [("PPSA%05d" % (3500 + n % 40), "Stand%d" % n, "Titel", 1761980000 + n, "PPSA%05d" % (3500 + n % 40)) for n in range(400)])
c.commit(); c.close()
EOP
cp $Q/savedata.db $Q/save2.db; cp $Q/savedata.db $Q/save3.db; python3 -I -c "import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); c.execute('create table tbl_appinfo (titleId, key, val)'); c.executemany('insert into tbl_appinfo values (?,?,?)', [('CUSA%05d' % (8500+n%30), 'SERVICE_ID_ADDCONT_ADD_%d' % (n//30), chr(13)+chr(10)+'  ') for n in range(210)]); c.commit()" $Q/appinfo.db
for f in teilt ps4teilt ps4extern fremd unbenutzt_app; do python3 -I $KK/test/kern/kachel_db_baum.py $Q/$f $f; done
local A=/av_contents/photo/NPXS40087/PPSA03530/318/20261101_174354_00830999.jxr; mkdir -p $Q/ak; cp $T/aufnkonto/quelle.db $T/aufnkonto/quelle.sql $T/aufnkonto/getauscht.db $T/aufnkonto/frei.db $Q/ak/   # Aufnahmen: Dateien aus aufn_konto.py
python3 -I -c "import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); c.execute('delete from tbl_PhotoVideo'); c.execute('delete from tbl_ExtraData'); c.commit()" $Q/ak/getauscht.db
st() { $B/test_db_stoerung $2 $3 $4 $5 $6 > $Q/aus$1.txt & }
st 1 $Q/a KOPI00001 0 0; st 2 $Q/b PPSA77001 1 0; st 3 $Q/c CUSA08877 1 0; st 4 $Q/savedata.db PPSA03530 2 0; st 5 $Q/save2.db PPSA09999 3 0; st 6 $Q/appinfo.db CUSA08519 4 0; st 7 $Q/save3.db PPSA03530 5 0
st 8 $Q/teilt KOPI00001 0 -1; st 9 $Q/ps4teilt CUSA08877 1 -1; st 10 $Q/ps4extern CUSA08877 1 -1; st 11 $Q/fremd KOPI00001 0 -1; st 12 $Q/unbenutzt_app KOPI00001 0 0
st 13 $Q/ak/quelle.db $A 6 0; st 14 $Q/ak/getauscht.db $A 7 0 $Q/ak/quelle.sql; st 15 $Q/ak/frei.db $A 7 -1 $Q/ak/quelle.sql; wait   # Schutzfälle: die Ablehnung darf nie ausfallen
for f in $(seq 15); do cat $Q/aus$f.txt; [ "$(grep -c '^OK' $Q/aus$f.txt)" = 3 ] || { echo "FAIL Störung $f: nicht alle drei Läufe in Ordnung"; RC=1; }; done
echo $RC > $T/_rc_teil6
}
for t in teil1 teil2 teil3 teil4 teil5 teil6; do rm -f $T/_rc_$t; $t > $T/_aus_$t.txt 2>&1 & done
wait
for t in teil1 teil2 teil3 teil4 teil5 teil6; do cat $T/_aus_$t.txt; [ "$(cat $T/_rc_$t 2>/dev/null)" = 0 ] || RC=1; done
date "+%Y-%m-%d %H:%M:%S FERTIG"
grep -q "^FAIL" "$K/test/kern/ergebnis/sauber.log" && RC=1
echo "FEHLERZAHL $(grep -c '^FAIL' "$K/test/kern/ergebnis/sauber.log")"
exit $RC
