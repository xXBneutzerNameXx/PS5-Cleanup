/* PS5 Cleanup 2.0 - Abgleich 1.9 <-> 2.0 auf denselben Konsolendaten (NEU 26.12.2026, da_Chris86 22:03: "was in 1.9 funktioniert hat")
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later. Nur nachgebildete Dateisysteme - nie eine PS5.
 *   test_abgleich19 <wurzel> <db-zeilen> > ausgabe
 * Wird ZWEIMAL gebaut (lauf_abgleich19.sh): einmal mit dem Kern aus git-Tag v1.9, einmal mit dem Kern von 2.0 (-DV20) - gleiche Quelle,
 * nur Schnittstellen, die es in beiden gibt. Schreibt je Eintrag eine normierte Zeile; abgleich19_vergleich.py legt beide nebeneinander.
 *   E  Eintrag: Pfade (Schluessel), Bereich, Titel-Kennung, Block, Zeile, Ampel, Folge, Sperre, Kachelbild, Vorschaubild (nur 2.0)
 *   H  Haken auf dem Eintrag: was mitgewaehlt wird und was der Loeschlauf auf dem Papier (zugriff_sim) loescht
 *   B  Haken auf dem Kopf eines Blocks (ablauf_block_setzen, dieselbe Regel wie Fernseher und Browser): was geloescht wird
 * Titel-Kennung und Kachelbild nach EINER Testregel fuer beide Fassungen (Kachel-Kennung, sonst die der Kachel/des Kopfs, sonst die erste
 * Kennung im Text; Bild: dieselben sechs Wege wie die Oberflaeche 1.9 app.c / 2.0 zeichnen.c, sonst BILD_ORT). Die Oberflaeche selbst
 * (welches Bild sie wann laedt) prueft dieser Test NICHT. */
