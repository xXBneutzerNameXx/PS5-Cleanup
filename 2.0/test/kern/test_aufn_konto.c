/* PS5 Cleanup - Test für sicherung_db_zeilen/-eintragen (app/spielstand_db.c) am PC: Konto einer Aufnahme (NEU 2.0, 28.12.2026)
 *   test_aufn_konto holen     <av_content.db> <content_path>              -> Zeilen als INSERT auf die Ausgabe
 *   test_aufn_konto eintragen <av_content.db> <art> <content_path> <sql>  -> "ERGEBNIS r=<0|-1> zeilen=<n> grund=<text>"
 * Geprüft wird in aufn_konto.py. */
#include "../../app/spielstand_db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    int z = -7; char g[600] = "";
    if (argc == 4 && !strcmp(argv[1], "holen")) {
        char *sql = NULL; int r = sicherung_db_zeilen(argv[2], "aufnahme", argv[3], &sql, &z, g, sizeof g);
        if (r != 0 || !sql) { fprintf(stderr, "holen r=%d %s\n", r, g); return 1; }
        fputs(sql, stdout); free(sql); return 0;
    }
    if (argc != 6 || strcmp(argv[1], "eintragen")) return 2;
    static char sql[60000]; FILE *f = fopen(argv[5], "rb"); if (!f) return 2;
    size_t n = fread(sql, 1, sizeof sql - 1, f); fclose(f); sql[n] = 0;
    int r = sicherung_db_eintragen(argv[2], argv[3], argv[4], sql, &z, g, sizeof g);
    printf("ERGEBNIS r=%d zeilen=%d grund=%s\n", r, z, g);
    return 0;
}
