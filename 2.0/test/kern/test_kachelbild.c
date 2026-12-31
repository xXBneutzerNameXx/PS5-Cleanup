/* PS5 Cleanup 2.0 - Test F-073 (da_Chris86 30.12.2026 19:36, .44: Kachelbilder fehlten am Fernseher, im Browser waren sie da). Übersicht (128) und
 * Backup-Seite (117) teilen sich ein Bild. Kam die Backup-Seite zuerst, lag es zu klein auf dem Grafikchip, und die Übersicht zeichnete nichts.
 * Geprüft wird mit dem echten Grafikteil (gpu_zeichnen.c, Mesa): erst 117, dann 128 - die Kachel muss da sein. Gegenprobe: mit der alten Regel
 * ("Textur schon da?") bleibt sie leer, sonst würde dieser Test nichts beweisen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include "../../app/gpu_zeichnen.h"
static int fehler;
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
static unsigned char *keine_schrift(int f, int px, int cp, int *w, int *h, int *xo, int *yo) { (void)f; (void)px; (void)cp; *w = *h = *xo = *yo = 0; return NULL; }
static bool kontext(void)
{
    PFNEGLGETPLATFORMDISPLAYEXTPROC g = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = g ? g(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL) : eglGetDisplay(EGL_DEFAULT_DISPLAY); EGLint a, b;
    if (d == EGL_NO_DISPLAY || !eglInitialize(d, &a, &b) || !eglBindAPI(EGL_OPENGL_API)) return false;
    const EGLint at[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 5, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    EGLContext c = eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, at);
    return c != EGL_NO_CONTEXT && eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c);
}
static unsigned char *flaeche_px; static int fw, fh;
/* zeichnet ein Bild auf leeren Grund und sagt, ob seine Mitte rot ist. daten = NULL: "liegt schon auf dem Chip" */
static bool rot(const void *k, const unsigned char *daten, int bw, float s)
{
    gz_beginn(); gz_rechteck(0, 0, 1920, 1080, 0x000000, 1.f); gz_bild(k, daten, bw, bw, 300, 300, s, s, 0, 1.f); gz_ende();
    if (!gz_lesen(flaeche_px, &fw, &fh)) return false;
    const unsigned char *p = flaeche_px + ((size_t)((300 + s / 2) * 2) * (size_t)fw + (size_t)((300 + s / 2) * 2)) * 4;
    return p[0] > 200 && p[1] < 40 && p[2] < 40;
}
static bool wie_surf_rund(const void *k, const unsigned char *px, int bw, float s) { return rot(k, gz_bild_passt(k, bw, bw, s, s) ? NULL : px, bw, s); }   /* dieselbe Entscheidung wie surf_rund */
int main(void)
{
    if (!kontext() || !gz_start(1920, 1080, 3840, 2160, keine_schrift)) { printf("FAIL kein GL-Kontext: %s\n", gz_fehler()); return 1; }
    flaeche_px = malloc((size_t)3840 * 2160 * 4);
    static unsigned char px[256 * 256 * 4]; for (int i = 0; i < 256 * 256; i++) { px[i * 4] = 255; px[i * 4 + 3] = 255; }
    int a, b, c, d;   /* nur ihre Adressen: vier verschiedene Bilder */
    pruefe(wie_surf_rund(&a, px, 256, 117), "Backup-Seite zuerst: Bild da (117)");
    pruefe(gz_bild_passt(&a, 256, 256, 117, 117), "117 noch einmal: ohne neues Hochladen");
    pruefe(!gz_bild_passt(&a, 256, 256, 128, 128), "für die Übersicht (128) zu klein - das muss auffallen");
    pruefe(wie_surf_rund(&a, px, 256, 128), "danach die Übersicht: Bild da (128)");
    pruefe(gz_bild_passt(&a, 256, 256, 128, 128) && gz_bild_passt(&a, 256, 256, 117, 117), "jetzt passt es für beide Seiten");
    pruefe(wie_surf_rund(&b, px, 256, 128) && wie_surf_rund(&b, px, 256, 117) && wie_surf_rund(&b, px, 256, 128), "Übersicht, Backup-Seite, Übersicht");
    pruefe(wie_surf_rund(&c, px, 128, 117) && gz_bild_passt(&c, 128, 128, 128, 128) && wie_surf_rund(&c, px, 128, 128), "kleines Original (Uncharted, FIFA 23): nie zu klein");
    pruefe(rot(&d, px, 256, 117) && gz_bild_da(&d) && !rot(&d, NULL, 256, 128), "Gegenprobe: mit der alten Regel bliebe die Kachel leer");
    {   /* Prüfung 790 P3-1: zwei Größen im selben Bild - beide müssen da sein */
        static int e; gz_beginn(); gz_rechteck(0, 0, 1920, 1080, 0x000000, 1.f); gz_bild(&e, px, 256, 256, 100, 100, 60, 60, 0, 1.f);
        gz_bild(&e, gz_bild_passt(&e, 256, 256, 128, 128) ? NULL : px, 256, 256, 600, 100, 128, 128, 0, 1.f); gz_ende(); gz_lesen(flaeche_px, &fw, &fh);
        const unsigned char *p1 = flaeche_px + ((size_t)260 * (size_t)fw + 260) * 4, *p2 = flaeche_px + ((size_t)328 * (size_t)fw + 1328) * 4;
        pruefe(p1[0] > 200 && p1[1] < 40 && p2[0] > 200 && p2[1] < 40, "zwei Größen im selben Bild: beide da");
    }
    gz_bild_vergessen(&a); pruefe(!gz_bild_da(&a) && !gz_bild_passt(&a, 256, 256, 117, 117) && wie_surf_rund(&a, px, 256, 128), "freigegeben und neu geladen");
    free(flaeche_px); printf("%d Fehler\n", fehler); return fehler != 0;
}
