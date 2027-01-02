/* PS5 Cleanup - Test: Sichern und Zurückholen mit großem Bestand, Speichergrenze und privatem Ordner, NEU 1.9 (19.12.2026)
 * Anlass: Härtetest Testkonsole .102 (100 Apps, rund 50.000 Dateien). Die PC-Tests sicherten bis dahin eine Handvoll Dateien, ohne die
 * Speichergrenze der PS5 (150 MB, app/plattform_ps5.c speicher_knapp) und ohne private Ordner - keiner der Fehler auf der Konsole
 * (Speicher bis 570 MB, private Ordner nicht gesichert) war am PC zu sehen. Hier wird geprüft:
 *  1. großer Bestand (ORDNER x DATEIEN): Sichern läuft durch, Speicher bleibt unter der Grenze und wächst nicht mit jeder Datei;
 *  2. Speicherbremse: bei knappem Speicher hält Sichern sauber an, die Sicherung bleibt lesbar, der nächste Lauf macht weiter;
 *  3. privater Ordner (Rechte 000 wie ein App-Ordner auf der PS5, nur als Besitzer lesbar): wird vollständig gesichert;
 *  4. Zurückholen: Unverändertes ist "gleich", Gelöschtes kommt zurück, Speicher bleibt unter der Grenze. */
#include "../../kern/ablauf.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define ORDNER 100
#define DATEIEN 150
static int FEHLER = 0;
static void pruefe(bool ok, const char *was) { if (ok) printf("OK   %s\n", was); else { FEHLER++; printf("FAIL %s\n", was); } }
static const char *LETZT_KOPF = "", *LETZT_TEXT = "";
static int STOPPS = 0;
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g) { (void)c; (void)t; (void)ti; (void)s; return !(g && (strstr(g, "neu starten") || strstr(g, "Restart"))); }   /* 20.12.2026: Neustart-Frage am Ende des Zurückholens: Später */
static bool u_rueck(void *c, void *zeilen, int n) { (void)c; (void)zeilen; (void)n; return true; }
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static void u_log(void *c, const char *z) { (void)c; if (strstr(z, "SICHERHEITSSTOPP")) STOPPS++; if (!strstr(z, "   gesichert: ") && !strstr(z, "   zurückgeholt: ")) printf("  | %s\n", z); }
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)ok; (void)s; LETZT_KOPF = strdup(k); LETZT_TEXT = strdup(t ? t : ""); printf("FERTIG %s: %s\n", k, t ? t : ""); }
static void u_fehler(void *c, const char *t) { (void)c; printf("FEHLER %s\n", t); }

/* Speicherbremse wie auf der PS5 (plattform_ps5.c speicher_knapp) - Grenze einstellbar, Höchststand wird mitgeschrieben */
static size_t GRENZE = (size_t)150 * 1048576, HOCH = 0;
static bool t_knapp(const char **grund)
{
    size_t b = basis_speicher_belegt();
    if (b > HOCH) HOCH = b;
    if (b > GRENZE) { static char t[80]; snprintf(t, sizeof t, "PS5 Cleanup belegt %zu MB", b / 1048576); *grund = t; return true; }
    return false;
}
/* Messfaden: unabhängig vom Programm alle 5 ms den belegten Speicher ansehen (eine Messung nur in den Abläufen selbst sähe eine Fassung
 * ohne Bremse gar nicht - Gegenprobe 19.12.2026 gegen ad160b8c) */
static volatile int MESSEN = 0; static volatile size_t MESS_HOCH = 0;
static void *messfaden(void *x) { (void)x; for (;;) { if (MESSEN) { size_t b = basis_speicher_belegt(); if (b > MESS_HOCH) MESS_HOCH = b; } usleep(5000); } return NULL; }
/* Besitzer-Wechsel am PC wie in test_privat.c: der Ordner gehört uns, hat aber Rechte 000 (wie ein privater App-Ordner auf der PS5, in
 * den root nicht hineinkommt) - für den einen Schritt 0700, danach wieder wie vorher */
