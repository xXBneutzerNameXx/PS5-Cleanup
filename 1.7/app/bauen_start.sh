#!/bin/bash
# Startet bauen.sh in WSL im Hintergrund (Aufruf aus Git-Bash); Ergebnis: ausgabe/_bauen.log
nohup wsl.exe -e bash -lc 'bash "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.7/app/bauen.sh"' > /dev/null 2>&1 &
echo gestartet
