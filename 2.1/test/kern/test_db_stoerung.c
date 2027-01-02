/* PS5 Cleanup - Test für app/spielstand_db.c bei Lesefehlern und Speichermangel (NEU 2.1, F-099, Prüfungen 802 und 803):
 *   test_db_stoerung <ordner> <titel> <0 Kachel | 1 Rest> <0 | -1>
 *   test_db_stoerung <datei> <titel> <2 Spielstand austragen | 3 Spielstand eintragen | 4 appinfo.db reparieren | 5 Zeilen fürs Sichern lesen | 6 dasselbe für eine Aufnahme> 0
 *   test_db_stoerung <datei> <content_path> 7 <0 | -1> <sql-datei>   eine Aufnahme eintragen (Konto 3c3c3c3c)
 * Die letzte Zahl ist das Ergebnis ohne Störung (-1 = dieser Fall muss abgelehnt werden, ein Schutz).
 * Jede Speicheranforderung von SQLite scheitert einmal, dann ab dieser Stelle jede, dann wird das Rechnen an jeder Stelle einmal unterbrochen. Erwartet:
 *   abgelehnt -> Datei(en) unverändert, nie "anders als bekannt" und kein falscher Grund (außer es ist genau die Ablehnung ohne Störung)
 *   gelungen  -> genau dasselbe Ergebnis wie ohne Störung; ein Schutzfall darf nie gelingen
 * Die Datei bindet spielstand_db.c direkt ein, weil ihre SQLite-Kopie nach außen nicht sichtbar ist. */
#include "../../app/spielstand_db.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static sqlite3_mem_methods ECHT;
static long ZAEHLER, ZIEL; static int DAUER;
static int faellig(void) { ZAEHLER++; return ZIEL && (ZAEHLER == ZIEL || (DAUER && ZAEHLER > ZIEL)); }
static int ART;   /* 1 = Speicher einmal, 2 = Speicher ab hier, 3 = Unterbrechung */
static void *t_malloc(int n) { return ART < 3 && faellig() ? NULL : ECHT.xMalloc(n); }
static void *t_realloc(void *p, int n) { return ART < 3 && faellig() ? NULL : ECHT.xRealloc(p, n); }
static int unterbrechen(void *x) { (void)x; return ART == 3 && faellig(); }
static int beim_oeffnen(sqlite3 *h, char **f, const struct sqlite3_api_routines *r) { (void)f; (void)r; sqlite3_progress_handler(h, 7, unterbrechen, NULL); return SQLITE_OK; }

typedef struct { char pfad[700]; unsigned char *b; size_t n; } datei;
static unsigned char *lies(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) { *n = 0; return NULL; }
    fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); unsigned char *b = malloc((size_t)l + 1); *n = fread(b, 1, (size_t)l, f); fclose(f); return b;
}
static int gleich(const datei *d) { size_t n; unsigned char *b = lies(d->pfad, &n); int g = b && n == d->n && !memcmp(b, d->b, n); free(b); return g; }
static void schreib(const datei *d) { FILE *f = fopen(d->pfad, "wb"); fwrite(d->b, 1, d->n, f); fclose(f); }

