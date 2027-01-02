/* PS5 Cleanup - Liste der PS4-Trophäen und ihre Zusammenfassung ersetzen, beide oder keine (NEU 2.1, Prüfungen 802 und 803)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Zuerst die kleine Zusammenfassung; geht danach die Liste nicht, kommt die alte aus der vorbereiteten Kopie zurück. Bis 2.0 ging die Liste zuerst -
 * scheiterte dann die Zusammenfassung, zählten beide verschieden, und das Konto blieb für jeden weiteren Versuch gesperrt.
 * Eigene Datei, damit test/kern/test_sicherung.c genau diesen Schritt prüfen kann; benutzt wird er nur in plattform_ps5.c (Zugriffsschicht).
 */
#ifndef PS4TR_ERSETZEN_H
#define PS4TR_ERSETZEN_H
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
/* s_neu NULL = Zusammenfassung bleibt, s_alt NULL = es gab noch keine (F-113). 0 = beide ersetzt, 1 = nichts geändert, 2 = nur die Zusammenfassung ist neu (errno = Grund) */
static int ps4tr_ersetzen(const char *l_neu, const char *liste, const char *s_neu, const char *zus, const char *s_alt)
{
    if (s_neu && rename(s_neu, zus) != 0) return 1;
    if (rename(l_neu, liste) == 0) return 0;
    const int e = errno, zurueck = !s_neu ? 0 : s_alt ? rename(s_alt, zus) : unlink(zus);
    errno = e;
    return zurueck == 0 ? 1 : 2;
}
#endif
