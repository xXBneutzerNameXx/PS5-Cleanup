/* PS5 Cleanup 2.1 - NEU 31.12.2026 (Prüfung 799): welche Zeile einer Meldung von integrity_check ins Protokoll kommt (db/db_unbenutzt.h) */
#include "../../db/db_unbenutzt.h"
static int f = 0;
static void pruefe(int ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) f++; }
int main(void)
{
    pruefe(db_nur_unbenutzt("*** in database main ***\nPage 90: never used\nPage 93: never used") == 2 && db_nur_unbenutzt("Page 90: never used\nTree 2 page 2: btreeInitPage() returns error code 11") == 0
           && db_nur_unbenutzt("Page 90: never usedx") == 0 && db_nur_unbenutzt("ok") == 0 && db_nur_unbenutzt("") == 0, "nur unbenutzte Seiten zählen, jede andere Zeile nicht");
    const char *z = "*** in database main ***\nTree 2 page 2: erster Fehler\nTree 5 page 9: zweiter Fehler"; char b[200];
    pruefe(!strcmp(db_erster_fehler(z, b, sizeof b), "Tree 2 page 2: erster Fehler"), b);
    z = "*** in database ai ***\nPage 7: never used\nPage 8: never used\nrow 3 missing from index x"; pruefe(!strcmp(db_erster_fehler(z, b, sizeof b), "row 3 missing from index x"), b);
    pruefe(!strcmp(db_erster_fehler("wrong # of entries in index y", b, sizeof b), "wrong # of entries in index y"), b);
    pruefe(!strcmp(db_erster_fehler(NULL, b, sizeof b), "?") && !strcmp(db_erster_fehler("Page 7: never used", b, sizeof b), "Page 7: never used"), "keine Meldung / nur Seiten");
    printf("FEHLERZAHL %d\n", f); return f ? 1 : 0;
}
