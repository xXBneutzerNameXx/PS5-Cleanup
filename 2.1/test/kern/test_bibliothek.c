/* PS5 Cleanup - Test "nur Bibliothek" (NEU 2.1, F-081; Rückmeldungen #3640, #3643 und 125 ältere): Sony lässt bei einem gekauften Spiel nach dem eigenen
 * Deinstallieren den Eintrag der Bibliothek stehen und manchmal einen leeren Ordner. Das ist keine tote Kachel: Cleanup bietet nur die Reste an, fragt Sony
 * nicht und ändert app.db nicht.   test_bibliothek <baum> [loeschen]
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later */
#include "../../kern/kern.h"
#include "../../db/db_lesen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int fehler = 0; static const char *W; static kern *K; static arena *A0; static bool alt;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void melde(void *c, const char *z) { (void)c; printf("LOG: %s\n", z); }
typedef struct { kern *k; void (*zeile)(struct kern *, const char *, const char *, const char *); } ctx;
static bool verschwinden = false;   /* NEU 2.1 (Prüfung 812 P3-2): zwischen der Spieleliste und der Leer-Prüfung ist ein Ordner der M.2 plötzlich weg (Laufwerk ausgehängt) */
static void cb(void *c, const char *t, const char *f, const char *w) { ctx *x = c; x->zeile(x->k, t, f, w); }
static void listen(struct kern *k, void (*zeile)(struct kern *, const char *, const char *, const char *))   /* wie plattform_appinfo_lesen */
{
    ctx c = { k, zeile }; const char *g = "", *q = VERB(k->a, W, "/system_data/priv/mms");
    if (verschwinden && rename(VERB(k->a, W, "/mnt/ext1/user/app/CUSA20026"), VERB(k->a, W, "/mnt/ext1/weg_CUSA20026"))) printf("FAIL Ordner nicht beiseite\n");
    if (db_appinfo_angaben(k->a, q, cb, &c, &g) < 0) printf("FAIL appinfo.db %s\n", g);
    if (db_appdb_titel(k->a, q, cb, &c, &g) < 0) printf("FAIL app.db %s\n", g);
    db_spielstand_alle(k->a, W, cb, &c, NULL, NULL);
}
static eintrag *mit_pfad(const char *p) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], p)) return f; } return NULL; }
static bool da(const char *p) { struct stat s; return stat(VERB(A0, W, p), &s) == 0; }
static const char *z(const eintrag *f) { return f ? a_fmt(A0, "Bereich %d, %s%s", f->Kat, f->NurLeer ? "nur leerer Ordner, " : f->KachelId ? "KACHEL, " : "", f->Text) : "nicht angeboten"; }
static void listenzeile(struct kern *k, const char *t, const char *f, const char *w) { (void)k; (void)t; (void)f; (void)w; }
static bool nein(void *c) { (void)c; return false; }
static int stand(const char *id) { const char *g = ""; return db_kennung_in_appdb(A0, VERB(A0, W, "/system_data/priv/mms"), id, &g); }
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    W = argv[1]; A0 = arena_neu(); alt = argc > 2 && !strcmp(argv[2], "alt"); bool seiten = argc > 2 && !strcmp(argv[2], "seiten"), loeschen = seiten || (argc > 2 && !strcmp(argv[2], "loeschen"));
    datei_optionen o = { .wurzel = W, .sortiert = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde; K->appinfo_lesen = listen;
    if (argc > 2 && !strcmp(argv[2], "weg")) {
        verschwinden = true;
        VERSUCHE { kern_suche_funde(K); } FANGE { printf("INFO Suche angehalten: %s\n", ausn_text); } ENDE_VERSUCHE;
        eintrag *f = mit_pfad("/mnt/ext1/user/app/CUSA20026"); pruefe(!f || !f->NurLeer, a_fmt(A0, "Ordner mit Inhalt verschwindet beim Nachschauen: nie ein leerer Rest (%s)", z(f)));
        pruefe(mt_hat(&K->INSTALLIERT, "CUSA20026"), "er gilt weiter als Spiel, seine übrigen Daten nicht als Reste");
        f = mit_pfad("/mnt/ext1/user/app/PPSA20021"); pruefe(f && f->NurLeer, a_fmt(A0, "Gegenprobe: ein wirklich leerer Ordner bleibt ein Rest (%s)", z(f)));
        printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
    }
    setenv("RMDA", "1", 1); setenv("UNINSTALL", "ok", 1);
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche abgebrochen: %s\n", ausn_text); printf("FEHLERZAHL 1\n"); return 1; } ENDE_VERSUCHE;
    if (getenv("ZEIGE")) for (int i = 0; i < K->Funde.n; i++) printf("  %s | %s\n", z(K->Funde.e[i]), sl_join(A0, &((eintrag *)K->Funde.e[i])->PfadeBasis, " | "));
    static const struct { const char *id, *neben, *was; } R[] = {
        { "CUSA20002", NULL, "nichts daneben" }, { "CUSA20003", "/user/system/share/CUSA20003", "Freigabe-Einstellungen" },
        { "PPSA20004", "/user/appmeta/addcont/PPSA20004", "Zusatzinhalt-Infos" }, { "CUSA20005", "/user/download/CUSA20005", "App-Daten" },
        { "CUSA20006", "/user/patch/CUSA20006", "Update" }, { "CUSA20007", "/user/addcont/CUSA20007", "Zusatzinhalt" },
        { "CUSA20008", "/user/system/share/CUSA20008", "Freigabe-Einstellungen, steht in einer Spieleliste" },
        { "CUSA20009", "/user/system/share/CUSA20009", "Sony kennt ihn gar nicht" } };
    printf("== 1. Titel nur in der Bibliothek, leerer Ordner\n");
    for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) {
        eintrag *f = mit_pfad(VERB(A0, "/user/app/", R[i].id)), *n = R[i].neben ? mit_pfad(R[i].neben) : NULL;
        pruefe(f && f->NurLeer && f->Kat == 5 && !f->KachelId && !f->Gesperrt, a_fmt(A0, "%s (%s): leerer Ordner als Rest, nicht als Spiel (%s)", R[i].id, R[i].was, z(f)));
        if (R[i].neben) pruefe(n && n != f && !n->NurLeer && !n->KachelId && !n->Gesperrt, a_fmt(A0, "%s: %s bleibt wählbar, als eigener Rest (%s)", R[i].id, R[i].was, z(n)));
        pruefe(!mt_hat(&K->INSTALLIERT, R[i].id), a_fmt(A0, "%s gilt nicht als installiert", R[i].id));
    }
    static const struct { const char *pfad, *neben; } E[] = {   /* NEU 2.1 (F-120, #4215): M.2 und erweiterter USB-Speicher */
        { "/mnt/ext1/user/app/PPSA20021", NULL }, { "/mnt/ext1/user/app/CUSA20022", "/mnt/ext1/user/patch/CUSA20022" }, { "/mnt/ext1/user/app/CUSA20023", NULL },
        { "/user/app/CUSA20023", NULL }, { "/mnt/ext0/user/app/CUSA20024", NULL }, { "/mnt/ext1/user/app/CUSA20025", NULL } };
    printf("== 1b. dasselbe auf der M.2 und dem USB-Speicher\n");
    for (unsigned i = 0; i < sizeof E / sizeof E[0]; i++) {
        eintrag *f = mit_pfad(E[i].pfad), *n = E[i].neben ? mit_pfad(E[i].neben) : NULL; char id[10]; const char *x = strrchr(E[i].pfad, '/') + 1, *sn = f ? kern_leerer_spielordner(A0, f, id) : NULL;
        pruefe(f && f->NurLeer && f->Kat == 5 && !f->KachelId && !f->Gesperrt, a_fmt(A0, "%s: leerer Ordner als Rest, nicht als Spiel (%s)", E[i].pfad, z(f)));
        pruefe(sn && !strcmp(id, x) && strstr(sn, x) && strstr(sn, " ("), a_fmt(A0, "%s: als leerer Spielordner erkannt (%s)", E[i].pfad, sn ? sn : "-"));
        if (E[i].neben) pruefe(n && n != f && !n->NurLeer && !n->KachelId && !n->Gesperrt, a_fmt(A0, "%s bleibt wählbar, als eigener Rest (%s)", E[i].neben, z(n)));
        pruefe(!mt_hat(&K->INSTALLIERT, x), a_fmt(A0, "%s gilt nicht als installiert", x));
    }
    { eintrag *f = mit_pfad("/user/download/CUSA20024"); pruefe(f && !f->NurLeer && !f->KachelId && !f->Gesperrt && strstr(f->Text, "ohne installierte App"), a_fmt(A0, "USB-Speicher: die App-Daten daneben stehen als eigener Rest (%s)", z(f)));
      f = mit_pfad("/system_data/httpcache/nobackup/CUSA20024"); pruefe(f && strstr(f->Text, "nicht mehr installierten"), a_fmt(A0, "USB-Speicher: sein Web-Zwischenspeicher gehört zu keiner installierten App mehr (%s)", z(f))); }
    { eintrag *f = mit_pfad("/mnt/ext0/user/patch/CUSA20024"); pruefe(f && f == mit_pfad("/mnt/ext0/user/app/CUSA20024"), a_fmt(A0, "leerer Update-Ordner geht mit dem leeren Spielordner (%s)", z(f))); }
    printf("== 2. Gegenproben: hier bleibt es beim bisherigen Weg\n");
    { eintrag *f = mit_pfad("/mnt/ext1/user/app/CUSA20026"); pruefe(f && f->Kat == 1 && !f->NurLeer, a_fmt(A0, "M.2, Ordner nicht leer: kein leerer Rest (%s)", z(f)));
      if (!alt) { f = mit_pfad("/mnt/ext1/user/app/CUSA20027"); pruefe(f && f->Kat == 1 && f->KachelId && !f->NurLeer, a_fmt(A0, "M.2, laut Sony installiert, Ordner leer: weiter eine Kachel (%s)", z(f))); }
      f = mit_pfad("/user/app/CUSA20028"); pruefe(f && !f->NurLeer, a_fmt(A0, "intern leer, auf der M.2 nicht: der interne Ordner ist kein leerer Rest (%s)", z(f)));
      static const char *const V[3] = { "/user/app/CUSA20030", "/mnt/ext1/user/app/CUSA20030", "/mnt/ext0/user/app/CUSA20030" };
      for (int i = 0; i < 3; i++) { f = mit_pfad(V[i]); pruefe(!f || !f->NurLeer, a_fmt(A0, "%s ist eine Verknüpfung: kein leerer Ordner (%s)", V[i], z(f))); }
      f = mit_pfad("/mnt/ext1/user/app/CUSA20029"); pruefe(!f || !f->NurLeer, a_fmt(A0, "M.2, eine Datei statt eines Ordners: kein leerer Ordner (%s)", z(f)));
      f = mit_pfad("/mnt/ext1/user/app/CUSA20028"); pruefe(f && f->Kat == 1 && !f->NurLeer, a_fmt(A0, "intern leer, auf der M.2 nicht: das Spiel auf der M.2 bleibt ein Spiel (%s)", z(f))); }
    { eintrag *f = mit_pfad("/user/app/CUSA20001"); pruefe(f && f->Kat == 1 && f->KachelId && !f->NurLeer, a_fmt(A0, "installiertes Spiel bleibt ein Spiel (%s)", z(f)));
      f = mit_pfad("/user/app/CUSA20010"); pruefe(f && f->Kat == 1 && !f->NurLeer, a_fmt(A0, "Ordner nicht leer: kein leerer Rest (%s)", z(f)));
      if (!alt) { f = mit_pfad("/user/app/CUSA20011"); pruefe(f && f->Kat == 1 && f->KachelId && !f->NurLeer, a_fmt(A0, "laut Sony installiert, Ordner leer: weiter eine Kachel (%s)", z(f))); } }
    { eintrag *f = mit_pfad("/user/app/CUSA20014"), *n = mit_pfad("/user/addcont/CUSA20014");   /* Schwester-Fassung: das installierte CUSA20001 nennt ihn (SERVICE_ID_ADDCONT_ADD_1) */
      pruefe(f && f->NurLeer && !n, a_fmt(A0, "Zusatzinhalt, den ein installiertes Spiel mitbenutzt, wird nicht als Rest angeboten (Ordner: %s, Zusatzinhalt: %s)", z(f), z(n))); }
    printf("== 3. Sonys Datenbank: installiert, nur Bibliothek, gar nicht\n");
    pruefe(stand("CUSA20001") == 1, a_fmt(A0, "installiert: 1 (%d)", stand("CUSA20001")));
    pruefe(stand("CUSA20002") == 2, a_fmt(A0, "nur Bibliothek: 2 (%d)", stand("CUSA20002")));
    pruefe(stand("CUSA20008") == 2, a_fmt(A0, "Bibliothek und Spieleliste: 2 (%d)", stand("CUSA20008")));
    pruefe(stand("CUSA20009") == 0, a_fmt(A0, "Sony kennt ihn nicht: 0 (%d)", stand("CUSA20009")));
    if (!alt) pruefe(stand("CUSA20011") == 1, a_fmt(A0, "Kachel ohne Zeile in tbl_contentinfo: 1 (%d)", stand("CUSA20011")));
    if (seiten) {   /* NEU 2.1 (F-088, #3674) */
        printf("== 3b. Sonys Datenbank mit unbenutzten Seiten: lesen ja, ändern nie\n");
        const char *g = "", *g2 = ""; ctx c = { K, listenzeile };
        int n = db_appdb_titel(A0, VERB(A0, W, "/system_data/priv/mms"), cb, &c, &g);
        pruefe(n > 0 && strstr(g, "3 unbenutzte Seiten"), a_fmt(A0, "Titel-Liste gelesen, das Protokoll nennt den Zustand (%d Titel, %s)", n, g));
        pruefe(db_kennung_in_appdb(A0, VERB(A0, W, "/system_data/priv/mms_viele"), "CUSA20002", &g) == 2, a_fmt(A0, "150 unbenutzte Seiten: auch lesbar (%s)", g));
        pruefe(db_kennung_in_appdb(A0, VERB(A0, W, "/system_data/priv/mms_defekt"), "CUSA20002", &g2) == -1 && strstr(g2, "index ix_name") && !strstr(g2, "never used"), a_fmt(A0, "Gegenprobe: ein echter Fehler hinter 150 unbenutzten Seiten bleibt ein Fehler (%s)", g2));
    }
    printf("== 4. Namen aus Sonys Bibliothek\n");
    static const char *const N[][3] = { { "/user/app/CUSA20003", "Rest mit Freigaben" }, { "/user/patch/CUSA20006", "Rest mit Update" }, { "/user/addcont/CUSA20007", "Rest mit Zusatzinhalt" }, { "/user/download/CUSA20005", "Rest mit App-Daten" },
        { "/user/app/CUSA20010", "Ordner nicht leer" }, { "/user/download/PPSA20012", "Der richtige Spielname" }, { "/user/download/PPSA20013", "Name nur im Katalog" },
        { "/user/download/PPSA28000", "The Blood of Dawnwalker" }, { "/user/download/PPSA24702", "Digimon Story Time Stranger" }, { "/user/download/PPSA19534", "Battlefield™ 6" }, { "/user/download/CUSA09216", "Die Sims™ 4" }, { "/user/download/ZZZZ00001", "Nur dieser Name" } };
    for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++) { eintrag *f = mit_pfad(N[i][0]); pruefe(f && strstr(f->Text, N[i][1]) && !strstr(f->Text, "unbekannt") && !strstr(f->Text, "Rebel"), a_fmt(A0, "%s heißt \"%s\" (%s)", N[i][0], N[i][1], z(f))); }
    if (loeschen) {
        printf("== 5. Löschen: alle Reste dieser Titel, sonst nichts\n");
        K->simulation = false; int n = 0;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false; for (unsigned j = 0; j < sizeof R / sizeof R[0]; j++) if (f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], R[j].id)) f->Wahl = true;
            for (unsigned j = 0; j < sizeof E / sizeof E[0]; j++) if (f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], strrchr(E[j].pfad, '/') + 1)) f->Wahl = true;
            if (f->Wahl) n++; }
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        printf("INFO %d gewählt, Fehler %d, teilweise %d, unverändert %d\n", n, e.Fehler, e.Teilweise, e.Unveraendert);
        pruefe(n == 22 && e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0, "alles Gewählte ohne Meldung gelöscht");
        for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) pruefe(!da(VERB(A0, "/user/app/", R[i].id)) && (!R[i].neben || !da(R[i].neben)), a_fmt(A0, "%s: alle Reste weg", R[i].id));
        for (unsigned i = 0; i < sizeof E / sizeof E[0]; i++) pruefe(!da(E[i].pfad) && (!E[i].neben || !da(E[i].neben)), a_fmt(A0, "%s: alle Reste weg", E[i].pfad));
        pruefe(da("/mnt/ext1/user/app/CUSA20026/rest.bin") && da("/mnt/ext1/user/app/CUSA20027") && da("/mnt/ext1/user/app/CUSA20028/rest.bin") && da("/user/app/CUSA20028") && !da("/user/download/CUSA20024") && da("/mnt/ext1/user/app") && da("/mnt/ext0/user/app"), "M.2 und USB-Speicher: alles andere ist noch da");
        pruefe(da("/user/app/CUSA20001/app.pkg") && da("/user/app/CUSA20010/rest.bin") && da("/user/app/CUSA20011") && da("/user/download/PPSA20012") && da("/user/addcont/CUSA20014/ABCDEFGH00000003/ac.pkg"), "alles andere ist noch da");
    }
    printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
}
