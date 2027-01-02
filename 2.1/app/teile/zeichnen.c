/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Zeichnen und Grundbausteine der Oberfläche.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== Zeichnen */
/* NEU 1.4 (PS5-Messung 23.11.2026): der Hintergrundteil zeichnete bei jeder Änderung ein ganzes Bild (rund 30 ms auf mehreren Kernen),
 * das niemand sieht - die App zeichnet selbst. Genau dann, wenn eine Taste gedrückt wurde, fehlte ihr diese Rechenzeit. Im Hintergrund
 * fallen deshalb die reinen Pixel-Arbeiten weg (Hintergrundbild, Flächen, Leuchten, Bilder); alles, was beim Zeichnen an Zustand entsteht
 * (Fokus, Listen, Texte), läuft unverändert. NEU 2.0 (27.12.2026): auch das Malen der Buchstaben, Kachelbilder, Symbole, Kreise und Striche
 * fällt weg - die Übersicht mit 30 Kacheln kostete sonst 15 ms je Tastendruck, die niemand sieht.
 * Nicht in der PC-Vorschau; in Testfassungen mit Bildschirmbildern (MITSCHNITT) wird nur für ein fälliges Bild ganz gemalt (ms_malen). */
#if defined(HINTERGRUND) && !defined(MITSCHNITT)   /* auch am PC: test/kern/lauf_viele.sh baut den Hintergrundteil (F-143) */
#define NUR_LOGIK 1
#elif defined(HINTERGRUND) && defined(MITSCHNITT) && !defined(VORSCHAU)
/* 2.0 (Messung .43 27.12.2026): die Testfassung mit Mitschnitt malte das unsichtbare Bild bei jeder Änderung ganz (Mittel 42 ms statt 7 ms) und
 * fühlte sich darum träger an als die veröffentlichte Fassung. Jetzt nur, wenn ein Mitschnitt-Bild fällig ist (kern_ablaeufe.c ms_bild_malen). */
static bool ms_malen = false;
#define NUR_LOGIK (!ms_malen)
#else
#define NUR_LOGIK 0
#endif
static SDL_Surface *ziel;
static stbtt_fontinfo font[6];   /* NEU 1.1: 0 Inter, 1 Inter fett, 2 Inter halbfett, 3 Inter extrafett, 4/5 DejaVu (Ersatz für fehlende Zeichen) */
typedef struct { int belegt, f, groesse, cp, w, h, xoff, yoff, vorschub; unsigned char *bild; } Glyph;
#define GLYPHEN 8192
static Glyph glyphen[GLYPHEN];
static Glyph *glyph(int f, int groesse, int cp)
{
    unsigned h = (unsigned)(cp * 2654435761u) ^ (unsigned)(groesse * 97) ^ (unsigned)f;
    for (int i = 0; i < GLYPHEN; i++) {
        Glyph *g = &glyphen[(h + i) % GLYPHEN];
        if (g->belegt && g->f == f && g->groesse == groesse && g->cp == cp) return g;
        if (!g->belegt) {
            /* NEU 1.1: Größe wie im Entwurf (CSS font-size = Höhe des Gevierts); fehlt das Zeichen in Inter, aus DejaVu */
            int q = f;
            if (q < 4 && cp != ' ' && stbtt_FindGlyphIndex(&font[q], cp) == 0) q = (f == 0 || f == 2) ? 4 : 5;
            stbtt_fontinfo *fi = &font[q];
            float s = stbtt_ScaleForMappingEmToPixels(fi, (float)groesse);
            int adv, lsb;
            g->belegt = 1; g->f = f; g->groesse = groesse; g->cp = cp;
            g->bild = stbtt_GetCodepointBitmap(fi, s, s, cp, &g->w, &g->h, &g->xoff, &g->yoff);
            if (!g->bild) { g->w = 0; g->h = 0; }   /* 1.0.6 Fix: ohne Bild (z. B. kein Speicher) nichts zeichnen statt abstürzen */
            stbtt_GetCodepointHMetrics(fi, cp, &adv, &lsb);
            g->vorschub = (int)(adv * s + 0.5f);
            return g;
        }
    }
    return NULL;
}
#ifdef GPU
/* NEU 2.0: Zeichen in der Pixelgröße des Grafikchips (4K = doppelt so groß) - gleiche Schriftwahl wie glyph() */
static unsigned char *glyph_hoch(int f, int px, int cp, int *w, int *h, int *xo, int *yo)
{
    int q = f;
    if (q < 4 && cp != ' ' && stbtt_FindGlyphIndex(&font[q], cp) == 0) q = (f == 0 || f == 2) ? 4 : 5;
    float sk = stbtt_ScaleForMappingEmToPixels(&font[q], (float)px);
    unsigned char *b = stbtt_GetCodepointBitmap(&font[q], sk, sk, cp, w, h, xo, yo);
    if (!b) { *w = *h = 0; }
    return b;
}
#define GZ_CLIP() gz_clip(clip_x0, clip_y0, clip_x1, clip_y1)
#endif
#include "../mehrzahl.h"   /* NEU 1.9 (22.12.2026): pl/ru - Wortform nach Zahlen (nur Anzeige) */
#include "../arabisch.h"   /* NEU 1.9 (Arabisch): Buchstaben verbinden und von rechts nach links setzen - nur Texte mit arabischen Zeichen */
#define AR_PUF (AR_MAX * 4 + 8)
/* da_Chris86 13.12.2026 21:23 (Vorschau gespiegelt: "das ist doch quatsch"): Aufbau bleibt wie bei allen Sprachen, nur die Texte sind
 * arabisch (wie PSP5 und EglantinePS5 auf der PS5). Die abgeschaltete Spiegelung der ganzen Oberfläche ist seit 14.12.2026 aus dem Code
 * entfernt (Altlasten, steht in der Versionsgeschichte: Commit vor "1.9: Altlasten entfernt"). */
static int cp_naechstes(const char **s) { const unsigned char *p = (const unsigned char *)*s; uint32_t c = utf8_naechstes(&p); *s = (const char *)p; return (int)c; }
static int textbreite(int f, int gr, const char *t) { char mp[2048]; t = mz_anzeige(t, mp, sizeof mp); char ap[AR_PUF]; t = ar_anzeige(t, ap, sizeof ap); int b = 0; while (*t) { Glyph *g = glyph(f, gr, cp_naechstes(&t)); if (g) b += g->vorschub; } return b; }
static int clip_x0 = 0, clip_x1 = 1 << 30;   /* NEU 1.0.6: waagrechter Ausschnitt (Laufschrift) */
static int clip_y0 = 0, clip_y1 = 1 << 30;   /* NEU 1.0.8 (4.3): senkrechter Ausschnitt (Kasten der Auswahl läuft durch) */
#ifdef VORSCHAU   /* NEU 1.8 (Vergleich Browser/Fernseher): beim Bildspeichern alle gezeichneten Texte mitschreiben (test/kern/lauf_browser_tv.sh) */
static FILE *vt_texte;
#endif
static void text(int x, int y, int f, int gr, uint32_t farbe, const char *t)
{
    if (NUR_LOGIK) return;
    char mp[2048]; t = mz_anzeige(t, mp, sizeof mp);   /* NEU 1.9: vor dem Mitschreiben - der Browser bekommt dieselbe Form (fj_s) */
#ifdef VORSCHAU
    if (vt_texte && t && *t && y > clip_y0 && y <= clip_y1 && y > 0 && y <= HOEHE && x < clip_x1 && x < BREITE) fprintf(vt_texte, "%s\n", t);   /* nur, was im Ausschnitt steht (Grundlinie drin) */
#endif
    char ap[AR_PUF]; t = ar_anzeige(t, ap, sizeof ap);   /* NEU 1.9: nach dem Mitschreiben (der Vergleich mit dem Browser braucht die Lesereihenfolge) */
#ifdef GPU
    GZ_CLIP();
    while (*t) { int cp = cp_naechstes(&t); Glyph *g = glyph(f, gr, cp); if (!g) continue; gz_text_glyph(f, gr, cp, (float)x, (float)y, farbe, 1.f); x += g->vorschub; }
    return;
#endif
    Uint8 fr = (farbe >> 16) & 255, fg = (farbe >> 8) & 255, fb = farbe & 255;
    SDL_PixelFormat *pf = ziel->format;
    while (*t) {
        Glyph *g = glyph(f, gr, cp_naechstes(&t));
        if (!g) continue;
        for (int j = 0; j < g->h; j++) {
            int py = y + g->yoff + j;
            if (py < 0 || py >= ziel->h || py < clip_y0 || py >= clip_y1) continue;
            Uint32 *zeile = (Uint32 *)((Uint8 *)ziel->pixels + py * ziel->pitch);
            for (int i = 0; i < g->w; i++) {
                int px = x + g->xoff + i;
                unsigned a = g->bild[j * g->w + i];
                if (!a || px < 0 || px >= ziel->w || px < clip_x0 || px >= clip_x1) continue;
                Uint8 r, gg, b; SDL_GetRGB(zeile[px], pf, &r, &gg, &b);
                zeile[px] = SDL_MapRGB(pf, (Uint8)((fr * a + r * (255 - a)) / 255), (Uint8)((fg * a + gg * (255 - a)) / 255), (Uint8)((fb * a + b * (255 - a)) / 255));
            }
        }
        x += g->vorschub;
    }
}
static void rechteck(int x, int y, int w, int h, uint32_t farbe)
#ifdef GPU
{ GZ_CLIP(); gz_rechteck((float)x, (float)y, (float)w, (float)h, farbe, 1.f); }
#else
{ SDL_Rect r = {x, y, w, h}; SDL_FillRect(ziel, &r, SDL_MapRGB(ziel->format, (farbe >> 16) & 255, (farbe >> 8) & 255, farbe & 255)); }
#endif
static void karte(int x, int y, int w, int h, uint32_t rand, uint32_t innen) { rechteck(x, y, w, h, rand); rechteck(x + 2, y + 2, w - 4, h - 4, innen); }

/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.1): Grundbausteine der neuen Oberfläche
 * nach Entwurf 2 (Artefakt "PS5 Cleanup Oberfläche"): Farben, runde Ecken, Kreise und Linien geglättet, Symbole im Raster wie im Entwurf
 * (app/symbole.h, erzeugt von app/werkzeug/symbole_erzeugen.py). Alles zeichnet direkt in "ziel", ohne Speicher pro Bild. */
#include "../symbole.h"
#define N_HG         0x0D1119   /* Hintergrund - NEU 1.1: alle N_-Farben nach da_Chris86s Palette (Entwurf 15.11.2026) */
#define N_KARTE      0x19232E   /* Karten */
#define N_RAND       0x2B3746   /* Rand der Karten */
#define N_FELD       0x222C38   /* Symbolfeld, Abzeichen, Knopf "aus" */
#define N_TEXT       0xE8EDF5
#define N_TEXT2      0xD6DEEA   /* NEU 1.4: wie S_TEXT2/S_GRAU/S_GRAU2 in stil_11.h - Info hell und gut lesbar */
#define N_GRAU       0xC0CADA
#define N_GRAU2      0xA3B0C5
#define N_LINIE      0x3B4A63
#define N_BLAU       0x2D73D6   /* Hauptknopf, erledigte Schritte */
#define N_FOKUS      0x36D4DC   /* türkise Markierung */
#define N_ROT        0xFF7B76
#define N_ROT_KNOPF  0xC8423E
#define N_GELB       0xF5B942
#define N_GRUEN      0x34D399
#define N_ORANGE     0xF5B942
#define N_FUSS       0x0D1119
#define N_FUSS_LINIE 0x0D1119
#define N_BALKEN     0x5B6B82   /* belegt */
#define N_BALKEN_FREI 0x2A3644
#define RAND_X 96               /* Ränder wie im Entwurf: 96 px links/rechts, 56 oben, 54 unten */
#define RAND_O 56
#define RAND_U 54
static inline void misch(int x, int y, uint32_t farbe, float a)
{
#ifdef GPU
    if (a <= 0.f) return; GZ_CLIP(); gz_rechteck((float)x, (float)y, 1.f, 1.f, farbe, a > 1.f ? 1.f : a); return;
#endif
    if (a <= 0.f || x < 0 || y < 0 || x >= ziel->w || y >= ziel->h || x < clip_x0 || x >= clip_x1 || y < clip_y0 || y >= clip_y1) return;
    if (a > 1.f) a = 1.f;
    Uint32 *p = (Uint32 *)((Uint8 *)ziel->pixels + y * ziel->pitch) + x;
    Uint8 r, g, b; SDL_GetRGB(*p, ziel->format, &r, &g, &b);
    unsigned ai = (unsigned)(a * 255.f + .5f), fr = (farbe >> 16) & 255, fg = (farbe >> 8) & 255, fb = farbe & 255;
    *p = SDL_MapRGB(ziel->format, (Uint8)((fr * ai + r * (255 - ai)) / 255), (Uint8)((fg * ai + g * (255 - ai)) / 255), (Uint8)((fb * ai + b * (255 - ai)) / 255));
}
static uint32_t farbmisch(uint32_t a, uint32_t b, float t)   /* t = Anteil von a (für halbdurchsichtige Flächen des Entwurfs) */
{
    unsigned r = (unsigned)(((a >> 16) & 255) * t + ((b >> 16) & 255) * (1.f - t) + .5f), g = (unsigned)(((a >> 8) & 255) * t + ((b >> 8) & 255) * (1.f - t) + .5f),
             bl = (unsigned)((a & 255) * t + (b & 255) * (1.f - t) + .5f);
    return (r << 16) | (g << 8) | bl;
}
/* gefülltes Rechteck mit runden Ecken (Radius r) */
static void rund(int x, int y, int w, int h, int r, uint32_t farbe)
{
#ifdef GPU
    if (w <= 0 || h <= 0) return;
    { GZ_CLIP(); gz_flaeche f; memset(&f, 0, sizeof f); f.fuell.n = 1; f.fuell.f[0] = farbe; f.fuell.a[0] = 1.f; f.fuell.grad = 180; gz_flaeche_zeichnen((float)x, (float)y, (float)w, (float)h, (float)r, &f); }
    return;
#endif
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { rechteck(x, y, w, h, farbe); return; }
    rechteck(x + r, y, w - 2 * r, h, farbe);
    rechteck(x, y + r, r, h - 2 * r, farbe);
    rechteck(x + w - r, y + r, r, h - 2 * r, farbe);
    for (int dy = 0; dy < r; dy++) for (int dx = 0; dx < r; dx++) {
        float ex = (float)r - ((float)dx + .5f), ey = (float)r - ((float)dy + .5f);
        float a = (float)r - sqrtf(ex * ex + ey * ey) + .5f;
        if (a <= 0.f) continue;
        misch(x + dx, y + dy, farbe, a); misch(x + w - 1 - dx, y + dy, farbe, a);
        misch(x + dx, y + h - 1 - dy, farbe, a); misch(x + w - 1 - dx, y + h - 1 - dy, farbe, a);
    }
}
/* Karte wie im Entwurf: Rand d px, runde Ecken */
static void karte_rund(int x, int y, int w, int h, int r, int d, uint32_t rand, uint32_t innen)
{
    if (d <= 0) { rund(x, y, w, h, r, innen); return; }
    rund(x, y, w, h, r, rand); rund(x + d, y + d, w - 2 * d, h - 2 * d, r > d ? r - d : 0, innen);
}
static void kreis(float cx, float cy, float r, uint32_t farbe)   /* gefüllt */
{
    if (NUR_LOGIK) return;
#ifdef GPU
    GZ_CLIP(); gz_kreis(cx, cy, r, farbe, 1.f); return;
#endif
    for (int y = (int)floorf(cy - r - 1); y <= (int)ceilf(cy + r + 1); y++)
        for (int x = (int)floorf(cx - r - 1); x <= (int)ceilf(cx + r + 1); x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy;
            misch(x, y, farbe, r - sqrtf(dx * dx + dy * dy) + .5f);
        }
}
static void ring(float cx, float cy, float r, float d, uint32_t farbe)   /* Kreislinie, r = Mitte der Linie */
{
    if (NUR_LOGIK) return;
#ifdef GPU
    GZ_CLIP(); gz_ring(cx, cy, r, d, farbe, 1.f); return;
#endif
    float h = d / 2.f;
    for (int y = (int)floorf(cy - r - h - 1); y <= (int)ceilf(cy + r + h + 1); y++)
        for (int x = (int)floorf(cx - r - h - 1); x <= (int)ceilf(cx + r + h + 1); x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy;
            misch(x, y, farbe, h - fabsf(sqrtf(dx * dx + dy * dy) - r) + .5f);
        }
}
/* Linie mit runden Enden, Dicke d */
static void strich(float ax, float ay, float bx, float by, float d, uint32_t farbe)
{
    if (NUR_LOGIK) return;
#ifdef GPU
    GZ_CLIP(); gz_strich(ax, ay, bx, by, d, farbe, 1.f); return;
#endif
    float h = d / 2.f, vx = bx - ax, vy = by - ay, ll = vx * vx + vy * vy;
    int x0 = (int)floorf(fminf(ax, bx) - h - 1), x1 = (int)ceilf(fmaxf(ax, bx) + h + 1), y0 = (int)floorf(fminf(ay, by) - h - 1), y1 = (int)ceilf(fmaxf(ay, by) + h + 1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float px = (float)x + .5f - ax, py = (float)y + .5f - ay;
        float t = ll > 0.f ? (px * vx + py * vy) / ll : 0.f;
        if (t < 0.f) t = 0.f; else if (t > 1.f) t = 1.f;
        float qx = px - t * vx, qy = py - t * vy;
        misch(x, y, farbe, h - sqrtf(qx * qx + qy * qy) + .5f);
    }
}
/* Symbol aus app/symbole.h in ein Feld der Größe gr x gr (Raster wird auf die Höhe gr gebracht) */
static void symbol(const float *s, int x, int y, int gr, uint32_t farbe)
{
    if (NUR_LOGIK) return;
    float k = (float)gr / s[1], d = s[2] * k;
    if (d < 1.2f) d = 1.2f;
    x += (int)((gr - s[0] * k) / 2.f);   /* Raster, die breiter als hoch sind, mittig */
    s += 3;
    while (*s != 0.f) {
        int typ = (int)*s++;
        if (typ == 1) {
            int n = (int)*s++;
            for (int i = 0; i + 1 < n; i++) strich(x + s[2 * i] * k, y + s[2 * i + 1] * k, x + s[2 * i + 2] * k, y + s[2 * i + 3] * k, d, farbe);
            s += 2 * n;
        } else if (typ == 2) { ring(x + s[0] * k, y + s[1] * k, s[2] * k, d, farbe); s += 3; }
        else { kreis(x + s[0] * k, y + s[1] * k, s[2] * k + d / 2.f, farbe); s += 3; }
    }
}
static void abdunkeln(void)
{
#ifdef GPU
    gz_clip(0, 0, 1 << 30, 1 << 30); gz_abdunkeln(1.f / 3.f); return;
#endif
    SDL_PixelFormat *pf = ziel->format;
    for (int y = 0; y < ziel->h; y++) {
        Uint32 *z = (Uint32 *)((Uint8 *)ziel->pixels + y * ziel->pitch);
        for (int x = 0; x < ziel->w; x++) { Uint8 r, g, b; SDL_GetRGB(z[x], pf, &r, &g, &b); z[x] = SDL_MapRGB(pf, r / 3, g / 3, b / 3); }
    }
}
#include "../stil_11.h"   /* NEU 1.1: Bausteine der neuen Oberfläche (Farben, Milchglas, Verläufe, Bilder) */
/* NEU 1.1: die Karten der Seiten von 1.0.8 bekommen den neuen Stil - Karte = Milchglas, Markierung = weicher blauer Verlauf */
static void karte_rund_neu(int x, int y, int w, int h, int r, int d, uint32_t rand, uint32_t innen)
{
    if (rand == N_FOKUS && d >= 2) { fokus11(x, y, w, h, r, 2); return; }
    if (innen == N_KARTE && (rand == N_RAND || rand == N_LINIE)) { if (w > 240 && h > 120) karte11(x, y, w, h, r); else { flaeche f = F_NEBEN11(); f.d = d; flaeche_zeichnen(x, y, w, h, r, &f); } return; }
    karte_rund(x, y, w, h, r, d, rand, innen);
}
#define karte_rund karte_rund_neu

