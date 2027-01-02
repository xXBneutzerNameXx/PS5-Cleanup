#!/bin/bash
# PS5 Cleanup 1.0.6 – Oberfläche am Fernseher für die PS5 bauen (in WSL mit ps5-payload-sdk)
# Aufruf aus Git-Bash:  wsl.exe -e bash -lc 'bash "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1/app/bauen.sh"'
# Baut drei Fassungen OHNE Löschbefehle (ohne KERN_LOESCHEN, Zugriff immer Simulation) und die Release-Fassung MIT (27.10.2026):
#   ausgabe/release/eboot.elf     Release 1.1: löscht wirklich nach Bestätigung (erst nach Praxistest-Freigabe auf die PS5)
#   ausgabe/schritt9/eboot.elf    Testversion Schritt 9: nur nachschauen (Löschen auch als Simulation gesperrt)
#   ausgabe/simulation/eboot.elf  Schritt 10: Simulation der Bereinigung
#   ausgabe/pruefen/eboot.elf     Prüflauf (auf der PS5 als pruefen.elf) vor Schritt 10: wie schritt9, dazu Schutzentscheidungen, Größen, Auswahl (nur lesen)
#   ausgabe/testlauf/eboot.elf    NEU 1.0.8 (Arbeitsplan 2.7): wie release, dazu Mitschnitt und Bildschirmbilder (-DMITSCHNITT) - nur für
#                                 da_Chris86s Abschlusstest, nie veröffentlichen (start/bauen_release.sh prüft, dass release nichts davon enthält)
set -e
export PS5_PAYLOAD_SDK=$(getent passwd "$(id -un)" | cut -d: -f6)/ps5-payload-sdk-master   # 2.0: SDK-Stand master (14.00-14.42; echtes Home, Tests setzen HOME um), doku/ARBEITSPLAN_2.0.md
# NEU 1.1: VERSION_TEST nur als reine Versionsnummer (z. B. 1.0.1)
if [ -n "$VERSION_TEST" ] && ! [[ "$VERSION_TEST" =~ ^[0-9]{1,5}(\.[0-9]{1,5}){1,3}$ ]]; then echo "BAU FEHLGESCHLAGEN: VERSION_TEST ungültig"; exit 1; fi
export VERSION_TEST
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.1"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
CC=$PS5_PAYLOAD_SDK/bin/prospero-clang
NM=$PS5_PAYLOAD_SDK/bin/llvm-nm
mkdir -p "$K/app/ausgabe"
# NEU 02.11.2026 (aus Plan 1.0.8 4a vorgezogen): Marke "sauber durchgelaufen" erst ganz am Ende - start/bauen_release.sh baut nur damit
rm -f "$K/app/ausgabe/_bau_ok"
exec > >(tee "$K/app/ausgabe/_bauen.log") 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
cd "$KK/app"
# NEU 1.0.7 (da_Chris86 31.10.2026 23:57 "wieder nur 1 cpu ausgelastet?"): die vier Fassungen gleichzeitig bauen. Die Schritte je
# Fassung sind unverändert (gleiche Prüfungen, gleicher Abbruch bei Fehlern); jede schreibt ihr Protokoll erst in eine eigene
# Datei, am Ende stehen alle vier in fester Reihenfolge in _bauen.log. Vorher liefen sie nacheinander (der SQLite-Teil je Fassung auf einem Kern).
bau() {
  fassung=$1
  O=$HOME/ps5c-bau/app_$fassung; rm -rf $O; mkdir -p $O "$K/app/ausgabe/$fassung"
  D=""; X=""; [ $fassung = schritt9 ] && D="-DNUR_LESEN"
  [ $fassung = hintergrund ] && D="-DNUR_LESEN -DHINTERGRUND"   # NEU 1.3 (Probe 18.11.2026): wie schritt9, aber ohne Bild als Hintergrundprogramm (Payload)
  # NEU 1.3 (Hintergrundbetrieb, Plan S6): die TV-App (ohne Kern-Lauf, zeigt und bedient den Hintergrund) und beide als echte Fassung
  [ $fassung = hg_release ] && D="-DKERN_LOESCHEN -DHINTERGRUND"
  [ $fassung = hg_testlauf ] && D="-DKERN_LOESCHEN -DHINTERGRUND -DMITSCHNITT"   # NEU 2.0 (O5): Mitschnitt im App-Betrieb (FW 14.xx) - nie ein Release
  ECHT=0; { [ $fassung = release ] || [ $fassung = testlauf ] || [ $fassung = hg_release ] || [ $fassung = hg_testlauf ]; } && ECHT=1   # NEU 1.0.8: testlauf = release + Mitschnitt, gleiche Prüfungen
  [ $fassung = pruefen ] && { D="-DNUR_LESEN -DPRUEFLAUF"; X="pruefen.c"; }
  [ $fassung = release ] && D="-DKERN_LOESCHEN"   # 27.10.2026: Release - löscht wirklich (nach Bestätigung); erst nach da_Chris86s Praxistest-Freigabe auf die PS5
  [ $fassung = testlauf ] && D="-DKERN_LOESCHEN -DMITSCHNITT"
  # NEU 1.1.1 (da_Chris86 17.11.2026): Diagnose-Fassung für FW 13.x - wie die Simulation (kann nichts löschen, Schreibsperre), dazu die
  # Weg-Diagnose (app/plattform_ps5.c wegdiagnose: nur lesende Aufrufe, Ergebnis ins Protokoll)
  [ $fassung = diagnose ] && D="-DWEG_DIAGNOSE"
  # NEU 1.1 (Weg D, da_Chris86 15.11.2026): eigene geprüfte HTTPS-Verbindung (app/netz_tls.c, mbedTLS 3.6 aus bau/mbedtls-ps5, gebaut mit
  # bau/mbedtls-ps5/bauen_mbedtls.sh) nur in release und testlauf - die Testfassungen ohne Löschen bleiben bei Sonys Bibliothek
  NC=""; CL=""; [ $ECHT = 1 ] && { D="$D -DMIT_NETZ_TLS"; NC="netz_tls.c"; CL="-L$KK/bau/mbedtls-ps5/lib -lmbedtls_ps5"; }
  # NEU 1.1: Update-Test-ELF - nur testlauf gibt sich als ältere Version aus (VERSION_TEST=1.0.1 bash bauen.sh)
  [ $fassung = testlauf ] && [ -n "$VERSION_TEST" ] && D="$D -DVERSION_TEST=\"$VERSION_TEST\""
  # NEU 1.1 (da_Chris86 16.11.2026 18:37): Bilder-Fassung für die App-Bilder - testlauf (Mitschnitt mit Bildschirmbildern), aber mit der
  # Anzeige der echten Version ("1.1", keine Bauzeit) - nie zusammen mit VERSION_TEST (BILDER=1 bash bauen.sh)
  if [ -n "$BILDER" ] && [ -n "$VERSION_TEST" ]; then echo "BAU FEHLGESCHLAGEN: BILDER und VERSION_TEST zusammen"; exit 1; fi
  [ $fassung = testlauf ] && [ -n "$BILDER" ] && D="$D -DBILDER_FASSUNG"
  SD=""; [ $ECHT = 1 ] && SD="spielstand_db.c"   # NEU 1.0.7 (01.11.2026): Spielstand-Liste austragen - eigene SQLite MIT Dateizugriff, nur in der echten Fassung
  # 1.0.7 (31.10.2026): alle Programmteile gleichzeitig übersetzen (alle Kerne) - Ergebnis wie vorher, bricht bei einem Fehler ab
  # NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 5): Fassungen ohne Löschen mit Schreibsperre (bau/nurlesen.h) - außer plattform_ps5.c
  # (Startordner-Teil, wird über nm unten geprüft). Datenbank-Prüfung (db/) mit SQLite ohne Dateizugriff in allen Fassungen.
  NL=""; [ $ECHT != 1 ] && NL="-include $KK/bau/nurlesen.h"
  # NEU 1.1.1 (Sicherheitsfix 17.11.2026, Rückmeldungen #9/#13 "Bad file descriptor"): JEDE Datei bekommt die Dateisystem-Aufrufe mit
  # Fehlerauswertung (bau/ps5_systemaufrufe.h) statt der rohen SDK-Stubs - nach nurlesen.h, damit die Schreibsperre zuerst greift
  SA="-include $KK/bau/ps5_systemaufrufe.h"
  export CC D O KK NL SA
  printf '%s\n' $KK/kern/*.c $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c app.c plattform_ps5.c qrcodegen.c fern.c upd_suche.c $X $SD $NC | xargs -P "$(nproc)" -I{} bash -c \
    'G="$SA"; case "$(basename "{}")" in app.c|pruefen.c) G="";; esac; F="$NL"; case "$(basename "{}")" in plattform_ps5.c) F="";; netz_tls.c) F="-I$KK/bau/mbedtls-ps5/include";; spielstand_db.c) F="-D_BSD_SOURCE -std=gnu11";; app.c|pruefen.c) [ -n "$NL" ] && F="$NL -DNURLESEN_MIT_SDL -DNURLESEN_OHNE_UNISTD";; esac; $CC -c -O2 -ffunction-sections -fdata-sections -Wall -Wno-missing-field-initializers $D $F $G -I$KK/bau/sdl2/include -I$KK/bau/pcre2-ps5/include -I$KK/bau/cjson "{}" -o $O/$(basename "{}" .c).o'
  if [ $ECHT != 1 ]; then   # NEU 1.0.7: jedes fopen lesend (außer plattform_ps5.c - siehe nm-Prüfung)
    FF=0; for q in $KK/kern/*.c $KK/db/db_pruefen.c $KK/db/db_lesen.c app.c upd_suche.c $X; do   # NEU 1.3: upd_suche.c (nur lesen)
      FX="$NL"; case "$(basename $q)" in app.c|pruefen.c) FX="$NL -DNURLESEN_MIT_SDL -DNURLESEN_OHNE_UNISTD";; esac
      $CC -E $D $FX -I$KK/bau/sdl2/include -I$KK/bau/pcre2-ps5/include -I$KK/bau/cjson "$q" 2>/dev/null | python3 -I $KK/bau/fopen_pruefen.py "$(basename $q)" > /dev/null || { echo "BAU FEHLGESCHLAGEN: fopen nicht lesend in $q ($fassung)"; FF=1; }
    done
    [ $FF = 0 ] && echo "-- fopen in Kern, Datenbank-Prüfung und Oberfläche: nur lesend ($fassung)" || exit 1
  fi
  # NEU 1.9 (schlanker bauen, doku/SCHLANKER_1.9.md): -ffunction-sections + --gc-sections - nie aufgerufener Code kommt nicht ins Programm
  $CC $O/*.o -L$KK/bau/sdl2/lib -L$KK/bau/pcre2-ps5/lib -lSDL2 -lpcre2-8 $CL \
    -lSceVideoOut -lSceAudioOut -lScePad -lSceUserService -lSceSystemService \
    -lSceImeDialog -lSceKeyboard -lSceIpmi -lSceAppInstUtil -lkernel_sys -Wl,--gc-sections -o $O/eboot.elf
  # NEU 1.1.1: kein roher SDK-Systemaufruf ohne Fehlerauswertung im fertigen Programm (libc.a syscalls.o: openat, fstatat, ... liefern
  # einen Fehler als positive Zahl, die wie ein gültiger Datei-Griff aussieht). Steckt einer drin, bricht der Bau ab.
  # Geprüft wird, was UNSER Code aufruft (offene Verweise der Objektdateien): keiner dieser Namen darf noch auf libc.a zeigen.
  # app.c/pruefen.c bekommen den Kopf nicht (app.c hat ein eigenes dup) - rufen sie einen dieser Namen, schlägt genau diese Prüfung an.
  ROH=$($NM -u $O/*.o | awk '{print $NF}' | grep -x -E 'openat|fstatat|fstatfs|unlinkat|fchmodat|renameat|mkdirat|readlink|statfs|linkat|symlinkat|readlinkat|faccessat|fchownat|futimesat|mkfifoat|mknodat|utimensat|fhopen|fhstat|fhstatfs|getfsstat' | sort -u | tr '\n' ' ')
  if [ -n "$ROH" ]; then echo "BAU FEHLGESCHLAGEN ($fassung): Programmteile rufen rohe SDK-Systemaufrufe ohne Fehlerauswertung: $ROH"; exit 1; fi
  echo "-- rohe SDK-Systemaufrufe ohne Fehlerauswertung aus unserem Code: keine ($fassung)"
  cp $O/eboot.elf "$K/app/ausgabe/$fassung/eboot.elf"
  echo "== $fassung"
  ls -la "$K/app/ausgabe/$fassung/eboot.elf" | awk '{print $5" Byte"}'
  sha256sum "$K/app/ausgabe/$fassung/eboot.elf" | awk '{print "SHA-256 "$1}'
  echo "-- verändernde Systemaufrufe in Kern und Oberfläche (muss leer sein):"
  VERB="unlink|unlinkat|rmdir|chmod|fchmod|fchmodat|rename|renameat|mkdir|mkdirat|remove|truncate|ftruncate|link|symlink|utimes|futimes"
  T1=$($NM -u $(ls $O/*.o) | grep -w -E "$VERB" || true)
  if [ $ECHT = 1 ]; then echo "${T1:-(keine)}"; echo "(Release: Löschaufrufe gewollt - nur aus kern/zugriff_datei.o erlaubt)"
    T1b=$($NM -u $(ls $O/*.o | grep -v -E "zugriff_datei.o|zugriff_sicherung.o|plattform_ps5.o|spielstand_db.o|ps5_pfadweg.o") | grep -w -E "$VERB" || true)
    # NEU 1.0.6 (Freigabe da_Chris86 29.10.2026 21:23): plattform_ps5.o löscht bei der Selbstentfernung den EIGENEN Startordner
    # /system_ex/app/PSCL00002 (start/startordner.h) - dort erlaubt sind nur unlink und rmdir (dazu nmount)
    # NEU 02.11.2026 (da_Chris86 16:57/17:23): dazu mkdir - nur die Protokoll-Ordner /data/PS5-Cleanup-Protokolle und /mnt/ext1/PS5-Cleanup-Protokolle
    # NEU 1.1 (Freigabe da_Chris86 15.11.2026, "Update holen"): dazu rename - die geprüfte neue Programmdatei (plattform_update_ablegen)
    # NEU 1.9 (16.12.2026, Auftrag da_Chris86 "PS4-Trophäen einzeln löschen"): dazu chmod - die ersetzte Liste der PS4-Spiele (trophy.img) und
    # trpsummary.dat bekommen Besitzer und Rechte des Originals (p4_austragen_innen, p4_daneben)
    # NEU 1.9 (16.12.2026, Auftrag da_Chris86 "Sichern und Wiederherstellen ganz bauen"): zugriff_sicherung.o schreibt die Sicherung
    # (nur unter .../PS5-Cleanup-Sicherung auf USB/M.2) und holt Dateien zurück (nur Datenbereiche) - dort erlaubt: unlink (eigene
    # Zwischendatei), rmdir (eben angelegter Ordner), mkdir, rename, chmod, utimes; seit 20.12.2026 dieselben zwei auch an der offenen
    # eigenen Kopie (fchmod, futimes - schneller als über den Pfad)
    T1d=$($NM -u $O/zugriff_sicherung.o 2>/dev/null | grep -w -E "$VERB" | grep -v -w -E "unlink|rmdir|mkdir|rename|chmod|utimes|fchmod|futimes" || true)
    T1c=$($NM -u $O/plattform_ps5.o | grep -w -E "$VERB" | grep -v -w -E "unlink|rmdir|mkdir|rename|chmod" || true)
    echo "   plattform_ps5.o (eigener Startordner, Protokoll-Ordner): $($NM -u $O/plattform_ps5.o | grep -w -E "$VERB|nmount" | tr -s ' ' | tr '\n' ' ')"
    # NEU 1.0.7 (da_Chris86 01.11.2026): spielstand_db.o trägt Spielstände aus Sonys Spielstand-Liste aus (eigene SQLite MIT Dateizugriff:
    # Journal anlegen/löschen; seit 02.11.2026 ohne Sicherung) - nach außen nur spielstand_db_austragen und appinfo_zusatz_reparieren; NEU 1.0.10 (12.11.2026): dazu kachel_db_austragen (gezielt eine Homebrew-Kachel austragen)
    echo "   spielstand_db.o (Spielstand-Liste, Red-Dead-Reparatur): $($NM -u $O/spielstand_db.o | grep -w -E "$VERB|open|write|pwrite|fsync" | tr -s ' ' | tr '\n' ' ')"
    SDG=$($NM -g --defined-only $O/spielstand_db.o | awk '{print $3}' | tr '\n' ' ')
    if [ "$SDG" != "appinfo_zusatz_reparieren kachel_db_austragen kachel_db_rest_austragen sicherung_db_eintragen sicherung_db_zeilen spielstand_db_anders spielstand_db_austragen " ]; then echo "BAU FEHLGESCHLAGEN: spielstand_db.o zeigt nach außen: $SDG"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
    T1b="$T1b$T1c$T1d"
    if [ -n "$T1b" ]; then echo "$T1b"; echo "BAU FEHLGESCHLAGEN: verändernder Aufruf außerhalb der Zugriffsschicht ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  elif [ -n "$T1" ]; then echo "$T1"; echo "BAU FEHLGESCHLAGEN: verändernder Aufruf in Kern/Oberfläche ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; else
  echo "(keine)"; fi
  echo "-- dieselben Aufrufe im fertigen Programm (inkl. SDL2-Bibliothek; erlaubt nur mkdir aus SDL2, siehe Hinweis):"
  T2=$($NM -u $O/eboot.elf | grep -w -E "$VERB" || true)
  echo "${T2:-(keine)}"
  # NEU 26.10.2026 (Codex-Prüfung): Treffer brechen den Bau ab. Einzige Ausnahme: mkdir - stammt aus der SDL2-Bibliothek
  # (SDL_GetPrefPath), unser Code ruft es nicht auf (Prüfung der .o-Dateien oben ist leer).
  T3=$(echo "$T2" | grep -v -w "mkdir" | grep -v "^$" || true)
  if [ $ECHT != 1 ] && [ -n "$T3" ]; then echo "BAU FEHLGESCHLAGEN: unerwarteter verändernder Aufruf im fertigen Programm ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # NEU 1.0.6: Sonys Deinstallation, Neustart, Ruhemodus, Ausschalten nur im Release-Bau
  T4=$($NM -u $O/eboot.elf | grep -w -E "sceAppInstUtilAppUnInstall|sceAppInstUtilInstallByPackage|sceSystemServiceRequestReboot|sceSystemStateMgrTurnOff|sceSystemStateMgrEnterStandby" || true)
  echo "-- Sony-Deinstallation/Neustart/Ruhemodus/Ausschalten im Programm:"; echo "${T4:-(keine)}"
  if [ $ECHT != 1 ] && [ -n "$T4" ]; then echo "BAU FEHLGESCHLAGEN: Sony-Dienst in einer Fassung, die nichts verändern darf ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # da_Chris86 02.11.2026: kein Ausschalten mehr (am Ende nur Neu starten / Beenden) - darf in keiner Fassung mehr vorkommen
  # (lief früher über dlsym, nm zeigt es nicht - darum nach dem Namen im Programm suchen)
  T5=$(grep -a -c "sceSystemStateMgrTurnOff" $O/eboot.elf || true)
  echo "-- Ausschalten (sceSystemStateMgrTurnOff) im Programm: $T5 (muss 0 sein)"
  if [ "$T5" != 0 ]; then echo "BAU FEHLGESCHLAGEN: Ausschalten im Programm ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # NEU 1.0.7 (01.11.2026): Sonys Löschdienst für Bilder/Videos (über die NID - nm zeigt ihn nicht) und das Austragen aus der Spielstand-Liste
  # (Merkmal seit 1.0.8, Plan 4a: der Funktionsname spielstand_db_austragen im Programm, über nm - vorher ein Protokolltext) nur im Release
  NMS=$($NM $O/eboot.elf) || { echo "BAU FEHLGESCHLAGEN: nm konnte das Programm nicht lesen ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; }   # Codex-Prüfung 70
  [ -n "$NMS" ] || { echo "BAU FEHLGESCHLAGEN: nm zeigt keine Symbole ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; }
  T6=$(grep -a -c "qC3QW+AltHs" $O/eboot.elf || true); T7=$(printf '%s\n' "$NMS" | grep -c -w "spielstand_db_austragen" || true)
  echo "-- Löschdienst Mediengalerie / Spielstand-Liste austragen im Programm: $T6 / $T7"
  if [ $ECHT != 1 ] && { [ "$T6" != 0 ] || [ "$T7" != 0 ]; }; then echo "BAU FEHLGESCHLAGEN: Löschdienst/Spielstand-Liste in einer Fassung, die nichts verändern darf ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # NEU 1.9 (--gc-sections): der Hintergrund gibt Bilder/Videos an die App weiter (plattform.h, Plan S5) - Sonys Löschdienst steckt nur dort
  # (app/ps5app/bauen_app.sh prüft den Import); bis 1.8 stand der Aufruf hier nur als nie benutzter Code mit drin
  T6P=1; { [ $fassung = hg_release ] || [ $fassung = hg_testlauf ]; } && T6P=0
  if [ $ECHT = 1 ] && { { [ $T6P = 1 ] && [ "$T6" = 0 ]; } || [ "$T7" = 0 ]; }; then echo "BAU FEHLGESCHLAGEN: Löschdienst/Spielstand-Liste fehlt im Release ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # NEU 1.0.8 (Arbeitsplan 2.7): Mitschnitt und Bildschirmbilder nur in der Test-Fassung - nie in release oder den Testfassungen
  TM=$(grep -a -c "PS5CLEANUP-MITSCHNITT-TESTFASSUNG" $O/eboot.elf || true)
  echo "-- Mitschnitt der Test-Fassung im Programm: $TM (testlauf: 1, sonst 0)"
  if { [ $fassung = testlauf ] || [ $fassung = hg_testlauf ]; } && [ "$TM" = 0 ]; then echo "BAU FEHLGESCHLAGEN: Mitschnitt fehlt in der Test-Fassung"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  if [ $fassung != testlauf ] && [ $fassung != hg_testlauf ] && [ "$TM" != 0 ]; then echo "BAU FEHLGESCHLAGEN: Mitschnitt in einer anderen Fassung ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # Codex-Prüfung 74: auch der Code selbst (kern/zugriff_mitschnitt.c ist nur mit -DMITSCHNITT gefüllt), nicht nur die Marke aus app.c
  MC=$($NM $O/zugriff_mitschnitt.o 2>/dev/null | grep -c -w "zugriff_mitschnitt" || true)
  echo "-- Mitschnitt-Code (kern/zugriff_mitschnitt.c) im Programm: $MC (testlauf: mindestens 1, sonst 0)"
  if { [ $fassung = testlauf ] || [ $fassung = hg_testlauf ]; } && [ "$MC" = 0 ]; then echo "BAU FEHLGESCHLAGEN: Mitschnitt-Code fehlt in der Test-Fassung"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  if [ $fassung != testlauf ] && [ $fassung != hg_testlauf ] && [ "$MC" != 0 ]; then echo "BAU FEHLGESCHLAGEN: Mitschnitt-Code in einer anderen Fassung ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  # NEU 1.1 (Weg D): eigene geprüfte HTTPS-Verbindung nur in release und testlauf
  TC=$(grep -a -c "PS5CLEANUP-EIGENE-HTTPS-VERBINDUNG" $O/eboot.elf || true); TB=$(grep -a -c "Bundle of CA Root Certificates" $O/eboot.elf || true)
  echo "-- eigene HTTPS-Verbindung / Zertifikatsliste im Programm: $TC / $TB (release, testlauf: je 1, sonst 0)"
  if [ $ECHT = 1 ] && { [ "$TC" = 0 ] || [ "$TB" = 0 ]; }; then echo "BAU FEHLGESCHLAGEN: eigene HTTPS-Verbindung fehlt ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  if [ $ECHT != 1 ] && { [ "$TC" != 0 ] || [ "$TB" != 0 ]; }; then echo "BAU FEHLGESCHLAGEN: eigene HTTPS-Verbindung in einer Testfassung ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  [ $fassung = testlauf ] && [ -n "$VERSION_TEST" ] && echo "-- ACHTUNG Update-Test-ELF: testlauf gibt sich als Version $VERSION_TEST aus"
  [ $fassung = testlauf ] && [ -n "$BILDER" ] && echo "-- Bilder-Fassung: testlauf zeigt die Version wie die Veröffentlichung (1.1)"
  # Codex-Prüfung 75: der Schutz des Test-Ordners (PS5-Cleanup-Test) steckt in JEDER Fassung - auch die normale Version lässt ihn in Ruhe
  TO=$(grep -a -c "/user/data/PS5-Cleanup-Test" $O/eboot.elf || true)
  echo "-- Schutz des Test-Ordners im Programm: $TO (jede Fassung: mindestens 1)"
  if [ "$TO" = 0 ]; then echo "BAU FEHLGESCHLAGEN: Schutz des Test-Ordners fehlt ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; fi
  echo "-- Löschbefehle der Zugriffsschicht einkompiliert? (1 = nein, nur Fehlerantwort)"
  grep -a -c "nicht eingebaut" $O/zugriff_datei.o || true
  # NEU 1.9 (Prüfung 675 P1): Versionsmarke in JEDER Fassung, Bau-Marke im Hintergrund - die App erkennt daran die passende ELF
  # (--gc-sections hatte sie still entfernt, kein Bauschritt merkte es)
  VMC=$(grep -a -c "PS5CLEANUP-VERSION [0-9]" $O/eboot.elf || true); BMC=$(grep -a -c "PS5CLEANUP-BAU " $O/eboot.elf || true)
  echo "-- Versionsmarke / Bau-Marke im Programm: $VMC / $BMC"
  [ "$VMC" != 0 ] || { echo "BAU FEHLGESCHLAGEN: Versionsmarke fehlt ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; }
  case $fassung in hintergrund|hg_release|hg_testlauf) [ "$BMC" != 0 ] || { echo "BAU FEHLGESCHLAGEN: Bau-Marke fehlt ($fassung)"; rm -f "$K/app/ausgabe/$fassung/eboot.elf"; exit 1; };; esac
  echo "-- Kennung für den Selbstschutz enthalten:"
  grep -c "PS5CLEANUP-ELF-KENNUNG:7c1e5b2a-selbstschutz" $O/eboot.elf
  echo "-- Testversion nur lesen (Text im Programm):"
  grep -c "In dieser Testversion gesperrt" $O/eboot.elf || true
  echo "-- Sicherheitsregeln im fertigen Programm (je 1 = enthalten):"
  # 1.9 (Prüfung 675, offen am PC): S3 suchte "Sicherheitsprüfung nicht möglich" - den Abbruch der Kopiensuche gibt es seit 1.4 (#312) nicht
  # mehr; nicht Lesbares entscheidet seither die Löschschicht (kern_loeschen.c: "enthält Geschütztes oder nicht Lesbares" - nichts gelöscht).
  # Die Anzeige bleibt nur Auskunft (bricht nicht ab): manche Fassungen enthalten bewusst nicht alle Regeln (z. B. die App löscht nie selbst).
  for m in "U12 Launcher-Zwischenordner|/user/av_contents/content_tmp/" "U16 laufende Aufnahme|sharevideo_[0-9A-Fa-f]+_(hdr|sdr)" "S3 Lesefehler: nichts gelöscht (seit 1.4 in der Löschschicht)|enthält Geschütztes oder nicht Lesbares" \
           "S5 Systembereiche|preinst2|update|dev|proc|app0" "U17 USB-Erweiterung|Spiele darauf gelten als installiert" "Selbstschutz-Kennung|PS5CLEANUP-ELF-KENNUNG:7c1e5b2a" \
           "Jailbreak-Einstieg nur einzeln|Jailbreak-Einstieg – nur einzeln" "Zuordnung eindeutig|mehrere Kacheln" \
           "Spiel-Abbild als Spiel (1.0.6)|[ohne Kachel]" "USB nur einzeln (1.0.6)|USB-Laufwerk: nur einzeln" "Selbstentfernung (1.0.6)|PS5 Cleanup jetzt auch entfernen" \
           "Bilder/Videos nur über Sony (1.0.7)|nur über Sonys Löschdienst" "Spielstände nur samt Listeneintrag (1.0.7)|nur zusammen mit ihrem Eintrag"; do
    n="${m%%|*}"; t="${m#*|}"; c=$(grep -a -c -F "$t" $O/eboot.elf || true); echo "   $n: $([ "$c" -ge 1 ] && echo 1 || echo FEHLT)"
  done
}
PIDS=""; mkdir -p $HOME/ps5c-bau
TEILBAU=0; [ -n "$FASSUNGEN" ] && TEILBAU=1   # NEU 1.3: nur ein Teil gebaut -> keine Marke _bau_ok
# NEU 1.9 (schlanker bauen): anzeige und anzeige_release (TV-App als ELF) gibt es nicht mehr - die App baut app/ps5app/bauen_app.sh
# (-DANZEIGE -DPS5_APP). 14.12.2026: auch ihre Zweige hier entfernt (Altlasten).
FASSUNGEN=${FASSUNGEN:-schritt9 simulation pruefen release testlauf diagnose hintergrund hg_release}   # NEU 1.3: FASSUNGEN="hintergrund" baut nur diese
for fassung in $FASSUNGEN; do ( bau $fassung ) > $HOME/ps5c-bau/app_$fassung.bauprotokoll 2>&1 & PIDS="$PIDS $!"; done
RCS=""; for p in $PIDS; do if wait $p; then RCS="$RCS 0"; else RCS="$RCS 1"; fi; done
for fassung in schritt9 simulation pruefen release testlauf diagnose; do cat $HOME/ps5c-bau/app_$fassung.bauprotokoll; done
case "$RCS" in *1*) echo "BAU FEHLGESCHLAGEN (mindestens eine Fassung, siehe oben):$RCS"; exit 1;; esac
echo "== Probebau Zugriffsschicht MIT Löschbefehlen für die PS5 (nur übersetzen, in KEINE ELF eingebaut)"
$CC -c -O2 -Wall -Wno-missing-field-initializers -DKERN_LOESCHEN -include $KK/bau/ps5_systemaufrufe.h -I$KK/bau/pcre2-ps5/include -I$KK/bau/cjson $KK/kern/zugriff_datei.c -o $HOME/ps5c-bau/probe_zugriff_loeschen.o && echo "   übersetzt" || echo "   FEHLER"
$NM -u $HOME/ps5c-bau/probe_zugriff_loeschen.o | grep -w -E "openat|unlinkat|fstatat|fchmodat|fstatfs" | tr -s ' ' | tr '\n' ' '; echo
date "+%Y-%m-%d %H:%M:%S FERTIG"
date "+%Y-%m-%d %H:%M:%S" > "$K/app/ausgabe/_bau_ok"   # NEU 02.11.2026: alle Fassungen sauber gebaut
