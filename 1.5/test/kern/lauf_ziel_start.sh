#!/bin/bash
nohup wsl.exe -e bash -lc 'ZIEL="$1" bash "/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.5/test/kern/lauf_ziel.sh"' _ "$1" > /dev/null 2>&1 &
echo gestartet
