/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * plattform_pc_gpu.c - NEU 2.0: Grafikchip in der PC-Vorschau (nur mit -DGPU). Kein Fenster: Mesa zeichnet ohne Bildschirm
 * (surfaceless EGL, wie probelauf_gpu/host/snapshot_main.cpp). Die Seiten landen in der Fläche von gpu_zeichnen.c; BILD liest sie.
 * VORSCHAU_GPU_SKALA: 1 = 1920x1080 (Vergleich mit der Prozessor-Fassung), 2 = 3840x2160 (4K, Standard).
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
bool plattform_gpu_start(void)
{
    PFNEGLGETPLATFORMDISPLAYEXTPROC gpd = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = gpd ? gpd(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL) : eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint ma = 0, mi = 0;
    if (d == EGL_NO_DISPLAY || !eglInitialize(d, &ma, &mi) || !eglBindAPI(EGL_OPENGL_API)) { printf("PC-Vorschau: EGL nicht bereit\n"); return false; }
    const EGLint at[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 5, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    EGLContext c = eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, at);
    if (c == EGL_NO_CONTEXT || !eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) { printf("PC-Vorschau: kein GL-4.5-Kontext\n"); return false; }
    return true;
}
float plattform_gpu_skala(void) { const char *s = getenv("VORSCHAU_GPU_SKALA"); float v = s ? (float)atof(s) : 2.f; return v > 0.f ? v : 2.f; }
void plattform_gpu_zeigen(void) { }   /* am PC gibt es keinen Bildschirm - BILD liest die Fläche */
