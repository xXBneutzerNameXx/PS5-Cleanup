#!/bin/bash
# PS5 Cleanup - Quellen der eingebauten Namensliste holen (vor jedem Release), dann titelliste_bauen.py aufrufen.
# Aufruf: kern/namensliste/quellen_holen.sh <Zielordner außerhalb des Projekts>
#   andshrew/PlayStation-Titles (MIT)            -> <Ziel>/All_Titles.tsv
#   ProsperoStore-Katalog (GPL-3.0-or-later)     -> <Ziel>/prosperostore.json
#   JobeesLair-Katalog (GPL-3.0-or-later)        -> <Ziel>/jobees_index.json
# Keine Kataloge von Piraterie-Stores (Orbit Store, Overdrive) - Vorgabe da_Chris86 09.12.2026.
set -e
Z="${1:?Zielordner fehlt}"
mkdir -p "$Z"
curl -fsS --max-time 120 -o "$Z/All_Titles.tsv" https://raw.githubusercontent.com/andshrew/PlayStation-Titles/main/All_Titles.tsv
curl -fsS --max-time 60 -o "$Z/prosperostore.json" https://prosperostore.net/api/v1/
curl -fsS --max-time 60 -o "$Z/jobees_index.json" https://raw.githubusercontent.com/JVK3R/JobeesLair-Homebrew/main/index.json
H="$(cd "$(dirname "$0")" && pwd)"
echo "geholt. Weiter: python3 \"$H/titelliste_bauen.py\" \"$Z/All_Titles.tsv\" \"$Z/prosperostore.json\" \"$Z/jobees_index.json\" \"$H/titel_homebrew.tsv\" \"$H/../titel_liste.h\""
