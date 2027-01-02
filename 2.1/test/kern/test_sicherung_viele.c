/* PS5 Cleanup - Test: Sichern von sehr vielen EINZELNEN Einträgen, NEU 2.1 (F-101, 01.01.2027)
 * Anlass: Rückmeldung #3853 (2.0, 13.60): 1467 Aufnahmen, 1762 Einträge - nach 732 hielt die eigene Speichergrenze (150 MB) das Sichern an; eine
 * vollständige Sicherung war so nie möglich. test_sicherung_gross.c sichert viele DATEIEN in 100 Einträgen - dass der Speicher je EINTRAG wächst,
 * sah er nicht. Hier: AUFN Aufnahmen mit je vier Dateien, Sonys Zeile so groß wie auf der PS5 (67 Spalten, rund 1,4 KB + ExtraData). */
#include "../../kern/ablauf.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define AUFN 1500
#define GROB_JE_EINTRAG 12000.0
static int FEHLER = 0;
static void pruefe(bool ok, const char *was) { if (ok) printf("OK   %s\n", was); else { FEHLER++; printf("FAIL %s\n", was); } }
static const char *LETZT_KOPF = ""; static int STOPPS, FERTIG_N;
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g) { (void)c; (void)t; (void)ti; (void)s; return !(g && (strstr(g, "neu starten") || strstr(g, "Restart"))); }
static bool u_rueck(void *c, void *zeilen, int n) { (void)c; (void)zeilen; (void)n; return true; }
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static size_t B100, B1400;
static void u_log(void *c, const char *z)
{
    (void)c; if (strstr(z, "SICHERHEITSSTOPP")) STOPPS++;
    if (strstr(z, "   gesichert: ")) { FERTIG_N++; if (FERTIG_N == 100) B100 = basis_speicher_belegt(); if (FERTIG_N == AUFN - 100) B1400 = basis_speicher_belegt(); }
    else if (!strstr(z, "zurückgeholt: ") && !strstr(z, "gewählt: ")) printf("  | %s\n", z);
}
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)ok; (void)s; LETZT_KOPF = strdup(k); printf("FERTIG %s: %s\n", k, t ? t : ""); }
static void u_fehler(void *c, const char *t) { (void)c; printf("FEHLER %s\n", t); }
static size_t GRENZE = (size_t)150 * 1048576, HOCH;
static bool t_knapp(const char **grund)
{
    size_t b = basis_speicher_belegt(); if (b > HOCH) HOCH = b;
    if (b > GRENZE) { static char t[80]; snprintf(t, sizeof t, "PS5 Cleanup belegt %zu MB", b / 1048576); *grund = t; return true; }
    return false;
}
static const char *aufn_pfad(char *t, size_t n, int i) { snprintf(t, n, "/av_contents/photo/NPXS40087/CUSA%05d/%03x/20261201_%06d_%08d.jpg", 9000 + i % 40, i % 4096, i, i); return t; }
static void liste(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert))
{ char p[120]; for (int i = 0; i < AUFN; i++) zeile(k, aufn_pfad(p, sizeof p, i), "AUFNAHME", "d=0;s=5;k=1a1a1a1a;t=0"); }
static antwort db(arena *a, const char *art, const char *d, const char *schluessel, const char *sql)   /* Sonys Zeile in echter Größe */
{
    (void)d; antwort r = { 0 }; r.code = 200;
    if (sql || strcmp(art, "aufnahme")) { r.text = a_kopie(a, sql ? "200 1" : "200 0\n"); return r; }
    char *t = a_hole(a, 4096); int n = snprintf(t, 4096, "200 3\nINSERT INTO tbl_PhotoVideo (\"mrid\",\"content_path\"");
    for (int i = 0; i < 65; i++) n += snprintf(t + n, 4096 - (size_t)n, ",\"spalte_%02d\"", i);
    n += snprintf(t + n, 4096 - (size_t)n, ") VALUES (46,CAST(X'%s' AS TEXT)", "00"); for (int i = 0; i < 65; i++) n += snprintf(t + n, 4096 - (size_t)n, ",%d", 100000 + i);
    snprintf(t + n, 4096 - (size_t)n, ");\nINSERT INTO tbl_ExtraData (\"mrid\",\"type\") VALUES (46,1);\nINSERT INTO tbl_ExtraData (\"mrid\",\"type\") VALUES (46,2);\n-- %s\n", schluessel);
    r.text = t; return r;
}
static void tdatei(const char *p, int i, int n)
{
    int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd < 0) return;
    char b[600]; memset(b, 'a' + i % 26, sizeof b); snprintf(b, 40, "Aufnahme %d", i); if (write(fd, b, (size_t)n) < 0) {} close(fd);
}
int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    arena *T = arena_neu(); const char *home = getenv("HOME"), *W = VERB(T, home ? home : ".", "/ps5c-test/sich_viele/w"); char cmd[1200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/mnt/usb0' '%s/system' '%s/user/app' '%s/user/data' '%s/data'", W, W, W, W, W, W);
    if (system(cmd) != 0) { pruefe(false, "Testbaum anlegen"); return 1; }
    for (int i = 0; i < AUFN; i++) {
        char p[120]; const char *v = a_fmt(T, "%s/user%s", W, aufn_pfad(p, sizeof p, i)); char *o = a_kopie(T, v); *strrchr(o, '/') = 0;
        if (i < 40 || access(o, F_OK)) { snprintf(cmd, sizeof cmd, "%s", o); for (char *q = cmd + strlen(W) + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(cmd, 0755); *q = '/'; } mkdir(cmd, 0755); }
        tdatei(v, i, 500); size_t l = strlen(v) - 4; const char *s = a_kopie_n(T, v, l);
        tdatei(VERB(T, s, ".meta"), i, 200); tdatei(VERB(T, s, ".dat"), i, 100); tdatei(VERB(T, s, ".ext"), i, 60);
    }
    setenv("SICH_OHNE_BESITZER", "1", 1); zugriff_speicher_knapp = t_knapp; zugriff_sicherung_db = db;
    datei_optionen op; memset(&op, 0, sizeof op); op.wurzel = W; op.sortiert = true; op.test_einspielungen = true;
    kern *K = kern_neu(zugriff_datei(&op)); K->appinfo_lesen = liste;
    ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck };
    ablauf A; ablauf_init(&A, K, &ui);
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("Suche: %s\n", ausn_text); pruefe(false, "Suche"); return 1; } ENDE_VERSUCHE;
    int einzeln = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->SiWahl = f->AufnSpiel && f->PfadeBasis.n && !f->AufnRest; einzeln += f->SiWahl; }
    pruefe(einzeln == AUFN, a_fmt(T, "%d Aufnahmen stehen einzeln in der Liste (%d)", AUFN, einzeln));
    size_t vorher = basis_speicher_belegt(); HOCH = vorher;
    ablauf_sichern(&A, false, true);
    size_t danach = basis_speicher_belegt(); double je = B1400 > B100 ? (double)(B1400 - B100) / (AUFN - 200) : 0;
    printf("   Speicher: vorher %.1f MB, höchstens %.1f MB, danach %.1f MB; zwischen Eintrag 100 und %d je Eintrag %.0f Byte\n", vorher / 1048576.0, HOCH / 1048576.0, danach / 1048576.0, AUFN - 100, je);
    pruefe(STOPPS == 0 && A.si_ok == AUFN, a_fmt(T, "viele Einträge: alle %d gesichert, kein Stopp (%d gesichert, %d Stopps, %s)", AUFN, A.si_ok, STOPPS, LETZT_KOPF));
    pruefe(je < GROB_JE_EINTRAG, a_fmt(T, "viele Einträge: Speicher wächst je Eintrag kaum (%.0f Byte, Grenze %.0f)", je, GROB_JE_EINTRAG));
    pruefe(danach < vorher + (size_t)20 * 1048576, a_fmt(T, "viele Einträge: danach wieder frei (%.1f MB mehr als vorher)", ((double)danach - (double)vorher) / 1048576.0));
    size_t v2 = basis_speicher_belegt(); HOCH = v2; ablauf_sichern(&A, false, true);
    printf("   zweites Sichern: höchstens %.1f MB mehr\n", ((double)HOCH - (double)v2) / 1048576.0);
    pruefe(strstr(LETZT_KOPF, "aktuell") != NULL, a_fmt(T, "viele Einträge: zweites Sichern aktuell (%s)", LETZT_KOPF));
    printf("FEHLERZAHL %d\n", FEHLER);
    return FEHLER ? 1 : 0;
}
