/* PS5 Cleanup 2.0 - Test: Spielbild im Hintergrund entpacken und zurückgeben (app/gross.h, app/spielbild.h). F-020: am 27.12.2026 brach die App
 * achtmal ab ("abort is called"), weil ein PNG bis 1920 Breite aus gross_holen kam und mit free() zurückging. Geprüft wird jeder Weg: PNG
 * 1920x1080, 3840x2160 und 7680x4320 (ein- und zweimal halbiert), DDS BC7 (halbe Größe) und eine DDS, die nicht hier entpackt wird - jedes
 * Stück muss vom System (mmap) kommen, sich mit gross_frei zurückgeben lassen (danach 0 Byte offen) und die richtigen Bildpunkte haben.
 * Läuft mit ASan/UBSan (lauf_schritt1.sh); dort steht auch die Prüfung, dass anzeige.h keins dieser Bilder mit free() zurückgibt. */
#include <stdio.h>
#include <stdbool.h>
#include "../../app/gross.h"
#define STBI_MALLOC(n) gross_holen(n)
#define STBI_REALLOC(p, n) gross_neu(p, n)
#define STBI_FREE(p) gross_frei(p)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../../probelauf/fremd/stb_image.h"
#define BCDEC_IMPLEMENTATION
#define BCDEC_STATIC
#define BCDECDEF static
#include "../../probelauf/fremd/bcdec.h"
#include "../../app/spielbild.h"
static int fehler;
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
/* ---- kleinster PNG-Schreiber (unkomprimierte Blöcke) */
static uint32_t crc_t[256];
static uint32_t crc(uint32_t c, const unsigned char *b, size_t n) { if (!crc_t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1; crc_t[i] = v; } c = ~c; while (n--) c = crc_t[(c ^ *b++) & 255] ^ (c >> 8); return ~c; }
static void be32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static size_t stueck(unsigned char *o, const char *typ, const unsigned char *d, size_t n) { be32(o, (uint32_t)n); memcpy(o + 4, typ, 4); if (n) memmove(o + 8, d, n); be32(o + 8 + n, crc(0, o + 4, n + 4)); return n + 12; }
static unsigned char punkt(int x, int y, int c) { return (unsigned char)(c == 0 ? (x / 8) & 255 : c == 1 ? (y / 8) & 255 : c == 2 ? 77 : 255); }   /* je 8 Bildpunkte gleich - beim Halbieren bleibt der Wert */
static unsigned char *png(int w, int h, size_t *n)
{
    size_t zeile = (size_t)w * 4 + 1, roh = zeile * (size_t)h, bl = (roh + 65534) / 65535, zl = 2 + roh + bl * 5 + 4;
    unsigned char *r = malloc(roh), *z = malloc(zl), *o = malloc(zl + 200);
    for (int y = 0; y < h; y++) { r[(size_t)y * zeile] = 0; for (int x = 0; x < w; x++) for (int c = 0; c < 4; c++) r[(size_t)y * zeile + 1 + (size_t)x * 4 + (size_t)c] = punkt(x, y, c); }
    size_t q = 0; z[q++] = 0x78; z[q++] = 1; uint32_t a = 1, b = 0;
    for (size_t i = 0; i < roh; i += 65535) { size_t m = roh - i < 65535 ? roh - i : 65535; z[q++] = i + m >= roh; z[q++] = (unsigned char)m; z[q++] = (unsigned char)(m >> 8); z[q++] = (unsigned char)~m; z[q++] = (unsigned char)(~m >> 8); memcpy(z + q, r + i, m); q += m; }
    for (size_t i = 0; i < roh; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
    be32(z + q, b << 16 | a); q += 4;
    size_t p = 0; memcpy(o, "\x89PNG\r\n\x1a\n", 8); p = 8; unsigned char ih[13] = { 0 }; be32(ih, (uint32_t)w); be32(ih + 4, (uint32_t)h); ih[8] = 8; ih[9] = 6;
    p += stueck(o + p, "IHDR", ih, 13); p += stueck(o + p, "IDAT", z, q); p += stueck(o + p, "IEND", NULL, 0);
    free(r); free(z); *n = p; return o;
}
static void ein_png(int w, int h, int zw, int zh)
{
    size_t bn = 0, n = 0; int ow = 0, oh = 0; char t[200]; unsigned char *b = png(w, h, &bn), *d = ak_entpacken(b, bn, &n, &ow, &oh);
    bool pix = d != NULL; int f = w / zw;
    for (int y = 0; d && y < oh && pix; y += 37) for (int x = 0; x < ow && pix; x += 41) for (int c = 0; c < 4; c++) if (d[((size_t)y * (size_t)ow + (size_t)x) * 4 + (size_t)c] != punkt(x * f, y * f, c)) pix = false;
    snprintf(t, sizeof t, "PNG %dx%d -> %dx%d (%zu Byte), Bildpunkte stimmen: %d", w, h, ow, oh, n, pix); pruefe(d && ow == zw && oh == zh && n == (size_t)zw * (size_t)zh * 4 && pix, t);
    if (d) { snprintf(t, sizeof t, "   kommt vom System (mmap, Kopf davor): offen %zu Byte", gross_mmap_bytes); pruefe(((gross_kopf *)d - 1)->marke == GROSS_MARKE && ((gross_kopf *)d - 1)->art == 1 && gross_mmap_bytes == n + sizeof(gross_kopf), t); }
    gross_frei(d); snprintf(t, sizeof t, "   zurückgegeben, offen %zu Byte", gross_mmap_bytes); pruefe(gross_mmap_bytes == 0, t);
    free(b);
}
int main(void)
{
    ein_png(1920, 1080, 1920, 1080);   /* EVO Player, Ghost Play, Ghost Launcher auf der .43 */
    ein_png(3840, 2160, 1920, 1080); ein_png(7680, 4320, 1920, 1080);
    {   /* DDS BC7, 3840 x 2160 */
        size_t bn = 148 + (size_t)(3840 / 4) * (2160 / 4) * 16, n = 0; unsigned char *b = calloc(1, bn); int w = 0, h = 0; uint32_t v;
        memcpy(b, "DDS ", 4); memcpy(b + 84, "DX10", 4); v = 2160; memcpy(b + 12, &v, 4); v = 3840; memcpy(b + 16, &v, 4); v = 98; memcpy(b + 128, &v, 4);
        for (size_t i = 148; i < bn; i += 16) b[i] = 0x40;   /* Art 6 */
        unsigned char *d = ak_entpacken(b, bn, &n, &w, &h);
        pruefe(d && w == 1920 && h == 1080 && n == (size_t)1920 * 1080 * 4 && ((gross_kopf *)d - 1)->art == 1, "DDS BC7 3840x2160 -> 1920x1080, vom System"); gross_frei(d);
        v = 71; memcpy(b + 128, &v, 4); d = ak_entpacken(b, bn, &n, &w, &h);   /* anderes Format: ganze Datei für gz_kunst_neu */
        pruefe(d && w == 0 && h == 0 && n == bn && !memcmp(d, b, 148) && d != b && ((gross_kopf *)d - 1)->art == 1, "DDS in anderem Format: ganze Datei als eigenes Stück vom System"); gross_frei(d);
        free(b);
    }
    {   /* Prüfung 758: Größe durch 4, aber nicht durch 8 teilbar (68 x 68 = 17 x 17 Blöcke -> 34 x 34) */
        size_t bn = 148 + 17 * 17 * 16, n = 0; unsigned char *b = calloc(1, bn); int w = 0, h = 0; uint32_t v = 68;
        memcpy(b, "DDS ", 4); memcpy(b + 84, "DX10", 4); memcpy(b + 12, &v, 4); memcpy(b + 16, &v, 4); v = 98; memcpy(b + 128, &v, 4);
        for (size_t i = 148; i < bn; i += 16) b[i] = 0x40;
        unsigned char *d = ak_entpacken(b, bn, &n, &w, &h); pruefe(d && w == 34 && h == 34 && n == 34 * 34 * 4, "DDS BC7 68x68 -> 34x34"); gross_frei(d);
        d = ak_entpacken(b, bn - 1, &n, &w, &h); pruefe(d && w == 0 && n == bn - 1, "DDS BC7 abgeschnitten: nicht entpackt, nur weitergereicht"); gross_frei(d); free(b);
    }
    { unsigned char m[400]; memset(m, 7, sizeof m); size_t n = 1; int w = 1, h = 1; pruefe(!ak_entpacken(m, sizeof m, &n, &w, &h) && !n && !w && !h && !ak_entpacken(m, 100, &n, &w, &h) && !ak_entpacken(NULL, 0, &n, &w, &h), "kein Bild: NULL, nichts angefasst"); }
    gross_frei(NULL); pruefe(gross_mmap_bytes == 0, "am Ende nichts offen");
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
