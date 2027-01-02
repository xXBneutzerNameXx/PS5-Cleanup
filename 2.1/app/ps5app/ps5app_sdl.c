/* PS5 Cleanup - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ps5app/ps5app_sdl.c - NEU 1.4 (22.11.2026): "Mini-SDL" für die App (Kachel). Siehe SDL2/SDL.h.
 * Bild: Die Oberfläche zeichnet wie bisher in eine normale Fläche im Arbeitsspeicher (schnell für die CPU). Beim Anzeigen wird sie in
 * den gekachelten VideoOut-Puffer umsortiert (Aufbau wie ps5-native-app-boilerplate, BlackBearReloaded, GPL-3.0-or-later) und
 * umgeschaltet - zwei Puffer im Wechsel. Kein Grafiktreiber.
 * Controller: ScePad, daraus dieselben Ereignisse wie bei SDL (Kreuz = A, Kreis = B, Quadrat = X, Dreieck = Y, L2/R2 als Achsen).
 */
#define _GNU_SOURCE
#include "SDL2/SDL.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <stdbool.h>
#include <sys/mman.h>   /* NEU 1.4: große Flächen direkt vom System */
#include <pthread.h>
int sceKernelSetProcessName(const char *name);   /* NEU 1.8: Prozessname der ELF-Oberfläche (libkernel) */

/* ------------------------------------------------------------------ PS5-Systemfunktionen */
size_t sceKernelGetDirectMemorySize(void);
int sceKernelAllocateDirectMemory(int64_t start, int64_t end, size_t len, size_t align, int type, int64_t *phys);
int sceKernelMapDirectMemory(void **addr, size_t len, int prot, int flags, int64_t phys, size_t align);
int sceKernelUsleep(uint32_t us);
int sceSystemServiceHideSplashScreen(void);
int sceSystemServiceLoadExec(const char *path, char *const argv[]);
int sceVideoOutOpen(int32_t user, int32_t bus, int32_t index, const void *param);
int sceVideoOutSetFlipRate(int32_t h, int32_t rate);
int sceVideoOutSubmitFlip(int32_t h, int32_t idx, uint32_t mode, int64_t arg);
int sceVideoOutWaitVblank(int32_t h);
typedef struct { void *data, *metadata, *r0, *r1; } ps5_videopuffer;
typedef struct { uint8_t r[80]; } ps5_videoattr;
void sceVideoOutSetBufferAttribute2(ps5_videoattr *a, uint64_t fmt, uint32_t tiling, uint32_t w, uint32_t h, uint64_t opt, uint32_t dcc, uint64_t dcc_clear);
int sceVideoOutRegisterBuffers2(int32_t h, int32_t set, int32_t start, ps5_videopuffer *b, int32_t n, ps5_videoattr *a, int32_t cat, void *opt);
int sceUserServiceInitialize(void *p);
int sceUserServiceGetInitialUser(int32_t *u);
int sceUserServiceGetForegroundUser(int32_t *u);   /* NEU 1.8 */
int scePadInit(void);
int scePadOpen(int32_t user, int32_t type, int32_t index, void *param);
int scePadReadState(int32_t h, void *data);
int scePadClose(int32_t h);   /* NEU 1.8 */
int scePadSetLightBar(int32_t h, void *farbe);
int scePadSetVibration(int32_t h, const void *param);   /* NEU 2.0: ScePadVibrationParam { großer Motor, kleiner Motor } */

/* ------------------------------------------------------------------ Fehler, Zeit */
static char fehler_text[256];
static void fehler(const char *t) { snprintf(fehler_text, sizeof fehler_text, "%s", t); }
const char *SDL_GetError(void) { return fehler_text; }
void SDL_ClearError(void) { fehler_text[0] = 0; }

static uint64_t ms_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
static uint64_t ms_start;
Uint32 SDL_GetTicks(void) { if (!ms_start) ms_start = ms_jetzt(); return (Uint32)(ms_jetzt() - ms_start); }
void SDL_Delay(Uint32 ms) { sceKernelUsleep(ms * 1000u); }

/* ------------------------------------------------------------------ Pixel-Formate */
static SDL_PixelFormat F_ABGR = { SDL_PIXELFORMAT_ABGR8888, NULL, 32, 4, {0,0}, 0x000000FFu, 0x0000FF00u, 0x00FF0000u, 0xFF000000u, 0,0,0,0, 0,8,16,24, 1, NULL };
static SDL_PixelFormat F_ARGB = { SDL_PIXELFORMAT_ARGB8888, NULL, 32, 4, {0,0}, 0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0xFF000000u, 0,0,0,0, 16,8,0,24, 1, NULL };
static SDL_PixelFormat F_RGB24 = { SDL_PIXELFORMAT_RGB24, NULL, 24, 3, {0,0}, 0x000000FFu, 0x0000FF00u, 0x00FF0000u, 0, 0,0,0,8, 0,8,16,0, 1, NULL };
static SDL_PixelFormat *format_zu(Uint32 f)
{
    if (f == SDL_PIXELFORMAT_ABGR8888) return &F_ABGR;
    if (f == SDL_PIXELFORMAT_ARGB8888) return &F_ARGB;
    if (f == SDL_PIXELFORMAT_RGB24) return &F_RGB24;
    return NULL;
}
Uint32 SDL_MapRGB(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b)
{ return ((Uint32)r << f->Rshift) | ((Uint32)g << f->Gshift) | ((Uint32)b << f->Bshift) | f->Amask; }
void SDL_GetRGB(Uint32 p, const SDL_PixelFormat *f, Uint8 *r, Uint8 *g, Uint8 *b)
{ *r = (Uint8)((p & f->Rmask) >> f->Rshift); *g = (Uint8)((p & f->Gmask) >> f->Gshift); *b = (Uint8)((p & f->Bmask) >> f->Bshift); }

