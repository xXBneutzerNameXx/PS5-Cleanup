/* PS5 Cleanup - start_hbldr.h (abgeleitet aus websrv src/ps5/hbldr.h, John Törnblom, GPL-3.0-or-later) */
#pragma once
#include <stdint.h>
#include <unistd.h>
#include <stddef.h>
/* NEU 1.0.6: eigenen Startordner /system_ex/app/PSCL00002 bereitstellen (startordner.h). 0 = bereit */
int start_startordner(char *text, size_t text_len, int *umgehaengt);
/* Startet die Platzhalter-App als Vordergrund-App und lädt die ELF aus dem Speicher hinein.
 * Beendet vorher eine laufende App/ein laufendes Spiel (wie websrv). -1 = Fehler. */
pid_t start_hbldr_launch(const char* cwd, const char* progname, uint8_t* elf, int stdio,
			 char** argv, char** envp);
/* NEU 1.0.6: Prozess mit diesem Namen suchen (nur lesen). -1 = keiner, -2 = unbekannt (Prozessliste nicht lesbar) */
pid_t start_hbldr_find_pid(const char* name);
int start_normal(int nach_vorn);   /* NEU 1.8: Oberfläche als normale App starten (ohne Debugger) */
/* NEU 1.3 (da_Chris86 19.11.2026: App kommt erst nach etwa 10 s): Dauer des letzten start_hbldr_launch in ms -
 * [0] laufende App (z. B. das Kachel-Fenster) beendet, [1] Platzhalter-App gestartet, [2] Programm hineingeladen */
extern long start_hbldr_ms[3];
