/* PS5 Cleanup - Test: Abläufe Sichern und Zurückholen (kern/ablauf_sichern.c) am PC, NEU 1.9 (16.12.2026)
 * Testbaum wie eine Konsole mit USB-Laufwerk; Sichern -> Löschen -> Zurückholen, Zustände, zweiter und dritter Stand, Simulation. */
#include "../../kern/ablauf.h"
#include "cJSON.h"   /* NEU 2.0 (22:24): konto_in_sicherung */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static int FEHLER = 0, OKS = 0;
static void pruefe(bool ok, const char *was) { if (ok) { OKS++; printf("OK   %s\n", was); } else { FEHLER++; printf("FAIL %s\n", was); } }
static const char *LETZT_KOPF = "", *LETZT_TEXT = "", *LETZT_FRAGE = "";
static int WAHL_JA = 0, FRAGEN = 0, JA_BIS = 0;   /* NEU 1.9 (Selbst auswählen): Antwort auf Rückfragen, Zahl der Rückfragen */
static int NEUSTART_JA = 0, NEUSTART_FRAGEN = 0;   /* NEU 20.12.2026: Frage am Ende des Zurückholens ("Jetzt neu starten" / "Später") */
static int SICHTBAR_N, SICHTBAR_BIS; static bool nie_sichtbar(void *c, int was) { (void)c; return was == 0 || was >= 4 ? ++SICHTBAR_N <= SICHTBAR_BIS : true; }   /* NEU 2.1 (F-126) */
static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g)
{
    (void)c; (void)ti; (void)s; LETZT_FRAGE = strdup(t ? t : "");
    if (g && (strstr(g, "neu starten") || strstr(g, "Restart"))) { NEUSTART_FRAGEN++; return NEUSTART_JA; }
    FRAGEN++; if (JA_BIS) return FRAGEN <= JA_BIS;   /* die ersten JA_BIS Fragen ja, danach nein (Prüfung 769) */
    return WAHL_JA;
}
/* NEU 1.9: "Selbst auswählen" - RW_MODUS 0 = abbrechen, 1 = nur den Eintrag mit RW_PFAD anhaken, 2 = nichts anhaken */
static int RW_ZG = -99;   /* Prüfung 752: Zustand zum gewählten Stand (ablauf_rueck_zustand) der Zeile mit RW_PFAD */
static int RW_MODUS = 0, RW_N = 0, RW_VORBELEGT = -1, RW_ZUSTAND = -99, RW_STAND = 0;   /* RW_STAND: NEU 23.12.2026 - 1 = "Stand davor" wählen */ static const char *RW_PFAD = "";
static bool u_rueck(void *c, void *zeilen, int n)
{
    (void)c; ablauf_rueck *z = zeilen; RW_N = n; RW_VORBELEGT = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) RW_VORBELEGT++;
    for (int i = 0; i < n; i++) if (RW_PFAD[0] && strstr(z[i].e->schluessel, RW_PFAD)) RW_ZUSTAND = z[i].zustand;   /* Prüfung 734 */
    if (RW_MODUS == 0) return false;
    for (int i = 0; i < n; i++) { z[i].wahl = RW_MODUS == 1 && strstr(z[i].e->schluessel, RW_PFAD) != NULL; if (z[i].wahl && RW_STAND) z[i].stand = RW_STAND; if (z[i].wahl) RW_ZG = ablauf_rueck_zustand(&z[i]); }
    return true;
}
/* NEU 2.0 (28.12.2026): offenes Spiel - was die Programmliste nennt, und das Schließen (0 = lässt sich nicht schließen) */
static char OFFEN[64], ZU_LISTE[128]; static int ZU_GEHT = 0, UNKLAR_DANACH = 0;   /* UNKLAR_DANACH: nach dem Schließen ist die Programmliste nicht lesbar (Prüfung 768 P2-1) */
static int UNKLAR_IMMER = 0, EINGEHAENGT = 0; static int WARTE_N = 0, LOEST_NACH = 0, STOPP_NACH = 0; static bool WARTET_SICHTBAR = false; static ablauf *TA; static kern *TK;   /* LOEST_NACH/STOPP_NACH: nach so vielen Sekunden löst sich der Bereich / drückt der Nutzer Abbrechen */
static int t_titel_laeuft(const char *id) { (void)id; return LOEST_NACH && WARTE_N >= LOEST_NACH ? 0 : EINGEHAENGT; }
static void t_warte(void *c, int ms) { (void)c; if (ms >= 1000) { WARTE_N++; WARTET_SICHTBAR = TA->spiel_wartet && TA->abbrechbar; if (STOPP_NACH && WARTE_N >= STOPP_NACH) TK->abbruch = true; } }
static int t_titel_offen(const char *liste, char *aus, size_t max) { aus[0] = 0; if (UNKLAR_IMMER || (UNKLAR_DANACH && ZU_LISTE[0])) return -1; if (!OFFEN[0] || !strstr(liste, OFFEN)) return 0; return kern_titel_an(aus, max, OFFEN) ? 1 : 0; }   /* Prüfung 765 P1: dieselbe Rechnung wie auf der PS5 */
static int t_titel_zu(const char *liste) { snprintf(ZU_LISTE, sizeof ZU_LISTE, "%s", liste); if (!ZU_GEHT) return 0; OFFEN[0] = 0; return 1; }
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static char BLIEB_LOG[1024];   /* Prüfung 748 P3-10: letzte Protokollzeile "blieb liegen" */
static int KONTO_LOG = 0, KONTO_EINTRAG_LOG = 0;   /* Prüfung 750 Befund 2: Protokoll "Konto fehlt" je Konto (Pfad, Antwort) und je Eintrag */
static int K3_LOG = 0, ALT_LOG = 0, UNB_LOG = 0;   /* NEU 2.0 (22:50): Protokoll "Konto 3c3c3c3c fehlt" und "Aufnahme aus älterer Sicherung" */
static void u_log(void *c, const char *z) { (void)c; printf("  | %s\n", z);
    if (strstr(z, "Konto 1a1a1a1a gibt es auf der Konsole nicht mehr – geprüft: /user/home/1a1a1a1a → Antwort 550")) KONTO_LOG++;
    if (strstr(z, "Konto 3c3c3c3c gibt es auf der Konsole nicht mehr – geprüft: /user/home/3c3c3c3c → Antwort 550")) K3_LOG++;   /* NEU 2.0 (22:50) */
    if (strstr(z, "kommt nicht zurück (Aufnahme aus einer älteren Sicherung ohne Kontoangabe – nur, wenn alle Konten der Sicherung da sind: ") && strstr(z, "1a1a1a1a") && strstr(z, "3c3c3c3c") && strstr(z, "/user/data/rfalt1")) ALT_LOG++;
    if (strstr(z, "kommt nicht zurück – Konto der Aufnahme unbekannt (ältere Sicherung ohne Kontoangabe): ") && strstr(z, "/user/data/rfalt1")) UNB_LOG++;   /* NEU 2.0 (ka-7) */
    if (strstr(z, "      kommt nicht zurück: ")) KONTO_EINTRAG_LOG++;
    if (strstr(z, "blieb liegen: ") || strstr(z, "remained: ")) snprintf(BLIEB_LOG, sizeof BLIEB_LOG, "%s", z); }
/* Prüfung 750 Befund 12: die Konsole antwortet auf "STAT?" für genau einen Pfad unklar (451) - wie eine PS5, die nicht klar "gibt es nicht" sagt */
static const char *STAT_UNKLAR = NULL;
static antwort (*befehl_echt)(zugriff *, arena *, const char *, const char *) = NULL;
static antwort befehl_test(zugriff *z, arena *a, const char *b, const char *p)
{
    if (STAT_UNKLAR && p && b && !strcmp(b, BEF_STAT_FRAGE) && !strcmp(p, STAT_UNKLAR)) { antwort r = { 451, "451 nicht lesbar (Test)", 0 }; return r; }
    return befehl_echt(z, a, b, p);
}
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static const char *test_konto_name(const char *k) { return k && !strcmp(k, "1a1a1a1a") ? "Testkonto" : NULL; }   /* Zusatz 752 D: Testname, kein echtes Konto */
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:24): Konto einer Aufnahme in der Sicherung nachstellen - {"art":"konto","id":...} als
 * Listen-Zeilen des ersten Stands (so schreibt es zeilen_holen beim Sichern einer Aufnahme mit Konto laut Sonys Liste) */
static bool konto_in_sicherung(const char *inhalt, const char *schl_teil, const char *id)
{
    FILE *f = fopen(inhalt, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return false; }
    size_t r = fread(b, 1, (size_t)n, f); fclose(f); b[r] = 0;
    cJSON *w = cJSON_Parse(b); free(b); if (!w) return false;
    bool ok = false; cJSON *e;
    cJSON_ArrayForEach(e, cJSON_GetObjectItem(w, "eintraege")) {
        const cJSON *s = cJSON_GetObjectItem(e, "schluessel");
        if (!cJSON_IsString(s) || !strstr(s->valuestring, schl_teil)) continue;
        cJSON *st = cJSON_GetArrayItem(cJSON_GetObjectItem(e, "staende"), 0); if (!st) continue;
        cJSON *z = cJSON_CreateArray(), *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "art", "konto"); cJSON_AddStringToObject(o, "id", id); cJSON_AddItemToArray(z, o);
        char *zt = cJSON_PrintUnformatted(z); cJSON_Delete(z);
        cJSON_DeleteItemFromObject(st, "zeilen"); cJSON_AddStringToObject(st, "zeilen", zt); free(zt); ok = true;
    }
    if (ok) { char *t = cJSON_PrintUnformatted(w); FILE *g = fopen(inhalt, "wb"); if (g && t) fputs(t, g); if (g) fclose(g); free(t); }
    cJSON_Delete(w);
    return ok;
}
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:50/22:52): Listen-Zeilen eines Eintrags in der Sicherung ersetzen (zeilen = JSON-Text, NULL = weg) */
static bool zeilen_in_sicherung(const char *inhalt, const char *schl_teil, const char *zeilen)
{
    FILE *f = fopen(inhalt, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return false; }
    size_t r = fread(b, 1, (size_t)n, f); fclose(f); b[r] = 0;
    cJSON *w = cJSON_Parse(b); free(b); if (!w) return false;
    bool ok = false; cJSON *e;
    cJSON_ArrayForEach(e, cJSON_GetObjectItem(w, "eintraege")) {
        const cJSON *s = cJSON_GetObjectItem(e, "schluessel");
        if (!cJSON_IsString(s) || !strstr(s->valuestring, schl_teil)) continue;
        cJSON *st = cJSON_GetArrayItem(cJSON_GetObjectItem(e, "staende"), 0); if (!st) continue;
        cJSON_DeleteItemFromObject(st, "zeilen"); if (zeilen) cJSON_AddStringToObject(st, "zeilen", zeilen); ok = true;
    }
    if (ok) { char *t = cJSON_PrintUnformatted(w); FILE *g = fopen(inhalt, "wb"); if (g && t) fputs(t, g); if (g) fclose(g); free(t); }
    cJSON_Delete(w);
    return ok;
}
static bool datei_hat(const char *p, const char *nadel)
{
    FILE *f = fopen(p, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return false; }
    size_t r = fread(b, 1, (size_t)n, f); fclose(f); b[r] = 0;
    bool ok = strstr(b, nadel) != NULL; free(b); return ok;
}
/* Sonys Zeile einer Aufnahme, wie sdb_als_insert (app/spielstand_db.c) sie schreibt - Spalten gekürzt, Werte im Stil der echten 1.9-Sicherung
 * (test/echt/vorlage_sicherung_1.9: account1 = 1, CAST(X'..' AS TEXT)); konto: Kontoangabe {"art":"konto"} wie seit 26.12.2026, NULL = alte Sicherung */
