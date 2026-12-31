/* PS5 Cleanup 2.0 - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * gepackt.h - NEU 2.0 (29.12.2026, da_Chris86: "Ja"): die eingebettete App und der Hintergrundteil liegen gepackt in der Startdatei. Mit der
 * Grafikchip-App war sie auf 48 MB gewachsen (1.9: 25 MB); so groß wird sie vom ELF-Loader am Stück geladen, genau dort endeten alle drei
 * Mitschriften der harten Abstürze beim Laden (FEHLERHISTORIE F-018). Gepackt wird beim Bau (start/packen.py), ausgepackt erst, wenn der Teil
 * gebraucht wird.
 *
 * Aufbau: "PS5CGP1\n" | SHA-256 über alles Folgende (32 Byte) | Länge alles Folgenden (8 Byte, niedrigstes zuerst) |
 * Größe ausgepackt (8 Byte) | Eigenschaften (1 Byte wie bei LZMA: lc + 9 * (lp + 5 * pb)) | 7 x 0 | SHA-256 des ausgepackten Inhalts (32 Byte) | LZMA-Strom ohne eigenen Kopf.
 * Von außen (die ELF als Datei) prüft app/elf_teile.h dieselbe Prüfsumme.
 */
#ifndef GEPACKT_H
#define GEPACKT_H
#include <stddef.h>
#include <stdint.h>
#define GP_KOPF 96
/* 1 = vollständig und unverändert (Prüfsumme über den gepackten Teil) - schnell und ohne Auspacken, vor dem ersten verändernden Schritt */
int gp_heil(const unsigned char *d, size_t n);
/* Größe nach dem Auspacken, 0 = kein gültiger Kopf */
size_t gp_groesse(const unsigned char *d, size_t n);
/* auspacken und mit der Prüfsumme vergleichen. Speicher mit malloc (Aufrufer gibt ihn frei), NULL = Fehler: *grund 1 zu wenig Speicher, 2 beschädigt */
unsigned char *gp_auspacken(const unsigned char *d, size_t n, size_t *groesse, int *grund);
/* Prüfsumme des ausgepackten Inhalts (32 Byte), NULL = kein gültiger Kopf: eine Datei auf der Konsole vergleichen, ohne auszupacken */
const unsigned char *gp_summe(const unsigned char *d, size_t n);
/* SHA-256 stückweise */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t b[64]; } gp_sha;
void gp_sha_anfang(gp_sha *s);
void gp_sha_dazu(gp_sha *s, const unsigned char *d, size_t n);
void gp_sha_ende(gp_sha *s, unsigned char aus[32]);
#endif
