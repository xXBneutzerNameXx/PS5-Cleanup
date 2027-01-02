/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * basis.c - Speicher, Texte, Listen, Wörterbuch, Ausnahmen.
 */
#include "basis.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ------------------------------------------------------------------ Arena */
/* 1.9 (Rückmeldung #2209): art 1 = Block vom System (basis_block_holen), 0 = malloc; der Kopf ist damit 32 Byte - die Daten liegen auf 16 Byte */
typedef struct block { struct block *vor; size_t frei, groesse, art; unsigned char daten[]; } block;
/* 1.8 (Vergleichstest 09.12.2026: Hintergrund stürzte in ablauf_auswahl ab - in der frisch gebauten Liste der gewählten Einträge stand ein
 * NULL-Zeiger): zwei Fäden holten gleichzeitig Speicher aus derselben Arena und bekamen dasselbe Stück. Jetzt holt immer nur ein Faden. */
struct arena { block *b; pthread_mutex_t m; unsigned long nr;
#ifdef VORSCHAU
               bool ui; pthread_t faden;   /* F-057 */
#endif
};
#ifdef VORSCHAU
#include <execinfo.h>
arena *arena_oberflaeche(arena *a) { a->faden = pthread_self(); a->ui = true; return a; }
static void falscher_faden(void)
{
    void *w[24]; int n = backtrace(w, 24);
    fprintf(stderr, "FAIL Speicher der Oberfläche aus einem anderen Faden benutzt (F-057)\n"); fflush(stderr); backtrace_symbols_fd(w, n, 2);
    abort();
}
#endif

/* NEU 1.0.6.1: Speicherzähler (alle Fäden) und Grund vor abort() - siehe basis.h */
static size_t speicher_belegt = 0, speicher_spitze = 0;
/* NEU 1.8: wobei der Höchststand entstand (basis.h basis_wo_setzen) */
static _Thread_local const char *wo_de, *wo_en; static _Thread_local char wo_was[200];   /* was: Kopie - der Pfad/Name kann danach frei werden */
static pthread_mutex_t wo_m = PTHREAD_MUTEX_INITIALIZER;
static char spitze_de[64], spitze_en[64], spitze_was[200]; static bool spitze_da;
void basis_wo_setzen(const char *de, const char *en, const char *was)
{
    wo_de = de; wo_en = en;
    if (was) { while (*was == ' ') was++; if (!strncmp(was, "\u2013 ", 4) || !strncmp(was, "- ", 2)) was += was[0] == '-' ? 2 : 4; }   /* Unterzeile "   – name" */
    snprintf(wo_was, sizeof wo_was, "%s", was ? was : "");
}
static void spitze_merken(void)
{
    pthread_mutex_lock(&wo_m);
    snprintf(spitze_de, sizeof spitze_de, "%s", wo_de ? wo_de : "Faden ohne Angabe (Anzeige, Browser-Bedienung)");
    snprintf(spitze_en, sizeof spitze_en, "%s", wo_en ? wo_en : "thread without details (display, browser control)");
    snprintf(spitze_was, sizeof spitze_was, "%s", wo_was);
    spitze_da = true;
    pthread_mutex_unlock(&wo_m);
}
void basis_spitze_wo(char *aus, size_t n, bool en)
{
    pthread_mutex_lock(&wo_m);
    if (!spitze_da) snprintf(aus, n, "%s", "");
    else snprintf(aus, n, "%s%s%s", en ? spitze_en : spitze_de, spitze_was[0] ? ": " : "", spitze_was);
    pthread_mutex_unlock(&wo_m);
}
size_t basis_speicher_belegt(void) { return __atomic_load_n(&speicher_belegt, __ATOMIC_RELAXED); }
size_t basis_speicher_spitze(void) { return __atomic_load_n(&speicher_spitze, __ATOMIC_RELAXED); }
void (*basis_kein_speicher)(size_t n) = NULL;
size_t (*basis_speicher_frei)(void) = NULL;   /* NEU 1.6 */
void *(*basis_block_holen)(size_t n) = NULL;   /* NEU 1.9 (#2209) */
void (*basis_block_frei)(void *p, size_t n) = NULL;
const char *volatile basis_grund = NULL;
const char *volatile basis_schritt = "Start";
volatile int basis_zaehlt = 0;
static void speicher_plus(size_t n)
{
    size_t v = __atomic_add_fetch(&speicher_belegt, n, __ATOMIC_RELAXED);
    size_t s = __atomic_load_n(&speicher_spitze, __ATOMIC_RELAXED);
    bool neu = false;
    while (v > s && !(neu = __atomic_compare_exchange_n(&speicher_spitze, &s, v, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED))) { }
    if (neu) spitze_merken();   /* NEU 1.8: nur bei einem neuen Höchststand (je neuem Block, nicht je kleinem Stück) */
#ifdef VORSCHAU   /* F-111: für test_viele.py - der Stand in MB bei jeder Änderung, so lässt sich jeder Ablauf für sich messen */
    static int zeigen = -1; static size_t zuletzt; if (zeigen < 0) zeigen = getenv("SPEICHER_ZEIGEN") != NULL;
    if (zeigen && v >> 20 != zuletzt) { zuletzt = v >> 20; printf("SPEICHER_JETZT %zu\n", zuletzt); fflush(stdout); }
#endif
}
int basis_faden(pthread_t *t, void *(*f)(void *), void *x)
{
    pthread_attr_t at;
    if (pthread_attr_init(&at)) return pthread_create(t, NULL, f, x);
    size_t g = 0;
    if (!pthread_attr_getstacksize(&at, &g) && g < 1024 * 1024) pthread_attr_setstacksize(&at, 1024 * 1024);
    int r = pthread_create(t, &at, f, x);
    pthread_attr_destroy(&at);
    return r;
}
const void *basis_suche(const void *d, size_t n, const void *m, size_t ml)
{
    const unsigned char *a = d, *b = m;
    if (ml == 0) return d;
    if (n < ml) return NULL;
    for (size_t i = 0; i + ml <= n; i++) {
        const unsigned char *t = memchr(a + i, b[0], n - ml - i + 1);
        if (!t) return NULL;
        i = (size_t)(t - a);
        if (!memcmp(t, b, ml)) return t;
    }
    return NULL;
}
static void kein_speicher(size_t n)
{
    basis_grund = "kein Arbeitsspeicher mehr";
    if (basis_kein_speicher) basis_kein_speicher(n);
    abort();
}

