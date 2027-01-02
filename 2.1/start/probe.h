/* PS5 Cleanup 1.4 - Kachel-Probe (nur Testfassung "probe", nie im Release)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 * da_Chris86 22.11.2026: App soll im Wechsler mit Namen und Symbol stehen, die Kachel soll zur laufenden App zurückführen, ohne Browser.
 * Die Probe startet die Oberfläche unter der Kennung der Kachel (PSCL00001) und schreibt mit, was die PS5 dabei tut:
 *  - Ergebnis des Starts (welche Kennung die laufende App wirklich hat),
 *  - jeden Druck auf die Kachel (Aufruf über 127.0.0.1:9099) mit dem Zustand der App,
 *  - nur lesend: welche Kennung ein neu gestarteter Prozess beim Abzweigen und nach dem Laden hat (Frage: lässt sich ein Kachel-Start
 *    erkennen, bevor er läuft - Voraussetzung für eine Kachel ganz ohne Browser).
 * Geschrieben wird nur die Datei kachel_probe.txt im Testordner PS5-Cleanup-Test auf einem USB-Stick (gibt es ihn nicht: nur Kernel-Protokoll). */
#pragma once
#include <sys/types.h>
void probe_zeile(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void probe_kennung(pid_t pid, char *t, unsigned n);   /* Kennung eines Prozesses als Text */
int  probe_waechter_starten(void);                      /* nur lesend: Prozessstarts unter SceSysCore mitschreiben */
