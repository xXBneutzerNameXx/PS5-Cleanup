#!/bin/bash
# PS5 Cleanup 1.1 – Probelauf bauen (in WSL mit ps5-payload-sdk)
# Aufruf aus Git-Bash:  wsl.exe -e bash -lc 'cd "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.6/probelauf" && bash bauen.sh'
set -e
export PS5_PAYLOAD_SDK=$(getent passwd "$(id -un)" | cut -d: -f6)/ps5-payload-sdk-master   # 2.0: SDK-Stand master (14.00-14.42; echtes Home, Tests setzen HOME um), doku/ARBEITSPLAN_2.0.md
SDL="../bau/sdl2"
CC=$PS5_PAYLOAD_SDK/bin/prospero-clang
mkdir -p ausgabe
$CC -Wall -O2 -I"$SDL/include" probelauf.c -L"$SDL/lib" -lSDL2 \
  -lSceVideoOut -lSceAudioOut -lScePad -lSceUserService -lSceSystemService \
  -lSceImeDialog -lSceKeyboard -lkernel_sys \
  -o ausgabe/eboot.elf
ls -la ausgabe/eboot.elf
sha256sum ausgabe/eboot.elf
