#!/bin/bash
# NEU 2.0 (23.12.2026): SDK-Stand master als ~/ps5-payload-sdk-master einrichten (läuft in WSL).
# Grund: die letzte fertige SDK-Fassung v0.50 kennt Firmware nur bis 14.22; master kennt 14.23, 14.40, 14.42 und hat drei
# Korrekturen im Startcode (16.12.). Unterschied v0.50 -> master liegt NUR im Startcode (crt/kernel.c, crt/rtld.c,
# crt/kernel_procio.c), darum: /opt/ps5-payload-sdk (v0.50) kopieren und nur crt1.o/crti.o/crtn.o aus master neu bauen.
# /opt bleibt unverändert (1.9 lässt sich weiter genau nachbauen). Danach: bash start/bauen_release.sh zeigt den master-Stand an.
set -e
Q=~/ps5-sdk-master-src; Z=~/ps5-payload-sdk-master
if [ -d "$Q/.git" ]; then git -C "$Q" fetch -q origin && git -C "$Q" checkout -q master && git -C "$Q" reset -q --hard origin/master
else git clone -q https://github.com/ps5-payload-dev/sdk.git "$Q"; fi
echo "Unterschied zur letzten Fassung:"; git -C "$Q" diff --stat "$(cat /opt/ps5-payload-sdk/.ps5cleanup_sdk_version)" HEAD
rm -rf "$Z"; cp -a /opt/ps5-payload-sdk "$Z"
make -s -C "$Q/crt" clean >/dev/null; make -s -C "$Q/crt" >/dev/null
for f in crt1.o crti.o crtn.o; do cp "$Q/crt/$f" "$Z/target/lib/$f"; done
echo "SDK-Quelle: $(git -C "$Q" log -1 --format='%h %cd %s')" > "$Z/STAND_MASTER.txt"
cat "$Z/STAND_MASTER.txt"
