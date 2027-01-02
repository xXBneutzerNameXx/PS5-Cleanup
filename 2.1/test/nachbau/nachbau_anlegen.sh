#!/bin/bash
# legt den Nachbau der .44 (14.42, Stand 24.12.2026) neu an - läuft in WSL. Quelle nur lesend, Ziel nur im Linux-Teil des PCs.
P="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5"; Q="$P/2.1/test/nachbau"; S="$P/Testdateien/24_systemdaten_14.42_2412"; Z=$HOME/ps5c-nachbau/44/vorlage
mkdir -p $HOME/ps5c-nachbau/44; [ -d "$Z" ] && { chmod -R u+w "$Z"; rm -rf "${Z:?}"; }
date "+%T Start"
python3 -I "$Q/nachbau_baum.py" bauen "$P/Testdateien/echt/ps5pro_1442_original_2026-12-24.txt" "$S" "$Z" && python3 -I "$Q/nachbau_baum.py" pruefen "$S" "$Z"; R=$?
date "+%T Ende"; echo "belegt $(du -sh "$Z" | cut -f1), gemeldete Größe $(du -sh --apparent-size "$Z" | cut -f1), $(find "$Z" -type f | wc -l) Dateien"; exit $R
