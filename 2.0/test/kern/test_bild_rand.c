/* PS5 Cleanup - Test bild_verkleinert_wh (F-051, 30.12.2026; Prüfung 784 P3-2): ein Bild kommt ganz und unverzerrt in seine Fläche, der Rest ist Rand
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 * Vier Ecken in vier Farben: nichts abgeschnitten, nichts gespiegelt (Prüfung 785 P3-4).
 * Die Funktion holt lauf_anzeige.sh aus app/teile/zeichnen.c (bild_rand_fkt.h). Gebaut mit AddressSanitizer: das Bild liegt genau passend im Speicher. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define F_KARTE2 0x16202Eu
static SDL_Surface *ziel;
#include "bild_rand_fkt.h"
static int fehler = 0;
static void pruefe(int w, int h, int ow, int oh, int bw, int bh)   /* bw x bh: so groß muss das Bild in der Fläche sein */
{
    size_t n = (size_t)w * (size_t)h * 4; unsigned char *px = malloc(n); memset(px, 255, n);
    SDL_Surface *s = bild_verkleinert_wh(px, w, h, ow, oh); free(px);
    int x0 = ow, x1 = -1, y0 = oh, y1 = -1, rand = 0, anders = 0;
    for (int y = 0; s && y < oh; y++) for (int x = 0; x < ow; x++) {
        Uint8 r, g, b, a; SDL_GetRGBA(((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x], s->format, &r, &g, &b, &a);
        if (r == 255 && g == 255 && b == 255) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        else if (r == 0x0D && g == 0x11 && b == 0x19) rand++; else anders++;
    }
    int gw = x1 - x0 + 1, gh = y1 - y0 + 1, li = x0, re = ow - 1 - x1, ob = y0, un = oh - 1 - y1;
    int ok = s && !anders && gw == bw && gh == bh && rand == ow * oh - bw * bh && abs(li - re) <= 1 && abs(ob - un) <= 1;
    printf("%s F-051: %d x %d auf %d x %d -> Bild %d x %d in der Mitte, Rest Rand\n", ok ? "OK  " : "FAIL", w, h, ow, oh, gw, gh);
    if (!ok) fehler++;
    if (s) SDL_FreeSurface(s);
}
int main(void)
{
    ziel = SDL_CreateRGBSurfaceWithFormat(0, 8, 8, 32, SDL_PIXELFORMAT_ARGB8888);
    pruefe(512, 512, 128, 128, 128, 128);      /* quadratisch: füllt alles */
    pruefe(320, 176, 128, 128, 128, 70);       /* PS4-Trophäen-Liste */
    pruefe(1920, 1080, 48, 48, 48, 27);        /* Spielstand */
    pruefe(228, 128, 76, 76, 76, 42);
    pruefe(1080, 1920, 48, 48, 27, 48);        /* hochkant */
    pruefe(1920, 1080, 222, 125, 222, 125);    /* Aufnahme im 16:9-Raster: kein Rand */
    pruefe(1, 4096, 48, 48, 1, 48);
    pruefe(4096, 1, 48, 48, 48, 1);
    pruefe(1, 1, 48, 48, 48, 48);              /* vergrößern */
    static const unsigned char F[4][4] = { { 255, 0, 0, 255 }, { 0, 255, 0, 255 }, { 0, 0, 255, 255 }, { 255, 255, 0, 255 } };
    unsigned char *px = malloc(320 * 176 * 4);
    for (int y = 0; y < 176; y++) for (int x = 0; x < 320; x++) memcpy(px + (y * 320 + x) * 4, F[(y >= 88) * 2 + (x >= 160)], 4);
    SDL_Surface *s = bild_verkleinert_wh(px, 320, 176, 128, 128); free(px); int ok = s != NULL;
    static const int P[8][3] = { { 0, 29, 0 }, { 127, 29, 1 }, { 0, 98, 2 }, { 127, 98, 3 }, { 62, 62, 0 }, { 65, 62, 1 }, { 62, 65, 2 }, { 65, 65, 3 } };   /* Ecken und Mitte des Bilds (Zeilen 29 bis 98) */
    for (int i = 0; s && i < 8; i++) {
        Uint8 r, g, b, a; SDL_GetRGBA(((Uint32 *)((Uint8 *)s->pixels + P[i][1] * s->pitch))[P[i][0]], s->format, &r, &g, &b, &a); const unsigned char *f = F[P[i][2]];
        if (r != f[0] || g != f[1] || b != f[2]) { ok = 0; printf("     Punkt %d,%d: %d %d %d\n", P[i][0], P[i][1], r, g, b); }
    }
    printf("%s F-051: vier Ecken in vier Farben - ganz, nicht gespiegelt\n", ok ? "OK  " : "FAIL"); if (!ok) fehler++;
    return fehler ? 1 : 0;
}
