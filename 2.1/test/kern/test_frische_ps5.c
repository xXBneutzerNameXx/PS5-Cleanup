/* PS5 Cleanup 2.0 - NEU 29.12.2026 (E-2912-02, da_Chris86: "wieso muss ich erst ein Spiel starten, wenn ja auf der Sicherung alles da ist?"):
 * Sichern auf einer Konsole, Zurückholen auf einer frisch installierten mit denselben Konten - was gesichert wurde, muss zurückkommen.
 *   test_frische_ps5 <alt> <neu>      (beide Bäume mit /mnt/usb0; die Sicherung wird dazwischen umgezogen)
 * Echte Abläufe und Dateizugriffe, echte Listen-Bearbeitung (app/spielstand_db.c) an Sonys Datenbanken der Bäume. */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
int sicherung_db_zeilen(const char *db, const char *art, const char *schluessel, char **sql, int *zeilen, char *grund, size_t gl);
int sicherung_db_eintragen(const char *db, const char *art, const char *schluessel, const char *sql, int *zeilen, char *grund, size_t gl);
static const char *W; static int fehl;
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g) { (void)c; (void)ti; (void)s; printf("FRAGE %.200s | %s\n", t ? t : "", g ? g : ""); return !(g && strstr(g, "neu starten")); }
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static void u_log(void *c, const char *z) { (void)c; printf("  | %s\n", z); }
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static char FERTIG_TEXT[4000];   /* Schlussmeldung des Sicherns */
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)s; if (strstr(k, "Sicherung")) snprintf(FERTIG_TEXT, sizeof FERTIG_TEXT, "%s", t ? t : ""); printf("FERTIG %d %s: %s\n", ok, k, t ? t : ""); }
static void u_fehler(void *c, const char *t) { (void)c; printf("FEHLER %s\n", t); }
static antwort db(arena *a, const char *art, const char *d, const char *sl, const char *sql)
{
    char g[300] = "", p[1200]; int z = 0; antwort r = { 0 }; snprintf(p, sizeof p, "%s%s", strncmp(d, W, strlen(W)) ? W : "", d);
    if (!sql) { char *t = NULL; if (sicherung_db_zeilen(p, art, sl, &t, &z, g, sizeof g)) { r.code = 550; r.text = a_fmt(a, "550 %s", g); return r; } r.code = 200; r.text = a_fmt(a, "200 %d\n%s", z, t ? t : ""); free(t); return r; }
    if (sicherung_db_eintragen(p, art, sl, sql, &z, g, sizeof g)) { r.code = 550; r.text = a_fmt(a, "550 %s", g); return r; }
    r.code = 200; r.text = g[0] ? a_fmt(a, "200 0 TEIL %s", g) : a_fmt(a, "200 %d", z); return r;
}
static bool u_rueck(void *c, void *zeilen, int n) { (void)c; (void)zeilen; (void)n; return true; }
static kern *auf(ablauf *A, const char *wurzel)
{
    static ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck };
    static datei_optionen o; memset(&o, 0, sizeof o); W = wurzel; o.wurzel = W; o.sortiert = true; o.test_einspielungen = true;
    kern *K = kern_neu(zugriff_datei(&o)); ablauf_init(A, K, &ui);
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche: %s\n", ausn_text); exit(1); } ENDE_VERSUCHE;
    return K;
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0); if (argc < 3) return 2;
    setenv("SICH_OHNE_BESITZER", "1", 1); zugriff_sicherung_db = db;
    arena *T = arena_neu(); static ablauf A, B; char cmd[3000];
    snprintf(cmd, sizeof cmd, "mkdir -p '%s/mnt/usb0' '%s/mnt' && rm -rf '%s/mnt/usb0'", argv[1], argv[2], argv[2]); if (system(cmd)) return 2;
    kern *K = auf(&A, argv[1]); printf("ALT: %d Einträge\n", K->Funde.n);
    ablauf_sichern(&A, true, false);
    snprintf(cmd, sizeof cmd, "mv '%s/mnt/usb0' '%s/mnt/usb0'", argv[1], argv[2]); if (system(cmd)) return 2;
    kern *N = auf(&B, argv[2]); printf("NEU: %d Einträge\n", N->Funde.n);
    ablauf_rueck *z = NULL; const char *g = NULL; int n = ablauf_rueck_liste(&B, "/mnt/usb0", &z, &g);
    if (n < 0) { printf("FAIL Sicherung nicht lesbar: %s\n", g ? g : ""); return 1; }
    int an = 0, ges = 0; for (int i = 0; i < n; i++) { if (z[i].kein_konto) { ges++; printf("GESPERRT %s | %s\n", z[i].e->schluessel, "Konto"); z[i].wahl = false; } else { z[i].wahl = true; an++; } }
    printf("ZEILEN %d, angehakt %d, gesperrt %d\n", n, an, ges); if (ges) fehl++;
    /* nichts zählt als gesichert, was dann gar nicht angeboten wird */
    int soll = 0; { const char *f = strstr(FERTIG_TEXT, " gesichert ("); while (f && f > FERTIG_TEXT && f[-1] != '\n' && f[-1] != ':') f--; if (f) soll = atoi(f + strspn(f, " ")); }
    printf("%s   %d Einträge gesichert, %d zum Zurückholen angeboten\n", soll == n ? "OK" : "FAIL", soll, n); if (soll != n) fehl++;
    ablauf_wiederherstellen(&B, z, n);
    /* gegenprüfen: jede Datei der Sicherung liegt auf der neuen Konsole */
    n = ablauf_rueck_liste(&B, "/mnt/usb0", &z, &g); int gleich = 0;
    for (int i = 0; i < n; i++) if (z[i].zustand == SI_GLEICH) gleich++; else { fehl++; printf("FAIL nicht zurück (Zustand %d%s): %s | %s\n", z[i].zustand, z[i].erneut ? ", nicht fertig" : "", z[i].e->text ? z[i].e->text : "", z[i].e->schluessel); }
    printf("%s %d von %d Einträgen auf der frischen Konsole wieder da\n", fehl ? "FAIL" : "OK  ", gleich, n); arena_frei(T);
    printf("FEHLERZAHL %d\n", fehl); return fehl ? 1 : 0;
}
