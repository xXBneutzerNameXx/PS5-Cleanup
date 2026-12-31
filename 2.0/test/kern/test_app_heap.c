/* NEU 2.0 (27.12.2026, F-020): Speicher der Grafikchip-App (app/ps5app/gpu_laufzeit/app_heap.c) am PC prüfen.
 * Der feste Speicher ist hier winzig nachgebaut (sceLibcMspace*), damit das Ausweichen ständig vorkommt. Der "normale Speicher"
 * (__real_*) darf im Ausweichfall NIE drankommen - genau das ließ die App auf der PS5 abbrechen ("abort is called" in free).
 * Gebaut wird mit -DHUI_HEAP_SIZE=1048576u (1 MB) und der Seitengröße der PS5 (16384) oder des PCs (-DAUSW_SEITE=4096u). Mit dem Argument
 * "ohne": es gibt keinen festen Speicher (Zustand -1, Prüfung 754 P3-3); mit "kleiner": erst der dritte Versuch (halbe Größe) klappt. */
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *__wrap_malloc(size_t); void *__wrap_calloc(size_t, size_t); void *__wrap_realloc(void *, size_t); void __wrap_free(void *);
int __wrap_posix_memalign(void **, size_t, size_t); size_t __wrap_malloc_usable_size(const void *);
void app_heap_text(char *z, size_t n);

static atomic_int fehler, real_mal;
#define SOLL(b, t) do { if (!(b)) { printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, t); atomic_fetch_add(&fehler, 1); } } while (0)

/* normaler Speicher: zählt nur mit */
void *__real_malloc(size_t n) { atomic_fetch_add(&real_mal, 1); return malloc(n); }
void *__real_calloc(size_t a, size_t b) { atomic_fetch_add(&real_mal, 1); return calloc(a, b); }
void *__real_realloc(void *p, size_t n) { atomic_fetch_add(&real_mal, 1); return realloc(p, n); }
void __real_free(void *p) { if (p) atomic_fetch_add(&real_mal, 1); free(p); }
int __real_posix_memalign(void **p, size_t a, size_t n) { atomic_fetch_add(&real_mal, 1); return posix_memalign(p, a, n); }
#include <malloc.h>
size_t __real_malloc_usable_size(const void *p) { return malloc_usable_size((void *)p); }

