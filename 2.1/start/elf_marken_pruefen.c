/* PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 * elf_marken_pruefen.c - nur am PC, beim Bau (NEU 29.12.2026): erkennen die Leser im Programm die fertige Startdatei? Benutzt werden genau ihre
 * Funktionen (app/version_vgl.h, app/upd_suche.c) - "Update holen", die ELF in der App und "nie eine ältere ELF schicken" hängen daran, auch in den
 * veröffentlichten Fassungen seit 1.3.
 *   elf_marken_pruefen <elf> <hintergrund.elf> <version> <kennung> <ordner nur mit der elf>    0 = alles erkannt */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../app/version_vgl.h"
#include "../app/upd_suche.h"
#include "../app/elf_teile.h"
#include "gepackt.h"
void kern_sha256(const void *d, size_t n, unsigned char out[32]) { gp_sha s; gp_sha_anfang(&s); gp_sha_dazu(&s, d, n); gp_sha_ende(&s, out); }
static char *lies(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) { printf("nicht lesbar: %s\n", p); exit(2); }
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f); char *b = malloc(*n + 1); if (!b || fread(b, 1, *n, f) != *n) exit(2);
    fclose(f); return b;
}
static const char *suche(const char *b, size_t n, const char *s, size_t l) { for (size_t i = 0; i + l <= n; i++) if (!memcmp(b + i, s, l)) return b + i; return NULL; }
int main(int c, char **v)
{
    if (c != 6 || !v[4][0]) return 2;
    size_t n, hn; char *e = lies(v[1], &n), *h = lies(v[2], &hn); static const char B[] = "PS5CLEANUP-BAU ";
    const char *b = h, *be = NULL;   /* der Text kann mehrfach vorkommen (Suchtext im Programm) - die Marke ist die mit Datum und Zeilenende */
    while (!be && (b = suche(b, hn - (size_t)(b - h), B, sizeof B - 1))) {
        const char *d = b + sizeof B - 1, *z = memchr(d, '\n', hn - (size_t)(d - h) < 40 ? hn - (size_t)(d - h) : 40);
        if (z && z - d == (long)sizeof "Dec 29 2026 08:55:49" - 1 && d[0] >= 'A' && d[0] <= 'Z') be = z; else b = d;
    }
    if (!be) { printf("   keine Bau-Marke im Hintergrund\n"); return 1; }
    char bau[80]; snprintf(bau, sizeof bau, "%.*s\n", (int)(be - b), b);   /* mit Zeilenende, wie BAU_MARKE */
    char ver[32], hver[32], p[1024] = ""; version_aus_daten(e, n, ver, sizeof ver); version_aus_daten(h, hn, hver, sizeof hver);
    const char *o[1] = { v[5] };
    const bool kennung = suche(e, n, v[4], strlen(v[4])) != NULL, version = !strcmp(ver, v[3]) && !strcmp(hver, v[3]), baum = suche(e, n, bau, strlen(bau)) != NULL;
    const int gefunden = upd_quelle_bau_suchen(o, 1, v[4], v[3], bau, p, sizeof p);
    const int teile = elf_teile_heil(e, n);
    printf("   Startdatei erkannt: Teile %d, Kennung %s, Version '%s' %s, Bau %s, Suche der App %s\n", teile, kennung ? "ja" : "NEIN", ver, version ? "ja" : "NEIN", baum ? "ja" : "NEIN", gefunden == 1 && p[0] ? "ja" : "NEIN");
    free(e); free(h); return teile == ELF_TEILE && kennung && version && baum && gefunden == 1 && p[0] ? 0 : 1;
}