#include "kern.h"
#include "ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static const char *W; static arena *A0; static zugriff *Z;
static sliste DBT, DBF, DBW;
static void melde_log(void *c, const char *t) { (void)c; (void)t; }
static bool nein(void *c) { (void)c; return false; }
static void db_zeilen(struct kern *k, void (*zeile)(struct kern *, const char *, const char *, const char *))
{ for (int i = 0; i < DBT.n; i++) zeile(k, DBT.e[i], DBF.e[i], DBW.e[i]); }
static int vgl(const void *x, const void *y) { return strcmp(*(const char *const *)x, *(const char *const *)y); }
static const char *sauber(const char *s)   /* Trenner und Zeilenumbrueche aus Texten */
{
    char *r = (char *)a_kopie(A0, s ? s : "-");
    for (char *p = r; *p; p++) if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
    return r[0] ? r : "-";
}
static const char *sortiert(sliste *l, const char *tr)
{
    if (l->n == 0) return "-";
    qsort(l->e, (size_t)l->n, sizeof *l->e, vgl);
    return sl_join(A0, l, tr);
}
static const char *schluessel(const eintrag *f)   /* Pfade des Eintrags, sortiert - derselbe Eintrag in 1.9 und 2.0 */
{
    sliste l = {0};
    for (int j = 0; j < f->PfadeBasis.n; j++) sl_add(A0, &l, f->PfadeBasis.e[j]);
    return sortiert(&l, " + ");
}
static bool kennung_ok(const char *s) { if (!s || strlen(s) < 9) return false; for (int i = 0; i < 4; i++) if (s[i] < 'A' || s[i] > 'Z') return false; for (int i = 4; i < 9; i++) if (s[i] < '0' || s[i] > '9') return false; return true; }
static const char *kennung_im_text(const char *t)
{
    for (const char *p = t ? t : ""; *p; p++) if (kennung_ok(p) && (p == t || !(p[-1] >= 'A' && p[-1] <= 'Z')) && !(p[9] >= '0' && p[9] <= '9')) return a_fmt(A0, "%.9s", p);
    return NULL;
}
static const char *kid(const eintrag *f) { return f && f->KachelId && f->KachelId[0] ? f->KachelId : NULL; }
static const char *kennung(kern *k, const eintrag *f)
{
    const char *r;
    if ((r = kid(f))) return r;
    if (f->SmKachel && (r = kid(f->SmKachel))) return r;
    if (f->ToolKachel && (r = kid(f->ToolKachel))) return r;
    if (f->Begleit && (r = kid(f->Begleit))) return r;
    if (f->PlSpst && f->PlSpst[0]) return f->PlSpst;
    eintrag *kopf = kern_kopf_von(k, f, f->Kat);
    if (kopf && kopf != f && (r = kid(kopf))) return r;
    if ((r = kennung_im_text(f->TextBasis ? f->TextBasis : f->Text))) return r;
    for (int j = 0; j < f->PfadeBasis.n; j++) if ((r = kennung_im_text(f->PfadeBasis.e[j]))) return r;
    return "-";
}
static const char *kachelbild(kern *k, const char *id)   /* wie die Oberflaeche: sechs feste Wege, sonst BILD_ORT (Spieldatei/PKG) */
{
    if (!id || !strcmp(id, "-")) return "-";
    static const char *const wege[6] = { "/user/appmeta/%s/icon0.png", "/system_data/priv/appmeta/%s/icon0.png", "/user/app/%s/sce_sys/icon0.png",
                                         "/system_ex/app/%s/sce_sys/icon0.png", "/mnt/ext1/user/app/%s/sce_sys/icon0.png", "/mnt/ext0/user/app/%s/sce_sys/icon0.png" };
    for (int i = 0; i < 6; i++) {
        const char *p = a_fmt(A0, wege[i], id); struct stat st;
        if (stat(VERB(A0, W, p), &st) == 0 && S_ISREG(st.st_mode)) return p;
    }
    const char *bo = mt_hole(&k->BILD_ORT, id);
    if (bo && bo[0]) { const char *n = strchr(bo, '\n'); return a_fmt(A0, "BILD_ORT:%.*s", n ? (int)(n - bo) : (int)strlen(bo), bo); }
    return "-";
}
static kern *neu(void)   /* frischer Kern auf der Simulation (geloescht wird nur auf dem Papier), Konsole wie die .43 */
{
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    Z = zugriff_sim(zugriff_datei(&o));
    kern *k = kern_neu(Z); k->melde = melde_log; k->simulation = true; k->appinfo_lesen = db_zeilen;
    k->MODELL_TYP = kern_modell_typ(k->a, "CFI-7121 B01Y"); k->MODELL_DIGITAL = kern_modell_digital(k->a, "CFI-7121 B01Y");
    k->DDD_BEKANNT = true; k->DDD_STATUS = 4;
    k->MEDIEN = true; k->SPIELSTAENDE = true;   /* wie auf der PS5: Aufnahmen über Sonys Löschdienst, Spielstände samt Eintrag (Simulation: MEDIEN=1 SPIELSTAND=1) */
    volatile int fe = 0;
    VERSUCHE { kern_selbstschutz_eigener_pfad(k, "/user/data/homebrew/PSCL00001"); kern_selbstschutz_ermitteln(k); kern_suche_funde(k); }
    FANGE { printf("FAIL Suche abgebrochen: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    if (fe) return NULL;
    for (int i = 0; i < k->Funde.n; i++) ((eintrag *)k->Funde.e[i])->Wahl = false;
    return k;
}
static const char *buch(kern *k)   /* nach der Wahl: mitnehmen, auf dem Papier loeschen; "mit=..." und "weg=..." */
{
    kern_abhaengige_mitnehmen(k);
    sliste mit = {0}, weg = {0};
    for (int i = 0; i < k->Funde.n; i++) { eintrag *f = k->Funde.e[i]; if (f->Wahl) sl_add(A0, &mit, schluessel(f)); }
    volatile int fe = 0;
    VERSUCHE { kern_fuehre_loeschung(k, nein, NULL); } FANGE { fe = 1; } ENDE_VERSUCHE;
    if (fe) return a_fmt(A0, "mit=%s\tweg=ABBRUCH %s", sortiert(&mit, " ; "), sauber(ausn_text));
    const sliste *b = zugriff_sim_buch(Z);
    for (int i = 0; i < b->n; i++) {
        const char *z = b->e[i];
        if (!strncmp(z, "DELE ", 5) || !strncmp(z, "RMDA ", 5)) sl_add(A0, &weg, z + 5);
        else if (!strncmp(z, "RMD ", 4)) sl_add(A0, &weg, VERB(A0, z + 4, " (leer)"));
        else if (!strncmp(z, "SITE CHMOD ", 11)) continue;   /* Rechte vor dem Löschen - kein Löschen */
        else if (!strncmp(z, BEF_MEDIUM " ", sizeof BEF_MEDIUM)) sl_add(A0, &weg, VERB(A0, "SONY-MEDIUM:", z + sizeof BEF_MEDIUM));
        else if (!strncmp(z, BEF_SPIELSTAND " ", sizeof BEF_SPIELSTAND)) sl_add(A0, &weg, VERB(A0, "SONY-SPIELSTAND:", z + sizeof BEF_SPIELSTAND));
        else sl_add(A0, &weg, VERB(A0, "BUCH:", sauber(z)));   /* andere Buchungen wörtlich */
    }
    return a_fmt(A0, "mit=%s\tweg=%s", sortiert(&mit, " ; "), sortiert(&weg, " ; "));
}
static ablauf_ui UI; static ablauf AB;
static void eintrag_zeile(kern *k, const eintrag *f)
{
    const char *g = NULL; bool gs = ablauf_eintrag_gesperrt(&AB, f, &g);
    eintrag *kopf = kern_kopf_von(k, f, f->Kat);
    const char *id = kennung(k, f), *vs = "-";
#ifdef V20
    if (f->AufnVorschau && f->AufnVorschau[0]) vs = f->AufnVorschau;
#endif
    printf("E\t%s\tkat=%d\tkennung=%s\tblock=%s\tzeile=%s\tampel=%d\tfolge=%s\tgesperrt=%d\tsperre=%s\tbild=%s\tvorschau=%s\n",
           schluessel(f), f->Kat, id, kopf ? sauber(kern_name(A0, kopf)) : "-", sauber(kern_zeile(A0, f)), kern_ampel(f), sauber(kern_folge_kurz(f)),
           gs ? 1 : 0, gs ? sauber(g) : "-", kachelbild(k, id), sauber(vs));
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "Aufruf: test_abgleich19 <wurzel> <db-zeilen>\n"); return 2; }
    A0 = arena_neu(); W = argv[1];
    FILE *d = fopen(argv[2], "r"); char z[2048];
    if (!d) { printf("FAIL %s nicht lesbar\n", argv[2]); return 1; }
    while (fgets(z, sizeof z, d)) {
        z[strcspn(z, "\r\n")] = 0; if (!z[0] || z[0] == '#') continue;
        char *t1 = strchr(z, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL; if (!t2) continue;
        *t1 = *t2 = 0; sl_add(A0, &DBT, a_kopie(A0, z)); sl_add(A0, &DBF, a_kopie(A0, t1 + 1)); sl_add(A0, &DBW, a_kopie(A0, t2 + 1));
    }
    fclose(d);
    kern *k = neu(); if (!k) return 1;
    ablauf_init(&AB, k, &UI);
    int n = k->Funde.n, fehler = 0;
    printf("N\t%d\n", n);
    for (int i = 0; i < n; i++) eintrag_zeile(k, k->Funde.e[i]);
    /* Haken auf jedem Eintrag einzeln - je ein frischer Kern */
    for (int i = 0; i < n; i++) {
        const char *key = schluessel(k->Funde.e[i]);
        kern *x = neu(); if (!x || x->Funde.n != n) { printf("FAIL Haken %s: Suche nicht gleich\n", key); fehler++; if (x) kern_frei(x); continue; }
        static ablauf AX; ablauf_init(&AX, x, &UI);
        eintrag *f = x->Funde.e[i]; const char *g = NULL;
        if (strcmp(schluessel(f), key)) { printf("FAIL Haken %s: andere Reihenfolge\n", key); fehler++; kern_frei(x); continue; }
        if (ablauf_eintrag_gesperrt(&AX, f, &g)) printf("H\t%s\tgesperrt\n", key);
        else { ablauf_eintrag_setzen(&AX, f, true); printf("H\t%s\t%s\n", key, buch(x)); }
        kern_frei(x);
    }
    /* Haken auf dem Kopf jedes Blocks mit mehr als einer Zeile */
    for (int kat = 1; kat <= 7; kat++) {
        kblock *bl = NULL; int nb = kern_bloecke(k, A0, kat, SORT_AZ, &bl);
        for (int b = 0; b < nb; b++) {
            if (bl[b].teile.n < 2) continue;
            kern *x = neu(); kblock *bx = NULL; int nbx = x ? kern_bloecke(x, A0, kat, SORT_AZ, &bx) : -1;
            if (nbx != nb) { printf("FAIL Block %d/%d: Bloecke nicht gleich\n", kat, b); fehler++; if (x) kern_frei(x); continue; }
            static ablauf AX; ablauf_init(&AX, x, &UI);
            bool ok = ablauf_block_setzen(&AX, &bx[b].teile);
            const char *kopf = schluessel(bx[b].kopf), *name = sauber(bx[b].name);
            printf("B\t%d\t%s\tkopf=%s\tteile=%d\tgesetzt=%d\t%s\n", kat, name, kopf, bx[b].teile.n, ok ? 1 : 0, buch(x));
            kern_frei(x);
        }
    }
    printf("ENDE\t%d\n", fehler);
    return fehler ? 1 : 0;
}