arena *arena_neu(void)
{
    arena *a = calloc(1, sizeof *a); if (!a) kein_speicher(sizeof *a);
    pthread_mutexattr_t at; pthread_mutexattr_init(&at); pthread_mutexattr_settype(&at, PTHREAD_MUTEX_RECURSIVE);   /* rekursiv: falls beim Nachfordern derselbe Faden nochmal holt */
    pthread_mutex_init(&a->m, &at); pthread_mutexattr_destroy(&at);
    static unsigned long letzte; a->nr = __atomic_add_fetch(&letzte, 1, __ATOMIC_RELAXED);
    return a;
}
unsigned long arena_nummer(const arena *a) { return a ? a->nr : 0; }

void arena_frei(arena *a)
{
    if (!a) return;
    block *b = a->b;
    while (b) { block *v = b->vor; __atomic_sub_fetch(&speicher_belegt, sizeof(block) + b->groesse, __ATOMIC_RELAXED); if (b->art && basis_block_frei) basis_block_frei(b, sizeof(block) + b->groesse); else free(b); b = v; }
    pthread_mutex_destroy(&a->m);
    free(a);
}

arena_stand arena_merken(arena *a) { arena_stand s = { a->b, a->b ? a->b->frei : 0 }; return s; }
void arena_zurueck(arena *a, arena_stand s)
{
    pthread_mutex_lock(&a->m);
    while (a->b && a->b != s.block) {
        block *b = a->b; a->b = b->vor; __atomic_sub_fetch(&speicher_belegt, sizeof(block) + b->groesse, __ATOMIC_RELAXED);
        if (b->art && basis_block_frei) basis_block_frei(b, sizeof(block) + b->groesse); else free(b);
    }
    if (a->b) {
#ifdef VORSCHAU   /* Test: ein vergessener Zeiger zeigt sofort auf Unsinn statt auf den alten Text */
        memset(a->b->daten + (a->b->groesse - s.frei), 0xDD, s.frei - a->b->frei);
#endif
        a->b->frei = s.frei;
    }
    pthread_mutex_unlock(&a->m);
}

