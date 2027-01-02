/* PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 * gepackt_pruefen.c - nur am PC, beim Bau: packt <gepackt> mit start/gepackt.c aus und vergleicht Byte für Byte mit <quelle>. 0 = gleich */
#include "gepackt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned char *lies(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f);
    unsigned char *b = malloc(*n + 1); size_t r = b ? fread(b, 1, *n, f) : 0; fclose(f);
    if (r != *n) { free(b); return NULL; }
    return b;
}
int main(int c, char **v)
{
    if (c != 3) return 2;
    size_t qn = 0, gn = 0, an = 0; int grund = 0; unsigned char *q = lies(v[1], &qn), *g = lies(v[2], &gn);
    if (!q || !g) { printf("nicht lesbar\n"); return 2; }
    clock_t t = clock(); unsigned char *a = gp_auspacken(g, gn, &an, &grund); double s = (double)(clock() - t) / CLOCKS_PER_SEC;
    int ok = a && an == qn && gp_groesse(g, gn) == qn && gp_heil(g, gn) && !memcmp(a, q, qn);
    printf("%s ausgepackt: %zu -> %zu Byte in %.2f s, %s\n", v[2], gn, an, s, ok ? "Byte für Byte gleich" : "UNGLEICH");
    free(a); free(q); free(g); return ok ? 0 : 1;
}