/* ein Pixel lesen/schreiben als r, g, b, a (für Umwandeln und Kopieren zwischen Formaten) */
static inline void lies(const SDL_Surface *s, int x, int y, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a)
{
    const Uint8 *z = (const Uint8 *)s->pixels + (size_t)y * (size_t)s->pitch;
    const SDL_PixelFormat *f = s->format;
    if (f->BytesPerPixel == 3) { const Uint8 *q = z + x * 3; *r = q[0]; *g = q[1]; *b = q[2]; *a = 255; return; }
    Uint32 p = ((const Uint32 *)z)[x];
    *r = (Uint8)((p & f->Rmask) >> f->Rshift); *g = (Uint8)((p & f->Gmask) >> f->Gshift); *b = (Uint8)((p & f->Bmask) >> f->Bshift);
    *a = f->Amask ? (Uint8)((p & f->Amask) >> f->Ashift) : 255;
}
static inline void schreib(SDL_Surface *s, int x, int y, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    Uint8 *z = (Uint8 *)s->pixels + (size_t)y * (size_t)s->pitch;
    const SDL_PixelFormat *f = s->format;
    if (f->BytesPerPixel == 3) { Uint8 *q = z + x * 3; q[0] = r; q[1] = g; q[2] = b; return; }
    ((Uint32 *)z)[x] = ((Uint32)r << f->Rshift) | ((Uint32)g << f->Gshift) | ((Uint32)b << f->Bshift) | (f->Amask ? ((Uint32)a << f->Ashift) : 0);
}

/* ------------------------------------------------------------------ Flächen */
static SDL_Surface *flaeche_neu(void *px, int w, int h, int pitch, SDL_PixelFormat *f, int eigen)
{
    SDL_Surface *s = calloc(1, sizeof *s);
    if (!s) { fehler("kein Speicher"); return NULL; }
    s->format = f; s->w = w; s->h = h; s->pitch = pitch; s->pixels = px; s->ps5_eigen = eigen;
    s->clip_rect.w = w; s->clip_rect.h = h; s->refcount = 1;
    s->ps5_mischen = f->Amask ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE;   /* wie SDL: Formate mit Alpha mischen beim Kopieren */
    return s;
}
SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int w, int h, int depth, Uint32 format)
{
    (void)flags; (void)depth;
    SDL_PixelFormat *f = format_zu(format);
    if (!f || w <= 0 || h <= 0) { fehler("Format/Größe nicht unterstützt"); return NULL; }
    int pitch = (w * f->BytesPerPixel + 3) & ~3;
    /* NEU 1.4 (23.11.2026: Hintergrund fehlte in der App): große Flächen (ab 512 KB, z. B. das Hintergrundbild mit 8 MB) direkt vom System -
     * der normale Speicher der App reicht dafür nicht. mmap liefert sie schon genullt. ps5_eigen 2 = mit munmap zurückgeben. */
    size_t n = (size_t)pitch * (size_t)h; int eigen = 1; void *px;
    if (n >= (size_t)512 * 1024) { px = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (px == MAP_FAILED) px = NULL; eigen = 2; }
    else px = calloc((size_t)pitch, (size_t)h);
    if (!px) { fehler("kein Speicher"); return NULL; }
    SDL_Surface *s = flaeche_neu(px, w, h, pitch, f, eigen);
    if (!s) { if (eigen == 2) munmap(px, n); else free(px); }
    return s;
}
SDL_Surface *SDL_CreateRGBSurfaceWithFormatFrom(void *pixels, int w, int h, int depth, int pitch, Uint32 format)
{
    (void)depth;
    SDL_PixelFormat *f = format_zu(format);
    if (!f || !pixels || w <= 0 || h <= 0) { fehler("Format nicht unterstützt"); return NULL; }
    return flaeche_neu(pixels, w, h, pitch, f, 0);
}
void SDL_FreeSurface(SDL_Surface *s)
{
    if (!s) return;
    if (s->ps5_eigen == 2) munmap(s->pixels, (size_t)s->pitch * (size_t)s->h); else if (s->ps5_eigen) free(s->pixels);
    free(s);
}
int SDL_LockSurface(SDL_Surface *s) { (void)s; return 0; }
void SDL_UnlockSurface(SDL_Surface *s) { (void)s; }
int SDL_SetSurfaceBlendMode(SDL_Surface *s, SDL_BlendMode m) { if (!s) return -1; s->ps5_mischen = m; return 0; }

SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, const SDL_PixelFormat *fmt, Uint32 flags)
{
    (void)flags;
    if (!src || !fmt) { fehler("ConvertSurface: nichts"); return NULL; }
    SDL_Surface *d = SDL_CreateRGBSurfaceWithFormat(0, src->w, src->h, fmt->BitsPerPixel, fmt->format);
    if (!d) return NULL;
    for (int y = 0; y < src->h; y++)
        for (int x = 0; x < src->w; x++) { Uint8 r, g, b, a; lies(src, x, y, &r, &g, &b, &a); schreib(d, x, y, r, g, b, a); }
    if (d->format->Amask) d->ps5_mischen = src->format->Amask ? src->ps5_mischen : SDL_BLENDMODE_NONE;
    return d;
}
SDL_Surface *SDL_ConvertSurfaceFormat(SDL_Surface *src, Uint32 format, Uint32 flags)
{
    SDL_PixelFormat *f = format_zu(format);
    if (!f) { fehler("ConvertSurfaceFormat: Format nicht unterstützt"); return NULL; }
    return SDL_ConvertSurface(src, f, flags);
}

