/* PS5 Cleanup - PC-Test für app/rest_ordner.h (NEU 1.8, #1443 God of War Ragnarök PPSA08330):
 *   test_rest_ordner <leerer Arbeitsordner>
 * Legt die Fälle selbst an und prüft: nur Update-Arbeitsdateien = kein Spiel; alles andere (app.pkg, eboot.bin, Unterordner,
 * Verknüpfung mit Update-Namen, unbekannte Datei) = es liegt etwas darin. Ausgabe OK/FAIL je Fall, Rückgabe 1 bei einem FAIL. */
#include "../../app/rest_ordner.h"
#include <stdlib.h>
#include <unistd.h>

static int RC = 0;
static void datei(const char *o, const char *n, const char *inhalt)
{
    char p[1024]; snprintf(p, sizeof p, "%s/%s", o, n);
    FILE *f = fopen(p, "w"); if (!f) { printf("FAIL anlegen %s\n", p); RC = 1; return; }
    fputs(inhalt, f); fclose(f);
}
static void fall(const char *name, const char *o, int soll_r, int soll_upd)
{
    int upd = -9, r = rest_ordner_ohne_spiel(o, &upd);
    if (r == soll_r && (soll_r != 1 || upd == soll_upd)) printf("OK   %s: r=%d nur_update=%d\n", name, r, upd);
    else { printf("FAIL %s: r=%d nur_update=%d (erwartet r=%d nur_update=%d)\n", name, r, upd, soll_r, soll_upd); RC = 1; }
}
static const char *ordner(const char *basis, const char *n)
{
    static char p[8][1024]; static int i = 0; char *z = p[i++ % 8];
    snprintf(z, 1024, "%s/%s", basis, n); mkdir(z, 0755); return z;
}
static void update_dateien(const char *o)
{
    datei(o, "delta.pkg", "x"); datei(o, "latest.pbm", "x"); datei(o, "latest.pbm.backup", "x");
    datei(o, "patch_disc.relocinfo", "x"); datei(o, "latest_deltasource.map", "x");
}
int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "Aufruf: test_rest_ordner <ordner>\n"); return 2; }
    const char *b = argv[1];
    char fehlt[1024]; snprintf(fehlt, sizeof fehlt, "%s/gibtsnicht", b);
    fall("Ordner fehlt", fehlt, 1, 0);
    fall("Ordner leer", ordner(b, "leer"), 1, 0);
    const char *o = ordner(b, "ragnarok"); update_dateien(o);
    fall("nur Update-Arbeitsdateien wie PPSA08330 (#1443): kein Spiel", o, 1, 1);
    o = ordner(b, "mit_app"); update_dateien(o); datei(o, "app.pkg", "x");
    fall("Update-Dateien + app.pkg: Spiel da", o, 0, 0);
    o = ordner(b, "mit_eboot"); update_dateien(o); datei(o, "eboot.bin", "x");
    fall("Update-Dateien + eboot.bin: Spiel da", o, 0, 0);
    o = ordner(b, "mit_unterordner"); update_dateien(o); { char u[1024]; snprintf(u, sizeof u, "%s/sce_sys", o); mkdir(u, 0755); }
    fall("Update-Dateien + Unterordner sce_sys: Spiel da", o, 0, 0);
    o = ordner(b, "unbekannt"); datei(o, "irgendwas.dat", "x");
    fall("unbekannte Datei: es liegt etwas darin", o, 0, 0);
    o = ordner(b, "verknuepfung"); { char z[1024]; snprintf(z, sizeof z, "%s/delta.pkg", o); if (symlink("/etc/hostname", z) != 0) { printf("FAIL Verknüpfung anlegen\n"); RC = 1; } }
    fall("Verknüpfung mit Update-Namen: zählt nicht als Update-Datei", o, 0, 0);
    o = ordner(b, "ordner_name"); { char u[1024]; snprintf(u, sizeof u, "%s/delta.pkg", o); mkdir(u, 0755); }
    fall("Unterordner namens delta.pkg: zählt nicht als Update-Datei", o, 0, 0);
    return RC;
}
