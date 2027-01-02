/* NEU 1.6 (06.12.2026, Fundament): Vergleichsregel von kern_abgleich.c - was nach dem Löschen fehlt, muss zu einem gelöschten Eintrag
 * gehören (Pfad, darunter, leerer Ordner darüber, Kachel-Kennung). Alles andere ist "unerwartet". Läuft in WSL über lauf_abgleich.sh. */
#include "../../kern/kern.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int fehler = 0;
#define PRUEFE(b, text) do { if (b) printf("OK   %s\n", text); else { printf("FAIL %s\n", text); fehler++; } } while (0)

static mtab menge(arena *a, const char *const *e)
{
    mtab m = mt_neu(false);
    for (int i = 0; e[i]; i++) mt_setze(a, &m, e[i], (void *)1);
    return m;
}

static const char *W; static char LOG[8000];
static void sh(const char *was, const char *p) { char b[900]; snprintf(b, sizeof b, "%s '%s%s'", was, W, p); if (system(b)) { printf("FAIL Testaufbau: %s\n", b); fehler++; } }
static void merke(void *c, const char *z) { (void)c; if (strstr(z, "Abgleich") || !strncmp(z, "   WEG", 6)) { size_t l = strlen(LOG); snprintf(LOG + l, sizeof LOG - l, "%s ", z); } }
static void titelliste(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert)) { zeile(k, "NPXS40001", "APPDB", "u=0;l=2;n=System"); }
int main(int argc, char **argv)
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

    /* 10. NEU 2.1 (D1/D2): der ganze Weg vorher -> löschen -> nachher auf einem echten Ordnerbaum (Argument 1) */
    if (argc > 1) {
        W = argv[1]; datei_optionen o = { .wurzel = W, .sortiert = true, .test_einspielungen = true, .test_hier = "." };
        const char *basis[] = { "/user/data/homebrew/HBAP00001", "/user/data/homebrew/HBAP00002", "/user/data/fremd", "/user/app/PPSA01234", "/user/av_contents/photo/NPXS40087/PPSA01234", "/user/home", NULL };
        for (int i = 0; basis[i]; i++) sh("mkdir -p", basis[i]);
        for (int i = 1; i <= 3; i++) sh("touch", a_fmt(a, "/user/av_contents/photo/NPXS40087/PPSA01234/bild%d.jpg", i));
        sh("touch", "/user/data/fremd/datei.bin"); sh("touch", "/user/data/fremd/bleibt.bin");
        eintrag hb = {0}, bi = {0}, da = {0}; pliste w = {0};
        sl_add(a, &hb.Pfade, "/user/data/homebrew/HBAP00001"); sl_add(a, &hb.Pfade, "/user/data/homebrew/HBAP00002"); hb.PfadeBasis = hb.Pfade;
        sl_add(a, &bi.Pfade, "/user/av_contents/photo/NPXS40087/PPSA01234/bild1.jpg"); sl_add(a, &bi.Pfade, "/user/av_contents/photo/NPXS40087/PPSA01234/bild2.jpg"); bi.PfadeBasis = bi.Pfade;
        sl_add(a, &da.Pfade, "/user/data/fremd/datei.bin"); da.PfadeBasis = da.Pfade;
        pl_add(a, &w, &hb);
        kern *k = kern_neu(zugriff_datei(&o)); k->melde = merke; k->appinfo_lesen = titelliste;
        kern_abgleich_vorher(k, &w); sh("rm -r", "/user/data/homebrew"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "3 wie gewählt entfernt, sonst nichts verändert") && !strstr(LOG, "nur teilweise"), a_fmt(a, "D1: letzter Homebrew weg und mit ihm der leere Ordner homebrew - kein \"nur teilweise möglich\" (%s)", LOG));
        w = (pliste){0}; pl_add(a, &w, &bi); pl_add(a, &w, &da); LOG[0] = 0;
        kern_abgleich_vorher(k, &w); sh("rm", "/user/av_contents/photo/NPXS40087/PPSA01234/bild1.jpg"); sh("rm", "/user/av_contents/photo/NPXS40087/PPSA01234/bild2.jpg"); sh("rm", "/user/data/fremd/datei.bin"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "3 wie gewählt entfernt, sonst nichts verändert"), a_fmt(a, "D2: zwei Bilder und eine einzelne Datei gelöscht - gezählt (%s)", LOG));
        LOG[0] = 0; kern_abgleich_vorher(k, &w); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, " 0 wie gewählt entfernt"), "D2: war das Gewählte schon vorher weg, zählt es nicht");
        w = (pliste){0}; LOG[0] = 0; kern_abgleich_vorher(k, &w); sh("rm -r", "/user/data/fremd"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "NICHT gewählt und trotzdem weg") && strstr(LOG, "/user/data/fremd"), "Gegenprobe: Ungewähltes weg wird weiter gemeldet");
        LOG[0] = 0; sh("mkdir -p", "/mnt/ext1/user/data/homebrew/HBAP00003"); kern_abgleich_vorher(k, &w); sh("rm -r", "/mnt/ext1/user"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "nur teilweise möglich") && !strstr(LOG, "NICHT gewählt"), a_fmt(a, "Gegenprobe: Laufwerk weg (auch der Ordner darüber fehlt) - weiter \"nicht lesbar\", kein falscher Alarm (%s)", LOG));
        /* Prüfung 797 P3-3: Laufwerk während des Laufs abgezogen - der Einhängepunkt bleibt stehen und ist leer: nichts davon zählt als "wie gewählt entfernt" */
        eintrag us = {0}, m2 = {0}; sl_add(a, &us.Pfade, "/mnt/usb0/spiel.pkg"); sl_add(a, &us.Pfade, "/mnt/usb0/ordner/tief.pkg"); us.PfadeBasis = us.Pfade;
        sl_add(a, &m2.Pfade, "/mnt/ext1/user/bild.jpg"); m2.PfadeBasis = m2.Pfade;
        sh("mkdir -p", "/mnt/usb0/ordner"); sh("touch", "/mnt/usb0/spiel.pkg"); sh("touch", "/mnt/usb0/ordner/tief.pkg"); sh("touch", "/mnt/usb0/bleibt.txt"); sh("mkdir -p", "/mnt/ext1/user"); sh("touch", "/mnt/ext1/user/bild.jpg");
        w = (pliste){0}; pl_add(a, &w, &us); pl_add(a, &w, &m2);
        LOG[0] = 0; kern_abgleich_vorher(k, &w); sh("rm", "/mnt/usb0/spiel.pkg"); sh("rm -r", "/mnt/usb0/ordner"); sh("rm", "/mnt/ext1/user/bild.jpg"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "3 wie gewählt entfernt"), a_fmt(a, "P3-3 Gegenprobe: vom Laufwerk wirklich gelöscht - gezählt (%s)", LOG));
        sh("mkdir -p", "/mnt/usb0/ordner"); sh("touch", "/mnt/usb0/spiel.pkg"); sh("touch", "/mnt/usb0/ordner/tief.pkg"); sh("touch", "/mnt/ext1/user/bild.jpg");
        LOG[0] = 0; kern_abgleich_vorher(k, &w); sh("rm -r", "/mnt/usb0"); sh("mkdir", "/mnt/usb0"); sh("rm -r", "/mnt/ext1/user"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, " 0 wie gewählt entfernt"), a_fmt(a, "P3-3: Laufwerke abgezogen - nichts zählt als gelöscht (%s)", LOG));
        /* Prüfung 798 P3-2: das Gewählte ist alles, was auf dem Laufwerk liegt - danach ist es zu Recht leer */
        w = (pliste){0}; pl_add(a, &w, &us); sl_add(a, &us.Pfade, "/mnt/usb0/ordner"); us.PfadeBasis = us.Pfade;
        sh("touch", "/mnt/usb0/spiel.pkg"); sh("mkdir", "/mnt/usb0/ordner"); sh("touch", "/mnt/usb0/ordner/tief.pkg");
        LOG[0] = 0; kern_abgleich_vorher(k, &w); sh("rm", "/mnt/usb0/spiel.pkg"); sh("rm -r", "/mnt/usb0/ordner"); kern_abgleich_nachher(k, &w, false);
        PRUEFE(strstr(LOG, "3 wie gewählt entfernt"), a_fmt(a, "P3-2: alles auf dem Laufwerk gelöscht - gezählt (%s)", LOG));
    }
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