/* Rechteck auf die Fläche zuschneiden; false = nichts übrig */
static bool zuschneiden(int *x, int *y, int *w, int *h, int sw, int sh)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > sw) *w = sw - *x;
    if (*y + *h > sh) *h = sh - *y;
    return *w > 0 && *h > 0;
}
int SDL_FillRect(SDL_Surface *d, const SDL_Rect *r, Uint32 farbe)
{
    if (!d) return -1;
    int x = 0, y = 0, w = d->w, h = d->h;
    if (r) { x = r->x; y = r->y; w = r->w; h = r->h; }
    if (!zuschneiden(&x, &y, &w, &h, d->w, d->h)) return 0;
    if (d->format->BytesPerPixel == 4) {
        for (int j = 0; j < h; j++) { Uint32 *z = (Uint32 *)((Uint8 *)d->pixels + (size_t)(y + j) * (size_t)d->pitch) + x; for (int i = 0; i < w; i++) z[i] = farbe; }
    } else {
        Uint8 rr = (Uint8)farbe, gg = (Uint8)(farbe >> 8), bb = (Uint8)(farbe >> 16);
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) schreib(d, x + i, y + j, rr, gg, bb, 255);
    }
    return 0;
}
/* Quelle (sx, sy) auf Ziel (dx, dy) - mit Mischen wie SDL_BLENDMODE_BLEND: Farbe = Quelle*a + Ziel*(1-a), Alpha = a + Ziel*(1-a) */
static inline void pixel_kopieren(SDL_Surface *s, int sx, int sy, SDL_Surface *d, int dx, int dy, bool mischen)
{
    Uint8 r, g, b, a; lies(s, sx, sy, &r, &g, &b, &a);
    if (mischen && a < 255) {
        if (a == 0) return;
        Uint8 r2, g2, b2, a2; lies(d, dx, dy, &r2, &g2, &b2, &a2);
        unsigned ai = a, bi = 255u - a;
        r = (Uint8)((r * ai + r2 * bi) / 255u); g = (Uint8)((g * ai + g2 * bi) / 255u); b = (Uint8)((b * ai + b2 * bi) / 255u);
        a = (Uint8)(a + (a2 * bi) / 255u);
    }
    schreib(d, dx, dy, r, g, b, a);
}
int SDL_BlitSurface(SDL_Surface *s, const SDL_Rect *sr, SDL_Surface *d, SDL_Rect *dr)
{
    if (!s || !d) { fehler("Blit: nichts"); return -1; }
    int sx = 0, sy = 0, w = s->w, h = s->h;
    if (sr) { sx = sr->x; sy = sr->y; w = sr->w; h = sr->h; }
    if (!zuschneiden(&sx, &sy, &w, &h, s->w, s->h)) { if (dr) dr->w = dr->h = 0; return 0; }
    int dx = dr ? dr->x : 0, dy = dr ? dr->y : 0;
    int ox = dx, oy = dy;
    if (!zuschneiden(&dx, &dy, &w, &h, d->w, d->h)) { if (dr) dr->w = dr->h = 0; return 0; }
    sx += dx - ox; sy += dy - oy;
    bool mischen = s->ps5_mischen == SDL_BLENDMODE_BLEND && s->format->Amask;
    if (!mischen && s->format == d->format) {
        size_t n = (size_t)w * s->format->BytesPerPixel;
        for (int j = 0; j < h; j++)
            memcpy((Uint8 *)d->pixels + (size_t)(dy + j) * (size_t)d->pitch + (size_t)dx * d->format->BytesPerPixel,
                   (const Uint8 *)s->pixels + (size_t)(sy + j) * (size_t)s->pitch + (size_t)sx * s->format->BytesPerPixel, n);
    } else {
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pixel_kopieren(s, sx + i, sy + j, d, dx + i, dy + j, mischen);
    }
    if (dr) { dr->x = dx; dr->y = dy; dr->w = w; dr->h = h; }
    return 0;
}
int SDL_BlitScaled(SDL_Surface *s, const SDL_Rect *sr, SDL_Surface *d, SDL_Rect *dr)
{
    if (!s || !d) { fehler("BlitScaled: nichts"); return -1; }
    int sx = 0, sy = 0, sw = s->w, sh = s->h;
    if (sr) { sx = sr->x; sy = sr->y; sw = sr->w; sh = sr->h; }
    int dx = 0, dy = 0, dw = d->w, dh = d->h;
    if (dr) { dx = dr->x; dy = dr->y; dw = dr->w; dh = dr->h; }
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return 0;
    bool mischen = s->ps5_mischen == SDL_BLENDMODE_BLEND && s->format->Amask;
    for (int j = 0; j < dh; j++) {
        int ty = dy + j; if (ty < 0 || ty >= d->h) continue;
        int qy = sy + (int)((long)j * sh / dh); if (qy < 0 || qy >= s->h) continue;
        for (int i = 0; i < dw; i++) {
            int tx = dx + i; if (tx < 0 || tx >= d->w) continue;
            int qx = sx + (int)((long)i * sw / dw); if (qx < 0 || qx >= s->w) continue;
            pixel_kopieren(s, qx, qy, d, tx, ty, mischen);
        }
    }
    return 0;
}
int SDL_SaveBMP(SDL_Surface *s, const char *file) { (void)s; (void)file; fehler("SaveBMP gibt es in der App nicht"); return -1; }

