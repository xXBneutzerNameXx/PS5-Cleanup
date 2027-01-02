#!/bin/bash
# PS5 Cleanup 1.4 - die App mit eigener Kachel (native App, Kennung PSCL00001) bauen
# Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
#
# NEU 1.4 (da_Chris86 22.11.2026): Die App ist nur die Anzeige (Fassung ANZEIGE, kein eigener Kern-Lauf) - nachgeschaut und gelöscht
# wird im Hintergrund (ps5cleanup.elf). Gezeichnet wird über den eigenen Unterbau app/ps5app (VideoOut, ScePad - das echte SDL2
# stürzt als Kachel ab). Werkzeuge (Clang-Ziel, Linker-Skript, FSELF-Schreiber, libc.prx) aus ps5-native-app-boilerplate
# (BlackBearReloaded, GPL-3.0-or-later) in ~/ps5-native-app-boilerplate - ohne deren Lapy-Helfer.
#   bash app/ps5app/bauen_app.sh            -> beide Fassungen
#   FASSUNGEN="test" bash app/ps5app/bauen_app.sh
# Ergebnis: app/ausgabe/kachel_<fassung>/PSCL00001/ (eboot.bin, sce_sys/, sce_module/libc.prx)
set -u
K="$(cd "$(dirname "$0")/../.." && pwd)"
BP=${BP:-$HOME/ps5-native-app-boilerplate}
SDK=$BP/.deps/native/ps5-payload-sdk; NATIVE=$BP/tooling/native; TOOL=$BP/build/host/ps5-native-tool
export PS5_PAYLOAD_SDK=$SDK PS5_CLANG=${PS5_CLANG:-clang-21} USE_CCACHE=0
CC="sh $BP/tooling/prospero-clang18"
# NEU 2.0 (Grafikchip): GPU=1 baut dieselben Fassungen mit -DGPU und ps5-opengl (EGL + OpenGL 4.6). SDK 1.0.2 aus fremd/grafik/sdk,
# ausgepackt nach ~/ps5-opengl-sdk (GL_SDK). Bindegruppe wie probelauf_gpu/tools/prepare-opengl.sh.
GPU=${GPU:-0}; GS=""; [ "$GPU" = 1 ] && GS="_gpu"; GL_SDK=${GL_SDK:-$HOME/ps5-opengl-sdk/ps5-opengl-sdk-1.0.2/sdk}
if [ "$GPU" = 1 ]; then
  for f in "$GL_SDK/include/ps5_opengl_display.h" "$GL_SDK/lib/libPS5OpenGL.a" "$GL_SDK/lib/libSceAgc.so" "$GL_SDK/lib/libSceAgcDriver.so"; do
    [ -e "$f" ] || { echo "BAU FEHLGESCHLAGEN: OpenGL-SDK fehlt: $f"; exit 1; }; done
  (cd "$GL_SDK" && sha256sum --check --strict --quiet manifest.sha256) || { echo "BAU FEHLGESCHLAGEN: OpenGL-SDK verändert"; exit 1; }
fi
for f in "$SDK/bin/prospero-lld" "$TOOL" "$NATIVE/ps5-pie.ld" "$NATIVE/app-symbols.map" "$BP/runtime/libc.prx"; do
  [ -e "$f" ] || { echo "BAU FEHLGESCHLAGEN: Werkzeug fehlt: $f"; exit 1; }