static int WECHSEL = 0;
static bool pc_als_besitzer(int dfd, const char *name, unsigned uid, bool (*tu)(void *c), void *c)
{
    if (uid != (unsigned)getuid()) return false;
    struct stat st;
    if ((name ? fstatat(dfd, name, &st, AT_SYMLINK_NOFOLLOW) : fstat(dfd, &st)) != 0 || S_ISLNK(st.st_mode)) return false;
    mode_t alt = st.st_mode & 07777;
    if ((name ? fchmodat(dfd, name, alt | 0700, 0) : fchmod(dfd, alt | 0700)) != 0) return false;
    WECHSEL++;
    bool ok = tu(c); int e = errno;
    if (name) { if (fchmodat(dfd, name, alt, 0)) {} } else if (fchmod(dfd, alt)) {}
    errno = e; return ok;
}
static void tdatei(const char *p, int i)
{
    int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    char b[96]; int n = snprintf(b, sizeof b, "Datei %d - Inhalt fuer den grossen Sicherungstest .........................\n", i);
    if (write(fd, b, (size_t)n) < 0) {}
    close(fd);
}
static int zaehle(const char *muster, const char *O)
{
    char cmd[1200]; snprintf(cmd, sizeof cmd, "grep -o '%s' '%s/inhalt.json' | wc -l", muster, O);
    FILE *p = popen(cmd, "r"); int n = -1; if (p) { if (fscanf(p, "%d", &n) != 1) n = -1; pclose(p); } return n;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    arena *T = arena_neu();
    const char *home = getenv("HOME");
    const char *W = VERB(T, home ? home : ".", "/ps5c-test/sich_gross/w");
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "chmod -R u+rwx '%s' 2>/dev/null; rm -rf '%s' && mkdir -p '%s/mnt/usb0' '%s/system' '%s/user/app' '%s/user/data' '%s/data'", W, W, W, W, W, W, W);
    if (system(cmd) != 0) { pruefe(false, "Testbaum anlegen"); return 1; }
    /* Bestand: ORDNER Programm-Ordner mit je DATEIEN Dateien in Unterordnern */
    for (int o = 0; o < ORDNER; o++) {
        const char *d = a_fmt(T, "%s/user/data/grossapp%03d", W, o);
        mkdir(d, 0755); mkdir(VERB(T, d, "/daten"), 0755); mkdir(VERB(T, d, "/daten/tief"), 0755);
        for (int i = 0; i < DATEIEN; i++) tdatei(a_fmt(T, "%s/%s/d%04d.bin", d, i % 3 == 0 ? "daten/tief" : "daten", i), i);
    }
    /* privater Ordner einer App (wie Dusklight/Parasite Eve auf der .102): nur als Besitzer lesbar */
    const char *PV = VERB(T, W, "/user/data/grossapp000/userdata");
    mkdir(PV, 0755); mkdir(VERB(T, PV, "/geheim"), 0755);
    for (int i = 0; i < 3; i++) tdatei(a_fmt(T, "%s/geheim/stand%d.sav", PV, i), i);
    chmod(VERB(T, PV, "/geheim"), 0);
    setenv("SICH_OHNE_BESITZER", "1", 1);   /* am PC ohne Verwalterrechte: kein chown */
    zugriff_als_besitzer = pc_als_besitzer;
    zugriff_speicher_knapp = t_knapp;
    int dateien = ORDNER * DATEIEN + 3;

    pthread_t mf; pthread_create(&mf, NULL, messfaden, NULL); pthread_detach(mf);
    datei_optionen op; memset(&op, 0, sizeof op); op.wurzel = W; op.sortiert = true; op.test_einspielungen = true;
    kern *K = kern_neu(zugriff_datei(&op));
    ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck };
    ablauf A; ablauf_init(&A, K, &ui);
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("Suche: %s\n", ausn_text); pruefe(false, "Suche"); return 1; } ENDE_VERSUCHE;
    const char *O = VERB(T, W, ablauf_sicherung_ordner(&A, "/mnt/usb0"));

    /* 1. großer Bestand, Grenze wie auf der PS5 */
    GRENZE = (size_t)150 * 1048576; HOCH = 0; STOPPS = 0;
    size_t vorher = basis_speicher_belegt();
    MESS_HOCH = vorher; MESSEN = 1;
    ablauf_sichern(&A, false, false);
    MESSEN = 0; usleep(20000);
    if (MESS_HOCH > HOCH) HOCH = MESS_HOCH;
    size_t danach = basis_speicher_belegt();
    double zuwachs = (double)(HOCH > vorher ? HOCH - vorher : 0) / 1048576.0;
    printf("   nach dem Sichern noch belegt: %.1f MB\n", danach / 1048576.0);
    pruefe(danach < vorher + (size_t)40 * 1048576, a_fmt(T, "nach dem Sichern bleibt nicht der ganze Lauf im Speicher liegen (%.1f MB mehr als vorher)", (danach - vorher) / 1048576.0));
    printf("   Speicher beim Sichern: vorher %.1f MB, höchstens %.1f MB, Zuwachs %.1f MB für %d Dateien (%.0f Byte je Datei)\n",
           vorher / 1048576.0, HOCH / 1048576.0, zuwachs, dateien, zuwachs * 1048576.0 / dateien);
    pruefe(STOPPS == 0 && (strstr(LETZT_KOPF, "fertig") != NULL || strstr(LETZT_KOPF, "Fehler") != NULL), a_fmt(T, "großer Bestand: Sichern läuft ohne Stopp durch (%s)", LETZT_KOPF));
    pruefe(HOCH < GRENZE, a_fmt(T, "großer Bestand: Speicher bleibt unter 150 MB (höchstens %.1f MB)", HOCH / 1048576.0));
    pruefe(zuwachs * 1048576.0 / dateien < 1500.0, a_fmt(T, "Speicher wächst nicht mit jeder Datei mit (%.0f Byte je Datei, Grenze 1500)", zuwachs * 1048576.0 / dateien));
    int im_katalog = zaehle("grossapp[0-9]*/daten[^\"\\]*/d[0-9]*\\.bin", O);
    pruefe(im_katalog >= ORDNER * DATEIEN, a_fmt(T, "alle %d Dateien stehen in der Inhaltsliste (%d)", ORDNER * DATEIEN, im_katalog));
    /* 3. privater Ordner */
    pruefe(zaehle("userdata/geheim/stand[0-9]\\.sav", O) >= 3, "privater Ordner (Rechte 000): alle Dateien gesichert");
    snprintf(cmd, sizeof cmd, "for f in '%s'/staende/*.tar.001; do tar -tf \"$f\"; done | grep -q 'userdata/geheim/stand2.sav'", O);   /* 1.9: Archiv je Stand (mit tar lesbar) */
    pruefe(system(cmd) == 0, "privater Ordner: Datei liegt in der Sicherung");
    pruefe(!strstr(LETZT_TEXT, "nicht gesichert"), "großer Bestand: nichts \"nicht gesichert\"");

    /* zweites Sichern: alles unverändert */
    ablauf_sichern(&A, false, false);
    pruefe(strstr(LETZT_KOPF, "aktuell") != NULL, a_fmt(T, "zweites Sichern: aktuell (%s)", LETZT_KOPF));

    /* 2. Speicherbremse: 30 Ordner geändert, Grenze knapp über dem jetzigen Stand - Sichern hält sauber an */
    for (int o = 40; o < 70; o++) tdatei(a_fmt(T, "%s/user/data/grossapp%03d/daten/d0001.bin", W, o), 9999);
    VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
    GRENZE = basis_speicher_belegt() + (size_t)2 * 1048576; STOPPS = 0;
    ablauf_sichern(&A, false, false);
    pruefe(STOPPS == 1 && strstr(LETZT_KOPF, "angehalten") != NULL, a_fmt(T, "knapper Speicher: Sichern hält sauber an, Grund im Protokoll (%d Stopps, Kopf %s)", STOPPS, LETZT_KOPF));
    pruefe(strstr(LETZT_TEXT, "Arbeitsspeicher der PS5 wurde knapp") && strstr(LETZT_TEXT, "Starte die PS5 neu"), a_fmt(T, "knapper Speicher: die Meldung nennt den Grund und den Weg (%s)", LETZT_TEXT));   /* NEU 2.1 (S2) */
    { si_inhalt in; const char *g = NULL; char *t = NULL; FILE *f = fopen(VERB(T, O, "/inhalt.json"), "r");
      if (f) { fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); t = calloc(1, (size_t)n + 1); if (fread(t, 1, (size_t)n, f)) {} fclose(f); }
      pruefe(!t || kern_sicherung_lesen(T, t, &in, &g), "nach dem Stopp: Inhaltsliste der Sicherung (falls schon geschrieben) ist lesbar"); free(t); }

    GRENZE = (size_t)150 * 1048576;
    ablauf_sichern(&A, false, false);
    pruefe(strstr(LETZT_KOPF, "fertig") != NULL, a_fmt(T, "nach dem Stopp: der nächste Lauf sichert den Rest (%s)", LETZT_KOPF));
    /* 4. Zurückholen: 10 Ordner weg - nur die fehlen, der Rest ist gleich; danach sind sie wieder da */
    for (int o = 10; o < 20; o++) { snprintf(cmd, sizeof cmd, "rm -rf '%s/user/data/grossapp%03d'", W, o); (void)!system(cmd); }
    size_t rvorher = basis_speicher_belegt();
    ablauf_rueck *r = NULL; const char *g = NULL; HOCH = 0; MESS_HOCH = 0; MESSEN = 1;
    int n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
    int fehlt = 0, gleich = 0, anders = 0;
    for (int i = 0; i < n; i++) { if (r[i].zustand == SI_FEHLT) fehlt++; else if (r[i].zustand == SI_GLEICH) gleich++; else anders++; }
    printf("   Zurückholen: %d Einträge, fehlt %d, gleich %d, sonst %d\n", n, fehlt, gleich, anders);
    pruefe(fehlt == 10 && anders == 0, a_fmt(T, "Vergleich: genau die 10 gelöschten fehlen, nichts \"anders\" (fehlt %d, anders %d)", fehlt, anders));
    ablauf_wiederherstellen(&A, r, n);
    MESSEN = 0; usleep(20000); if (MESS_HOCH > HOCH) HOCH = MESS_HOCH;
    bool alle = true;
    for (int o = 10; o < 20 && alle; o++) alle = access(a_fmt(T, "%s/user/data/grossapp%03d/daten/d0149.bin", W, o), F_OK) == 0;
    pruefe(alle && strstr(LETZT_KOPF, "Zurückgeholt") != NULL && !strstr(LETZT_KOPF, "Fehlern"), a_fmt(T, "die 10 Ordner sind zurück (%s)", LETZT_KOPF));
    printf("   Speicher beim Zurückholen: vorher %.1f MB, höchstens %.1f MB, danach %.1f MB\n", rvorher / 1048576.0, HOCH / 1048576.0, basis_speicher_belegt() / 1048576.0);
    pruefe(rvorher < (size_t)20 * 1048576, a_fmt(T, "vor dem Zurückholen: frühere Sicherungsläufe liegen nicht mehr im Speicher (%.1f MB)", rvorher / 1048576.0));
    pruefe(HOCH < GRENZE, a_fmt(T, "Zurückholen: Speicher bleibt unter 150 MB (höchstens %.1f MB)", HOCH / 1048576.0));
    pruefe(HOCH < rvorher + (size_t)2000 * (size_t)dateien, a_fmt(T, "Zurückholen: Zuwachs unter 2000 Byte je Datei im Bestand (%.0f Byte)", (double)(HOCH > rvorher ? HOCH - rvorher : 0) / dateien));

    chmod(VERB(T, PV, "/geheim"), 0755);
    unsetenv("SICH_OHNE_BESITZER");
    printf("FEHLERZAHL %d\n", FEHLER);
    return FEHLER ? 1 : 0;
}