/* ------------------------------------------------------------------ Fenster = VideoOut */
#define BILD_B 1920
#define BILD_H 1080
#define PUFFER_BYTE 0x1000000u          /* je Puffer 16 MB (wie das Boilerplate; gekachelt belegt 1080p rund 8,6 MB) */
struct SDL_Window { int video; void *speicher; ps5_videopuffer puffer[2]; int hinten; int64_t nr; SDL_Surface *flaeche; };
static struct SDL_Window FENSTER;
static bool fenster_da;
/* Kachel-Aufbau von VideoOut: Bytes = Block(x/128, y/128) * 64 KB + (fy(y) ^ fx(x)) - fy, fx hängen nur von y bzw. x ab */
static uint32_t k_yb[BILD_H], k_yf[BILD_H], k_xb[BILD_B], k_xf[BILD_B];
static size_t k_belegt;
static void kacheln_vorbereiten(void)
{
    const uint32_t bloecke_je_zeile = (BILD_B + 127u) >> 7;
    for (uint32_t y = 0; y < BILD_H; y++) {
        k_yb[y] = ((y >> 7) * bloecke_je_zeile) << 16;
        k_yf[y] = ((y << 4) & 0x70u) ^ ((y << 5) & 0xf00u) ^ ((y << 9) & 0x1000u) ^ ((y << 8) & 0x4000u);
    }
    for (uint32_t x = 0; x < BILD_B; x++) {
        k_xb[x] = (x >> 7) << 16;
        k_xf[x] = ((x << 2) & 0xcu) ^ ((x << 5) & 0x380u) ^ ((x << 4) & 0x400u) ^ ((x << 6) & 0x800u) ^ ((x << 9) & 0xa000u);
    }
    k_belegt = (size_t)(((BILD_H + 127u) >> 7) * bloecke_je_zeile) << 16;
}
static void puffer_leeren(void *adr, size_t n)   /* aus dem Cache schreiben, dann Speicher-Schranke (wie das Boilerplate) */
{
    Uint8 *p = adr, *e = p + n;
    for (; p < e; p += 64) __asm__ volatile("clflush (%0)" : : "r"(p) : "memory");
    __asm__ volatile("mfence" ::: "memory");
}
/* NEU 1.4 (23.11.2026, Messung "flüssiger"): Zeit der drei Teile der Ausgabe in Mikrosekunden - die App liest und setzt sie zurück */
uint64_t ps5app_us_kopie, ps5app_us_leeren, ps5app_us_warten, ps5app_n_ausgaben, ps5app_n_ohne_warten;
static uint64_t us_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
/* Abstand der Bildwechsel des Fernsehers (beim Öffnen gemessen) und Zeitpunkt des zuletzt geschickten Wechsels */
static uint64_t vblank_us = 16667, letzter_wechsel_us, vblank_zuletzt_us;   /* vblank_zuletzt_us: Zeitpunkt eines Bildwechsels (Takt) */
SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags)
{
    (void)title; (void)x; (void)y; (void)flags;
    if (fenster_da) return &FENSTER;
    if (w != BILD_B || h != BILD_H) { fehler("nur 1920x1080"); return NULL; }
#ifdef GPU   /* NEU 2.0: den Bildschirm übernimmt ps5-opengl (ps5app/gpu_ps5.c) - hier nur die Fläche im Arbeitsspeicher, die app.c erwartet */
    FENSTER.flaeche = SDL_CreateRGBSurfaceWithFormat(0, BILD_B, BILD_H, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!FENSTER.flaeche) return NULL;
    FENSTER.flaeche->ps5_mischen = SDL_BLENDMODE_NONE;
    sceSystemServiceHideSplashScreen();
    fenster_da = true; return &FENSTER;
#endif
    sceSystemServiceHideSplashScreen();
    int v = sceVideoOutOpen(0xff, 0, 0, NULL);
    if (v < 0) { fehler("sceVideoOutOpen fehlgeschlagen"); return NULL; }
    size_t gesamt = sceKernelGetDirectMemorySize();
    int64_t phys = 0; void *m = NULL;
    if (gesamt < 2 * (size_t)PUFFER_BYTE || sceKernelAllocateDirectMemory(0, (int64_t)gesamt, 2 * (size_t)PUFFER_BYTE, 0x200000, 3, &phys) < 0
        || sceKernelMapDirectMemory(&m, 2 * (size_t)PUFFER_BYTE, 0x33, 0, phys, 0x200000) < 0 || !m) { fehler("Bildspeicher fehlt"); return NULL; }
    memset(m, 0, 2 * (size_t)PUFFER_BYTE); puffer_leeren(m, 2 * (size_t)PUFFER_BYTE);
    FENSTER.video = v; FENSTER.speicher = m;
    FENSTER.puffer[0].data = m; FENSTER.puffer[1].data = (Uint8 *)m + PUFFER_BYTE;
    ps5_videoattr attr; memset(&attr, 0, sizeof attr);
    sceVideoOutSetFlipRate(v, 0);
    sceVideoOutSetBufferAttribute2(&attr, 0x8000000022000000ull, 0, BILD_B, BILD_H, 0, 0, 0);   /* RGBA8 sRGB, gekachelt */
    if (sceVideoOutRegisterBuffers2(v, 0, 0, FENSTER.puffer, 2, &attr, 0, NULL) < 0) { fehler("Puffer nicht registriert"); return NULL; }
    kacheln_vorbereiten();
    FENSTER.flaeche = SDL_CreateRGBSurfaceWithFormat(0, BILD_B, BILD_H, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!FENSTER.flaeche) return NULL;
    FENSTER.flaeche->ps5_mischen = SDL_BLENDMODE_NONE;
    sceVideoOutSubmitFlip(v, 0, 1, 1); sceVideoOutWaitVblank(v);
    {   /* NEU 1.4: Abstand der Bildwechsel messen (60 Hz = 16,7 ms, 50 Hz = 20 ms, 120 Hz = 8,3 ms) */
        uint64_t a = us_jetzt(); for (int i = 0; i < 4; i++) sceVideoOutWaitVblank(v);
        uint64_t e = us_jetzt(), d = (e - a) / 4; vblank_us = d < 7000 ? 7000 : d > 21000 ? 21000 : d;
        vblank_zuletzt_us = e;
    }
    letzter_wechsel_us = us_jetzt();
    FENSTER.hinten = 1; FENSTER.nr = 1;
    fenster_da = true;
    return &FENSTER;
}
void SDL_DestroyWindow(SDL_Window *w) { (void)w; }
SDL_Surface *SDL_GetWindowSurface(SDL_Window *w) { return w ? w->flaeche : NULL; }
int SDL_UpdateWindowSurface(SDL_Window *w)
{
#ifdef GPU
    (void)w; return 0;   /* 2.0: gezeigt wird über plattform_gpu_zeigen */
#endif
    if (!w || !w->flaeche) return -1;
    Uint8 *ziel = w->puffer[w->hinten].data;
    const SDL_Surface *s = w->flaeche;
    /* NEU 1.4 (PS5-Messung 23.11.2026: nach jedem Bild 5-9 ms Warten auf den Bildwechsel; dauerte ein Bild etwas über 16,7 ms, fiel die App
     * auf 30 Bilder/s): gewartet wird nur noch, bevor in den Puffer geschrieben wird - und nur, wenn der zuletzt geschickte Wechsel noch
     * nicht gezeigt sein kann (sonst stünde dieser Puffer noch auf dem Bildschirm): ist seit dem Schicken schon ein ganzer Bildwechsel-Abstand
 * vorbei, ist er sicher gezeigt. Erster Versuch mit sceVideoOutGetFlipStatus ließ die App abstürzen - deshalb nur über die Zeit. */
    uint64_t tw = us_jetzt();
    {   /* NEU 1.4 (2. Messung): der geschickte Wechsel wird beim ersten Bildwechsel nach dem Schicken gezeigt. Aus dem Takt (letzter
         * bekannter Bildwechsel + Abstand) ergibt sich dieser Zeitpunkt; ist er (mit Sicherheitsabstand) vorbei, wird nicht gewartet.
         * Sonst einmal auf den Bildwechsel warten - das ist dann genau dieser - und den Takt neu setzen. */
        uint64_t jetzt = us_jetzt(), S = letzter_wechsel_us, T = vblank_zuletzt_us, V;
        V = S > T ? T + ((S - T) / vblank_us + 1) * vblank_us : T + vblank_us;
        if (jetzt >= V + 500) ps5app_n_ohne_warten++;
        else { sceVideoOutWaitVblank(w->video); vblank_zuletzt_us = us_jetzt(); }
    }
    ps5app_us_warten += us_jetzt() - tw;
    uint64_t t0 = us_jetzt();
    for (int y = 0; y < BILD_H; y++) {
        const Uint32 *q = (const Uint32 *)((const Uint8 *)s->pixels + (size_t)y * (size_t)s->pitch);
        Uint8 *zb = ziel + k_yb[y]; const uint32_t yf = k_yf[y];
        for (int x = 0; x < BILD_B; x++) *(Uint32 *)(zb + k_xb[x] + (yf ^ k_xf[x])) = q[x] | 0xFF000000u;
    }
    uint64_t t1 = us_jetzt();
    puffer_leeren(ziel, k_belegt);
    uint64_t t2 = us_jetzt();
    if (sceVideoOutSubmitFlip(w->video, w->hinten, 1, ++w->nr) < 0) { sceVideoOutWaitVblank(w->video); sceVideoOutSubmitFlip(w->video, w->hinten, 1, w->nr); }   /* der vorige Wechsel steht noch an */
    uint64_t t3 = us_jetzt(); letzter_wechsel_us = t3;
    ps5app_us_kopie += t1 - t0; ps5app_us_leeren += t2 - t1; ps5app_us_warten += t3 - t2; ps5app_n_ausgaben++;
    w->hinten ^= 1;
    return 0;
}

