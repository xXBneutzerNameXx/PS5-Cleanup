#!/bin/bash
# Test private Ordner von Programmen (Playden & Co., Entwurf 1.0.9, aufgenommen 1.0.10: nur bekannte Programme, nie über Verknüpfungen) - läuft in WSL.
export PLAYDEN_WEB=zu   # NEU 1.0.10 (12.11.2026): Playden gilt im Test als geschlossen (zugriff_datei.c d_playden_web)
# "Privat" am PC = Rechte 000 (wirkt nur ohne root). Echt (seteuid) prüfbar nur an der PS5.
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.0"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
B=$HOME/ps5c-bau/test; T=$HOME/ps5c-test/privat; RF=$KK/test/ref105
mkdir -p "$K/test/kern/ergebnis" $B $T
exec > "$K/test/kern/ergebnis/privat.log" 2>&1
set -o pipefail
RC=0
date "+%Y-%m-%d %H:%M:%S Start"
if [ "$(id -u)" = "0" ]; then echo "FAIL läuft als root - Rechte 000 wirken dann nicht, der Test sagt nichts"; echo "FEHLERZAHL 1"; exit 1; fi
KERN="$(ls $KK/kern/*.c | tr "\n" " ")"
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_privat.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_privat || { echo BAU FEHLGESCHLAGEN; exit 1; }
baum() {   # $1: zugriff = dazu private Ordner in Sony-Bereichen (dort darf nie gewechselt werden)
  [ -d $T/w ] && chmod -R u+rwx $T/w 2>/dev/null; rm -rf $T/w; cp -r $RF/schutz_v1 $T/w
  P=$T/w/user/data/playden   # wie Playden (leolobato/playden-ps5 self_heal.cpp): runtime-state, user/game-settings-private, art, games/<Kennung>
  mkdir -p $P/runtime-state/requests $P/runtime-state/trash $P/user/game-settings-private $P/art $P/games/PPSA12345
  printf '{"version":1}\n' > $P/config.json
  head -c 300 /dev/zero | tr '\0' 'x' > $P/runtime-state/state.json      # über 64 Byte: der Selbstschutz liest den Anfang
  printf '{"r":1}\n' > $P/runtime-state/requests/r1.json
  { printf '"SteamLogin"\n{ "user" "x" }\n'; head -c 200 /dev/zero | tr '\0' 'y'; } > $P/user/steam.vdf
  printf '{"x":2}\n' > $P/user/game-settings-private/settings.json
  { printf '\x89PNG\r\n\x1a\n'; head -c 200 /dev/zero; } > $P/art/a.png
  head -c 5000 /dev/zero | tr '\0' 'g' > $P/games/PPSA12345/game.bin
  ln -s runtime-state $P/zeiger
  chmod 1777 $P/user
  M=$T/w/mnt/ext1/homebrew/privatapp; mkdir -p $M/cache; head -c 100 /dev/zero | tr '\0' 'm' > $M/cache/x.bin; printf '{}\n' > $M/app.json
  # NEU 1.0.10: privatapp ist unbekannt (bleibt geschützt) - snes9x ist bekannt (APP_DATEN), dort darf gewechselt werden
  S=$T/w/mnt/ext1/homebrew/snes9x; mkdir -p $S/cache; head -c 100 /dev/zero | tr '\0' 's' > $S/cache/s.bin; printf '{}\n' > $S/app.json
  # NEU 1.0.10 (Codex-Prüfung 126, P1): Verknüpfungen IM privaten Ordner, die aus dem Testbaum hinaus zeigen - nie verfolgen
  rm -rf $T/aussen; mkdir -p $T/aussen; echo geheim > $T/aussen/g.txt
  ln -s ../../../../../aussen $P/runtime-state/aussen; ln -s ../../../../../aussen/g.txt $P/runtime-state/g.lnk
  if [ "$1" = zugriff ]; then
    mkdir -p $T/w/user/home/10000000/privat $T/w/mnt/ext1/user/privat
    echo geheim > $T/w/user/home/10000000/privat/x; echo geheim > $T/w/mnt/ext1/user/privat/x
    chmod 000 $T/w/user/home/10000000/privat $T/w/mnt/ext1/user/privat
    # NEU 1.0.10 (PS5-Test 12.11.2026 19:49): Playdens Listen - die Installationsliste im privaten Ordner (prüfen und austragen als Besitzer)
    printf '{"schema_version":1,"reservations":[{"install_id":"steam-5050","title_id":"FAKE78050"}],"installs":[{"install_id":"steam-5050","title_id":"FAKE78050","app_id":5050,"install_path":"/data/playden-games/5050","state":"ready","journal":null}]}' > $P/runtime-state/installs.json
    chmod 600 $P/runtime-state/installs.json
    mkdir -p $T/w/user/data/playden-games/5050; printf '5050\tinternal\t100\n7\tinternal\t5\n' > $T/w/user/data/playden-games/.playden-games
    # NEU 1.0.10 (22:40, PS5-Test 12:46: RMDA steam-223850.kept scheiterte): aufgehobene Spielstände wie Playden sie anlegt - privat, verschachtelt
    K2=$P/games/steam-223850.kept; mkdir -p "$K2/drive_c/users/steamuser/Saved Games/Bethesda"
    printf 'save1' > "$K2/drive_c/users/steamuser/Saved Games/Bethesda/s1.sav"; printf '{"k":1}\n' > $K2/kept.json
    chmod 000 $K2
    # NEU 1.0.10 (PS5-Test 13.11.2026 08:19): Ordner, die sich öffnen lassen, deren Geöffnetes aber unbrauchbar ist (OFFEN_UNBRAUCHBAR)
    K3=$P/games/steam-77777.kept; mkdir -p $K3/drive_c/a; printf 'x' > $K3/drive_c/a/x.sav; printf '{}' > $K3/kept.json
    K4=$P/games/steam-88888.kept; mkdir -p $K4/innen/tief; printf 'y' > $K4/innen/tief/y.sav; printf 'z' > $K4/z.txt
    mkdir -p $P/games/steam-55555.kept $P/games/tausch-b; printf 'a' > $P/games/steam-55555.kept/a.txt; printf 'b' > $P/games/tausch-b/b.txt   # Codex-Prüfung 184
    K6=$P/games/steam-66666.kept; mkdir -p $K6/innen/ro $P/games/tausch-c; printf 'r' > $K6/innen/ro/r.txt; chmod 555 $K6/innen/ro; printf 'c' > $P/games/tausch-c/c.txt   # Codex-Prüfung 185
    mkdir -p $P/games/steam-33333.kept/innen3/tief $P/games/steam-33334.kept/a $P/games/steam-33335.kept $P/games/tausch-e; printf 'x' > $P/games/steam-33333.kept/innen3/tief/x.sav; printf 'y' > $P/games/steam-33334.kept/a/y.sav; printf 'k' > $P/games/steam-33335.kept/k.txt; printf 'e' > $P/games/tausch-e/e.txt   # PS5 12:25
    mkdir -p $P/games/steam-11111.kept/u1; printf 'd' > $P/games/steam-11111.kept/u1/sid; printf 'x' > $P/games/steam-11111.kept/u1/x.txt   # PS5 12:50
    mkdir -p $P/games/steam-12121.kept/innen5/t; printf 'g' > $P/games/steam-12121.kept/innen5/t/g.txt   # PS5 12:58
    mkdir -p $P/games/steam-13131.kept/innen6/t; printf 'g' > $P/games/steam-13131.kept/innen6/t/g.txt   # Codex-Prüfung 193 (1)
    mkdir -p $P/games/steam-14141.kept/innen7/t; printf 'g' > $P/games/steam-14141.kept/innen7/t/g.txt   # Codex-Prüfung 194
    mkdir -p $P/games/steam-21211.kept/innen8/t $P/games/steam-21212.kept/a; printf 'g' > $P/games/steam-21211.kept/innen8/t/g.txt; printf 'h' > $P/games/steam-21212.kept/a/h.txt   # PS5 23:35, Codex-Prüfung 217
    # Prüfung 756 (P2): gewöhnliche Dateien, ein privater Ordner und ein unlesbarer Ordner zusammen - gezählt wird, was wirklich weg ist
    mkdir -p $P/games/misch/a $P/games/misch/z-privat $P/games/misch/m-tot; printf 'x' > $P/games/misch/a/x.txt; printf 'r' > $P/games/misch/m-tot/r.txt; chmod 000 $P/games/misch/z-privat
    # Codex-Prüfung 172 (3): der Ordner eines bekannten Programms ist SELBST privat
    G=$T/w/user/data/gamecompressor; mkdir -p $G/sub; printf 'a' > $G/a.txt; printf 'b' > $G/sub/b.txt; chmod 000 $G
    # NEU 1.5.1 (#843): Ordner eines UNBEKANNTEN Programms direkt in /user/data, selbst privat (isShelf: console-shelf, 0700, Besitzer 1)
    C=$T/w/user/data/console-shelf; mkdir -p $C/tile-jobs-v1; printf 's' > $C/settings.ini; printf 'j' > $C/tile-jobs-v1/j.txt; chmod 000 $C
    # NEU 1.4 (Rückmeldung #211): Homebrew-App wie PS5X360 - privater Ordner phone-camera; dazu zwei Ordner, die nicht als App gelten
    # NEU 1.5 (#744/#751, PS5-Test 04.12.2026): PPSA50016 - phone-camera darf auch sein Besitzer nicht öffnen (BESITZER_OHNE_RECHTE)
    # Codex-Prüfung 601: PPSA50017 (Einbindung), PPSA50018 (Tausch), PPSA50019 (freigeben und zurückstellen)
    for H in PPSA50011:PPSA50011 PPSA50012:PPSA59999 PPSA50013:- PPSA50016:PPSA50016 PPSA50017:PPSA50017 PPSA50018:PPSA50018 PPSA50019:PPSA50019; do
      HN=${H%%:*}; HK=${H##*:}; HO=$T/w/user/data/homebrew/$HN; mkdir -p $HO/sce_sys $HO/phone-camera $HO/assets
      printf 'k' > $HO/phone-camera/cert.pem; printf 'r' > $HO/assets/rom.txt
      [ "$HK" != "-" ] && printf '{"titleId":"%s","titleName":"Test"}\n' $HK > $HO/sce_sys/param.json
      chmod 000 $HO/phone-camera
    done
    # NEU 1.5 (Rückmeldung #744): App-Ordner mit privaten Ordnern - der Test stellt mit SCE_SYS_ZUERST die Lese-Reihenfolge der PS5 nach
    # (ohne die Korrektur scheitert er, gegengeprüft 03.12.2026)
    HO=$T/w/user/data/homebrew/PPSA50014; mkdir -p $HO/sce_sys $HO/assets
    printf 'r' > $HO/assets/rom.txt; printf '{"titleId":"PPSA50014","titleName":"Test"}\n' > $HO/sce_sys/param.json
    for PN in a-privat m-privat z-privat phone-camera cam744 0-privat; do mkdir -p $HO/$PN/sub; printf 'k' > $HO/$PN/bild.txt; printf 'k' > $HO/$PN/sub/b2.txt; chmod 000 $HO/$PN; done
  fi
  if [ "$1" = kern744 ]; then   # NEU 1.5 (Codex-Prüfung 598, P2): App-Ordner mit eingeblendetem folder-source - wird in Teilpfade zerlegt
    HO=$T/w/user/data/homebrew/PPSA50015; mkdir -p $HO/sce_sys $HO/folder-source $HO/z-privat/sub $HO/a-daten
    printf '{"titleId":"PPSA50015","titleName":"Test"}\n' > $HO/sce_sys/param.json; printf 's' > $HO/folder-source/spiel.txt
    printf 'k' > $HO/z-privat/sub/b.txt; printf 'd' > $HO/a-daten/d.txt; chmod 000 $HO/z-privat
  fi
  # NEU 1.7 (#1189, PS5-Test 08.12.2026 T7/T8 - mit 1.6 auf der PS5 beide Sicherheitsstopp): wie die Testordner der Testumgebung
  if [ "$1" = m2_t7 ]; then H7=$T/w/mnt/ext1/homebrew/PPSA99777; mkdir -p $H7/bug-reports; printf 't' > $H7/inhalt.txt; printf 'b' > $H7/bug-reports/bericht_001.txt; chmod 000 $H7/bug-reports; fi
  # NEU 1.7 (#1293): homebrew-Ordner, dessen Ziel selbst beim Löschen die Rechte 000 hat (der Test setzt sie erst nach dem Nachschauen)
  if [ "$1" = t11 ]; then H11=$T/w/user/data/homebrew/PPSA99025; mkdir -p $H11/sce_sys $H11/daten; printf '{"titleId":"PPSA99025","titleName":"Test 1293"}\n' > $H11/sce_sys/param.json; printf 'd' > $H11/daten/d.txt; fi
  if [ "$1" = m2_t10 ]; then H10=$T/w/mnt/ext1/homebrew/PPSA99780; mkdir -p $H10/sce_sys $H10/cache; printf '{"titleId":"PPSA99780","titleName":"Test"}\n' > $H10/sce_sys/param.json; printf 's' > $H10/cache/longshot_swap.bin; chmod 400 $H10/cache/longshot_swap.bin; chmod 500 $H10/cache; fi
  # NEU 1.7: m2_t8_sm = wie T8, aber der Ordner ist ein Suchordner von ShadowMount (config.ini) - er bleibt leer stehen
  if [ "$1" = m2_t8_sm ]; then mkdir -p $T/w/user/data/shadowmount; printf 'scanpath=/mnt/ext1/testprog_99778\n' > $T/w/user/data/shadowmount/config.ini; fi
  if [ "$1" = m2_t8 ] || [ "$1" = m2_t8_sm ]; then H8=$T/w/mnt/ext1/testprog_99778; mkdir -p $H8/save-r40/tief; printf 't' > $H8/inhalt.txt; printf 'p' > $H8/save-r40/bericht_001.txt; printf 'x' > $H8/save-r40/tief/x.bin; chmod 000 $H8/save-r40/tief $H8/save-r40; fi
  if [ "$1" = zugriff ]; then mkdir -p $T/w/user/data/homebrew/PPSA50018/tausch; printf 't' > $T/w/user/data/homebrew/PPSA50018/tausch/t.txt; chmod 000 $T/w/user/data/homebrew/PPSA50018/tausch; fi
  chmod 000 $P/runtime-state $P/user/game-settings-private $P/art $P/games/PPSA12345 $P/user/steam.vdf $M/cache $S/cache
}
for art in zugriff ohne kern kern744 m2 m2_000 m2_000_npxs m2_t7 m2_t8 m2_t8_sm m2_t10 t11 sim kaputt kaputt_ende kaputt_nachlauf kaputt_selbst; do
  echo "-- $art"
  baum $art
  (cd $T; RMDA=1 FAKESM=1 $B/test_privat $T $art) | grep -v "^LOG:" || { echo "FAIL Testprogramm meldet Fehler (Rückgabewert)"; RC=1; }
done
# NEU 1.7 (da_Chris86 08.12.2026: Kompatibilität bis FW 13.60 "um jeden Preis"): dieselben Fälle mit Übernahme gesperrter Ordner im Nachbau
# der Firmware 13.x - Aufrufe mit Ordner-Griff scheitern (PS5C_NUR_PFAD=1: EINVAL, =2: verändernde mit EPERM wie #22), es geht über den Pfad
gcc -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-missing-field-initializers -Wno-clobbered -DKERN_LOESCHEN \
   -DPS5C_SDK_NACHBILDUNG -include $KK/bau/ps5_systemaufrufe.h -I$KK/bau/pcre2-pc/include -I$KK/bau/cjson \
   $KERN $KK/bau/cjson/cJSON.c $KK/test/kern/test_privat.c -L$KK/bau/pcre2-pc/lib -lpcre2-8 -lpthread -o $B/test_privat_nb || { echo "FAIL BAU Nachbau FW 13.x"; RC=1; }
if [ -x $B/test_privat_nb ]; then
  for np in 1 2; do for art in zugriff m2_t7 m2_t8 t11; do
    echo "-- $art (Nachbau FW 13.x, PS5C_NUR_PFAD=$np)"
    baum $art
    (cd $T; PS5C_NUR_PFAD=$np RMDA=1 FAKESM=1 $B/test_privat_nb $T $art) | grep -v "^LOG:" || { echo "FAIL Nachbau FW 13.x: $art (PS5C_NUR_PFAD=$np)"; RC=1; }
  done; done
fi
chmod -R u+rwx $T/w 2>/dev/null
date "+%Y-%m-%d %H:%M:%S FERTIG"
exit $RC