/* nachgebauter fester Speicher: 1024 Fächer zu je FACH Byte, ein Stück belegt aufeinanderfolgende Fächer */
#define FACH 4096u
static int ms_nein;   /* so oft gibt es keinen festen Speicher */
static char *ms_ab; static size_t ms_n; static size_t ms_lang[4096], ms_byte[4096]; static pthread_mutex_t ms_m = PTHREAD_MUTEX_INITIALIZER;
void *sceLibcMspaceCreate(const char *name, void *b, size_t n, unsigned f) { (void)name; (void)f; if (ms_nein > 0) { ms_nein--; return NULL; } ms_ab = b; ms_n = n / FACH; if (ms_n > 4096) ms_n = 4096; return b; }
static atomic_int drin;   /* F-020: nie zwei Fäden zugleich in Sonys Speicher, nie ein großes Stück dort */
#define ALLEIN() do { SOLL(atomic_fetch_add(&drin, 1) == 0, "zwei Fäden gleichzeitig in Sonys Speicher"); } while (0)
#define RAUS() atomic_fetch_sub(&drin, 1)
static void *ms_hol(size_t n)
{
    SOLL(n < 256u * 1024u, "großes Stück in Sonys Speicher"); if (n > ms_n * FACH) return NULL;
    size_t k = n ? (n + FACH - 1) / FACH : 1; void *e = NULL;
    pthread_mutex_lock(&ms_m);
    for (size_t i = 0; i + k <= ms_n && !e; ) {
        size_t j = 0; while (j < k && !ms_lang[i + j]) j++;
        if (j == k) { for (size_t x = 0; x < k; x++) ms_lang[i + x] = SIZE_MAX; ms_lang[i] = k; ms_byte[i] = n; e = ms_ab + i * FACH; }
        else { i += j; while (i < ms_n && ms_lang[i]) i++; }
    }
    pthread_mutex_unlock(&ms_m);
    return e;
}
/* wie auf der PS5 am 27.12.: ein Stück, das Sonys Verwaltung selbst vom System holt - außerhalb des festen Bereichs. Es darf nur an sie zurück */
static void *aussen[64]; static int aussen_z, aussen_mal;
static void *ms_aussen(size_t n) { for (int i = 0; i < 64; i++) if (!aussen[i]) { aussen_mal++; return aussen[i] = malloc(n + 1); } return NULL; }
void *sceLibcMspaceMalloc(void *m, size_t n) { (void)m; ALLEIN(); void *p = n > 3000 && ++aussen_z % 97 == 0 ? ms_aussen(n) : ms_hol(n); RAUS(); return p; }
static void ms_weg(void *p)
{
    for (int i = 0; i < 64; i++) if (aussen[i] == p) { aussen[i] = NULL; free(p); return; }
    SOLL((char *)p >= ms_ab && (char *)p < ms_ab + ms_n * FACH, "fremdes Stück an Sonys Speicher zurückgegeben");
    size_t i = (size_t)((char *)p - ms_ab) / FACH;
    pthread_mutex_lock(&ms_m);
    SOLL(ms_lang[i] && ms_lang[i] != SIZE_MAX && ((char *)p - ms_ab) % FACH == 0, "festes Stück doppelt oder falsch freigegeben");
    size_t k = ms_lang[i]; if (k && k != SIZE_MAX) for (size_t x = 0; x < k; x++) ms_lang[i + x] = 0;
    pthread_mutex_unlock(&ms_m);
}
void sceLibcMspaceFree(void *m, void *p) { (void)m; ALLEIN(); ms_weg(p); RAUS(); }
size_t sceLibcMspaceMallocUsableSize(const void *p) { return ms_byte[(size_t)((const char *)p - ms_ab) / FACH]; }
void *sceLibcMspaceCalloc(void *m, size_t a, size_t b) { (void)m; if (b && a > SIZE_MAX / b) return NULL; ALLEIN(); void *p = ms_hol(a * b); if (p) memset(p, 0, a * b); RAUS(); return p; }
int sceLibcMspacePosixMemalign(void *m, void **p, size_t a, size_t n) { (void)m; if (a > FACH) return ENOMEM; ALLEIN(); void *q = ms_hol(n); RAUS(); if (!q) return ENOMEM; *p = q; return 0; }

static unsigned char muster(size_t i, unsigned s) { return (unsigned char)(i * 31u + s * 7u + 5u); }
static void voll(unsigned char *p, size_t n, unsigned s) { for (size_t i = 0; i < n; i += i < 64 || i + 64 > n ? 1 : 61) p[i] = muster(i, s); if (n) p[n - 1] = muster(n - 1, s); }
static int stimmt(const unsigned char *p, size_t n, unsigned s) { for (size_t i = 0; i < n; i += i < 64 || i + 64 > n ? 1 : 61) if (p[i] != muster(i, s)) return 0; return !n || p[n - 1] == muster(n - 1, s); }

static void *faden(void *x)
{
    unsigned s = (unsigned)(uintptr_t)x * 7919u + 1u; enum { N = 24 }; unsigned char *p[N] = { 0 }; size_t n[N] = { 0 }; unsigned k[N] = { 0 };
    for (int r = 0; r < 20000; r++) {
        s = s * 1103515245u + 12345u; int i = (int)((s >> 16) % N); size_t g = (s >> 8) % 7 == 0 ? 60000 + (s >> 12) % 200000 : (s >> 12) % 9000;
        if (p[i] && !stimmt(p[i], n[i], k[i])) { SOLL(0, "Inhalt verändert"); break; }
        switch ((s >> 4) % 4) {
        case 0: __wrap_free(p[i]); p[i] = __wrap_malloc(g); n[i] = g; break;
        case 1: __wrap_free(p[i]); p[i] = __wrap_calloc(1, g); n[i] = g; if (p[i]) for (size_t q = 0; q < g; q += 17) if (p[i][q]) { SOLL(0, "calloc nicht genullt"); break; } break;
        case 2: { unsigned char *q = __wrap_realloc(p[i], g ? g : 1); if (!g) g = 1;
                  if (q) { if (p[i]) SOLL(stimmt(q, 0, k[i]) && (n[i] == 0 || q[0] == muster(0, k[i])), "realloc verlor den Anfang"); p[i] = q; n[i] = g; } else continue; break; }
        default: __wrap_free(p[i]); p[i] = NULL; n[i] = 0; break;
        }
        k[i] = s >> 20; if (p[i]) voll(p[i], n[i], k[i]); else n[i] = 0;
    }
    for (int i = 0; i < N; i++) __wrap_free(p[i]);
    return NULL;
}

