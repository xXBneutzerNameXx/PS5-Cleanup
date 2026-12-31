/* PS5 Cleanup 2.0 - große Speicherblöcke der App direkt vom System (aus app.c, unverändert ausgelagert am 27.12.2026, damit der PC-Test
 * test/kern/test_spielbild.c dieselben Wege prüft). Was gross_holen gibt, geht NUR über gross_frei zurück - nie über free(): der Zeiger
 * steht 32 Byte hinter dem Anfang, free() bricht damit auf der PS5 ab ("abort is called", F-020). */
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef struct { uint64_t marke, groesse, art, frei_; } gross_kopf;   /* 32 Byte, hält die 16-Byte-Ausrichtung */
#define GROSS_MARKE 0x50533543475253ull
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026, Foto "abort is called", RIP in a_hole -> kein_speicher): bei voller Konsole (329 Einträge) füllten
 * die Kachelbilder (je ~83 KB, bis zu 512 Stück) beim Blättern mit L2/R2 den kleinen normalen Speicher der App, bis nichts mehr ging. Ab 64 KB
 * kommen Blöcke deshalb jetzt vom System (mmap) - so bleibt der normale Speicher für die kleinen Dinge frei. */
#define GROSS_AB ((size_t)64 * 1024)
static size_t gross_mmap_bytes;   /* NEU 1.6: für den Speicherbericht der App-Anzeige */
static void *gross_holen(size_t n)
{
    size_t g = n + sizeof(gross_kopf); gross_kopf *k;
    if (n >= GROSS_AB) { void *p = mmap(NULL, g, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) return NULL; k = p; k->art = 1; __atomic_add_fetch(&gross_mmap_bytes, g, __ATOMIC_RELAXED); }
    else { k = malloc(g); if (!k) return NULL; k->art = 0; }
    k->marke = GROSS_MARKE; k->groesse = n; k->frei_ = 0;
    return k + 1;
}
static void gross_frei(void *p)
{
    if (!p) return;
    gross_kopf *k = (gross_kopf *)p - 1;
    if (k->art == 1) { __atomic_sub_fetch(&gross_mmap_bytes, k->groesse + sizeof(gross_kopf), __ATOMIC_RELAXED); munmap(k, k->groesse + sizeof(gross_kopf)); } else free(k);
}
static void *gross_neu(void *p, size_t n)
{
    if (!p) return gross_holen(n);
    gross_kopf *k = (gross_kopf *)p - 1;
    void *q = gross_holen(n); if (!q) return NULL;
    memcpy(q, p, k->groesse < n ? k->groesse : n); gross_frei(p); return q;
}