/* ------------------------------------------------------------------ Controller = ScePad */
struct SDL_GameController { int dummy; };
static struct SDL_GameController PAD_OBJ;
static int pad = -1;
static bool pad_versucht;
static Uint32 pad_knoepfe;      /* zuletzt gelesene ScePad-Knöpfe */
static Uint8 pad_l2, pad_r2;
static uint64_t pad_gelesen_ms;
static const struct { Uint32 bit; int knopf; } ZUORDNUNG[] = {
    { 0x4000, SDL_CONTROLLER_BUTTON_A }, { 0x2000, SDL_CONTROLLER_BUTTON_B }, { 0x8000, SDL_CONTROLLER_BUTTON_X }, { 0x1000, SDL_CONTROLLER_BUTTON_Y },
    { 0x0008, SDL_CONTROLLER_BUTTON_START }, { 0x0400, SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { 0x0800, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
    { 0x0002, SDL_CONTROLLER_BUTTON_LEFTSTICK }, { 0x0004, SDL_CONTROLLER_BUTTON_RIGHTSTICK },
    { 0x0010, SDL_CONTROLLER_BUTTON_DPAD_UP }, { 0x0040, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
    { 0x0080, SDL_CONTROLLER_BUTTON_DPAD_LEFT }, { 0x0020, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
    { 0x100000, SDL_CONTROLLER_BUTTON_TOUCHPAD },
};
#define ZUORDNUNG_N ((int)(sizeof ZUORDNUNG / sizeof ZUORDNUNG[0]))

/* kleine Warteschlange für Ereignisse - NEU 1.4 (da_Chris86 23.11.2026: Tasten gingen verloren): der Controller wird in einem eigenen
 * Faden gelesen; die Warteschlange ist darum durch eine Sperre geschützt */
static pthread_mutex_t s_m = PTHREAD_MUTEX_INITIALIZER;
static SDL_Event schlange[128]; static int s_kopf, s_n, s_ab;   /* s_ab: davon gedrückte Tasten */
static void ereignis(const SDL_Event *e) { pthread_mutex_lock(&s_m); if (s_n < 128) { schlange[(s_kopf + s_n) % 128] = *e; s_n++; if (e->type == SDL_CONTROLLERBUTTONDOWN) s_ab++; } pthread_mutex_unlock(&s_m); }
/* NEU 1.4: wartet ein neuer Tastendruck? (Loslassen zählt nicht - sonst bräche das Loslassen der Taste, die den Übergang auslöste, ihn ab) */
int ps5app_eingabe_wartet(void) { pthread_mutex_lock(&s_m); int n = s_ab; pthread_mutex_unlock(&s_m); return n; }

static void pad_lesen(void);
static volatile bool pad_faden_an;
/* NEU 1.4 (da_Chris86 23.11.2026: "ruckelt", von 20 Tastendrücken kamen 6 an): bisher las die App den Controller nur, wenn die Hauptschleife
 * nach Ereignissen fragte - während eines Übergangs (0,2 s) oder einer Anfrage an den Hintergrund nicht. Ein kurzer Druck fiel dazwischen
 * und ging verloren. Jetzt liest ein eigener Faden alle 4 ms und reiht jede Änderung ein. */
/* NEU 1.8 (PS5-Test .102 13.12.2026 11:43-11:45: die App-Anzeige als Oberfläche der ELF - gestartet von der ELF, nicht vom Spieler über ihre
 * Kachel - ließ sich nicht mit dem Controller bedienen): bisher wurde der Controller nur für den Startbenutzer der App geöffnet und bei einem
 * Fehlschlag nie wieder versucht. Jetzt: Startbenutzer, sonst der Benutzer im Vordergrund; klappt beides nicht, jede Sekunde neu. Was geklappt
 * hat, geht mit dem Speicherstand ins Kernel-Protokoll des Hintergrunds (ps5app_pad_text). */
static int32_t pad_nutzer = -1;
static int pad_quelle = 0, pad_r_start = 1, pad_r_vg = 1, pad_r_offen = 1, pad_versuche = 0;
/* NEU 1.8: als Oberfläche der ELF friert die PS5 die Anzeige wie ein Spiel ein und holt sie zurück (die App beendet sie dagegen) - liefert der
 * Controller danach nur noch Fehler, wird er geschlossen und neu geöffnet (pad_faden) */
static int pad_lesefehler = 0, pad_fehler_folge = 0, pad_r_lesen = 0, pad_neu = 0;
static int name_erg = 1;   /* NEU 1.8: Ergebnis von sceKernelSetProcessName (1 = nicht versucht) */
static bool pad_oeffnen(void)
{
    pad_versuche++;
    int32_t n = -1; pad_r_start = sceUserServiceGetInitialUser(&n);
    if (pad_r_start == 0 && n >= 0) {
        int p = scePadOpen(n, 0, 0, NULL); pad_r_offen = p;
        if (p >= 0) { pad_nutzer = n; pad_quelle = 1; pad = p; return true; }
    }
    int32_t v = -1; pad_r_vg = sceUserServiceGetForegroundUser(&v);
    if (pad_r_vg == 0 && v >= 0 && v != n) {
        int p = scePadOpen(v, 0, 0, NULL); pad_r_offen = p;
        if (p >= 0) { pad_nutzer = v; pad_quelle = 2; pad = p; return true; }
    }
    return false;
}
static void pad_dazu(void) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERDEVICEADDED; e.cdevice.which = 0; ereignis(&e); }
void ps5app_pad_text(char *z, size_t n)
{
    if (n) snprintf(z, n, ", Controller: %s Benutzer %s (%s), Startbenutzer 0x%08X, Vordergrund 0x%08X, scePadOpen 0x%08X, Versuche %d, Lesefehler %d (zuletzt 0x%08X), neu geoeffnet %d, Prozessname 0x%08X",
                     pad >= 0 ? "offen," : "NICHT offen,", pad_nutzer >= 0 ? "da" : "fehlt" /* nie die Nummer selbst (31.12.2026): sie gehört zum Konto */, pad_quelle == 1 ? "Startbenutzer" : pad_quelle == 2 ? "Vordergrund" : "-",
                     (unsigned)pad_r_start, (unsigned)pad_r_vg, (unsigned)pad_r_offen, pad_versuche, pad_lesefehler, (unsigned)pad_r_lesen, pad_neu, (unsigned)name_erg);
}
/* NEU 2.0 (Effekt 6, da_Chris86 23.12.2026: "Vibration mit Gefühl"): SDL_GameControllerRumble über scePadSetVibration; nach der Dauer
 * schaltet der Controller-Faden die Motoren wieder aus (vib_pruefen) */
static uint64_t vib_bis;
static void vib_setzen(Uint8 gross, Uint8 klein) { if (pad < 0) return; _Alignas(4) Uint8 v[4] = { gross, klein, 0, 0 }; scePadSetVibration(pad, v); }
static void vib_pruefen(void)
{
    uint64_t b = __atomic_load_n(&vib_bis, __ATOMIC_ACQUIRE);
    if (b && ms_jetzt() >= b && __atomic_compare_exchange_n(&vib_bis, &b, 0, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) vib_setzen(0, 0);
}
int SDL_GameControllerRumble(SDL_GameController *c, Uint16 low, Uint16 high, Uint32 ms)
{
    if (!c || pad < 0) return -1;
    vib_setzen((Uint8)(low >> 8), (Uint8)(high >> 8));
    __atomic_store_n(&vib_bis, (low || high) ? ms_jetzt() + (ms ? ms : 1) : 0, __ATOMIC_RELEASE);
    return 0;
}
static void *pad_faden(void *x)
{
    (void)x;
    uint64_t zuletzt = 0;
    for (;;) {
        if (pad >= 0) { pad_lesen(); vib_pruefen(); }
        else if (ms_jetzt() - zuletzt >= 1000) { zuletzt = ms_jetzt(); if (pad_oeffnen()) pad_dazu(); }
        sceKernelUsleep(4000);
    }
    return NULL;
}
/* NEU 1.8: läuft das App-Programm als Oberfläche der ELF (Startordner PSCL00002), heißt der Prozess wie die bisherige ELF-Oberfläche
 * "ps5cleanup_ui" statt "eboot.bin" - ps4mount hält jeden Prozess "eboot.bin" für ein offenes Spiel (gasb07/ps4mount src/main.c open_games):
 * es weigerte sich dann anzuhalten ("Close PSCL00002 before stopping"), PS4-Spiele blieben stehen. Umbenannt wird über libkernel
 * (sceKernelSetProcessName) - ein eigener syscall-Befehl im App-Programm bricht auf der PS5 sofort ab (SYSTEM_ILLEGAL_FUNCTION_CALL, .102 13.12.2026).
 * NEU 2.1 (F-123; #3752, #4091, #1637): auch die App (PSCL00001) benennt sich um, in "ps5cleanup_app" - bis 2.0 hieß sie "eboot.bin", und ps4mount weigerte sich
 * aus der App heraus immer ("Close PSCL00001 before stopping"). Ein eigener Name, damit die ELF sie nicht für ihre eigene Oberfläche hält (start/ps5cleanup.c UI_NAME) */
static void name_setzen(void)
{
    FILE *f = fopen("/app0/sce_sys/param.json", "r");
    if (!f) return;
    char b[2048]; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f);
    const char *nm = strstr(b, "\"PSCL00002\"") ? "ps5cleanup_ui" : strstr(b, "\"PSCL00001\"") ? "ps5cleanup_app" : NULL;
    if (nm) name_erg = sceKernelSetProcessName(nm);
}
static void pad_starten(void)
{
    if (pad_versucht) return;
    pad_versucht = true;
    sceUserServiceInitialize(NULL);
    scePadInit();
    if (pad_oeffnen()) pad_dazu(); else fehler("scePadOpen fehlgeschlagen");
    pthread_t t; if (pthread_create(&t, NULL, pad_faden, NULL) == 0) { pthread_detach(t); pad_faden_an = true; }
}
/* ScePad lesen und Änderungen als Ereignisse einreihen */
static void pad_lesen(void)
{
    if (pad < 0) return;
    uint64_t t = ms_jetzt();
    if (t - pad_gelesen_ms < 4) return;
    pad_gelesen_ms = t;
    _Alignas(16) Uint8 d[256]; memset(d, 0, sizeof d);
    {   int rl = scePadReadState(pad, d);
        if (rl != 0) {
            fehler("scePadReadState fehlgeschlagen"); pad_lesefehler++; pad_r_lesen = rl;
            if (++pad_fehler_folge >= 25) { int alt = pad; pad = -1; pad_fehler_folge = 0; pad_neu++; scePadClose(alt); }   /* ~0,1 s nur Fehler: neu öffnen */
            return;
        }
        pad_fehler_folge = 0;
    }
    Uint32 k; memcpy(&k, d, 4);
    Uint8 l2 = d[8], r2 = d[9];
    Uint32 anders = k ^ pad_knoepfe;
    for (int i = 0; i < ZUORDNUNG_N; i++) if (anders & ZUORDNUNG[i].bit) {
        SDL_Event e; memset(&e, 0, sizeof e);
        e.type = (k & ZUORDNUNG[i].bit) ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
        e.cbutton.button = (Uint8)ZUORDNUNG[i].knopf; e.cbutton.state = (k & ZUORDNUNG[i].bit) ? 1 : 0; e.cbutton.timestamp = SDL_GetTicks();
        ereignis(&e);
    }
    if (l2 != pad_l2) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERLEFT; e.caxis.value = (Sint16)(l2 * 32767 / 255); ereignis(&e); }
    if (r2 != pad_r2) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERRIGHT; e.caxis.value = (Sint16)(r2 * 32767 / 255); ereignis(&e); }
    pad_knoepfe = k; pad_l2 = l2; pad_r2 = r2;
}
int SDL_PollEvent(SDL_Event *e)
{
    if (!pad_faden_an) { pthread_mutex_lock(&s_m); int n = s_n; pthread_mutex_unlock(&s_m); if (!n) pad_lesen(); vib_pruefen(); }
    pthread_mutex_lock(&s_m);
    if (s_n == 0) { pthread_mutex_unlock(&s_m); return 0; }
    if (schlange[s_kopf].type == SDL_CONTROLLERBUTTONDOWN && s_ab > 0) s_ab--;
    if (e) *e = schlange[s_kopf];
    s_kopf = (s_kopf + 1) % 128; s_n--;
    pthread_mutex_unlock(&s_m);
    return 1;
}
int SDL_NumJoysticks(void) { return pad >= 0 ? 1 : 0; }
SDL_bool SDL_IsGameController(int i) { return (i == 0 && pad >= 0) ? SDL_TRUE : SDL_FALSE; }
SDL_GameController *SDL_GameControllerOpen(int i) { return (i == 0 && pad >= 0) ? &PAD_OBJ : NULL; }
void SDL_GameControllerClose(SDL_GameController *c) { (void)c; }
SDL_bool SDL_GameControllerGetAttached(SDL_GameController *c) { return (c && pad >= 0) ? SDL_TRUE : SDL_FALSE; }
Uint8 SDL_GameControllerGetButton(SDL_GameController *c, SDL_GameControllerButton b)
{
    if (!c || pad < 0) return 0;
    if (!pad_faden_an && ms_jetzt() - pad_gelesen_ms > 10) pad_lesen();   /* frisch genug für "wird gehalten" (sonst liest der Faden) */
    for (int i = 0; i < ZUORDNUNG_N; i++) if (ZUORDNUNG[i].knopf == (int)b) return (pad_knoepfe & ZUORDNUNG[i].bit) ? 1 : 0;
    return 0;
}
SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *c) { return (SDL_Joystick *)c; }
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j) { return j ? 0 : -1; }
int SDL_GameControllerSetLED(SDL_GameController *c, Uint8 r, Uint8 g, Uint8 b)
{
    if (!c || pad < 0) return -1;
    Uint8 farbe[4] = { r, g, b, 0 };
    return scePadSetLightBar(pad, farbe);
}

