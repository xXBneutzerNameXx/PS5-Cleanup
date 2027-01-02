# Nachbau der echten Konsolen am PC

Auftrag da_Chris86, 31.12.2026 15:42 („Kannst du meine konsolen nicht am pc nachbauen ?“) und 15:45 („ja danach weiter“). Bisher: die .44 (14.42, Stand 24.12.2026).

## Was es ist
Ein Ordner im Linux-Teil des PCs (`~/ps5c-nachbau/44/vorlage`), der für PS5 Cleanup aussieht wie die Konsole: alle Ordner, Namen und Größen, Sonys Listen,
Trophäen, Kachelbilder. 15.196 Dateien, gemeldete Größe 598 GB, belegt 299 MB. Spiele, Aufnahmen, Spielstände und Lizenzen sind Platzhalter mit eigener Marke.
Kontonamen, Account-IDs und Kontonummern sind durch erfundene ersetzt (`nachbau_baum.py pruefen` sucht nach den echten und muss 0 finden).
Nachrichten, Browserdaten und Cookies werden nie übernommen. **Der Nachbau bleibt auf dem PC: nicht in git, nie auf GitHub.**

## Dateien
| Datei | Zweck |
|---|---|
| `nachbau_anlegen.sh` | legt die Vorlage neu an (rund 3 Minuten) aus `Testdateien/echt/ps5pro_1442_original_2026-12-24.txt` und `Testdateien/24_systemdaten_14.42_2412` (nur lesend) |
| `nachbau_baum.py` | baut und prüft die Vorlage |
| `lauf_nachbau.sh [löschen] [zurückholen] [startwert]` | Suche wie an der echten Konsole, Gegenproben, dann Zufallsauswahlen löschen und sichern/löschen/zurückholen |
| `test_nachbau.c` | ein Lauf: dieselben Abläufe wie in der App, echte Bearbeitung der Spielstand-Listen |
| `nachbau_pruefen.py` | prüft jeden Lauf von außen: nur Gewähltes weg, alles andere Byte für Byte gleich |
| `lauf_nachbau_anzeige.sh [sprachen]` | alle Kacheln und Zeilen gegen die festen Regeln, abgeschnittene Texte |

## Was er nicht kann
Sonys Dienste (Deinstallieren, Aufnahmen löschen) sind nachgeahmt, so wie wir sie an der Konsole gesehen haben. Grafikchip, Ruhemodus, kstuff, ShadowMount und Tempo
gibt es nur an der Konsole. Die PS4-Trophäen der .44 fehlen (verschlüsselt, nicht in der Sicherung lesbar). Homebrews fehlen: Die Kopie ist vom Tag vor dem Jailbreak.
Gehört noch nicht zum Gesamttest, darüber entscheidet da_Chris86 (`projekt/TESTKONZEPT_2.1.md`).