/* F-111: je Faden ein Abfall-Speicher; ist er ganz leer, wandert er in einen kleinen Vorrat (ein beendeter Faden lässt nichts zurück) */
_Thread_local int abfall_tiefe; static _Thread_local arena *ab_a; static arena *ab_rest[4];
static void ab_weg(void)
{
    arena *x = ab_a; ab_a = NULL; abfall_tiefe = 0;
    for (int i = 0; x && i < 4; i++) { arena *leer = NULL; if (__atomic_compare_exchange_n(&ab_rest[i], &leer, x, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) x = NULL; }
    arena_frei(x);
}
abfall abfall_an(void)
{
    if (!ab_a) {
        for (int i = 0; !ab_a && i < 4; i++) ab_a = __atomic_exchange_n(&ab_rest[i], NULL, __ATOMIC_ACQ_REL);
        if (!ab_a) { ab_a = arena_neu(); a_hole(ab_a, 1); }   /* der erste Block bleibt immer da */
        abfall_tiefe = 0;
    }
    abfall_tiefe++; return (abfall){ ab_a, arena_merken(ab_a) };
}
const char *abfall_aus(abfall m, arena *ziel, const char *ergebnis)
{
    const char *r = ergebnis;
    if (ziel != m.a) { if (r) r = a_kopie(ziel, r); arena_zurueck(m.a, m.s); }
    if (--abfall_tiefe <= 0) ab_weg();
    return r;
}
/* eine Ausnahme hat Aufrufe übersprungen: war keiner mehr offen, ist alles Abfall; sonst räumt der äußere Aufruf auf */
void abfall_fang(int tiefe)
{
    if (abfall_tiefe <= tiefe) return;
    abfall_tiefe = tiefe;
    if (tiefe <= 0 && ab_a) { arena *x = ab_a; ab_a = NULL; arena_frei(x); }
}

void *a_hole(arena *a, size_t n)
{
    n = (n + 15) & ~(size_t)15;
#ifdef VORSCHAU
    if (a->ui && !pthread_equal(a->faden, pthread_self())) falscher_faden();
#endif
    pthread_mutex_lock(&a->m);
    if (!a->b || a->b->frei < n) {
        size_t g = n > 65536 ? n : 65536;
        block *b = malloc(sizeof(block) + g);
        if (!b && basis_speicher_frei && basis_speicher_frei()) b = malloc(sizeof(block) + g);   /* NEU 1.6: erst Zwischenspeicher freigeben, dann nochmal */
        size_t art = 0;
        /* NEU 1.9 (Rückmeldung #2209, 1.8: App-Anzeige "kein Arbeitsspeicher mehr (65560 Byte gesucht)" bei Arena 768 KB - der kleine
         * normale Speicher der App war voll, das System hatte noch genug): dann den Block vom System holen */
        if (!b && basis_block_holen) { b = basis_block_holen(sizeof(block) + g); art = 1; }
        if (!b) kein_speicher(sizeof(block) + g);
        b->art = art;
        speicher_plus(sizeof(block) + g);
        b->vor = a->b; b->frei = g; b->groesse = g; a->b = b;
    }
    void *p = a->b->daten + (a->b->groesse - a->b->frei);
    a->b->frei -= n;
    pthread_mutex_unlock(&a->m);
    memset(p, 0, n);
    return p;
}

char *a_kopie_n(arena *a, const char *s, size_t n)
{
    char *d = a_hole(a, n + 1);
    if (s && n) memcpy(d, s, n);
    d[n] = 0;
    return d;
}
char *a_kopie(arena *a, const char *s) { return a_kopie_n(a, s ? s : "", s ? strlen(s) : 0); }

char *a_fmt(arena *a, const char *fmt, ...)
{
    va_list ap, ap2;
    va_start(ap, fmt); va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap); va_end(ap);
    char *d = a_hole(a, (size_t)n + 1);
    vsnprintf(d, (size_t)n + 1, fmt, ap2); va_end(ap2);
    return d;
}

