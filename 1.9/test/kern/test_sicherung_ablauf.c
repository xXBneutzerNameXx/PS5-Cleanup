/* PS5 Cleanup - Test: Abläufe Sichern und Zurückholen (kern/ablauf_sichern.c) am PC, NEU 1.9 (16.12.2026)
 * Testbaum wie eine Konsole mit USB-Laufwerk; Sichern -> Löschen -> Zurückholen, Zustände, zweiter und dritter Stand, Simulation. */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int FEHLER = 0, OKS = 0;
static void pruefe(bool ok, const char *was) { if (ok) { OKS++; printf("OK   %s\n", was); } else { FEHLER++; printf("FAIL %s\n", was); } }
static const char *LETZT_KOPF = "", *LETZT_TEXT = "";
static int WAHL_JA = 0, FRAGEN = 0;   /* NEU 1.9 (Selbst auswählen): Antwort auf Rückfragen, Zahl der Rückfragen */
static int NEUSTART_JA = 0, NEUSTART_FRAGEN = 0;   /* NEU 20.12.2026: Frage am Ende des Zurückholens ("Jetzt neu starten" / "Später") */
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g)
{
    (void)c; (void)t; (void)ti; (void)s;
    if (g && (strstr(g, "neu starten") || strstr(g, "Restart"))) { NEUSTART_FRAGEN++; return NEUSTART_JA; }
    FRAGEN++; return WAHL_JA;
}
/* NEU 1.9: "Selbst auswählen" - RW_MODUS 0 = abbrechen, 1 = nur den Eintrag mit RW_PFAD anhaken, 2 = nichts anhaken */
static int RW_MODUS = 0, RW_N = 0, RW_VORBELEGT = -1, RW_ZUSTAND = -99, RW_STAND = 0;   /* RW_STAND: NEU 23.12.2026 - 1 = "Stand davor" wählen */ static const char *RW_PFAD = "";
static bool u_rueck(void *c, void *zeilen, int n)
{
    (void)c; ablauf_rueck *z = zeilen; RW_N = n; RW_VORBELEGT = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) RW_VORBELEGT++;
    for (int i = 0; i < n; i++) if (RW_PFAD[0] && strstr(z[i].e->schluessel, RW_PFAD)) RW_ZUSTAND = z[i].zustand;   /* Prüfung 734 */
    if (RW_MODUS == 0) return false;
    for (int i = 0; i < n; i++) { z[i].wahl = RW_MODUS == 1 && strstr(z[i].e->schluessel, RW_PFAD) != NULL; if (z[i].wahl && RW_STAND) z[i].stand = RW_STAND; }
    return true;
}
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static void u_log(void *c, const char *z) { (void)c; printf("  | %s\n", z); }
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
/* Prüfung 716 P2-1 / 717 P3-4: Anhalten MITTEN im Eintrag - die Speicherbremse greift, sobald die erste Datei zurück ist (halber Stand) */
static const char *ANHALT_DATEI = NULL;
static bool knapp_test(const char **g) { struct stat st; if (ANHALT_DATEI && stat(ANHALT_DATEI, &st) == 0) { if (g) *g = "Test"; return true; } return false; }
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)ok; LETZT_KOPF = strdup(k); LETZT_TEXT = strdup(t ? t : ""); (void)s; printf("FERTIG %s: %s\n", k, t ? t : ""); }
static void u_fehler(void *c, const char *t) { (void)c; printf("FEHLER %s\n", t); }

static void schreib(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static char *lies(const char *p) { static char b[4096]; FILE *f = fopen(p, "r"); if (!f) return NULL; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); return b; }
static bool da(const char *p) { struct stat st; return stat(p, &st) == 0; }