done
# Pfade mit Leerzeichen vertragen die Compiler-Aufrufe nicht - über eine Verknüpfung ohne Leerzeichen
KK=$HOME/ps5c-app-k; ln -sfn "$K" "$KK"
date "+%Y-%m-%d %H:%M:%S Start"
bau() {
  fassung=$1
  O=$HOME/ps5c-bau/kachel_$fassung$GS; rm -rf "$O"; mkdir -p "$O"
  case $fassung in
    test) D="-DANZEIGE -DNUR_LESEN"; NL="-include $KK/bau/nurlesen.h";;   # wie app/bauen.sh "anzeige": Schreibsperre
    echt) D="-DANZEIGE -DKERN_LOESCHEN"; NL="";;                             # wie "anzeige_release"
    *) echo "unbekannte Fassung $fassung"; return 1;;
  esac
  D="$D -DPS5_APP"; [ "$GPU" = 1 ] && D="$D -DGPU -DGL_GLEXT_PROTOTYPES=1"
  [ "${TV_TEST:-0}" = 1 ] && D="$D -DTV_TEST"   # nur Testfassung (start/bauen_release.sh hg_testlauf): Bild vom Fernseher an den Test-PC (tvbild_test.h)
  # Kern und Datenbank-Teile immer OHNE Löschbefehle: die App sucht und löscht nie selbst (nur der Hintergrund) - nur app.c und
  # plattform_app.c kennen die Art der Fassung (echt/test), damit die App nur einen Hintergrund derselben Art bedient
  DK=$(echo "$D" | sed 's/-DKERN_LOESCHEN//')
  FL="-std=gnu11 -O2 -Wall -Wno-missing-field-initializers -Wno-unused-function -Wno-unreachable-code-generic-assoc -ffunction-sections -fdata-sections"
  INC="-I$KK/app/ps5app -I$KK/bau/pcre2-ps5/include -I$KK/bau/cjson"; [ "$GPU" = 1 ] && INC="$INC -I$GL_SDK/include"
  GQ=""; [ "$GPU" = 1 ] && GQ="gpu_zeichnen.c ps5app/gpu_ps5.c ps5app/gpu_laufzeit/app_heap.c ps5app/gpu_laufzeit/laufzeit_shims.c"
  export CC D DK O KK NL FL INC
  # die App übersetzt aus ihrem Ordner (die eingebundenen Schriften/Bilder stehen relativ zu app/)
  cd "$KK/app" || return 1
  printf '%s\n' $KK/kern/*.c $KK/db/db_pruefen.c $KK/db/db_lesen.c $KK/db/db_sqlite.c $KK/bau/cjson/cJSON.c \
      app.c qrcodegen.c upd_suche.c ps5app/ps5app_sdl.c ps5app/plattform_app.c $GQ | xargs -P "$(nproc)" -I{} bash -c \
    'F="$NL"; case "$(basename "{}")" in app.c) [ -n "$NL" ] && F="$NL -DNURLESEN_MIT_SDL -DNURLESEN_OHNE_UNISTD";; ps5app_sdl.c|plattform_app.c|gpu_*.c|app_heap.c|laufzeit_shims.c) F="";; esac
     DD="$DK"; case "$(basename "{}")" in app.c|plattform_app.c|ps5app_sdl.c|gpu_*.c|app_heap.c|laufzeit_shims.c) DD="$D";; esac
     $CC $FL $DD $F $INC -c "{}" -o $O/$(basename "{}" .c).o || { echo "FEHLER in {}"; exit 255; }' || { echo "BAU FEHLGESCHLAGEN: Übersetzen ($fassung)"; return 1; }
  # NEU 1.4 (26.11.2026, Codex-Prüfung 543 P1): Import-Beschreibung für Sonys Löschdienst der Mediengalerie (das SDK hat keine) -
  # nur zum Binden; die App lädt die echte Bibliothek selbst (plattform_app.c cd_bereit)
  mkdir -p "$O/stub" && $CC -fPIC -O2 -c "$KK/app/ps5app/stub_contentdelete.c" -o "$O/stub/stub_contentdelete.o" \
    && "$SDK/bin/prospero-lld" --shared -soname libSceContentDelete.sprx "$O/stub/stub_contentdelete.o" -o "$O/stub/libSceContentDelete.so" \
    || { echo "BAU FEHLGESCHLAGEN: Import-Beschreibung libSceContentDelete ($fassung)"; return 1; }
  for n in app_crt app_cpp_runtime; do
    $CC -std=c++20 -O2 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -c "$NATIVE/$n.cpp" -o "$O/_$n.o" || return 1
  done
  GL_LINK=""; GL_STUB=""; GL_WRAP=""
  if [ "$GPU" = 1 ]; then   # 2.0: Bindegruppe ps5-opengl + C++-Laufzeit + Compiler-Hilfen (wie prepare-opengl.sh)
    BI="$($PS5_CLANG --print-resource-dir)/lib/linux/libclang_rt.builtins-x86_64.a"
    for l in "$SDK/target/lib/libunwind.a" "$SDK/target/lib/libc++abi.a" "$SDK/target/lib/libc++.a" "$BI"; do [ -s "$l" ] || { echo "BAU FEHLGESCHLAGEN: fehlt $l"; return 1; }; done
    { printf 'SEARCH_DIR("%s")\nSEARCH_DIR("%s")\nEXTERN(ps5_agc_gate2_run)\nGROUP (\n' "$GL_SDK/lib" "$SDK/target/lib"
      printf '  "%s"\n' "$GL_SDK/lib/libPS5OpenGL.a" "$SDK/target/lib/libunwind.a" "$SDK/target/lib/libc++abi.a" "$SDK/target/lib/libc++.a" "$BI"; printf ')\n'; } > "$O/libps5opengl-group.a"
    GL_LINK="$O/libps5opengl-group.a"; GL_STUB="$GL_SDK/lib/libSceAgc.so $GL_SDK/lib/libSceAgcDriver.so"
    for w in malloc calloc realloc free posix_memalign malloc_usable_size; do GL_WRAP="$GL_WRAP --wrap=$w"; done
  fi
  # NEU 1.9 (schlanker bauen): --gc-sections - die App sucht und löscht nie selbst; nie aufgerufener Kern-Code (Messung 13.12.: 3,4 MB) bleibt draußen
  LDS="$NATIVE/ps5-pie.ld"; [ "$GPU" = 1 ] && LDS="$KK/probelauf_gpu/tooling/native/ps5-pie.ld"   # 2.0: gleiche Datei + Grenzen der Abwicklungstabellen für libunwind (ps5-opengl)
  "$SDK/bin/prospero-lld" -T "$LDS" --eh-frame-hdr --version-script "$NATIVE/app-symbols.map" --error-limit=0 \
      -e _start --gc-sections $GL_WRAP -o "$O/llvm-pie.elf" "$O/_app_crt.o" "$O/_app_cpp_runtime.o" $(ls "$O"/*.o | grep -v "/_app_") \
      "$KK/bau/pcre2-ps5/lib/libpcre2-8.a" $GL_LINK --as-needed $GL_STUB "$SDK"/target/lib/*.so "$O/stub/libSceContentDelete.so" || { echo "BAU FEHLGESCHLAGEN: Binden ($fassung)"; return 1; }
  "$TOOL" link --in "$O/llvm-pie.elf" --out "$O/eboot.elf" --stub-dir "$SDK/target/lib" --stub "$O/stub/libSceContentDelete.so" $(for x in $GL_STUB; do printf -- "--stub %s " "$x"; done) --module-sdk 0x02000009 \
      --companion-sdk 0x08050001 --file-name eboot.elf || { echo "BAU FEHLGESCHLAGEN: Umwandeln ($fassung)"; return 1; }
  # NEU 1.4 (26.11.2026): die echte Fassung muss Sonys Löschdienst importieren, sonst löscht die App keine Bilder/Videos
  # NEU 1.9 (Prüfung 675 P1): ohne Versionsmarke erkennt die App ihre ELF nicht
  grep -a -q "PS5CLEANUP-VERSION [0-9]" "$O/eboot.elf" || { echo "BAU FEHLGESCHLAGEN: App ohne Versionsmarke ($fassung)"; return 1; }
  if [ "$fassung" = echt ]; then grep -a -q "libSceContentDelete" "$O/eboot.elf" || { echo "BAU FEHLGESCHLAGEN: App ohne Import von libSceContentDelete"; return 1; }; fi
  A="$K/app/ausgabe/kachel_$fassung$GS/PSCL00001"; rm -rf "$K/app/ausgabe/kachel_$fassung$GS"; mkdir -p "$A/sce_sys" "$A/sce_module"
  "$TOOL" self --sign --in "$O/eboot.elf" --out "$A/eboot.bin" --magic 0x1D3D154F > /dev/null || { echo "BAU FEHLGESCHLAGEN: Signieren ($fassung)"; return 1; }
  PJ="$K/app/ps5app/param.json"; [ "$fassung" = "test" ] && PJ="$K/app/ps5app/param_spiel_test.json"   # NEU 1.4 (24.11.2026): Test-Fassung = Spiele-Kategorie (Remote Play kann sie zeigen), echte Fassung = Medien
  cp "$PJ" "$A/sce_sys/param.json" && cp "$K/probelauf/sce_sys/icon0.png" "$A/sce_sys/icon0.png" && cp "$K/app/ps5app/sce_sys/pic0.dds" "$K/app/ps5app/sce_sys/pic1.dds" "$A/sce_sys/" || { echo "BAU FEHLGESCHLAGEN: sce_sys ($fassung)"; return 1; }
  (cd "$BP/runtime" && sha256sum --check --strict --quiet libc.prx.sha256) || { echo "BAU FEHLGESCHLAGEN: libc.prx stimmt nicht"; return 1; }
  cp "$BP/runtime/libc.prx" "$A/sce_module/libc.prx"
  # NEU 1.4 (24.11.2026): Markierung - ohne sie erkennt die ELF die App nicht als ihre eigene (Selbstschutz, Deinstallieren).
  # NEU 1.6 (Prüfung 630, P2): genau wie die ELF sie schreibt (start/app_kachel.c APP_MARKE_TEXT: "PS5CLEANUP-APP <Kennung> v<Version>",
  # Kennung = die ersten 16 Zeichen der SHA-256 von eboot.bin, wie start/bauen_release.sh) - bis 1.5 stand hier fest "1.4": eine ältere ELF
  # hielt sich dann für neuer und überschrieb die App, und die neue ELF hielt die frisch kopierte App nie für aktuell
  VN=$(sed -n 's/^#define VERSION_HAUPT "\([0-9.]*\)".*/\1/p' "$K/app/app.c" | head -1); [ -n "$VN" ] || { echo "BAU FEHLGESCHLAGEN: Versionsnummer ($fassung)"; return 1; }
  printf 'PS5CLEANUP-APP %s v%s\n' "$(sha256sum "$A/eboot.bin" | cut -c1-16)" "$VN" > "$A/.ps5cleanup_app"
  # NEU 1.6 (Prüfung 630): contentVersion der App aus der Versionsnummer (1.6 -> 01.006.000, 1.6.1 -> 01.006.001) - stand noch auf 01.005.000
  CV=$(echo "$VN" | awk -F. '{printf "%02d.%03d.%03d", $1, $2, $3}')
  sed -i "s/\"contentVersion\": \"[0-9.]*\"/\"contentVersion\": \"$CV\"/" "$A/sce_sys/param.json"
  grep -q "\"contentVersion\": \"$CV\"" "$A/sce_sys/param.json" || { echo "BAU FEHLGESCHLAGEN: contentVersion ($fassung)"; return 1; }
  # Sicherheitsprüfungen wie app/bauen.sh (Anzeige): kein eigener Kern-Lauf, kein Lapy-Helfer, Text der Anzeige da
  grep -a -q "Im Hintergrund läuft eine andere Fassung von PS5 Cleanup." "$O/eboot.elf" || { echo "BAU FEHLGESCHLAGEN: App ohne ihren Text ($fassung)"; return 1; }
  grep -a -q "PS5 Cleanup läuft im Hintergrund – im Browser" "$O/eboot.elf" && { echo "BAU FEHLGESCHLAGEN: App enthält den Hintergrund-Start ($fassung)"; return 1; }
  [ -e "$A/lapy.elf" ] && { echo "BAU FEHLGESCHLAGEN: Lapy-Helfer in der App"; return 1; }
  echo "== kachel_$fassung$GS"; (cd "$A" && find . -type f -exec sha256sum {} \; | sort -k2)
  ls -la "$A/eboot.bin" | awk '{print "eboot.bin " $5 " Byte"}'
}
mkdir -p "$HOME/ps5c-bau"; FASSUNGEN=${FASSUNGEN:-test echt}
F=0; for f in $FASSUNGEN; do ( bau $f ) > "$HOME/ps5c-bau/kachel_$f$GS.log" 2>&1 || F=1; cat "$HOME/ps5c-bau/kachel_$f$GS.log"; done
date "+%Y-%m-%d %H:%M:%S Ende"
[ $F = 0 ] && echo "BAU OK" || { echo "BAU FEHLGESCHLAGEN"; exit 1; }
