/* PS5 Cleanup - Test am Nachbau einer echten Konsole (da_Chris86 31.12.2026): zufällig auswählen und wirklich löschen (in einer Kopie im Linux-Teil des PCs),
 * oder sichern, löschen und zurückholen. Dieselben Abläufe wie in der App; Sonys Spielstand-Listen werden mit der echten Bearbeitung geändert
 * (app/spielstand_db.c). Sonys Dienste sind nachgeahmt (UNINSTALL=ok, MEDIEN=ok). Geprüft wird das Ergebnis von außen: test/nachbau/nachbau_pruefen.py
 *   test_nachbau loeschen <baum> <startwert>     test_nachbau rund <baum> <startwert>
 * Ausgabe: W <pfad> = gewählt, K <kennung> = gewählte Kachel, E <text> = gewählter Eintrag, L <zeile> = Protokoll */
#include "../../kern/ablauf.h"
#include "../../db/db_lesen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int spielstand_db_austragen(const char *db, const char *titel, int *zeilen, char *grund, size_t gl);
int sicherung_db_zeilen(const char *db, const char *art, const char *schluessel, char **sql, int *zeilen, char *grund, size_t gl);
int sicherung_db_eintragen(const char *db, const char *art, const char *schluessel, const char *sql, int *zeilen, char *grund, size_t gl);
static const char *W; static unsigned long long Z;
static unsigned zuf(unsigned n) { Z ^= Z << 13; Z ^= Z >> 7; Z ^= Z << 17; return n ? (unsigned)(Z % n) : 0; }
static void zeilen(const char *art, const char *t) { for (const char *s = t ? t : ""; *s; ) { const char *e = strchr(s, '\n'); int l = e ? (int)(e - s) : (int)strlen(s); printf("%s %.*s\n", art, l, s); s += l + (e ? 1 : 0); } }
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g)
{
    (void)c; (void)s; printf("FRAGE %s | %s\n", ti ? ti : "", g ? g : ""); zeilen("  |", t);
    return !(g && (strstr(g, "neu starten") || strstr(g, "ntfernen") || strstr(g, "einstall") || strstr(g, "eenden")));   /* PS5 Cleanup bleibt */
}
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)ti; zeilen("  |", t); return "LÖSCHEN"; }
static void u_log(void *c, const char *z) { (void)c; zeilen("L", z); }
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)s; printf("FERTIG %d %s\n", ok, k); zeilen("  |", t); }
static void u_fehler(void *c, const char *t) { (void)c; zeilen("FEHLER", t); }
static bool u_rueck(void *c, void *z, int n) { (void)c; (void)z; (void)n; return true; }
static void k_melde(void *c, const char *z) { (void)c; zeilen("L", z); }
typedef struct { kern *k; void (*zeile)(struct kern *, const char *, const char *, const char *); } ctx;
static void cb(void *c, const char *t, const char *f, const char *w) { ctx *x = c; x->zeile(x->k, t, f, w); }
static void db_melde(void *x, const char *p, int s, const char *g) { (void)x; (void)p; if (s < 0) printf("FEHLER Spielstand-Liste: %s\n", g); }
static void listen(struct kern *k, void (*zeile)(struct kern *, const char *, const char *, const char *))   /* wie plattform_appinfo_lesen */
{
    ctx c = { k, zeile }; const char *g = "", *q = VERB(k->a, W, "/system_data/priv/mms");
    if (db_appinfo_angaben(k->a, q, cb, &c, &g) < 0) printf("FEHLER appinfo.db %s\n", g);
    if (db_appdb_titel(k->a, q, cb, &c, &g) < 0) printf("FEHLER app.db %s\n", g);
    db_spielstand_alle(k->a, W, cb, &c, db_melde, NULL);
    if (db_aufnahmen_angaben(k->a, q, cb, &c, &g) < 0) printf("FEHLER av_content.db %s\n", g);   /* ohne sie ist das Konto einer Aufnahme unbekannt */
}
static antwort ant(arena *a, int code, const char *t) { antwort r = { 0 }; r.code = code; r.text = a_kopie(a, t); return r; }
static antwort spst(arena *a, const char *ordner, bool nur_pruefen)   /* wie plattform_ps5.c spielstand_austragen */
{
    if (!ordner) return ant(a, 200, "200 OK");
    char b[9], ti[65]; bool pro = false; const char *o = !strncmp(ordner, W, strlen(W)) ? ordner + strlen(W) : ordner;
    if (!zugriff_spielstand_pfad(o, b, &pro, ti)) return ant(a, 550, "550 kein Spielstand-Ordner");
    if (nur_pruefen) return ant(a, 200, "200 OK");
    char g[300] = ""; int z = 0; const char *db = a_fmt(a, "%s/system_data/%s/%s/db/user/savedata.db", W, pro ? "savedata_prospero" : "savedata", b);
    if (spielstand_db_austragen(db, ti, &z, g, sizeof g)) return ant(a, 550, a_fmt(a, "550 %s", g));
    printf("DB %s %s %d\n", b, ti, z); return ant(a, 200, a_fmt(a, "200 %d Einträge ausgetragen", z));
}
static antwort sdb(arena *a, const char *art, const char *d, const char *sl, const char *sql)
{
    char g[300] = "", p[1200]; int z = 0; snprintf(p, sizeof p, "%s%s", strncmp(d, W, strlen(W)) ? W : "", d);
    if (!sql) { char *t = NULL; if (sicherung_db_zeilen(p, art, sl, &t, &z, g, sizeof g)) return ant(a, 550, a_fmt(a, "550 %s", g)); antwort r = ant(a, 200, a_fmt(a, "200 %d\n%s", z, t ? t : "")); free(t); return r; }
    if (sicherung_db_eintragen(p, art, sl, sql, &z, g, sizeof g)) return ant(a, 550, a_fmt(a, "550 %s", g));
    return ant(a, 200, g[0] ? a_fmt(a, "200 0 TEIL %s", g) : a_fmt(a, "200 %d", z));
}
static bool nie(void *c) { (void)c; return false; }
static void nichts(void *c, eintrag *e) { (void)c; (void)e; }
static void gewaehlt(kern *K)
{
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i]; if (!f->Wahl) continue;
        printf("E %s\n", f->Text);
        const sliste *l[2] = { &f->Pfade, &f->PfadeBasis }; for (int s = 0; s < 2; s++) for (int j = 0; j < l[s]->n; j++) printf("W %s\n", l[s]->e[j]);
        if (f->KachelId && f->KachelId[0]) printf("K %s\n", f->KachelId);
        if (f->SmAppDaten) printf("W %s\n", f->SmAppDaten);
        if (f->Quelle) printf("W %s\n", f->Quelle);
    }
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOFBF, 1 << 16); if (argc < 4) return 2;
    bool rund = !strcmp(argv[1], "rund"); W = argv[2]; Z = 88172645463325252ull ^ (strtoull(argv[3], NULL, 10) * 2654435761ull); for (int i = 0; i < 20; i++) zuf(2);
    setenv("SICH_OHNE_BESITZER", "1", 1); setenv("UNINSTALL", "ok", 1); setenv("MEDIEN", "ok", 1); setenv("RMDA", "1", 1); setenv("PLAYDEN_WEB", "zu", 1);
    zugriff_sicherung_db = sdb; zugriff_spielstand_austragen = spst;
    static ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck };
    static datei_optionen o; o.wurzel = W; o.sortiert = true; o.test_einspielungen = true; o.test_hier = ".";
    kern *K = kern_neu(zugriff_datei(&o)); static ablauf A; ablauf_init(&A, K, &ui); K->melde = k_melde; K->appinfo_lesen = listen;
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FEHLER Suche: %s\n", ausn_text); return 1; } ENDE_VERSUCHE;
    kern_groessen_im_hintergrund(K, nie, NULL, nichts, NULL);
    printf("FUNDE %d\n", K->Funde.n); if (K->Funde.n < 5) return 1;
    /* Auswahl: 0 einzelne Einträge, 1 ganzer Bereich, 2 ein paar Bereiche und einzelne, 3 fast alles */
    int art = rund ? 0 : (int)zuf(10); art = art < 5 ? 0 : art < 7 ? 1 : art < 9 ? 2 : 3; if (getenv("NACHBAU_ART")) art = atoi(getenv("NACHBAU_ART")); printf("ART %d\n", art);
    if (art == 1 || art == 2) for (int i = 0, n = art == 1 ? 1 : 1 + (int)zuf(3); i < n; i++) ablauf_bereich_setzen(&A, ALLE_KAT[zuf(KAT_ANZ)], true);
    int n = art == 1 ? 0 : art == 3 ? K->Funde.n * 3 : 1 + (int)zuf(rund ? 12 : 40); long long summe = 0;
    for (int i = 0, v = 0; i < n && v < 20000; v++) {
        eintrag *f = K->Funde.e[zuf((unsigned)K->Funde.n)]; const char *gr = NULL; if (f->Wahl || ablauf_eintrag_gesperrt(&A, f, &gr)) { i += art == 3; continue; }
        if (rund && (f->Bytes > 300LL << 20 || summe + f->Bytes > 600LL << 20 || (f->KachelId && f->KachelId[0]))) continue;
        ablauf_eintrag_setzen(&A, f, true); summe += f->Bytes; i++;
    }
    gewaehlt(K); fflush(stdout);
    if (!rund) { ablauf_auswahl(&A); printf("ENDE\n"); return 0; }
    /* sichern -> löschen -> zurückholen */
    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->SiWahl = ((eintrag *)K->Funde.e[i])->Wahl;
    ablauf_sichern(&A, true, true); printf("GESICHERT %d fehl %d da %d\n", A.si_ok, A.si_fehl, A.si_da);
    ablauf_rueck *z = NULL; const char *g = NULL; int r = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g); if (r < 0) { printf("FEHLER Sicherung nicht lesbar: %s\n", g ? g : ""); return 1; }
    for (int i = 0; i < r; i++) { printf("S %s\n", z[i].e->schluessel); if (z[i].zustand != SI_GLEICH) printf("FEHLER gleich nach dem Sichern nicht gleich (%d): %s\n", z[i].zustand, z[i].e->schluessel); }
    ablauf_auswahl(&A); fflush(stdout);
    r = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g); if (r < 0) { printf("FEHLER Sicherung danach nicht lesbar\n"); return 1; }
    for (int i = 0; i < r; i++) z[i].wahl = !z[i].kein_konto;
    ablauf_wiederherstellen(&A, z, r); r = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g);
    for (int i = 0; i < r; i++) if (z[i].zustand != SI_GLEICH) printf("FEHLER nicht zurück (%d): %s\n", z[i].zustand, z[i].e->schluessel);
    printf("ENDE\n"); return 0;
}