static char *TEXT, AUFN[60000];   /* Art 5 und 6: die gelesenen Zeilen; Art 7: die gesicherten */
static int lauf(const char *ort, const char *titel, int art, char *g, size_t gl)
{
    int z = 0; char v[300]; g[0] = 0;
    if (art == 3) { char q[600]; int l = 0; for (int i = 0; i < 2; i++) l += snprintf(q + l, sizeof q - (size_t)l, "INSERT INTO savedata (\"title_id\",\"dir_name\",\"main_title\",\"mtime\",\"game_title_id\") VALUES ('%s','Stand%d','Titel',1761980000,'%s');\n", titel, i, titel);
                    return sicherung_db_eintragen(ort, "spielstand", titel, q, &z, g, gl); }
    if (art == 4) return appinfo_zusatz_reparieren(ort, titel, &z, g, gl);
    if (art == 5 || art == 6) { free(TEXT); TEXT = NULL; return sicherung_db_zeilen(ort, art == 5 ? "spielstand" : "aufnahme", titel, &TEXT, &z, g, gl); }
    if (art == 7) return sicherung_db_eintragen(ort, "aufnahme@3c3c3c3c", titel, AUFN, &z, g, gl);
    return art == 2 ? spielstand_db_austragen(ort, titel, &z, g, gl) : art == 1 ? kachel_db_rest_austragen(ort, titel, 0, &z, g, gl) : kachel_db_austragen(ort, titel, 0, &z, g, gl, v, sizeof v);
}
/* Gründe, die etwas über die Datenbank behaupten - nach einer Störung stimmt keiner davon */
static int behauptet(const char *g)
{
    static const char *const F[] = { "beschädigt", "unbenutzte Seiten", "unbekannten Stelle", "anderen Titeln", "erweiterten Speicher", "deinstallierbar", "Paket-Kennung", "genau einmal", "mehrfach",
        "noch in Sonys Datenbank", "wären danach kaputt", "andere Einträge", "Aufbau", "Auslöser", "in keiner Tabelle", "passen nicht", "kennt das Konto", NULL };
    for (int i = 0; F[i]; i++) if (strstr(g, F[i])) return 1;
    return 0;
}
int main(int argc, char **argv)
{
    if (argc < 5) return 2;
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 5) { FILE *f = fopen(argv[5], "rb"); if (!f) return 2; AUFN[fread(AUFN, 1, sizeof AUFN - 1, f)] = 0; fclose(f); }
    sqlite3_config(SQLITE_CONFIG_GETMALLOC, &ECHT);
    sqlite3_mem_methods m = ECHT; m.xMalloc = t_malloc; m.xRealloc = t_realloc;
    if (sqlite3_config(SQLITE_CONFIG_MALLOC, &m) != SQLITE_OK || sqlite3_config(SQLITE_CONFIG_LOOKASIDE, 0, 0) != SQLITE_OK   /* ohne Vorrat: auch jede kleine Anforderung zählt */
        || sqlite3_initialize() != SQLITE_OK || sqlite3_auto_extension((void (*)(void))beim_oeffnen) != SQLITE_OK) { printf("FAIL Vorbereitung\n"); return 1; }
    int art = atoi(argv[3]), soll = atoi(argv[4]), nd = art >= 2 ? 1 : 2, fehler = 0; char g[1200], g0[1200];
    datei vor[2], nach[2];
    for (int i = 0; i < nd; i++) {
        if (art >= 2) snprintf(vor[i].pfad, sizeof vor[i].pfad, "%s", argv[1]); else snprintf(vor[i].pfad, sizeof vor[i].pfad, "%s/%s", argv[1], i ? "appinfo.db" : "app.db");
        vor[i].b = lies(vor[i].pfad, &vor[i].n); nach[i] = vor[i];
    }
    for (ART = 1; ART <= 3; ART++) {
        const char *was = ART == 1 ? "Speicher fehlt einmal" : ART == 2 ? "Speicher fehlt ab hier" : "Rechnen unterbrochen"; DAUER = ART == 2;
        ZIEL = 0; ZAEHLER = 0;
        int r = lauf(argv[1], argv[2], art, g0, sizeof g0); long alle = ZAEHLER; char *t0 = TEXT; TEXT = NULL;
        for (int i = 0; i < nd; i++) { nach[i].b = lies(nach[i].pfad, &nach[i].n); schreib(&vor[i]); }
        if (r != soll || alle < 10 || ((art == 5 || art == 6) && (!t0 || !t0[0]))) { printf("FAIL %s: Vorbedingung, ohne Störung r=%d (%s), %ld Stellen\n", was, r, g0, alle); return 1; }
        long schritt = (alle / 2500 + 1) | 1, n = 0, abgelehnt = 0, gelungen = 0, falsch = 0, veraendert = 0, anders = 0; char erster[1300] = "";
        #define MERKE(z, was, g) do { if (!erster[0]) snprintf(erster, sizeof erster, "Stelle %ld, %s: %s", z, was, g); } while (0)
        for (long z = 1; z <= alle; z += schritt) {
            ZIEL = z; ZAEHLER = 0; n++;
            r = lauf(argv[1], argv[2], art, g, sizeof g); ZIEL = 0;
            const int wie = soll != 0 && !strcmp(g, g0);   /* genau die Ablehnung, die hier richtig ist */
            if (r != 0) {
                abgelehnt++;
                int un = 1; for (int i = 0; i < nd; i++) if (!gleich(&vor[i])) un = 0;
                if (!un) { veraendert++; MERKE(z, "abgelehnt, aber Datei verändert", g); }
                if (!wie && ((art < 3 && spielstand_db_anders()) || behauptet(g))) { falsch++; MERKE(z, "falscher Grund", g); }
            } else {
                gelungen++;
                int gl = soll == 0; for (int i = 0; i < nd; i++) if (!gleich(&nach[i])) gl = 0;
                if ((art == 5 || art == 6) && (!TEXT || strcmp(TEXT, t0))) gl = 0;
                if (!gl) { anders++; MERKE(z, soll ? "Schutz ausgefallen" : "gelungen, aber anderes Ergebnis", g); }
            }
            for (int i = 0; i < nd; i++) schreib(&vor[i]);
        }
        for (int i = 0; i < nd; i++) free(nach[i].b);
        free(t0);
        const int gut = !falsch && !veraendert && !anders && abgelehnt > 0; if (!gut) fehler++;
        printf("%s %.40s Art %d%s, %s: %ld von %ld Stellen, %ld abgelehnt (falscher Grund %ld, verändert %ld), %ld gelungen (falsches Ergebnis %ld)%s%s\n",
               gut ? "OK  " : "FAIL", argv[2], art, soll ? " (Schutz)" : "", was, n, alle, abgelehnt, falsch, veraendert, gelungen, anders, erster[0] ? " - " : "", erster);
    }
    free(TEXT); for (int i = 0; i < nd; i++) free(vor[i].b);
    return fehler ? 1 : 0;
}
