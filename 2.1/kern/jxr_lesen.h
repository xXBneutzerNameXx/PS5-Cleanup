/* JPEG XR lesen (HDR-Aufnahmen der PS5) - siehe jxr_lesen.c. max_seite: größte erlaubte Breite/Höhe; hole: Speicher für das Ergebnis (RGBA) */
#ifndef JXR_LESEN_H
#define JXR_LESEN_H
#include <stddef.h>
unsigned char *jxr_lesen(const unsigned char *d, size_t n, int max_seite, void *(*hole)(size_t), int *w, int *h);
#endif
