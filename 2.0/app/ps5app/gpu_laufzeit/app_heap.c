// ps5-homebrew-ui - Process-lifetime heap for the OpenGL runtime.
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Adapted from ps5-opengl native-app/app_heap.c. tools/build.sh links with
// --wrap for the malloc family whenever this file exists, routing allocations
// into a fixed 128 MiB sceLibcMspace that is never unmapped.

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
void *__wrap_malloc(size_t size);               /* PS5 Cleanup 2.0: weiter unten (Ausweichen auf normalen Speicher) */
void *__wrap_calloc(size_t count, size_t size);
void __wrap_free(void *address);

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *address, size_t size);
void __real_free(void *address);
int __real_posix_memalign(void **address, size_t alignment, size_t size);
size_t __real_malloc_usable_size(const void *address);

void *sceLibcMspaceCreate(const char *name, void *base, size_t size, unsigned flags);
void *sceLibcMspaceMalloc(void *mspace, size_t size);
void *sceLibcMspaceCalloc(void *mspace, size_t count, size_t size);
void sceLibcMspaceFree(void *mspace, void *address);
int sceLibcMspacePosixMemalign(void *mspace, void **address, size_t alignment, size_t size);
size_t sceLibcMspaceMallocUsableSize(const void *address);

/* Fixed, process-lifetime heap: do not unmap underneath late C++ destructors. */
#ifndef HUI_HEAP_SIZE   /* test/kern/test_app_heap.c baut mit 1 MB */
#define HUI_HEAP_SIZE (128u * 1024u * 1024u)
#endif

static atomic_int hui_heap_state;
static void *hui_heap_base;
static void *hui_heap_mspace;
static size_t hui_heap_size;   /* PS5 Cleanup 2.0: was es wirklich geworden ist (hui_heap_ready) */
/* Owned-heap usable bytes only; relaxed counters are observations, not fences. */
static atomic_size_t hui_heap_live_bytes, hui_heap_peak_bytes, hui_heap_blocks;
static atomic_size_t hui_heap_failures;

static void hui_heap_resize_stats(size_t before, size_t after)
{
    size_t live = after >= before ? atomic_fetch_add_explicit(&hui_heap_live_bytes, after - before,
                                                              memory_order_relaxed) +
                                        after - before
                                  : atomic_fetch_sub_explicit(&hui_heap_live_bytes, before - after,
                                                              memory_order_relaxed) -
                                        (before - after);
    size_t peak = atomic_load_explicit(&hui_heap_peak_bytes, memory_order_relaxed);
    while (live > peak &&
           !atomic_compare_exchange_weak_explicit(&hui_heap_peak_bytes, &peak, live,
                                                  memory_order_relaxed, memory_order_relaxed))
    {
    }
}

static void *hui_heap_record_allocation(void *address, int nonzero)
{
    if (address)
    {
        hui_heap_resize_stats(0, sceLibcMspaceMallocUsableSize(address));
        atomic_fetch_add_explicit(&hui_heap_blocks, 1, memory_order_relaxed);
    }
    else if (nonzero)
    {
        atomic_fetch_add_explicit(&hui_heap_failures, 1, memory_order_relaxed);
    }
    return address;
}

static int hui_heap_ready(void)
{
    int state = atomic_load_explicit(&hui_heap_state, memory_order_acquire);
    if (state == 2)
        return 1;
    while (state == 1)   /* PS5 Cleanup 2.0: ein anderer Faden richtet ihn gerade ein - warten statt ein Stück vom normalen Speicher zu nehmen */
    {
        sched_yield();
        state = atomic_load_explicit(&hui_heap_state, memory_order_acquire);
    }
    if (state == 2)
        return 1;
    if (state != 0)
        return 0;

    int expected = 0;
    if (!atomic_compare_exchange_strong_explicit(&hui_heap_state, &expected, 1,
                                                 memory_order_acq_rel, memory_order_acquire))
        return hui_heap_ready();

    /* PS5 Cleanup 2.0 (Prüfung 754, P3-3): gibt es die 128 MB nicht am Stück, mit 96 und 64 MB versuchen, bevor es ganz ohne gehen muss */
    for (size_t size = HUI_HEAP_SIZE; size >= HUI_HEAP_SIZE / 2u; size -= HUI_HEAP_SIZE / 4u)
    {
        void *base = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (base == MAP_FAILED)
            continue;
        void *mspace = sceLibcMspaceCreate("ps5-homebrew-ui", base, size, 0);
        if (mspace == NULL)
        {
            munmap(base, size);
            continue;
        }
        hui_heap_base = base;
        hui_heap_mspace = mspace;
        hui_heap_size = size;
        atomic_store_explicit(&hui_heap_state, 2, memory_order_release);
        return 1;
    }
    atomic_store_explicit(&hui_heap_state, -1, memory_order_release);
    return 0;
}

