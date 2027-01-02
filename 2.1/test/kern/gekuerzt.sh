# PS5 Cleanup 2.0 - wird von lauf_browser_tv.sh und lauf_anzeige.sh eingebunden (braucht $T, $KK, erhoeht $FAIL).
# da_Chris86 30.12.2026 18:16 ("immer haben wir das Problem mit den abgeschnittenen Texten"): jeder Text, den das Programm in einer der gezeichneten Szenen
# kuerzen musste, ist ein Fehler im Gesamttest - auch beim Loeschen, Sichern und Zurueckholen. Ausnahmen mit Grund: gekuerzt_erlaubt.txt
GKT=$(grep -rhaE '^(ZU LANG|STILL GEKUERZT)' $T --include='*.txt' | grep -avE -f <(grep -v '^#' $KK/test/kern/gekuerzt_erlaubt.txt) | sed -E 's/[0-9]{1,2}:[0-9]{2}(:[0-9]{2})?/hh:mm/g' | sort | uniq -c | sort -rn)
GKL=$(grep -rlaE '.' $T --include='hg.txt' --include='anz.txt' | wc -l); [ "$GKL" -gt 0 ] || { echo "FAIL abgeschnittene Texte: keine einzige Ausgabe gefunden"; FAIL=$((FAIL + 1)); }   # Prüfung 790 P3-5
if [ -z "$GKT" ]; then echo "OK   kein Text abgeschnitten ($(grep -rlaE '.' $T --include='hg.txt' --include='anz.txt' | wc -l) Laeufe)"
else echo "$GKT" | sed 's/^/FAIL abgeschnittener Text: /'; FAIL=$((FAIL + $(echo "$GKT" | wc -l))); fi