static char *aufn_zeilen(const char *spalten, const char *werte, const char *konto)
{
    cJSON *z = cJSON_CreateArray(), *o = cJSON_CreateObject(); char sql[800];
    snprintf(sql, sizeof sql, "INSERT INTO tbl_PhotoVideo (%s) VALUES (%s);\nINSERT INTO tbl_ExtraData (\"mrid\",\"type\") VALUES (46,1);\n", spalten, werte);
    cJSON_AddStringToObject(o, "art", "aufnahme"); cJSON_AddStringToObject(o, "db", "/system_data/priv/mms/av_content.db");
    cJSON_AddStringToObject(o, "schluessel", "/av_contents/photo/NPXS40087/CUSA09172/260/x.jxr"); cJSON_AddStringToObject(o, "sql", sql); cJSON_AddItemToArray(z, o);
    if (konto) { cJSON *k = cJSON_CreateObject(); cJSON_AddStringToObject(k, "art", "konto"); cJSON_AddStringToObject(k, "id", konto); cJSON_AddItemToArray(z, k); }
    char *t = cJSON_PrintUnformatted(z); cJSON_Delete(z); return t;
}
/* NEU 2.0 (ka-8): merkt sich, mit welcher Art (samt Konto) in Sonys Liste eingetragen würde */
static char DB_ART[64]; static bool DB_NEIN;
static antwort db_merken(arena *a, const char *art, const char *db, const char *schluessel, const char *sql)
{
    (void)db; (void)schluessel; if (sql) snprintf(DB_ART, sizeof DB_ART, "%s", art);
    antwort r = { 0 }; r.code = DB_NEIN ? 550 : 200; r.text = a_kopie(a, DB_NEIN ? "550 nein" : "200 1"); return r;
}
/* NEU 2.1 (D5): Sonys Aufnahmen-Liste ist erst ab dem LISTE_AB. Lesen da; die einzelne Zeile (BEF_DB_ZEILEN_FRAGE) nennt immer ein Konto */
static int LISTE_N, LISTE_AB; static const char *LISTE_K = "1a1a1a1a";
#define D5_BILD "/av_contents/photo/NPXS40087/CUSA09172/260/20261201_120000_00000001.jpg"
static void d5_liste(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert))
{ char w[80]; snprintf(w, sizeof w, "d=0;s=5;k=%s;t=0", LISTE_K); if (++LISTE_N >= LISTE_AB) zeile(k, D5_BILD, "AUFNAHME", w); }
static antwort d5_db(arena *a, const char *art, const char *db, const char *schluessel, const char *sql)
{
    (void)db; (void)schluessel; antwort r = { 0 }; r.code = 200;
    r.text = a_kopie(a, sql ? "200 1" : !strcmp(art, "aufnahme") ? "200 1\nINSERT INTO tbl_PhotoVideo (\"mrid\",\"account1\",\"account2\") VALUES (46,1,NULL);\n" : "200 0\n"); return r;
}
/* NEU 2.0 (ka-7): ganze Datei lesen (malloc, NULL = Fehler) und die Sicherung auf die Einträge mit schl_teil kürzen */
static char *datei_lesen(const char *p)
{
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; }
    size_t r = fread(b, 1, (size_t)n, f); fclose(f); b[r] = 0; return b;
}
static bool nur_eintraege(const char *inhalt, const char *schl_teil)
{
    char *b = datei_lesen(inhalt); if (!b) return false;
    cJSON *w = cJSON_Parse(b); free(b); if (!w) return false;
    cJSON *ea = cJSON_GetObjectItem(w, "eintraege"); int behalten = 0;
    for (int i = cJSON_GetArraySize(ea) - 1; i >= 0; i--) {
        const cJSON *s = cJSON_GetObjectItem(cJSON_GetArrayItem(ea, i), "schluessel");
        if (cJSON_IsString(s) && strstr(s->valuestring, schl_teil)) behalten++; else cJSON_DeleteItemFromArray(ea, i);
    }
    char *t = cJSON_PrintUnformatted(w); FILE *g = fopen(inhalt, "wb"); if (g && t) fputs(t, g); if (g) fclose(g); free(t);
    cJSON_Delete(w);
    return behalten > 0;
}
/* Prüfung 716 P2-1 / 717 P3-4: Anhalten MITTEN im Eintrag - die Speicherbremse greift, sobald die erste Datei zurück ist (halber Stand) */
static const char *ANHALT_DATEI = NULL;
static const char *SPERR_ORDNER = NULL;   /* Prüfung 748 P3-10: beim Anhalten schreibgeschützt - das Aufräumen kann dort nichts entfernen */
static bool knapp_test(const char **g) { struct stat st; if (ANHALT_DATEI && stat(ANHALT_DATEI, &st) == 0) { if (SPERR_ORDNER) chmod(SPERR_ORDNER, 0555); if (g) *g = "Test"; return true; } return false; }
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
    const char *SP = "/user/home/1a1a1a1a/savedata_prospero/PPSA12345";
    char cmd[900];
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s%s/sdimage' '%s/mnt/usb0' '%s/system' '%s/user/app' '%s/data'", W, W, SP, W, W, W, W);
    if (system(cmd) != 0) { pruefe(false, "Testbaum anlegen"); return 1; }
    schreib(VERB(T, W, SP, "/sdimage/sce_sdmemory"), "Spielstand Version 1");
    schreib(VERB(T, W, SP, "/sdimage/param.sfo"), "PARAM");
    setenv("SICH_OHNE_BESITZER", "1", 1);   /* am PC ohne Verwalterrechte */

    datei_optionen o; memset(&o, 0, sizeof o); o.wurzel = W; o.sortiert = true; o.test_einspielungen = true;
    zugriff *z = zugriff_datei(&o);
    kern *K = kern_neu(z);
    befehl_echt = K->S->z->befehl; K->S->z->befehl = befehl_test;   /* Prüfung 750 Befund 12 */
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

    {   /* 27.12.2026 (B12 nachgeprüft): "Gesichert am ... - mit Backup zurückholbar" in der Löschliste nur für genau den gesicherten Stand */
        const char *SD = VERB(T, W, SP, "/sdimage/sce_sdmemory"); struct stat s0; pruefe(stat(SD, &s0) == 0, "B12 Vorbedingung: Spielstand da");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ablauf_gesichert_am(SCHL) > 0, "B12 gesichert und unverändert: als zurückholbar gemeldet");
        schreib(SD, "Spielstand Version 2 - weitergespielt");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ablauf_gesichert_am(SCHL) == 0, "B12 nach dem Sichern weitergespielt: NICHT als zurückholbar gemeldet (Warnung wie 1.9)");
        schreib(SD, "Spielstand Version 1"); struct timespec ts[2] = { s0.st_atim, { s0.st_mtim.tv_sec + 60, 0 } }; utimensat(AT_FDCWD, SD, ts, 0);
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ablauf_gesichert_am(SCHL) == 0, "B12 gleiche Größe, andere Zeit: ebenso nicht");
        ts[1] = s0.st_mtim; utimensat(AT_FDCWD, SD, ts, 0);
        /* Prüfung 756 (P3): nicht lesbar = kein beruhigender Satz */
        const char *SDO = VERB(T, W, SP, "/sdimage"); struct stat so; pruefe(stat(SDO, &so) == 0 && chmod(SDO, 0) == 0, "B12 Vorbedingung: Ordner des Spielstands gesperrt");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(geteuid() == 0 || ablauf_gesichert_am(SCHL) == 0, "B12 Spielstand gerade nicht lesbar: NICHT als zurückholbar gemeldet");
        chmod(SDO, so.st_mode & 07777);
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ablauf_gesichert_am(SCHL) > 0, "B12 wieder der gesicherte Stand: wieder zurückholbar");
    }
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
    /* NEU 2.1 (F-126, Prüfung 814 P2-2): blendet ein anderes Programm die Spiele nach der Auswahl aus, wird nichts geschrieben - vor dem Lauf und vor jedem Eintrag */
    A.sichtbar = nie_sichtbar; SICHTBAR_BIS = 0; ablauf_wiederherstellen(&A, r, n);
    pruefe(!da(VERB(T, W, SP)) && SICHTBAR_N == 1, "F-126 Zurückholen: ausgeblendet vor dem Lauf - nichts zurückgeholt");
    SICHTBAR_N = 0; SICHTBAR_BIS = 1; ablauf_wiederherstellen(&A, r, n); A.sichtbar = NULL;
    pruefe(!da(VERB(T, W, SP)) && SICHTBAR_N == 2, a_fmt(T, "F-126 Zurückholen: ausgeblendet vor dem ersten Eintrag - nichts zurückgeholt (%d Fragen)", SICHTBAR_N)); K->abbruch = false;   /* macht sonst ablauf_starte */
    n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g); i_sp = -1; for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    for (int i = 0; i < n; i++) r[i].wahl = i == i_sp;
    ablauf_wiederherstellen(&A, r, n);
    char *c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strcmp(c, "Spielstand Version 1"), "Spielstand zurück, Inhalt gleich");
    n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
    for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    pruefe(r[i_sp].zustand == SI_GLEICH && !r[i_sp].wahl, "danach: gleich, nicht angehakt");
    {   /* NEU 2.0 (Untersuchung nicht_installiert 4d, 26.12.2026): das Konto gibt es auf der Konsole nicht mehr (Ordner /user/home/<Kennung> fehlt) -
         * der Spielstand fehlt, ist aber NICHT vorangehakt (kein_konto, die Oberfläche sperrt ihn), die Startseite zählt ihn nicht, und selbst
         * angehakt wird nichts versucht (Sony legt Kontoordner selbst an - vorher scheiterte es mit 550). Gegenprobe: Konto da -> wie bisher. */
        const char *HO = VERB(T, W, "/user/home/1a1a1a1a"), *HW = VERB(T, W, "/user/home/_weg_1a1a1a1a");
        pruefe(rename(HO, HW) == 0, "4d Vorbedingung: Kontoordner beiseite gelegt (Konto gibt es nicht mehr)");
        KONTO_LOG = KONTO_EINTRAG_LOG = 0;
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        pruefe(KONTO_LOG == 1 && KONTO_EINTRAG_LOG == 1, a_fmt(T, "750-2 Protokoll Konto fehlt: eine Zeile je Konto mit Pfad und Antwort 550, eine je Eintrag (Konto %d, Einträge %d)", KONTO_LOG, KONTO_EINTRAG_LOG));
        int i_k = -1; for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_k = i;
        pruefe(i_k >= 0 && r[i_k].zustand == SI_FEHLT && r[i_k].kein_konto && !r[i_k].wahl, "4d Konto fehlt: als fehlend erkannt, kein_konto gesetzt, NICHT vorangehakt");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ub.fehlt == 0, a_fmt(T, "4d Konto fehlt: Startseite zählt den Eintrag nicht als fehlend (fehlt %d)", ub.fehlt));
        {   /* Prüfung 750 Befund 12: antwortet die PS5 beim Kontoordner unklar (nicht 550), gilt das Konto als da - der Eintrag ist wie bisher
             * fehlend und vorangehakt (sicher: Zurückholen scheiterte dann wie früher mit 550 und würde gemeldet), keine Zeile "Konto fehlt" */
            ablauf_rueck *ru = NULL; const char *gu = NULL; KONTO_LOG = KONTO_EINTRAG_LOG = 0;
            STAT_UNKLAR = "/user/home/1a1a1a1a";
            int nu = ablauf_rueck_liste(&A, "/mnt/usb0", &ru, &gu);
            STAT_UNKLAR = NULL;
            int iu = -1; for (int i = 0; i < nu; i++) if (strstr(ru[i].e->schluessel, SP)) iu = i;
            pruefe(iu >= 0 && ru[iu].zustand == SI_FEHLT && !ru[iu].kein_konto && ru[iu].wahl && KONTO_LOG == 0,
                   a_fmt(T, "750-12 unklare Antwort beim Kontoordner = Konto da: fehlt, vorangehakt, kein \"Konto fehlt\" (Zeile %d, Protokoll %d)", iu, KONTO_LOG));
            pruefe(!da(HO), "750-12 dabei kein Kontoordner angelegt (nur gelesen)");
        }
        for (int i = 0; i < n; i++) r[i].wahl = i == i_k;   /* von außen angehakt (die Oberfläche lässt es nicht zu) */
        if (n > 0) ablauf_wiederherstellen(&A, r, n);
        pruefe(i_k >= 0 && !r[i_k].wahl && !da(HO), "4d Konto fehlt, trotzdem angehakt: nicht versucht, kein Kontoordner angelegt");
        pruefe(rename(HW, HO) == 0, "4d: Kontoordner wieder an seinem Platz");
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s'", W, SP); (void)!system(cmd);
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        i_k = -1; for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_k = i;
        pruefe(i_k >= 0 && r[i_k].zustand == SI_FEHLT && !r[i_k].kein_konto && r[i_k].wahl, "4d Gegenprobe Konto da, Spielstand fehlt: fehlt, vorangehakt (wie bisher)");
        ablauf_sicherung_ueberblick(&A, &ub);
        pruefe(ub.fehlt == 1, a_fmt(T, "4d Gegenprobe: Startseite zählt ihn als fehlend (fehlt %d)", ub.fehlt));
        for (int i = 0; i < n; i++) r[i].wahl = i == i_k;
        ablauf_wiederherstellen(&A, r, n);
        c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
        pruefe(c && !strcmp(c, "Spielstand Version 1"), "4d Gegenprobe: Spielstand zurück, Inhalt gleich");
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
    }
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
        /* O4: schon vorher Vorhandenes bleibt beim Anhalten - der Ordner sdimage und eine fremde Datei darin */
        mkdir(VERB(T, W, SP), 0777); mkdir(VERB(T, W, SP, "/sdimage"), 0777); schreib(VERB(T, W, SP, "/sdimage/vorher.txt"), "war schon da");
        n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
        for (int i = 0; i < n; i++) { r[i].wahl = strstr(r[i].e->schluessel, SP) != NULL; if (r[i].wahl) i_sp = i; }
        bool (*knapp_alt)(const char **) = zugriff_speicher_knapp;
        ANHALT_DATEI = VERB(T, W, SP, "/sdimage/param.sfo"); zugriff_speicher_knapp = knapp_test;
        ablauf_wiederherstellen(&A, r, n);
        zugriff_speicher_knapp = knapp_alt; ANHALT_DATEI = NULL; K->abbruch = false;
        pruefe(!da(VERB(T, W, SP, "/sdimage/param.sfo")) && !da(VERB(T, W, SP, "/sdimage/sce_sdmemory")), "Anhalten mitten im Eintrag: ganz oder gar nicht - die schon zurückgeholte erste Datei ist wieder weg (O4, da_Chris86 25.12.2026)");
        pruefe(da(VERB(T, W, SP, "/sdimage/vorher.txt")), "Anhalten mitten im Eintrag: was vorher schon da war, bleibt (Ordner und fremde Datei) (O4)");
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
        {   /* Prüfung 776 P3-3: fehlt der Spielstand-Ordner des Kontos ganz (frisch installierte PS5), ist er nach dem Anhalten wieder weg */
            const char *SO = VERB(T, W, "/user/home/1a1a1a1a/savedata_prospero"), *SW = VERB(T, W, "/user/home/1a1a1a1a/_weg_savedata");
            pruefe(rename(SO, SW) == 0, "776-P3-3 Vorbedingung: Spielstand-Ordner beiseite gelegt");
            n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
            for (int i = 0; i < n; i++) { r[i].wahl = strstr(r[i].e->schluessel, SP) != NULL; if (r[i].wahl) i_sp = i; }
            ANHALT_DATEI = VERB(T, W, SP, "/sdimage/param.sfo"); zugriff_speicher_knapp = knapp_test;
            ablauf_wiederherstellen(&A, r, n);
            zugriff_speicher_knapp = knapp_alt; ANHALT_DATEI = NULL; K->abbruch = false;
            pruefe(!da(SO), "776-P3-3 angehalten: auch der dafür angelegte Spielstand-Ordner ist wieder weg");
            n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
            for (int i = 0; i < n; i++) r[i].wahl = strstr(r[i].e->schluessel, SP) != NULL;
            ablauf_wiederherstellen(&A, r, n);
            pruefe(da(VERB(T, W, SP, "/sdimage/sce_sdmemory")) && !da(merk), "776-P3-3 danach ganz zurückgeholt");
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", SO); (void)!system(cmd);
            pruefe(rename(SW, SO) == 0, "776-P3-3: Spielstand-Ordner wieder an seinem Platz");
        }
        {   /* Prüfung 748 P3-10 (Kein stummer Abbruch): das Aufräumen nach dem Anhalten scheitert (Ordner schreibgeschützt) - jedes liegen
             * gebliebene Teil steht mit Pfad und Grund im Protokoll, die Schlussmeldung verweist darauf */
            snprintf(cmd, sizeof cmd, "rm -rf '%s%s'", W, SP); (void)!system(cmd);
            mkdir(VERB(T, W, SP), 0777); mkdir(VERB(T, W, SP, "/sdimage"), 0777); schreib(VERB(T, W, SP, "/sdimage/vorher.txt"), "war schon da");
            n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);
            for (int i = 0; i < n; i++) { r[i].wahl = strstr(r[i].e->schluessel, SP) != NULL; if (r[i].wahl) i_sp = i; }
            bool (*knapp_alt2)(const char **) = zugriff_speicher_knapp;
            ANHALT_DATEI = VERB(T, W, SP, "/sdimage/param.sfo"); SPERR_ORDNER = VERB(T, W, SP, "/sdimage"); zugriff_speicher_knapp = knapp_test; BLIEB_LOG[0] = 0;
            ablauf_wiederherstellen(&A, r, n);
            zugriff_speicher_knapp = knapp_alt2; ANHALT_DATEI = NULL; K->abbruch = false;
            chmod(SPERR_ORDNER, 0777); SPERR_ORDNER = NULL;
            pruefe(da(VERB(T, W, SP, "/sdimage/param.sfo")), "P3-10 Vorbedingung: die neu angelegte Datei ließ sich beim Aufräumen nicht entfernen (Ordner schreibgeschützt)");
            pruefe(strstr(BLIEB_LOG, "/sdimage/param.sfo (") != NULL && strstr(BLIEB_LOG, ")") != NULL, a_fmt(T, "P3-10: liegen gebliebene Datei mit Pfad und Grund im Protokoll (%s)", BLIEB_LOG));
            pruefe(strstr(LETZT_TEXT, "nicht wieder entfernen") || strstr(LETZT_TEXT, "could not be removed again"), "P3-10: Schlussmeldung nennt es und verweist aufs Protokoll");
            unlink(VERB(T, W, SP, "/sdimage/param.sfo"));
            n = ablauf_rueck_liste(&A, "/mnt/usb0", &r, &g);   /* wieder ganz zurückholen - die folgenden Schritte erwarten den fertigen Stand */
            for (int i = 0; i < n; i++) if (strstr(r[i].e->schluessel, SP)) i_sp = i;
            for (int i = 0; i < n; i++) r[i].wahl = i == i_sp;
            ablauf_wiederherstellen(&A, r, n);
            c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
            pruefe(c && !strcmp(c, "Spielstand Version 1") && !da(merk), "P3-10: danach fertig zurückgeholt, Merkdatei weg");
        }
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
    /* Prüfung 752 ("Schon da + Stand davor"): auf der PS5 liegt der neueste Stand (Version 3, "schon da") - mit "Stand davor" ist das, was auf
     * der PS5 liegt, neuer als der gewählte Stand: Frage "Neueres überschreiben?", bei Abbrechen bleibt Version 3 (1.9 fragte hier nicht) */
    RW_PFAD = SP; RW_MODUS = 1; RW_STAND = 1; WAHL_JA = 0; FRAGEN = 0; RW_ZUSTAND = RW_ZG = -99;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(RW_ZUSTAND == SI_GLEICH && RW_ZG == SI_NEUER && FRAGEN == 1 && c && !strcmp(c, "Spielstand Version 3"),
           a_fmt(T, "752 Stand davor über dem neuesten Stand: zum gewählten Stand neuer, Frage Neueres überschreiben, bei Abbrechen bleibt Version 3 (Zustand %d/%d, Fragen %d, %s)", RW_ZUSTAND, RW_ZG, FRAGEN, c ? c : "-"));
    /* NEU 23.12.2026 (Herz-und-Nieren-Test 1.9): Spielstand "Stand davor" - in der Sicherung liegen Version 2 und 3, zurück kommt Version 2 */
    RW_PFAD = SP; RW_MODUS = 1; RW_STAND = 1; WAHL_JA = 1; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strncmp(c, "Spielstand Version 2", 20), a_fmt(T, "Stand davor gewählt: Version 2 zurück (%s)", c ? c : "-"));
    RW_STAND = 0; RW_MODUS = 1; FRAGEN = 0;
    ablauf_selbst_zurueck(&A);
    c = lies(VERB(T, W, SP, "/sdimage/sce_sdmemory"));
    pruefe(c && !strcmp(c, "Spielstand Version 3"), a_fmt(T, "danach neuester Stand gewählt: Version 3 zurück (%s)", c ? c : "-"));
    {   /* NEU 2.0 (28.12.2026, .43 DRIVECLUB offen im Hintergrund): Spielstand kommt zurück, sein Spiel ist noch offen - fragen, schließen, sonst nichts */
        const char *SF = VERB(T, W, SP, "/sdimage/sce_sdmemory"); int (*zu_alt)(const char *) = K->titel_zu;
        zugriff_titel_offen = t_titel_offen; K->titel_zu = t_titel_zu;
        remove(SF); snprintf(OFFEN, sizeof OFFEN, "PPSA12345"); ZU_LISTE[0] = 0; ZU_GEHT = 1; WAHL_JA = 0; FRAGEN = 0;
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 1 && !ZU_LISTE[0] && !da(SF), a_fmt(T, "Spiel offen, Abbrechen: gefragt (%d), nicht geschlossen, nichts zurückgeholt", FRAGEN));
        ZU_GEHT = 0; WAHL_JA = 1; FRAGEN = 0; LETZT_KOPF = "";
        ablauf_selbst_zurueck(&A);
        pruefe(!strcmp(ZU_LISTE, "PPSA12345") && !da(SF) && strstr(LETZT_KOPF, "Spiel ist noch offen"), a_fmt(T, "Spiel lässt sich nicht schließen: nichts zurückgeholt, Meldung \"%s\"", LETZT_KOPF));
        UNKLAR_DANACH = 1; ZU_LISTE[0] = 0; FRAGEN = 0; JA_BIS = 1;   /* Schließen: ja, danach die Frage "Ist das Spiel geschlossen?": nein */
        ablauf_selbst_zurueck(&A); UNKLAR_DANACH = 0; JA_BIS = 0;
        pruefe(!strcmp(ZU_LISTE, "PPSA12345") && !da(SF) && FRAGEN == 2, a_fmt(T, "nach dem Schließen nicht feststellbar: noch einmal gefragt (%d Fragen), bei Abbrechen nichts zurückgeholt", FRAGEN));
        UNKLAR_IMMER = 1; WAHL_JA = 0; FRAGEN = 0; ZU_LISTE[0] = 0;
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 1 && !ZU_LISTE[0] && !da(SF), a_fmt(T, "768 P2-1 Programmliste nicht lesbar: gefragt (%d), bei Abbrechen nichts zurückgeholt", FRAGEN));
        WAHL_JA = 1; FRAGEN = 0;
        ablauf_selbst_zurueck(&A); UNKLAR_IMMER = 0;
        pruefe(FRAGEN == 1 && da(SF), a_fmt(T, "768 P2-1 Programmliste nicht lesbar, Nutzer hat das Spiel selbst geschlossen: zurückgeholt (%d Fragen)", FRAGEN));
        remove(SF); ZU_GEHT = 1; EINGEHAENGT = 1; ZU_LISTE[0] = 0; FRAGEN = 0; JA_BIS = 1; int (*lf_alt)(const char *) = zugriff_titel_laeuft; zugriff_titel_laeuft = t_titel_laeuft;
        void (*warte_alt)(void *, int) = K->warte; K->warte = t_warte; WARTE_N = 0; TA = &A; TK = K;
        ablauf_selbst_zurueck(&A);
        pruefe(!strcmp(ZU_LISTE, "PPSA12345") && !da(SF) && FRAGEN == 2, a_fmt(T, "768 P2-1 geschlossen, aber noch eingehängt: gefragt (%d Fragen), bei Abbrechen nichts zurückgeholt", FRAGEN));
        WAHL_JA = 0; JA_BIS = 0; FRAGEN = 0; ZU_LISTE[0] = 0;   /* zweiter Versuch: das Programm ist weg, der Bereich hängt noch */
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 1 && !ZU_LISTE[0] && !da(SF), a_fmt(T, "769 P2-1 zweiter Versuch, Spielbereich hängt noch: wieder gefragt (%d), nichts zurückgeholt", FRAGEN));
        EINGEHAENGT = -1; FRAGEN = 0;
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 1 && !da(SF), a_fmt(T, "769 P3-1 Spielbereich nicht feststellbar: gefragt (%d), nichts zurückgeholt", FRAGEN));
        EINGEHAENGT = 1; WAHL_JA = 1; FRAGEN = 0;
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 1 && da(SF), a_fmt(T, "769 Spielbereich hängt fest, Nutzer will trotzdem: zurückgeholt, niemand ist ausgesperrt (%d)", FRAGEN));
        remove(SF);
        LOEST_NACH = 3; WARTE_N = 0; WAHL_JA = 0; FRAGEN = 0;   /* Prüfung 770 P3-4 */
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 0 && WARTE_N == 3 && WARTET_SICHTBAR && !A.spiel_wartet && !A.abbrechbar && da(SF), a_fmt(T, "770 P3-4 Spielbereich löst sich nach 3 s: ohne Frage weiter, Warten war sichtbar und abbrechbar (%d s, %d Fragen)", WARTE_N, FRAGEN));
        remove(SF); LOEST_NACH = 0; STOPP_NACH = 2; WARTE_N = 0; WAHL_JA = 1; FRAGEN = 0;
        ablauf_selbst_zurueck(&A); STOPP_NACH = 0; K->abbruch = false;   /* macht sonst ablauf_starte */
        pruefe(FRAGEN == 0 && WARTE_N == 2 && !A.spiel_wartet && !A.abbrechbar && !da(SF), a_fmt(T, "770 P3-4 Abbrechen während des Wartens: nichts zurückgeholt (%d s)", WARTE_N));
        K->warte = warte_alt;
        EINGEHAENGT = 0; zugriff_titel_laeuft = lf_alt; snprintf(OFFEN, sizeof OFFEN, "PPSA12345");
        ZU_GEHT = 1; FRAGEN = 0; LETZT_KOPF = "";
        ablauf_selbst_zurueck(&A);
        c = lies(SF);
        pruefe(FRAGEN == 1 && !OFFEN[0] && c && !strcmp(c, "Spielstand Version 3"), a_fmt(T, "Spiel geschlossen: Spielstand zurück (%s, Meldung \"%s\")", c ? c : "-", LETZT_KOPF));
        snprintf(OFFEN, sizeof OFFEN, "PPSA99999"); FRAGEN = 0; remove(SF);
        ablauf_selbst_zurueck(&A);
        pruefe(FRAGEN == 0 && da(SF) && OFFEN[0], "ein anderes offenes Spiel: keine Frage, bleibt offen");
        OFFEN[0] = 0; zugriff_titel_offen = NULL; K->titel_zu = zu_alt;
    }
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

    /* NEU 1.9 (da_Chris86 19.12.2026: Zurückholen muss ergänzen, nicht ersetzen): PS4-Trophäen - zwei Spiele sichern,
     * alles löschen (wie nach "Alles bereinigen"), erst EIN Spiel zurückholen (Sonys Liste legt Cleanup an, 2.1 F-116), später das zweite dazu - die
     * Liste von heute wird dabei nie durch eine andere ersetzt, das erste Spiel bleibt. Die Rechnung dahinter prüft test_trophaeen.c */
    {
        const char *H = "/user/home/1a1a1a1a/trophy/data", *C = "/user/trophy/conf";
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
            pruefe(in && !strstr(in, "trophy/data/NPWR") && !strstr(in, "trophy/data/sce_trop") && strstr(LETZT_TEXT, "PS4-Trophäen erst nach einem Update") != NULL,
                   "ungeprüfte Firmware: PS4-Trophäen-Fortschritt nicht gesichert, Meldung nennt den Grund");
            A.fw_ungeprueft = false;
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", O); (void)!system(cmd);
        }
        if (geteuid() != 0) {   /* Prüfung 781 P3-1: Ordner schon da, nichts ließ sich sichern - Firmware und Modell allein legen keine Inhaltsliste an */
            char fv[16]; snprintf(fv, sizeof fv, "%s", A.firmware); snprintf(A.firmware, sizeof A.firmware, "14.42");   /* nur der Eintrag für die Liste, nicht ablauf_firmware: das sperrt die PS4-Trophäen */
            bool *wv = a_hole(T, sizeof(bool) * (size_t)(K->Funde.n + 1)); int gew = 0;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; wv[i] = f->SiWahl; f->SiWahl = f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], "/user/trophy/conf/NPWR00001_00") != NULL; gew += f->SiWahl; }   /* die Liste allein: der Fortschritt nähme sie und den Gesamtzähler mit (F-113) */
            snprintf(cmd, sizeof cmd, "mkdir -p '%s/staende' && chmod 000 '%s%s/NPWR00001_00'", O, W, C); (void)!system(cmd);
            LETZT_KOPF = "";
            ablauf_sichern(&A, false, true);
            snprintf(cmd, sizeof cmd, "chmod 755 '%s%s/NPWR00001_00'", W, C); (void)!system(cmd);
            pruefe(gew == 1 && strstr(LETZT_KOPF, "Sicherung mit Fehlern") && !da(VERB(T, O, "/inhalt.json")), a_fmt(T, "781 P3-1: erste Sicherung ohne Kopierbares schreibt keine leere Inhaltsliste (%s)", LETZT_KOPF));
            snprintf(A.firmware, sizeof A.firmware, "%s", fv);
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->SiWahl = wv[i];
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
        pruefe(zaehler == 0, "der Gesamtzähler liegt nicht in der Sicherung (F-116)");
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        pruefe(da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), "erstes Zurückholen: nur Spiel 1 zurück");
        char *c2 = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
        pruefe(c2 && !strcmp(c2, "LISTE NEU") && !strcmp(LETZT_KOPF, "Zurückgeholt"), "fehlender Gesamtzähler: Cleanup hat ihn angelegt, ohne Fehler");
        pruefe(NEUSTART_FRAGEN > 0 && strstr(LETZT_TEXT, "bald neu") != NULL, "Zurückholen fertig: Frage Neustart, Später zeigt die Zusammenfassung mit Hinweis (20.12.2026)");
        sleep(1);
        schreib(VERB(T, W, H, "/sce_trop/trophy.img"), "LISTE VON HEUTE");   /* die PS5 hat die Liste seitdem geändert */
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00002") != NULL;
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        c2 = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
        pruefe(c2 && !strcmp(c2, "LISTE VON HEUTE"), "zweites Zurückholen: der Gesamtzähler von heute bleibt (nie durch einen anderen ersetzt)");
        pruefe(da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")) && !strcmp(LETZT_KOPF, "Zurückgeholt"),
               "zweites Zurückholen: Spiel 2 dazu, Spiel 1 bleibt - ergänzt, nicht ersetzt");
        /* NEU 2.1 (F-100, da_Chris86 1.1.2027: "lass doch einfach den Nutzer ... wiederherstellen mit den Trophäen, was sie wollen"): was angehakt ist, kommt zurück - auch wenn
         * das Spiel seine Trophäen inzwischen neu angelegt hat. Ohne Haken bleibt alles, wie es ist */
        sleep(1);
        schreib(VERB(T, W, H, "/NPWR00001_00/trophy.img"), "SPIEL 1 WEITER GESPIELT");
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
        #define ZU1 ({ int z_ = -9; for (int i = 0; i < n2; i++) if (strstr(r2[i].e->schluessel, "/trophy/data/NPWR00001")) z_ = r2[i].zustand; z_; })
        pruefe(ZU1 == SI_NEUER, a_fmt(T, "F-100 anders erspielter Fortschritt auf der PS5 heißt wie bei Spielständen neuer (%d)", ZU1));
        {   ablauf_rueck *ro = NULL; int no = ablauf_rueck_liste(&A, "/mnt/usb0", &ro, &g2); for (int i = 0; i < no; i++) ro[i].wahl = strstr(ro[i].e->schluessel, "NPWR00002") != NULL; ablauf_wiederherstellen(&A, ro, no);
            c2 = lies(VERB(T, W, H, "/NPWR00001_00/trophy.img")); pruefe(c2 && !strcmp(c2, "SPIEL 1 WEITER GESPIELT"), "F-100 nicht angehakt: bleibt unberührt"); }
        { char *u = lies(VERB(T, W, H, "/NPWR00002_00/trophy.img")); pruefe(u && !strcmp(u, "SPIEL 2") && strstr(LETZT_TEXT, "schon da"), a_fmt(T, "F-100 genau Gleiches wird nicht noch einmal geschrieben - Meldung: war schon da (%s)", LETZT_TEXT)); }
        pruefe(!strstr(LETZT_TEXT, " 1 waren schon da"), a_fmt(T, "NEU 2.0 (.43): Schlussmeldung mit Einzahl/Mehrzahl, nie 1 waren (%s)", LETZT_TEXT));
        setenv("PS4TR", "belegt", 1); for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
        ablauf_wiederherstellen(&A, r2, n2); c2 = lies(VERB(T, W, H, "/NPWR00001_00/trophy.img")); pruefe(c2 && !strcmp(c2, "SPIEL 1 WEITER GESPIELT") && strstr(LETZT_KOPF, "geöffnet"), "F-100 Trophäen gerade geöffnet: nichts ersetzt, Meldung");
        setenv("PS4TR", "ok", 1); struct stat i1, i2; stat(VERB(T, W, H, "/NPWR00001_00/trophy.img"), &i1); int fdo = open(VERB(T, W, H, "/NPWR00001_00/trophy.img"), O_RDONLY); char alt_i[40] = "";   /* die alte Datei offen halten: sie darf sich nicht ändern */
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
        LETZT_KOPF = ""; ablauf_wiederherstellen(&A, r2, n2);
        c2 = lies(VERB(T, W, H, "/NPWR00001_00/trophy.img")); stat(VERB(T, W, H, "/NPWR00001_00/trophy.img"), &i2); (void)!read(fdo, alt_i, sizeof alt_i - 1); close(fdo);
        pruefe(c2 && !strcmp(c2, "SPIEL 1") && !strcmp(LETZT_KOPF, "Zurückgeholt"), a_fmt(T, "F-100 angehakt: der gesicherte Fortschritt ist zurück (%s: %s)", LETZT_KOPF, LETZT_TEXT));
        pruefe(i1.st_ino != i2.st_ino && !strcmp(alt_i, "SPIEL 1 WEITER GESPIELT"), "F-100 die Datei wird ersetzt, nicht überschrieben");
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); pruefe(ZU1 == SI_GLEICH, a_fmt(T, "F-100 danach: schon da (%d)", ZU1));
        sleep(1); schreib(VERB(T, W, H, "/NPWR00001_00/trophy.img"), "SPIEL 1 WEITER GESPIELT");
        /* NEU 2.1 (Prüfung 801 P2): Sonys Liste nimmt das Spiel nicht an (z. B. ihre Zähler passen nicht) - der Fortschritt darf nicht ohne Eintrag liegen bleiben: ganz oder gar
         * nicht. Mit eigener Sicherung: der Eintrag hat hier seine echte Länge (0x110 Byte), sonst nimmt ihn das Sichern gar nicht erst auf */
        {   static char hx[2 * 0x110 + 1]; memset(hx, '0', sizeof hx - 1); snprintf(cmd, sizeof cmd, "%s.beiseite", O); const char *OA = a_kopie(T, cmd);
            pruefe(rename(O, OA) == 0, "801 P2 Vorbedingung: bisherige Sicherung beiseite gelegt"); setenv("PS4TR", "ok", 1); setenv("PS4TR_EINTRAG", hx, 1); ablauf_sichern(&A, false, false);
            const char *N1 = VERB(T, W, H, "/NPWR00001_00/trophy.img"), *N2 = VERB(T, W, H, "/NPWR00002_00"), *N2B = VERB(T, N2, "/trophy.img");
            #define NUR(x) do { n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, x) != NULL; LETZT_KOPF = ""; ablauf_wiederherstellen(&A, r2, n2); } while (0)
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", N2); (void)!system(cmd); setenv("PS4TR", "ablehnen", 1); NUR("/trophy/data/NPWR00002"); c2 = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
            pruefe(!da(N2B) && !da(N2) && c2 && !strcmp(c2, "LISTE VON HEUTE") && !strcmp(LETZT_KOPF, "Zurückgeholt, mit Fehlern"), a_fmt(T, "801 P2 Sonys Liste lehnt ab: Fortschritt wieder weg, Liste unberührt, als Fehler gemeldet (%s)", LETZT_KOPF));
            sleep(1); schreib(N1, "SPIEL 1 NOCH WEITER"); n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); pruefe(ZU1 == SI_GLEICH, a_fmt(T, "F-100 die PS5 hat das Abbild neu geschrieben, erspielt ist dasselbe: schon da, nicht neuer (%d)", ZU1));
            setenv("PS4TR", "ok", 1); { char hy[sizeof hx]; memcpy(hy, hx, sizeof hy); hy[2 * 0x87 + 1] = '7'; setenv("PS4TR_EINTRAG", hy, 1); n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); pruefe(ZU1 == SI_NEUER, a_fmt(T, "820 P3-1: gleich viele Trophäen, aber neu angelegter Fortschritt: nicht \"schon da\" (%d)", ZU1)); }
            setenv("PS4TR", "ok", 1); { char hy[sizeof hx]; memcpy(hy, hx, sizeof hy); hy[2 * 0xBF + 1] = '3'; setenv("PS4TR_EINTRAG", hy, 1); n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); pruefe(ZU1 == SI_NEUER, a_fmt(T, "F-100 Gegenprobe: andere Trophäen erspielt - neuer (%d)", ZU1)); setenv("PS4TR_EINTRAG", hx, 1); }
            setenv("PS4TR", "fehler", 1); NUR("/trophy/data/NPWR00001"); c2 = lies(N1); pruefe(c2 && !strcmp(c2, "SPIEL 1 NOCH WEITER") && strstr(LETZT_TEXT, "nicht in Sonys Liste eintragbar"), a_fmt(T, "F-100 Sonys Spiele-Liste nicht änderbar: vorhandener Fortschritt bleibt, mit Grund (%s)", LETZT_TEXT));
            setenv("PS4TR", "ok", 1); NUR("/trophy/data/NPWR00001"); c2 = lies(N1); pruefe(c2 && !strcmp(c2, "SPIEL 1 WEITER GESPIELT") && !strcmp(LETZT_KOPF, "Zurückgeholt"), a_fmt(T, "F-100 Liste lesbar: der gesicherte Stand ersetzt den heutigen (%s)", LETZT_KOPF));
            setenv("PS4TR", "ok", 1); NUR("/trophy/data/NPWR00002"); pruefe(da(N2B) && !strcmp(LETZT_KOPF, "Zurückgeholt"), a_fmt(T, "801 P2 Gegenprobe: nimmt die Liste es an, kommt der Fortschritt zurück (%s)", LETZT_KOPF));
            #undef NUR
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", O); (void)!system(cmd); pruefe(rename(OA, O) == 0, "801 P2 bisherige Sicherung wieder da"); setenv("PS4TR_EINTRAG", "0300", 1); }
        /* Prüfung 699 P1: Trophäen gerade geöffnet - es wird gar nichts zurückgeholt */
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s'/NPWR*", W, H, W, H); (void)!system(cmd);
        setenv("PS4TR", "belegt", 1);
        n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
        for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR0000") != NULL;
        LETZT_KOPF = "";
        ablauf_wiederherstellen(&A, r2, n2);
        pruefe(strstr(LETZT_KOPF, "geöffnet") && !da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/sce_trop/trophy.img")), "Trophäen geöffnet: nichts zurückgeholt, Meldung");
        {   /* Prüfung 815 P3: mitten im Zurückholen blendet ein anderes Programm die Spiele aus - was schon zurück ist, bleibt, der Rest wird nicht angefasst */
            setenv("PS4TR", "ok", 1);
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); int nw = 0;
            for (int i = 0; i < n2; i++) if ((r2[i].wahl = strstr(r2[i].e->schluessel, "/trophy/data/NPWR0000") != NULL)) nw++;
            A.sichtbar = nie_sichtbar; SICHTBAR_N = 0; SICHTBAR_BIS = 2; ablauf_wiederherstellen(&A, r2, n2); A.sichtbar = NULL; K->abbruch = false;
            bool d1 = da(VERB(T, W, H, "/NPWR00001_00/trophy.img")), d2 = da(VERB(T, W, H, "/NPWR00002_00/trophy.img"));
            pruefe(nw >= 2 && d1 != d2 && SICHTBAR_N == 3, a_fmt(T, "F-126 Zurückholen: mittendrin ausgeblendet - der erste Eintrag ist zurück, danach hört es auf (%d gewählt, %d/%d da, %d Fragen)", nw, d1, d2, SICHTBAR_N));
            snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s'/NPWR*", W, H, W, H); (void)!system(cmd);
        }
        {   /* Prüfung 750 Befund 1: das Konto gibt es nicht mehr - der PS4-Fortschritt dieses Kontos bleibt ungewählt, auch wenn die PS5
             * für eine Trophäen-Datei darunter unklar antwortet und ein Spiel von außen angehakt ist */
            const char *HO = VERB(T, W, "/user/home/1a1a1a1a"), *HW = VERB(T, W, "/user/home/_weg_1a1a1a1a");
            setenv("PS4TR", "ok", 1);
            pruefe(rename(HO, HW) == 0, "750-1 Vorbedingung: Kontoordner beiseite gelegt");
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            int iz = -1; for (int i = 0; i < n2; i++) if (strstr(r2[i].e->schluessel, "/trophy/data/NPWR00001")) iz = i;
            pruefe(iz >= 0 && r2[iz].kein_konto && !r2[iz].wahl, "750-1 PS4-Fortschritt des fehlenden Kontos: kein_konto, nicht angehakt");
            for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/trophy/data/NPWR00001") != NULL;   /* Fortschritt des Kontos von außen angehakt (die Oberfläche lässt es nicht zu) */
            STAT_UNKLAR = "/user/home/1a1a1a1a/trophy/data/NPWR00001_00/trophy.img"; LETZT_KOPF = "";
            ablauf_wiederherstellen(&A, r2, n2);
            STAT_UNKLAR = NULL;
            bool eins = false; for (int i = 0; i < n2; i++) if (r2[i].wahl) eins = true;
            pruefe(iz >= 0 && !r2[iz].wahl && !eins && !da(HO) && strstr(LETZT_KOPF, "Nichts gewählt") != NULL,
                   a_fmt(T, "750-1 er bleibt nach dem Vorbereiten ungewählt, nichts versucht, kein Kontoordner angelegt (Meldung: %s)", LETZT_KOPF));
            pruefe(rename(HW, HO) == 0, "750-1: Kontoordner wieder an seinem Platz");
        }
        {   /* E-2912-02 (da_Chris86 29.12.2026 16:35: "wieso muss ich erst ein Spiel starten, wenn ja auf der Sicherung alles da ist?"): Sonys Ordner für
             * Trophäen und Spielstände gibt es auf einer frisch installierten PS5 noch nicht - PS5 Cleanup legt sie wie Sony an (Rechte 0770 bzw.
             * 0700), alles kommt zurück. Bis dahin (rf-1 vom 26.12.) waren die PS4-Listen gesperrt. Ein fehlendes Konto wird weiter nie angelegt. */
            const char *TR = VERB(T, W, "/user/trophy"), *TRW = VERB(T, W, "/user/_weg_trophy"), *HT = VERB(T, W, "/user/home/1a1a1a1a/trophy"), *HTW = VERB(T, W, "/user/home/1a1a1a1a/_weg_trophy");
            setenv("PS4TR", "ok", 1); struct stat s1, s2, s3, s4; mode_t um = umask(077);
            pruefe(rename(TR, TRW) == 0 && rename(HT, HTW) == 0, "rf-1 Vorbedingung: /user/trophy und trophy im Konto beiseite gelegt");
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            int lk = 0, lg = 0;
            for (int i = 0; i < n2; i++) if (strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR0000")) { lk++; if (r2[i].zustand == SI_FEHLT && !r2[i].kein_konto && r2[i].wahl) lg++; }
            pruefe(lk == 2 && lg == 2, a_fmt(T, "rf-1 Ordner fehlt: beide PS4-Listen angehakt, nicht gesperrt (Listen %d, angehakt %d)", lk, lg));
            for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR0000") != NULL && !strstr(r2[i].e->schluessel, "sce_trop");
            LETZT_KOPF = LETZT_TEXT = "";
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(da(VERB(T, TR, "/conf/NPWR00001_00/TROPHY.TRP")) && da(VERB(T, TR, "/conf/NPWR00002_00/TROPHY.TRP")) && da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")) && strstr(LETZT_KOPF, "Zurückgeholt"),
                   a_fmt(T, "rf-1 Listen und Fortschritt beider Spiele zurück, fehlende Ordner angelegt (%s: %s)", LETZT_KOPF, LETZT_TEXT));
            pruefe(!stat(TR, &s1) && !stat(VERB(T, TR, "/conf"), &s2) && !stat(HT, &s3) && !stat(VERB(T, HT, "/data"), &s4) && (s1.st_mode & 07777) == 0770 && (s2.st_mode & 07777) == 0770 && (s3.st_mode & 07777) == 0770 && (s4.st_mode & 07777) == 0770,
                   "rf-1 angelegte Ordner mit Sonys Rechten 0770 (trophy, conf, trophy und data im Konto)");
            umask(um);
            snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", TR, HT); (void)!system(cmd);
            {   /* rf-2: das Konto selbst fehlt, die Konsole antwortet darauf unklar (sonst ist die Zeile gesperrt) - nie anlegen, kurzer Grund in der Schlussmeldung */
                const char *HO = VERB(T, W, "/user/home/1a1a1a1a"), *HW = VERB(T, W, "/user/home/_weg_1a1a1a1a");
                pruefe(rename(HO, HW) == 0, "rf-2 Vorbedingung: Kontoordner beiseite gelegt");
                STAT_UNKLAR = "/user/home/1a1a1a1a";
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00001") != NULL;
                LETZT_KOPF = LETZT_TEXT = "";
                ablauf_wiederherstellen(&A, r2, n2);
                STAT_UNKLAR = NULL;
                pruefe(strstr(LETZT_TEXT, " – Ordner fehlt auf dieser PS5") != NULL && !strstr(LETZT_TEXT, " – siehe Protokoll") && !da(HO),
                       a_fmt(T, "rf-2 Konto fehlt: kein Kontoordner angelegt, Schlussmeldung nennt den kurzen Grund (%s)", LETZT_TEXT));
                pruefe(rename(HW, HO) == 0, "rf-2: Kontoordner wieder an seinem Platz");
            }
            snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", TR, HT); (void)!system(cmd);
            pruefe(rename(TRW, TR) == 0 && rename(HTW, HT) == 0, "rf-1: Trophäen-Ordner wieder an ihrem Platz");
        }
        {   /* NEU 2.0 (.43, Paket-Regel aus dem Befund): eine PS4-Liste allein - ohne Fortschritt (weder angehakt noch auf der PS5) kommt sie nicht
             * zurück; Gegenprobe zusammen mit dem Fortschritt */
            const char *L2 = VERB(T, W, C, "/NPWR00002_00");
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", L2); (void)!system(cmd);
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
            LETZT_KOPF = "";
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(!da(L2), a_fmt(T, "rf-3 PS4-Liste allein (Fortschritt weder dabei noch da): nicht zurückgeholt (%s)", LETZT_KOPF));
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "NPWR00002") != NULL;
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(da(VERB(T, L2, "/TROPHY.TRP")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), "rf-3 Gegenprobe Liste mit Fortschritt: beide zurück");
            snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s'/NPWR*", W, H, W, H); (void)!system(cmd);   /* wieder wie vor rf-3 */
            /* li-1 (da_Chris86 28.12.2026 18:35, .43 DRIVECLUB "Trophäen-Liste 2"): die Liste liegt schon genau so auf der PS5, Fortschritt gibt es
             * keinen - "war schon da", nicht "nicht zurückgeholt ... nur zusammen mit dem Trophäen-Fortschritt" */
            RW_PFAD = "/user/trophy/conf/NPWR00002"; RW_MODUS = 1; WAHL_JA = 1; LETZT_KOPF = ""; LETZT_TEXT = "";
            ablauf_selbst_zurueck(&A);   /* der Weg der Oberfläche: mit dem Vorbereiten vor der Liste */
            {   /* fw-1 (28.12.2026): Firmware, auf der PS4-Trophäen noch nie geprüft sind - Fortschritt bleibt in der Sicherung, mit Grund */
                char *t4 = strdup(LETZT_TEXT);
                RW_PFAD = "NPWR00001"; K->PS4TR_GESPERRT = true; LETZT_TEXT = "";
                ablauf_selbst_zurueck(&A); K->PS4TR_GESPERRT = false; RW_PFAD = ""; WAHL_JA = 0;
                pruefe(!da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && !da(VERB(T, W, H, "/sce_trop/trophy.img")) && strstr(LETZT_TEXT, "Firmware noch nicht geprüft"), a_fmt(T, "fw-1 PS4-Trophäen auf ungeprüfter Firmware: nichts zurück, Grund genannt (%s)", LETZT_TEXT));
                LETZT_TEXT = a_kopie(T, t4); free(t4);
            }
            pruefe(da(VERB(T, L2, "/TROPHY.TRP")) && strstr(LETZT_TEXT, "1 war schon da") && !strstr(LETZT_TEXT, "Nicht zurückgeholt"), a_fmt(T, "li-1 PS4-Liste liegt schon genau so da: \"%s\"", LETZT_TEXT));
            {   /* li-2 (.43 28.12.2026 19:55, DRIVECLUB "Trophäen-Liste 2"): Liste eines installierten Spiels, zu der es nie Fortschritt gab - einzeln gelöscht,
                 * kommt sie auch einzeln zurück; Fortschritt entsteht dabei keiner. Gegenprobe ohne das Spiel ist rf-3 */
                mtab alt = K->NPWR_KACHEL; K->NPWR_KACHEL = mt_neu(true); mt_setze(T, &K->NPWR_KACHEL, "NPWR00002_00", (void *)"CUSA00002");
                snprintf(cmd, sizeof cmd, "rm -rf '%s'", L2); (void)!system(cmd);
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                LETZT_KOPF = ""; ablauf_wiederherstellen(&A, r2, n2); K->NPWR_KACHEL = alt;
                pruefe(da(VERB(T, L2, "/TROPHY.TRP")) && !da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), a_fmt(T, "li-2 PS4-Liste eines installierten Spiels kommt ohne Fortschritt zurück (%s)", LETZT_KOPF));
                /* li-3 (Durchsicht 29.12.2026): dasselbe gleich nach dem Start, ohne Nachschauen - die Zuordnung kommt aus npbind.dat des installierten Spiels;
                 * ist es offen, wird es bemerkt und mit Namen genannt. Nennen zwei Spiele dieselbe Liste, zählt auch das zweite */
                const char *SM = VERB(T, W, "/system_data/priv/appmeta/CUSA00002"), *SM3 = VERB(T, W, "/system_data/priv/appmeta/CUSA00003");
                alt = K->NPWR_KACHEL; K->NPWR_KACHEL = mt_neu(true);
                snprintf(cmd, sizeof cmd, "rm -rf '%s'; mkdir -p '%s' '%s'", L2, SM, SM3); (void)!system(cmd);
                schreib(VERB(T, SM3, "/npbind.dat"), "xxNPWR00002_00yy"); schreib(VERB(T, SM3, "/param.json"), "{\"titleId\":\"CUSA00003\",\"localizedParameters\":{\"defaultLanguage\":\"en-US\",\"en-US\":{\"titleName\":\"Testspiel Drei\"}}}");
                schreib(VERB(T, SM, "/npbind.dat"), "xxNPWR00002_00yy"); schreib(VERB(T, SM, "/param.json"), "{\"titleId\":\"CUSA00002\",\"localizedParameters\":{\"defaultLanguage\":\"en-US\",\"en-US\":{\"titleName\":\"Testspiel Zwei\"}}}");
                /* dazu eine App ohne npbind.dat und eine mit leerer: beides ist kein Lesefehler, es darf deshalb nicht gefragt werden (Prüfung 772 P3-3/P3-5) */
                const char *SM4 = VERB(T, W, "/system_data/priv/appmeta/CUSA00004"), *SM5 = VERB(T, W, "/system_data/priv/appmeta/CUSA00005");
                snprintf(cmd, sizeof cmd, "mkdir -p '%s' '%s/trophy'", SM4, SM5); (void)!system(cmd);
                schreib(VERB(T, SM4, "/param.json"), "{\"titleId\":\"CUSA00004\"}"); schreib(VERB(T, SM5, "/trophy/npbind.dat"), "");
                int (*zu_alt)(const char *) = K->titel_zu; zugriff_titel_offen = t_titel_offen; K->titel_zu = t_titel_zu;
                snprintf(OFFEN, sizeof OFFEN, "CUSA00003"); ZU_LISTE[0] = 0; ZU_GEHT = 0; WAHL_JA = 1;
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                LETZT_KOPF = LETZT_TEXT = ""; ablauf_wiederherstellen(&A, r2, n2);
                pruefe(!strcmp(ZU_LISTE, "CUSA00003") && !da(L2) && strstr(LETZT_TEXT, "Testspiel Drei"), a_fmt(T, "li-3 ohne Nachschauen: offenes Spiel der Trophäen bemerkt und genannt, nichts zurückgeholt (%s / %s)", LETZT_KOPF, LETZT_TEXT));
                ZU_GEHT = 1;
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                LETZT_KOPF = ""; FRAGEN = 0; ablauf_wiederherstellen(&A, r2, n2);
                pruefe(FRAGEN == 1, a_fmt(T, "li-3 gefragt wird nur wegen des offenen Spiels, nicht wegen der App ohne oder mit leerer npbind.dat (%d)", FRAGEN));
                pruefe(!OFFEN[0] && da(VERB(T, L2, "/TROPHY.TRP")) && !da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), a_fmt(T, "li-3 danach geschlossen: Liste kommt auch ohne Nachschauen zurück (%s)", LETZT_KOPF));
                {   /* li-5 (Prüfung 776 P2-1): Nachschauen mitten in der Zuordnung abgebrochen - eine halbe Zuordnung gilt nicht als ganze */
                    mtab ka = K->NPWR_KACHEL, al = K->NPWR_ALLE; bool vo = K->NPWR_VOLL;
                    K->NPWR_KACHEL = mt_neu(true); mt_setze(K->a, &K->NPWR_KACHEL, "NPWR00077_00", (void *)"CUSA00077"); K->NPWR_ALLE = mt_neu(true); K->NPWR_VOLL = false;
                    pruefe(kern_npwr_ohne_suche(K) && mt_hat(&K->NPWR_ALLE, "NPWR00002_00"), "li-5 halbe Zuordnung nach einem Abbruch: neu gelesen, das Spiel wird gefunden");
                    K->NPWR_KACHEL = ka; K->NPWR_ALLE = al; K->NPWR_VOLL = vo;
                }
                if (geteuid() != 0) {   /* li-4 (Prüfung 770 P3-1): die Zuordnung ist nicht lesbar - dann fragen, nicht still weitermachen */
                    const char *SMO = VERB(T, W, "/system_data/priv/appmeta");
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'; chmod 000 '%s'", L2, SMO); (void)!system(cmd);
                    n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                    for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                    WAHL_JA = 0; FRAGEN = 0; ablauf_wiederherstellen(&A, r2, n2);
                    snprintf(cmd, sizeof cmd, "chmod 755 '%s'", SMO); (void)!system(cmd);
                    const char *tt = ""; { for (int i = 0; i < n2; i++) if (r2[i].wahl) tt = r2[i].e->text && r2[i].e->text[0] ? r2[i].e->text : r2[i].e->schluessel;
                      pruefe(tt[0] && strstr(LETZT_FRAGE, tt), a_fmt(T, "li-4 die Frage nennt die Trophäen (%s)", tt)); }
                    pruefe(FRAGEN == 1 && !da(L2), a_fmt(T, "li-4 Zuordnung der Trophäen nicht lesbar: gefragt (%d), bei Abbrechen nichts zurückgeholt", FRAGEN));
                    /* li-5 (Prüfung 771 P3-3 b): die npbind.dat eines Spiels ist da, aber nicht lesbar */
                    snprintf(cmd, sizeof cmd, "chmod 000 '%s/npbind.dat' '%s/npbind.dat'", SM, SM3); (void)!system(cmd);
                    n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                    for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                    FRAGEN = 0; ablauf_wiederherstellen(&A, r2, n2);
                    pruefe(FRAGEN == 1 && !da(L2), a_fmt(T, "li-5 npbind.dat da, aber nicht lesbar: gefragt (%d), bei Abbrechen nichts zurückgeholt", FRAGEN));
                    /* li-6 (Prüfung 772 P3-2/P3-5): der Ordner eines Spiels ist nicht lesbar, das andere Spiel der Liste ist bekannt - die Frage nennt Spiel und Trophäen */
                    snprintf(cmd, sizeof cmd, "chmod 644 '%s/npbind.dat' '%s/npbind.dat'; chmod 000 '%s'", SM, SM3, SM3); (void)!system(cmd);
                    n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                    for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                    FRAGEN = 0; ablauf_wiederherstellen(&A, r2, n2);
                    pruefe(FRAGEN == 1 && !da(L2) && strstr(LETZT_FRAGE, "Testspiel Zwei") && strstr(LETZT_FRAGE, "NPWR00002_00"), a_fmt(T, "li-6 Ordner eines Spiels nicht lesbar: gefragt (%d) und beides genannt (%s)", FRAGEN, LETZT_FRAGE));
                    /* li-7 (Prüfung 772 P3-4): dazu hängt der Bereich des bekannten Spiels noch - erst die Frage dazu, dann die zu den Trophäen */
                    int (*lf2)(const char *) = zugriff_titel_laeuft; zugriff_titel_laeuft = t_titel_laeuft; EINGEHAENGT = 1; LOEST_NACH = 0; JA_BIS = 1;
                    void (*w2)(void *, int) = K->warte; K->warte = NULL;
                    n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
                    for (int i = 0; i < n2; i++) r2[i].wahl = strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002") != NULL;
                    FRAGEN = 0; ablauf_wiederherstellen(&A, r2, n2);
                    pruefe(FRAGEN == 2 && !da(L2) && strstr(LETZT_FRAGE, "NPWR00002_00") && !strstr(LETZT_FRAGE, "Testspiel Zwei"), a_fmt(T, "li-7 Spielbereich hängt und Trophäen unklar: zwei Fragen (%d), nichts zurückgeholt (%s)", FRAGEN, LETZT_FRAGE));
                    zugriff_titel_laeuft = lf2; EINGEHAENGT = 0; JA_BIS = 0; K->warte = w2;
                    snprintf(cmd, sizeof cmd, "chmod 755 '%s'", SM3); (void)!system(cmd);
                } else printf("HINWEIS übersprungen (läuft als root, chmod 000 sperrt root nicht): li-4 bis li-7\n");
                OFFEN[0] = 0; WAHL_JA = 0; zugriff_titel_offen = NULL; K->titel_zu = zu_alt; K->NPWR_KACHEL = alt;
                snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s' '%s' '%s'", SM, SM3, SM4, SM5); (void)!system(cmd);
            }
        }
        {   /* F-113 (da_Chris86 1.1.2027 13:35; bis 2.0 als 752-5 andersherum): Sicherung mit PS4-Fortschritt und Liste, aber ohne Gesamtzähler dieses Kontos; auf der
             * PS5 weder Zähler noch Liste - beides kommt zurück, den Gesamtzähler legt Cleanup an */
            const char *IJ = VERB(T, O, "/inhalt.json"), *L2 = VERB(T, W, C, "/NPWR00002_00"), *L1 = VERB(T, W, C, "/NPWR00001_00");
            char *alt = datei_lesen(IJ);
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", L2); (void)!system(cmd);
            pruefe(alt && nur_eintraege(IJ, "NPWR00002") && !datei_hat(IJ, "sce_trop"), "F-113 Vorbedingung: Sicherung nur mit Fortschritt und Liste von NPWR00002, ohne Gesamtzähler");
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            int nf = 0, nl = 0;
            for (int i = 0; i < n2; i++) { r2[i].wahl = true; if (strstr(r2[i].e->schluessel, "/trophy/data/NPWR00002")) nf++; if (strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00002")) nl++; }
            LETZT_KOPF = "";
            ablauf_wiederherstellen(&A, r2, n2);
            { char *gz = lies(VERB(T, W, H, "/sce_trop/trophy.img"));
              pruefe(nf == 1 && nl == 1 && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")) && da(VERB(T, L2, "/TROPHY.TRP")) && gz && !strcmp(gz, "LISTE NEU") && !strcmp(LETZT_KOPF, "Zurückgeholt"),
                   a_fmt(T, "F-113 Sicherung ohne Gesamtzähler: Fortschritt und Liste zurück, Gesamtzähler neu angelegt (Fortschritt %d, Liste %d, Meldung: %s)", nf, nl, LETZT_KOPF)); }
            snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' '%s%s/NPWR00002_00'", W, H, W, H); (void)!system(cmd);   /* wieder wie vorher */
            if (alt) { FILE *g = fopen(IJ, "wb"); if (g) { fputs(alt, g); fclose(g); } free(alt); }
            snprintf(cmd, sizeof cmd, "mkdir -p '%s'", L2); (void)!system(cmd); schreib(VERB(T, L2, "/TROPHY.TRP"), "TRP");
            (void)L1;
        }
        {   /* Zusatz zu Prüfung 752 (A): Zustand T4 (doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md) - Liste weg, Fortschritt eines vorhandenen Kontos und
             * Gesamtzähler liegen auf der PS5, die Sicherung hat nur die Liste: die Liste kommt zurück (1.9 reparierte das so). Gegenprobe ohne
             * Fortschritt auf der PS5: bleibt in der Sicherung */
            const char *IJ = VERB(T, O, "/inhalt.json"), *L1 = VERB(T, W, C, "/NPWR00001_00");
            char *alt = datei_lesen(IJ);
            snprintf(cmd, sizeof cmd, "mkdir -p '%s%s/sce_trop' '%s%s/NPWR00001_00' && rm -rf '%s'", W, H, W, H, L1); (void)!system(cmd);
            schreib(VERB(T, W, H, "/sce_trop/trophy.img"), "ZAEHLER"); schreib(VERB(T, W, H, "/sce_trop/sealedkey"), "K"); schreib(VERB(T, W, H, "/sce_trop/trpsummary.dat"), "{}");
            schreib(VERB(T, W, H, "/NPWR00001_00/trophy.img"), "SPIEL 1 AUF DER PS5"); schreib(VERB(T, W, H, "/NPWR00001_00/sealedkey"), "K");
            pruefe(alt && nur_eintraege(IJ, "/user/trophy/conf/NPWR00001"), "752-A Vorbedingung: Sicherung nur mit der Liste NPWR00001 (Fortschritt kein Eintrag)");
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            for (int i = 0; i < n2; i++) r2[i].wahl = true;
            LETZT_KOPF = "";
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(n2 == 1 && da(VERB(T, L1, "/TROPHY.TRP")), a_fmt(T, "752-A Liste weg, Fortschritt + Zähler auf der PS5: Liste kommt zurück (Einträge %d, Meldung: %s)", n2, LETZT_KOPF));
            snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s%s/NPWR00001_00'", L1, W, H); (void)!system(cmd);
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            for (int i = 0; i < n2; i++) r2[i].wahl = true;
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(!da(L1), "752-A Gegenprobe ohne Fortschritt auf der PS5: Liste bleibt in der Sicherung");
            if (alt) { FILE *g = fopen(IJ, "wb"); if (g) { fputs(alt, g); fclose(g); } free(alt); }
            snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop' && mkdir -p '%s'", W, H, L1); (void)!system(cmd); schreib(VERB(T, L1, "/TROPHY.TRP"), "TRP");   /* wieder wie vorher */
        }
        {   /* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:24): gibt es das Konto nicht, kommt auch die Trophäen-Liste, die NUR dieses Konto braucht,
             * und eine Aufnahme dieses Kontos nicht zurück; eine Liste, die ein vorhandenes Konto braucht, bleibt wie bisher */
            const char *HO = VERB(T, W, "/user/home/1a1a1a1a"), *HW = VERB(T, W, "/user/home/_weg_1a1a1a1a"), *L1 = VERB(T, W, C, "/NPWR00001_00");
            const char *RK = VERB(T, W, "/user/data/rfkonto");
            snprintf(cmd, sizeof cmd, "mkdir -p '%s'", RK); (void)!system(cmd);
            schreib(VERB(T, RK, "/a.txt"), "AUFNAHME");
            VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
            ablauf_sichern(&A, false, false);
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", RK); (void)!system(cmd);
            pruefe(konto_in_sicherung(VERB(T, O, "/inhalt.json"), "/user/data/rfkonto", "1a1a1a1a"), "rf-4 Vorbedingung: Eintrag mit Konto 1a1a1a1a in der Sicherung (so speichert das Sichern eine Aufnahme mit Konto)");
            pruefe(rename(HO, HW) == 0, "rf-4 Vorbedingung: Kontoordner beiseite gelegt");
            ablauf_sicherung_ueberblick(&A, &ub); int f1 = ub.fehlt;
            snprintf(cmd, sizeof cmd, "rm -rf '%s'", L1); (void)!system(cmd);
            ablauf_sicherung_ueberblick(&A, &ub); int f2 = ub.fehlt;
            KONTO_LOG = KONTO_EINTRAG_LOG = 0;
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2);
            int il = -1, ia = -1;
            for (int i = 0; i < n2; i++) { if (strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00001")) il = i; if (strstr(r2[i].e->schluessel, "/user/data/rfkonto")) ia = i; }
            pruefe(il >= 0 && r2[il].zustand == SI_FEHLT && r2[il].kein_konto && !r2[il].wahl, "rf-4 Liste nur des fehlenden Kontos: gesperrt (kein_konto), nicht angehakt");
            pruefe(ia >= 0 && r2[ia].zustand == SI_FEHLT && r2[ia].kein_konto && !r2[ia].wahl, "rf-4 Aufnahme des fehlenden Kontos: gesperrt, nicht angehakt");
            pruefe(KONTO_LOG == 1 && KONTO_EINTRAG_LOG >= 2 && f2 == f1, a_fmt(T, "rf-4 Protokoll je Konto/Eintrag, Startseite zählt die Liste nicht als fehlend (Konto %d, Einträge %d, fehlt %d/%d)", KONTO_LOG, KONTO_EINTRAG_LOG, f1, f2));
            if (geteuid() != 0) {   /* Zusatz zu Prüfung 752 (B): /user/home nicht lesbar (Ordner ohne Leserecht) - unklar gilt als gebraucht, die Liste
                                     * wird nicht gesperrt; die Aufnahme (Konto selbst klar 550) bleibt gesperrt */
                snprintf(cmd, sizeof cmd, "chmod 333 '%s/user/home'", W); (void)!system(cmd);
                ablauf_rueck *r3 = NULL; const char *g3 = NULL; int n3 = ablauf_rueck_liste(&A, "/mnt/usb0", &r3, &g3), i3 = -1, a3 = -1;
                snprintf(cmd, sizeof cmd, "chmod 755 '%s/user/home'", W); (void)!system(cmd);
                for (int i = 0; i < n3; i++) { if (strstr(r3[i].e->schluessel, "/user/trophy/conf/NPWR00001")) i3 = i; if (strstr(r3[i].e->schluessel, "/user/data/rfkonto")) a3 = i; }
                pruefe(i3 >= 0 && r3[i3].zustand == SI_FEHLT && !r3[i3].kein_konto && a3 >= 0 && r3[a3].kein_konto,
                       "752-B /user/home nicht lesbar: Liste nicht gesperrt (unklar gilt als gebraucht), Aufnahme des fehlenden Kontos bleibt gesperrt");
            } else printf("HINWEIS übersprungen (läuft als root): 752-B /user/home nicht lesbar\n");
            {   /* Gegenprobe: ein vorhandenes Konto hat Fortschritt für diese Liste - sie bleibt wie bisher (nicht gesperrt) */
                const char *K2 = VERB(T, W, "/user/home/2b2b2b2b");
                snprintf(cmd, sizeof cmd, "mkdir -p '%s/trophy/data/NPWR00001_00'", K2); (void)!system(cmd);
                schreib(VERB(T, K2, "/trophy/data/NPWR00001_00/trophy.img"), "ANDERES KONTO");
                ablauf_rueck *r3 = NULL; const char *g3 = NULL; int n3 = ablauf_rueck_liste(&A, "/mnt/usb0", &r3, &g3), i3 = -1;
                for (int i = 0; i < n3; i++) if (strstr(r3[i].e->schluessel, "/user/trophy/conf/NPWR00001")) i3 = i;
                pruefe(i3 >= 0 && r3[i3].zustand == SI_FEHLT && !r3[i3].kein_konto, "rf-4 Gegenprobe: Liste, die ein vorhandenes Konto braucht, ist nicht gesperrt");
                snprintf(cmd, sizeof cmd, "rm -rf '%s'", K2); (void)!system(cmd);
            }
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); il = ia = -1;
            for (int i = 0; i < n2; i++) { if (strstr(r2[i].e->schluessel, "/user/trophy/conf/NPWR00001")) il = i; if (strstr(r2[i].e->schluessel, "/user/data/rfkonto")) ia = i; }
            for (int i = 0; i < n2; i++) r2[i].wahl = i == il || i == ia;   /* von außen angehakt (die Oberfläche lässt es nicht zu) */
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(!da(L1) && !da(RK) && !da(HO), "rf-4 trotzdem angehakt: weder Liste noch Aufnahme zurück, kein Kontoordner angelegt");
            pruefe(rename(HW, HO) == 0, "rf-4: Kontoordner wieder an seinem Platz");
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); ia = -1;
            for (int i = 0; i < n2; i++) if (strstr(r2[i].e->schluessel, "/user/data/rfkonto")) ia = i;
            pruefe(ia >= 0 && r2[ia].zustand == SI_FEHLT && !r2[ia].kein_konto && r2[ia].wahl, "rf-4 Gegenprobe Konto da: Aufnahme fehlt, vorangehakt (wie bisher)");
            for (int i = 0; i < n2; i++) r2[i].wahl = i == ia;
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(da(VERB(T, RK, "/a.txt")), "rf-4 Gegenprobe: Aufnahme zurück");
            snprintf(cmd, sizeof cmd, "mkdir -p '%s'", L1); (void)!system(cmd); schreib(VERB(T, L1, "/TROPHY.TRP"), "TRP");   /* wieder wie vor rf-4 */
        }
        {   /* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:50/22:52): Aufnahmen aus einer ALTEN Sicherung (ohne Kontoangabe je Aufnahme) kommen nur
             * zurück, wenn ALLE Konten der Sicherung da sind; ohne Konto in Sonys Zeile kommen sie; mit Kontoangabe zählt nur das eigene Konto */
            const char *K3 = VERB(T, W, "/user/home/3c3c3c3c"), *K3W = VERB(T, W, "/user/home/_weg_3c3c3c3c"), *IJ = VERB(T, O, "/inhalt.json");
            const char *RA1 = VERB(T, W, "/user/data/rfalt1"), *RA0 = VERB(T, W, "/user/data/rfalt0");
            static const char SP_K[] = "\"mrid\",\"account1\",\"account2\",\"account20\",\"title\",\"attributes\",\"size\"";
            snprintf(cmd, sizeof cmd, "mkdir -p '%s/savedata_prospero/PPSA12345/sdimage' '%s' '%s'", K3, RA1, RA0); (void)!system(cmd);
            schreib(VERB(T, K3, "/savedata_prospero/PPSA12345/sdimage/sce_sdmemory"), "Spielstand Konto 3c");
            schreib(VERB(T, K3, "/savedata_prospero/PPSA12345/sdimage/param.sfo"), "PARAM");
            schreib(VERB(T, RA1, "/a.txt"), "AUFNAHME MIT KONTO"); schreib(VERB(T, RA0, "/a.txt"), "AUFNAHME OHNE KONTO");
            VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
            ablauf_sichern(&A, false, false);
            snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", RA1, RA0); (void)!system(cmd);
            char *z1 = aufn_zeilen(SP_K, "46,0,NULL,1,'L.A. Noire, ''Teil'' 2 (x)',CAST(X'0001000202' AS TEXT),23741", NULL);   /* Konto auf Platz 20 */
            char *z0 = aufn_zeilen(SP_K, "47,0,NULL,0,'Ohne Konto, (1)',CAST(X'00' AS TEXT),5", NULL);
            pruefe(datei_hat(IJ, "/user/home/3c3c3c3c/") && datei_hat(IJ, "/user/home/1a1a1a1a/") && zeilen_in_sicherung(IJ, "/user/data/rfalt1", z1) && zeilen_in_sicherung(IJ, "/user/data/rfalt0", z0),
                   "ka Vorbedingung: alte Sicherung mit zwei Konten (1a1a1a1a, 3c3c3c3c), Aufnahme mit Konto in Sonys Zeile und eine ohne, beide ohne Kontoangabe");
            int i1, i0;
#define KA_SUCHE(rr, nn) do { i1 = i0 = -1; for (int i = 0; i < (nn); i++) { if (strstr((rr)[i].e->schluessel, "/user/data/rfalt1")) i1 = i; if (strstr((rr)[i].e->schluessel, "/user/data/rfalt0")) i0 = i; } } while (0)
            ablauf_sicherung_ueberblick(&A, &ub); int f_da = ub.fehlt;
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
            pruefe(i1 >= 0 && r2[i1].zustand == SI_FEHLT && !r2[i1].kein_konto && r2[i1].wahl && i0 >= 0 && r2[i0].zustand == SI_FEHLT && !r2[i0].kein_konto && r2[i0].wahl,
                   "ka-1 beide Konten da: Aufnahme mit Konto und ohne Konto fehlen, vorangehakt (kommen zurück)");
            pruefe(rename(K3, K3W) == 0, "ka-2 Vorbedingung: Konto 3c3c3c3c beiseite gelegt");
            ALT_LOG = K3_LOG = 0;
            ablauf_sicherung_ueberblick(&A, &ub); int f_weg = ub.fehlt;
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
            pruefe(i1 >= 0 && r2[i1].zustand == SI_FEHLT && r2[i1].kein_konto && !r2[i1].wahl, "ka-2 ein Konto der alten Sicherung fehlt: Aufnahme mit Konto gesperrt (kein_konto), nicht angehakt");
            pruefe(i0 >= 0 && r2[i0].zustand == SI_FEHLT && !r2[i0].kein_konto && r2[i0].wahl, "ka-2 Aufnahme ohne Konto in Sonys Zeile: kommt weiter zurück, vorangehakt");
            pruefe(K3_LOG >= 1 && ALT_LOG == 1 && f_weg == f_da - 1, a_fmt(T, "ka-2 Protokoll (Konto %d, Aufnahme %d), Startseite zählt die gesperrte Aufnahme nicht (fehlt %d -> %d)", K3_LOG, ALT_LOG, f_da, f_weg));
            for (int i = 0; i < n2; i++) r2[i].wahl = i == i1;   /* von außen angehakt (die Oberfläche lässt es nicht zu) */
            ablauf_wiederherstellen(&A, r2, n2);
            pruefe(!da(RA1) && !da(K3), "ka-3 trotzdem angehakt: Aufnahme nicht zurück, kein Kontoordner angelegt");
            {   /* Prüfung 752 Nr. 3: die Kontosperre gilt in jedem Zustand - ein Teil liegt noch da ("anders"), vorgemerkt aus einem unterbrochenen
                 * Zurückholen, auf der PS5 neuer; selbst angehakt kommt nichts zurück */
                const char *MK = VERB(T, O, "/staende/laeuft_zurueck");
                snprintf(cmd, sizeof cmd, "mkdir -p '%s' && echo TEIL > '%s/a.txt' && touch -d '2001-01-01 00:00:00' '%s/a.txt'", RA1, RA1, RA1); (void)!system(cmd);
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].zustand == SI_ANDERS && r2[i1].kein_konto && !r2[i1].wahl, a_fmt(T, "752-3 Konto fehlt, ein Teil liegt noch da (anders): gesperrt, nicht angehakt (Zustand %d)", i1 >= 0 ? r2[i1].zustand : -99));
                if (i1 >= 0) schreib(MK, VERB(T, r2[i1].e->schluessel, "\n"));
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].erneut && r2[i1].kein_konto && !r2[i1].wahl, "752-3 Konto fehlt, vorgemerkt aus unterbrochenem Zurückholen: gesperrt, nicht angehakt");
                unlink(MK); sleep(1); schreib(VERB(T, RA1, "/a.txt"), "AUFNAHME AUF DER PS5 NEUER");
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].zustand == SI_NEUER && r2[i1].kein_konto && !r2[i1].wahl, a_fmt(T, "752-3 Konto fehlt, auf der PS5 neuer: gesperrt (Zustand %d)", i1 >= 0 ? r2[i1].zustand : -99));
                for (int i = 0; i < n2; i++) r2[i].wahl = i == i1;   /* von außen angehakt */
                ablauf_wiederherstellen(&A, r2, n2);
                char *ca = lies(VERB(T, RA1, "/a.txt"));
                pruefe(ca && !strcmp(ca, "AUFNAHME AUF DER PS5 NEUER") && !da(K3), "752-3 trotzdem angehakt: nichts überschrieben, kein Kontoordner angelegt");
                snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
            }
            {   char *zk = aufn_zeilen(SP_K, "46,1,0,0,'mit Kontoangabe',NULL,1", "1a1a1a1a");
                pruefe(zeilen_in_sicherung(IJ, "/user/data/rfalt1", zk), "ka-4 Vorbedingung: neue Sicherung - Aufnahme mit Kontoangabe 1a1a1a1a"); free(zk);
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].zustand == SI_FEHLT && !r2[i1].kein_konto && r2[i1].wahl, "ka-4 neue Sicherung, eigenes Konto da (anderes fehlt): Aufnahme kommt zurück - nur das eigene Konto zählt");
                zk = aufn_zeilen(SP_K, "46,1,0,0,'mit Kontoangabe',NULL,1", "3c3c3c3c");
                zeilen_in_sicherung(IJ, "/user/data/rfalt1", zk); free(zk);
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].kein_konto && !r2[i1].wahl, "ka-4 Gegenprobe neue Sicherung, eigenes Konto fehlt: gesperrt"); }
            {   char *zu = aufn_zeilen("\"mrid\",\"title\"", "49,'ohne Kontospalten'", NULL);   /* nicht sicher lesbar: gilt wie mit Konto */
                zeilen_in_sicherung(IJ, "/user/data/rfalt0", zu); free(zu);
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i0 >= 0 && r2[i0].kein_konto && !r2[i0].wahl, "ka-5 Sonys Zeile ohne Kontospalten (nicht sicher): gesperrt, solange ein Konto der Sicherung fehlt"); }
            pruefe(rename(K3W, K3) == 0, "ka: Konto 3c3c3c3c wieder an seinem Platz");
            zeilen_in_sicherung(IJ, "/user/data/rfalt1", z1);
            n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
            pruefe(i1 >= 0 && r2[i1].zustand == SI_FEHLT && !r2[i1].kein_konto && r2[i1].wahl && i0 >= 0 && !r2[i0].kein_konto && r2[i0].wahl, "ka-6 Gegenprobe Konto wieder da: beide Aufnahmen kommen zurück (auch die ohne Kontospalten)");
            {   /* ka-7 (Entscheidung Hauptsitzung zu Punkt 3): Sicherung ohne eine einzige Kontokennung - Konto der Aufnahme unbekannt: gesperrt;
                 * dieselbe Aufnahme ohne Konto in Sonys Zeile (account1=0): kommt */
                char *alt = datei_lesen(IJ), *z7 = aufn_zeilen(SP_K, "46,1,0,0,'nur Aufnahme',NULL,1", NULL);
                pruefe(alt && zeilen_in_sicherung(IJ, "/user/data/rfalt1", z7) && nur_eintraege(IJ, "/user/data/rfalt1") && !datei_hat(IJ, "/user/home/"),
                       "ka-7 Vorbedingung: Sicherung nur mit einer Aufnahme (account1=1), ohne /user/home-Einträge");
                free(z7); UNB_LOG = 0;
                ablauf_sicherung_ueberblick(&A, &ub); int f7 = ub.fehlt;
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(n2 == 1 && i1 == 0 && r2[0].zustand == SI_FEHLT && r2[0].kein_konto && !r2[0].wahl && UNB_LOG == 1 && f7 == 0,
                       a_fmt(T, "ka-7 Konto der Aufnahme unbekannt: gesperrt, nicht angehakt (Einträge %d, Protokoll %d, Startseite fehlt %d)", n2, UNB_LOG, f7));
                {   /* Prüfung 752 Nr. 3: Konto unbekannt, aber ein Teil liegt noch da ("anders") - genauso gesperrt */
                    snprintf(cmd, sizeof cmd, "mkdir -p '%s' && echo TEIL > '%s/a.txt' && touch -d '2001-01-01 00:00:00' '%s/a.txt'", RA1, RA1, RA1); (void)!system(cmd);
                    n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                    pruefe(i1 >= 0 && r2[i1].zustand == SI_ANDERS && r2[i1].kein_konto && !r2[i1].wahl, a_fmt(T, "752-3 Konto der Aufnahme unbekannt, Teil liegt noch da (anders): gesperrt (Zustand %d)", i1 >= 0 ? r2[i1].zustand : -99));
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
                    /* Zusatz zu Prüfung 752 (C): fehlt nur noch Gesperrtes, nie "Alles ist da" - eigener Kopf, Zahl und Grund */
                    LETZT_KOPF = ""; LETZT_TEXT = ""; WAHL_JA = 1;
                    ablauf_fehlendes_zurueck(&A);
                    WAHL_JA = 0;
                    pruefe(!strcmp(LETZT_KOPF, "Nichts zurückzuholen") && strstr(LETZT_TEXT, "1 Eintrag kommt nicht zurück (Konto gibt es auf dieser Konsole nicht) – siehe Protokoll.") && !da(RA1),
                           a_fmt(T, "752-C nur Gesperrtes fehlt: Kopf Nichts zurückzuholen, Satz mit Zahl und Grund, nichts zurückgeholt (%s: %s)", LETZT_KOPF, LETZT_TEXT));
                }
                z7 = aufn_zeilen(SP_K, "46,0,0,0,'nur Aufnahme',NULL,1", NULL); zeilen_in_sicherung(IJ, "/user/data/rfalt1", z7); free(z7);
                ablauf_sicherung_ueberblick(&A, &ub); f7 = ub.fehlt;
                n2 = ablauf_rueck_liste(&A, "/mnt/usb0", &r2, &g2); KA_SUCHE(r2, n2);
                pruefe(i1 >= 0 && r2[i1].zustand == SI_FEHLT && !r2[i1].kein_konto && r2[i1].wahl && f7 == 1, a_fmt(T, "ka-7 dieselbe Aufnahme mit account1=0: kommt zurück, vorangehakt (Startseite fehlt %d)", f7));
                {   /* ka-8 (28.12.2026): das Konto der Aufnahme geht beim Eintragen in Sonys Liste mit - sie nennt sonst nur dessen Platz */
                    z7 = aufn_zeilen(SP_K, "46,1,0,0,'nur Aufnahme',NULL,1", "1a1a1a1a"); zeilen_in_sicherung(IJ, "/user/data/rfalt1", z7); free(z7);
                    antwort (*vorher)(arena *, const char *, const char *, const char *, const char *) = zugriff_sicherung_db;
                    zugriff_sicherung_db = db_merken; DB_ART[0] = 0; WAHL_JA = 1;
                    ablauf_fehlendes_zurueck(&A);
                    WAHL_JA = 0;
                    pruefe(!strcmp(DB_ART, "aufnahme@1a1a1a1a") && da(RA1), a_fmt(T, "ka-8 Zurückholen gibt das Konto der Aufnahme an Sonys Liste mit (%s)", DB_ART));
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
                    z7 = aufn_zeilen(SP_K, "46,0,0,0,'nur Aufnahme',NULL,1", NULL); zeilen_in_sicherung(IJ, "/user/data/rfalt1", z7); free(z7); DB_ART[0] = 0; WAHL_JA = 1;
                    ablauf_fehlendes_zurueck(&A);
                    WAHL_JA = 0;
                    pruefe(!strcmp(DB_ART, "aufnahme") && da(RA1), a_fmt(T, "ka-8 ältere Sicherung ohne Kontoangabe: Aufruf wie bisher (%s)", DB_ART));
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
                    /* ka-9 (Prüfung 763 P2-2): Sonys Liste lehnt ab - die Dateien liegen danach nicht unsichtbar auf der PS5, die Sicherung bleibt; danach geht es */
                    DB_NEIN = true; WAHL_JA = 1; ablauf_fehlendes_zurueck(&A); DB_NEIN = false; WAHL_JA = 0;
                    pruefe(!da(RA1) && datei_hat(IJ, "/user/data/rfalt1"), "ka-9 Sonys Liste lehnt die Aufnahme ab: neu angelegte Dateien wieder weg, Eintrag bleibt in der Sicherung");
                    WAHL_JA = 1; ablauf_fehlendes_zurueck(&A); WAHL_JA = 0; zugriff_sicherung_db = vorher;
                    pruefe(da(RA1), "ka-9 nächster Versuch, Sonys Liste nimmt sie an: Aufnahme ist zurück");
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
                    /* ka-10 (Prüfung 768 P3-4): die Datei der Aufnahme fehlt in der Sicherung - nichts Neues bleibt liegen (vorher blieb der eben angelegte Ordner) */
                    snprintf(cmd, sizeof cmd, "f=\"$(grep -rl 'AUFNAHME MIT KONTO' '%s' | head -1)\"; [ -n \"$f\" ] && mv \"$f\" '%s/../ka10.weg' && echo \"$f\" > '%s/../ka10.pfad'", O, W, W); const int ka10 = system(cmd);
                    LETZT_KOPF = ""; zugriff_sicherung_db = db_merken; DB_ART[0] = 0; WAHL_JA = 1; ablauf_fehlendes_zurueck(&A); WAHL_JA = 0;
                    pruefe(ka10 == 0 && !da(RA1) && !DB_ART[0] && datei_hat(IJ, "/user/data/rfalt1"), a_fmt(T, "ka-10 Datei der Aufnahme nicht lesbar: nichts bleibt liegen, keine Zeile in Sonys Liste (%s)", LETZT_KOPF));
                    snprintf(cmd, sizeof cmd, "mv '%s/../ka10.weg' \"$(cat '%s/../ka10.pfad')\"; rm -f '%s/../ka10.pfad'", W, W, W); (void)!system(cmd);
                    /* ka-11 (Prüfung 768 P3-5): die Zeilen für Sonys Liste sind in der Sicherung beschädigt - gilt nicht als zurückgeholt, nichts bleibt liegen */
                    zeilen_in_sicherung(IJ, "/user/data/rfalt1", "[{\"art\":\"aufnahme\",\"db\":"); LETZT_KOPF = ""; WAHL_JA = 1; ablauf_fehlendes_zurueck(&A); WAHL_JA = 0; zugriff_sicherung_db = vorher;
                    pruefe(!da(RA1) && !DB_ART[0] && strstr(LETZT_KOPF, "mit Fehlern"), a_fmt(T, "ka-11 Zeilen für Sonys Liste beschädigt: als Fehler gemeldet, Dateien wieder weg (%s)", LETZT_KOPF));
                    snprintf(cmd, sizeof cmd, "rm -rf '%s'", RA1); (void)!system(cmd);
                }
                if (alt) { FILE *g = fopen(IJ, "wb"); if (g) { fputs(alt, g); fclose(g); } free(alt); }   /* Sicherung wieder wie vorher */
                pruefe(datei_hat(IJ, "/user/home/1a1a1a1a/") && datei_hat(IJ, "/user/data/rfalt0"), "ka-7: vollständige Sicherung wieder da");
            }