/* Text mit Zeilenumbruch: liefert die Zeilen (Speicher aus fa) */
static arena *fa;                    /* Speicher eines Bildes */
typedef struct { const char **z; int n; } zeilen;
/* NEU 1.9 (Konsolentest 15.12.2026, Arabisch: "… يغلقه PS5" / "Cleanup أولاً."): der Name bleibt in einer Zeile - das Leerzeichen
 * zwischen "PS5" und "Cleanup" ist keine Umbruchstelle (Browser: fern_seite.html, Klasse nw) */
static bool ps5_bindung(const char *a, const char *v, const char *q) { return v - a >= 3 && !memcmp(v - 3, "PS5", 3) && !strncmp(q, "Cleanup", 7); }
/* NEU 1.9 (Prüfung 722 P3-2): pl/ru-Wortform VOR dem Umbrechen und Kürzen - sonst sah eine Folgezeile die Präposition der Vorzeile nicht
 * und die Breite war die der alten Form. text() formt danach nichts mehr um (schon umgeformt). */
static const char *mz_fa(const char *t) { char mp[2048]; const char *u = mz_anzeige(t, mp, sizeof mp); return u == t ? t : a_kopie(fa, u); }
static zeilen umbrechen(int f, int gr, const char *t, int breite)
{
    t = mz_fa(t);
    zeilen r = { a_hole(fa, sizeof(char *) * 4096), 0 };
    const char *absatz = t ? t : "";
    for (;;) {
        const char *ende = strchr(absatz, '\n'); size_t len = ende ? (size_t)(ende - absatz) : strlen(absatz);
        char *a = a_kopie_n(fa, absatz, len);
        /* führende Leerzeichen bleiben (Einrückung wie in 1.0.5) */
        const char *p = a;
        bool ar = false; for (const unsigned char *u = (const unsigned char *)a; *u; u++) if (*u >= 0xD8 && *u <= 0xDB) { ar = true; break; }   /* arabische Buchstaben (U+0600-06FF) */
        if (!*p && r.n < 4096) r.z[r.n++] = "";
        while (*p && r.n < 4096) {
            const char *start = p, *letzt_leer = NULL, *letzt_strich = NULL, *letzt_bind = NULL, *q = p; int b = 0;
            while (*q) {
                const char *v = q; int c = cp_naechstes(&q);
                if (ar) {   /* NEU 1.9: arabisch - verbundene Buchstaben sind schmaler als einzeln gemessen: je Wort die ganze Zeile geformt messen */
                    if (((c == ' ' && !ps5_bindung(a, v, q)) || !*q) && v > start) {
                        const char *e = c == ' ' ? v : q;
                        if (textbreite(f, gr, a_kopie_n(fa, start, (size_t)(e - start))) > breite) {
                            if (letzt_leer) { q = v; break; }
                            /* Prüfung 676 (P3): ein Wort ohne Leerzeichen (Pfad), breiter als der Kasten, lief über den Rand - jetzt wie die
                             * anderen Sprachen Zeichen für Zeichen (danach greift unten der Umbruch nach "/") */
                            const char *w = start; int bb = 0;
                            while (w < e) { const char *wv = w; int cc = cp_naechstes(&w); Glyph *gg = glyph(f, gr, cc); bb += gg ? gg->vorschub : 0;
                                            if (bb > breite && wv > start) { w = wv; break; } if (cc == '/') letzt_strich = w; }
                            q = w; break;
                        }
                    }
                } else {
                Glyph *g = glyph(f, gr, c); b += g ? g->vorschub : 0;
                if (b > breite && v > start) { q = v; break; }
                }
                if (c == ' ') { if (!ps5_bindung(a, v, q)) letzt_leer = q; }
                else if (c == '/') letzt_strich = q;
                else if (c == '-' && v > start && v[-1] != ' ' && *q && *q != ' ') letzt_bind = q;   /* nur mitten im Wort (Codex-Prüfung 127) */
            }
            if (*q && letzt_leer && letzt_leer > start) q = letzt_leer;
            /* NEU 1.0.9 (da_Chris86 08.11.2026, Bild aus 1.0.8: "Aufnahme-Zwischenordn" / "er"): hat die Zeile kein Leerzeichen, bricht ein Wort
             * mit Bindestrich nach dem Bindestrich um ("Aufnahme-" / "Zwischenordner") statt mitten im Wort - nur ein Bindestrich mitten im Wort
             * (Codex-Prüfung 127) und nicht in einem Pfad (dort wie in 1.0.8 nach dem "/"). Text mit Leerzeichen bricht wie bisher um
             * (Vorschau Kette 38: sonst "Jailbreak-Start: WebKit-" / "Autoloader" statt "Jailbreak-Start:" / "WebKit-Autoloader"). */
            else if (*q && letzt_bind && !letzt_strich && letzt_bind - start > 1) q = letzt_bind;
            /* NEU 1.0.8 (Arbeitsplan 4.6): ein Pfad ohne Leerzeichen bricht nach einem "/" um ("/system_data/priv/appmeta/" + "ORBT00001")
             * statt mitten im Wort - nur wenn die Zeile kein Leerzeichen hat, Text mit Leerzeichen bricht wie bisher um */
            else if (*q && letzt_strich && letzt_strich - start > 1) q = letzt_strich;
            r.z[r.n++] = a_kopie_n(fa, start, (size_t)(q - start));
            p = q; while (*p == ' ' && p != start) p++;
        }
        if (!ende) break;
        absatz = ende + 1;
    }
    return r;
}
/* NEU 1.0.8 (4.6): Zeilen ab "ab" wieder zu einem Text zusammensetzen, für die letzte Zeile, die gekürzt werden muss. umbrechen lässt
 * das Leerzeichen am Zeilenende stehen - früher kamen dadurch doppelte Leerzeichen hinein ("unbekannt  (Spiel"). Ein Leerzeichen kommt
 * nur dorthin, wo auch eins war (nicht nach einem "/" oder mitten im Wort). */
static const char *zeilen_rest(const zeilen *z, int ab)
{
    /* Codex-Prüfung 78: in einem Zug zusammensetzen - vorher wurde für jede Zeile der ganze bisherige Text neu kopiert (bei einem sehr
     * langen Namen aus param.json viele MB je Bild) */
    size_t gesamt = 1;
    for (int j = ab; j < z->n; j++) gesamt += strlen(z->z[j]) + 1;
    char *s = a_hole(fa, gesamt); size_t n = 0; bool leer = false;
    for (int j = ab; j < z->n; j++) {
        size_t l = strlen(z->z[j]), m = l;
        while (m > 0 && z->z[j][m - 1] == ' ') m--;
        if (j > ab && leer) s[n++] = ' ';
        memcpy(s + n, z->z[j], m); n += m;
        leer = m < l;
    }
    s[n] = 0;
    return s;
}
/* NEU 1.0.7 (da_Chris86 01.11.2026: "Überall, bei der ganzen App ist das so" - abgeschnittene Texte): PC-Prüfung. In der
 * PC-Vorschau (-DVORSCHAU) kommt jeder Text, der nicht in seinen Platz passt, in die Ausgabe ("ZU LANG ..."). Die PS5-Fassungen
 * sind davon unberührt. */
#ifdef VORSCHAU
static void zu_lang(const char *wie, int gr, int breite, const char *t) { printf("ZU LANG (%s, Schrift %d, Platz %d Pixel): %s\n", wie, gr, breite, t); }
static void zu_lang_still(int gr, int breite, const char *t) { static unsigned letzt; unsigned h = 2166136261u; for (const char *q = t; *q; q++) h = (h ^ (unsigned char)*q) * 16777619u; if (h != letzt) printf("STILL GEKUERZT (Schrift %d, Platz %d Pixel): %s\n", gr, breite, t); letzt = h; }
#elif defined(MITSCHNITT)
/* da_Chris86 30.12.2026 18:28 ("wird irgendwas abgeschnitten"): nur Testfassungen - jeder gekürzte Text einmal ins Kernel-Protokoll (Namen und Kontonummern maskiert dort plattform_protokoll_zeile) */
static void zu_lang(const char *wie, int gr, int breite, const char *t)
{
    static unsigned schon[600]; static int n;
    unsigned h = 2166136261u; for (const char *q = t; *q; q++) h = (h ^ (unsigned char)*q) * 16777619u; h = (h ^ (unsigned)(gr * 4096 + breite)) * 16777619u;
    for (int i = 0; i < n; i++) if (schon[i] == h) return;
    if (n >= 600) return;
    schon[n++] = h;
    char *x = malloc(strlen(t) + 120); if (!x) return;
    sprintf(x, "GEKÜRZT (%s, Schrift %d, Platz %d): %s", wie, gr, breite, t); plattform_protokoll_zeile(x); free(x);
}
#define zu_lang_still(gr, breite, t) zu_lang("still", gr, breite, t)
#else
#define zu_lang(wie, gr, breite, t) ((void)0)
#define zu_lang_still(gr, breite, t) ((void)0)
#endif
static const char *kuerzen_still(int f, int gr, const char *t, int breite);   /* NEU 1.8: steht weiter unten - die Startseite (seiten_11.h) braucht sie schon */
/* einzeilig, zu lang -> "…" */
static const char *kuerzen(int f, int gr, const char *t, int breite)
{
    t = mz_fa(t);   /* Prüfung 722 P3-2 */
    if (textbreite(f, gr, t) <= breite) return t;
#ifdef VORSCHAU
    if (vt_texte) fprintf(vt_texte, "~%s\n", t);   /* Vergleich Browser/Fernseher: gekürzt - der Browser darf den ganzen Text zeigen */
#endif
    zu_lang("gekürzt", gr, breite, t);
    int el = textbreite(f, gr, "…");
    if (el > breite) return "";   /* Codex-Prüfung 85: nicht einmal "…" passt - dann nichts, statt über den Rand */
    const char *q = t; int b = 0;
    while (*q) { const char *v = q; Glyph *g = glyph(f, gr, cp_naechstes(&q)); b += g ? g->vorschub : 0; if (b + el > breite) { q = v; break; } }
    return VERB(fa, a_kopie_n(fa, t, (size_t)(q - t)), "…");
}
/* NEU 1.0.7 (da_Chris86 01.11.2026 17:50, Foto: Text im Jailbreak-Kasten abgeschnitten): erst kleiner schreiben (in 2er-Schritten bis
 * gr_min), erst dann kürzen */
static void text_passend(int x, int y, int f, int gr, int gr_min, uint32_t farbe, const char *t, int breite)
{
    while (gr - 2 >= gr_min && textbreite(f, gr, t) > breite) gr -= 2;
    text(x, y, f, gr, farbe, kuerzen(f, gr, t, breite));
}
/* F-069 (30.12.2026, Rundgang: "Gesperrt: Gehört zu deinem Trophäen-Fortschritt – geht mit, wenn du den Fortschritt dieses Spiels löschst. Allein gelö…"):
 * passt ein Text auch klein nicht, hört er am Ende eines Satzes oder Satzteils auf (". ", " – ", " (") statt mitten im Wort. Nur für Zeilen, deren
 * ganzer Text links in der Info-Karte steht. Browser: satzKurz in fern_seite.html rechnet genauso */
static const char *satz_kurz(int f, int gr, const char *t, int breite, bool komma)   /* komma: auch an ", " aufhören - erst, wenn es sonst in keiner Größe geht */
{
    if (textbreite(f, gr, t) <= breite) return t;
    const char *b = NULL; int nz = 0;   /* nz: Zeichen (nicht Bytes) vor p - wie im Browser (Prüfung 789 P3-2) */
    for (const char *p = t; *p; p++) {
        if (((unsigned char)*p & 0xC0) != 0x80) nz++;
        bool g = !strncmp(p, " – ", strlen(" – ")) || !strncmp(p, " (", 2) || !strncmp(p, ". ", 2) || (komma && !strncmp(p, ", ", 2));
        if (!g || nz <= 12) continue;
        const char *k = a_kopie_n(fa, t, (size_t)(p - t)); if (textbreite(f, gr, k) > breite) break;
        b = k;
    }
    return b;
}
static void text_passend_satz(int x, int y, int f, int gr, int gr_min, uint32_t farbe, const char *t, int breite)
{
    int g = gr; while (g - 2 >= gr_min && textbreite(f, g, t) > breite) g -= 2;
    if (textbreite(f, g, t) > breite) { for (int ko = 0; ko < 2; ko++) for (int h = gr; h >= gr_min; h--) { const char *k = satz_kurz(f, h, t, breite, ko == 1); if (k) { text(x, y, f, h, farbe, k); return; } } }
    text_passend(x, y, f, gr, gr_min, farbe, t, breite);
}
/* NEU 1.9 (da_Chris86 14.12.2026: die Texte der Bereichskacheln standen links, das Symbol mittig): wie text_passend, aber mittig in der
 * Breite ab x */
static void text_passend_mitte(int x, int y, int f, int gr, int gr_min, uint32_t farbe, const char *t, int breite)
{
    while (gr - 2 >= gr_min && textbreite(f, gr, t) > breite) gr -= 2;
    const char *k = kuerzen(f, gr, t, breite);
    text(x + (breite - textbreite(f, gr, k)) / 2, y, f, gr, farbe, k);
}
/* NEU 1.0.6 (da_Chris86 28.10.2026: lange Spielnamen): in der markierten Zeile läuft ein zu langer Text langsam durch -
 * 1,5 s Pause am Anfang, mit 90 Pixeln pro Sekunde bis zum Ende, 1,5 s Pause, dann wieder von vorn */
static const void *lauf_wer; static Uint32 lauf_seit; static bool lauf_aktiv;
/* NEU 1.0.8 (Arbeitsplan 4.7): die PS5 zeichnet über den Prozessor - darum nur neu zeichnen, wenn sich etwas bewegt. Laufschrift und
 * durchlaufende Kästen stehen am Anfang und am Ende still (1,5 s bzw. 3 s); in diesen Pausen wird nicht gezeichnet. lauf_naechst sagt
 * der Hauptschleife, wann sich das Nächste wieder bewegt. */
static Uint32 lauf_naechst;
/* NEU 1.4 (da_Chris86 22.11.2026: "nicht ruckartig von 50 auf 65 ... ein bisschen smoother"): die angezeigten Prozent laufen dem echten
 * Wert gleichmäßig hinterher - nie darüber hinaus. Geht der echte Wert zurück (neuer Durchgang), springt die Anzeige sofort mit.
 * k = welche Anzeige (0 Nachschauen, 1 Löschen). In der PC-Vorschau aus, damit die Bildvergleiche der Tests gleich bleiben. */