/* NEU 1.9 (UI 19.12.2026): Zustand eines Eintrags im Vergleich vor dem Sichern (-9 = nicht im Vergleich, -8 = Vergleich nicht ok) */
static int vs_zustand(ablauf *A, const char *schl, long long *b, int *dn, long long *zeit)
{
    arena *va = arena_neu(); ablauf_vorschau v; ablauf_sicherung_vorschau(A, va, &v);
    int r = v.ok ? -9 : -8;
    for (int i = 0; v.ok && i < v.n; i++) if (!strcmp(v.e[i].schluessel, schl)) { r = v.e[i].zustand; if (b) *b = v.e[i].bytes; if (dn) *dn = v.e[i].dateien; if (zeit) *zeit = v.e[i].zeit; }
    arena_frei(va);
    ablauf_hintergrund_anhalten(A);   /* der Vergleich startet das Zählen der Größen wieder - im Test nicht neben den nächsten Schritten */
    return r;
}
int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    arena *T = arena_neu();
    const char *home = getenv("HOME");
    const char *W = VERB(T, home ? home : ".", "/ps5c-test/sich_ablauf/w");
    const char *SP = "/user/home/1a9f1711/savedata_prospero/PPSA12345";
    char cmd[900];
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s%s/sdimage' '%s/mnt/usb0' '%s/system' '%s/user/app' '%s/data'", W, W, SP, W, W, W, W);
    if (system(cmd) != 0) { pruefe(false, "Testbaum anlegen"); return 1; }
    schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 1");
    schreib(VERB(T, W, SP, "/sdimage/param.sfo"), "PARAM");
    setenv("SICH_OHNE_BESITZER", "1", 1);   /* am PC ohne Verwalterrechte */

    datei_optionen o; memset(&o, 0, sizeof o); o.wurzel = W; o.sortiert = true; o.test_einspielungen = true;
    zugriff *z = zugriff_datei(&o);
    kern *K = kern_neu(z);
    ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck };
    ablauf A; ablauf_init(&A, K, &ui);
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("Suche: %s\n", ausn_text); pruefe(false, "Suche"); return 1; } ENDE_VERSUCHE;
    eintrag *sp = NULL;
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], SP)) sp = f; }
    pruefe(sp != NULL, "Spielstand von der Suche gefunden");
    if (!sp) return 1;
    pruefe(kern_sicherung_sicherbar(K, sp, false), "Spielstand ist sicherbar");

    ablauf_ziel zl[4]; int zn = ablauf_sicherung_ziele(&A, zl, 4);
    pruefe(zn == 1 && !strcmp(zl[0].wurzel, "/mnt/usb0") && zl[0].frei > 0 && !zl[0].hat_sicherung, "ein Ziel: USB-Laufwerk, noch ohne Sicherung");
    ablauf_ueberblick ub;   /* NEU 1.9 (Sichern D): Überblick für die Tafel */
    ablauf_sicherung_ueberblick(&A, &ub);
    pruefe(ub.geprueft && ub.ziele == 1 && ub.zeit == 0, "Überblick vor dem ersten Sichern: ein Ziel, noch keine Sicherung");

    /* NEU 1.9 (UI 19.12.2026): Vergleich vor dem ersten Sichern - neu, Größe und Dateien wie auf der Konsole */
    const char *SCHL = kern_sicherung_schluessel(T, sp);
    { long long b = -1, zt = -1; int dn = -1; int zu = vs_zustand(&A, SCHL, &b, &dn, &zt);
      pruefe(zu == SI_FEHLT && b == 25 && dn == 2 && zt == 0, a_fmt(T, "Vergleich vor dem ersten Sichern: neu, 25 Byte, 2 Dateien (Zustand %d, %lld Byte, %d Dateien)", zu, b, dn)); }
    /* 1. sichern */
    ablauf_sichern(&A, false, false);
    const char *O = VERB(T, W, ablauf_sicherung_ordner(&A, "/mnt/usb0"));
    pruefe(da(VERB(T, O, "/inhalt.json")), "Inhaltsliste geschrieben");
    pruefe(!da(VERB(T, O, "/inhalt.json.neu")), "keine .neu übrig");
    char *il = lies(VERB(T, O, "/inhalt.json"));
    pruefe(il && strstr(il, SP), "Spielstand steht in der Inhaltsliste");
    snprintf(cmd, sizeof cmd, "for f in '%s'/staende/*.tar.001; do tar -tf \"$f\"; done | grep -q '%s/sdimage/sce_sdmemory'", O, SP + 1);   /* 1.9: Archiv je Stand (mit tar lesbar) */
    pruefe(system(cmd) == 0, "Datei liegt in der Sicherung");
    pruefe(strstr(LETZT_KOPF, "fertig") != NULL, "Meldung: Sicherung fertig");

    /* NEU C3: die Sicherung selbst ist in der Liste gesperrt und nie löschbar */
    VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
    { bool alle = true; int gef = 0;
      for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (kern_sicherung_pfad(f->PfadeBasis.e[j])) { gef++; if (!f->Gesperrt) alle = false; } }
      printf("   (Einträge mit der Sicherung in der Liste: %d)\n", gef);
      pruefe(alle, "Sicherung in der Liste gesperrt");
      pruefe(kern_selbstschutz_gesperrt(K, "/mnt/usb0/PS5-Cleanup-Sicherung") && kern_selbstschutz_gesperrt(K, VERB(T, ablauf_sicherung_ordner(&A, "/mnt/usb0"), "/inhalt.json")), "Sicherung ist nie löschbar"); }
    { long long zt = 0; int zu = vs_zustand(&A, SCHL, NULL, NULL, &zt);
      pruefe(zu == SI_GLEICH && zt > 0, a_fmt(T, "Vergleich nach dem Sichern: gesichert, mit Zeit (Zustand %d)", zu)); }
    /* Prüfung 711 P3-5 (a): fremde Archive ohne Merkdatei bleiben */
    schreib(VERB(T, O, "/staende/900001-5.tar.001"), "x");
    /* 2. nochmal: nichts geändert */
    ablauf_sichern(&A, false, false);
    pruefe(da(VERB(T, O, "/staende/900001-5.tar.001")), "ohne Merkdatei: nichts weggeräumt (Prüfung 711)");
    /* (b) Merkdatei da, Liste lesbar: alles, worauf die Liste nicht zeigt, geht weg - Fertiges wie Halbes */
    schreib(VERB(T, O, "/staende/laeuft_sichern"), "123\n"); schreib(VERB(T, O, "/staende/900002-123.tar.001.ps5c"), "halb");
    schreib(VERB(T, O, "/staende/laeuft_pkg"), "p");   /* Prüfung 711 P3-3: Zwischenablage eines abgestürzten Zurückholens */
    ablauf_sichern(&A, false, false);
    pruefe(!da(VERB(T, O, "/staende/900001-5.tar.001")) && !da(VERB(T, O, "/staende/900002-123.tar.001.ps5c")) && !da(VERB(T, O, "/staende/laeuft_sichern")),
           "mit Merkdatei und Liste: Unreferenziertes weg, Merkdatei weg (Prüfung 711)");
    pruefe(!da(VERB(T, O, "/staende/laeuft_pkg")), "Zwischenablage laeuft_pkg zu Beginn des Sicherns weg (Prüfung 711 P3-3)");
    pruefe(strstr(LETZT_KOPF, "aktuell") != NULL, "Sichern danach weiter aktuell");
    pruefe(strstr(LETZT_KOPF, "aktuell") != NULL, "zweites Sichern ohne Änderung: aktuell");

    /* 3. löschen, Zustand FEHLT, zurückholen */
    snprintf(cmd, sizeof cmd, "rm -rf '%s%s'", W, SP); (void)!system(cmd);
    ablauf_sicherung_ueberblick(&A, &ub);
    pruefe(ub.zeit > 0 && ub.ort != ORT_M2 && ub.eintraege > 0 && ub.fehlt == 1, a_fmt(T, "Überblick nach dem Löschen: Sicherung auf dem USB-Laufwerk, 1 Eintrag fehlt (fehlt %d von %d)", ub.fehlt, ub.eintraege));
    pruefe(!ub.si_unterbrochen && !ub.zu_unterbrochen, "nach fertigem Sichern: kein Hinweis \"nicht fertig\" (Merkdatei weg)");   /* NEU 1.9 (.102 19.12.2026) */
    ablauf_rueck *r = NULL; const char *g = NULL;
    int n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
    int i_sp = -1; for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    pruefe(i_sp >= 0 && r[i_sp].zustand == SI_FEHLT && r[i_sp].wahl, "nach dem Löschen: fehlt, vorbelegt angehakt");
    for (int i = 0; i < n; i++) r[i].wahl = i == i_sp;
    ablauf_wiederherstellen(&A, r, n);
    char *c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strcmp(c, "Spielstand Version 1"), "Spielstand zurück, Inhalt gleich");
    n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
    for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    pruefe(r[i_sp].zustand == SI_GLEICH && !r[i_sp].wahl, "danach: gleich, nicht angehakt");
    {   /* NEU 1.9 (19.12.2026): Zurückholen durch Neustart unterbrochen - Merkdatei liegt noch, daneben eine halb geschriebene ".ps5c" */
        const char *ord = VERB(T, W, ablauf_sicherung_ordner(&A, "/mnt/usb0"));
        const char *merk = VERB(T, ord, "/staende/laeuft_zurueck"), *halb = VERB(T, W, SP, "/sdimage/sce_sdmemory.ps5c");
        schreib(merk, VERB(T, r[i_sp].e->schluessel, "\n")); schreib(halb, "halb");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ub.zu_unterbrochen && !ub.si_unterbrochen, "unterbrochenes Zurückholen: Überblick meldet es");
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
        pruefe(r[i_sp].erneut && r[i_sp].wahl && r[i_sp].zustand == SI_ANDERS, "unterbrochenes Zurückholen: Eintrag angehakt, wird überschrieben");
        pruefe(!da(halb), "unterbrochenes Zurückholen: halbe Datei (.ps5c) daneben weggeräumt");
        pruefe(da(VERB(T, W, SP, "/sdimage/sce_sdmemory")), "unterbrochenes Zurückholen: die echte Datei bleibt");
        unlink(merk);
        /* Prüfung 716 P2-1: angehalten (nicht abgestürzt) - die Merkdatei bleibt mit dem Eintrag, Sichern sieht "nicht fertig" */
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s'", W, SP); (void)!system(cmd);
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        for (int i = 0; i < n; i++) { r[i].wahl = strstr(r[i].e->schluessel, SP) != NULL; if (r[i].wahl) i_sp = i; }
        bool (*knapp_alt)(const char **) = zugriff_speicher_knapp;
        ANHALT_DATEI = VERB(T, W, SP, "/sdimage/param.sfo"); zugriff_speicher_knapp = knapp_test;
        ablauf_wiederherstellen(&A, r, n);
        zugriff_speicher_knapp = knapp_alt; ANHALT_DATEI = NULL; K->abbruch = false;
        pruefe(da(VERB(T, W, SP, "/sdimage/param.sfo")) && !da(VERB(T, W, SP, "/sdimage/sce_sdmemory")), "Anhalten mitten im Eintrag: erste Datei zurück, zweite nicht (halber Stand)");
        char *mk = lies(merk);
        pruefe(mk && strstr(mk, r[i_sp].e->schluessel) != NULL, "angehaltenes Zurückholen: Merkdatei bleibt und nennt den Eintrag (Prüfung 716 P2-1)");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ub.zu_unterbrochen, "angehaltenes Zurückholen: Überblick meldet \"nicht fertig\" (Prüfung 716 P2-1)");
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
        pruefe(r[i_sp].erneut && r[i_sp].wahl, "angehaltenes Zurückholen: beim nächsten Mal wieder angehakt");
        for (int i = 0; i < n; i++) r[i].wahl = i == i_sp;
        ablauf_wiederherstellen(&A, r, n);
        c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
        pruefe(c && !strcmp(c, "Spielstand Version 1") && !da(merk), "danach fertig zurückgeholt: Inhalt gleich, Merkdatei weg");
    }

    /* 4. auf der Konsole neuer: nie vorbelegt */
    sleep(1);
    schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 2 - weiter gespielt");
    n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
    for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    pruefe(r[i_sp].zustand == SI_NEUER && !r[i_sp].wahl, "auf der Konsole neuer: nicht angehakt");
    { int zu = vs_zustand(&A, SCHL, NULL, NULL, NULL);
      pruefe(zu == SI_ANDERS, a_fmt(T, "Vergleich nach dem Weiterspielen: geändert (Zustand %d)", zu)); }

    /* 5. zweiter und dritter Stand - der älteste fällt weg */
    VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
    ablauf_sichern(&A, false, false);
    sleep(1);
    schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 3");
    VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
    ablauf_sichern(&A, false, false);
    snprintf(cmd, sizeof cmd, "test $(for f in '%s'/staende/*.tar.001; do tar -tf \"$f\"; done | grep -c sce_sdmemory) -eq 2", O);
    pruefe(system(cmd) == 0, "nach drei Ständen liegen zwei in der Sicherung");
    snprintf(cmd, sizeof cmd, "grep -rq 'Version 1' '%s/staende'", O);
    pruefe(system(cmd) != 0, "der älteste Stand ist gelöscht");

    /* NEU 1.9 (Schritt D): "Selbst auswählen" - auf der Konsole liegt jetzt Version 4 (neuer als die Sicherung mit Version 3) */
    sleep(1);
    schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 4");
    RW_PFAD = SP;
    RW_MODUS = 0; FRAGEN = 0; LETZT_KOPF = "";
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(RW_N > 0 && RW_VORBELEGT == 0, "Selbst auswählen: Liste gezeigt, Neueres nicht vorbelegt");
    pruefe(c && !strcmp(c, "Spielstand Version 4") && FRAGEN == 0, "Selbst auswählen, abgebrochen: nichts verändert, keine Rückfrage");
    RW_MODUS = 2; LETZT_KOPF = "";
    ablauf_selbst_zurueck(&A);
    pruefe(strstr(LETZT_KOPF, "Nichts gewählt") != NULL, "Selbst auswählen ohne Haken: Meldung, nichts zurückgeholt");
    RW_MODUS = 1; WAHL_JA = 0; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(FRAGEN == 1 && c && !strcmp(c, "Spielstand Version 4"), "Neueres angehakt: Warnung, bei Abbrechen bleibt Version 4");
    WAHL_JA = 1; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(FRAGEN == 1 && c && !strcmp(c, "Spielstand Version 3"), "Neueres angehakt und bestätigt: Stand aus der Sicherung (Version 3) zurück");
    WAHL_JA = 0;
    /* Prüfung 733 P3-4 / 734 P3-2: gleiche Größe, andere Zeit, Inhalt nicht lesbar - "nicht ganz lesbar" (-1), nie "anders"; angehakt: Rückfrage, bei Abbrechen nichts überschrieben */
    if (geteuid() != 0) {
        sleep(1);
        schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 5");
        snprintf(cmd, sizeof cmd, "chmod 000 '%s%s/sdimage/sce_sdmemory'", W, SP); (void)!system(cmd);
        RW_MODUS = 1; WAHL_JA = 0; FRAGEN = 0; RW_ZUSTAND = -99;
        ablauf_selbst_zurueck(&A);
        snprintf(cmd, sizeof cmd, "chmod 644 '%s%s/sdimage/sce_sdmemory'", W, SP); (void)!system(cmd);
        c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
        pruefe(RW_ZUSTAND == -1, a_fmt(T, "Prüfsumme nicht lesbar: Zustand \"nicht ganz lesbar\" (%d)", RW_ZUSTAND));
        pruefe(FRAGEN == 1 && c && !strcmp(c, "Spielstand Version 5"), "nicht ganz lesbar, angehakt: Rückfrage, bei Abbrechen bleibt Version 5");
        /* Prüfung 736 P3-6: dieselbe Rückfrage mit "Trotzdem zurückholen" - der Stand aus der Sicherung (Version 3) kommt zurück */
        snprintf(cmd, sizeof cmd, "chmod 000 '%s%s/sdimage/sce_sdmemory'", W, SP); (void)!system(cmd);
        RW_MODUS = 1; WAHL_JA = 1; FRAGEN = 0; RW_ZUSTAND = -99;
        ablauf_selbst_zurueck(&A);
        snprintf(cmd, sizeof cmd, "chmod 644 '%s%s/sdimage/sce_sdmemory'", W, SP); (void)!system(cmd);
        c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
        pruefe(RW_ZUSTAND == -1 && FRAGEN == 1 && c && !strcmp(c, "Spielstand Version 3"),
               a_fmt(T, "nicht ganz lesbar, angehakt, \"Trotzdem zurückholen\": Stand aus der Sicherung zurück (%s)", c ? c : "-"));
        WAHL_JA = 0;
        schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 3");   /* wie vorher (Inhalt) für die nächsten Schritte */
    }
    else printf("HINWEIS übersprungen (läuft als root, chmod 000 sperrt root nicht): \"nicht ganz lesbar\" beim Zurückholen\n");   /* Prüfung 736 P3-6 */
    /* NEU 23.12.2026 (Herz-und-Nieren-Test 1.9): Spielstand "Stand davor" - in der Sicherung liegen Version 2 und 3, zurück kommt Version 2 */
    RW_PFAD = SP; RW_MODUS = 1; RW_STAND = 1; WAHL_JA = 1; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strncmp(c, "Spielstand Version 2", 20), a_fmt(T, "Stand davor gewählt: Version 2 zurück (%s)", c ? c : "-"));
    RW_STAND = 0; RW_MODUS = 1; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strcmp(c, "Spielstand Version 3"), a_fmt(T, "danach neuester Stand gewählt: Version 3 zurück (%s)", c ? c : "-"));
    WAHL_JA = 0; RW_PFAD = "";

    /* 6. Simulation: schreibt nichts */
    snprintf(cmd, sizeof cmd, "rm -rf '%s/mnt/usb0/PS5-Cleanup-Sicherung'", W); (void)!system(cmd);
    kern *KS = kern_neu(zugriff_sim(zugriff_datei(&o)));
    KS->simulation = true;
    ablauf AS; ablauf_init(&AS, KS, &ui);
    VERSUCHE { kern_suche_funde(KS); } FANGE { } ENDE_VERSUCHE;
    ablauf_sichern(&AS, false, false);
    pruefe(!da(VERB(T, W, "/mnt/usb0/PS5-Cleanup-Sicherung")), "Simulation: nichts auf das Laufwerk geschrieben");

    /* 7. kaputte Inhaltsliste: abgelehnt, nichts überschrieben */
    snprintf(cmd, sizeof cmd, "mkdir -p '%s' && echo kaputt > '%s/inhalt.json'", O, O); (void)!system(cmd);
    ablauf_sichern(&A, false, false);
    c = lies(VERB(T, O, "/inhalt.json"));
    pruefe(strstr(LETZT_KOPF, "nicht lesbar") != NULL && c && !strncmp(c, "kaputt", 6), "kaputte Inhaltsliste: abgelehnt, nicht überschrieben");
    /* Prüfung 708 P2: Inhaltsliste da, aber nicht lesbar (Lesefehler) - nie als "noch keine Sicherung" behandeln und überschreiben */
    if (geteuid() != 0) {
        snprintf(cmd, sizeof cmd, "echo unlesbar > '%s/inhalt.json' && chmod 000 '%s/inhalt.json'", O, O); (void)!system(cmd);
        LETZT_KOPF = "";
        ablauf_sichern(&A, false, false);
        snprintf(cmd, sizeof cmd, "chmod 644 '%s/inhalt.json'", O); (void)!system(cmd);
        c = lies(VERB(T, O, "/inhalt.json"));
        pruefe(strstr(LETZT_KOPF, "nicht lesbar") != NULL && c && !strncmp(c, "unlesbar", 8), "unlesbare Inhaltsliste: abgelehnt, nicht überschrieben (Prüfung 708)");
    }
    else printf("HINWEIS übersprungen (läuft als root): unlesbare Inhaltsliste\n");   /* Prüfung 736 P3-6 */
    /* Prüfung 730 P3-4: Inhaltsliste einer neueren Version - Überblick meldet es (nicht "noch keine Sicherung"), Sichern verweigert, nichts verändert */
    {   char *vorher = strdup(lies(VERB(T, O, "/inhalt.json")) ? lies(VERB(T, O, "/inhalt.json")) : "");
        schreib(VERB(T, O, "/inhalt.json"), "{\"format\":3,\"eintraege\":[]}");
        ablauf_ueberblick u; ablauf_sicherung_ueberblick(&A, &u);
        pruefe(u.zeit == 0 && u.unlesbar && u.neuer_version, "neuere Sicherung: Überblick meldet \"neuere Version\"");
        LETZT_KOPF = ""; LETZT_TEXT = "";
        ablauf_sichern(&A, false, false);
        c = lies(VERB(T, O, "/inhalt.json"));
        pruefe(strstr(LETZT_KOPF, "nicht lesbar") != NULL && strstr(LETZT_TEXT, "neueren Version") != NULL && c && strstr(c, "\"format\":3") != NULL,
               "neuere Sicherung: Sichern verweigert mit \"bitte aktualisieren\", Inhaltsliste unverändert");
        schreib(VERB(T, O, "/inhalt.json"), vorher); free(vorher);
    }

    /* NEU 1.9 (da_Chris86 19.12.2026: Zurückholen muss ergänzen, nicht ersetzen): PS4-Trophäen - Gesamtzähler und zwei Spiele sichern,
     * alles löschen (wie nach "Alles bereinigen"), erst EIN Spiel zurückholen (der Gesamtzähler kommt von selbst mit und wird gekürzt),
     * später das zweite dazu - der Gesamtzähler von heute wird dabei nie überschrieben, das erste Spiel bleibt */
    {
        const char *H = "/user/home/1a9f1711/trophy/data", *C = "/user/trophy/conf";
        snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s%s/sce_trop' '%s%s/NPWR00001_00' '%s%s/NPWR00002_00' '%s%s/NPWR00001_00' '%s%s/NPWR00002_00'", O, W, H, W, H, W, H, W, C, W, C);
        pruefe(system(cmd) == 0, "PS4-Trophäen: Testbaum angelegt");
        schreib(VERB(T, W, H, "/sce_trop/trophy.img"), "LISTE AUS DER SICHERUNG"); schreib(VERB(T, W, H, "/sce_trop/sealedkey"), "K");
        schreib(VERB(T, W, H, "/sce_trop/trpsummary.dat"), "{\"format\":1}");
        for (int s = 1; s <= 2; s++) {
            const char *np = s == 1 ? "NPWR00001_00" : "NPWR00002_00";
            schreib(VERB(T, W, H, "/", np, "/trophy.img"), s == 1 ? "SPIEL 1" : "SPIEL 2"); schreib(VERB(T, W, H, "/", np, "/sealedkey"), "K");
            schreib(VERB(T, W, C, "/", np, "/TROPHY.TRP"), "TRP");
        }
        setenv("PS4TR", "ok", 1); setenv("PS4TR_EINTRAG", "0300", 1);
        VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
        {   /* Prüfung 736 P3-4 (da_Chris86 23.12.2026: auslassen): ungeprüfte Firmware - PS4-Trophäen nicht sichern (Einhängen nicht geprüft),
             * als "nicht gesichert" gemeldet; danach wieder alles wie vorher für die folgenden Schritte */
            A.fw_ungeprueft = true; LETZT_KOPF = ""; LETZT_TEXT = "";
            ablauf_sichern(&A, false, false);
            static char in_b[1 << 16]; char *in = NULL; FILE *fi = fopen(VERB(T, O, "/inhalt.json"), "r");   /* lies() liest nur 4 KB */
            if (fi) { size_t nn = fread(in_b, 1, sizeof in_b - 1, fi); in_b[nn] = 0; fclose(fi); in = in_b; }
            printf("  (Inhaltsliste %zu Zeichen, NPWR-Fortschritt %s, Gesamtzähler %s)\n", in ? strlen(in) : 0, in && strstr(in, "trophy/data/NPWR") ? "drin" : "nicht drin", in && strstr(in, "trophy/data/sce_trop") ? "drin" : "nicht drin");
            pruefe(in && !strstr(in, "trophy/data/NPWR") && strstr(in, "trophy/data/sce_trop") && strstr(LETZT_TEXT, "PS4-Trophäen erst nach einem Update") != NULL,
                   "ungeprüfte Firmware: PS4-Trophäen-Fortschritt nicht gesichert (Gesamtzähler schon), Meldung nennt den Grund");
            A.fw_ungeprueft = false;
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", O); (void)!system(cmd);
        }
        snprintf(cmd, sizeof cmd, "mkdir -p '%s/staende'", O); (void)!system(cmd);   /* Prüfung 711 P2-1: erstes Sichern war unterbrochen */
        schreib(VERB(T, O, "/staende/laeuft_sichern"), "777\n");
        schreib(VERB(T, O, "/staende/000001-777.tar.001"), "fertig aus dem unterbrochenen Lauf");
        schreib(VERB(T, O, "/staende/000002-777.tar.001.ps5c"), "halb");
        schreib(VERB(T, O, "/staende/000003-888.tar.001"), "fremd");
        ablauf_sichern(&A, false, false);
        pruefe(!da(VERB(T, O, "/staende/000001-777.tar.001")) && !da(VERB(T, O, "/staende/000002-777.tar.001.ps5c")),
               "erstes Sichern unterbrochen: Archive genau dieses Laufs weggeräumt (Prüfung 711 P2-1)");
        pruefe(da(VERB(T, O, "/staende/000003-888.tar.001")), "erstes Sichern unterbrochen: Archiv eines anderen Laufs bleibt (Prüfung 711 P2-1)");
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s'/NPWR*", W, H, W, H); (void)!system(cmd);   /* wie nach "Alles bereinigen": Gesamtzähler und Fortschritt weg */
        ablauf_rueck *r2 = NULL; const char *g2 = NULL;
        int n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        int zaehler = 0;
        for (int i = 0; i < n2; i++) { r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL; if (strstr(r2[i].e->schluessel, "sce_trop")) zaehler++; }
        pruefe(zaehler == 1, "Gesamtzähler liegt in der Sicherung");
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        pruefe(da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), "erstes Zurückholen: nur Spiel 1 zurück");
        char *c2 = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
        pruefe(c2 && !strcmp(c2, "LISTE AUS DER SICHERUNG") && !strcmp(LETZT_KOPF, "Zurückgeholt"), "fehlender Gesamtzähler kam von selbst mit (und wurde gekürzt), ohne Fehler");
        pruefe(NEUSTART_FRAGEN > 0 && strstr(LETZT_TEXT, "bald neu") != NULL, "Zurückholen fertig: Frage Neustart, Später zeigt die Zusammenfassung mit Hinweis (20.12.2026)");
        sleep(1);
        schreib(VERB(T, W, H, "/sce_trop/trophy.img"), "LISTE VON HEUTE");   /* die PS5 hat die Liste seitdem geändert */
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00002") != NULL || strstr(r2[i].e->schluessel, "sce_trop") != NULL;   /* auch den Gesamtzähler angehakt */
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        c2 = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
        pruefe(c2 && !strcmp(c2, "LISTE VON HEUTE"), "zweites Zurückholen: Gesamtzähler von heute bleibt (nie überschrieben), auch angehakt");
        pruefe(da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")) && !strcmp(LETZT_KOPF, "Zurückgeholt"),
               "zweites Zurückholen: Spiel 2 dazu, Spiel 1 bleibt - ergänzt, nicht ersetzt");
        /* Prüfung 699 P1: vorhandener Fortschritt wird nie überschrieben, auch angehakt */
        sleep(1);
        schreib(VERB(T, W, H, "/NPWR00001_00/trophy.img"), "SPIEL 1 WEITER GESPIELT");
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
        ablauf_wiederherstellen(&A, r2, n2);
        c2 = lies(VERB(T, W, H, "/NPWR00001_00/trophy.img"));
        pruefe(c2 && !strcmp(c2, "SPIEL 1 WEITER GESPIELT") && strstr(LETZT_TEXT, "schon da"), "vorhandener Trophäen-Fortschritt bleibt (nie überschrieben), auch angehakt - Meldung: war schon da");
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        { bool vb = false; for (int i = 0; i < n2; i++) if (strstr(r2[i].e->schluessel, "NPWR00001_00") && strstr(r2[i].e->schluessel, "/trophy/data/") && r2[i].wahl) vb = true;
          pruefe(!vb, "vorhandener (anderer) Trophäen-Fortschritt ist nicht vorbelegt (Prüfung 700)"); }
        /* Prüfung 699 P1: Trophäen gerade geöffnet - es wird gar nichts zurückgeholt */
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s'/NPWR*", W, H, W, H); (void)!system(cmd);
        setenv("PS4TR", "belegt", 1);
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR0000") != NULL;
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        pruefe(strstr(LETZT_KOPF, "geöffnet") && !da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/sce_trop/trophy.img")), "Trophäen geöffnet: nichts zurückgeholt, Meldung");
        /* Prüfung 699 P2-2: Kürzen scheitert - der zurückgeholte Gesamtzähler geht wieder weg, nichts bleibt halb */
        setenv("PS4TR", "ablehnen", 1);
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
        ablauf_wiederherstellen(&A, r2, n2);
        pruefe(!da(VERB(T, W, H, "/sce_trop/trophy.img")) && !da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/NPWR00001_00")),
               "Gesamtzähler gescheitert: nichts eingesetzt, eben zurückgeholter Fortschritt wieder weg - alles wie vorher (Prüfung 700)");
        /* danach klappt es mit "Fehlendes zurückholen" */
        setenv("PS4TR", "ok", 1);
        LETZT_KOPF = ""; WAHL_JA = 1;
        ablauf_fehlendes_zurueck(&A);
        pruefe(da(VERB(T, W, H, "/sce_trop/trophy.img")) && da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), "Fehlendes zurückholen: alles zurück, Gesamtzähler mit");
        /* Fortschritt da, nur der Gesamtzähler fehlt (P2-5): er kommt mit */
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop'", W, H); (void)!system(cmd);
        ablauf_sicherung_ueberblick(&A, &ub);
        int fehlt_vor = ub.fehlt;
        ablauf_fehlendes_zurueck(&A);
        WAHL_JA = 0;
        pruefe(fehlt_vor == 0 && da(VERB(T, W, H, "/sce_trop/trophy.img")), "nur der Gesamtzähler fehlt: Startseite zählt ihn nicht, Zurückholen bringt ihn trotzdem (Prüfung 699/700)");
        unsetenv("PS4TR"); unsetenv("PS4TR_EINTRAG");
    }

    /* NEU 1.9 (da_Chris86 19.12.2026 07:42): unter Spiele werden Homebrew-Teile gesichert - Programm-Ordner ohne NP-Bindung; ein Spiel-Abzug
     * (sce_sys/npbind.dat) und ein Abbild bleiben draußen */
    snprintf(cmd, sizeof cmd, "mkdir -p '%s/user/data/homebrew/HBTS00001/sce_sys' '%s/user/data/homebrew/PPSA04321/sce_sys' '%s/user/data/hbtest' '%s/user/data/homebrew/PPSA05555/sce_sys/trophy2' '%s/user/data/homebrew/backports/HBTS00002'", W, W, W, W, W);
    pruefe(system(cmd) == 0, "Homebrew-Testordner angelegt");
    schreib(VERB(T, W, "/user/data/homebrew/PPSA05555/sce_sys/trophy2/npbind.dat"), "NPBIND PS5");
    schreib(VERB(T, W, "/user/data/homebrew/HBTS00001/eboot.bin"), "SELF");
    schreib(VERB(T, W, "/user/data/homebrew/PPSA04321/eboot.bin"), "SELF");
    schreib(VERB(T, W, "/user/data/homebrew/PPSA04321/sce_sys/npbind.dat"), "NPBIND");
    schreib(VERB(T, W, "/user/data/homebrew/spiel.exfat"), "ABBILD");
    {
        eintrag hb = {0}, du = {0}, ab = {0}, dt = {0}, ps = {0}, gr = {0};
        hb.Kat = du.Kat = ab.Kat = dt.Kat = ps.Kat = gr.Kat = 1; hb.Ort = du.Ort = ab.Ort = dt.Ort = ps.Ort = gr.Ort = ORT_INTERN;
        hb.Art = du.Art = ab.Art = gr.Art = ART_SM_DATEI; dt.Art = ps.Art = ART_TOOL_DATEN;
        hb.HatGroesse = du.HatGroesse = ab.HatGroesse = gr.HatGroesse = true; hb.Bytes = du.Bytes = ab.Bytes = 4; gr.Bytes = 5LL << 30;
        sl_add(T, &hb.PfadeBasis, "/user/data/homebrew/HBTS00001"); sl_add(T, &gr.PfadeBasis, "/user/data/homebrew/HBTS00001");
        sl_add(T, &du.PfadeBasis, "/user/data/homebrew/PPSA04321"); sl_add(T, &ab.PfadeBasis, "/user/data/homebrew/spiel.exfat");
        sl_add(T, &dt.PfadeBasis, "/user/data/hbtest"); sl_add(T, &ps.PfadeBasis, "/user/data/ps4mount/CUSA00001.src");
        pruefe(kern_sicherung_sicherbar(K, &hb, false), "Spiele: Homebrew-Programmordner wird gesichert");
        {   eintrag h0 = hb; h0.HatGroesse = false; h0.Bytes = 0;   /* Prüfung 703 P2-1: die Liste kennt die Größe einer Spieldatei nie */
            pruefe(kern_sicherung_sicherbar(K, &h0, false), "Spiele: Homebrew ohne bekannte Größe wird angeboten (Prüfung 703 P2-1)"); }
        pruefe(kern_sicherung_sicherbar(K, &dt, false), "Spiele: Einstellungen einer Homebrew werden gesichert");
        pruefe(!kern_sicherung_sicherbar(K, &du, false), "Spiele: Spiel-Abzug mit npbind.dat nicht");
        pruefe(!kern_sicherung_sicherbar(K, &ab, false), "Spiele: Spiel-Abbild (Datei) nicht");
        pruefe(kern_sicherung_sicherbar(K, &gr, false), "Spiele: auch eine Homebrew über 4 GB wird gesichert (keine Größengrenze, da_Chris86 19.12.2026)");
        pruefe(!kern_sicherung_sicherbar(K, &ps, false), "Spiele: ps4mount-Daten nicht");
        eintrag p5 = hb, bp = hb; p5.PfadeBasis = (sliste){0}; bp.PfadeBasis = (sliste){0};
        sl_add(T, &p5.PfadeBasis, "/user/data/homebrew/PPSA05555"); sl_add(T, &bp.PfadeBasis, "/user/data/homebrew/backports/HBTS00002");
        pruefe(!kern_sicherung_sicherbar(K, &p5, false), "Spiele: PS5-Spiel-Abzug (sce_sys/trophy2/npbind.dat) nicht (Prüfung 699)");
        pruefe(kern_sicherung_sicherbar(K, &bp, false), "Spiele: Homebrew in homebrew/backports wird gesichert (Prüfung 699)");
        snprintf(cmd, sizeof cmd, "mkdir -p '%s/user/data/homebrew/PPSA06666/sce_sys/uds'", W); (void)!system(cmd);
        schreib(VERB(T, W, "/user/data/homebrew/PPSA06666/sce_sys/uds/npbind.dat"), "NPBIND UDS");
        eintrag p6 = hb; p6.PfadeBasis = (sliste){0}; sl_add(T, &p6.PfadeBasis, "/user/data/homebrew/PPSA06666");
        pruefe(!kern_sicherung_sicherbar(K, &p6, false), "Spiele: PS5-Spiel-Abzug (sce_sys/uds/npbind.dat) nicht (Prüfung 700)");
    }

    unsetenv("SICH_OHNE_BESITZER");
    printf("FEHLERZAHL %d\n", FEHLER);
    /* Prüfung 737 P3-2: die Grenze selbst - 13.60 und älter geprüft, darüber, leer oder nicht lesbar ungeprüft; ablauf_suchen setzt das Feld */
    pruefe(!ablauf_fw_ungeprueft("12.00") && !ablauf_fw_ungeprueft("13.60") && !ablauf_fw_ungeprueft("4.03"), "Firmware-Grenze: 4.03, 12.00, 13.60 geprüft");
    pruefe(ablauf_fw_ungeprueft("14.00") && ablauf_fw_ungeprueft("13.61") && ablauf_fw_ungeprueft("") && ablauf_fw_ungeprueft(NULL) && ablauf_fw_ungeprueft("x"),
           "Firmware-Grenze: 13.61, 14.00, leer, NULL, nicht lesbar ungeprüft");
    A.fw_ungeprueft = true; ablauf_suchen(&A, "CFI-7121 B01Y", "13.60"); pruefe(!A.fw_ungeprueft, "ablauf_suchen mit 13.60: Feld aus");
    ablauf_suchen(&A, "CFI-7121 B01Y", "14.00"); pruefe(A.fw_ungeprueft, "ablauf_suchen mit 14.00: Feld an");
    return FEHLER ? 1 : 0;
}
