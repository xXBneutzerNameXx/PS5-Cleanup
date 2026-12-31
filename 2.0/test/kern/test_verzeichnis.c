/* NEU 2.0 (27.12.2026): Wörterbuch (basis.c mtab) mit Verzeichnis gegen das einfache Durchsuchen von vorn - dieselben Ergebnisse für jeden
 * Schlüssel (vorhanden, fehlend, andere Schreibung, kaputtes UTF-8), dieselbe Einfüge-Reihenfolge, Werte ersetzen, Verzeichnis verwerfen
 * nach dem Herausnehmen (zugriff_sim.c), Lesen während ein anderer Faden einträgt. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../kern/basis.h"
static int fehler = 0;
#define OK(b, ...) do { if (!(b)) { printf("FAIL "); printf(__VA_ARGS__); printf("\n"); fehler++; } } while (0)
static int von_vorn(const mtab *t, const char *k)
{
    for (int i = 0; i < t->n; i++) if (t->ci ? txt_gleich_ci(t->e[i].k, k) : txt_gleich(t->e[i].k, k)) return i;
    return -1;
}
static unsigned z = 12345; static unsigned zuf(unsigned n) { z = z * 1103515245u + 12345u; return (z >> 8) % n; }
static const char *schl(arena *a)
{
    static const char *st[] = { "/user/data/", "PPSA", "ppsa", "CUSA", "Ä", "ä", "ß", "É", "é", "ж", "Ж", "ı", "İ", "I", "i", "ſ", "s", "S", "µ", "Μ", "\xC3", "\xFF", "\xE2\x82", "€", "0", "1", "7", "/", "x", "X" };
    const char *s = ""; int n = 1 + (int)zuf(4);
    for (int i = 0; i < n; i++) s = a_verb(a, s, st[zuf(sizeof st / sizeof *st)], NULL);
    return s;
}
static void vergleich(bool ci, int n)
{
    arena *a = arena_neu(); mtab t = mt_neu(ci); int eing = 0;
    for (int i = 0; i < n; i++) {
        const char *k = zuf(3) ? a_fmt(a, "%s%d", schl(a), (int)zuf((unsigned)n)) : schl(a);
        int vor = von_vorn(&t, k), alt = t.n;
        OK(mt_index(&t, k) == vor, "vor dem Eintragen: %s (%d statt %d)", k, mt_index(&t, k), vor);
        mt_setze(a, &t, k, (void *)(size_t)(i + 1));
        OK(t.n == alt + (vor < 0), "Anzahl nach \"%s\"", k); eing += vor < 0;
        int j = von_vorn(&t, k); OK(j == (vor < 0 ? alt : vor) && mt_index(&t, k) == j && mt_hole(&t, k) == (void *)(size_t)(i + 1), "Platz/Wert von \"%s\"", k);
    }
    for (int i = 0; i < 4 * n; i++) { const char *k = zuf(2) ? a_fmt(a, "%s%d", schl(a), (int)zuf((unsigned)n * 2)) : schl(a); OK(mt_index(&t, k) == von_vorn(&t, k), "Suche \"%s\"", k); }
    for (int i = 0; i < t.n; i++) OK(mt_index(&t, t.e[i].k) == i, "Eintrag %d", i);
    OK(mt_index(&t, NULL) == von_vorn(&t, NULL), "NULL"); OK(mt_index(&t, "") == von_vorn(&t, ""), "leer");
    OK((t.ix != NULL) == (t.n >= 24), "Verzeichnis ab 24 Einträgen (%d)", t.n);
    /* herausnehmen wie zugriff_sim.c: jeden dritten, Verzeichnis verwerfen, danach weiter eintragen */
    int m = 0; for (int i = 0; i < t.n; i++) if (i % 3) t.e[m++] = t.e[i];
    t.n = m; t.ix = NULL;
    for (int i = 0; i < n; i++) { const char *k = a_fmt(a, "%s%d", schl(a), (int)zuf((unsigned)n * 2)); if (i % 5 == 0) mt_setze(a, &t, k, a); OK(mt_index(&t, k) == von_vorn(&t, k), "nach dem Herausnehmen \"%s\"", k); }
    printf("OK   %s, %d Versuche, %d verschiedene Schlüssel: wie von vorn gesucht\n", ci ? "ohne Groß/klein" : "genau", n, eing);
    arena_frei(a);
}
/* ein Faden trägt ein, drei lesen: was schon eingetragen war, wird immer gefunden */
static mtab GT; static arena *GA; static int g_da; static int g_fehl;
static void *leser(void *x)
{
    unsigned s = (unsigned)(size_t)x;
    while (__atomic_load_n(&g_da, __ATOMIC_ACQUIRE) < 20000) {
        int d = __atomic_load_n(&g_da, __ATOMIC_ACQUIRE); if (!d) continue;
        s = s * 1103515245u + 12345u; int i = (int)((s >> 8) % (unsigned)d); char k[32]; snprintf(k, sizeof k, "/pfad/%d", i);
        if (mt_index(&GT, k) != i) __atomic_add_fetch(&g_fehl, 1, __ATOMIC_RELAXED);
    }
    return NULL;
}
int main(void)
{
    for (int r = 0; r < 6; r++) { vergleich(false, r < 3 ? 10 + r * 7 : 400 * r); vergleich(true, r < 3 ? 10 + r * 7 : 400 * r); }
    GA = arena_neu(); GT = mt_neu(false); pthread_t f[3];
    for (int i = 0; i < 3; i++) pthread_create(&f[i], NULL, leser, (void *)(size_t)(i + 1));
    for (int i = 0; i < 20000; i++) { char k[32]; snprintf(k, sizeof k, "/pfad/%d", i); mt_setze(GA, &GT, k, GA); __atomic_store_n(&g_da, i + 1, __ATOMIC_RELEASE); }
    for (int i = 0; i < 3; i++) pthread_join(f[i], NULL);
    OK(g_fehl == 0, "Lesen während des Eintragens: %d mal nicht gefunden", g_fehl);
    if (!g_fehl) printf("OK   lesen, während ein anderer Faden 20000 Einträge anlegt\n");
    printf("ZUSAMMEN: %d Fehler\n", fehler); return fehler != 0;
}