char *a_verb(arena *a, ...)
{
    va_list ap; size_t n = 0; const char *s;
    va_start(ap, a); while ((s = va_arg(ap, const char *))) n += strlen(s); va_end(ap);
    char *d = a_hole(a, n + 1), *p = d;
    va_start(ap, a); while ((s = va_arg(ap, const char *))) { size_t l = strlen(s); memcpy(p, s, l); p += l; } va_end(ap);
    *p = 0;
    return d;
}

/* ------------------------------------------------------------------ Listen */
static void *wachse(arena *a, void *alt, int n, int *cap, size_t el)
{
    if (n < *cap) return alt;
    int neu = *cap ? *cap * 2 : 8;
    void *p = a_hole(a, (size_t)neu * el);
    if (alt && n) memcpy(p, alt, (size_t)n * el);
    *cap = neu;
    return p;
}
void sl_add(arena *a, sliste *l, const char *s) { l->e = wachse(a, l->e, l->n, &l->cap, sizeof(char *)); l->e[l->n++] = s; }
void sl_add_alle(arena *a, sliste *l, const sliste *von) { for (int i = 0; i < von->n; i++) sl_add(a, l, von->e[i]); }
sliste sl_kopie(arena *a, const sliste *l) { sliste k = {0}; sl_add_alle(a, &k, l); return k; }
const char *sl_join(arena *a, const sliste *l, const char *t)
{
    size_t n = 0, lt = strlen(t);
    for (int i = 0; i < l->n; i++) n += strlen(l->e[i]) + (i ? lt : 0);
    char *d = a_hole(a, n + 1), *p = d;
    for (int i = 0; i < l->n; i++) {
        if (i) { memcpy(p, t, lt); p += lt; }
        size_t x = strlen(l->e[i]); memcpy(p, l->e[i], x); p += x;
    }
    *p = 0;
    return d;
}
void pl_add(arena *a, pliste *l, void *p) { l->e = wachse(a, l->e, l->n, &l->cap, sizeof(void *)); l->e[l->n++] = p; }

/* ------------------------------------------------------------------ Wörterbuch */
mtab mt_neu(bool ci) { mtab t = {0}; t.ci = ci; return t; }
/* NEU 2.0 (27.12.2026): Verzeichnis. Vorher ging jede Suche alle Einträge durch - allein die Größen aller Pfade kosteten so auf der .43
 * (547 Einträge) rund 26 ms je Zustand für TV-App/Browser, zweimal je Tastendruck. Der Streuwert rechnet genau wie der Vergleich
 * (ci: zeichen_gross je Zeichen), gleiche Schlüssel landen also immer im selben Fach; entschieden wird weiter mit dem Vergleich selbst. */
#define MT_IX_AB 24
static uint32_t mt_streu(bool ci, const char *k)
{
    const unsigned char *p = (const unsigned char *)(k ? k : ""); uint32_t h = 2166136261u;
    if (!ci) while (*p) { h ^= *p++; h *= 16777619u; }
    else while (*p) { h ^= zeichen_gross(utf8_naechstes(&p)); h *= 16777619u; }
    return h ^ (h >> 15);
}
static bool mt_gleich(const mtab *t, const char *a, const char *b) { return t->ci ? txt_gleich_ci(a, b) : txt_gleich(a, b); }
static void mt_ix_dazu(int *ix, uint32_t h, int i)
{
    uint32_t m = (uint32_t)ix[0], f = h & m;
    while (ix[1 + f]) f = (f + 1) & m;
    __atomic_store_n(&ix[1 + f], i + 1, __ATOMIC_RELEASE);
}
int mt_index(const mtab *t, const char *k)
{
    const int *ix = __atomic_load_n(&t->ix, __ATOMIC_ACQUIRE);
    if (ix) {
        uint32_t m = (uint32_t)ix[0], f = mt_streu(t->ci, k) & m;
        for (int s; (s = __atomic_load_n(&ix[1 + f], __ATOMIC_ACQUIRE)) != 0; f = (f + 1) & m)
            if (s <= t->n && mt_gleich(t, t->e[s - 1].k, k)) return s - 1;
        return -1;
    }
    for (int i = 0; i < t->n; i++)
        if (mt_gleich(t, t->e[i].k, k)) return i;
    return -1;
}
bool  mt_hat(const mtab *t, const char *k) { return mt_index(t, k) >= 0; }
void *mt_hole(const mtab *t, const char *k) { int i = mt_index(t, k); return i < 0 ? NULL : t->e[i].v; }
void mt_setze(arena *a, mtab *t, const char *k, void *v)
{
    int i = mt_index(t, k);
    if (i >= 0) { t->e[i].v = v; return; }       /* .NET: vorhandener Schlüssel behält seinen Platz */
    t->e = wachse(a, t->e, t->n, &t->cap, sizeof(mpaar));
    t->e[t->n].k = a_kopie(a, k); t->e[t->n].v = v; t->n++;
    /* Verzeichnis: höchstens zur Hälfte gefüllt; das neue wird ganz gebaut, bevor es gilt */
    if (t->ix && (uint32_t)t->n * 2 <= (uint32_t)t->ix[0] + 1) { mt_ix_dazu(t->ix, mt_streu(t->ci, k), t->n - 1); return; }
    if (!t->ix && t->n < MT_IX_AB) return;
    uint32_t f = 64; while (f < (uint32_t)t->n * 4) f *= 2;
    int *ix = a_hole(a, sizeof(int) * ((size_t)f + 1)); ix[0] = (int)(f - 1);
    for (int j = 0; j < t->n; j++) mt_ix_dazu(ix, mt_streu(t->ci, t->e[j].k), j);
    __atomic_store_n(&t->ix, ix, __ATOMIC_RELEASE);
}

