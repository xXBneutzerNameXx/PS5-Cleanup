#!/bin/bash
# 1.9 (13.12.2026): fette Inter-Schriften mit Kyrillisch (Russisch). Quelle: rsms/inter v4.1 (SIL Open Font License), extras/otf.
# Zeichen = die der bisherigen Teil-Schriften + Kyrillisch (U+0400-04FF) + № - sonst nichts, damit die Dateien klein bleiben.
set -e
Q="/mnt/f/AI Neuburg v2.0/Claude Arbeit/_lauf/ar/inter"
Z="/mnt/f/AI Neuburg v2.0/Werkzeuge/PS5/1.9/app/bilder_11"
PY=~/ps5c-pw/bin/python
for n in Bold SemiBold ExtraBold; do
  alt="$Z/Inter-$n.otf"
  u=$(fc-query --format="%{charset}" "$alt" | tr ' ' '\n' | sed 's/^/U+/; s/-/-/' | paste -sd, -)
  $PY -m fontTools.subset "$Q/Inter-$n.otf" --unicodes="$u,U+0400-04FF,U+2116" --no-hinting --name-IDs='*' --output-file="$Q/neu-Inter-$n.otf"
  echo "$n: alt $(stat -c %s "$alt") neu $(stat -c %s "$Q/neu-Inter-$n.otf")"
done
