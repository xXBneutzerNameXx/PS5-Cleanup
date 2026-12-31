/* PS5 Cleanup 2.0 - JPEG-XR-Leser (kern/jxr_lesen.c, F-028): drei kleine Bilder aus Windows (test/kern/jxr/hdr_probe.jxr 10 Bit PQ, sdr_probe.jxr
 * 8 Bit, bgra_probe.jxr 8 Bit mit eigener Deckkraft-Ebene wie die Aufnahmen von GTA III und San Andreas; oben Verlauf Schwarz-Weiß, unten Rot gegen Grün) und absichtlich beschädigte Fassungen davon. Mit ASAN gebaut (lauf_sauber.sh Teil 5). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../kern/jxr_lesen.h"
/* Speicher mitzählen und gezielt verweigern (Prüfung 760 P2-1; -Wl,--wrap=malloc,--wrap=calloc) */
static long sp_ab = -1, sp_n; static size_t sp_groesst;
void *__real_malloc(size_t n); void *__real_calloc(size_t a, size_t b); void *__wrap_malloc(size_t n); void *__wrap_calloc(size_t a, size_t b);
static int sp_nein(size_t n) { if (n > sp_groesst) sp_groesst = n; sp_n++; return sp_ab >= 0 && sp_n > sp_ab; }
void *__wrap_malloc(size_t n) { return sp_nein(n) ? NULL : __real_malloc(n); }
void *__wrap_calloc(size_t a, size_t b) { return sp_nein(a * b) ? NULL : __real_calloc(a, b); }
static size_t strom(const unsigned char *d, size_t n) { for (size_t i = 0; i + 16 < n; i++) if (!memcmp(d + i, "WMPHOTO", 8)) return i; return 0; }
static int fehler = 0;
static void pruefe(int ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
static unsigned char *lies(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, 2); *n = (size_t)ftell(f); rewind(f);
    unsigned char *b = malloc(*n); if (fread(b, 1, *n, f) != *n) { free(b); b = NULL; }
    fclose(f); return b;
}
static int nah(int a, int b) { return abs(a - b) <= 6; }
int main(int c, char **v)
{
    if (c < 5) return 2;
    int runden = atoi(v[4]);
    for (int i = 1; i <= 3; i++) {
        size_t n = 0; unsigned char *d = lies(v[i], &n); int w = 0, h = 0;
        unsigned char *px = d ? jxr_lesen(d, n, 1920, malloc, &w, &h) : NULL;
        printf("INFO %s: %d x %d\n", i == 1 ? "HDR" : i == 2 ? "SDR" : "SDR mit Deckkraft", w, h);
        pruefe(px && w == 160 && h == 96, i == 1 ? "HDR-Bild (10 Bit) gelesen" : i == 2 ? "SDR-Bild (8 Bit) gelesen" : "SDR-Bild mit Deckkraft-Ebene gelesen");
        if (px) {
            #define P(x, y) (px + ((y) * 160 + (x)) * 4)
            printf("INFO grau bei 40/80/90/150: %d %d %d %d, unten links %d,%d,%d, unten rechts %d,%d,%d\n", P(40,20)[0], P(80,20)[0], P(90,20)[0], P(150,20)[0], P(8,80)[0], P(8,80)[1], P(8,80)[2], P(150,80)[0], P(150,80)[1], P(150,80)[2]);
            if (i == 1) {   /* PQ: 40 -> 5,2 Nits, 80 -> 95 Nits, 90 -> 170 Nits (Weiß = 250) */
                pruefe(nah(P(40,20)[0], 40) && nah(P(80,20)[0], 166) && nah(P(90,20)[0], 217) && P(150,20)[0] >= 252, "Helligkeit wie Sonys SDR-Fassung (Weiß = 250 Nits)");
                pruefe(abs(P(80,20)[0] - P(80,20)[1]) <= 3 && abs(P(80,20)[0] - P(80,20)[2]) <= 3, "Grau bleibt grau");
                pruefe(P(8,80)[1] > P(8,80)[0] + 60 && P(150,80)[0] > P(150,80)[1] + 60, "Farben nicht vertauscht (links grün, rechts rot)");
            } else pruefe(nah(P(80,20)[0], P(80,20)[2]) && P(150,20)[0] > P(40,20)[0] + 60 && P(8,80)[1] > P(8,80)[0] + 60 && P(150,80)[0] > P(150,80)[1] + 60, "Verlauf und Farben stimmen");
            if (i == 3) pruefe(P(8,20)[3] == 255 && P(150,80)[3] == 255, "Deckkraft der Datei bleibt außen vor (Vorschau immer deckend)");
            free(px);
        }
        if (d) pruefe(jxr_lesen(d, n, 100, malloc, &w, &h) == NULL, "größer als erlaubt: abgelehnt");
        if (d) {   /* Kopf behauptet Tausende Abschnitte (Kachel-Bit gesetzt) - abgelehnt, ohne viel Speicher zu holen */
            size_t o = strom(d, n); unsigned char *k = malloc(n); memcpy(k, d, n); k[o + 9] |= 0x80; sp_groesst = 0;
            unsigned char *q = jxr_lesen(k, n, 1920, malloc, &w, &h);
            printf("INFO Kachel-Bit: größte Anforderung %zu Byte\n", sp_groesst);
            pruefe(o > 0 && !q && sp_groesst < 4u * 1024 * 1024, "Kopf mit zu vielen Abschnitten: abgelehnt, kein großer Speicher"); free(q); free(k);
            /* zu wenig Speicher an jeder einzelnen Stelle: kein Absturz, nichts bleibt liegen (LeakSanitizer am Ende) */
            sp_n = 0; q = jxr_lesen(d, n, 1920, malloc, &w, &h); free(q); long alle = sp_n; int gut = 1;
            for (long s = 0; s < alle; s++) { sp_n = 0; sp_ab = s; q = jxr_lesen(d, n, 1920, malloc, &w, &h); sp_ab = -1; if (q) gut = 0; free(q); }
            printf("INFO %ld Speicher-Anforderungen je Bild\n", alle);
            pruefe(alle > 3 && gut, "zu wenig Speicher an jeder Stelle: sauber abgelehnt");
        }
        srand(7 + (unsigned)i); int da = 0;
        for (int r = 0; d && r < runden; r++) {
            size_t m = n; unsigned char *k = malloc(n); memcpy(k, d, n);
            if (r % 4 == 0) m = 33 + (size_t)rand() % (n - 33);
            else for (int z = 1 + rand() % 24; z > 0; z--) k[r % 4 == 1 ? (size_t)rand() % 260 : (size_t)rand() % n] = (unsigned char)rand();
            unsigned char *g = malloc(m); memcpy(g, k, m); free(k);   /* genau so groß wie nötig: ASAN merkt jeden Zugriff daneben */
            unsigned char *q = jxr_lesen(g, m, 1920, malloc, &w, &h); if (q) { da++; free(q); }
            free(g);
        }
        printf("INFO %d beschädigte Fassungen, %d davon noch lesbar\n", runden, da);
        pruefe(d != NULL, "beschädigte Dateien: kein Absturz, kein Zugriff daneben");
        free(d);
    }
    unsigned char kurz[40] = { 'I', 'I', 0xBC, 1, 0xFF, 0xFF, 0xFF, 0xFF }; int w, h;
    pruefe(!jxr_lesen(NULL, 0, 1920, malloc, &w, &h) && !jxr_lesen(kurz, 8, 1920, malloc, &w, &h) && !jxr_lesen(kurz, sizeof kurz, 1920, malloc, &w, &h), "leer, zu kurz, Verzeichnis außerhalb: abgelehnt");
    printf("FEHLER %d\n", fehler);
    return fehler ? 1 : 0;
}
