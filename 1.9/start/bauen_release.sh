#!/bin/bash
# PS5 Cleanup - Release-ELF mit eigener Kachel bauen (WSL, ps5-payload-sdk). Nur bauen, nichts auf die PS5.
# Eingebettet: Oberfläche app/ausgabe/release/eboot.elf (löscht nach Bestätigung) + Logo probelauf/sce_sys/icon0.png.
# Ergebnis: start/ausgabe/ps5cleanup.elf
# NEU 1.0.6: "bash bauen_release.sh simulation" bettet die Simulations-Oberfläche ein (kann nichts löschen)
#            -> start/ausgabe/ps5cleanup_simulation.elf (für den Kacheltest)
set -e
V=${1:-release}
# NEU 1.0.8 (Arbeitsplan 2.7): "testlauf" bettet die Test-Fassung mit Mitschnitt ein -> ps5cleanup_testlauf.elf (nur für da_Chris86s Abschlusstest)
# NEU 1.1.1: "diagnose" = Diagnose-Fassung für FW 13.x (Oberfläche app/ausgabe/diagnose: kann nichts löschen, Weg-Diagnose ins Protokoll)
# NEU 1.4 (da_Chris86 22.11.2026): "probe" = Simulations-Oberfläche (kann nichts löschen), Start unter der Kennung der Kachel PSCL00001 und
#            Kachel-Probe (start/probe.c: schreibt nur kachel_probe.txt in den Testordner auf dem Stick) -> ps5cleanup_probe.elf
VNR=$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9/app/app.c" | head -1); [ -n "$VNR" ] || { echo "BAU FEHLGESCHLAGEN: Versionsnummer"; exit 1; }   # NEU 1.7 (Punkt 1): ELF-Name aus app/app.c
UIV=; HGV=; APPV=   # NEU 1.4: APPV = Fassung der App mit eigener Kachel (app/ps5app/bauen_app.sh). NEU 1.3 (Hintergrundbetrieb, Plan S6): hg_test / hg_release betten TV-App (UIV) und Hintergrund (HGV) ein
case "$V" in hg_test) NAME=ps5cleanup_v${VNR}_test.elf; SIMDEF=-DSIMULATION; UIV=schritt9; HGV=hintergrund; APPV=test ;; hg_release) NAME=ps5cleanup_v${VNR}.elf; SIMDEF= ; UIV=release; HGV=hg_release; APPV=echt ;; release) NAME=ps5cleanup.elf; SIMDEF= ;; simulation) NAME=ps5cleanup_simulation.elf; SIMDEF=-DSIMULATION ;; testlauf) NAME=ps5cleanup_testlauf.elf; SIMDEF= ;; diagnose) NAME=ps5cleanup_diagnose.elf; SIMDEF=-DSIMULATION ;; probe) NAME=ps5cleanup_probe.elf; SIMDEF='-DSIMULATION -DKACHEL_PROBE -DSO_ID="PSCL00001"'; UIV=simulation ;; *) echo "unbekannte Fassung $V"; exit 1 ;; esac
UIV=${UIV:-$V}
REL=0; { [ "$V" = release ] || [ "$V" = hg_release ]; } && REL=1
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
K="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
CC=$PS5_PAYLOAD_SDK/bin/prospero-clang; NM=$PS5_PAYLOAD_SDK/bin/llvm-nm
O=$HOME/ps5c-bau/kachel_$V; rm -rf $O; mkdir -p $O "$K/start/ausgabe"
exec > >(tee "$K/start/ausgabe/_bauen_$V.log") 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
# NEU 1.0.6 Fix (da_Chris86 30.10.2026: "wie wir solche Fehler in Zukunft vermeiden"):
# P1 Werkzeuge aktuell? Installierte SDK-Fassung (Datei .ps5cleanup_sdk_version, beim Einrichten geschrieben) gegen die neueste auf GitHub.
#    Nur die Release-Fassung bricht ab; ohne Netz nur ein deutlicher Hinweis.
SDK_IST=$(cat $PS5_PAYLOAD_SDK/.ps5cleanup_sdk_version 2>/dev/null || echo unbekannt)
SDK_NEU=$(curl -s --max-time 10 https://api.github.com/repos/ps5-payload-dev/sdk/releases/latest | sed -n 's/.*"tag_name": *"\([^"]*\)".*/\1/p' | head -1)
echo "SDK installiert: $SDK_IST   neueste auf GitHub: ${SDK_NEU:-nicht erreichbar}"
if [ -z "$SDK_NEU" ]; then echo "WARNUNG: neueste SDK-Fassung nicht prüfbar (kein Netz) - vor der Veröffentlichung nachholen!"
elif [ "$SDK_IST" != "$SDK_NEU" ]; then
  echo "SDK VERALTET: installiert $SDK_IST, neu $SDK_NEU - erst aktualisieren (neue Firmwares werden sonst nicht unterstützt)"
  if [ $REL = 1 ]; then echo "BAU FEHLGESCHLAGEN: SDK veraltet"; exit 1; fi
fi
# NEU 1.3 (Kleinkram): ist die Oberfläche älter als der Quelltext, fehlt sie oder lief ihr letzter Bau nicht sauber durch, wird sie hier
# zuerst neu gebaut (app/bauen.sh baut alle Fassungen) - die Prüfungen unten bleiben unverändert und laufen danach auf dem neuen Bau
VOR=$(find "$KK/app" "$KK/kern" "$KK/db" "$KK/bau" \( -name '*.[ch]' -o -name '*.html' -o -path '*/bilder_11/*' \) -newer "$KK/app/ausgabe/$UIV/eboot.elf" 2>/dev/null | head -1)
if [ -n "$HGV" ] && [ -z "$VOR" ]; then VOR=$(find "$KK/app" "$KK/kern" "$KK/db" "$KK/bau" \( -name '*.[ch]' -o -name '*.html' -o -path '*/bilder_11/*' \) -newer "$KK/app/ausgabe/$HGV/eboot.elf" 2>/dev/null | head -1); [ -f "$KK/app/ausgabe/$HGV/eboot.elf" ] || VOR="(Hintergrund fehlt)"; fi
if [ ! -f "$KK/app/ausgabe/_bau_ok" ] || [ ! -f "$KK/app/ausgabe/$UIV/eboot.elf" ] || [ -n "$VOR" ]; then
  echo "Oberfläche ($V) nicht aktuell${VOR:+ (z. B. $VOR)} - baue sie zuerst neu (app/bauen.sh) ..."
  if ! bash "$K/app/bauen.sh" > "$K/start/ausgabe/_bauen_oberflaeche_$V.log" 2>&1; then
    tail -20 "$K/start/ausgabe/_bauen_oberflaeche_$V.log"; echo "BAU FEHLGESCHLAGEN: Oberfläche ließ sich nicht bauen (Protokoll start/ausgabe/_bauen_oberflaeche_$V.log)"; exit 1
  fi
  echo "Oberfläche neu gebaut."
fi
# P2 keine Testreste in der Release-Oberfläche (z. B. die zweite, unsichtbare Suche aus der Testzeit, bis 1.0.6)
if [ $REL = 1 ] && strings "$KK/app/ausgabe/$UIV/eboot.elf" | grep -q -E "OHNE_SELBSTSCHUTZ_WIE_105|PRUEFLAUF FERTIG"; then
  echo "BAU FEHLGESCHLAGEN: Testcode (Prüflauf) in der Release-Oberfläche"; exit 1
fi
# NEU 1.0.8 (Arbeitsplan 2.7): Mitschnitt und Bildschirmbilder nie in der Release-Oberfläche - nur in testlauf
if [ $REL = 1 ] && grep -a -q "PS5CLEANUP-MITSCHNITT-TESTFASSUNG" "$KK/app/ausgabe/$UIV/eboot.elf"; then
  echo "BAU FEHLGESCHLAGEN: Mitschnitt der Test-Fassung in der Release-Oberfläche"; exit 1
fi
if [ "$V" = testlauf ] && ! grep -a -q "PS5CLEANUP-MITSCHNITT-TESTFASSUNG" "$KK/app/ausgabe/$UIV/eboot.elf"; then
  echo "BAU FEHLGESCHLAGEN: Test-Fassung ohne Mitschnitt"; exit 1
fi
echo "Testreste in der Release-Oberfläche: keine"
if [ "$V" = diagnose ] && ! grep -a -q "WEG-DIAGNOSE 1.1.1" "$KK/app/ausgabe/$UIV/eboot.elf"; then echo "BAU FEHLGESCHLAGEN: Diagnose-Fassung ohne Weg-Diagnose"; exit 1; fi
# NEU 02.11.2026 (aus Plan 1.0.8 4a vorgezogen): ist der letzte Bau der Oberfläche (app/bauen.sh) nicht sauber durchgelaufen, abbrechen -
# nie still eine ältere Oberfläche einpacken
if [ ! -f "$KK/app/ausgabe/_bau_ok" ]; then echo "BAU FEHLGESCHLAGEN: der letzte Bau der Oberfläche (app/bauen.sh) ist nicht sauber durchgelaufen - erst dort den Fehler beheben"; exit 1; fi
# NEU 02.11.2026 (Codex-Prüfung): nur eine Oberfläche einbetten, die neuer ist als jeder Quelltext - sonst könnte nach einem
# gescheiterten app/bauen.sh die alte Oberfläche ins Programm rutschen
ALT=$(find "$KK/app" "$KK/kern" "$KK/db" "$KK/bau" \( -name '*.[ch]' -o -name '*.html' -o -path '*/bilder_11/*' \) -newer "$KK/app/ausgabe/$UIV/eboot.elf" 2>/dev/null | head -3 | tr '\n' ' ')   # 1.0.9 (Codex-Prüfung 123): auch die eingebettete Browser-Seite
if [ ! -f "$KK/app/ausgabe/$UIV/eboot.elf" ] || [ -n "$ALT" ]; then echo "BAU FEHLGESCHLAGEN: Oberfläche ($V) fehlt oder ist älter als der Quelltext - erst app/bauen.sh ($ALT)"; exit 1; fi
echo "Oberfläche ($V) neuer als der Quelltext: ja"
cp "$KK/app/ausgabe/$UIV/eboot.elf" $O/oberflaeche.elf
cp "$KK/probelauf/sce_sys/icon0.png" $O/icon0.png
HGD=()
if [ -n "$HGV" ]; then   # NEU 1.3 (Plan S6): Hintergrund und TV-App - je aktuell, richtige Fassung, keine Testreste im Release
  HE="$KK/app/ausgabe/$HGV/eboot.elf"
  ALT=$(find "$KK/app" "$KK/kern" "$KK/db" "$KK/bau" \( -name '*.[ch]' -o -name '*.html' -o -path '*/bilder_11/*' \) -newer "$HE" 2>/dev/null | head -3 | tr '\n' ' ')
  if [ ! -f "$HE" ] || [ -n "$ALT" ]; then echo "BAU FEHLGESCHLAGEN: Hintergrund ($HGV) fehlt oder ist älter als der Quelltext ($ALT)"; exit 1; fi
  grep -a -q "PS5 Cleanup läuft im Hintergrund – im Browser" "$HE" || { echo "BAU FEHLGESCHLAGEN: $HGV ist keine Hintergrund-Fassung"; exit 1; }
  # NEU 1.4: eingebettet ist die Oberfläche wie 1.3 (Rettungsanker) - die Anzeige ist jetzt die App mit eigener Kachel (unten)
  grep -a -q "Im Hintergrund läuft eine andere Fassung von PS5 Cleanup." "$KK/app/ausgabe/$UIV/eboot.elf" && { echo "BAU FEHLGESCHLAGEN: $UIV ist eine TV-App, nicht die Oberfläche wie 1.3"; exit 1; }
  if [ $REL = 1 ] && { strings "$HE" | grep -q -E "OHNE_SELBSTSCHUTZ_WIE_105|PRUEFLAUF FERTIG" || grep -a -q "PS5CLEANUP-MITSCHNITT-TESTFASSUNG" "$HE"; }; then echo "BAU FEHLGESCHLAGEN: Testreste im Hintergrund"; exit 1; fi
  # Testfassung: der Hintergrund sperrt das Löschen ("In dieser Testversion gesperrt"), die TV-App zeigt "TEST: NUR LESEN" (sie löscht selbst nie)
  if [ "$V" = hg_test ] && ! { grep -a -q "In dieser Testversion gesperrt" "$HE" && grep -a -q "TEST: NUR LESEN" "$KK/app/ausgabe/$UIV/eboot.elf"; }; then echo "BAU FEHLGESCHLAGEN: Testfassung nicht nur lesend"; exit 1; fi
  cp "$HE" $O/hintergrund.elf; HGD=(-DHG_ELF="\"$O/hintergrund.elf\"")
  # NEU 1.5: Bau des eingebetteten Hintergrunds - eine neu geladene ELF löst einen laufenden anderen Bau ab (start/ps5cleanup.c hg_abloesen)
  HGB=$(grep -a -o "PS5CLEANUP-BAU [A-Z][a-z][a-z] [ 0-9][0-9] [0-9][0-9][0-9][0-9] [0-9][0-9]:[0-9][0-9]:[0-9][0-9]" $O/hintergrund.elf | head -1 | sed 's/^PS5CLEANUP-BAU //')
  [ -n "$HGB" ] || { echo "BAU FEHLGESCHLAGEN: keine Bau-Marke im Hintergrund"; exit 1; }
  HGD+=(-DHG_BAU="\"$HGB\"")
  # NEU 1.4: die App mit eigener Kachel (PSCL00001) - frisch gebaut, eingebettet für "Als App installieren"
  if ! FASSUNGEN=$APPV bash "$K/app/ps5app/bauen_app.sh" > "$K/start/ausgabe/_bauen_app_$V.log" 2>&1; then tail -20 "$K/start/ausgabe/_bauen_app_$V.log"; echo "BAU FEHLGESCHLAGEN: App ($APPV)"; exit 1; fi
  AD="$KK/app/ausgabe/kachel_$APPV/PSCL00001"
  for f in eboot.bin sce_module/libc.prx sce_sys/param.json sce_sys/icon0.png; do [ -s "$AD/$f" ] || { echo "BAU FEHLGESCHLAGEN: App-Datei $f fehlt"; exit 1; }; done
  [ -e "$AD/lapy.elf" ] && { echo "BAU FEHLGESCHLAGEN: Lapy-Helfer in der App"; exit 1; }
  if [ "$APPV" = echt ] && grep -a -q "TEST: NUR LESEN" "$AD/eboot.bin"; then echo "BAU FEHLGESCHLAGEN: Test-App in der echten Fassung"; exit 1; fi
  cp "$AD/eboot.bin" $O/app_eboot.bin; cp "$AD/sce_module/libc.prx" $O/app_libc.prx; cp "$AD/sce_sys/param.json" $O/app_param.json; cp "$AD/sce_sys/icon0.png" $O/app_icon0.png
  AK=$(sha256sum $O/app_eboot.bin | cut -c1-16)
  HGD+=(-DAPP_EBOOT="\"$O/app_eboot.bin\"" -DAPP_LIBC="\"$O/app_libc.prx\"" -DAPP_PARAM="\"$O/app_param.json\"" -DAPP_ICON="\"$O/app_icon0.png\"" -DAPP_KENNUNG="\"$AK\"")
  echo "eingebettete App ($APPV): eboot.bin $(sha256sum $O/app_eboot.bin | cut -d' ' -f1) ($(stat -c%s $O/app_eboot.bin) Byte), Kennung $AK"
  echo "eingebetteter Hintergrund ($HGV): $(sha256sum $O/hintergrund.elf | cut -d' ' -f1)"
fi
echo "eingebettete Oberfläche ($V): $(sha256sum $O/oberflaeche.elf | cut -d' ' -f1)"
echo "Kachel-Logo: $(sha256sum $O/icon0.png | cut -d' ' -f1) ($(stat -c%s $O/icon0.png) Byte)"
cd "$KK/start"
# NEU 1.0.6 (da_Chris86 29.10.2026 23:08): selbstweg.c - abschließende Selbstentfernung durch den Hintergrundteil
# NEU 1.0.7 (da_Chris86 31.10.2026 19:28): sw_protokoll.c - Schlusszeilen an die Protokoll-Datei auf dem USB-Stick anhängen
PROBE_C=; [ "$V" = probe ] && PROBE_C=probe.c
# NEU 1.5 (Arbeitsplan Punkt 7): Versionsnummer für die Markierung der App (die neueste Version gewinnt)
APPV_NR=$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' "$KK/app/app.c" | head -1); [ -n "$APPV_NR" ] || { echo "BAU FEHLGESCHLAGEN: Versionsnummer"; exit 1; }
for f in ps5cleanup.c kachel.c start_hbldr.c selbstweg.c sw_protokoll.c app_kachel.c fremd/websrv/elfldr.c fremd/websrv/pt.c $PROBE_C; do
  $CC -c -O2 -Wall $SIMDEF -DAPP_VERSION="\"$APPV_NR\"" -include $KK/bau/ps5_systemaufrufe.h -Ifremd/websrv -I. -DUI_ELF="\"$O/oberflaeche.elf\"" -DICON_PNG="\"$O/icon0.png\"" "${HGD[@]}" "$f" -o $O/$(basename "$f" .c).o
done
# SDK-Issue ps5-payload-dev/sdk#26: -lSceIpmi ausdrücklich VOR -lSceAppInstUtil (Fehler in Sonys rtld)
$CC $O/*.o -lkernel_sys -lSceSystemService -lSceUserService -lSceIpmi -lSceAppInstUtil -o $O/ps5cleanup.elf
cp $O/ps5cleanup.elf "$K/start/ausgabe/$NAME"
echo "== $NAME $(stat -c%s $O/ps5cleanup.elf) Byte  SHA-256 $(sha256sum $O/ps5cleanup.elf | cut -d' ' -f1)"
VERB="nmount|mount|unmount|unlink|unlinkat|rmdir|rename|renameat|truncate|ftruncate|chmod|fchmod|fchmodat|symlink|link|sceAppInstUtilAppUnInstall"
echo "-- verändernde Aufrufe im Start-Teil ohne kachel.o (muss leer sein):"
T=$($NM -u $O/ps5cleanup.o $O/pt.o | grep -w -E "$VERB|mkdir|mkdirat|open|openat|fopen|sceAppInstUtil.*" || true)
# NEU 1.0.6 (Freigabe da_Chris86 29.10.2026 21:23): start_hbldr.o legt den EIGENEN Startordner /system_ex/app/PSCL00002 an
# (startordner.h) - erlaubt sind dort nur nmount (beschreibbar/zurück), mkdir, open, write; nie Löschen/Umbenennen/Deinstallieren
T3=$($NM -u $O/start_hbldr.o | grep -w -E "mount|unmount|unlink|unlinkat|rmdir|rename|renameat|truncate|ftruncate|chmod|fchmod|fchmodat|symlink|link|mkdirat|openat|fopen|sceAppInstUtil.*" || true)
T="$T$T3"
echo "   start_hbldr.o (eigener Startordner): $($NM -u $O/start_hbldr.o | grep -w -E "nmount|mkdir|open|write" | tr -s ' ' | tr '\n' ' ')"
echo "   Startordner-Kennung: $(strings $O/start_hbldr.o | grep -c 'system_ex/app/PSCL00002') x /system_ex/app/PSCL00002, FAKE00000: $(strings $O/start_hbldr.o $O/ps5cleanup.o | grep -c FAKE00000 || true)"
# elfldr.o (websrv) braucht open nur für /dev/deci_std* (Ausgabe-Umleitung, von uns mit stdio=-1 nicht benutzt) - sonst gleich streng
T2=$($NM -u $O/elfldr.o | grep -w -E "$VERB|mkdir|mkdirat|openat|fopen|sceAppInstUtil.*" || true)
T="$T$T2"
echo "   elfldr.o open-Stellen: $(strings $O/elfldr.o | grep -c '/dev/deci_std' || true) x /dev/deci_std"
if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: verändernder Aufruf im Start-Teil"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
echo "(keine)"
echo "-- kachel.o: erlaubt sind nur mkdir/open/write (Kachel-Ordner) und Sonys Installationsdienst; nie Löschen/Umbenennen/Einhängen/Deinstallieren:"
T=$($NM -u $O/kachel.o | grep -w -E "$VERB" || true)
if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: unerlaubter Aufruf in kachel.o"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
$NM -u $O/kachel.o | grep -w -E "mkdir|open|write|sceAppInstUtil[A-Za-z]*|kernel_dynlib_resolve|kernel_dynlib_handle" | tr -s ' ' | tr '\n' ' '; echo
# NEU 1.0.6 (da_Chris86 29.10.2026 23:08): selbstweg.o entfernt NUR die eigene Kachel (Sony) und den eigenen Startordner -
# erlaubt: nmount (beschreibbar/zurück), unlink, rmdir, open (Markierung lesen), Sonys Dienst; nie Anlegen/Schreiben/Umbenennen
echo "-- selbstweg.o ($V):"
if [ "$UIV" = simulation ] || [ "$V" = hg_test ]; then
  T=$($NM -u $O/selbstweg.o | grep -w -E "$VERB|mkdir|mkdirat|open|openat|fopen|write|sceAppInstUtil.*" || true)
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: Simulation darf in selbstweg.o nichts verändern"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   Simulation: kein verändernder Aufruf"
else
  # NEU 1.4 (Christian 26.11.2026 10:34): unmount nur für die Einhängung /system_ex/app/PSCL00001 unserer App (sw_kachel_aushaengen, ohne Zwang)
  T=$($NM -u $O/selbstweg.o | grep -w -E "$VERB|mkdir|mkdirat|openat|fopen|write" | grep -v -w -E "nmount|unmount|unlink|rmdir|sceAppInstUtilAppUnInstall" || true)
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: unerlaubter Aufruf in selbstweg.o"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   $($NM -u $O/selbstweg.o | grep -w -E "nmount|unmount|unlink|rmdir|open|sceAppInstUtil[A-Za-z]*" | tr -s ' ' | tr '\n' ' ')"
  echo "   Pfade: $(strings $O/selbstweg.o | grep -oE "/(system_ex|user|system_data)/[A-Za-z0-9_./]*" | sort -u | tr '\n' ' ')"
fi
# NEU 1.4: app_kachel.o schreibt/entfernt nur die eigenen Dateien in /data/homebrew/PSCL00001 (mkdir, open, write, chmod, rename, unlink,
# rmdir) - nie Einhängen, nie Sonys Dienst. Testfassung: gar nichts Veränderndes.
echo "-- app_kachel.o ($V):"
if [ "$UIV" = simulation ] || [ "$V" = hg_test ]; then
  T=$($NM -u $O/app_kachel.o | grep -w -E "$VERB|mkdir|mkdirat|open|openat|fopen|write|sceAppInstUtil.*" | grep -v -w "open" || true)
  W=$($NM -u $O/app_kachel.o | grep -w -E "write|mkdir|unlink|rmdir|rename|chmod|fchmod" || true)
  if [ -n "$T$W" ]; then echo "$T$W"; echo "BAU FEHLGESCHLAGEN: Testfassung darf in app_kachel.o nichts verändern"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   Testfassung: kein verändernder Aufruf (nur lesen)"
else
  T=$($NM -u $O/app_kachel.o | grep -w -E "$VERB|mkdirat|openat|fopen|sceAppInstUtil.*" | grep -v -w -E "unlink|rmdir|rename|chmod|fchmod" || true)
  P=$(strings $O/app_kachel.o | grep -oE "/(data|user|system_ex|system_data|mnt)/[A-Za-z0-9_./-]*" | sort -u | tr '\n' ' ')
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: unerlaubter Aufruf in app_kachel.o"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  # Pfad-Prüfung am Code ohne die eingebettete App (deren Texte stünden sonst mit drin)
  $CC -c -O2 -Wall $SIMDEF -include $KK/bau/ps5_systemaufrufe.h -I. app_kachel.c -o $O/app_kachel_pruef.o
  # NEU 1.4 (23.11.2026): erlaubt sind nur zum LESEN die Kachel der App (mount.lnk, sce_sys/param.json - app_kachel_eingetragen) und
  # nichts sonst; geschrieben/gelöscht wird weiter nur unter /data/homebrew
  if strings $O/app_kachel_pruef.o | grep -oE "/(user|system_ex|system_data|mnt)/[A-Za-z0-9_./-]*" | grep -v -x -E "/user/app/(PSCL00001)?|/user/app/PSCL00001/(mount\.lnk|sce_sys/param\.json|\.ps5cleanup_kachel)|/mount\.lnk|/sce_sys/param\.json" | grep -q .; then strings $O/app_kachel_pruef.o | grep -oE "/(user|system_ex|system_data|mnt)/[A-Za-z0-9_./-]*" | sort -u | tr '\n' ' '; echo; echo "BAU FEHLGESCHLAGEN: app_kachel.o kennt Pfade außerhalb von /data/homebrew"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  P=$(strings $O/app_kachel_pruef.o | grep -oE "/(data|user|system_ex|system_data|mnt)/[A-Za-z0-9_./-]*" | sort -u | tr '\n' ' ')
  echo "   $($NM -u $O/app_kachel.o | grep -w -E "mkdir|open|write|chmod|rename|unlink|fchmod|rmdir" | tr -s ' ' | tr '\n' ' ')  Pfade: $P"
fi
# NEU 1.0.7: sw_protokoll.o hängt nur an die Protokoll-Datei auf dem USB-Stick an (open ohne Anlegen + write). Simulation: gar nichts.
echo "-- sw_protokoll.o ($V):"
if [ "$UIV" = simulation ] || [ "$V" = hg_test ]; then
  T=$($NM -u $O/sw_protokoll.o | grep -w -E "$VERB|mkdir|mkdirat|open|openat|fopen|write|sceAppInstUtil.*" || true)
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: Simulation darf in sw_protokoll.o nichts schreiben"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   Simulation: kein schreibender Aufruf"
else
  T=$($NM -u $O/sw_protokoll.o | grep -w -E "$VERB|mkdir|mkdirat|openat|fopen|sceAppInstUtil.*" || true)
  P=$(strings $O/sw_protokoll.o | grep -oE "/[a-z]+/[A-Za-z0-9_./]*" | sort -u | tr '\n' ' ')
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: unerlaubter Aufruf in sw_protokoll.o"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   $($NM -u $O/sw_protokoll.o | grep -w -E "open|write|close" | tr -s ' ' | tr '\n' ' ')  Pfade: $P"
fi
if [ "$V" = probe ]; then   # NEU 1.4: die Probe schreibt nur kachel_probe.txt in den Testordner auf dem Stick
  echo "-- probe.o: $($NM -u $O/probe.o | grep -w -E "open|write|close|kevent|kqueue|sceKernelGetAppInfo" | tr -s ' ' | tr '\n' ' ')"
  T=$($NM -u $O/probe.o | grep -w -E "$VERB|mkdir|mkdirat|openat|fopen|sceAppInstUtil.*|ptrace" || true)
  P=$(strings $O/probe.o | grep -oE "/mnt/[A-Za-z0-9_%./-]*" | sort -u | tr '\n' ' ')
  if [ -n "$T" ]; then echo "$T"; echo "BAU FEHLGESCHLAGEN: unerlaubter Aufruf in probe.o"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
  echo "   Pfade: $P"
  echo "   Startkennung im Startordner-Teil: $(strings $O/start_hbldr.o | grep -c 'system_ex/app/PSCL00001') x /system_ex/app/PSCL00001"
fi
echo "-- Titel-Kennungen im Start-Teil (erwartet: PSCL00001, PSCL00002, NPXS40106):"
strings $O/ps5cleanup.o $O/kachel.o $O/start_hbldr.o $O/selbstweg.o | grep -oE "[A-Z]{4}[0-9]{5}" | sort -u | tr '\n' ' '; echo
echo "-- Kachel-Adresse: $(strings $O/kachel.o | grep -c '127.0.0.1:9099') ; Port im Programm 9099"
# da_Chris86 02.11.2026: kein Ausschalten mehr - weder im Hintergrundteil noch in der eingebetteten Oberfläche
AUS=$(grep -a -c "sceSystemStateMgrTurnOff" $O/ps5cleanup.elf || true)
echo "-- Ausschalten im Programm: $AUS (muss 0 sein)"
if [ "$AUS" != 0 ]; then echo "BAU FEHLGESCHLAGEN: Ausschalten im Programm"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
echo "-- eingebettete Oberfläche ($V):"
# 06.11.2026 (Arbeitsplan 5.2a): Texte der neuen Oberfläche 1.0.8 - die von 1.0.7 gibt es nicht mehr (zeigten deshalb 0)
printf "   Hinweis der Test-/Simulationsfassung 'diese Fassung speichert es nicht als Datei' (release: 0): %s\n" "$(grep -a -c -F 'diese Fassung speichert es nicht als Datei' $O/ps5cleanup.elf || true)"
printf "   Text der Auswahl 'Gelöscht wird erst nach dem Bestätigen.' (muss da sein): %s\n" "$(grep -a -c -F 'Gelöscht wird erst nach dem Bestätigen.' $O/ps5cleanup.elf || true)"
VN=$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' "$KK/app/app.c" | head -1)   # 18.11.2026: Versionsnummer aus app/app.c statt fest „1.0.9“
printf "   Version '%s' (aus app/app.c) im Programm (muss da sein): %s\n" "$VN" "$( [ -n "$VN" ] && grep -a -c -F "$VN" $O/ps5cleanup.elf || echo 0)"
# NEU 1.9 (Prüfung 675 P1): die Versionsmarke dieser Version muss im fertigen Programm stehen (eingebetteter Hintergrund und App) - sonst
# lehnt die App die ELF ab ("ELF in der App ist älter"); bis 1.9 prüfte nur die Zeile darüber, ob die Nummer irgendwo steht
VMR=$(grep -a -c -F "PS5CLEANUP-VERSION $VN" $O/ps5cleanup.elf || true); echo "   Versionsmarke 'PS5CLEANUP-VERSION $VN' (mind. 1): $VMR"
if [ -n "$VN" ] && [ "$VMR" = 0 ] && [ -z "$VERSION_TEST" ]; then echo "BAU FEHLGESCHLAGEN: Versionsmarke fehlt"; rm -f "$K/start/ausgabe/$NAME"; exit 1; fi
# NEU 1.0.7 (03.11.2026): Adresse der freiwilligen QR-Rückmeldung (app.c RUECKMELDUNG_ADRESSE) - Platzhalter nur zum Testen, nie veröffentlichen
RM=$(grep -a -o -i -E 'https://[a-z0-9.-]+\.workers\.dev/r' $O/ps5cleanup.elf | sort -u | tr '\n' ' ')
echo "-- Rückmelde-Adresse im Programm: ${RM:-(keine)}"
# NEU 1.0.9 (Update-Hinweis): die einzige Adresse, die die Oberfläche selbst abfragt (nur lesen, beim Start)
UA=$(grep -a -o -E 'https://api\.github\.com/repos/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/releases/latest' $O/ps5cleanup.elf | sort -u | tr '\n' ' ')
echo "-- Update-Hinweis fragt (nur lesen): ${UA:-(keine)}"
case "$RM" in *EINTRAGEN*) echo "   ACHTUNG: noch der Platzhalter - so NICHT veröffentlichen (Adresse nach dem Einrichten bei Cloudflare in app.c eintragen)";; esac
date "+%Y-%m-%d %H:%M:%S FERTIG"