/* ------------------------------------------------------------------ Ausnahmen */
_Thread_local fangpunkt *ausn_oben;
_Thread_local ausn_t ausn_art;
_Thread_local char ausn_text[2048];

/* 1.0.7 (31.10.2026 21:50): Meldung über printf statt fprintf(stderr) - Test-/Prüffassungen dürfen kein fprintf enthalten (bau/nurlesen.h) */
void wirf(ausn_t art, const char *text)
{
    ausn_art = art;
    snprintf(ausn_text, sizeof ausn_text, "%s", text ? text : "");
    if (!ausn_oben) { printf("UNBEHANDELTE AUSNAHME: %s\n", ausn_text); fflush(stdout); basis_grund = "unbehandelte Ausnahme"; abort(); }
    longjmp(ausn_oben->j, 1);
}
void weiterwerfen(void)
{
    if (!ausn_oben) { printf("UNBEHANDELTE AUSNAHME: %s\n", ausn_text); fflush(stdout); basis_grund = "unbehandelte Ausnahme"; abort(); }
    longjmp(ausn_oben->j, 1);
}

bool SP_EN = false;
_Thread_local bool SP_PROTOKOLL = false;
int SP_SPRACHE = SP_DE;
#include "sprachen_tab.h"
const char *sp_wort(const char *en)
{
    if (!en || SP_SPRACHE < SP_ES) return en;
    int lo = 0, hi = SP_TAB_N - 1, sp = SP_SPRACHE - SP_ES + 1;   /* Spalte: 1 es, 2 pt, 3 fr, 4 it, 5 ar (sprachen.py) */
    if (sp < 1 || sp > SP_ANZAHL - SP_ES) return en;
    while (lo <= hi) {   /* Tabelle ist nach strcmp sortiert (sprachen.py) */
        int m = (lo + hi) / 2, c = strcmp(en, SP_TAB[m][0]);
        if (!c) return SP_TAB[m][sp] ? SP_TAB[m][sp] : en;
        if (c < 0) hi = m - 1; else lo = m + 1;
    }
    return en;
}
int sp_alle(const char *de, const char *en, const char *aus[SP_ALLE_MAX])
{
    int n = 0;
    if (de) aus[n++] = de;
    if (en) aus[n++] = en;
    if (!en) return n;
    int lo = 0, hi = SP_TAB_N - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2, c = strcmp(en, SP_TAB[m][0]);
        if (!c) { for (int s = 1; s <= SP_ANZAHL - SP_ES && n < SP_ALLE_MAX; s++) if (SP_TAB[m][s]) aus[n++] = SP_TAB[m][s]; break; }
        if (c < 0) hi = m - 1; else lo = m + 1;
    }
    return n;
}
const char *sp_alle_rx(arena *a, const char *de, const char *en)
{
    const char *f[SP_ALLE_MAX], *gesehen[SP_ALLE_MAX]; int n = sp_alle(de, en, f), k = 0;
    const char *r = "(?:";
    for (int i = 0; i < n; i++) {
        const char *s = f[i]; while (*s == ' ') s++;
        size_t l = strlen(s); while (l && s[l - 1] == ' ') l--;
        if (!l) continue;
        char *w = a_hole(a, 2 * l + 1); size_t o = 0;
        for (size_t j = 0; j < l; j++) { if (strchr("\\^$.|?*+()[]{}", s[j])) w[o++] = '\\'; w[o++] = s[j]; }
        w[o] = 0;
        bool doppelt = false; for (int q = 0; q < k; q++) if (!strcmp(gesehen[q], w)) doppelt = true;
        if (doppelt) continue;
        gesehen[k++] = w; r = VERB(a, r, k > 1 ? "|" : "", w);
    }
    return VERB(a, r, ")");
}
void sp_setzen(int s) { if (s < 0 || s >= SP_ANZAHL) s = SP_ENG; SP_SPRACHE = s; SP_EN = s != SP_DE; }
int sp_aus_kuerzel(const char *k)
{
    if (!k) return SP_ENG;
    if (!strncmp(k, "de", 2)) return SP_DE;
    if (!strncmp(k, "es", 2)) return SP_ES;
    if (!strncmp(k, "pt", 2)) return SP_PT;
    if (!strncmp(k, "fr", 2)) return SP_FR;   /* NEU 1.7 */
    if (!strncmp(k, "it", 2)) return SP_IT;
    if (!strncmp(k, "ar", 2)) return SP_AR;   /* NEU 1.9 */
    if (!strncmp(k, "ru", 2)) return SP_RU;
    if (!strncmp(k, "pl", 2)) return SP_PL;
    if (!strncmp(k, "tr", 2)) return SP_TR;
    return SP_ENG;
}
const char *sp_kuerzel(void) { static const char *const K[] = { "de", "en", "es", "pt", "fr", "it", "ar", "ru", "pl", "tr" }; return K[SP_SPRACHE >= 0 && SP_SPRACHE < SP_ANZAHL ? SP_SPRACHE : 1]; }
const char *sp_name(int s) { static const char *const N[] = { "Deutsch", "English", "Español", "Português", "Français", "Italiano", "العربية", "Русский", "Polski", "Türkçe" }; return N[s >= 0 && s < SP_ANZAHL ? s : 1]; }

