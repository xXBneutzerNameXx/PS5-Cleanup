/* NEU 1.6 (06.12.2026, Fundament): Vergleichsregel von kern_abgleich.c - was nach dem Löschen fehlt, muss zu einem gelöschten Eintrag
 * gehören (Pfad, darunter, leerer Ordner darüber, Kachel-Kennung). Alles andere ist "unerwartet". Läuft in WSL über lauf_abgleich.sh. */
#include "../../kern/kern.h"
#include <stdio.h>
#include <string.h>

static int fehler = 0;
#define PRUEFE(b, text) do { if (b) printf("OK   %s\n", text); else { printf("FAIL %s\n", text); fehler++; } } while (0)

static mtab menge(arena *a, const char *const *e)
{
    mtab m = mt_neu(false);
    for (int i = 0; e[i]; i++) mt_setze(a, &m, e[i], (void *)1);
    return m;
}

int main(void)
{
    arena *a = arena_neu();
    static const char *const VOR[] = { "/user/app/PPSA01234", "/user/patch/PPSA01234", "/user/data/toolx", "/user/data/fremd",
                                       "/user/data/homebrew/HBAP00001", "/system_ex/app/PPSA01234", "/mnt/ext1/user/app/CUSA00001", NULL };
    /* gewählt und gelöscht: Spiel PPSA01234 (Kachel), Ordner /user/data/toolx/cache (darunter -> leerer Ordner toolx darüber ging mit) */
    eintrag spiel = {0}, tool = {0};
    spiel.KachelId = "PPSA01234"; sl_add(a, &spiel.Pfade, "/user/app/PPSA01234");
    sl_add(a, &tool.Pfade, "/user/data/toolx/cache");
    pliste g = {0}; pl_add(a, &g, &spiel); pl_add(a, &g, &tool);

    /* 1. alles wie gewählt */
    static const char *const N1[] = { "/user/data/fremd", "/user/data/homebrew/HBAP00001", "/mnt/ext1/user/app/CUSA00001", NULL };
    static const char *const T1V[] = { "PPSA01234", "CUSA00001", "NPXS40001", NULL }, *const T1N[] = { "CUSA00001", "NPXS40001", NULL };
    mtab ov = menge(a, VOR), on = menge(a, N1), tv = menge(a, T1V), tn = menge(a, T1N);
    kern_abgleich_ergebnis r = kern_abgleich_vergleich(a, &ov, &on, NULL, NULL, &tv, &tn, true, &g);
    PRUEFE(r.unerwartet == 0, "nur Gewähltes weg -> nichts Unerwartetes");
    PRUEFE(r.erwartet == 5, "4 Ordner (app als Pfad, patch und system_ex über die Kachel-Kennung, toolx als Ordner darüber) + 1 Titel erwartet");
    PRUEFE(r.neu == 0, "nichts neu");

    /* 2. ein fremder Ordner und ein fremder Titel sind zusätzlich weg */
    static const char *const N2[] = { "/user/data/homebrew/HBAP00001", "/mnt/ext1/user/app/CUSA00001", NULL };
    static const char *const T2N[] = { "NPXS40001", NULL };
    mtab on2 = menge(a, N2), tn2 = menge(a, T2N);
    r = kern_abgleich_vergleich(a, &ov, &on2, NULL, NULL, &tv, &tn2, true, &g);
    PRUEFE(r.unerwartet == 2, "fremder Ordner + fremder Titel weg -> 2 unerwartet");
    bool z1 = false, z2 = false;
    for (int i = 0; i < r.zeilen.n; i++) { if (strstr(r.zeilen.e[i], "/user/data/fremd")) z1 = true; if (strstr(r.zeilen.e[i], "CUSA00001")) z2 = true; }
    PRUEFE(z1 && z2, "beide stehen in den Zeilen");

    /* 3. Titel-Liste nicht lesbar -> Titel werden nicht verglichen */
    r = kern_abgleich_vergleich(a, &ov, &on, NULL, NULL, &tv, &tn2, false, &g);
    PRUEFE(r.unerwartet == 0, "Titel-Liste nicht lesbar -> nur Ordner verglichen");

    /* 4. neu entstanden */
    static const char *const N4[] = { "/user/data/fremd", "/user/data/homebrew/HBAP00001", "/mnt/ext1/user/app/CUSA00001", "/user/data/neu_angelegt", NULL };
    mtab on4 = menge(a, N4);
    r = kern_abgleich_vergleich(a, &ov, &on4, NULL, NULL, &tv, &tn, true, &g);
    PRUEFE(r.neu == 1 && r.unerwartet == 0, "neu angelegter Ordner wird als neu gemeldet, nicht als Fehler");

    /* 5. Präfix-Falle: /user/data/toolxy ist NICHT unter /user/data/toolx */
    static const char *const V5[] = { "/user/data/toolxy", NULL }, *const N5[] = { NULL };
    mtab ov5 = menge(a, V5), on5 = menge(a, N5);
    r = kern_abgleich_vergleich(a, &ov5, &on5, NULL, NULL, &tv, &tv, true, &g);
    PRUEFE(r.unerwartet == 1, "toolxy ist kein Ordner von toolx -> unerwartet");

    /* 6. nichts gelöscht (z. B. Simulation) -> alles Fehlende ist unerwartet */
    pliste leer = {0};
    r = kern_abgleich_vergleich(a, &ov, &on, NULL, NULL, &tv, &tv, true, &leer);
    PRUEFE(r.unerwartet == 4 && r.erwartet == 0, "ohne gelöschte Einträge ist jedes Fehlen unerwartet");

    /* 7. Bereich nachher nicht lesbar (z. B. Abriss mitten im Lauf) -> nicht als "weg" zählen */
    static const char *const LES[] = { "/user/data", "/mnt/ext1/user/app", NULL };   /* /user/app, /user/patch, homebrew, /system_ex/app nachher nicht lesbar */
    mtab les = menge(a, LES), leer_n = menge(a, N5);
    r = kern_abgleich_vergleich(a, &ov, &leer_n, &les, NULL, &tv, &tv, true, &leer);
    PRUEFE(r.nicht_pruefbar == 4 && r.unerwartet == 3, "nicht lesbare Bereiche zählen als nicht prüfbar, lesbare weiter als weg");

    /* 8. Codex 611 (P2): Ordner darüber verschwunden, darin lag auch Ungewähltes -> unerwartet */
    static const char *const V8[] = { "/user/data/toolx", NULL }, *const K8[] = { "/user/data/toolx/cache", "/user/data/toolx/backups", NULL };
    mtab ov8 = menge(a, V8), k8 = menge(a, K8);
    r = kern_abgleich_vergleich(a, &ov8, &on5, NULL, &k8, &tv, &tv, true, &g);
    bool nennt = r.zeilen.n == 1 && strstr(r.zeilen.e[0], "backups");
    PRUEFE(r.unerwartet == 1 && nennt, "Ordner darüber mit ungewähltem Inhalt weg -> unerwartet, Inhalt genannt");
    /* 9. Ordner darüber verschwunden, darin lag nur Gewähltes -> erwartet */
    static const char *const K9[] = { "/user/data/toolx/cache", NULL };
    mtab k9 = menge(a, K9);
    r = kern_abgleich_vergleich(a, &ov8, &on5, NULL, &k9, &tv, &tv, true, &g);
    PRUEFE(r.unerwartet == 0 && r.erwartet == 1, "Ordner darüber nur mit Gewähltem weg -> erwartet");

    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
