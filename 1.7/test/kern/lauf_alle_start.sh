#!/bin/bash
# Startet lauf_alle.sh in WSL im Hintergrund (Aufruf aus Git-Bash)
nohup wsl.exe -e bash -lc 'bash "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.7/test/kern/lauf_alle.sh"' > /dev/null 2>&1 &
echo gestartet