/* ------------------------------------------------------------------ Texte */
bool txt_gleich(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : "") == 0; }
bool txt_beginnt(const char *s, const char *x) { return strncmp(s, x, strlen(x)) == 0; }
bool txt_endet(const char *s, const char *x) { size_t a = strlen(s), b = strlen(x); return a >= b && memcmp(s + a - b, x, b) == 0; }
bool txt_enthaelt(const char *s, const char *t) { return strstr(s, t) != NULL; }
int  txt_index(const char *s, const char *t) { const char *p = strstr(s, t); return p ? (int)(p - s) : -1; }
int  txt_letzter(const char *s, char c) { const char *p = strrchr(s, c); return p ? (int)(p - s) : -1; }

uint32_t utf8_naechstes(const unsigned char **pp)
{
    const unsigned char *p = *pp;
    uint32_t c = p[0];
    if (c < 0x80) { *pp = p + 1; return c; }
    int n; uint32_t min;
    if ((c & 0xE0) == 0xC0) { n = 1; c &= 0x1F; min = 0x80; }
    else if ((c & 0xF0) == 0xE0) { n = 2; c &= 0x0F; min = 0x800; }
    else if ((c & 0xF8) == 0xF0) { n = 3; c &= 0x07; min = 0x10000; }
    else { *pp = p + 1; return 0xFFFD; }
    for (int i = 1; i <= n; i++) {
        if ((p[i] & 0xC0) != 0x80) { *pp = p + i; return 0xFFFD; }
        c = (c << 6) | (p[i] & 0x3F);
    }
    *pp = p + n + 1;
    if (c < min || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return 0xFFFD;
    return c;
}

uint32_t zeichen_gross(uint32_t c)
{
    if (c >= 'a' && c <= 'z') return c - 32;
    if (c < 0x80) return c;
    if (c == 0xB5) return 0x39C;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    if (c == 0xFF) return 0x178;
    if (c >= 0x100 && c <= 0x137) { if (c == 0x131) return 'I'; return (c & 1) ? c - 1 : c; }
    if (c >= 0x139 && c <= 0x148) return (c & 1) ? c : c - 1;
    if (c >= 0x14A && c <= 0x177) return (c & 1) ? c - 1 : c;
    if (c >= 0x17A && c <= 0x17E) return (c & 1) ? c : c - 1;
    if (c == 0x17F) return 'S';
    if (c >= 0x3B1 && c <= 0x3C1) return c - 32;
    if (c == 0x3C2) return 0x3A3;
    if (c >= 0x3C3 && c <= 0x3CB) return c - 32;
    if (c == 0x3AC) return 0x386;
    if (c >= 0x3AD && c <= 0x3AF) return c - 37;
    if (c == 0x3CC) return 0x38C;
    if (c == 0x3CD) return 0x38E;
    if (c == 0x3CE) return 0x38F;
    if (c >= 0x430 && c <= 0x44F) return c - 32;
    if (c >= 0x450 && c <= 0x45F) return c - 80;
    return c;
}

bool txt_gleich_ci(const char *a, const char *b)
{
    const unsigned char *p = (const unsigned char *)(a ? a : ""), *q = (const unsigned char *)(b ? b : "");
    while (*p && *q) {
        if (zeichen_gross(utf8_naechstes(&p)) != zeichen_gross(utf8_naechstes(&q))) return false;
    }
    return *p == 0 && *q == 0;
}

static int utf8_schreibe(char *d, uint32_t c)
{
    if (c < 0x80) { d[0] = (char)c; return 1; }
    if (c < 0x800) { d[0] = (char)(0xC0 | (c >> 6)); d[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000) { d[0] = (char)(0xE0 | (c >> 12)); d[1] = (char)(0x80 | ((c >> 6) & 0x3F)); d[2] = (char)(0x80 | (c & 0x3F)); return 3; }
    d[0] = (char)(0xF0 | (c >> 18)); d[1] = (char)(0x80 | ((c >> 12) & 0x3F)); d[2] = (char)(0x80 | ((c >> 6) & 0x3F)); d[3] = (char)(0x80 | (c & 0x3F)); return 4;
}
char *a_gross(arena *a, const char *s)
{
    size_t n = strlen(s ? s : "");
    char *d = a_hole(a, n * 3 + 4), *o = d;            /* U+FFFD braucht 3 Bytes für 1 Eingabebyte */
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    while (*p) o += utf8_schreibe(o, zeichen_gross(utf8_naechstes(&p)));
    *o = 0;
    return d;
}

/* NEU 2.1 (Frühwarnung): siehe basis.h */
static pthread_mutex_t frist_m = PTHREAD_MUTEX_INITIALIZER;
static struct { const char *was; int ms, grenze; } frist[16]; static int frist_n;
void basis_frist(const char *was, int ms, int grenze)
{
    if (!was || grenze <= 0) return;
    pthread_mutex_lock(&frist_m);
    int i = 0; while (i < frist_n && (strcmp(frist[i].was, was) || frist[i].grenze != grenze)) i++;
    if (i == frist_n && frist_n < 16) { frist[i].was = was; frist[i].ms = -1; frist[i].grenze = grenze; frist_n++; }
    if (i < frist_n && ms > frist[i].ms) frist[i].ms = ms;
    pthread_mutex_unlock(&frist_m);
}
bool basis_frist_zeile(int i, char *aus, size_t n, bool en)
{
    bool da = false;
    pthread_mutex_lock(&frist_m);
    for (int k = 0; k < frist_n && !da; k++) if (frist[k].ms * 2 > frist[k].grenze && i-- == 0) { da = true; snprintf(aus, n, en ? "%s: %.1f s of %.1f s" : "%s: %.1f s von %.1f s", frist[k].was, frist[k].ms / 1000.0, frist[k].grenze / 1000.0); }
    pthread_mutex_unlock(&frist_m);
    return da;
}