static int hui_heap_owns(const void *address)
{
    /* Acquire publication before reading non-atomic heap metadata. */
    if (atomic_load_explicit(&hui_heap_state, memory_order_acquire) != 2)
        return 0;
    uintptr_t value = (uintptr_t)address;
    uintptr_t base = (uintptr_t)hui_heap_base;
    return value >= base && value - base < hui_heap_size;
}

/* PS5 Cleanup 2.0: alle Aufrufe in Sonys Speicher nacheinander - ob er bei gleichzeitigem Holen und Zurückgeben aus mehreren Fäden (Zeichnen,
 * Spielbild, Kachelbilder) wirklich selbst sperrt, ist nicht belegt; die Sperre kostet fast nichts */
static pthread_mutex_t hui_sperre = PTHREAD_MUTEX_INITIALIZER;
static atomic_size_t hui_fremd;   /* so oft lag ein Stück von Sony außerhalb des festen Bereichs */
static void *ms_pruefen(void *p)   /* unter der Sperre: nur Stücke im eigenen Bereich weitergeben */
{
    if (p == NULL || hui_heap_owns(p))
        return p;
    atomic_fetch_add_explicit(&hui_fremd, 1, memory_order_relaxed);
    sceLibcMspaceFree(hui_heap_mspace, p);
    return NULL;
}
static void *ms_malloc(size_t size)
{
    pthread_mutex_lock(&hui_sperre);
    void *p = ms_pruefen(sceLibcMspaceMalloc(hui_heap_mspace, size));
    pthread_mutex_unlock(&hui_sperre);
    return p;
}
static void *ms_calloc(size_t count, size_t size)
{
    pthread_mutex_lock(&hui_sperre);
    void *p = ms_pruefen(sceLibcMspaceCalloc(hui_heap_mspace, count, size));
    pthread_mutex_unlock(&hui_sperre);
    return p;
}
static void *ms_realloc(void *address, size_t size)   /* passt es noch hinein, bleibt es liegen; sonst holen und kopieren (nicht Sonys realloc: ein
                                                          * Umzug nach außerhalb ließe sich nicht zurücknehmen) */
{
    size_t before = sceLibcMspaceMallocUsableSize(address);
    if (size <= before && size >= before / 2)
        return address;
    pthread_mutex_lock(&hui_sperre);
    void *p = ms_pruefen(sceLibcMspaceMalloc(hui_heap_mspace, size));
    if (p)
    {
        memcpy(p, address, before < size ? before : size);
        sceLibcMspaceFree(hui_heap_mspace, address);
    }
    pthread_mutex_unlock(&hui_sperre);
    return p;
}
static void ms_free(void *address)
{
    pthread_mutex_lock(&hui_sperre);
    sceLibcMspaceFree(hui_heap_mspace, address);
    pthread_mutex_unlock(&hui_sperre);
}