static double weich_w[8]; static Uint32 weich_t[8]; static int weich_zehntel[8];   /* weich_zehntel: angezeigter Stand ×10, atomar */   /* NEU 1.4 (da_Chris86 25.11.2026: "so ruckartig"): auch Nachschauen-Ring (2), Laufwerke (3-6), gefundene Einträge (7) */
static double weich(int k, double ziel)
{
#ifdef VORSCHAU
    if (!getenv("VORSCHAU_UEBERGANG")) return ziel;
#endif
    Uint32 jetzt = SDL_GetTicks(), dt = weich_t[k] ? jetzt - weich_t[k] : 33; weich_t[k] = jetzt;
    if (dt > 100) dt = 33;                      /* nach einer Zeichenpause nicht springen */
    double *w = &weich_w[k];
    if (ziel <= *w) { *w = ziel; __atomic_store_n(&weich_zehntel[k], (int)(ziel * 10.0), __ATOMIC_RELEASE); return ziel; }
    /* NEU 1.4 (Codex-Prüfung 553): geht es auf 100 % (Ende von Nachschauen/Löschen), läuft die Anzeige schneller nach - auch von 0 aus in
     * in gut 0,5 s bei 99,5 % (ring_auf_100 wartet 0,7 bis 1 s) */
    double tau = ziel >= 100.0 ? 120.0 : 350.0;
    double schritt = (ziel - *w) * dt / tau, min = dt * .015;   /* mindestens 15 % pro Sekunde, sonst kriecht das Ende */
    *w += schritt < min ? min : schritt;
    if (*w > ziel) *w = ziel;
    if (ziel >= 100.0 && ziel - *w < 1.0) *w = ziel;   /* NEU 1.4 (Codex-Prüfung 555): den letzten Rest nicht als "99 %" stehen lassen */
    if (*w < ziel) { if (!lauf_aktiv || (Sint32)(jetzt - lauf_naechst) < 0) lauf_naechst = jetzt; lauf_aktiv = true; }   /* weiter zeichnen */
    __atomic_store_n(&weich_zehntel[k], (int)(*w * 10.0), __ATOMIC_RELEASE);   /* NEU 1.4: für ring_auf_100 (Arbeitsfaden) - Codex-Prüfung 551 */
    return *w;
}
/* NEU 1.4 (PS5-Prüfung 26.11.2026: "Ring springt am Ende von Nachschauen/Löschen ohne 100 % weiter"): das Nachschauen meldet höchstens
 * 99 % (kern_suche_weiter), beim Löschen zählt der letzte Eintrag erst fertig, wenn schon der Abschluss kommt - und die Anzeige läuft weich
 * nach. Am Ende geht der Ring jetzt auf 100 %: der Arbeitsfaden wartet kurz (0,7 bis 1 s), bis die weiche Anzeige k dort ist.
 * Nur Anzeige - am Löschen ändert sich nichts. ring_ende = Nachschauen fertig (suche_pz11 meldet 100). */
static volatile Uint32 suche_seit;   /* wann dieser Durchgang des Nachschauens begann: wie arbeit_seit, aber neu beim zweiten Durchgang, wenn ein Laufwerk weg war (Prüfung 782 P3-1) */
static int suche_pz11_jetzt;   /* Stand der Suche in % für Browser und TV-App (seiten_11.h suche_pz11); hier, weil jede neue Suche ihn auf 0 setzt (kern_ablaeufe.c suche_anzeige_null, F-032) */
static bool ring_ende;   /* nur atomar lesen/schreiben (Arbeitsfaden setzt, Hauptfaden liest) */
static bool laufwerk_warten;   /* Prüfung 716 P3-1: Nachschauen wartet auf ein weggefallenes Laufwerk - Titel der Seite sagt es (nur atomar) */
static void neu_zeichnen(void);   /* steht weiter unten */
static void ring_auf_100(int k)   /* Arbeitsfaden */
{
#ifdef VORSCHAU
    if (!getenv("VORSCHAU_UEBERGANG")) return;   /* wie weich(): in der PC-Vorschau ohne Nachlaufen - nicht warten */
#endif
    /* Codex-Prüfung 554: die TV-App glättet selbst und bekommt den Stand etwas später - darum immer mindestens 0,7 s (dort reicht das von
     * 0 auf 100 %), höchstens 1 s, und hier selbst bei 100 % angekommen */
    neu_zeichnen();
    Uint32 seit = SDL_GetTicks();
    for (;;) {
        Uint32 t = SDL_GetTicks() - seit;
        if (t >= 1000 || (t >= 700 && __atomic_load_n(&weich_zehntel[k], __ATOMIC_ACQUIRE) >= 995)) break;
        SDL_Delay(15);
    }
}
static int lauf_versatz(Uint32 seit, int weg, int px_s, Uint32 halt)
{
    Uint32 jetzt = SDL_GetTicks(), lauf = (Uint32)weg * 1000 / (Uint32)px_s, zyklus = halt + lauf + halt, z = (jetzt - seit) % zyklus;
    Uint32 naechst = z < halt ? jetzt + (halt - z) : z < halt + lauf ? jetzt : jetzt + (zyklus - z);
    if (!lauf_aktiv || (Sint32)(naechst - lauf_naechst) < 0) lauf_naechst = naechst;
    lauf_aktiv = true;
    return z < halt ? 0 : z < halt + lauf ? (int)((z - halt) * (Uint32)px_s / 1000) : weg;
}
static void laufschrift(int x, int y, int f, int gr, uint32_t farbe, const char *t, int breite, const void *wer)
{
    int tw = textbreite(f, gr, t);
    if (tw <= breite) { text(x, y, f, gr, farbe, t); return; }
    zu_lang("Laufschrift", gr, breite, t);
    if (wer != lauf_wer) { lauf_wer = wer; lauf_seit = SDL_GetTicks(); }
    int off = lauf_versatz(lauf_seit, tw - breite + 20, 90, 1500);   /* 1,5 s stehen, 90 Pixel pro Sekunde, 1,5 s stehen */
    clip_x0 = x; clip_x1 = x + breite;
    text(x - off, y, f, gr, farbe, t);
    clip_x0 = 0; clip_x1 = 1 << 30;
}
static int absatz(int x, int y, int f, int gr, uint32_t farbe, const char *t, int breite, int zeilenhoehe)
{
    zeilen z = umbrechen(f, gr, t, breite);
    for (int i = 0; i < z.n; i++) text(x, y + i * zeilenhoehe, f, gr, farbe, z.z[i]);
    return z.n * zeilenhoehe;
}
/* NEU 1.0.7 (da_Chris86 01.11.2026 17:50, Foto: Warntext in der Auswahl-Leiste lief übereinander): höchstens "max" Zeilen,
 * der Rest kommt gekürzt ("…") in die letzte Zeile */
static int absatz_max(int x, int y, int f, int gr, uint32_t farbe, const char *t, int breite, int zeilenhoehe, int max)
{
    zeilen z = umbrechen(f, gr, t, breite);
    for (int g0 = gr; z.n > max && gr > g0 * 3 / 4; ) z = umbrechen(f, --gr, t, breite);   /* F-074: erst kleiner, dann kürzen */
    int n = z.n < max ? z.n : max;
    if (z.n > max) zu_lang("zu viele Zeilen", gr, breite, t);
    for (int i = 0; i < n; i++) {
        const char *s = z.z[i];
        if (i == n - 1 && z.n > max) s = kuerzen(f, gr, zeilen_rest(&z, i), breite);   /* 1.0.8: ohne doppelte Leerzeichen */
        text(x, y + i * zeilenhoehe, f, gr, farbe, s);
    }
    return n * zeilenhoehe;
}

/* NEU 1.0.7 (da_Chris86 01.11.2026 abends: "Um was bringen mir die ganzen Zusatztexte, wenn die Hälfte davon abgeschnitten wird?
 * Überall, bei der ganzen App ist das so."): Text ganz zeigen statt "…" - erst etwas kleiner auf einer Zeile (bis gr1), sonst ab gr1
 * auf bis zu max_z Zeilen umbrechen (bis gr_min). Passt es auch so nicht, meldet die PC-Prüfung das (zu_lang). lh = Zeilenabstand. */
typedef struct { int gr, lh; zeilen z; } passend;
static passend einpassen(int f, int gr, int gr1, int gr_min, const char *t, int breite, int max_z)
{
    passend p = {0}; t = t ? t : "";
    for (int g = gr; g >= gr1; g--) if (textbreite(f, g, t) <= breite) { p.gr = g; p.lh = g + g / 4 + 1; p.z = umbrechen(f, g, t, breite); return p; }
    for (int g = gr1; g >= gr_min; g--) { p.gr = g; p.lh = g + g / 4 + 1; p.z = umbrechen(f, g, t, breite); if (p.z.n <= max_z) return p; }
    zu_lang("passt auch umgebrochen nicht", gr_min, breite, t);
    /* NEU 1.0.7 (da_Chris86 02.11.2026 morgens, Prüfung Punkt 6): nur in diesem Ausnahmefall kürzen - höchstens max_z Zeilen, die
     * letzte mit "…", damit nichts über den Kartenrand in die Fußzeile läuft. In der PC-Prüfung kommt der Fall nicht vor. */
    if (max_z > 0 && p.z.n > max_z) {
        p.z.z[max_z - 1] = kuerzen(f, p.gr, zeilen_rest(&p.z, max_z - 1), breite);   /* 1.0.8: ohne doppelte Leerzeichen */
        p.z.n = max_z;
    }
    return p;
}

static SDL_Surface *logo;
static void logo_laden(void)
{
    int w, h, n;
    unsigned char *px = stbi_load_from_memory(logo_png, (int)(logo_png_ende - logo_png), &w, &h, &n, 4);
    if (!px) return;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
    if (s) { logo = SDL_ConvertSurface(s, ziel->format, 0); SDL_FreeSurface(s); }
    stbi_image_free(px);
}

static SDL_Surface *start_bild_s; static bool start_bild_versucht;
static SDL_Surface *start_bild_holen(void)   /* NEU 1.4: einmal laden, danach nur noch zeigen */
{
    if (start_bild_versucht) return start_bild_s;
    start_bild_versucht = true;
    int w, h, n;
    unsigned char *px = stbi_load_from_memory(start_jpg, (int)(start_jpg_ende - start_jpg), &w, &h, &n, 4);
    if (!px) return NULL;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
    if (s) { start_bild_s = SDL_ConvertSurface(s, ziel->format, 0); SDL_FreeSurface(s); }
    stbi_image_free(px);
    return start_bild_s;
}

/* NEU 1.0.7 (da_Chris86 01.11.2026: "Kachelbilder ... Bilder für 1.0.7"): das Bild der Kachel (icon0.png aus den Kachel-Infos)
 * statt der zwei Buchstaben. Nur lesen ("rb"). Geladen wird nur, was gerade zu sehen ist - höchstens zwei neue Bilder pro
 * gezeichnetem Bild (kein Ruckeln), verkleinert gespeichert (40 Pixel je Kennung, 150 Pixel nur für den markierten Eintrag).
 * Gibt es kein Bild, bleiben die zwei Buchstaben. */
static unsigned char *datei_lesen(const char *pfad, size_t *n)
{
    char p[1024]; int pl;
#ifdef VORSCHAU
    const char *w = getenv("VORSCHAU_WURZEL"); pl = snprintf(p, sizeof p, "%s%s", w ? w : "", pfad);
#else
    pl = snprintf(p, sizeof p, "%s", pfad);
#endif
    if (pl < 0 || (size_t)pl >= sizeof p) return NULL;          /* Codex-Prüfung 132: nie einen gekürzten Pfad öffnen */
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    unsigned char *d = NULL; long l = -1;
    if (fseek(f, 0, SEEK_END) == 0) l = ftell(f);
    if (l > 0 && l <= 4L * 1024 * 1024 && fseek(f, 0, SEEK_SET) == 0 && (d = malloc((size_t)l)) != NULL && fread(d, 1, (size_t)l, f) != (size_t)l) { free(d); d = NULL; }
    fclose(f);
    if (d) *n = (size_t)l;
    return d;
}
#ifndef PS5_APP
/* NEU 2.0 (Effekt 2): das große Bild eines Spiels/einer App für den Hintergrund der App - so, wie Sony es für den Startbildschirm ablegt
 * (/user/appmeta/<Kennung>/pic0.dds, BC7 3840 x 2160, auf der .102 nachgesehen), sonst pic0.png. Nur lesen, höchstens 24 MB. */
static unsigned char *hgbild_laden_datei(const char *id, size_t *n)
{
    static const char *const WEGE[] = { "/user/appmeta/%s/pic0.dds", "/system_data/priv/appmeta/%s/pic0.dds", "/user/appmeta/%s/pic0.png",
        "/system_data/priv/appmeta/%s/pic0.png", "/user/app/%s/sce_sys/pic0.png", "/system_ex/app/%s/sce_sys/pic0.png",
        "/mnt/ext1/user/app/%s/sce_sys/pic0.png", "/mnt/ext0/user/app/%s/sce_sys/pic0.png" };
    for (size_t i = 0; i < sizeof WEGE / sizeof WEGE[0]; i++) {
        char q[256], p[1024]; snprintf(q, sizeof q, WEGE[i], id);
#ifdef VORSCHAU
        const char *vw = getenv("VORSCHAU_WURZEL"); snprintf(p, sizeof p, "%s%s", vw ? vw : "", q);
#else
        snprintf(p, sizeof p, "%s", q);
#endif
        FILE *fd = fopen(p, "rb"); if (!fd) continue;
        unsigned char *d = NULL; long l = -1;
        if (fseek(fd, 0, SEEK_END) == 0) l = ftell(fd);
        if (l > 148 && l <= 24L * 1024 * 1024 && fseek(fd, 0, SEEK_SET) == 0 && (d = malloc((size_t)l)) != NULL && fread(d, 1, (size_t)l, fd) != (size_t)l) { free(d); d = NULL; }
        fclose(fd);
        if (d) { *n = (size_t)l; return d; }
    }
    return NULL;
}
/* NEU 2.0 (Neuentwurf 26.12.2026, Info-Karte der geöffneten Kachel): das breite Startbildschirm-Bild als RGBA - pic0.dds (BC7, wie oben
 * nachgesehen: 3840 x 2160, DX10-Kopf, Format 98) wird blockweise entpackt: je Bildpunkt der Ausgabe ein 4x4-Block gemittelt (bei 3840 x 2160
 * jeder zweite Block -> 480 x 270), sonst pic0.png. Nie verzerrt: weicht das Bild von 16:9 ab, kommt ein durchsichtiger Rand dazu (der
 * Kartengrund scheint durch). bcdec.h: Sergii Kudlai, MIT bzw. gemeinfrei (probelauf/fremd). Nur lesen. */
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include "../../probelauf/fremd/bcdec.h"
static unsigned char *bild_entpacken(unsigned char *d, size_t n, int *w, int *h);
static uint32_t le32_11(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* Prüfung 748 P3-12: gleich nach dem Entpacken auf höchstens 960 x 540 (Flächenmittel, ganze Schritte) - gezeigt wird das Bild mit
 * 444 x 250; so bleibt der Auffüllpuffer klein und der Speicher weit unter der 150-MB-Grenze. Gibt px oder das neue Bild zurück. */
static unsigned char *pic0_klein(unsigned char *px, int *pw, int *ph)
{
    int w = *pw, h = *ph, st = (w + 959) / 960, s2 = (h + 539) / 540;
    if (s2 > st) st = s2;
    if (st <= 1) return px;
    int nw = w / st, nh = h / st; if (nw < 1) nw = 1; if (nh < 1) nh = 1;
    unsigned char *q = GROSS_MALLOC((size_t)nw * (size_t)nh * 4);
    if (q) for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {
        unsigned long c[4] = { 0 }, n = 0;
        for (int yy = y * st; yy < (y + 1) * st && yy < h; yy++) for (int xx = x * st; xx < (x + 1) * st && xx < w; xx++) {
            const unsigned char *o = px + ((size_t)yy * (size_t)w + (size_t)xx) * 4; c[0] += o[0]; c[1] += o[1]; c[2] += o[2]; c[3] += o[3]; n++;
        }
        unsigned char *z = q + ((size_t)y * (size_t)nw + (size_t)x) * 4; if (!n) n = 1;
        z[0] = (unsigned char)(c[0] / n); z[1] = (unsigned char)(c[1] / n); z[2] = (unsigned char)(c[2] / n); z[3] = (unsigned char)(c[3] / n);
    }
    stbi_image_free(px);   /* GROSS_MALLOC und stb nehmen denselben Speicher */
    if (!q) return NULL;
    *pw = nw; *ph = nh; return q;
}
static unsigned char *pic0_laden(const char *id, int *w, int *h)
{
    size_t n = 0; unsigned char *d = hgbild_laden_datei(id, &n);
    if (!d) return NULL;
    unsigned char *px = NULL; int pw = 0, ph = 0;
    if (n >= 148 && !memcmp(d, "DDS ", 4)) {
        uint32_t hh = le32_11(d + 12), ww = le32_11(d + 16), fmt = !memcmp(d + 84, "DX10", 4) ? le32_11(d + 128) : 0;
        if ((fmt == 98 || fmt == 99) && ww >= 16 && hh >= 16 && ww <= 8192 && hh <= 8192 && ww % 4 == 0 && hh % 4 == 0 && n >= 148 + (size_t)ww * hh) {
            int bx = (int)ww / 4, by = (int)hh / 4, st = bx / 480 > 1 ? bx / 480 : 1;
            pw = bx / st; ph = by / st;
            px = GROSS_MALLOC((size_t)pw * (size_t)ph * 4);
            for (int y = 0; px && y < ph; y++) for (int x = 0; x < pw; x++) {
                unsigned char blk[64]; unsigned r = 0, g = 0, b = 0, a = 0;
                bcdec_bc7(d + 148 + ((size_t)(y * st) * (size_t)bx + (size_t)(x * st)) * 16, blk, 16);
                for (int i = 0; i < 16; i++) { r += blk[i * 4]; g += blk[i * 4 + 1]; b += blk[i * 4 + 2]; a += blk[i * 4 + 3]; }
                unsigned char *z = px + ((size_t)y * (size_t)pw + (size_t)x) * 4; z[0] = (unsigned char)(r / 16); z[1] = (unsigned char)(g / 16); z[2] = (unsigned char)(b / 16); z[3] = (unsigned char)(a / 16);
            }
        }
        free(d);
    } else {   /* pic0.png: nur PNG, höchstens 4096 x 4096 und 3840 x 2160 Bildpunkte (Prüfung 748 P3-12; hgbild_laden_datei liest bis 24 MB) */
        int iw = 0, ih = 0, ic = 0, c = 0;
        if (n > 8 && n < 0x7FFFFFFF && d[0] == 0x89 && d[1] == 'P' && stbi_info_from_memory(d, (int)n, &iw, &ih, &ic) && iw > 0 && ih > 0 && iw <= 4096 && ih <= 4096 && (long long)iw * ih <= 3840LL * 2160)
            px = stbi_load_from_memory(d, (int)n, &pw, &ph, &c, 4);
        free(d);
    }
    if (!px || pw <= 0 || ph <= 0) { if (px) stbi_image_free(px); return NULL; }
    px = pic0_klein(px, &pw, &ph); if (!px) return NULL;   /* Prüfung 748 P3-12: erst verkleinern, dann auffüllen */
    int tw = pw, th = ph;   /* auf 16:9 ergänzen, nie strecken */
    if ((long)pw * 9 > (long)ph * 16 + pw / 50) th = pw * 9 / 16; else if ((long)pw * 9 + ph / 50 < (long)ph * 16) tw = ph * 16 / 9;
    if (tw != pw || th != ph) {
        unsigned char *q = GROSS_MALLOC((size_t)tw * (size_t)th * 4);
        if (q) {
            memset(q, 0, (size_t)tw * (size_t)th * 4);
            int ox = (tw - pw) / 2, oy = (th - ph) / 2;
            for (int y = 0; y < ph; y++) memcpy(q + ((size_t)(y + oy) * (size_t)tw + (size_t)ox) * 4, px + (size_t)y * (size_t)pw * 4, (size_t)pw * 4);
        }
        stbi_image_free(px);   /* GROSS_MALLOC und stb nehmen denselben Speicher (STBI_MALLOC) */
        if (!q) return NULL;
        px = q; pw = tw; ph = th;
    }
    *w = pw; *h = ph;
    return px;
}
#endif
static SDL_Surface *bild_verkleinert_wh(const unsigned char *px, int w, int h, int ow, int oh);
static SDL_Surface *bild_verkleinert(const unsigned char *px, int w, int h, int s) { return bild_verkleinert_wh(px, w, h, s, s); }
/* NEU 2.0 (Neuentwurf 26.12.2026): auf ow x oh - für Aufnahmen im 16:9-Vollbild (nichts abgeschnitten) */
static SDL_Surface *bild_verkleinert_wh(const unsigned char *px, int w, int h, int ow, int oh)   /* Flächenmittel, auf den Kartengrund gelegt */
{
    SDL_Surface *o = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!o) return NULL;
    const unsigned hr = (F_KARTE2 >> 16) & 255, hg = (F_KARTE2 >> 8) & 255, hb = F_KARTE2 & 255;
    /* NEU 2.0 (F-051, 30.12.2026, Entwurfsregel 1 "nie beschnitten und nie verzerrt"): passt das Seitenverhältnis nicht (Spielstand- und PS4-Trophäen-Bilder
     * sind 16:9, die Fläche quadratisch), kommt das Bild ganz in die Mitte, darüber und darunter bleibt es dunkel wie der Rahmen der Info-Karte - wie object-fit:contain im Browser */
    #define S_BILDRAND 0x0D1119u
    int bx = 0, by = 0, bw = ow, bh = oh; long long vb = (long long)w * oh, vh = (long long)h * ow, vd = vb > vh ? vb - vh : vh - vb;
    const unsigned rr = (S_BILDRAND >> 16) & 255, rg = (S_BILDRAND >> 8) & 255, rb = S_BILDRAND & 255;
    if (vd * 50 > vb) { if (vb > vh) { bh = (int)(vh / w); if (bh < 1) bh = 1; by = (oh - bh) / 2; } else { bw = (int)(vb / h); if (bw < 1) bw = 1; bx = (ow - bw) / 2; } }
    for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) {
        if (x < bx || x >= bx + bw || y < by || y >= by + bh) { Uint8 *z = (Uint8 *)o->pixels + y * o->pitch + x * 4; z[0] = (Uint8)rr; z[1] = (Uint8)rg; z[2] = (Uint8)rb; z[3] = 255; continue; }
        int x0 = (x - bx) * w / bw, x1 = (x - bx + 1) * w / bw, y0 = (y - by) * h / bh, y1 = (y - by + 1) * h / bh;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        unsigned long r = 0, g = 0, b = 0, a = 0, n = 0;
        for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) {
            const unsigned char *q = px + ((size_t)yy * (size_t)w + (size_t)xx) * 4;
            r += (unsigned long)q[0] * q[3]; g += (unsigned long)q[1] * q[3]; b += (unsigned long)q[2] * q[3]; a += q[3]; n++;
        }
        unsigned long am = a / n;
        Uint8 *z = (Uint8 *)o->pixels + y * o->pitch + x * 4;
        z[0] = (Uint8)((r / n + hr * (255 - am)) / 255); z[1] = (Uint8)((g / n + hg * (255 - am)) / 255); z[2] = (Uint8)((b / n + hb * (255 - am)) / 255); z[3] = 255;
    }
    SDL_Surface *c = SDL_ConvertSurface(o, ziel->format, 0);
    SDL_FreeSurface(o);
    return c;
}
/* NEU 1.0.7 (Prüfung 02.11.2026): Abmessungen vor dem Entpacken prüfen - eine kaputte icon0.png mit riesiger Breite könnte sonst beim
 * Verkleinern über den Puffer hinaus lesen. icon0.png ist normal 512 x 512. Gibt d immer frei. */
