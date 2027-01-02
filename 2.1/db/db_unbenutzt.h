/* PS5 Cleanup - Meldung von SQLite, die nur unbenutzte Seiten nennt (NEU 2.1, F-088, Rückmeldung #3674, Firmware 4.50)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * "Page 90: never used" heißt: Die Seite gehört zu keiner Tabelle und ist auch nicht als frei vermerkt. Es fehlt nichts und nichts ist falsch, die Datei
 * ist nur größer als nötig (am PC nachgestellt: jede Zeile jeder Tabelle gleich). So eine Datenbank darf Cleanup lesen; geändert wird sie nie.
 */
#ifndef DB_UNBENUTZT_H
#define DB_UNBENUTZT_H
#include <stdio.h>
#include <string.h>
/* z = eine Ergebniszeile von integrity_check/quick_check (kann mehrere Textzeilen haben). Zahl der unbenutzten Seiten, 0 = da steht auch etwas anderes */
static int db_nur_unbenutzt(const char *z)
{
    int n = 0;
    while (z && *z) {
        const char *e = strchr(z, '\n'); size_t l = e ? (size_t)(e - z) : strlen(z);
        unsigned long s = 0; int k = 0;
        if (l && strncmp(z, "*** in database ", 16) != 0) {
            if (sscanf(z, "Page %lu: never used%n", &s, &k) != 1 || (size_t)k != l) return 0;
            n++;
        }
        z += l + (e ? 1 : 0);
    }
    return n;
}
/* die erste Zeile, die weder die Datenbank noch eine unbenutzte Seite nennt (nur die eine Zeile); gibt es keine, die erste Zeile überhaupt */
static inline const char *db_erster_fehler(const char *z, char *aus, size_t n)
{
    const char *t = z ? z : "?";
    for (const char *p = z; p && *p; ) {
        const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); unsigned long s = 0; int k = 0;
        if (l && strncmp(p, "*** in database ", 16) != 0 && (sscanf(p, "Page %lu: never used%n", &s, &k) != 1 || (size_t)k != l)) { t = p; break; }
        p += l + (e ? 1 : 0);
    }
    snprintf(aus, n, "%.*s", (int)strcspn(t, "\n"), t); return aus;
}
#endif
