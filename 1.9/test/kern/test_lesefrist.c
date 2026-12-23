/* PS5 Cleanup - Test Lesefrist (NEU 1.9, Rückmeldungen #2031/#2162): ein read() auf dem USB-Laufwerk, das nicht zurückkommt, darf das
 * Nachschauen nicht minutenlang aufhalten. Prüft: Frist greift (451 "antwortet nicht"), Laufwerk danach gesperrt, anderes Laufwerk und
 * interne SSD lesen normal und vollständig, ohne Haken liest der Faden die ganze Datei.
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *   test_lesefrist <wurzel>
 */
#include "../../kern/kern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
typedef struct { long long n; int ende; } zaehl;
static bool zaehle(void *c, const unsigned char *d, size_t n) { zaehl *z = c; if (!d) z->ende++; else z->n += (long long)n; return true; }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    datei_optionen o = { .wurzel = argv[1], .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    zugriff *z = zugriff_datei(&o);
    arena *a = arena_neu();
    const long long GR = 3LL << 20;   /* 3 MB = 3 Stücke zu 1 MB */
    zaehl c = {0}; double t0;

    setenv("LESE_HAENGT_MS", "3000", 1); setenv("LESE_FRIST_MS", "400", 1);
    t0 = ms(); antwort r = z->stuecke(z, a, "/mnt/usb0/haengt.elf", 1 << 20, zaehle, &c);
    double d = ms() - t0;
    printf("     haengt: %d %s nach %.0f ms\n", r.code, r.text, d);
    pruefe(r.code == 451 && strstr(r.text, "antwortet nicht"), "USB-Laufwerk: ein hängendes read() gilt nach der Frist als nicht lesbar");
    pruefe(d < 2500, "die Frist greift, bevor das read() zurückkommt (nicht warten bis zum Ende)");
    pruefe(c.ende == 0, "aus einer nicht ganz gelesenen Datei kommt kein Dateiende");

    unsetenv("LESE_HAENGT_MS");
    c = (zaehl){0}; t0 = ms(); r = z->stuecke(z, a, "/mnt/usb0/gut.elf", 1 << 20, zaehle, &c); d = ms() - t0;
    pruefe(r.code == 451 && d < 100, "dasselbe Laufwerk ist danach gesperrt - die nächste Datei kostet keine Wartezeit");

    c = (zaehl){0}; r = z->stuecke(z, a, "/mnt/usb1/gut.elf", 1 << 20, zaehle, &c);
    pruefe(r.code == 226 && c.n == GR && c.ende == 1, "ein anderes USB-Laufwerk liest ganz (Faden, 3 Stücke)");
    c = (zaehl){0}; r = z->stuecke(z, a, "/mnt/ext1/gut.elf", 1 << 20, zaehle, &c);
    pruefe(r.code == 226 && c.n == GR && c.ende == 1, "erweiterter Speicher liest ganz");
    c = (zaehl){0}; r = z->stuecke(z, a, "/user/data/gut.elf", 1 << 20, zaehle, &c);
    pruefe(r.code == 226 && c.n == GR && c.ende == 1, "interne SSD liest wie bisher (ohne Faden)");
    c = (zaehl){0}; r = z->stuecke(z, a, "/mnt/usb1/fehlt.elf", 1 << 20, zaehle, &c);
    pruefe(r.code == 550, "fehlende Datei auf dem USB-Laufwerk: 550 wie bisher");
    for (int i = 0; i < 200; i++) { c = (zaehl){0}; r = z->stuecke(z, a, "/mnt/usb1/gut.elf", 1 << 20, zaehle, &c); if (r.code != 226 || c.n != GR) { fehler++; break; } }
    pruefe(true, "200 Durchgänge hintereinander (Fäden räumen sich auf)");
    struct timespec w = { 3, 0 }; nanosleep(&w, NULL);   /* der hängende Faden kommt zurück und räumt auf - darf nicht abstürzen */
    pruefe(true, "der verlassene Faden kommt zurück, ohne abzustürzen");
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