/* ------------------------------------------------------------------ Tastatur: Sonys Bildschirmtastatur (SceImeDialog)
 * NEU 1.4 (PS5-Prüfung 26.11.2026: "LÖSCHEN eintippen" zeigte nur "Die Tastatur ließ sich nicht öffnen" - die drei Funktionen waren hier
 * leer, seit die App in 1.4 auf diesen eigenen Unterbau umgestellt wurde; in 1.3 kam die Tastatur aus dem SDL2 für die PS5). Ohne
 * Tastatur gingen in der App weder "Alles bereinigen" noch der Text der Rückmeldung.
 * Laden wie in der Vorlage beschrieben (ps5-native-app-boilerplate, docs/CURL.md: ProsperoRadio lädt "keyboard dialog" 0x0096 als Erstes):
 * Sonys Systemmodul 0x0096 gleich beim Start (SDL_Init), danach gehen die Aufrufe direkt. PS5-Tests 26.11.2026 zu anderen Wegen: ohne
 * Laden Absturz bei Adresse 0; "/system/common/lib/..." gibt es in der App nicht (0x80020002); über das Zufallswort geladen, aber die
 * Funktionen über ihre Namen nicht auffindbar (0x80020003).
 * Aufbau der Parameter wie im SDL2 für die PS5 (SDL_ps5keyboard.c); Sonys Zeichen sind 16 Bit (UTF-16), darum eigene Umwandlung nach
 * UTF-8. Der Text geht als SDL_TEXTINPUT an die App (höchstens 31 Byte je Ereignis). */
