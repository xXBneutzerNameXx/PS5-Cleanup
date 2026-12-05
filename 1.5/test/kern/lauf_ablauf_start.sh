#!/bin/bash
# Startet lauf_ablauf.sh (Vergleich F) in WSL im Hintergrund (Aufruf aus Git-Bash)
nohup wsl.exe -e bash -lc 'bash "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.5/test/kern/lauf_ablauf.sh"' > /dev/null 2>&1 &
echo gestartet