static unsigned char *bild_entpacken(unsigned char *d, size_t n, int *w, int *h)
{
    int iw = 0, ih = 0, ic = 0;
    if (!d || n == 0 || n > 4u * 1024 * 1024 || !stbi_info_from_memory(d, (int)n, &iw, &ih, &ic) || iw <= 0 || ih <= 0 || iw > 4096 || ih > 4096) { free(d); return NULL; }
    /* NEU 1.0.9 (Codex-Prüfung 145, P2): JPEG (Kachelbild des Payload Managers) nur bis 1024 x 1024 Pixel und 2 MB - ein großes,
     * progressives JPEG bräuchte beim Entpacken ein Vielfaches an Speicher und Zeit im Hauptfaden. Kachelbilder sind 512 oder 1024 groß. */
    if (n >= 2 && d[0] == 0xFF && d[1] == 0xD8 && (n > 2u * 1024 * 1024 || iw > 1024 || ih > 1024)) { free(d); return NULL; }
    int c; unsigned char *px = stbi_load_from_memory(d, (int)n, w, h, &c, 4);
    free(d);
    if (px && *w > 0 && *h > 0) {
        /* NEU 1.0.9 (PS5-Test 09.11.2026 18:58, Patch Manager ILNY26228: icon0.png 128 x 128, nur Schwarz): ein Bild aus einer einzigen
         * Farbe zeigt nichts - dann wie ohne Bild (das Symbol bzw. die nächste Bildquelle), am Fernseher und im Browser */
        const uint32_t *q = (const uint32_t *)px; size_t m = (size_t)*w * (size_t)*h, i = 1;
        while (i < m && q[i] == q[0]) i++;
        if (i < m) return px;
    }
    if (px) stbi_image_free(px);
    return NULL;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86: "wenn das Spiel nicht mehr da ist, zumindest noch das Bild"): Bilder ohne Kachel, nur gelesen.
 *  - Trophäen-Liste eines PS4-Spiels: ICON0.PNG aus /user/trophy/conf/<NPWR>/TROPHY.TRP (Kopf "DC A2 4D 00", Einträge zu 64 Byte ab 0x60:
 *    Name, Stelle, Größe, Kennzeichen - genommen wird nur ein unverschlüsselter Eintrag, Kennzeichen 0)
 *  - Spielstände: das Bild, das Sony zu jedem Spielstand ablegt (/user/home/<Benutzer>/savedata_meta/user/<Kennung>/<Name>_icon0.png) */
static uint32_t bild_be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static unsigned long long bild_be64(const unsigned char *p) { return (unsigned long long)bild_be32(p) << 32 | bild_be32(p + 4); }
static unsigned char *datei_stueck(const char *pfad, unsigned long long ab, size_t n)
{
    char p[1024]; int pl;
#ifdef VORSCHAU
    const char *w = getenv("VORSCHAU_WURZEL"); pl = snprintf(p, sizeof p, "%s%s", w ? w : "", pfad);
#else
    pl = snprintf(p, sizeof p, "%s", pfad);
#endif
    if (pl < 0 || (size_t)pl >= sizeof p) return NULL;          /* Codex-Prüfung 132: nie einen gekürzten Pfad öffnen */
    /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): das Bild einer Spieldatei liegt oft weit hinten im Abbild - bis LONG_MAX (PS5: 64 Bit) */
    if (n == 0 || n > 4u * 1024 * 1024 || ab > (unsigned long long)LONG_MAX) return NULL;
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    unsigned char *d = malloc(n);
    if (d && (fseek(f, (long)ab, SEEK_SET) != 0 || fread(d, 1, n, f) != n)) { free(d); d = NULL; }
    fclose(f);
    return d;
}
static unsigned char *trp_bild_aus(const char *p, unsigned long long b, size_t *n);
static unsigned char *trp_bild(const char *npwr, size_t *n)
{
    char p[160]; snprintf(p, sizeof p, "/user/trophy/conf/%s/TROPHY.TRP", npwr);
    return trp_bild_aus(p, 0, n);
}
/* 2.0 (Punkt 8): dieselbe Datei auch aus dem Archiv einer Sicherung - b = Stelle der TROPHY.TRP im Archiv */
static unsigned char *trp_bild_aus(const char *p, unsigned long long b, size_t *n)
{
    unsigned char *k = datei_stueck(p, b, 0x60);
    if (!k) return NULL;
    uint32_t kennung = bild_be32(k), anz = bild_be32(k + 0x10), gr = bild_be32(k + 0x14);
    free(k);
    if (kennung != 0xDCA24D00u || anz == 0 || anz > 4096 || gr != 0x40) return NULL;
    unsigned char *tab = datei_stueck(p, b + 0x60, (size_t)anz * 0x40), *bild = NULL;
    for (uint32_t i = 0; tab && i < anz; i++) {
        const unsigned char *e = tab + (size_t)i * 0x40;
        if (memcmp(e, "ICON0.PNG", 10) != 0) continue;
        unsigned long long ab = bild_be64(e + 32), len = bild_be64(e + 40);
        if (bild_be32(e + 48) != 0 || len < 8 || len > 4u * 1024 * 1024) break;
        bild = datei_stueck(p, b + ab, (size_t)len);
        if (bild && memcmp(bild, "\x89PNG", 4) != 0) { free(bild); bild = NULL; }
        if (bild) *n = (size_t)len;
        break;
    }
    free(tab);
    return bild;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): Bild einer PS5-Trophäen-Liste aus /user/trophy2/nobackup/conf/<NPWR>/TROPHY.UCP - Aufbau wie
 * TROPHY.TRP (Kopf "B2 28 C6 0A", Gesamtlänge, Zahl der Einträge, Eintragsgröße 0x40; je Eintrag Name, Stelle, Größe, Kennzeichen 0), die
 * Bilder offen als PNG (auf da_Chris86s PS5 nachgesehen). Genommen wird icon0_<Sprache der Oberfläche>.png, sonst en-US, en-GB, icon0.png,
 * sonst das erste andere icon0*.png. Nur lesen. */
static unsigned char *ucp_bild_aus(const char *p, unsigned long long b, size_t *n);
static unsigned char *ucp_bild(const char *npwr, size_t *n)
{
    char p[160]; snprintf(p, sizeof p, "/user/trophy2/nobackup/conf/%s/TROPHY.UCP", npwr);
    return ucp_bild_aus(p, 0, n);
}
static unsigned char *ucp_bild_aus(const char *p, unsigned long long b, size_t *n)   /* 2.0 (Punkt 8): b = Stelle im Archiv einer Sicherung */
{
    unsigned char *k = datei_stueck(p, b, 0x60);
    if (!k) return NULL;
    uint32_t kennung = bild_be32(k), anz = bild_be32(k + 0x10), gr = bild_be32(k + 0x14);
    unsigned long long gesamt = bild_be64(k + 0x08);
    free(k);
    if (kennung != 0xB228C60Au || anz == 0 || anz > 4096 || gr != 0x40 || gesamt < 0x60 + (unsigned long long)anz * 0x40) return NULL;
    unsigned char *tab = datei_stueck(p, b + 0x60, (size_t)anz * 0x40), *bild = NULL;
    if (!tab) return NULL;
    const char *wunsch[4] = { T("icon0_de-DE.png", "icon0_en-US.png"), "icon0_en-US.png", "icon0_en-GB.png", "icon0.png" };
    int beste = 99; unsigned long long ab = 0, len = 0;
    for (uint32_t i = 0; i < anz; i++) {
        const unsigned char *e = tab + (size_t)i * 0x40;
        char name[33]; memcpy(name, e, 32); name[32] = 0;
        size_t nl = strlen(name);
        int rang = -1;
        for (int w = 0; w < 4; w++) if (!strcmp(name, wunsch[w])) { rang = w; break; }
        if (rang < 0 && nl > 9 && !strncmp(name, "icon0", 5) && !strcmp(name + nl - 4, ".png")) rang = 4;
        if (rang < 0 || rang >= beste || bild_be32(e + 48) != 0) continue;
        unsigned long long a = bild_be64(e + 32), l = bild_be64(e + 40);
        if (l < 8 || l > 4u * 1024 * 1024 || a < 0x60 || a > gesamt || l > gesamt - a) continue;
        beste = rang; ab = a; len = l;
    }
    free(tab);
    if (beste == 99) return NULL;
    bild = datei_stueck(p, b + ab, (size_t)len);
    if (bild && memcmp(bild, "\x89PNG", 4) != 0) { free(bild); bild = NULL; }
    if (bild) *n = (size_t)len;
    return bild;
}
/* NEU 2.0 (Funktionsplan Punkt 8): Bild eines Spiels ohne Kachel aus der Sicherung (ablauf_bild_sicherung: "pfad\nab\nlänge\ntyp") -
 * u/t = Trophäen-Liste PS5/PS4 (Bild icon0 darin), j = Vorschau einer einzelnen Aufnahme (nur zu "AUF...", nie als Bild eines Spiels). Nur lesen. */
static unsigned char *sicherung_bild(const char *id, size_t *n)
{
    const char *sp = ablauf_bild_sicherung(id); if (!sp) return NULL;
    char p[600]; unsigned long long ab = 0, len = 0; char typ = 0;
    const char *z1 = strchr(sp, '\n'); if (!z1 || (size_t)(z1 - sp) >= sizeof p) return NULL;
    memcpy(p, sp, (size_t)(z1 - sp)); p[z1 - sp] = 0;
    if (sscanf(z1 + 1, "%llu\n%llu\n%c", &ab, &len, &typ) != 3) return NULL;
    if (typ == 'u') return ucp_bild_aus(p, ab, n);
    if (typ == 't') return trp_bild_aus(p, ab, n);
    if (typ != 'j' || strncmp(id, "AUF", 3) || len < 8 || len > 4u * 1024 * 1024) return NULL;
    unsigned char *d = datei_stueck(p, ab, (size_t)len);
    if (d) *n = (size_t)len;
    return d;
}
static kern *K;
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): Spieldatei oder Spiel-Ordner ohne Kachel - das Bild aus dem Spiel selbst. Wo es liegt, hat die
 * Suche gemerkt (BILD_ORT: "Pfad\nAnfang\nLänge", Länge 0 = die ganze Datei icon0.png eines Spiel-Ordners); gelesen wird es nur hier.
 * NEU 1.0.9 (#144): vierte Zeile "pfsc <Anfang> <Länge>" - das Bild liegt in einem gepackten Abbild (.ffpfsc), Anfang ist dann die Stelle
 * im entpackten Abbild; gelesen wird es über kern_pfsc (nur die nötigen 64-KB-Blöcke). Zerlegt wird BILD_ORT seit der Codex-Prüfung 130
 * im Kern (kern_bild_ort_lesen, dort im Test geprüft). NEU #149: Zeile "teile ..." - das Bild liegt in Stücken; gepackt oder in Stücken
 * liest es der Kern (kern_bild_lesen, ebenfalls im Test geprüft). */
static unsigned char *spiel_bild(const char *id, size_t *n)
{
    kern_bild_ort b;
    if (!K || !mt_hat(&K->BILD_ORT, id) || !kern_bild_ort_lesen(mt_hole(&K->BILD_ORT, id), &b)) return NULL;
    size_t m = 0; unsigned char *d;
    if (b.b64) {                                                /* NEU 1.1: Bild aus dem Katalog eines Payload-Verwalters (base64, PNG oder JPEG) */
        unsigned char *t = datei_stueck(b.pfad, b.ab, (size_t)b.len);
        if (t) {   /* Codex-Prüfung 335: hat sich der Katalog seit der Suche geändert, kein Bild */
            unsigned char sh[32]; char hx[65];
            kern_sha256(t, (size_t)b.len, sh); for (int i = 0; i < 32; i++) snprintf(hx + 2 * i, 3, "%02x", sh[i]);
            if (strcmp(hx, b.b64sum)) { free(t); t = NULL; }
        }
        d = t ? kern_bild_b64(t, (size_t)b.len, &m) : NULL;
        free(t);
        if (d && !(m >= 8 && (!memcmp(d, "\x89PNG", 4) || (d[0] == 0xFF && d[1] == 0xD8)))) { free(d); d = NULL; }
        if (d) *n = m;
        return d;
    }
    if (b.gepackt || b.teile_n) {                               /* NEU 1.0.9: im gepackten Abbild und/oder in Stücken (#149) */
        char p[1100]; int pl;
#ifdef VORSCHAU
        const char *w = getenv("VORSCHAU_WURZEL"); pl = snprintf(p, sizeof p, "%s%s", w ? w : "", b.pfad);
#else
        pl = snprintf(p, sizeof p, "%s", b.pfad);
#endif
        if (pl < 0 || (size_t)pl >= sizeof p) return NULL;          /* Codex-Prüfung 131: nie einen gekürzten Pfad öffnen */
        d = kern_bild_lesen(p, &b); m = (size_t)b.len;
    }
    else if (b.len == 0) d = datei_lesen(b.pfad, &m);
    else { if (b.len < 8 || b.len > 4u * 1024 * 1024) return NULL; d = datei_stueck(b.pfad, b.ab, (size_t)b.len); m = (size_t)b.len; }
    if (d && (m < 8 || memcmp(d, "\x89PNG", 4) != 0)) { free(d); d = NULL; }
    if (d) *n = m;
    return d;
}
/* Sonys Vorschaubild einer Aufnahme (/user/av_contents/thumbnails/photo/<App>/<Kennung>/<Ordner>/<Name>.jpeg, auf der Original-.24 FW 14.42: JPEG
 * 1920 x 1080, Baseline, etwa 0,6 MB). Größer als ein Kachelbild - darum nur Baseline-JPEG (progressive bräuchten beim Entpacken ein Vielfaches,
 * Codex-Prüfung 145), höchstens 1920 Pixel und 2 MB, gleich auf höchstens 512 Pixel Breite verkleinert. Nur lesen. Bis 30.12.2026 stand es auch als
 * Bild eines Spiels ohne Kachel da (aufnahme_bild) - gegen die Bildregel vom 26.12.2026 (E-2612-09: nie eine Aufnahme), F-054 */
/* NEU 2.0 (da_Chris86 27.12.2026 19:15, F-028: "bei GTA 6 sehe ich die Screenshots, bei Red Dead Redemption nicht"): von HDR-Aufnahmen legt die PS5
 * oft nur ein JPEG-XR ab (.jxr) - jxr_lesen entpackt es (fremd/jxrlib). Alles andere bleibt beim JPEG-Weg */
static void *bild_speicher(size_t n) { return STBI_MALLOC(n); }   /* wird mit stbi_image_free freigegeben */
static bool ist_jxr(const unsigned char *d, size_t n) { return n > 32 && d[0] == 'I' && d[1] == 'I' && d[2] == 0xBC; }
static bool jpeg_baseline(const unsigned char *d, size_t n, int *iw, int *ih)
{
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) return false;
    size_t i = 2;
    while (i + 9 < n) {
        if (d[i] != 0xFF) return false;
        unsigned char m = d[i + 1];
        if (m == 0xFF) { i++; continue; }
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { i += 2; continue; }
        size_t l = (size_t)d[i + 2] << 8 | d[i + 3];
        if (m == 0xC0 || m == 0xC1) { *ih = d[i + 5] << 8 | d[i + 6]; *iw = d[i + 7] << 8 | d[i + 8]; return true; }
        if (m >= 0xC2 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) return false;   /* progressiv oder anderes Verfahren */
        if (m == 0xDA || l < 2) return false;
        i += 2 + l;
    }
    return false;
}
/* NEU 2.0 (B5/B10): ein bestimmtes Vorschaubild (Sonys JPEG unter /user/av_contents/thumbnails) - wie oben geprüft, mittlerer Ausschnitt;
 * breit (Neuentwurf 26.12.2026, Raster der Aufnahmen): das ganze Bild, nur verkleinert (höchstens 512 Pixel breit) */