int sceSysmoduleLoadModule(uint16_t id);
typedef struct {
    int32_t userId; int32_t type; uint64_t supportedLanguages; int32_t enterLabel; int32_t inputMethod;
    void *filter; uint32_t option; uint32_t maxTextLength; uint16_t *inputTextBuffer;
    float posx, posy; int32_t halign, valign; const uint16_t *placeholder; const uint16_t *title; int8_t reserved[16];
} ime_param_t;
typedef struct { int32_t outcome; int8_t reserved[12]; } ime_ergebnis_t;
int sceImeDialogInit(const ime_param_t *p, void *x);
int sceImeDialogGetStatus(void);
int sceImeDialogGetResult(ime_ergebnis_t *r);
int sceImeDialogTerm(void);
int sceImeDialogAbort(void);
static int ime_modul = 1;   /* Rückgabe von sceSysmoduleLoadModule(0x0096); 1 = noch nicht versucht */
static uint16_t ime_text[201], ime_leer[1];
static ime_param_t ime_p;
static volatile int ime_offen;   /* 0 zu, 1 offen (Sonys Dialog läuft), 2 eben fertig - der Text ist eingereiht, beim nächsten Fragen "zu" */
static void ime_vorladen(void) { if (ime_modul == 1) ime_modul = sceSysmoduleLoadModule(0x0096); }
static bool ime_laden(void)
{
    ime_vorladen();
    if (ime_modul < 0) { char t[96]; snprintf(t, sizeof t, "Tastatur-Modul 0x0096: 0x%08X", (unsigned)ime_modul); fehler(t); return false; }
    return true;
}
/* UTF-16 -> UTF-8, als Textereignisse zu höchstens 31 Byte (nie mitten in einem Zeichen geteilt) */
static void ime_text_senden(void)
{
    char z[8]; SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_TEXTINPUT; size_t n = 0;
    for (int i = 0; i < 200 && ime_text[i]; i++) {
        uint32_t c = ime_text[i];
        if (c >= 0xD800 && c < 0xDC00 && ime_text[i + 1] >= 0xDC00 && ime_text[i + 1] < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (ime_text[i + 1] - 0xDC00); i++; }
        size_t l;
        if (c < 0x80) { z[0] = (char)c; l = 1; }
        else if (c < 0x800) { z[0] = (char)(0xC0 | (c >> 6)); z[1] = (char)(0x80 | (c & 0x3F)); l = 2; }
        else if (c < 0x10000) { z[0] = (char)(0xE0 | (c >> 12)); z[1] = (char)(0x80 | ((c >> 6) & 0x3F)); z[2] = (char)(0x80 | (c & 0x3F)); l = 3; }
        else { z[0] = (char)(0xF0 | (c >> 18)); z[1] = (char)(0x80 | ((c >> 12) & 0x3F)); z[2] = (char)(0x80 | ((c >> 6) & 0x3F)); z[3] = (char)(0x80 | (c & 0x3F)); l = 4; }
        if (n + l > sizeof e.text.text - 1) { e.text.text[n] = 0; ereignis(&e); memset(&e, 0, sizeof e); e.type = SDL_TEXTINPUT; n = 0; }
        memcpy(e.text.text + n, z, l); n += l;
    }
    if (n) { e.text.text[n] = 0; ereignis(&e); }
}
void SDL_StartTextInput(void)
{
    if (ime_offen == 1 || !ime_laden()) return;
    if (sceImeDialogGetStatus() == 2) sceImeDialogTerm();   /* ein fertiger, nicht abgeräumter Dialog verhindert den nächsten */
    sceUserServiceInitialize(NULL);
    /* NEU 1.8: wie beim Controller - als Oberfläche der ELF gibt es keinen Startbenutzer (sceUserServiceGetInitialUser 0x80960006,
     * PS5-Test .102 13.12.2026 11:58); dann der Benutzer, dessen Controller offen ist, sonst der im Vordergrund */
    int32_t nutzer = pad_nutzer;
    if (nutzer < 0 && (sceUserServiceGetInitialUser(&nutzer) != 0 || nutzer < 0)) { nutzer = -1; sceUserServiceGetForegroundUser(&nutzer); }
    memset(ime_text, 0, sizeof ime_text); memset(&ime_p, 0, sizeof ime_p);
    ime_p.userId = nutzer; ime_p.maxTextLength = 200; ime_p.inputTextBuffer = ime_text;
    ime_p.posx = 960.f; ime_p.posy = 540.f; ime_p.halign = 1; ime_p.valign = 1;   /* Mitte des Bildes */
    ime_p.placeholder = ime_leer; ime_p.title = ime_leer;
    SDL_ClearError();
    int r = sceImeDialogInit(&ime_p, NULL);
    if (r) { char t[96]; snprintf(t, sizeof t, "sceImeDialogInit: 0x%08X", (unsigned)r); fehler(t); return; }
    ime_offen = 1;
}
void SDL_StopTextInput(void)
{
    if (ime_modul < 0 || ime_modul == 1) return;
    if (ime_offen == 1) { int st = sceImeDialogGetStatus(); if (st == 1) sceImeDialogAbort(); if (st != 0) sceImeDialogTerm(); }
    ime_offen = 0;
}
SDL_bool SDL_IsScreenKeyboardShown(SDL_Window *w)
{
    (void)w;
    if (ime_offen == 2) { ime_offen = 0; return SDL_FALSE; }   /* der Text ist inzwischen abgeholt */
    if (ime_offen != 1) return SDL_FALSE;
    int st = sceImeDialogGetStatus();
    if (st == 1) return SDL_TRUE;
    if (st == 2) {   /* fertig: bei OK den Text einreihen; erst beim nächsten Fragen "zu", damit die App den Text vorher abholt */
        ime_ergebnis_t er; memset(&er, 0, sizeof er);
        if (sceImeDialogGetResult(&er) == 0 && er.outcome == 0) ime_text_senden();
        sceImeDialogTerm(); ime_offen = 2; return SDL_TRUE;
    }
    { char t[96]; snprintf(t, sizeof t, "sceImeDialogGetStatus: %d (Nutzer %s)", st, (int)ime_p.userId > 0 ? "da" : "fehlt"); fehler(t); }
    ime_offen = 0; return SDL_FALSE;   /* Status 0: der Dialog lief nie oder ist schon abgeräumt */
}

