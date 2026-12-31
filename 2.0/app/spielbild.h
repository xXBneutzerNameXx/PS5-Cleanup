/* PS5 Cleanup 2.0 - Spielbild im Hintergrund entpacken (aus anzeige.h ausgelagert am 27.12.2026). F-020: ein PNG kam aus stb_image
 * (gross_holen), der Rest aus malloc - zurückgegeben wurde beides mit free(), und die PS5 brach die App ab (8 mal am 27.12.2026, nur bei
 * Kacheln mit einem PNG bis 1920 Breite: EVO Player, Ghost Play, Ghost Launcher). Darum EINE Regel: jedes Bild von hier kommt aus
 * gross_holen und geht mit gross_frei zurück. Test: test/kern/test_spielbild.c. */
#pragma once
static void bcdec_bc7(const void *compressedBlock, void *decompressedBlock, int destinationPitch);   /* weiter unten (bcdec.h) */
/* Selbstprüfung 27.12.2026 (.43 07:40/08:03: Bildzeiten bis 297 ms beim Fokuswechsel, auch wenn kaum Kachelbilder entpackt wurden): das Spielbild
 * kam als 4K-BC7 (8 MB) zum Grafikchip und wurde im Zeichen-Faden hochgeladen (gz_kunst_neu). Jetzt entpackt dieser Faden es selbst - halbe
 * Größe (1920 x 1080, je 4x4-Block 2x2 gemittelte Bildpunkte) - und gibt RGBA weiter; der Zeichen-Faden lädt nur noch 8 MB fertige Bildpunkte. */
static unsigned char *ak_bc7_halb(const unsigned char *d, size_t n, int *w, int *h)
{
    if (n < 148 || memcmp(d, "DDS ", 4) || memcmp(d + 84, "DX10", 4)) return NULL;
    uint32_t hh, ww, fmt; memcpy(&hh, d + 12, 4); memcpy(&ww, d + 16, 4); memcpy(&fmt, d + 128, 4);
    if ((fmt != 98 && fmt != 99) || ww < 64 || hh < 64 || ww > 8192 || hh > 8192 || ww % 4 || hh % 4) return NULL;
    int bx = (int)ww / 4, by = (int)hh / 4, ow = bx * 2, oh = by * 2;
    if (n < 148 + (size_t)bx * (size_t)by * 16) return NULL;
    unsigned char *px = gross_holen((size_t)ow * (size_t)oh * 4);
    if (!px) return NULL;
    for (int y = 0; y < by; y++) for (int x = 0; x < bx; x++) {
        unsigned char blk[64];
        bcdec_bc7(d + 148 + ((size_t)y * (size_t)bx + (size_t)x) * 16, blk, 16);
        for (int yy = 0; yy < 2; yy++) for (int xx = 0; xx < 2; xx++) {
            unsigned char *z = px + ((size_t)(y * 2 + yy) * (size_t)ow + (size_t)(x * 2 + xx)) * 4;
            for (int c = 0; c < 4; c++) {
                const unsigned char *q = blk + ((yy * 2) * 4 + xx * 2) * 4 + c;
                z[c] = (unsigned char)((q[0] + q[4] + q[16] + q[20] + 2) / 4);
            }
        }
    }
    *w = ow; *h = oh; return px;
}
/* Antwort von /hgbild (b, bn - bleibt beim Aufrufer) -> Bildpunkte. Rückgabe NULL = nicht lesbar; *n Byte, *w x *h: RGBA, sonst (n < w*h*4 bzw.
 * w == 0) die ganze DDS-Datei für gz_kunst_neu. Zurückgeben nur mit gross_frei */
static unsigned char *ak_entpacken(const unsigned char *b, size_t bn, size_t *n, int *w, int *h)
{
    *n = 0; *w = *h = 0;
    if (!b || bn <= 148) return NULL;
    if (!memcmp(b, "DDS ", 4)) {   /* Selbstprüfung 27.12.2026: hier entpacken (halbe Größe), nicht im Zeichen-Faden */
        unsigned char *px = ak_bc7_halb(b, bn, w, h);
        if (px) { *n = (size_t)*w * (size_t)*h * 4; return px; }
        *w = *h = 0;
        px = gross_holen(bn); if (!px) return NULL;
        memcpy(px, b, bn); *n = bn; return px;
    }
    int c = 0; unsigned char *px = stbi_load_from_memory(b, (int)bn, w, h, &c, 4);
    if (!px) { *w = *h = 0; return NULL; }
    while (*w > 1920 && *h > 2) {   /* PNG: auf höchstens 1920 Breite halbieren (Mittel aus 2 x 2) */
        int w1 = *w, w2 = *w / 2, h2 = *h / 2; unsigned char *k = gross_holen((size_t)w2 * (size_t)h2 * 4);
        if (!k) break;
        for (int yy = 0; yy < h2; yy++) for (int xx = 0; xx < w2; xx++) for (int cc = 0; cc < 4; cc++) {
            const unsigned char *q = px + ((size_t)(yy * 2) * (size_t)w1 + (size_t)xx * 2) * 4 + cc;
            k[((size_t)yy * (size_t)w2 + (size_t)xx) * 4 + cc] = (unsigned char)((q[0] + q[4] + q[(size_t)w1 * 4] + q[(size_t)w1 * 4 + 4] + 2) / 4);
        }
        gross_frei(px); px = k; *w = w2; *h = h2;
    }
    *n = (size_t)*w * (size_t)*h * 4;
    return px;
}
