#!/bin/bash
# PS5 Cleanup 1.6 - PC-Test: App-Update durch die neuere ELF (start/app_kachel.c). NEU 07.12.2026. Läuft in WSL.
# Ausgangslage ist die VERÖFFENTLICHTE 1.5-App (Versionen/1.5/Release/PS5Cleanup_App_1.5.zip), eingebettet die frisch gebaute
# 1.6-App (app/ausgabe/kachel_echt, wie start/bauen_release.sh hg_release). Nur auf der PS5 prüfbar bleiben: Sonys Kachel,
# Rechte im echten App-Ordner, laufende App und laufender Hintergrund.
K="${K:-/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/2.0}"
ln -sfn "$K" $HOME/ps5c-k; KK=$HOME/ps5c-k
T=$HOME/ps5c-test/app_update; B=$HOME/ps5c-bau/app_update; mkdir -p $B "$K/test/kern/ergebnis"
exec > "$K/test/kern/ergebnis/app_update.log" 2>&1
date "+%Y-%m-%d %H:%M:%S Start"
QU="${APPUPD_QUELLE:-$K}"   # im Gesamttest (Arbeitskopie): der Projektordner - dort liegen die veröffentlichte 1.5 und der Bau der App
ZIP="$QU/../Versionen/1.5/Release/PS5Cleanup_App_1.5.zip"; AGS=""; [ "${APP_GPU:-1}" = 1 ] && AGS="_gpu"; AD="$QU/app/ausgabe/kachel_echt$AGS/PSCL00001"   # NEU 2.0: Grafikchip-App wie start/bauen_release.sh
[ -s "$ZIP" ] || { echo "FAIL 1.5-App-ZIP fehlt: $ZIP"; exit 1; }
for f in eboot.bin sce_module/libc.prx sce_sys/param.json sce_sys/icon0.png; do [ -s "$AD/$f" ] || { echo "FAIL 1.6-App fehlt ($f) - erst bauen (start/bauen_release.sh hg_release)"; exit 1; }; done
AK=$(sha256sum "$AD/eboot.bin" | cut -c1-16)
VN=$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' "$KK/app/app.c" | head -1)
RC=0
# NEU 2.0 (29.12.2026): eingebettet wird gepackt, wie start/bauen_release.sh
for f in eboot.bin sce_module/libc.prx; do python3 -I $KK/start/packen.py "$AD/$f" "$B/$(basename $f).gp" || { echo "FAIL packen $f"; RC=1; }; done
# NEU 1.6 (Prüfung 630): die mitgebaute App trägt die Markierung, die die ELF schreibt, und ihre contentVersion passt zur Version
M=$(cat "$AD/.ps5cleanup_app" 2>/dev/null); CV=$(echo "$VN" | awk -F. '{printf "%02d.%03d.%03d", $1, $2, $3}')
if [ "$M" = "PS5CLEANUP-APP $AK v$VN" ]; then echo "OK   Markierung der mitgebauten App: $M"; else echo "FAIL Markierung der mitgebauten App: '$M' statt 'PS5CLEANUP-APP $AK v$VN'"; RC=1; fi
if grep -q "\"contentVersion\": \"$CV\"" "$AD/sce_sys/param.json"; then echo "OK   contentVersion der App $CV"; else echo "FAIL contentVersion der App nicht $CV"; RC=1; fi
for fall in von15 von15_elf von14 neuer gleich_anders fremd halb keine beschaedigt libc_kaputt eng; do
  GE="$B/eboot.bin.gp"; GL="$B/libc.prx.gp"
  if [ $fall = libc_kaputt ]; then GL="$B/libc_kaputt.gp"; cp "$B/libc.prx.gp" "$GL"; printf 'XXXXXXXX' | dd of="$GL" bs=1 seek=20000 conv=notrunc 2>/dev/null; fi
  if [ $fall = beschaedigt ]; then GE="$B/kaputt.gp"; cp "$B/eboot.bin.gp" "$GE"; printf 'XXXXXXXX' | dd of="$GE" bs=1 seek=3000000 conv=notrunc 2>/dev/null; fi
  W=$T/$fall; rm -rf $W; mkdir -p $W/data/homebrew
  [ $fall = keine ] || (cd $W/data/homebrew && unzip -q "$ZIP" 'PSCL00001/*')
  gcc -O2 -Wall -Wno-unused-function -I$KK/test/start/shim -include $KK/test/start/shim/pc_ps5.h -DSO_WURZEL="\"$W\"" \
      -DAPP_EBOOT="\"$GE\"" -DAPP_LIBC="\"$GL\"" -DEBOOT_ROH="\"$AD/eboot.bin\"" -DLIBC_ROH="\"$AD/sce_module/libc.prx\"" -DAPP_PARAM="\"$AD/sce_sys/param.json\"" -DAPP_ICON="\"$AD/sce_sys/icon0.png\"" \
      -DAPP_KENNUNG="\"$AK\"" -DAPP_VERSION="\"$VN\"" $KK/start/app_kachel.c $KK/start/gepackt.c $KK/test/start/test_app_update.c -o $B/test_$fall || { echo "FAIL BAU FEHLGESCHLAGEN ($fall)"; RC=1; continue; }
  echo "== $fall"
  $B/test_$fall $fall || RC=1
done
# NEU 2.0 (Prüfung 773): der Startordner der ELF-Oberfläche mit der gepackten App
for fall in neu beschaedigt; do
  W=$T/so_$fall; rm -rf $W; mkdir -p $W/system_ex/app; GE="$B/eboot.bin.gp"; [ $fall = beschaedigt ] && GE="$B/kaputt.gp"
  gcc -O2 -Wall -Wno-unused-function -I$KK/test/start/shim -include $KK/test/start/shim/pc_ps5.h -DSO_WURZEL="\"$W\"" -DHG_ELF="\"x\"" \
      -DAPP_EBOOT="\"$GE\"" -DAPP_LIBC="\"$B/libc.prx.gp\"" -DAPP_PARAM="\"$AD/sce_sys/param.json\"" -DAPP_ICON="\"$AD/sce_sys/icon0.png\"" \
      -DEBOOT_ROH="\"$AD/eboot.bin\"" -DLIBC_ROH="\"$AD/sce_module/libc.prx\"" \
      $KK/start/app_kachel.c $KK/start/gepackt.c $KK/test/start/test_startordner.c -o $B/test_so_$fall || { echo "FAIL BAU FEHLGESCHLAGEN (Startordner $fall)"; RC=1; continue; }
  echo "== Startordner: $fall"; $B/test_so_$fall $fall || RC=1
done
F=$(grep -c '^FAIL' "$K/test/kern/ergebnis/app_update.log")
echo "FEHLERZAHL $F"
date "+%Y-%m-%d %H:%M:%S FERTIG"
[ $RC = 0 ] && [ $F = 0 ]