static unsigned char *aufnahme_bild_aus(unsigned char *d, size_t n, const char *best, int *w, int *h, bool breit);   /* gibt d frei */
static unsigned char *aufnahme_bild_datei_x(const char *best, int *w, int *h, bool breit) { size_t n = 0; unsigned char *d = datei_lesen(best, &n); return aufnahme_bild_aus(d, n, best, w, h, breit); }
static unsigned char *aufnahme_bild_aus(unsigned char *d, size_t n, const char *best, int *w, int *h, bool breit)
{
    int iw = 0, ih = 0, sw = 0, sh = 0, c = 0; bool jx = d && ist_jxr(d, n); unsigned char *px = NULL;
    if (jx && n <= 2u * 1024 * 1024) px = jxr_lesen(d, n, 1920, bild_speicher, &sw, &sh);
    if (jx ? !px : !d || n > 2u * 1024 * 1024 || !jpeg_baseline(d, n, &iw, &ih) || iw <= 0 || ih <= 0 || iw > 1920 || ih > 1920) {
        /* Konsole .43 26.12.2026: Vorschaubilder fehlten ohne jede Zeile im Protokoll - jetzt je Datei einmal Pfad und Grund (Pfad ohne Kontoname) */
        static unsigned long long gemeldet[64]; static int ng;
        unsigned long long hs = 1469598103934665603ULL; for (const char *c = best; *c; c++) { hs ^= (unsigned char)*c; hs *= 1099511628211ULL; }
        bool schon = false; for (int i = 0; i < ng && i < 64; i++) if (gemeldet[i] == hs) schon = true;
        if (!schon) {
            gemeldet[ng++ % 64] = hs; char m[700];
            snprintf(m, sizeof m, "Vorschaubild nicht geladen: %s – %s", best, !d ? "nicht lesbar" : n > 2u * 1024 * 1024 ? "größer als 2 MB" : jx ? "HDR-Bild (JPEG XR) nicht lesbar"
                     : !jpeg_baseline(d, n, &iw, &ih) ? "kein einfaches JPEG (progressiv oder anderes Format)" : "größer als 1920 Pixel");
            plattform_protokoll_zeile(m);
        }
        free(d); return NULL;
    }
    if (!jx) px = stbi_load_from_memory(d, (int)n, &sw, &sh, &c, 4);
    free(d);
    if (!px || sw <= 0 || sh <= 0) { if (px) stbi_image_free(px); return NULL; }
    /* Prüfung 744 (P3-5): Kacheln sind quadratisch - der mittlere Ausschnitt statt eines gestauchten 16:9-Bildes */
    int sq = sw < sh ? sw : sh, ox = (sw - sq) / 2, oy = (sh - sq) / 2;
    int fk = ((breit ? sw : sq) + 511) / 512; if (fk < 1) fk = 1;
    int tw = sq / fk, th = sq / fk;
    if (breit) { ox = 0; oy = 0; tw = sw / fk; th = sh / fk; }
    unsigned char *o = (tw > 0 && th > 0) ? STBI_MALLOC((size_t)tw * (size_t)th * 4) : NULL;
    if (!o) { stbi_image_free(px); return NULL; }
    for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
        unsigned s[4] = { 0, 0, 0, 0 };
        for (int yy = 0; yy < fk; yy++) { const unsigned char *q = px + ((size_t)(oy + y * fk + yy) * (size_t)sw + (size_t)(ox + x * fk)) * 4;
            for (int xx = 0; xx < fk; xx++, q += 4) { s[0] += q[0]; s[1] += q[1]; s[2] += q[2]; s[3] += q[3]; } }
        unsigned char *z = o + ((size_t)y * (size_t)tw + (size_t)x) * 4; unsigned f2 = (unsigned)(fk * fk);
        z[0] = (unsigned char)(s[0] / f2); z[1] = (unsigned char)(s[1] / f2); z[2] = (unsigned char)(s[2] / f2); z[3] = (unsigned char)(s[3] / f2);
    }
    stbi_image_free(px);
    {   /* Prüfung 744 (P3-5): einfarbig (z. B. schwarzes Bild) zeigt nichts - wie bild_entpacken: dann kein Bild */
        const uint32_t *q = (const uint32_t *)o; size_t m = (size_t)tw * (size_t)th, i = 1;
        while (i < m && q[i] == q[0]) i++;
        if (i >= m) { stbi_image_free(o); return NULL; }
    }
    *w = tw; *h = th;
    return o;
}
/* F-056 (30.12.2026): "AUF..." - von der PS5 (Suche, k->AUFN_BILD); ist die Aufnahme dort weg, aus der Sicherung. Vorher zwölfmal dasselbe Symbol beim Zurückholen */
static unsigned char *aufnahme_bild(const char *id, int *w, int *h, bool breit)
{
    const char *p = K ? (const char *)mt_hole(&K->AUFN_BILD, id) : NULL; unsigned char *px = p ? aufnahme_bild_datei_x(p, w, h, breit) : NULL;
    if (px) return px;
    size_t n = 0; unsigned char *d = sicherung_bild(id, &n);
    char nm[48]; snprintf(nm, sizeof nm, "Sicherung %s", id);   /* Prüfung 785 P3-3: im Protokoll steht, welche */
    return d ? aufnahme_bild_aus(d, n, nm, w, h, breit) : NULL;
}
static unsigned char *spielstand_bild(const char *id, size_t *n)
{
    const char *wz = "";
#ifdef VORSCHAU
    { const char *v = getenv("VORSCHAU_WURZEL"); if (v) wz = v; }
#endif
    char hp[1024]; snprintf(hp, sizeof hp, "%s/user/home", wz);
    DIR *hd = opendir(hp); if (!hd) return NULL;
    struct dirent *he; unsigned char *bild = NULL; int nh = 0;
    static const char *const SD[2] = { "savedata_meta", "savedata_prospero_meta" };
    while (!bild && (he = readdir(hd)) != NULL && nh < 16) {
        if (he->d_name[0] == '.') continue;
        nh++;
        for (int s = 0; s < 2 && !bild; s++) {
            char o[1024]; snprintf(o, sizeof o, "%s/user/home/%s/%s/user/%s", wz, he->d_name, SD[s], id);
            DIR *od = opendir(o); if (!od) continue;
            char best[256] = ""; struct dirent *oe; int no = 0;
            while ((oe = readdir(od)) != NULL && no++ < 256) {
                size_t l = strlen(oe->d_name);
                if (l < 9 || l >= sizeof best || strcmp(oe->d_name + l - 9, "icon0.png") != 0) continue;
                if (!best[0] || strcmp(oe->d_name, best) < 0) snprintf(best, sizeof best, "%s", oe->d_name);   /* immer dasselbe Bild */
            }
            closedir(od);
            if (!best[0]) continue;
            char p[1024]; snprintf(p, sizeof p, "/user/home/%s/%s/user/%s/%s", he->d_name, SD[s], id, best);
            bild = datei_lesen(p, n);
        }
    }
    closedir(hd);
    return bild;
}
/* NEU 1.1 (PS5-Test 16.11.2026 18:15, Patch Manager: Kachelbild nur Schwarz, sein Download hat ein Bild): gemerkt, zu welcher Kennung
 * sich KEIN Bild laden ließ - dann nimmt block_bild das Bild eines Teils. Nur Hauptfaden (Fernseher und fern_bilder). */
#define BILD_FEHLT_MAX 256
static char bild_fehlt_id[BILD_FEHLT_MAX][16]; static int bild_fehlt_n;
/* NEU 1.3 ("Erst messen, dann beschleunigen"): Zeiten fürs Protokoll - Tastendruck bis Bild, Zeichnen, Browser-Daten, Kachelbilder.
 * Nur gezählt; die Zusammenfassung schreibt mess_bericht (nach dem Nachschauen, beim Speichern des Protokolls und am Ende). */
