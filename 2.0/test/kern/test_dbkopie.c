/* PS5 Cleanup 2.0 - NEU 30.12.2026 (E-3012-03): Kopien von Sonys App-Datenbank im Unterordner eines Programms stehen für sich (dbkopie_baum.py).
 * Nur nachgebildete Dateisysteme - nie eine PS5.   test_dbkopie <w> <Variante> */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static arena *A0; static kern *K; static const char *W; static int fehler;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static bool da(const char *v) { struct stat st; return stat(VERB(A0, W, v), &st) == 0; }
static bool ja(void *c) { (void)c; return true; }
static bool suche(void)
{
    static datei_optionen o; memset(&o, 0, sizeof o); o.wurzel = W; o.sortiert = true; K = kern_neu(zugriff_datei(&o));
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche: %s\n", ausn_text); return false; } ENDE_VERSUCHE;
    return true;
}
static eintrag *mit(const char *p) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], p)) return f; } return NULL; }
static const char *z(const eintrag *f) { return f ? kern_zeile(A0, f) : "nicht da"; }
static bool block_gleich(const eintrag *a, const eintrag *b) { return a && b && !strcmp(ablauf_block_schluessel(A0, a), ablauf_block_schluessel(A0, b)); }
static void loesche(const char *was)
{
    int n = 0; for (int i = 0; i < K->Funde.n; i++) n += ((eintrag *)K->Funde.e[i])->Wahl;
    ergebnis r = kern_fuehre_loeschung(K, ja, NULL); pruefe(n > 0 && r.Fehler == 0, a_fmt(A0, "%s: %d Einträge gelöscht, %d Fehler", was, n, r.Fehler));
}
#define U "/user/data/ps5upload"
#define B1 "/dbcopy/backup-dbr-1798578366"
#define B2 "/dbcopy/backup-dbr-1798631992"
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    setvbuf(stdout, NULL, _IOLBF, 0); A0 = arena_neu(); W = argv[1]; const char *v = argv[2]; if (!suche()) return 1;
    const bool kachel = !strcmp(v, "kachel"), ohne = !strcmp(v, "ohne"), leer = !strcmp(v, "leer"), falsch = !strcmp(v, "falsch");
    if (!strcmp(v, "eigen")) {   /* Prüfung 787 P2: Kopie eines Programms mit Kachel */
        eintrag *g = mit(U "/db-backup/2026-12-01"), *ka = mit("/user/app/PSUP00001"), *up = mit(U "/save-backups");
        pruefe(g && ka && up && g != up && up->ToolKachel == ka, a_fmt(A0, "%s: Kopie steht für sich (%s | %s)", v, z(g), z(up)));
        if (!g || !ka) goto ende;
        pruefe(kern_db_sicherung(g) && g->Rot && ablauf_block_nur_einzeln(g), "... rot, nur einzeln, der Block-Haken lässt sie aus");
        kern_waehle_komplett(K, false, false);
        pruefe(g->Wahl && strstr(kern_endgueltig_satz(K, A0), "deine Sicherung von Sonys App-Datenbank (ps5upload)"), a_fmt(A0, "... Alles bereinigen nennt sie vorher (%s)", kern_endgueltig_satz(K, A0)));
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        ka->Wahl = up->Wahl = true; loesche("PS5 Upload samt Daten"); pruefe(da(U "/db-backup/2026-12-01/app.db") && !da(U "/save-backups"), "... die Kopie bleibt liegen");
        goto ende;
    }
    if (!strcmp(v, "viele")) {
        int n = 0; for (int i = 0; i < 260; i++) { eintrag *g = mit(a_fmt(A0, "/user/data/katzenwerk/backup/n%03d", i)); n += g && kern_db_sicherung(g) && g->PfadeBasis.n == 1; }
        pruefe(n == 260, a_fmt(A0, "%s: alle 260 Kopien stehen für sich (%d)", v, n)); goto ende;
    }
    if (!strcmp(v, "anderes") || falsch) {
        const char *k = "/user/data/katzenwerk"; eintrag *r = mit("/user/data/katzenwerk/katze.cfg"), *g = mit("/user/data/katzenwerk/dbcopy/backup-dbr-1798578366");
        if (falsch) { pruefe(!g && mit(k) && mit(k)->PfadeBasis.n == 1, a_fmt(A0, "%s: app.db ohne echten Inhalt oder hinter einer Verknüpfung ist keine Kopie - der Ordner bleibt ein Eintrag (%s)", v, z(mit(k)))); goto ende; }
        pruefe(g && r && g != r && kern_db_sicherung(g) && g->Rot && ablauf_block_nur_einzeln(g) && !r->Rot, a_fmt(A0, "%s: Kopie im Ordner eines unbekannten Programms für sich, nur einzeln (%s | Rest: %s)", v, z(g), z(r)));
        r->Wahl = true; loesche("nur der Rest"); pruefe(da("/user/data/katzenwerk/dbcopy/backup-dbr-1798578366/app.db") && !da("/user/data/katzenwerk/katze.cfg"), "... die Kopien bleiben liegen");
        goto ende;
    }
    eintrag *g1 = mit(U B1), *g2 = mit(U B2), *kl = mit(U "/dbcopy/dbr_last_run.log"), *elf = mit("/user/data/pldmgr/payloads/local/ps5_db_restore"), *up = mit(U "/save-backups"), *ka = mit("/user/app/PSUP00001");
    pruefe(g1 && g2 && g1 != g2 && g1->PfadeBasis.n == 1 && g2->PfadeBasis.n == 1, a_fmt(A0, "%s: jede Sicherung steht für sich (%s | %s)", v, z(g1), z(g2)));
    if (!g1 || !g2) goto ende;
    pruefe(kern_db_sicherung(g1) && g1->Rot && ablauf_block_nur_einzeln(g1) && !g1->ToolKachel, "... rot, nur einzeln, der Block-Haken lässt sie aus");
    pruefe(strstr(z(g1), "ps5-db-restore – Sicherung von Sonys App-Datenbank (29.12.2026") && strstr(kern_art_info(A0, g1), "Liste deiner Spiele") && !strstr(z(g1), "ps5upload"), "... mit dem Namen des Programms, das sie angelegt hat, und dem Tag");
    pruefe(kl && kl->PfadeBasis.n == 2 && !kl->Rot && kl == mit(U "/ps5_db_restore_titles.txt") && block_gleich(kl, g1) && block_gleich(g1, g2), a_fmt(A0, "... Protokoll und Spieleliste in einer Zeile, alles in einem Block (%s)", z(kl)));
    pruefe(leer ? !elf : (elf && block_gleich(elf, g1) && !elf->Begleit), a_fmt(A0, "... die Programmdatei führt den Block an (%s)", z(elf)));
    pruefe((kachel || ohne) ? up && up->Rot && !block_gleich(up, g1) && strstr(z(up), "ps5upload") : !up && !mit(U), a_fmt(A0, "... PS5 Upload bleibt davon getrennt (%s)", (kachel || ohne) ? z(up) : "kein Eintrag, weil nichts von PS5 Upload da ist"));
    if (kachel) pruefe(ka && up->ToolKachel == ka, "... und seine Daten stehen weiter bei seiner Kachel");
    if (kachel || ohne) {
        if (ka) ka->Wahl = true;
        up->Wahl = true; loesche("PS5 Upload samt Daten"); pruefe(!da(U "/save-backups") && !da(U "/settings.json") && da(U B1 "/app.db") && da(U B2 "/appinfo.db") && da(U "/dbcopy/dbr_last_run.log"), "... die Sicherungen von ps5-db-restore bleiben liegen");
        if (!suche()) return 1;
    }
    kern_waehle_komplett(K, false, false); g1 = mit(U B1);
    pruefe(g1 && g1->Wahl && strstr(kern_endgueltig_satz(K, A0), "deine Sicherung von Sonys App-Datenbank (ps5-db-restore)"), a_fmt(A0, "Alles bereinigen nimmt sie mit und nennt sie vorher (%s)", kern_endgueltig_satz(K, A0)));
    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
    g1 = mit(U B1); g2 = mit(U B2); kl = mit(U "/dbcopy/dbr_last_run.log"); if (!g1 || !g2 || !kl) { pruefe(false, "zweite Suche"); goto ende; }
    g2->Wahl = true; loesche("eine einzelne Sicherung"); pruefe(!da(U B2) && da(U B1 "/app.db"), "... nur diese eine ist weg");
    if (!suche()) return 1;
    g1 = mit(U B1); kl = mit(U "/dbcopy/dbr_last_run.log"); if (g1) g1->Wahl = true; if (kl) kl->Wahl = true;
    loesche("der Rest von ps5-db-restore"); pruefe(!da(U), "... und der leere Ordner geht mit weg");
ende:
    printf("FEHLERZAHL %d (%s)\n", fehler, v); return fehler ? 1 : 0;
}
