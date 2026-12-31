/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * gpu_zeichnen.h - NEU 2.0 (da_Chris86 23.12.2026: App über den Grafikchip, "nur der Unterbau wechselt"):
 * Die Seiten zeichnen weiter mit denselben Grundbausteinen (text, rund, flaeche_zeichnen, leuchten, kreis, ring, strich, Bilder ...).
 * Mit -DGPU schreiben diese Bausteine nicht mehr in Bildpunkte, sondern in eine Befehlsliste. gz_ende() zeichnet die Liste mit dem
 * Grafikchip (OpenGL 4.5, auf der PS5 über ps5-opengl, am PC über Mesa) in eine Fläche der Zielgröße (z. B. 3840 x 2160).
 * Alle Angaben sind in der logischen Größe der Seiten (1920 x 1080) - die Seiten wissen nichts von 4K.
 * Formen werden als Abstandsfeld gerechnet - dieselben Formeln wie die Prozessor-Fassung (stil_11.h), nur je Bildpunkt auf dem Chip.
 */
#ifndef GPU_ZEICHNEN_H
#define GPU_ZEICHNEN_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Farbverlauf und Fläche - gleiche Bedeutung wie verlauf/flaeche in stil_11.h */
typedef struct { int n; uint32_t f[3]; float a[3], pos[3]; float grad; } gz_verlauf;
typedef struct { bool glas; gz_verlauf fuell; uint32_t rand; float rand_oben, rand_unten; int d; float glanz; uint32_t glanz_f; } gz_flaeche;

/* Schrift: die App liefert Glyphen in beliebiger Pixelgröße (Graustufen, 1 Byte je Punkt, Speicher gehört danach gz) */
typedef unsigned char *(*gz_glyph_fn)(int f, int px, int cp, int *w, int *h, int *xoff, int *yoff);

/* einmal, mit aktivem GL-Kontext: logische Größe (1920x1080) und Zielgröße (3840x2160 für 4K) */
bool gz_start(int logisch_w, int logisch_h, int ziel_w, int ziel_h, gz_glyph_fn glyph);
float gz_skala(void);
/* Hintergrundbild (RGBA, logische Größe) und das verschwommene Bild für Milchglas (RGB, beliebige Größe, wird gestreckt) */
void gz_hintergrund_setzen(const unsigned char *rgba, int w, int h, const unsigned char *unscharf_rgb, int uw, int uh);

void gz_beginn(void);                                    /* neues Bild: Befehlsliste leeren */
void gz_clip(int x0, int y0, int x1, int y1);           /* Ausschnitt (logisch); x1/y1 groß = ohne */
void gz_rechteck(float x, float y, float w, float h, uint32_t rgb, float a);
void gz_flaeche_zeichnen(float x, float y, float w, float h, float r, const gz_flaeche *f);
void gz_leuchten(float x, float y, float w, float h, float r, float R, uint32_t rgb, float a);
void gz_kreis(float cx, float cy, float r, uint32_t rgb, float a);
void gz_ring(float cx, float cy, float r, float d, uint32_t rgb, float a);
void gz_bogen(float cx, float cy, float r, float d, float start, float laenge, uint32_t rgb, float a);   /* Bogenmaß, 0 = oben, Uhrzeigersinn */
void gz_strich(float ax, float ay, float bx, float by, float d, uint32_t rgb, float a);
void gz_hg(void);                                        /* ganzer Hintergrund */
void gz_hg_misch(float x, float y, float w, float h, float a);   /* Hintergrundbild mit Deckkraft a über einen Streifen */
void gz_abdunkeln(float faktor);                         /* alles mit faktor (z. B. 1/3) multiplizieren */
/* Bild (RGBA, Zeile für Zeile). schluessel: gleicher Schlüssel = gleiche Textur (einmal hochgeladen). r = runde Ecken. */
void gz_bild(const void *schluessel, const unsigned char *rgba, int bw, int bh, float x, float y, float w, float h, float r, float a);
void gz_bild_vergessen(const void *schluessel);          /* Bild wird freigegeben - Textur weg */
void gz_bild_vorab(const void *schluessel, const unsigned char *rgba, int bw, int bh, float w, float h);   /* nur auf den Chip laden, nicht zeichnen */
bool gz_bild_passt(const void *schluessel, int bw, int bh, float w, float h);   /* F-073: Textur da, von genau diesem Bild und groß genug für w x h - sonst braucht gz_bild die Bildpunkte */
bool gz_bild_aufgeben(void);                            /* 30-mal nacheinander nicht angenommen - nicht weiter in jedem Bild versuchen */
#ifdef TV_TEST
bool gz_test_inhalt(const void *k, unsigned char *puffer, size_t n, unsigned m[4]);   /* Mittelwert der Textur, wie sie auf dem Chip liegt */
bool gz_test_lesen(unsigned char *rgba, int *w, int *h);
extern unsigned gz_test_leer, gz_test_fehler; int gz_test_zahl(void); bool gz_test_tex(const void *k, int *w, int *h, int *tw, int *th, unsigned *nr);
#endif
bool gz_bild_da(const void *schluessel);                 /* Textur schon da? (dann darf rgba bei gz_bild NULL sein) */
void gz_text_glyph(int f, int gr, int cp, float x, float y, uint32_t rgb, float a);   /* ein Zeichen, y = Grundlinie */

void gz_ende(void);                                      /* Liste in die eigene Fläche zeichnen */
void gz_zeigen(int w, int h);                            /* eigene Fläche auf den Bildschirm (Standard-Framebuffer w x h) */
bool gz_lesen(unsigned char *rgba, int *w, int *h);      /* eigene Fläche lesen (oben links zuerst), Puffer ziel_w*ziel_h*4 */
void gz_alt_merken(void);                                /* aktuelles Bild für eine Überblendung merken */
void gz_ueberblenden(float anteil_alt);                  /* gemerktes Bild mit Deckkraft über das neue legen (nach gz_ende) */
const char *gz_fehler(void);
/* 2.0 Spielbild im Hintergrund (wie der PS5-Startbildschirm): DDS (BC7) aus /user/appmeta/<Kennung>/pic0.dds oder RGBA */
bool gz_kunst_neu(const char *id, const unsigned char *d, size_t n, int rgba_w, int rgba_h);
/* NEU 2.0 (27.12.2026): dasselbe für RGBA-Bilder in Streifen, verteilt auf mehrere Bilder - anfangen, dann je Bild gz_kunst_weiter
 * (höchstens rund ms Millisekunden; rgba bleibt bis zum Ende gültig): 0 = weiter nötig, 1 = fertig, -1 = Fehler bzw. nichts angefangen */
bool gz_kunst_anfangen(const char *id, int w, int h);
int gz_kunst_weiter(const unsigned char *rgba, float ms);
void gz_kunst_abbrechen(void);
bool gz_kunst_da(const char *id);
void gz_kunst_zeigen(const char *id);      /* NULL = eigenes Hintergrundbild */
bool gz_kunst_schritt(void);               /* je Bild einmal; true = Überblenden läuft noch */
bool gz_kunst_bewegt(void);
void gz_direkt(bool an);                   /* true: direkt auf den Bildschirm zeichnen (Konsole) */
#endif