#undef KA_SUCHE
            free(z1); free(z0);
            zeilen_in_sicherung(IJ, "/user/data/rfalt1", NULL); zeilen_in_sicherung(IJ, "/user/data/rfalt0", NULL);   /* wieder wie vor dem Block */
            snprintf(cmd, sizeof cmd, "mkdir -p '%s' '%s'", RA1, RA0); (void)!system(cmd);
            schreib(VERB(T, RA1, "/a.txt"), "AUFNAHME MIT KONTO"); schreib(VERB(T, RA0, "/a.txt"), "AUFNAHME OHNE KONTO");
        }
        /* Prüfung 699 P2-2: Sonys Liste lässt sich nicht schreiben - nichts bleibt halb */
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
        pruefe(da(VERB(T, W, H, "/sce_trop/trophy.img")) && da(VERB(T, W, H, "/NPWR00001_00/trophy.img")) && da(VERB(T, W, H, "/NPWR00002_00/trophy.img")), "Fehlendes zurückholen: alles zurück, Sonys Liste angelegt");
        /* Fortschritt da, nur der Gesamtzähler fehlt: das ist nichts zum Zurückholen - das Nachschauen bietet dafür "Reparieren" an (F-116, test_trophaeen.c) */
        snprintf(cmd, sizeof cmd, "rm -rf '%s%s/sce_trop'", W, H); (void)!system(cmd);
        ablauf_sicherung_ueberblick(&A, &ub);
        int fehlt_vor = ub.fehlt;
        ablauf_fehlendes_zurueck(&A);
        WAHL_JA = 0;
        pruefe(fehlt_vor == 0 && !strcmp(LETZT_KOPF, "Alles ist da"), a_fmt(T, "nur der Gesamtzähler fehlt: kein Eintrag der Sicherung fehlt (%d, %s)", fehlt_vor, LETZT_KOPF));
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

    {   /* NEU 2.1 (D5, am Nachbau der .44 gefunden): Sonys Aufnahmen-Liste war beim Nachschauen nicht lesbar - "gesichert" stimmte nicht, das Bild wäre nie zurückgekommen */
        void (*al)(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert)) = K->appinfo_lesen; void *vdb = (void *)zugriff_sicherung_db;
        const char *BILD = VERB(T, W, "/user" D5_BILD), *IJ = VERB(T, O, "/inhalt.json");
        snprintf(cmd, sizeof cmd, "mkdir -p '%s/user/av_contents/photo/NPXS40087/CUSA09172/260'", W); (void)!system(cmd); schreib(BILD, "JPEG1");
        K->appinfo_lesen = d5_liste; zugriff_sicherung_db = d5_db;
        for (int fall = 0; fall < 3; fall++) {   /* 0 nie lesbar, 1 erst beim Sichern lesbar, 2 lesbar, aber ohne eindeutiges Konto (Konto gelöscht) */
            LISTE_N = 0; LISTE_AB = fall == 0 ? 999 : fall == 1 ? 2 : 1; LISTE_K = fall == 2 ? "" : "1a1a1a1a"; schreib(BILD, fall == 0 ? "JPEG1" : fall == 1 ? "JPEG2" : "JPEG3");
            VERSUCHE { kern_suche_funde(K); } FANGE { } ENDE_VERSUCHE;
            int n = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->SiWahl = f->AufnSpiel && f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], "20261201_120000"); n += f->SiWahl; }
            ablauf_sichern(&A, false, true); bool drin = datei_hat(IJ, "20261201_120000_00000001"), konto = drin && datei_hat(IJ, "{\\\"art\\\":\\\"konto\\\",\\\"id\\\":\\\"1a1a1a1a\\\"}") ;
            char *ij = datei_lesen(IJ); if (drin && ij) { const char *p = strstr(ij, "20261201_120000_00000001"); konto = p && strstr(p, "konto") && strstr(p, "1a1a1a1a"); } free(ij);
            if (fall == 0) pruefe(n == 1 && A.si_fehl == 1 && !drin, a_fmt(T, "D5 Liste nie lesbar: Bild zählt nicht als gesichert (gewählt %d, Fehler %d, steht in der Sicherung: %d)", n, A.si_fehl, drin));
            if (fall == 1) pruefe(n == 1 && A.si_fehl == 0 && drin && konto && LISTE_N == 2, a_fmt(T, "D5 Liste beim Sichern noch einmal gelesen: gesichert, mit Konto (Fehler %d, drin %d, Konto %d, gelesen %d)", A.si_fehl, drin, konto, LISTE_N));
            if (fall == 2) pruefe(n == 1 && A.si_fehl == 0 && drin && LISTE_N == 1, a_fmt(T, "D5 Gegenprobe: Liste lesbar, Konto nicht eindeutig - gesichert wie bisher (Fehler %d, drin %d, gelesen %d)", A.si_fehl, drin, LISTE_N));
        }
        K->appinfo_lesen = al; zugriff_sicherung_db = vdb;
    }
    unsetenv("SICH_OHNE_BESITZER");
    printf("FEHLERZAHL %d\n", FEHLER);
    /* Prüfung 737 P3-2: die Grenze selbst (seit 2.0/O7: 14.42) - 14.42 und älter geprüft, darüber, leer oder nicht lesbar ungeprüft; ablauf_suchen setzt das Feld */
    pruefe(!ablauf_fw_ungeprueft("12.00") && !ablauf_fw_ungeprueft("13.60") && !ablauf_fw_ungeprueft("14.00") && !ablauf_fw_ungeprueft("14.42") && !ablauf_fw_ungeprueft("4.03"), "Firmware-Grenze: 4.03, 12.00, 13.60, 14.00, 14.42 geprüft");
    pruefe(ablauf_fw_ungeprueft("14.43") && ablauf_fw_ungeprueft("15.00") && ablauf_fw_ungeprueft("") && ablauf_fw_ungeprueft(NULL) && ablauf_fw_ungeprueft("x"),
           "Firmware-Grenze: 14.43, 15.00, leer, NULL, nicht lesbar ungeprüft");
    A.fw_ungeprueft = true; ablauf_suchen(&A, "CFI-7121 B01Y", "13.60"); pruefe(!A.fw_ungeprueft, "ablauf_suchen mit 13.60: Feld aus");
    ablauf_suchen(&A, "CFI-7121 B01Y", "14.43"); pruefe(A.fw_ungeprueft, "ablauf_suchen mit 14.43: Feld an");
    {   /* NEU 2.0 (28.12.2026): eigene Grenze für PS4-Trophäen */
        const char *frei[] = { "4.03", "12.00", "13.60", "14.00", "14.23", "14.42" }, *zu[] = { "14.43", "14.60", "15.00", "", "x", NULL }; bool f_ok = true, z_ok = true;
        for (int i = 0; i < 6; i++) { ablauf_firmware(&A, frei[i]); f_ok = f_ok && !K->PS4TR_GESPERRT; }
        for (int i = 0; i < 6; i++) { ablauf_firmware(&A, zu[i]); z_ok = z_ok && K->PS4TR_GESPERRT; }
        pruefe(f_ok && z_ok, "PS4-Trophäen: 4.03 bis 14.42 frei; 14.43, 14.60, 15.00, leer, nicht lesbar gesperrt");
        ablauf_firmware(&A, "13.60"); pruefe(!K->PS4TR_GESPERRT && !A.fw_ungeprueft, "wieder 13.60: beides frei");
    }
    {   /* Zusatz zu Prüfung 752 (D): Aufnahme (Schlüssel ohne /user/home) mit Kontoangabe der Sicherung - " – Konto N" wird zum Namen des Kontos;
         * ohne Kontoangabe bleibt der Text */
        kern_konto_name = test_konto_name;
        si_eintrag e; memset(&e, 0, sizeof e);
        e.schluessel = "4:/user/av_contents/photo/x.jpg"; e.text = "Aufnahme – Konto 2"; e.sn = 1; e.s[0].zeilen = "[{\"art\":\"konto\",\"id\":\"1a1a1a1a\"}]";
        const char *t1 = ablauf_text_konto(T, &e);
        e.s[0].zeilen = NULL; const char *t0 = ablauf_text_konto(T, &e);
        kern_konto_name = NULL;
        pruefe(t1 && !strcmp(t1, "Aufnahme – Testkonto") && t0 && !strcmp(t0, "Aufnahme – Konto 2"), a_fmt(T, "752-D Aufnahme mit Kontoangabe zeigt den Kontonamen, ohne bleibt Konto N (%s | %s)", t1 ? t1 : "-", t0 ? t0 : "-"));
    }
    return FEHLER ? 1 : 0;
}
