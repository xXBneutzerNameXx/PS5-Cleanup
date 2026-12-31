/* PS5 Cleanup - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * version_vgl.h - NEU 1.5 (da_Chris86 02.12.2026: "Das soll die App alleine machen können"): Versionsnummern vergleichen, damit beim
 * Start immer die neueste Version gewinnt (Arbeitsplan 1.5 Punkt 7). Nur Text, kein Dateizugriff - am PC einzeln prüfbar
 * (test/kern/test_version_vgl.c). Gelesen werden nur die Ziffern und Punkte am Anfang ("1.5", "1.5.1", "1.5 TESTLAUF" -> 1.5);
 * ohne Ziffer am Anfang gilt die Nummer als 0 (älter als jede echte Version - z. B. eine Kopie von 1.4 ohne Versionsmarke).
 */
#ifndef VERSION_VGL_H
#define VERSION_VGL_H
#define VERSION_MARKE_KOPF "PS5CLEANUP-VERSION "   /* in jeder Programmdatei ab 1.5: Kopf + Nummer + Zeilenende */
/* -1 a älter als b, 0 gleich, 1 a neuer als b */
static inline int version_vgl(const char *a, const char *b)
{
    for (int teil = 0; teil < 6; teil++) {
        long x = 0, y = 0;
        while (a && *a >= '0' && *a <= '9') { if (x < 100000) x = x * 10 + (*a - '0'); a++; }
        while (b && *b >= '0' && *b <= '9') { if (y < 100000) y = y * 10 + (*b - '0'); b++; }
        if (x != y) return x < y ? -1 : 1;
        int ma = a && *a == '.' && a[1] >= '0' && a[1] <= '9', mb = b && *b == '.' && b[1] >= '0' && b[1] <= '9';
        if (!ma && !mb) return 0;
        if (ma) a++; else a = NULL;
        if (mb) b++; else b = NULL;
    }
    return 0;
}
/* Versionsnummer hinter VERSION_MARKE_KOPF in einem Speicherbereich (Programmdatei), "" = keine Marke. aus: höchstens an-1 Zeichen */
static inline void version_aus_daten(const char *d, size_t n, char *aus, size_t an)
{
    static const char K[] = VERSION_MARKE_KOPF; const size_t kl = sizeof K - 1;
    if (an) aus[0] = 0;
    for (size_t i = 0; i + kl < n; i++) {
        if (d[i] != 'P' || memcmp(d + i, K, kl)) continue;
        size_t j = i + kl, o = 0;
        while (j < n && o + 1 < an && ((d[j] >= '0' && d[j] <= '9') || d[j] == '.')) aus[o++] = d[j++];
        if (an) aus[o] = 0;
        if (o && j < n) return;   /* Codex-Prüfung 589: nur eine abgeschlossene Nummer (die Marke endet mit Zeilenende) - am Ende eines
                                   * Lesestücks könnte sie abgeschnitten sein ("1" statt "1.5") */
        if (an) aus[0] = 0;
    }
}
#endif