static atomic_int los; static void *erste[8];
static void *zuerst(void *x) { while (!atomic_load(&los)) { } erste[(uintptr_t)x] = __wrap_malloc(100 + (uintptr_t)x); return NULL; }
static int ohne_festen(void)
{
    char z[300]; ms_nein = 3; int vorher;
    unsigned char *k = __wrap_malloc(1000); SOLL(k && atomic_load(&real_mal) == 1, "ohne festen: kleines Stück vom normalen Speicher"); voll(k, 1000, 3);
    app_heap_text(z, sizeof z); SOLL(strstr(z, "KEIN fester Speicher"), z);
    vorher = atomic_load(&real_mal);
    size_t g = (size_t)1920 * 1080 * 4; unsigned char *a = __wrap_malloc(g), *b = __wrap_calloc(1, g); void *m = NULL; SOLL(a && b && __wrap_posix_memalign(&m, 256, g) == 0 && m, "ohne festen: groß");
    voll(a, g, 4); for (size_t i = 0; i < g; i += 997) if (b[i]) { SOLL(0, "calloc groß nicht genullt"); break; }
    a = __wrap_realloc(a, g * 2); SOLL(a && stimmt(a, 64, 4), "ohne festen: realloc groß"); __wrap_free(a); __wrap_free(b); __wrap_free(m);
    SOLL(atomic_load(&real_mal) == vorher, "ohne festen: ein großes Stück ging über den normalen Speicher");
    k = __wrap_realloc(k, 5000000); SOLL(k && stimmt(k, 64, 3) && k[999] == muster(999, 3), "ohne festen: klein wächst zu groß");
    k = __wrap_realloc(k, 10); SOLL(k && stimmt(k, 9, 3), "ohne festen: groß wird klein"); __wrap_free(k);
    app_heap_text(z, sizeof z); printf("%s\n", z);
    printf("Speicher der Grafikchip-App ohne festen Speicher: %d Fehler\n", atomic_load(&fehler));
    return atomic_load(&fehler) != 0;
}
int main(int n, char **arg)
{
    char z[300];
    if (n > 1 && !strcmp(arg[1], "ohne")) return ohne_festen();
    if (n > 1 && !strcmp(arg[1], "kleiner")) ms_nein = 2;
    /* 0. acht Fäden fordern gleichzeitig das allererste Stück an: keins darf vom normalen Speicher kommen */
    { pthread_t t[8]; for (uintptr_t i = 0; i < 8; i++) pthread_create(&t[i], NULL, zuerst, (void *)i); atomic_store(&los, 1);
      for (int i = 0; i < 8; i++) { pthread_join(t[i], NULL); SOLL(erste[i] != NULL, "erstes Stück"); __wrap_free(erste[i]); } SOLL(atomic_load(&real_mal) == 0, "erstes Stück vom normalen Speicher"); }
    app_heap_text(z, sizeof z); SOLL(strstr(z, n > 1 ? "von 0)" : "von 1)"), z);   /* halbe Größe: 0,5 MB */
    /* 1. das Spielbild: 8 MB passen nicht in den festen Speicher (hier 1 MB) */
    size_t g = (size_t)1920 * 1080 * 4; unsigned char *a = __wrap_malloc(g);
    SOLL(a, "8 MB nicht bekommen"); if (a) { voll(a, g, 1); SOLL(stimmt(a, g, 1), "8 MB: Inhalt"); SOLL(__wrap_malloc_usable_size(a) == g, "8 MB: Größe"); }
    app_heap_text(z, sizeof z); SOLL(strstr(z, "vom System 1 mal, jetzt 7 MB in 1 Stücken"), z);
    __wrap_free(a); app_heap_text(z, sizeof z); SOLL(strstr(z, "vom System 1 mal, jetzt 0 MB in 0 Stücken"), z);
    /* 2. wachsende Antwort wie az_http: 64 KB, dann immer doppelt, über die Grenze des festen Speichers hinweg - und wieder klein */
    size_t c = 65536; unsigned char *b = __wrap_malloc(c + 1); voll(b, c, 2);
    while (c < (8u << 20)) { unsigned char alt[64]; memcpy(alt, b, 64); unsigned char ende = b[c - 1]; unsigned char *n = __wrap_realloc(b, c * 2 + 1);
        SOLL(n, "realloc größer"); if (!n) return 1; SOLL(!memcmp(n, alt, 64) && n[c - 1] == ende, "realloc: Inhalt"); b = n; c *= 2; voll(b, c, 2); }
    b = __wrap_realloc(b, 100); SOLL(b && b[0] == muster(0, 2) && b[50] == muster(50, 2), "realloc kleiner"); __wrap_free(b);
    /* 2b. genau an der Grenze (256 KB): darunter fester Speicher, ab dort System; calloc mit krummen Größen */
    { size_t G = 256u * 1024u; char v0[300], v1[300]; void *x = __wrap_malloc(G - 1); app_heap_text(v0, sizeof v0); void *y = __wrap_malloc(G); app_heap_text(v1, sizeof v1);
      SOLL(x && y && strcmp(v0, v1), "Grenze 256 KB"); __wrap_free(x); __wrap_free(y); x = __wrap_calloc(1, G); y = __wrap_calloc(G / 3 + 1, 3); void *w = __wrap_calloc(G / 3 - 1, 3);
      SOLL(x && y && w, "calloc an der Grenze"); __wrap_free(x); __wrap_free(y); __wrap_free(w); }
    /* 3. Grenzen: Überlauf, 0 Byte, NULL, ausgerichtet */
    volatile size_t riesig = SIZE_MAX; SOLL(!__wrap_calloc(riesig / 2, 3), "Überlauf in calloc"); SOLL(!__wrap_malloc(riesig - 5), "riesig");
    __wrap_free(NULL); void *n0 = __wrap_malloc(0); __wrap_free(n0); void *r0 = __wrap_realloc(NULL, 10); SOLL(r0, "realloc(NULL)"); SOLL(!__wrap_realloc(r0, 0), "realloc(p,0)");
    void *m = NULL; SOLL(__wrap_posix_memalign(&m, 4096, 3u << 20) == 0 && m && ((uintptr_t)m & 4095) == 0, "ausgerichtet"); __wrap_free(m);
    for (size_t au = 16384; au <= 2u << 20; au *= 2) { m = NULL; SOLL(__wrap_posix_memalign(&m, au, 500000) == 0 && m && ((uintptr_t)m & (au - 1)) == 0, "große Ausrichtung"); if (m) { voll(m, 500000, 9); SOLL(stimmt(m, 500000, 9), "große Ausrichtung: Inhalt"); } __wrap_free(m); }
    /* 4. Verzeichnis voll (4096): lieber NULL als ein Stück, das niemand zurückgeben kann; danach geht wieder alles */
    static void *v[4200]; int hat = 0; for (int i = 0; i < 4200; i++) { v[i] = __wrap_malloc(2u << 20); hat += v[i] != NULL; }
    SOLL(hat == 4096, "Verzeichnis: genau 4096"); for (int i = 0; i < 4200; i++) __wrap_free(v[i]);
    m = __wrap_malloc(2u << 20); SOLL(m, "nach vollem Verzeichnis"); __wrap_free(m);
    /* 5. viele Fäden durcheinander */
    pthread_t t[6]; for (uintptr_t i = 0; i < 6; i++) pthread_create(&t[i], NULL, faden, (void *)i); for (int i = 0; i < 6; i++) pthread_join(t[i], NULL);
    app_heap_text(z, sizeof z); printf("%s\n", z); SOLL(strstr(z, "jetzt 0 MB in 0 Stücken"), "Ausweichspeicher nicht vollständig zurückgegeben");
    SOLL(aussen_mal > 100, "der Fall außerhalb kam nicht vor"); for (int i = 0; i < 64; i++) SOLL(!aussen[i], "Stück außerhalb nicht zurückgegeben");
    size_t rest = 0; for (size_t i = 0; i < ms_n; i++) rest += ms_lang[i] != 0; SOLL(rest == 0, "fester Speicher nicht vollständig zurückgegeben");
    SOLL(atomic_load(&real_mal) == 0, "der normale Speicher wurde benutzt");
    printf("Speicher der Grafikchip-App: %d Fehler\n", atomic_load(&fehler));
    return atomic_load(&fehler) != 0;
}
