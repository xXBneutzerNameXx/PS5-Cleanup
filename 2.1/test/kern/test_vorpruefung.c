/* PS5 Cleanup - Test der Frühwarnung (NEU 2.1): db_vorpruefung sagt beim Nachschauen, ob Sonys Listen noch so aufgebaut sind, wie Cleanup sie ändert.
 * Aufruf: test_vorpruefung <Ordner mit app.db ...> [<Wurzel mit system_data>] - gibt je Datei eine Zeile "VP <Datei> <Kennzahl> <Abweichungen>" aus. */
#include <stdio.h>
#include <string.h>
#include "../../kern/basis.h"
#include "../../kern/zugriff.h"
#include "../../db/db_pruefen.h"
#include "../../db/db_lesen.h"
static void melde(const char *d, const char *k, const char *ab) { printf("VP %s %s %s\n", d, k, ab[0] ? ab : "-"); }
static void leer(void *c, const char *t, const char *f, const char *w) { (void)c; (void)t; (void)f; (void)w; }
static void spst(void *x, const char *p, int n, const char *g) { (void)x; (void)p; (void)n; if (g[0]) printf("GRUND %s\n", g); }
int main(int an, char **av)
{
    if (an < 2) return 2;
    arena *a = arena_neu(); const char *g = "";
    db_vorpruefung_melden = melde;
    db_appinfo_angaben(a, av[1], leer, NULL, &g); if (g[0]) printf("GRUND %s\n", g); g = "";
    db_appdb_titel(a, av[1], leer, NULL, &g); if (g[0]) printf("GRUND %s\n", g); g = "";
    db_aufnahmen_angaben(a, av[1], leer, NULL, &g); if (g[0]) printf("GRUND %s\n", g); g = "";
    db_addcont_angaben(a, av[1], leer, NULL, &g); if (g[0]) printf("GRUND %s\n", g);
    if (an > 2) db_spielstand_alle(a, av[2], leer, NULL, spst, NULL);
    /* Fristen: nur was mehr als die Hälfte brauchte */
    char z[200]; basis_frist("AppExists", 1000, 5000); basis_frist("AppExists", 3100, 5000); basis_frist("AppExists", 200, 5000); basis_frist("Initialize", 2500, 5000);
    bool eins = basis_frist_zeile(0, z, sizeof z, false) && !strcmp(z, "AppExists: 3.1 s von 5.0 s"), zwei = basis_frist_zeile(1, z, sizeof z, false);
    printf("%s Fristen: nur die knappe wird genannt\n", eins && !zwei ? "OK  " : "FAIL");
    arena_frei(a);
    return 0;
}