static uint64_t mess_ms(void) { struct timespec t; if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) return 0; return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
typedef struct { unsigned n, langsam; uint64_t summe, max; } mess_wert;
static mess_wert MW_TASTE, MW_BILD, MW_FERN, MW_KACHEL;
/* NEU 1.3 (da_Chris86 19.11.2026: TV-App etwa 1 s hinter dem Browser): einzelne Zeiten ins Kernel-Protokoll (Port 3232) - nur Testfassungen */
#if defined(NUR_LESEN) || defined(VORSCHAU)
#define ZM(...) printf(__VA_ARGS__)
#else
#define ZM(...) ((void)0)
#endif
static uint64_t zm_befehl;
#ifdef HINTERGRUND
#define OHNE_BILD 1   /* NEU 1.3: niemand sieht das Bild des Hintergrunds - gezeichnet wird nur, wenn sich etwas ändert, ohne Laufschrift und Ringe */
#else
#define OHNE_BILD 0
#endif   /* Hintergrund: wann der letzte Befehl (Browser oder TV-App) ankam - 0: keiner offen */
static pthread_mutex_t mess_m = PTHREAD_MUTEX_INITIALIZER;
static uint64_t mess_start = 0, mess_taste_ab = 0; static bool mess_erstes_bild = false;
static void mess_dazu(mess_wert *w, uint64_t d, uint64_t grenze)
{
    pthread_mutex_lock(&mess_m);
    w->n++; w->summe += d; if (d > w->max) w->max = d; if (d > grenze) w->langsam++;
    pthread_mutex_unlock(&mess_m);
}
static bool bild_fehlt(const char *id) { for (int i = 0; id && i < bild_fehlt_n; i++) if (!strcmp(bild_fehlt_id[i], id)) return true; return false; }
static unsigned char *kachelbild_laden_innen(const char *id, int *w, int *h);
static unsigned char *kachelbild_laden(const char *id, int *w, int *h)
{
    uint64_t mess_a = mess_ms();
    unsigned char *px = kachelbild_laden_innen(id, w, h);
    mess_dazu(&MW_KACHEL, mess_ms() - mess_a, 100);   /* NEU 1.3 */
#ifdef VORSCHAU   /* NEU 1.3 (nur PC-Vorschau): welches Bild sich nicht laden ließ - für die Bildprüfung am PC */
    if (!px && !bild_fehlt(id)) { const char *bo = K && mt_hat(&K->BILD_ORT, id) ? (const char *)mt_hole(&K->BILD_ORT, id) : ""; char kz[200]; snprintf(kz, sizeof kz, "%s", bo); for (char *c = kz; *c; c++) if (*c == '\n') *c = '|'; printf("VORSCHAU kein Bild: %s [%s]\n", id, kz); }
#endif
    if (!px && strlen(id) < 16 && !bild_fehlt(id) && bild_fehlt_n < BILD_FEHLT_MAX) snprintf(bild_fehlt_id[bild_fehlt_n++], 16, "%s", id);
    return px;
}
#if defined(ANZEIGE) && (defined(PS5_APP) || defined(VORSCHAU))
static unsigned char *az_bild_holen(const char *id, size_t *n);   /* anzeige.h */
#endif
static unsigned char *kachelbild_laden_innen(const char *id, int *w, int *h)
{
#if defined(ANZEIGE) && defined(PS5_APP)
    /* NEU 1.4: die App mit eigener Kachel darf die Bilder der PS5 nicht selbst lesen (Sandkasten) - sie holt sie vom Hintergrund,
     * genau wie die Browser-Seite (/bild) */
    { size_t n = 0; unsigned char *d = az_bild_holen(id, &n); return d ? bild_entpacken(d, n, w, h) : NULL; }
#endif
#if defined(ANZEIGE) && defined(VORSCHAU)
    if (!strncmp(id, "AUF", 3) || !strncmp(id, "AUB", 3)) { size_t n = 0; unsigned char *d = az_bild_holen(id, &n); return d ? bild_entpacken(d, n, w, h) : NULL; }
#endif
#ifndef PS5_APP
    /* NEU 2.0 (Neuentwurf 26.12.2026): "PIC_<Kennung>" = das breite Startbildschirm-Bild (pic0) für die Info-Karte der geöffneten Kachel */
    if (!strncmp(id, "PIC_", 4) && strlen(id) < 24) return pic0_laden(id + 4, w, h);
#endif
    /* NEU 2.0 (B5/B10): Vorschau einer einzelnen Aufnahme - Kennung "AUF..." aus der Suche (k->AUFN_BILD), nur Sonys JPEG */
    if (!strncmp(id, "AUF", 3)) return aufnahme_bild(id, w, h, false);
    /* NEU 2.0 (Neuentwurf 26.12.2026): "AUB..." = dieselbe Aufnahme als ganzes 16:9-Bild (Raster der Aufnahmen) */
    if (!strncmp(id, "AUB", 3) && strlen(id) < 24) { char a[24]; snprintf(a, sizeof a, "AUF%s", id + 3); return aufnahme_bild(a, w, h, true); }
    /* NEU 1.3 (Punkt 5): Playdens Bilderspeicher /user/data/playden/art (= /data/playden/art) - Steam-Spiele als <Nummer>_600x900.jpg (Titelbild), <Nummer>_logo.png
     * (Quelle: playden-ps5 src/homebrew/artwork_backend.cpp CacheFileName, src/library/store.cpp ToKey). Nur lesen. */
    if (!strncmp(id, "PLD", 3) && id[3] >= '0' && id[3] <= '9') {   /* PS5-Test 19.11.2026: nicht PLDM00001 (Payload Manager) */
        static const char *const NAMEN[2] = { "%s_600x900.jpg", "%s_logo.png" };
        for (int i = 0; i < 2; i++) {
            char nm[40], p[96]; snprintf(nm, sizeof nm, NAMEN[i], id + 3); snprintf(p, sizeof p, "/user/data/playden/art/%s", nm);
            size_t n = 0; unsigned char *d = datei_lesen(p, &n);
            if (!d) continue;
            unsigned char *px = bild_entpacken(d, n, w, h);
            if (px) return px;
        }
        return NULL;
    }
    if (!strncmp(id, "NPWR", 4)) {   /* NEU 1.0.8: PS4 (TROPHY.TRP), sonst PS5 (TROPHY.UCP, PS5-Test 07.11.2026 16:31) */
        size_t n = 0; unsigned char *d = trp_bild(id, &n);
        if (!d) d = ucp_bild(id, &n);
        if (!d) d = sicherung_bild(id, &n);   /* NEU 2.0 (Punkt 8): Liste nicht mehr auf der PS5 - aus der Sicherung */
        unsigned char *px = d ? bild_entpacken(d, n, w, h) : NULL; if (px) return px;
        const char *kk = K && mt_hat(&K->NPWR_KACHEL, id) ? (const char *)mt_hole(&K->NPWR_KACHEL, id) : NULL;   /* F-050: ohne Bild in der Liste das des Spiels */
        return kk && strncmp(kk, "NPWR", 4) ? kachelbild_laden_innen(kk, w, h) : NULL;
    }
    /* NEU 1.0.8 (F5, da_Chris86s Bilder vom 04.11.2026): auch Kacheln, deren App unter /system_ex/app liegt (z. B. Startordner von Tools), und
     * Apps auf M.2 oder erweitertem Speicher */
    const char *wege[6] = { "/user/appmeta/%s/icon0.png", "/system_data/priv/appmeta/%s/icon0.png", "/user/app/%s/sce_sys/icon0.png",
                            "/system_ex/app/%s/sce_sys/icon0.png", "/mnt/ext1/user/app/%s/sce_sys/icon0.png", "/mnt/ext0/user/app/%s/sce_sys/icon0.png" };
    for (int i = 0; i < 6; i++) {
        char p[256]; snprintf(p, sizeof p, wege[i], id);
        size_t n = 0; unsigned char *d = datei_lesen(p, &n);
        if (!d) continue;
        unsigned char *px = bild_entpacken(d, n, w, h);
        if (px) return px;
    }
    {   /* NEU 1.9 (da_Chris86 20.12.2026): Bild einer App, die gerade nicht auf der PS5 ist, aus der Sicherung (kern bilder_holen) */
        const char *bo = ablauf_bilder_ordner();
        if (bo && bo[0]) {
            char p[512]; snprintf(p, sizeof p, "%s/%s.png", bo, id);
            size_t n = 0; unsigned char *d = datei_lesen(p, &n);
            if (d) { unsigned char *px = bild_entpacken(d, n, w, h); if (px) return px; }
        }
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): ohne Kachel das Bild aus der Spieldatei bzw. dem Spiel-Ordner (spiel_bild) */
    { size_t n = 0; unsigned char *d = spiel_bild(id, &n); if (d) { unsigned char *px = bild_entpacken(d, n, w, h); if (px) return px; } }
    /* NEU 1.0.8 (PS5-Test 07.11.2026): ohne Kachel das Bild eines Spielstands derselben Kennung (meist das Bild des Spiels) */
    if (!strncmp(id, "CUSA", 4) || !strncmp(id, "PPSA", 4)) { size_t n = 0; unsigned char *d = spielstand_bild(id, &n); if (d) { unsigned char *px = bild_entpacken(d, n, w, h); if (px) return px; } }
    /* NEU 2.0 (Funktionsplan Punkt 8, da_Chris86 26.12.2026): Spiel nicht mehr auf der PS5 - Bild aus der Sicherung (Trophäen-Liste) */
    { size_t n = 0; unsigned char *d = sicherung_bild(id, &n); if (d) { unsigned char *px = bild_entpacken(d, n, w, h); if (px) return px; } }
    return NULL;
}
#define BILDER_MAX 2048   /* NEU 1.4 (23.11.2026): bis 2048 Listenbilder - groesste gemeldete Konsole ~1000 Titel, mit Reserve (je ~24 Byte Verweis) */
static struct { char id[16]; SDL_Surface *b; } bilder[BILDER_MAX];
static int bilder_n = 0, bilder_neu = 0;          /* bilder_neu: in diesem Bild schon geladen */
static char gross_id[16]; static SDL_Surface *gross_b; static int gross_s;
/* 1.3: mit eigener Arena - auch aus dem Arbeitsfaden (erg_erfassen); bild_kennung(f) nimmt wie bisher die Arena der Oberfläche */
static const char *bild_kennung_in(arena *ba, const eintrag *f)
{
    if (f->AufnBild && f->AufnBild[0]) return f->AufnBild;   /* NEU 2.0 (B5/B10): eine einzelne Aufnahme zeigt ihr eigenes Vorschaubild */
    if (f->KachelId && f->KachelId[0]) return f->KachelId;
    if (f->SmDatei && f->SmKachel && f->SmKachel->KachelId) return f->SmKachel->KachelId;
    /* NEU 1.1 (da_Chris86 16.11.2026 15:54: "die Kacheln könnte man auch mit Bild machen, bei Save Games zumindest"): Spielstände eines
     * Playden-Spiels zeigen das Bild seiner Kachel (FAKE78xxx, gesetzt in kern_suche.c playden_spiele_innen) */
    if (f->PlSpst && f->PlSpst[0]) return f->PlSpst;
    /* NEU 1.3 (Punkt 5, da_Chris86 17.11.2026): Spielstände eines gelöschten Playden-Spiels (PlSpst "", Ordner games/steam-<Nummer>.kept bzw.
     * .saves) - das Bild aus Playdens eigenem Bilderspeicher (kachelbild_laden_innen "PLD<Steam-Nummer>") */
    if (f->PlSpst) for (int j = 0; j < f->PfadeBasis.n; j++) {
        htreffer mp = h_mt(ba, f->PfadeBasis.e[j], "/playden/games/steam-(\\d{1,8})(?:\\.kept|\\.saves)?(?:/|$)");
        if (mp.ok) return a_fmt(ba, "PLD%s", mp.gr[1]);
    }
    const char *tx = f->TextBasis ? f->TextBasis : (f->Text ? f->Text : "");
    /* NEU 1.0.8 (Codex-Prüfungen 111 bis 113): Spieldatei oder Spiel-Ordner ohne Kachel - die Kennung, zu der der gelesene Name gehört
     * ("[Spiel: Name (PPSA…)]", kern_suche.c spiel_zusatz), geht vor jeder Nummer im Dateinamen und vor der Kachel eines Blocks, unter dem
     * die Datei steht. Nur bei Spieldateien; genommen wird der letzte solche Zusatz (er steht hinter dem Dateinamen), er endet vor dem
     * nächsten "  [" oder am Textende - im Namen selbst steht nie "  [" (spiel_zusatz fasst Leerzeichen zusammen) */
    htreffer m;
    if (f->Art == ART_ABBILD) {
        m = h_mt(ba, tx, VERB(ba, "^.*\\[", kern_spiel_marke_rx(ba), ": .*?\\(([A-Z]{4}\\d{5})\\)\\](?=  \\[|\\s*$)"));   /* 1.7: auch übersetzt */   /* PS5-Test 17:33: auch FAKE77031 (Playden) */
        if (m.ok) return m.gr[1];
        /* NEU 1.0.10 (da_Chris86 14.11.2026 07:58, PS3-Spiele als ISO ohne Bild): die Kennung aus dem Dateinamen, groß und ohne Trennzeichen - so legt die Suche das Bild ab (kern_suche.c iso_ps3) */
        /* Codex-Pruefung 262: nur PS3-ISOs, Kennung aus dem Dateinamen selbst (nicht aus einem Ordnernamen davor) */
        const char *ps3b = (strstr(tx, "[PS3-Spiel, ISO]") || strstr(tx, "[PS3 game, ISO]") || strstr(tx, T("[PS3-Spiel, ISO]", "[PS3 game, ISO]"))) && f->PfadeBasis.n > 0 ? strrchr(f->PfadeBasis.e[0], 47) : NULL;
        m = h_mt(ba, ps3b ? ps3b : "", "(?i)(?:^|[^a-z])(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?(\\d{5})(?!\\d)");
        if (m.ok) {
            char *kid = (char *)a_fmt(ba, "%s%s", m.gr[1], m.gr[2]);
            for (char *c = kid; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
            return kid;
        }
    }
    if (f->ToolKachel && f->ToolKachel->KachelId) return f->ToolKachel->KachelId;
    /* NEU 1.8 (PS5-Test 12.12.2026: "pbc-backup-center" im Block von PS5 Backup Center zeigte das Bild von PS5 Center): angezeigt im Block
     * einer Kachel (Begleit) - das Bild dieser Kachel, vor jeder Kennung im Text */
    if (f->Erkannt) {   /* Prüfung 667 (P3): nur Erkanntes - eine PKG-Datei eines anderen Titels im Block behält ihr eigenes Bild */
        const eintrag *w = f->Begleit;   /* auch eine Ebene tiefer (Programmdatei unter dem Daten-Ordner, der im Block der Kachel steht) */
        for (int s = 0; s < 8 && w && !(w->KachelId && w->KachelId[0]) && (w->Begleit || w->ToolKachel); s++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
        if (w && w->KachelId && w->KachelId[0]) return w->KachelId;
    }
    /* NEU 2.0 (F-050, da_Chris86 30.12.2026: "Drive Club und Drive Club Bikes haben ja zwei verschiedene Trophäensätze … dass beide das ein und dasselbe
     * Icon benutzen"): hat ein Spiel mehrere Trophäen-Listen (ListeNr), zeigt jede das Bild aus ihrer eigenen Trophäen-Datei - wie in Sonys Übersicht */
    if (f->Kat == 3 && f->ListeNr > 0) { m = h_mt(ba, tx, "\\b(NPWR\\d{5}_\\d{2})\\b"); if (m.ok) return m.gr[1]; }
    m = h_mt(ba, tx, "\\b((?:CUSA|PPSA)\\d{5})\\b");
    if (m.ok) return m.gr[1];
    if (h_m(tx, "\\bPSCL0000[12]\\b")) return "PSCL00001";   /* NEU 1.0.8 (F4): Aufnahmen von PS5 Cleanup - das Bild der eigenen Kachel */
    m = h_mt(ba, tx, "\\b(NPWR\\d{5}_\\d{2})\\b");   /* Trophaeen: Kachel des Spiels (npbind.dat) */
    if (m.ok && K && mt_hat(&K->NPWR_KACHEL, m.gr[1])) return (const char *)mt_hole(&K->NPWR_KACHEL, m.gr[1]);
    if (m.ok) return m.gr[1];   /* NEU 1.0.8 (PS5-Test 07.11.2026): ohne Kachel das Bild aus der Trophäen-Datei (kachelbild_laden) */
    /* NEU 1.0.8 (F5): steht die Kennung nicht im Text (z. B. "Grand Theft Auto V – Spielstände"), dann die aus dem Ordner (savedata/CUSA…) -
     * nur wenn alle Ordner dieselbe Kennung haben (ein Sammel-Eintrag mehrerer Spiele bekommt kein Bild eines davon) */
    const char *pid = NULL;
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        m = h_mt(ba, f->PfadeBasis.e[j], "/((?:CUSA|PPSA)\\d{5})(?:/|$)");
        /* NEU 1.0.9 (da_Chris86 08.11.2026, Bild aus 1.0.8: "Leere Aufnahme-Zwischenordner" mit PPSA01650 und PSCL00002 zeigte das Bild
         * von Y2JB): ein Ordner mit einer anderen Kennung (PS5 Cleanup, Homebrew, Systemprogramm) gehört zu einem anderen Programm - dann
         * hier kein Bild (bis 1.0.8 wurde er übersprungen). Kachel, Spielname, Tool und Trophäen oben gehen weiter vor. */
        if (!m.ok) { if (h_m(f->PfadeBasis.e[j], "/[A-Z]{4}\\d{5}(?:/|$)")) return NULL; continue; }
        if (pid && strcmp(pid, m.gr[1])) return NULL;
        pid = m.gr[1];
    }
    /* NEU 1.0.10 (da_Chris86 14.11.2026 13:13: "die bekommen doch, wenn sie entpackt werden, ein Symbol"): Programm ohne Kachel - das Kachelbild aus seiner ELF-Datei (kern_suche.c elf_bild_merken) */
    /* Prüfung 750 Befund 4: eine angehängte "<Programmdatei>.prev" (nachtrag.c prev_zum_programm) zählt nicht mit - das Bild der Programmdatei */
    const char *pp1 = f->PfadeBasis.n == 1 ? f->PfadeBasis.e[0] : NULL;
    for (int i = 0; f->PfadeBasis.n == 2 && i < 2 && !pp1; i++) {
        const char *p = f->PfadeBasis.e[i], *q = f->PfadeBasis.e[1 - i]; size_t l = strlen(p);
        if (strlen(q) == l + 5 && !strncmp(q, p, l) && h_m(q + l, "(?i)^\\.prev$")) pp1 = p;
    }
    if (!pid && K && pp1) {
        const char *ks = kern_elf_bildschluessel(ba, pp1);
        /* Codex-Prüfung 264: nur wenn das gemerkte Bild wirklich zu genau dieser Datei gehört (gleicher Schlüssel bei anderem Pfad);
         * NEU 1.1: das Bild kann auch aus dem Katalog eines Payload-Verwalters stammen - wem es gehört, steht in ELF_BILD_VON */
        const char *von = mt_hat(&K->ELF_BILD_VON, ks) ? (const char *)mt_hole(&K->ELF_BILD_VON, ks) : NULL;
        if (von && mt_hat(&K->BILD_ORT, ks) && !strcmp(von, pp1)) return ks;
    }
    /* NEU 1.3 (da_Chris86 21.11.2026 16:00: "shadowmount – Einstellungen", "gt7p" und Hochgeladenes im Payload Manager ohne Bild): das Bild der
     * Programmdatei, zu der der Kern den Eintrag zählt (BildDatei) - für jeden Daten-Ordner gleich, keine Liste */
    if (!pid && K && f->BildDatei) {
        const char *ks = kern_elf_bildschluessel(ba, f->BildDatei);
        const char *von = mt_hat(&K->ELF_BILD_VON, ks) ? (const char *)mt_hole(&K->ELF_BILD_VON, ks) : NULL;
        if (von && mt_hat(&K->BILD_ORT, ks) && !strcmp(von, f->BildDatei)) return ks;
    }
    return pid;
}
/* NEU 1.3 (da_Chris86 21.11.2026 15:24, PS5-Test: Spielstand von ASTRO's PLAYROOM ohne Bild - das Spiel ist weg, Sony hat beim Spielstand kein
 * Bild abgelegt, aber die Trophäen desselben Spiels haben eins): der Spielname eines Eintrags ohne den Zusatz "nicht mehr auf der Konsole" */
static const char *bild_spielname(const eintrag *f)
{
    const char *n = kern_name(fa, f), *z = T(", nicht mehr auf der Konsole", ", no longer on the console");
    if (!n) return "";
    size_t ln = strlen(n), lz = strlen(z);
    return (ln > lz && !strcmp(n + ln - lz, z)) ? a_kopie_n(fa, n, ln - lz) : n;
}
/* Ließ sich das eigene Bild nicht laden (bild_fehlt), dann das Bild eines anderen Eintrags mit genau demselben Spielnamen - in beide
 * Richtungen (Spielstand, Trophäen, Aufnahmen ...), für jedes Spiel gleich. Gibt es auf der Konsole kein Bild mehr, bleibt es bei den
 * Anfangsbuchstaben. */
/* NEU 2.0 (27.12.2026, Messung am PC mit 813 Einträgen, davon 450 Aufnahmen: 74 Mio. Aufrufe von bild_kennung_in, der Stand für TV-App und
 * Browser brauchte 0,5 bis 1,2 s): Kennung und Spielname aller Einträge einmal je Bild/Antwort (Arena fa) merken, nach Namen auffindbar und in
 * der Reihenfolge von K->Funde. Neu, sobald Arena, Kern, Liste, Bildverzeichnisse oder Sprache andere sind. Ob ein Bild fehlt, wird weiter
 * bei jeder Frage geprüft - das ändert sich mitten im Bild. */
typedef struct { const eintrag *g; const char *gid, *n; int weiter; } bk_eintrag;
static struct { unsigned long nr; const void *k, *e, *sprache; int n, b1, b2, b3; bk_eintrag *z; int *kopf; unsigned maske; } BKV;
static arena *bk_a;   /* F-110: eigener Speicher des Verzeichnisses - überlebt fd_zurueck (browser_befehle.c); neu mit jedem neuen Verzeichnis */
static unsigned bk_streu(const char *s) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h ^ (h >> 15); }
static void bk_verzeichnis(void)
{
    const void *spr = T(", nicht mehr auf der Konsole", ", no longer on the console");
    if (BKV.nr == arena_nummer(fa) && BKV.k == K && BKV.e == K->Funde.e && BKV.n == K->Funde.n && BKV.sprache == spr &&
        BKV.b1 == K->BILD_ORT.n && BKV.b2 == K->ELF_BILD_VON.n && BKV.b3 == K->NPWR_KACHEL.n) return;
    int n = K->Funde.n; unsigned f = 64; while (f < (unsigned)n * 2) f *= 2;
    if (bk_a) arena_frei(bk_a);
    bk_a = arena_oberflaeche(arena_neu());
    BKV.z = a_hole(bk_a, (size_t)(n > 0 ? n : 1) * sizeof *BKV.z); BKV.kopf = a_hole(bk_a, f * sizeof *BKV.kopf); BKV.maske = f - 1;
    for (int i = n - 1; i >= 0; i--) {   /* von hinten: vorn in der Kette steht der erste */
        bk_eintrag *z = &BKV.z[i]; z->g = K->Funde.e[i]; if (!z->g) continue;
        const arena_stand st = arena_merken(fa);
        z->gid = bild_kennung_in(fa, z->g); if (!z->gid) { arena_zurueck(fa, st); continue; }
        z->gid = a_kopie(bk_a, z->gid); z->n = a_kopie(bk_a, bild_spielname(z->g)); arena_zurueck(fa, st);
        unsigned h = bk_streu(z->n) & BKV.maske; z->weiter = BKV.kopf[h]; BKV.kopf[h] = i + 1;   /* 0 = Ende */
    }
    BKV.nr = arena_nummer(fa); BKV.k = K; BKV.e = K->Funde.e; BKV.n = n; BKV.sprache = spr; BKV.b1 = K->BILD_ORT.n; BKV.b2 = K->ELF_BILD_VON.n; BKV.b3 = K->NPWR_KACHEL.n;
}
static const char *bild_kennung(const eintrag *f)
{
    const char *id = bild_kennung_in(fa, f);
    if (!K || (id && !bild_fehlt(id))) return id;
    if (f->Kat != 2 && f->Kat != 3 && f->Kat != 4) return id;   /* Spielstände, Trophäen, Bilder & Videos: Daten eines Spiels ohne eigene Kachel */
    const char *n = bild_spielname(f);
    if (strlen(n) < 2) return id;
    bk_verzeichnis();
    for (int i = BKV.kopf[bk_streu(n) & BKV.maske]; i; i = BKV.z[i - 1].weiter) {
        const bk_eintrag *z = &BKV.z[i - 1];
        if (z->g == f || strcmp(z->n, n) || bild_fehlt(z->gid) || (id && !strcmp(z->gid, id))) continue;
        if (f->AufnSpiel && !f->AufnRest && !strncmp(z->gid, "AUF", 3)) continue;   /* F-030: eine Aufnahme ohne sichtbares Vorschaubild (schwarz oder keins, Prüfung 761 P3-3) zeigte das Bild einer anderen - höchstens das Spielbild */
        return z->gid;
    }
    return id;
}
/* NEU 1.1 (PS5-Test 15.11.2026 22:21, Orbit Store: Block ohne Kachel, aber mit Programmdatei): das Bild eines Blocks - das seines Kopfs,
 * hat der keins, das erste Bild eines seiner Teile (z. B. aus der ELF-Datei). Für alle Blöcke gleich, keine Sonderregel je App. */