/* ------------------------------------------------------------------ Start/Ende */
int SDL_Init(Uint32 flags)
{
    ime_vorladen();   /* NEU 1.4: Sonys Tastatur-Modul als Erstes laden (siehe oben) */
    SDL_GetTicks();
    { static bool benannt; if (!benannt) { benannt = true; name_setzen(); } }   /* NEU 1.8 */
    if (flags & SDL_INIT_GAMECONTROLLER) pad_starten();
    return 0;
}
void SDL_Quit(void) { }
void ps5app_beenden(void)
{
    sceSystemServiceLoadExec("exit", NULL);   /* übliche Art, eine App zu beenden */
    for (;;) sceKernelUsleep(1000000);         /* falls das nicht greift: nie aus main zurückkehren */
}

/* NEU 2.0: Meldungen des Grafikchip-Starts (gpu_ps5.c) - die App schreibt sie ins Protokoll (ps5app_gpu_text) */
void plattform_protokoll_zeile(const char *t);
char ps5app_gpu_text[600];
void ps5app_gpu_melden(const char *t)
{
    size_t l = strlen(ps5app_gpu_text);
    if (l < sizeof ps5app_gpu_text - 1) snprintf(ps5app_gpu_text + l, sizeof ps5app_gpu_text - l, "%s%s", l ? " | " : "", t);
    printf("%s\n", t); plattform_protokoll_zeile(t);
}