/* PS5 Cleanup 2.0 (27.12.2026, F-020, sechs Abstürze der App auf der .43, "abort is called" in free): immer beim Zurückgeben des großen Spielbilds
 * (8 MB), nie bei einem kleinen Stück. Um 10:45:24 kam es nachweislich nicht vom Ausweichen ("Ausweichen 0 mal"), sondern aus Sonys Verwaltung
 * (sceLibcMspaceMalloc). Naheliegend (Prüfung 755, nicht bewiesen): sie holt sehr große Stücke selbst vom System - außerhalb der 128 MB (Zeiger
 * 0x23d200020, 0x20 hinter einer 2-MB-Grenze). Dann hielt __wrap_free es für fremd und gab es an den normalen Speicher, der daraufhin abbricht.
 * Darum: (1) jedes Stück ab AUSW_AB holt sich die App selbst vom System (mmap) und gibt es selbst zurück, wie 1.9 bei großen Flächen
 * (ps5app_sdl.c) - Kopf vor dem Stück, Verzeichnis der Adressen; (2) liefert Sony trotzdem etwas außerhalb des Bereichs, geht es sofort dorthin
 * zurück und der eigene Weg gilt (hui_fremd, steht im Protokoll). Derselbe Weg gilt für alles, was nicht mehr hineinpasst. Nur ohne festen
 * Speicher (Zustand -1, kam nie vor) nimmt sie für kleine Stücke den normalen Speicher, wie 1.9 es für alles tut. */
#define AUSW_N 4096                /* Prüfung 754 (P3-4): 256 reichten nur für große Stücke */
#define AUSW_AB (256u * 1024u)
#ifndef AUSW_SEITE
#define AUSW_SEITE 16384u          /* Seitengröße der PS5; test/kern/test_app_heap.c prüft auch 4096 */
#endif
typedef struct { size_t size, ganz; void *base; size_t frei; } ausw_kopf;   /* 32 Byte, direkt vor dem Stück */
static _Atomic(uintptr_t) ausw_platz[AUSW_N];
static atomic_size_t ausw_jetzt, ausw_mal, ausw_nichts, ausw_stueck;

static int ausw_stelle(const void *address)
{
    if (address == NULL || ((uintptr_t)address & (AUSW_SEITE - 1)) != 0 || atomic_load_explicit(&ausw_stueck, memory_order_acquire) == 0)
        return -1;
    size_t ab = ((uintptr_t)address / AUSW_SEITE) % AUSW_N;   /* meist gleich der erste Platz */
    for (size_t i = 0; i < AUSW_N; i++)
        if (atomic_load_explicit(&ausw_platz[(ab + i) % AUSW_N], memory_order_acquire) == (uintptr_t)address)
            return (int)((ab + i) % AUSW_N);
    return -1;
}

static ausw_kopf *ausw_vor(const void *address) { return (ausw_kopf *)((uintptr_t)address - sizeof(ausw_kopf)); }
static size_t ausw_groesse(const void *address) { return ausw_vor(address)->size; }

