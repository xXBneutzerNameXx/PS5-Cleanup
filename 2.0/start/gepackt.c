/* PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * gepackt.c - NEU 2.0 (29.12.2026): LZMA auspacken, eigene Umsetzung nach der öffentlichen Beschreibung des Formats (LZMA specification, Igor
 * Pavlov, gemeinfrei). Das ganze Ziel liegt im Speicher, ein eigenes Wörterbuch ist nicht nötig. Jeder Wert aus den Daten wird geprüft: nie über
 * die Eingabe hinaus lesen, nie über das Ziel hinaus schreiben, Rückverweise nur in schon Geschriebenes. Kaputte Daten ergeben NULL, nie einen
 * Absturz; was nicht genau die Prüfsumme ergibt, wird nie benutzt (test/start/lauf_gepackt.sh). Nur Rechnen - kein Dateizugriff.
 */
#include "gepackt.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ---- SHA-256 (FIPS 180-4) ---- */
static uint32_t dreh(uint32_t x, int n) { return x >> n | x << (32 - n); }
static void sha_block(uint32_t h[8], const uint8_t *p)
{
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    uint32_t w[64], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], i = h[7];
    for (int t = 0; t < 16; t++) w[t] = (uint32_t)p[t * 4] << 24 | (uint32_t)p[t * 4 + 1] << 16 | (uint32_t)p[t * 4 + 2] << 8 | p[t * 4 + 3];
    for (int t = 16; t < 64; t++) w[t] = w[t - 16] + w[t - 7] + (dreh(w[t - 15], 7) ^ dreh(w[t - 15], 18) ^ w[t - 15] >> 3) + (dreh(w[t - 2], 17) ^ dreh(w[t - 2], 19) ^ w[t - 2] >> 10);
    for (int t = 0; t < 64; t++) {
        uint32_t x = i + (dreh(e, 6) ^ dreh(e, 11) ^ dreh(e, 25)) + ((e & f) ^ (~e & g)) + K[t] + w[t];
        uint32_t y = (dreh(a, 2) ^ dreh(a, 13) ^ dreh(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        i = g; g = f; f = e; e = d + x; d = c; c = b; b = a; a = x + y;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += i;
}
void gp_sha_anfang(gp_sha *s)
{
    static const uint32_t H[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    memcpy(s->h, H, sizeof H); s->n = 0;
}
void gp_sha_dazu(gp_sha *s, const unsigned char *d, size_t n)
{
    size_t r = (size_t)(s->n % 64); s->n += n;
    if (r) {
        const size_t k = n < 64 - r ? n : 64 - r;
        memcpy(s->b + r, d, k); d += k; n -= k;
        if (r + k < 64) return;
        sha_block(s->h, s->b);
    }
    for (; n >= 64; d += 64, n -= 64) sha_block(s->h, d);
    if (n) memcpy(s->b, d, n);
}
void gp_sha_ende(gp_sha *s, unsigned char aus[32])
{
    const uint64_t bits = s->n * 8; const size_t r = (size_t)(s->n % 64);
    static const uint8_t F[64] = { 0x80 }; uint8_t l[8];
    for (int k = 0; k < 8; k++) l[k] = (uint8_t)(bits >> (56 - 8 * k));
    gp_sha_dazu(s, F, r < 56 ? 56 - r : 120 - r); gp_sha_dazu(s, l, 8);
    for (int k = 0; k < 32; k++) aus[k] = (uint8_t)(s->h[k / 4] >> (24 - 8 * (k % 4)));
}
static void sha256(const uint8_t *d, size_t n, uint8_t aus[32]) { gp_sha s; gp_sha_anfang(&s); gp_sha_dazu(&s, d, n); gp_sha_ende(&s, aus); }

/* ---- LZMA ---- */
typedef uint16_t wkeit;                          /* Wahrscheinlichkeit eines Bits, 11 Bit genau */
typedef struct { wkeit wahl, wahl2, kurz[16][8], mittel[16][8], lang[256]; } laenge;
typedef struct {                                 /* nur Wahrscheinlichkeiten - werden zusammen auf die Hälfte gesetzt */
    wkeit ist_treffer[12][16], ist_wdh[12], wdh0[12], wdh1[12], wdh2[12], wdh0_lang[12][16];
    wkeit platz[4][64], fern[1 + 128 - 14], rest[16];
    laenge neu, wdh;
    wkeit zeichen[0x300 << 4];                   /* lc + lp <= 4 */
} tabellen;
typedef struct {
    const uint8_t *e, *ende;                     /* Eingabe */
    uint32_t weite, code;
    int kaputt;                                  /* über das Ende der Eingabe hinaus gelesen */
    tabellen t;
} lz;

static inline void nachladen(lz *z)
{
    if (z->weite >= 1u << 24) return;
    z->weite <<= 8; z->code <<= 8;
    if (z->e < z->ende) z->code |= *z->e++; else z->kaputt = 1;
}
static inline unsigned bit(lz *z, wkeit *w)
{
    nachladen(z);
    const uint32_t g = (z->weite >> 11) * *w;
    if (z->code < g) { z->weite = g; *w = (wkeit)(*w + ((2048 - *w) >> 5)); return 0; }
    z->weite -= g; z->code -= g; *w = (wkeit)(*w - (*w >> 5)); return 1;
}
static unsigned baum(lz *z, wkeit *w, int n) { unsigned m = 1; for (int i = 0; i < n; i++) m = m << 1 | bit(z, w + m); return m - (1u << n); }
static unsigned baum_rueck(lz *z, wkeit *w, int n) { unsigned m = 1, s = 0; for (int i = 0; i < n; i++) { unsigned b = bit(z, w + m); m = m << 1 | b; s |= b << i; } return s; }
static uint32_t direkt(lz *z, int n)
{
    uint32_t r = 0;
    while (n-- > 0) { nachladen(z); z->weite >>= 1; unsigned b = z->code >= z->weite; if (b) z->code -= z->weite; r = r << 1 | b; }
    return r;
}
static unsigned laenge_lesen(lz *z, laenge *l, unsigned ps)
{
    if (!bit(z, &l->wahl)) return baum(z, l->kurz[ps], 3);
    if (!bit(z, &l->wahl2)) return 8 + baum(z, l->mittel[ps], 3);
    return 16 + baum(z, l->lang, 8);
}
static uint32_t abstand_lesen(lz *z, unsigned len)
{
    const unsigned p = baum(z, z->t.platz[len > 3 ? 3 : len], 6);
    if (p < 4) return p;
    const int n = (int)(p >> 1) - 1; uint32_t a = (2u | (p & 1)) << n;
    if (p < 14) return a + baum_rueck(z, z->t.fern + a - p, n);
    a += direkt(z, n - 4) << 4;
    return a + baum_rueck(z, z->t.rest, 4);
}
/* 0 = genau gr Byte ausgepackt */
static int lzma(lz *z, const uint8_t *e, size_t en, uint8_t *aus, size_t gr, int lc, int lp, int pb)
{
    if (en < 5 || e[0] != 0) return -1;
    { const wkeit halb = 1024; unsigned char *w = (unsigned char *)&z->t; for (size_t i = 0; i < sizeof z->t; i += sizeof halb) memcpy(w + i, &halb, sizeof halb); }
    z->e = e + 5; z->ende = e + en; z->weite = 0xffffffffu; z->kaputt = 0;
    z->code = (uint32_t)e[1] << 24 | (uint32_t)e[2] << 16 | (uint32_t)e[3] << 8 | e[4];
    size_t p = 0; unsigned st = 0; uint32_t r0 = 0, r1 = 0, r2 = 0, r3 = 0;
    const size_t pm = ((size_t)1 << pb) - 1, lm = ((size_t)1 << lp) - 1;
    while (p < gr) {
        if (z->kaputt) return -1;
        const unsigned ps = (unsigned)(p & pm);
        if (!bit(z, &z->t.ist_treffer[st][ps])) {   /* ein Zeichen */
            const unsigned vor = p ? aus[p - 1] : 0;
            wkeit *w = z->t.zeichen + 0x300 * (((p & lm) << lc) + (vor >> (8 - lc)));
            unsigned s = 1;
            if (st >= 7) {
                unsigned t = aus[p - r0 - 1];   /* r0 < p: nach einem Treffer immer geprüft */
                do { const unsigned tb = t >> 7 & 1; t <<= 1; const unsigned b = bit(z, w + ((1 + tb) << 8) + s); s = s << 1 | b; if (tb != b) break; } while (s < 0x100);
            }
            while (s < 0x100) s = s << 1 | bit(z, w + s);
            aus[p++] = (uint8_t)s; st = st < 4 ? 0 : st < 10 ? st - 3 : st - 6;
            continue;
        }
        unsigned len;
        if (bit(z, &z->t.ist_wdh[st])) {   /* ein früherer Abstand noch einmal */
            if (p == 0) return -1;
            if (!bit(z, &z->t.wdh0[st])) {
                if (!bit(z, &z->t.wdh0_lang[st][ps])) {
                    if (r0 >= p) return -1;
                    aus[p] = aus[p - r0 - 1]; p++; st = st < 7 ? 9 : 11; continue;
                }
            } else {
                uint32_t a;
                if (!bit(z, &z->t.wdh1[st])) a = r1;
                else { if (!bit(z, &z->t.wdh2[st])) a = r2; else { a = r3; r3 = r2; } r2 = r1; }
                r1 = r0; r0 = a;
            }
            len = laenge_lesen(z, &z->t.wdh, ps); st = st < 7 ? 8 : 11;
        } else {
            r3 = r2; r2 = r1; r1 = r0;
            len = laenge_lesen(z, &z->t.neu, ps); st = st < 7 ? 7 : 10;
            r0 = abstand_lesen(z, len);
        }
        len += 2;
        if (z->kaputt || r0 >= p || len > gr - p) return -1;   /* auch das Ende-Zeichen (Abstand 0xffffffff) vor der Zeit */
        const uint8_t *q = aus + p - r0 - 1; uint8_t *o = aus + p; p += len;
        while (len--) *o++ = *q++;               /* Byte für Byte: Quelle und Ziel überlappen sich */
    }
    return z->kaputt ? -1 : 0;
}

/* ---- Kopf (Aufbau in gepackt.h) ---- */
static const unsigned char MARKE[8] = { 'P', 'S', '5', 'C', 'G', 'P', '1', '\n' };
enum { K_ALLES = 8, K_LAENGE = 40, K_GROESSE = 48, K_EIGEN = 56, K_INHALT = 64 };
static uint64_t le64(const unsigned char *b) { uint64_t v = 0; for (int i = 7; i >= 0; i--) v = v << 8 | b[i]; return v; }
size_t gp_groesse(const unsigned char *d, size_t n)
{
    if (!d || n <= GP_KOPF || memcmp(d, MARKE, 8) || le64(d + K_LAENGE) != n - K_LAENGE) return 0;
    const uint64_t g = le64(d + K_GROESSE);
    return g > 0 && g <= (uint64_t)256 << 20 ? (size_t)g : 0;
}
const unsigned char *gp_summe(const unsigned char *d, size_t n) { return gp_groesse(d, n) ? d + K_INHALT : NULL; }
int gp_heil(const unsigned char *d, size_t n)
{
    if (!gp_groesse(d, n)) return 0;
    uint8_t h[32]; sha256(d + K_LAENGE, n - K_LAENGE, h);
    return !memcmp(h, d + K_ALLES, 32);
}
unsigned char *gp_auspacken(const unsigned char *d, size_t n, size_t *groesse, int *grund)
{
    int egal = 0; if (!grund) grund = &egal;
    *grund = 2; if (groesse) *groesse = 0;
    const size_t g = gp_groesse(d, n);
    if (!g || d[K_EIGEN] >= 9 * 5 * 5) return NULL;
    const int lc = d[K_EIGEN] % 9, lp = d[K_EIGEN] / 9 % 5, pb = d[K_EIGEN] / 45;
    if (lc + lp > 4) return NULL;
    unsigned char *aus = malloc(g); lz *z = malloc(sizeof *z);
    if (!aus || !z) { free(aus); free(z); *grund = 1; return NULL; }
    uint8_t h[32]; const int r = lzma(z, d + GP_KOPF, n - GP_KOPF, aus, g, lc, lp, pb);
    free(z);
    if (r == 0) sha256(aus, g, h);
    if (r != 0 || memcmp(h, d + K_INHALT, 32)) { free(aus); return NULL; }
    *grund = 0; if (groesse) *groesse = g;
    return aus;
}
