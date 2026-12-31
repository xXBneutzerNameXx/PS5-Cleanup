/* PS5 Cleanup - App mit eigener Kachel
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ps5app/gpu_ps5.c - NEU 2.0 (Grafikchip, nur mit -DGPU): Bildschirm über ps5-opengl (EGL + OpenGL 4.6, BlackBearReloaded, GPL-3.0).
 * Ablauf wie probelauf_gpu/src/platform/ps5/display_egl.cpp (auf der PS5 Pro FW 12.00 am 30.11.2026 erprobt): Bildgröße vor
 * eglInitialize wählen (4K, sonst 1080p), Fenster-Fläche mit Kennung 0, Kontext 4.6 Core, Bildwechsel im Takt (Swap 1).
 * Die PS5 rechnet das Bild selbst auf das um, was der Fernseher annimmt.
 */
#define GL_GLEXT_PROTOTYPES 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/glcorearb.h>
#include <ps5_opengl_display.h>
#include <ps5_opengl_display_modes.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include "../gpu_zeichnen.h"
ssize_t write(int, const void *, size_t);
int close(int);

static EGLDisplay D = EGL_NO_DISPLAY; static EGLSurface S = EGL_NO_SURFACE; static EGLContext C = EGL_NO_CONTEXT;
static EGLint W, H, HZ;
void ps5app_gpu_melden(const char *t);   /* ps5app_sdl.c: Zeile ins Protokoll */
/* Test 2.0: Meldungen und Zeitmessung zusätzlich in den eigenen Speicher der App (per FTP: /mnt/sandbox/PSCL00001_000/download0/) -
 * die Zeilen der App erscheinen nicht im Kernel-Protokoll */
static void datei(const char *t)   /* einmal öffnen und offen lassen: nachdem der Hintergrund die Rechte der App anhebt, gilt /download0 nicht mehr */
{
#ifndef NUR_LESEN
    (void)t; return;   /* nur die Testfassung schreibt die Messung mit */
#else
    static int fd = -2;
    if (fd == -2) fd = open("/download0/ps5cleanup_gpu.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    write(fd, t, strlen(t)); write(fd, "\n", 1);
#endif
}
static double ms_jetzt(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6; }

static bool fehler(const char *was) { char z[160]; snprintf(z, sizeof z, "GPU: %s fehlgeschlagen (EGL 0x%04x)", was, (unsigned)eglGetError()); ps5app_gpu_melden(z); datei(z); return false; }
bool plattform_gpu_start(void)
{
    D = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (D == EGL_NO_DISPLAY) return fehler("eglGetDisplay");
    if (!eglSetDisplayModePS5(D, 3840, 2160) && !eglSetDisplayModePS5(D, 1920, 1080)) fehler("eglSetDisplayModePS5");
    EGLint ma = 0, mi = 0, n = 0; EGLConfig cfg = 0;
    if (!eglInitialize(D, &ma, &mi)) return fehler("eglInitialize");
    if (!eglBindAPI(EGL_OPENGL_API)) return fehler("eglBindAPI");
    const EGLint ca[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
                          EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
    if (!eglChooseConfig(D, ca, &cfg, 1, &n) || n != 1) return fehler("eglChooseConfig");
    S = eglCreateWindowSurface(D, cfg, (EGLNativeWindowType)0, NULL);
    if (S == EGL_NO_SURFACE) return fehler("eglCreateWindowSurface");
    const EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION_KHR, 4, EGL_CONTEXT_MINOR_VERSION_KHR, 6, EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR, EGL_NONE };
    C = eglCreateContext(D, cfg, EGL_NO_CONTEXT, xa);
    if (C == EGL_NO_CONTEXT) return fehler("eglCreateContext");
    if (!eglMakeCurrent(D, S, S, C)) return fehler("eglMakeCurrent");
    if (!eglQuerySurface(D, S, EGL_WIDTH, &W) || !eglQuerySurface(D, S, EGL_HEIGHT, &H) || W <= 0 || H <= 0) return fehler("eglQuerySurface");
    if (!eglSwapInterval(D, 1)) fehler("eglSwapInterval");
    eglGetDisplayModePS5(D, NULL, NULL, &HZ);
    char z[200]; snprintf(z, sizeof z, "GPU: EGL %d.%d, Fläche %dx%d, %d Hz, GL \"%s\"", ma, mi, W, H, HZ, (const char *)glGetString(GL_VERSION));
    ps5app_gpu_melden(z); datei(z);
    return true;
}
float plattform_gpu_skala(void) { return W > 0 ? (float)W / 1920.f : 1.f; }
/* Zeitmessung (Test): Bildaufbau = Zeit der App zwischen zwei Bildern (Prozessor: Daten holen, Befehlsliste füllen),
 * Zeigen = Übergabe an den Grafikchip bis zum Bildwechsel (Warten auf den Fernseher eingeschlossen) */
static double t_ende, s_bau, s_zeig, m_bau, m_zeig, t_fenster, cpu_fenster; static int n_bild, n_gesamt;
static double cpu_ms(void) { struct timespec ts; if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) != 0) return -1; return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6; }
void plattform_gpu_zeigen(void)
{
    double a = ms_jetzt();
    gz_zeigen(W, H);
    if (!eglSwapBuffers(D, S)) fehler("eglSwapBuffers");
    double e = ms_jetzt();
    if (t_ende > 0) { double b = a - t_ende, z = e - a; s_bau += b; s_zeig += z; if (b > m_bau) m_bau = b; if (z > m_zeig) m_zeig = z; n_bild++; }
    t_ende = e; n_gesamt++;
    if (n_bild == 1 && t_fenster == 0) { t_fenster = e; cpu_fenster = cpu_ms(); }
    if (n_bild >= 60) {   /* je 60 gezeigte Bilder eine Zeile (die App zeichnet nur, wenn sich etwas ändert) */
        double c = cpu_ms(), cp = c >= 0 && cpu_fenster >= 0 ? 100.0 * (c - cpu_fenster) / (e - t_fenster) : -1;
        char t[300]; snprintf(t, sizeof t, "GPU: Bild %d: Bildaufbau Mittel %.2f ms (längstens %.2f), Zeigen Mittel %.2f ms (längstens %.2f), Prozessorzeit der App %.0f %% eines Kerns in %.1f s",
                              n_gesamt, s_bau / n_bild, m_bau, s_zeig / n_bild, m_zeig, cp, (e - t_fenster) / 1000.0);
        datei(t); n_bild = 0; s_bau = s_zeig = m_bau = m_zeig = 0; t_fenster = 0;
    }
}