static void *ausw_holen_aus(size_t size, size_t ausrichtung)
{
    if (ausrichtung < AUSW_SEITE)
        ausrichtung = AUSW_SEITE;
    if ((ausrichtung & (ausrichtung - 1)) != 0 || ausrichtung > (size_t)1 << 30 || size > SIZE_MAX - 2u * AUSW_SEITE - ausrichtung)
        return NULL;
    /* eine Seite für den Kopf und eine, falls das System das Stück nicht auf einer Seitengrenze der PS5 beginnen lässt */
    size_t ganz = AUSW_SEITE + ausrichtung + ((size + AUSW_SEITE - 1) & ~(size_t)(AUSW_SEITE - 1));
    char *base = mmap(NULL, ganz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (base == MAP_FAILED)
    {
        atomic_fetch_add_explicit(&ausw_nichts, 1, memory_order_relaxed);
        return NULL;
    }
    uintptr_t address = ((uintptr_t)base + sizeof(ausw_kopf) + ausrichtung - 1) & ~(uintptr_t)(ausrichtung - 1);
    *ausw_vor((void *)address) = (ausw_kopf){ size, ganz, base, 0 };
    atomic_fetch_add_explicit(&ausw_stueck, 1, memory_order_acq_rel);
    size_t ab = (address / AUSW_SEITE) % AUSW_N;
    for (size_t i = 0; i < AUSW_N; i++)
    {
        uintptr_t leer = 0;
        if (atomic_compare_exchange_strong_explicit(&ausw_platz[(ab + i) % AUSW_N], &leer, address, memory_order_acq_rel, memory_order_relaxed))
        {
            atomic_fetch_add_explicit(&ausw_jetzt, ganz, memory_order_relaxed);
            atomic_fetch_add_explicit(&ausw_mal, 1, memory_order_relaxed);
            return (void *)address;
        }
    }
    atomic_fetch_sub_explicit(&ausw_stueck, 1, memory_order_acq_rel);
    munmap(base, ganz);   /* Verzeichnis voll: lieber "kein Speicher" als ein Stück, das niemand zurückgeben kann */
    atomic_fetch_add_explicit(&ausw_nichts, 1, memory_order_relaxed);
    return NULL;
}

static void *ausw_holen(size_t size) { return ausw_holen_aus(size, AUSW_SEITE); }

static int ausw_frei(void *address)   /* 1 = war von hier */
{
    int i = ausw_stelle(address);
    if (i < 0)
        return 0;
    ausw_kopf k = *ausw_vor(address);
    atomic_store_explicit(&ausw_platz[i], 0, memory_order_release);   /* erst austragen: danach kann das System die Adresse neu vergeben */
    atomic_fetch_sub_explicit(&ausw_stueck, 1, memory_order_acq_rel);
    atomic_fetch_sub_explicit(&ausw_jetzt, k.ganz, memory_order_relaxed);
    munmap(k.base, k.ganz);
    return 1;
}

/* fürs Protokoll (anzeige.h az_speicher_text) */
void app_heap_text(char *z, size_t n)
{
    if (atomic_load_explicit(&hui_heap_state, memory_order_acquire) == -1)
    {
        snprintf(z, n, "KEIN fester Speicher (normaler Speicher wie 1.9), große Stücke vom System %zu mal", atomic_load_explicit(&ausw_mal, memory_order_relaxed));
        return;
    }
    snprintf(z, n, "fester Speicher %zu MB (Spitze %zu MB von %zu), vom System %zu mal, jetzt %zu MB in %zu Stücken, ohne Erfolg %zu, außerhalb %zu, Bereich ab 0x%zx",
             atomic_load_explicit(&hui_heap_live_bytes, memory_order_relaxed) >> 20,
             atomic_load_explicit(&hui_heap_peak_bytes, memory_order_relaxed) >> 20, hui_heap_size >> 20,
             atomic_load_explicit(&ausw_mal, memory_order_relaxed), atomic_load_explicit(&ausw_jetzt, memory_order_relaxed) >> 20,
             atomic_load_explicit(&ausw_stueck, memory_order_relaxed), atomic_load_explicit(&ausw_nichts, memory_order_relaxed),
             atomic_load_explicit(&hui_fremd, memory_order_relaxed), (size_t)hui_heap_base);
}

static void *hui_malloc(size_t size)
{
    return hui_heap_ready()
               ? hui_heap_record_allocation(ms_malloc(size), size != 0)
               : size < AUSW_AB ? __real_malloc(size) : NULL;   /* PS5 Cleanup 2.0: NULL = __wrap_malloc holt es vom System */
}

static void *hui_calloc(size_t count, size_t size)
{
    return hui_heap_ready()
               ? hui_heap_record_allocation(ms_calloc(count, size),
                                            count != 0 && size != 0)
               : size == 0 || count < AUSW_AB / size ? __real_calloc(count, size) : NULL;
}

void *__wrap_realloc(void *address, size_t size)
{
    if (address == NULL)
        return __wrap_malloc(size);
    int ausw = ausw_stelle(address) >= 0;
    if (!ausw && !hui_heap_owns(address))
    {
        if (size < AUSW_AB)
            return __real_realloc(address, size);
        size_t alt = __real_malloc_usable_size(address);   /* wächst über die Grenze: vom System, das alte Stück zurück an den normalen Speicher */
        void *neu = ausw_holen(size);
        if (neu)
        {
            memcpy(neu, address, alt < size ? alt : size);
            __real_free(address);
        }
        return neu;
    }
    if (size == 0)
    {
        __wrap_free(address);
        return NULL;
    }
    size_t before = ausw ? ausw_groesse(address) : sceLibcMspaceMallocUsableSize(address);
    void *result = ausw || size >= AUSW_AB ? NULL : ms_realloc(address, size);
    if (result)
    {
        hui_heap_resize_stats(before, sceLibcMspaceMallocUsableSize(result));
        return result;
    }
    /* PS5 Cleanup 2.0: passt es dort nicht (mehr), an einen anderen Ort umziehen - das alte Stück gilt bis dahin weiter */
    if (!ausw && size < AUSW_AB)
        atomic_fetch_add_explicit(&hui_heap_failures, 1, memory_order_relaxed);
    result = __wrap_malloc(size);
    if (result)
    {
        memcpy(result, address, before < size ? before : size);
        __wrap_free(address);
    }
    return result;
}

void __wrap_free(void *address)
{
    if (hui_heap_owns(address))
    {
        hui_heap_resize_stats(sceLibcMspaceMallocUsableSize(address), 0);
        atomic_fetch_sub_explicit(&hui_heap_blocks, 1, memory_order_relaxed);
        ms_free(address);
    }
    else if (!ausw_frei(address))
    {
        __real_free(address);
    }
}

int __wrap_posix_memalign(void **address, size_t alignment, size_t size)
{
    if (!hui_heap_ready())
    {
        void *p = size >= AUSW_AB ? ausw_holen_aus(size, alignment) : NULL;   /* PS5 Cleanup 2.0 */
        if (p)
            *address = p;
        return p ? 0 : __real_posix_memalign(address, alignment, size);
    }
    if (size >= AUSW_AB)   /* PS5 Cleanup 2.0: große Stücke immer vom System */
    {
        void *g = ausw_holen_aus(size, alignment);
        if (g)
            *address = g;
        return g ? 0 : ENOMEM;
    }
    pthread_mutex_lock(&hui_sperre);
    int result = sceLibcMspacePosixMemalign(hui_heap_mspace, address, alignment, size);
    if (result == 0 && size != 0 && ms_pruefen(*address) == NULL)
        result = ENOMEM;
    pthread_mutex_unlock(&hui_sperre);
    if (result == 0)
        hui_heap_record_allocation(*address, size != 0);
    else if (result == ENOMEM)
    {
        atomic_fetch_add_explicit(&hui_heap_failures, 1, memory_order_relaxed);
        void *p = size ? ausw_holen_aus(size, alignment) : NULL;   /* PS5 Cleanup 2.0 */
        if (p)
        {
            *address = p;
            result = 0;
        }
    }
    return result;
}

size_t __wrap_malloc_usable_size(const void *address)
{
    return hui_heap_owns(address)         ? sceLibcMspaceMallocUsableSize(address)
           : ausw_stelle(address) >= 0 ? ausw_groesse(address)
                                       : __real_malloc_usable_size(address);
}

/* Diagnostics: current heap counters for logs and the diagnostics screen. */
void hui_heap_stats(size_t *live_bytes, size_t *peak_bytes, size_t *blocks, size_t *failures)
{
    if (live_bytes)
        *live_bytes = atomic_load_explicit(&hui_heap_live_bytes, memory_order_relaxed);
    if (peak_bytes)
        *peak_bytes = atomic_load_explicit(&hui_heap_peak_bytes, memory_order_relaxed);
    if (blocks)
        *blocks = atomic_load_explicit(&hui_heap_blocks, memory_order_relaxed);
    if (failures)
        *failures = atomic_load_explicit(&hui_heap_failures, memory_order_relaxed);
}

void *__wrap_malloc(size_t size)
{
    void *p = size >= AUSW_AB ? NULL : hui_malloc(size);   /* große Stücke immer vom System */
    return p || size == 0 ? p : ausw_holen(size);   /* PS5 Cleanup 2.0: Ausweichen, siehe ausw_holen */
}

void *__wrap_calloc(size_t count, size_t size)
{
    void *p = size && count >= AUSW_AB / size + (AUSW_AB % size != 0) ? NULL : hui_calloc(count, size);   /* große Stücke immer vom System */
    if (p || !count || !size || count > SIZE_MAX / size)
        return p;
    return ausw_holen(count * size);   /* PS5 Cleanup 2.0: Ausweichen, siehe ausw_holen (mmap liefert genullten Speicher) */
}