static const eintrag *block_bild(const kblock *bl)
{
    if (!bl || !bl->kopf) return NULL;
    /* NEU 2.0 (B5/B10): der Block "Aufnahmen von <Spiel>" zeigt das Bild des Spiels, nicht die Vorschau seiner ersten Aufnahme (die steht
     * im Kasten der Zeile) - dafür eine Kopie des Kopfs ohne Vorschau (4 im Wechsel: Zeile und Kasten werden im selben Bild gezeichnet) */
    if (bl->kopf->AufnBild && bl->teile.n > 1) {
        static eintrag ohne[4]; static int oi = 0;
        eintrag *o = &ohne[oi]; oi = (oi + 1) % 4;
        *o = *bl->kopf; o->AufnBild = NULL;
        const char *kb = bild_kennung(o);
        if (kb && !bild_fehlt(kb)) return o;
        for (int j = 0; j < bl->teile.n; j++) if (bl->teile.e[j] && !((const eintrag *)bl->teile.e[j])->AufnBild) return bl->teile.e[j];
        return o;
    }
    if (bl->teile.n > 1 && bl->kopf->Kat == 3 && bl->kopf->ListeNr > 0) {   /* F-050: die Zeile für alle Listen zusammen zeigt weiter das Spiel */
        static eintrag ohne[4]; static int oi = 0; eintrag *o = &ohne[oi]; oi = (oi + 1) % 4;
        *o = *bl->kopf; o->ListeNr = 0; const char *kb = bild_kennung(o); if (kb && !bild_fehlt(kb)) return o;
    }
    const char *kb = bild_kennung(bl->kopf);
    if (kb && !bild_fehlt(kb)) return bl->kopf;   /* NEU 1.1: ließ sich das Bild des Kopfs nicht laden, das erste Bild eines Teils */
    for (int j = 0; j < bl->teile.n; j++) { const char *tb = bl->teile.e[j] ? bild_kennung(bl->teile.e[j]) : NULL; if (tb && !bild_fehlt(tb)) return bl->teile.e[j]; }
    return bl->kopf;
}
/* Bild einer Zeile bei Sichern, Zurückholen und in der Ablaufliste: das des Blockkopfs, sonst das eigene; mehrere Trophäen-Listen: jede ihr eigenes (F-050) */
static const char *bild_zeile(const eintrag *f)
{
    const eintrag *k = f->Kat == 3 && f->ListeNr > 0 ? NULL : kern_kopf_von(K, f, f->Kat);
    const char *bk = bild_kennung(k ? k : f); return !bk && k ? bild_kennung(f) : bk;
}
static void neu_zeichnen(void);
#if defined(ANZEIGE) && defined(PS5_APP)
/* NEU 1.4 (da_Chris86 23.11.2026 16:35: "ruckelt ohne Ende, Bilder werden nicht angezeigt"): die App holte jedes Kachelbild beim Zeichnen
 * selbst vom Hintergrund (HTTP) und wartete darauf - antwortete er "lädt noch" (503), bis zu viermal; danach galt das Bild für immer als
 * fehlend (nur Buchstaben in der Liste). Jetzt holt ein eigener Faden die Bilder: das Zeichnen wartet nie, bis dahin steht der Buchstabe,
 * "lädt noch" wird später erneut gefragt; nur wenn der Hintergrund sagt, es gibt keins, gilt es als fehlend. */
#define KB_MAX 256   /* NEU 1.4 (23.11.2026): grosse Bilder gleichzeitig (je ~83 KB); NEU 1.6 (PS5-Test 06.12.2026, Speicher voll): 256 statt 512 - hoechstens ~21 MB, jetzt ueber mmap */
/* NEU 1.4 (da_Chris86 23.11.2026 16:52: "der muss teilweise die Bilder nachladen"): ein geholtes Bild bleibt hier liegen (zustand 3, je Bild
 * rund 80 KB) - das große Bild der Kachel mit Fokus entsteht daraus sofort, ohne neue Anfrage. Ist alles voll, weicht das am längsten nicht
 * mehr gebrauchte Bild. */
/* NEU 2.0 (Konsole .43 26.12.2026 22:26: "extrem verzögert, die Kacheln laden immer wieder nach, das Steuerkreuz hängt"; klog: "Kachelbilder 31"
 * dauernd): bis dahin lag hier jedes Bild ENTPACKT (448 x 448 = 784 KB) mit höchstens 24 MB - also nur 31 Bilder, weniger als ein Reiter, den
 * az_schirm_liste ganz vorab holt (kb_warm). Folge: holen, verwerfen, wieder holen, ohne Ende, und jedes eintreffende Bild zeichnete die Seite neu.
 * Wie 1.9 (bis 256 Bilder) liegt jetzt das JPEG vom Hintergrund hier (je ~40-60 KB); entpackt wird erst, wenn kk_holen das Bild braucht - dort
 * bleibt es in Bildschirmgröße liegen (Schärfe am 4K-Fernseher unverändert). 24 MB JPEG reichen für alle 256 Plätze. */
#define KB_BYTES_MAX ((size_t)24 * 1024 * 1024)
typedef struct { char id[16]; int zustand; unsigned char *jp; size_t jn; Uint32 gebraucht; bool gezeigt; } kb_auftrag;   /* zustand: 0 frei, 1 wartet, 2 läuft, 3 fertig (jp = JPEG), 4 keins; gezeigt: das Zeichnen wartet darauf */
static kb_auftrag kb[KB_MAX];
static pthread_mutex_t kb_m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t kb_c = PTHREAD_COND_INITIALIZER; static bool kb_faden_an;
static unsigned kb_z_geholt, kb_z_verworfen, kb_z_entpackt, kb_z_ms;   /* NEU 2.0: Zähler fürs Protokoll (az_bild_messen, je 10 s) */
static int az_http_bild(const char *id, unsigned char **d, size_t *n);   /* anzeige.h: 200 / 404 / 503 / -1 */
static void kb_weg(int a) { free(kb[a].jp); kb[a].jp = NULL; kb[a].jn = 0; kb[a].zustand = 0; kb[a].gezeigt = false; }   /* unter kb_m */
static void *kb_faden(void *x)
{
    (void)x;
    for (;;) {
        pthread_mutex_lock(&kb_m);
        int i; for (;;) {   /* NEU 1.4: der jüngste Wunsch zuerst - das Bild, das gerade zu sehen ist, wartet nicht hinter alten */
            i = -1; for (int j = 0; j < KB_MAX; j++) if (kb[j].zustand == 1 && (i < 0 || (Sint32)(kb[j].gebraucht - kb[i].gebraucht) > 0)) i = j;
            if (i >= 0) break; pthread_cond_wait(&kb_c, &kb_m); }
        kb[i].zustand = 2; char id[16]; memcpy(id, kb[i].id, sizeof id);
        pthread_mutex_unlock(&kb_m);
        unsigned char *jp = NULL; size_t jn = 0; int keins = 0; bool zurueck = false;
        for (int v = 0; v < 40; v++) {   /* "lädt noch": in wachsenden Abständen nochmal (höchstens etwa 1 Minute) */
            unsigned char *d = NULL; size_t n = 0; int st = az_http_bild(id, &d, &n);
            if (st == 200 && d && n > 0) { jp = d; jn = n; break; }
            free(d);
            if (st == 404 || st == 400 || st == 200) { keins = 1; break; }
            /* NEU 2.0 (Konsole .43 26.12.2026, Ablaufliste beim Zurückholen: die wartende Zeile bekam ihr Bild erst, als sie lief): ein Bild, das noch lädt,
             * hielt den einen Faden bis zu 40 Nachfragen lang fest - alle anderen warteten dahinter. Wartet ein Wunsch, der über 0,5 s jünger ist (dieses
             * Bild wird also nicht mehr gezeigt, das andere schon), kommt dieses zurück in die Reihe und das neuere zuerst; der Hintergrund lädt beide weiter */
            pthread_mutex_lock(&kb_m);
            for (int j = 0; j < KB_MAX && !zurueck; j++) if (kb[j].zustand == 1 && (Sint32)(kb[j].gebraucht - kb[i].gebraucht) > 500) zurueck = true;
            if (zurueck) kb[i].zustand = 1;
            pthread_mutex_unlock(&kb_m);
            if (zurueck) break;
            SDL_Delay(v < 5 ? 300 : 1500);
        }
        if (zurueck) continue;
        pthread_mutex_lock(&kb_m);
        kb[i].jp = jp; kb[i].jn = jn; kb[i].zustand = jp ? 3 : keins ? 4 : 0;   /* 0: gab nie Antwort - beim nächsten Bild neu anfragen */
        if (jp) kb_z_geholt++;
        bool zeigen = kb[i].gezeigt; kb[i].gezeigt = false;
        {   /* NEU 2.0: höchstens KB_BYTES_MAX (JPEG) - darüber weicht das am längsten nicht gebrauchte (wird bei Bedarf neu geholt) */
            size_t ges = 0; for (int j = 0; j < KB_MAX; j++) if (kb[j].zustand == 3) ges += kb[j].jn;
            while (ges > KB_BYTES_MAX) {
                int a = -1; for (int j = 0; j < KB_MAX; j++) if (j != i && kb[j].zustand == 3 && (a < 0 || (Sint32)(kb[j].gebraucht - kb[a].gebraucht) < 0)) a = j;
                if (a < 0) break;
                ges -= kb[a].jn; kb_weg(a); kb_z_verworfen++;
            }
        }
        pthread_mutex_unlock(&kb_m);
        /* NEU 2.0 (.43 26.12.2026): nur neu zeichnen, wenn das Zeichnen auf dieses Bild wartet - ein nur vorab geholtes (kb_warm) ändert am Bild nichts */
        if (zeigen) neu_zeichnen();
    }
    return NULL;
}
static void kb_faden_starten(void) { if (!kb_faden_an) { pthread_t t; if (pthread_create(&t, NULL, kb_faden, NULL) == 0) { pthread_detach(t); kb_faden_an = true; } } }   /* unter kb_m */
/* 1 = Bild da (px gehört dem Aufrufer, freigeben mit stbi_image_free), -1 = es gibt keins, 0 = kommt noch (Auftrag steht) */
static int kb_abholen(const char *id, unsigned char **px, int *w, int *h)
{
    int r = 0; unsigned char *kopie = NULL; size_t kn = 0;
    pthread_mutex_lock(&kb_m);
    kb_faden_starten();
    int frei = -1, alt = -1, leer4 = -1, alt1 = -1, i;
    for (i = 0; i < KB_MAX; i++) {
        if (kb[i].zustand && !strcmp(kb[i].id, id)) break;
        if (!kb[i].zustand && frei < 0) frei = i;
        if (kb[i].zustand == 4 && leer4 < 0) leer4 = i;   /* NEU 1.4 (Codex-Pruefung 532): "kein Bild" haelt sonst dauerhaft einen Platz - solche zuerst verdraengen */
        if (kb[i].zustand == 3 && (alt < 0 || (Sint32)(kb[i].gebraucht - kb[alt].gebraucht) < 0)) alt = i;
        if (kb[i].zustand == 1 && (alt1 < 0 || (Sint32)(kb[i].gebraucht - kb[alt1].gebraucht) < 0)) alt1 = i;   /* NEU 2.0: notfalls der älteste offene Wunsch */
    }
    if (i < KB_MAX) {
        kb[i].gebraucht = SDL_GetTicks();
        if (kb[i].zustand == 3) { kopie = malloc(kb[i].jn); if (kopie) { memcpy(kopie, kb[i].jp, kb[i].jn); kn = kb[i].jn; } }   /* entpackt wird ohne Sperre */
        else if (kb[i].zustand == 4) r = -1;   /* bleibt als "keins" stehen - nicht nochmal fragen */
        else kb[i].gezeigt = true;
    } else {
        if (frei < 0) { int w4 = leer4 >= 0 ? leer4 : alt >= 0 ? alt : alt1; if (w4 >= 0) { kb_weg(w4); kb_z_verworfen++; frei = w4; } }
        if (frei >= 0) { snprintf(kb[frei].id, sizeof kb[frei].id, "%s", id); kb[frei].zustand = 1; kb[frei].gezeigt = true; kb[frei].gebraucht = SDL_GetTicks(); pthread_cond_signal(&kb_c); }
    }
    pthread_mutex_unlock(&kb_m);
    if (kopie) {
        Uint32 t0 = SDL_GetTicks();
        *px = bild_entpacken(kopie, kn, w, h);   /* gibt kopie frei */
        kb_z_entpackt++; kb_z_ms += SDL_GetTicks() - t0;
        if (*px) r = 1;
        else {   /* kein lesbares Bild (oder nur eine Farbe, bild_entpacken) - wie früher "keins" */
            pthread_mutex_lock(&kb_m);
            for (int j = 0; j < KB_MAX; j++) if (kb[j].zustand == 3 && !strcmp(kb[j].id, id)) { free(kb[j].jp); kb[j].jp = NULL; kb[j].jn = 0; kb[j].zustand = 4; }
            pthread_mutex_unlock(&kb_m);
            r = -1;
        }
    }
    return r;
}
/* NEU 1.4 (23.11.2026): ein Bild nur vormerken - der Faden holt es im Voraus, damit beim Scrollen nichts nachlaedt */
static void kb_warm(const char *id)
{
    if (!id || !id[0] || strlen(id) >= 16) return;
    pthread_mutex_lock(&kb_m);
    kb_faden_starten();
    int frei = -1, i;
    for (i = 0; i < KB_MAX; i++) { if (kb[i].zustand && !strcmp(kb[i].id, id)) break; if (!kb[i].zustand && frei < 0) frei = i; }
    if (i >= KB_MAX && frei >= 0) { snprintf(kb[frei].id, sizeof kb[frei].id, "%s", id); kb[frei].zustand = 1; kb[frei].gezeigt = false; kb[frei].gebraucht = SDL_GetTicks(); pthread_cond_signal(&kb_c); }
    pthread_mutex_unlock(&kb_m);
}
/* NEU 1.6: wird der Speicher knapp (basis.c a_hole), gibt die App zuerst ihre zwischengespeicherten Kachelbilder frei, statt abzubrechen -
 * sie werden bei Bedarf neu geholt. Nie warten (trylock): der Aufrufer kann der Bild-Faden selbst sein. */
static size_t kb_freigeben(void)
{
    if (pthread_mutex_trylock(&kb_m) != 0) return 0;
    size_t f = 0;
    for (int i = 0; i < KB_MAX; i++) if (kb[i].zustand == 3) { f += kb[i].jn; kb_weg(i); }
    pthread_mutex_unlock(&kb_m);
    return f;
}
static int kb_anzahl(void)
{
    if (pthread_mutex_trylock(&kb_m) != 0) return -1;
    int n = 0; for (int i = 0; i < KB_MAX; i++) if (kb[i].zustand == 3) n++;
    pthread_mutex_unlock(&kb_m);
    return n;
}
#endif
static SDL_Surface *kachelbild_id(const char *id, int s);
/* NEU 2.0 (Neuentwurf 26.12.2026): Bilder der Kacheln (Größe 97..176) und Aufnahmen im Raster (16:9, Breite w) mit eigenem Speicher -
 * bis KK_N Bilder, das am längsten nicht gezeigte fliegt raus. Vorher teilten sich die Kacheln den einen großen Platz des Kastens und wurden
 * auf der PS5 in jedem Bild neu geladen. Laden wie bisher: höchstens 2 neue Bilder je Bild (bilder_neu), App über ihren Bildfaden. */
/* Selbstprüfung 27.12.2026 (U1, .43 07:40 "Kachelbilder laden immer noch nach", Bildzeiten bis 297 ms): 72 Plätze für ALLE Größen reichten nicht -
 * das große Bild der Info-Karte verdrängte bei jedem Fokuswechsel Kachelbilder, die dann neu entpackt wurden. Jetzt 256 Plätze, und große Bilder
 * (breiter oder höher als KK_MAX_S: Info-Karte, Raster, Streifen) verdrängen nur große (höchstens KK_GROSS_N), kleine nur kleine.
 * NEU 2.0 (F-041, da_Chris86 29.12.2026 16:09, .44 mit 1.775 Aufnahmen: "Siehst du das?"): die Aufnahmen im Raster (20 je Seite) und im Streifen (6 je
 * Zeile) zählten mit zu den 8 großen Plätzen - ab dem 9. Bild warf jedes das nächste hinaus: Flackern, der Rest blieb Symbol. Sie haben jetzt eine
 * eigene Klasse mit KK_RASTER_N Plätzen (zwei Seiten und mehr). Dazu gilt für jede Klasse: ein Bild, das in DIESEM Bild schon gezeichnet wurde,
 * fliegt nie raus (kk_takt_ab) - reicht der Platz doch einmal nicht, bleibt das Symbol ruhig stehen statt zu flackern. */
