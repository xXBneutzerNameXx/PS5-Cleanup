/* PS5 Cleanup - abschließende Selbstentfernung durch den Hintergrundteil von ps5cleanup.elf
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * da_Chris86 29.10.2026 23:08: Die Oberfläche läuft aus dem eigenen Startordner /system_ex/app/PSCL00002 und kann ihn darum
 * nicht selbst entfernen. Sie übergibt den Auftrag an den Hintergrundteil (127.0.0.1:9099); der wartet auf ihr Ende und
 * entfernt dann die eigene Kachel PSCL00001 über Sonys Deinstallation und den eigenen Startordner, stellt den Einhängezustand
 * von /system_ex wieder her, prüft das Ergebnis und beendet sich. Jeder Schritt steht im Kernel-Protokoll.
 * Angefasst wird nur, was eindeutig zu PS5 Cleanup gehört (Markierungsdateien, feste Namen) - nie Sony-Dateien.
 */
#pragma once
#include <stddef.h>

#define SW_KACHEL_ID   "PSCL00001"
/* NEU 1.1: Sprache der Meldungen (1 = Englisch, Definition in startordner.h) */
extern int SW_EN;
#ifndef SWT
#define SWT(de, en) (SW_EN ? (en) : (de))
#endif
/* Kachel PSCL00001 über Sony austragen und prüfen. 1 = entfernt (geprüft), 0 = war nicht da, -1 = nicht/nicht ganz (Grund in g),
 * 2 = aus dem Menü, aber Kachel-Infos bleiben (die Ordner stehen in g; NEU 1.1, Codex-Prüfung 323) */
int selbstweg_kachel(char *g, size_t gl);
/* NEU 1.4: die App mit eigener Kachel (eigene Dateien in /data/homebrew/PSCL00001 + Kachel über Sony) - Rückgabe wie selbstweg_kachel */
int selbstweg_app(char *g, size_t gl);
/* NEU 1.4 (Codex-Pruefung 533): fragt Sony, ob die kachel PSCL00001 wirklich eingetragen ist. 1 ja, 0 nachweislich nein, -1/-2 nicht pruefbar */
int selbstweg_kachel_da(void);
/* eigenen Startordner entfernen, Einhängezustand prüfen. 1 = entfernt (geprüft), 0 = war nicht da, -1 = Fehler (Grund in g),
 * -2 = /system_ex in dieser Sitzung nicht mehr beschreibbar (nichts verändert; seit 1.1 steht das in der Meldung) */
int selbstweg_startordner(char *g, size_t gl);
/* ganzer Auftrag. 1 = vollständig entfernt (geprüft); 0 = unvollständig. Text für die Benachrichtigung in erg. */
int selbstweg_ausfuehren(int kachel, int startordner, int m2_bleibt, char *erg, size_t el);   /* m2_bleibt (NEU 2.1): die eigenen Protokolle auf der M.2 bleiben */
/* Protokollzeile ins Kernel-Protokoll ("PS5 Cleanup Selbstentfernung: ...") */
void selbstweg_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* NEU 1.0.7 (da_Chris86 31.10.2026 19:28): Protokoll-Datei auf dem USB-Stick, an die selbstweg_log jede Zeile anhängt.
 * Nur ein Pfad der Form /mnt/usbN/ps5cleanup_protokoll_<Ziffern _ ->.txt wird angenommen; die Datei muss schon da sein
 * (angelegt von der Oberfläche) - hier wird nur angehängt, nie angelegt. 1 = angenommen, 0 = abgelehnt. */
int selbstweg_protokoll_setzen(const char *pfad, size_t n);
