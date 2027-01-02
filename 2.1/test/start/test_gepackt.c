/* PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE)
 * test_gepackt.c - NEU 29.12.2026: Auspacker der Startdatei (start/gepackt.c)
 *   gut <quelle> <gepackt>      ausgepackt Byte für Byte gleich
 *   kaputt <quelle> <gepackt> <anzahl>  zufällig verändert, abgeschnitten, verlängert: NULL oder genau die Quelle - nie etwas anderes, nie ein Absturz
 *   eng <gepackt>               zu wenig Speicher: NULL, Grund 1
 *   laengen <datei>             Prüfsumme der ersten 0 bis 200 Byte (verglichen mit Python) - alle Grenzen beim Auffüllen
 *   teile <gepackt> <gepackt> <gepackt>   von außen gezählt (app/elf_teile.h): drei Teile in einer Datei, mit Störungen dazwischen */
#include "../../start/gepackt.h"
#include "../../app/elf_teile.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
static unsigned char *lies(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) { printf("FAIL nicht lesbar: %s\n", p); exit(2); }
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f);
    unsigned char *b = malloc(*n + 1); size_t r = fread(b, 1, *n, f); fclose(f); if (r != *n) exit(2);
    return b;
}
void kern_sha256(const void *d, size_t n, unsigned char out[32]) { gp_sha s; gp_sha_anfang(&s); gp_sha_dazu(&s, d, n); gp_sha_ende(&s, out); }
static uint64_t Z = 88172645463325252ull;
static uint32_t zuf(void) { Z ^= Z << 13; Z ^= Z >> 7; Z ^= Z << 17; return (uint32_t)(Z >> 16); }
int main(int c, char **v)
{
    if (c == 4 && !strcmp(v[1], "gut")) {
        size_t qn, gn, an = 0; int gr = 9; unsigned char *q = lies(v[2], &qn), *g = lies(v[3], &gn), *a = gp_auspacken(g, gn, &an, &gr);
        const int ok = a && an == qn && gr == 0 && gp_groesse(g, gn) == qn && gp_heil(g, gn) && !memcmp(a, q, qn);
        /* Prüfsumme stückweise in ungleichen Stücken = die im Kopf */
        gp_sha s; unsigned char h[32]; gp_sha_anfang(&s); for (size_t o = 0; o < qn; ) { size_t k = zuf() % 200; if (k > qn - o) k = qn - o; gp_sha_dazu(&s, q + o, k); o += k; } gp_sha_ende(&s, h);
        if (!gp_summe(g, gn) || memcmp(h, gp_summe(g, gn), 32)) { printf("FAIL Prüfsumme stückweise: %s\n", v[2]); return 1; }
        printf("%s %s: %zu -> %zu Byte\n", ok ? "OK  " : "FAIL", v[2], gn, qn); free(a); free(q); free(g); return !ok;
    }
    if (c == 5 && !strcmp(v[1], "kaputt")) {
        size_t qn, gn; unsigned char *q = lies(v[2], &qn), *g = lies(v[3], &gn); const int n = atoi(v[4]); int ab = 0, gleich = 0, falsch = 0;
        for (int i = 0; i < n; i++) {
            size_t m = gn; const int art = i % 6;
            if (art == 1) m = zuf() % gn;                                   /* abgeschnitten */
            unsigned char *k = malloc(m ? m : 1); memcpy(k, g, m);            /* genau so groß: ein Lesen dahinter fällt auf */
            if (art == 0) k[GP_KOPF + zuf() % (m - GP_KOPF)] ^= (unsigned char)(1u << zuf() % 8);
            if (art == 2) k[zuf() % GP_KOPF] ^= (unsigned char)(1 + zuf() % 255);   /* Kopf: Marke, Größe, Eigenschaften, Prüfsumme */
            if (art == 3) for (int j = 0; j < 20; j++) k[GP_KOPF + zuf() % (m - GP_KOPF)] = (unsigned char)zuf();
            if (art == 4) { const size_t s = GP_KOPF + 5 + zuf() % (m - GP_KOPF - 5); for (size_t j = s; j < m; j++) k[j] = (unsigned char)zuf(); }
            if (art == 5) { memset(k + 48, 0, 8); const uint32_t w = 1 + zuf() % (uint32_t)(2 * qn); memcpy(k + 48, &w, 4); }   /* andere Größe */
            size_t an = 7; int gr = 9; unsigned char *a = gp_auspacken(k, m, &an, &gr);
            if (!a) { ab++; if (an != 0 || (gr != 1 && gr != 2)) falsch++; }
            else if (an == qn && !memcmp(a, q, qn)) gleich++; else falsch++;
            if (gp_heil(k, m) != (m == gn && !memcmp(k, g, gn))) falsch++;   /* jede Veränderung fällt schon ohne Auspacken auf */
            free(a); free(k);
        }
        printf("%s %d veränderte Dateien: %d abgelehnt, %d trotzdem genau die Quelle, %d falsch\n", falsch == 0 && ab > n * 9 / 10 ? "OK  " : "FAIL", n, ab, gleich, falsch);
        free(q); free(g); return falsch != 0 || ab <= n * 9 / 10;
    }
    if (c == 3 && !strcmp(v[1], "laengen")) {
        size_t n; unsigned char *q = lies(v[2], &n), h[32];
        for (size_t l = 0; l <= 200 && l <= n; l++) { kern_sha256(q, l, h); for (int i = 0; i < 32; i++) printf("%02x", h[i]); printf("\n"); }
        free(q); return 0;
    }
    if (c == 5 && !strcmp(v[1], "teile")) {
        size_t n = 0, s[3], l[3]; unsigned char *e = malloc(256 << 20); int f = 0;
        for (int i = 0; i < 3; i++) { size_t m; unsigned char *g = lies(v[2 + i], &m); memcpy(e + n, "PS5CGP1\nrest", 13); n += 13; s[i] = n; l[i] = m; memcpy(e + n, g, m); n += m; free(g); }
        memcpy(e + n, "PS5CGP1\n", 8); n += 8;   /* Marke ganz am Ende, ohne Platz für einen Kopf */
        unsigned char *k = malloc(n); memcpy(k, e, n); free(e);
        if (elf_teile_heil((char *)k, n) != ELF_TEILE) f++;
        for (int i = 0; i < 300; i++) { const int t = i % 3; const size_t o = s[t] + (i % 2 ? zuf() % GP_KOPF : zuf() % l[t]); k[o] ^= 0x10; if (elf_teile_heil((char *)k, n) != ELF_TEILE - 1) f++; k[o] ^= 0x10; }
        for (int i = 0; i < 60; i++) { const size_t m = s[2] + zuf() % l[2]; unsigned char *x = malloc(m); memcpy(x, k, m); if (elf_teile_heil((char *)x, m) != ELF_TEILE - 1) f++; free(x); }   /* abgeschnitten */
        printf("%s von außen gezählt: drei heile Teile, jede Veränderung und jedes Abschneiden fällt auf (%d Fehler)\n", f ? "FAIL" : "OK  ", f); free(k); return f != 0;
    }
    if (c == 3 && !strcmp(v[1], "eng")) {
        size_t gn; unsigned char *g = lies(v[2], &gn); struct rlimit r = { gn + (8u << 20), gn + (8u << 20) }; setrlimit(RLIMIT_AS, &r);
        size_t an = 7; int gr = 9; unsigned char *a = gp_auspacken(g, gn, &an, &gr);
        printf("%s zu wenig Speicher: Grund %d\n", !a && gr == 1 && an == 0 ? "OK  " : "FAIL", gr); return a || gr != 1;
    }
    return 2;
}