#define KK_MAX_S 176
#define KK_RASTER_S 320
#define KK_KLEIN_N 256
#define KK_RASTER_N 48
#define KK_GROSS_N 8
#define KK_N (KK_KLEIN_N + KK_RASTER_N + KK_GROSS_N)
/* NEU 2.0 (Bildschärfe 4K, da_Chris86 26.12.2026: "die Kachelbilder sind unscharf"): mit Grafikchip (TV-App, 3840 x 2160) liegen die Bilder in
 * der Größe vor, in der sie am Bildschirm erscheinen (logisch x gz_skala, höchstens doppelt, nie größer als das Original) - vorher in der
 * logischen 1080p-Größe, der Chip zog sie dann aufs Doppelte. Die Bilder werden dadurch bis zu 4x größer; darum zählt der Speicher zusätzlich in
 * Byte: über KK_BYTES_MAX fliegt das am längsten nicht gezeigte Bild raus (32 MB = rund 65 Kacheln 352 x 352 oder 210 Zeilenbilder 152 x 152 -
 * eine ganze Seite sind 16 Kacheln, ~8 MB). Die Prozessor-Fassung (ELF) speichert wie bisher in Zeichengröße, ohne Byte-Grenze. */
#ifdef GPU
#define KK_BYTES_MAX ((size_t)64 * 1024 * 1024)   /* nur kleine Bilder: ~110 Kacheln 278x278 + Zeilenbilder 152x152 (.43) passen ganz */
#else
#define KK_BYTES_MAX ((size_t)0)
#endif
static struct { char id[24]; int w, h; SDL_Surface *b; unsigned alt; } kk_c[KK_N];
static unsigned kk_takt, kk_takt_ab; static size_t kk_bytes;   /* kk_takt_ab: Stand zu Beginn dieses Bildes (zeichnen, az_zeichnen); kk_bytes: nur kleine Bilder */
static int kk_klasse(int w, int h) { int m = w > h ? w : h; return m <= KK_MAX_S ? 0 : m <= KK_RASTER_S ? 1 : 2; }   /* 0 klein, 1 Raster/Streifen, 2 groß */
static bool kk_gross(int w, int h) { return kk_klasse(w, h) != 0; }
static const int kk_platz[3] = { KK_KLEIN_N, KK_RASTER_N, KK_GROSS_N };
static size_t kk_groesse(const SDL_Surface *b) { return b ? (size_t)b->h * (size_t)b->pitch : 0; }
static float bild_skala(void)   /* Bildpunkte am Bildschirm je logischem Punkt: 1 (1080p, Prozessor), 2 (4K, Grafikchip) */
{
#ifdef GPU
    float k = gz_skala(); return k > 2.f ? 2.f : k > 1.f ? k : 1.f;
#else
    return 1.f;
#endif
}
/* Speichergröße eines Bilds pw x ph für die logische Fläche w x h: so groß wie am Bildschirm, nie größer als das Original, nie kleiner als w x h */
static void bild_zielgroesse(int w, int h, int pw, int ph, int *ow, int *oh)
{
    float g = bild_skala(), qx = (float)pw / (float)w, qy = (float)ph / (float)h, q = qx < qy ? qx : qy;
    if (g > q) g = q;
    if (g < 1.f) g = 1.f;
    *ow = (int)((float)w * g + .5f); *oh = (int)((float)h * g + .5f);
}
/* NEU 2.0 (E-2712-20): das breite Startbildschirm-Bild (16:9) in einer flacheren Fläche (Kopf der Info-Karte 444 x 180): Ausschnitt in voller Breite,
 * oben fällt fast nichts weg (12 : 88 - Köpfe sind oben, unten steht der Name) - wie object-fit:cover, object-position 50% 12% im Browser. Rückgabe: Zeile, ab der es
 * losgeht; *ph = Höhe des Ausschnitts */
static int pic0_ausschnitt(int w, int h, int pw, int *ph)
{
    int soll = (int)((long long)pw * h / (w > 0 ? w : 1)), ab = 0;
    if (soll > 0 && soll < *ph) { ab = (*ph - soll) * 12 / 100; *ph = soll; }
    return ab;
}
#if defined(ANZEIGE) && defined(PS5_APP)
/* NEU 2.0: wie viele neue Bilder ein Bild der TV-App verträgt. 27.12.2026 (Messung .43): nach Zeit statt Stückzahl - 4 neue je Bild kosteten mit
 * Entpacken, Verkleinern und Hochladen bis 37 ms. Jetzt mindestens eins, weitere nur, solange seit Beginn des Bildes (kk_bild_ab, az_zeichnen)
 * weniger als KK_ZEIT_MS vergangen sind; das Zeichnen wartet nie */
static Uint32 kk_bild_ab; static int kk_neu_n;
#define KK_ZEIT_MS 6
static bool kk_keine_zeit(void) { return kk_neu_n >= 1 && SDL_GetTicks() - kk_bild_ab >= KK_ZEIT_MS; }
#endif
static bool kk_bekannt(const char *id, int w, int h)   /* schon geholt (auch "gibt es nicht") - sonst kommt es noch */
{
    for (int i = 0; i < KK_N; i++) if (kk_c[i].id[0] && kk_c[i].w == w && kk_c[i].h == h && !strcmp(kk_c[i].id, id)) return true;
    return false;
}
static SDL_Surface *kk_holen(const char *id, int w, int h)
{
    int leer = -1, gn = 0, a1 = -1;
    const int kl = kk_klasse(w, h); const bool gr = kl != 0;
    for (int i = 0; i < KK_N; i++) {
        if (kk_c[i].id[0] && kk_c[i].w == w && kk_c[i].h == h && !strcmp(kk_c[i].id, id)) { kk_c[i].alt = ++kk_takt; return kk_c[i].b; }
        if (!kk_c[i].id[0]) { if (leer < 0) leer = i; }
        else if (kk_klasse(kk_c[i].w, kk_c[i].h) == kl) { gn++; if (a1 < 0 || kk_c[i].alt < kk_c[a1].alt) a1 = i; }
    }
    /* Selbstprüfung 27.12.2026 (U1): freier Platz, sonst das am längsten nicht gezeigte Bild DERSELBEN Klasse - ein großes Bild verdrängt nie ein
     * Kachelbild. Jede Klasse hat ihre eigene Zahl an Plätzen, zusammen KK_N: ist sie nicht voll, gibt es immer einen freien */
    int frei = leer;
    if (gn >= kk_platz[kl]) {
        if (kk_c[a1].alt > kk_takt_ab) return NULL;   /* F-041: alle Plätze zeigen gerade etwas - nichts hinauswerfen, was gleich wieder gebraucht wird */
        frei = a1;
    }
    if (frei < 0) return NULL;
    unsigned char *px = NULL; int pw = 0, ph = 0, r;
#if defined(ANZEIGE) && defined(PS5_APP)
    if (kk_keine_zeit()) { neu_zeichnen(); return NULL; }   /* der Rest mit dem nächsten Bild - das Zeichnen wartet nie */
    r = kb_abholen(id, &px, &pw, &ph);
    if (r == 0) return NULL;   /* kommt noch */
    if (r == 1) kk_neu_n++;
#else
    if (bilder_neu >= 2) { neu_zeichnen(); return NULL; }   /* der Rest kommt mit dem nächsten Bild */
    if (!zugriff_wechsel_versuchen()) { neu_zeichnen(); return NULL; }
    bilder_neu++;
    px = kachelbild_laden(id, &pw, &ph);
    zugriff_wechsel_frei();
    r = px ? 1 : 2;
#endif
    if (kk_c[frei].b) { if (!kk_gross(kk_c[frei].w, kk_c[frei].h)) kk_bytes -= kk_groesse(kk_c[frei].b); SDL_FreeSurface(kk_c[frei].b); kk_c[frei].b = NULL; }
    snprintf(kk_c[frei].id, sizeof kk_c[frei].id, "%s", id); kk_c[frei].w = w; kk_c[frei].h = h; kk_c[frei].alt = ++kk_takt;
    int pab = r == 1 && !strncmp(id, "PIC_", 4) ? pic0_ausschnitt(w, h, pw, &ph) : 0;
    int ow = w, oh = h; if (r == 1) bild_zielgroesse(w, h, pw, ph, &ow, &oh);   /* NEU 2.0: 4K-Größe, aus dem Original verkleinert */
    kk_c[frei].b = r == 1 ? bild_verkleinert_wh(px + (size_t)pab * (size_t)pw * 4, pw, ph, ow, oh) : NULL;
    if (r == 1) stbi_image_free(px);
#if defined(ANZEIGE) && defined(PS5_APP)
    else if (strlen(id) < 16 && !bild_fehlt(id) && bild_fehlt_n < BILD_FEHLT_MAX) snprintf(bild_fehlt_id[bild_fehlt_n++], 16, "%s", id);   /* wie kachelbild_id */
#endif
    if (!gr) kk_bytes += kk_groesse(kk_c[frei].b);
    while (!gr && KK_BYTES_MAX && kk_bytes > KK_BYTES_MAX) {   /* NEU 2.0: Byte-Grenze - das am längsten nicht gezeigte kleine Bild zuerst (U1: nur kleine) */
        int a = -1;
        for (int i = 0; i < KK_N; i++) if (i != frei && kk_c[i].b && kk_c[i].alt <= kk_takt_ab && !kk_gross(kk_c[i].w, kk_c[i].h) && (a < 0 || kk_c[i].alt < kk_c[a].alt)) a = i;
        if (a < 0) break;
        kk_bytes -= kk_groesse(kk_c[a].b); SDL_FreeSurface(kk_c[a].b); kk_c[a].b = NULL; kk_c[a].id[0] = 0;
    }
    return kk_c[frei].b;
}
/* Selbstprüfung 27.12.2026 (U1): Kachelbild vorab bereitlegen - holt es (kb_warm) und entpackt es, sobald es da ist und in diesem Bild noch Zeit
 * ist (kk_keine_zeit; sichtbare Bilder zuerst, weil sie vorher gezeichnet werden). So liegen beim Reiterwechsel und Blättern
 * alle Kacheln schon fertig da (1.9: Zeilenbilder fest im Speicher). true = fertig (oder es gibt keins). */
static bool kk_vorbereiten(const char *id, int w, int h)
{
    if (!id || !id[0] || strlen(id) >= 16) return true;
    for (int i = 0; i < KK_N; i++) if (kk_c[i].id[0] && kk_c[i].w == w && kk_c[i].h == h && !strcmp(kk_c[i].id, id)) {
#if defined(ANZEIGE) && defined(PS5_APP) && defined(GPU)   /* 27.12.2026: auch die Textur vorab - sonst kamen beim ersten Reiterwechsel 30 auf einmal auf den Chip */
        SDL_Surface *b = kk_c[i].b;
        if (b && !gz_bild_passt(b, b->w, b->h, (float)w, (float)h) && !gz_bild_aufgeben()) {
            if (kk_keine_zeit()) { neu_zeichnen(); return false; }
            SDL_Surface *c = SDL_ConvertSurfaceFormat(b, SDL_PIXELFORMAT_RGBA32, 0);
            if (c) { gz_bild_vorab(b, c->pixels, c->w, c->h, (float)w, (float)h); SDL_FreeSurface_echt(c); kk_neu_n++; }
        }
#endif
        return true;
    }
#if defined(ANZEIGE) && defined(PS5_APP)
    if (bild_fehlt(id)) return true;
    int st = -1;
    pthread_mutex_lock(&kb_m);
    for (int i = 0; i < KB_MAX; i++) if (kb[i].zustand && !strcmp(kb[i].id, id)) { st = kb[i].zustand; break; }
    pthread_mutex_unlock(&kb_m);
    if (st == 4) return true;
    {   /* Prüfung 754 (P3-2): vorab nur, solange es ohne Verdrängen passt - sonst warf das neue Bild das älteste vorbereitete hinaus, das im selben
         * Bild wieder entpackt wurde, reihum ohne Ende. Rest frei für die sichtbaren Bilder: ein Viertel der Byte, 40 Plätze */
        int voll = 0; for (int i = 0; i < KK_N; i++) if (kk_c[i].id[0] && !kk_gross(kk_c[i].w, kk_c[i].h)) voll++;
        float g = bild_skala(); size_t neu = (size_t)((float)w * g + 1.f) * (size_t)((float)h * g + 1.f) * 4;
        if (voll >= KK_KLEIN_N - 40 || (KK_BYTES_MAX && kk_bytes + neu > KK_BYTES_MAX / 4 * 3)) return true;
    }
    if (st != 3) { kb_warm(id); return false; }
    kk_holen(id, w, h);
    return false;
#else
    (void)w; (void)h; return true;
#endif
}
/* Aufnahme als ganzes 16:9-Bild (w x w*9/16); NULL = keins (dann zeigt das Raster das Kachelbild) */
static SDL_Surface *aufn_bild_breit(const eintrag *f, int w)
{
    if (!f || !f->AufnBild || strncmp(f->AufnBild, "AUF", 3)) return NULL;
    char id[24]; snprintf(id, sizeof id, "AUB%s", f->AufnBild + 3);
    return kk_holen(id, w, w * 9 / 16);
}
static SDL_Surface *kachelbild(const eintrag *f, int s)   /* s = 44 (Zeile) oder 180 (Kasten); 1.0.8: Grenze 64 statt 40 */
{
    return kachelbild_id(bild_kennung(f), s);
}
/* 1.3: dasselbe nach Kennung (Ergebnisseite - die Einträge gibt es dort nicht mehr) */
static SDL_Surface *kachelbild_id(const char *id, int s)
{
    if (!id || strlen(id) >= sizeof gross_id) return NULL;
#ifdef GPU
    return kk_holen(id, s, s);   /* NEU 2.0 (Bildschärfe 4K): mit Grafikchip alle Größen über kk_holen - dort in Bildschirmgröße (doppelt), mit Byte-Grenze;
                                  * der kleine Dauerspeicher (bilder[], 76 Pixel je Kennung) und der eine große Platz (gross_b) wären am 4K-Fernseher unscharf */
#endif
    if (s > 96 && s <= KK_MAX_S) return kk_holen(id, s, s);   /* Selbstprüfung 27.12.2026 (U1): alles von 97 bis 176 mit eigenem Speicher - die Kacheln
                                                              * (seit 3 Reihen zu 10 nur 139 groß) fielen vorher in den EINEN großen Platz (gross_b) und luden in
                                                              * jedem Bild neu (ELF: von der Platte, im Zeichnen); bis 1.9 148..176 */
#if defined(ANZEIGE) && defined(PS5_APP)
    if (s > 96) {   /* NEU 1.4: App - Bild vom Faden kb_faden, das Zeichnen wartet nie */
        if (!strcmp(gross_id, id) && gross_s == s) return gross_b;
        unsigned char *px = NULL; int w = 0, h = 0, r = kb_abholen(id, &px, &w, &h);
        if (r == 0) return NULL;
        if (gross_b) { SDL_FreeSurface(gross_b); gross_b = NULL; }
        snprintf(gross_id, sizeof gross_id, "%s", id); gross_s = s;
        if (r == 1) { gross_b = bild_verkleinert(px, w, h, s); stbi_image_free(px); }
        else if (!bild_fehlt(id) && bild_fehlt_n < BILD_FEHLT_MAX) snprintf(bild_fehlt_id[bild_fehlt_n++], 16, "%s", id);
        return gross_b;
    }
    for (int i = 0; i < bilder_n; i++) if (!strcmp(bilder[i].id, id)) return bilder[i].b;
    if (bilder_n >= BILDER_MAX) return NULL;
    {
        unsigned char *px = NULL; int w = 0, h = 0, r = kb_abholen(id, &px, &w, &h);
        if (r == 0) return NULL;
        snprintf(bilder[bilder_n].id, sizeof bilder[bilder_n].id, "%s", id);
        bilder[bilder_n].b = r == 1 ? bild_verkleinert(px, w, h, s) : NULL;
        if (r == 1) stbi_image_free(px);
        else if (!bild_fehlt(id) && bild_fehlt_n < BILD_FEHLT_MAX) snprintf(bild_fehlt_id[bild_fehlt_n++], 16, "%s", id);
        return bilder[bilder_n++].b;
    }
#endif
    if (s > 96) {   /* 1.1: Zeilenbilder sind 76 groß (Entwurf) - bis 96 im kleinen Speicher */
        if (!strcmp(gross_id, id) && gross_s == s) return gross_b;   /* 1.0.8: auch die Größe (der Kasten verkleinert das Bild bei langem Text) */
        /* NEU 1.0.9: läuft gerade ein Besitzer-Wechsel (private Ordner, zugriff_datei.c), erst beim nächsten Bild laden - nie warten */
        if (!zugriff_wechsel_versuchen()) { neu_zeichnen(); return NULL; }
        if (gross_b) { SDL_FreeSurface(gross_b); gross_b = NULL; }
        snprintf(gross_id, sizeof gross_id, "%s", id); gross_s = s;
        int w, h; unsigned char *px = kachelbild_laden(id, &w, &h);
        zugriff_wechsel_frei();
        if (px) { gross_b = bild_verkleinert(px, w, h, s); stbi_image_free(px); }
        return gross_b;
    }
    for (int i = 0; i < bilder_n; i++) if (!strcmp(bilder[i].id, id)) return bilder[i].b;
    if (bilder_n >= BILDER_MAX) return NULL;
    if (bilder_neu >= 2) { neu_zeichnen(); return NULL; }   /* der Rest kommt mit dem nächsten Bild */
    if (!zugriff_wechsel_versuchen()) { neu_zeichnen(); return NULL; }   /* NEU 1.0.9: wie oben */
    bilder_neu++;
    int w, h; unsigned char *px = kachelbild_laden(id, &w, &h);
    zugriff_wechsel_frei();
    snprintf(bilder[bilder_n].id, sizeof bilder[bilder_n].id, "%s", id);
    bilder[bilder_n].b = px ? bild_verkleinert(px, w, h, s) : NULL;
    if (px) stbi_image_free(px);
    return bilder[bilder_n++].b;
}

