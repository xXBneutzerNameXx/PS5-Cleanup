/* PS5 Cleanup - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * elf_teile.h - NEU 2.0 (29.12.2026, Prüfung 774): in der Startdatei liegen App, libc und Hintergrund gepackt (start/gepackt.h). Eine beschädigte Kopie
 * trägt trotzdem noch alle Marken - bevor sie in die App gelegt wird, werden hier ihre Prüfsummen nachgerechnet. Nur Speicher, kein Dateizugriff.
 */
#ifndef ELF_TEILE_H
#define ELF_TEILE_H
#include <stdint.h>
#include <string.h>
#define ELF_TEILE 3
void kern_sha256(const void *d, size_t n, unsigned char out[32]);
/* Anzahl der vollständigen, unveränderten gepackten Teile in einer Programmdatei */
static inline int elf_teile_heil(const char *b, size_t n)
{
    int gut = 0; unsigned char h[32];
    for (size_t i = 0; i + 96 < n; i++) {
        if (b[i] != 'P' || memcmp(b + i, "PS5CGP1\n", 8)) continue;
        uint64_t l = 0; for (int k = 7; k >= 0; k--) l = l << 8 | (unsigned char)b[i + 40 + (size_t)k];
        if (l <= 56 || l > n - i - 40) continue;
        kern_sha256(b + i + 40, (size_t)l, h);
        if (!memcmp(h, b + i + 8, 32)) { gut++; i += 39 + (size_t)l; }
    }
    return gut;
}
#endif
