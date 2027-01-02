/* PS5 Cleanup - Test "PKG- und ELF-Dateien bei ihrem Spiel bzw. Programm" (PS5-Test 06.11.2026, Befunde 2, 12 und 14;
 * da_Chris86 17:47: "Jede ELF-Datei ... das muss ja überall sein. Also, das soll schon sauber geordnet sein, unabhängig, ob es
 * installiert ist oder nicht. Aber vor allem, wenn installiert ist, dann soll die dazugehörige ELF auch mit aufgelistet werden.")
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *   test_zuordnung <hier> 0   Fälle (Testbaum zuordnung_baum.py), danach ein Löschlauf auf dem Testbaum
 *   test_zuordnung <hier> 2   2000 PKG-Dateien: alle gefunden, zusammengefasst, Laufzeit
 *   test_zuordnung <hier> 4   NEU 1.0.9 (#145): ProsperoStore mit unlesbarem journal.json (Testbaum zuordnung_baum.py store_kaputt)
 *   test_zuordnung <hier> 5   NEU 1.0.9 (Codex-Prüfung 137): ProsperoStore ohne journal.json (store_ohne_journal)
 *   test_zuordnung <hier> 6   NEU 1.0.9 (Codex-Prüfung 138): ProsperoStore mit journal.json ohne gültiges JSON (store_json_kaputt)
 * Nur nachgebildete Dateisysteme - nie eine PS5. Jede Prüfung druckt OK/FAIL, am Ende FEHLERZAHL. */
#ifndef PKG_EINZELN_MAX
#define PKG_EINZELN_MAX 40   /* wie kern/suche/pkg_dateisysteme.c */
#endif
#include "../../kern/ablauf.h"   /* kern.h und ablauf_block_schluessel */
#include "../../app/spielstand_db.h"   /* NEU 1.0.10: kachel_db_austragen (Sonys Datenbank im Test) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static char melde_sammel[8192]; static bool melde_sammeln = false;   /* NEU 1.8 (Prüfung 660 P3-4): Protokollzeilen für eine Prüfung mitschreiben */
static void melde_log(void *c, const char *t) { (void)c; if (getenv("ZEIGE")) printf("LOG: %s\n", t);
    if (melde_sammeln && t && strlen(melde_sammel) + strlen(t) + 2 < sizeof melde_sammel) { strcat(melde_sammel, t); strcat(melde_sammel, "\n"); } }
static kern *K; static arena *A0; static const char *W;
static bool ja(void *c) { (void)c; return true; }
static bool nie(void *c) { (void)c; return false; }
static void nichts(void *c, eintrag *f) { (void)c; (void)f; }
static bool da(const char *v) { struct stat st; return stat(VERB(A0, W, v), &st) == 0; }
static eintrag *mit_pfad(const char *p)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], p)) return f; }
    return NULL;
}
/* NEU 1.9 (datenordner_aufteilen): der Eintrag eines aufgeteilten Datenordners p (was nicht in einem Sammelordner lag) bzw. ein Ding daraus */
static eintrag *ordner_rest(const char *p)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->ToolOrdner && !f->AusOrdner && !strcmp(f->ToolOrdner, p) && f->PfadeBasis.n > 0) return f; }
    return NULL;
}
static eintrag *teil_in(const char *p)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->AusOrdner && f->ToolOrdner && !strcmp(f->ToolOrdner, p)) return f; }
    return NULL;
}
static const char *z(const eintrag *f);
/* NEU 1.4 (#312): Eintrag, dessen Pfad p ist oder p enthält (Ordner darüber) */
static eintrag *enthalten(const char *p)
{
    size_t n = strlen(p);
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) { const char *q = f->PfadeBasis.e[j]; size_t m = strlen(q);
        if (!strcmp(q, p) || (m < n && !strncmp(q, p, m) && p[m] == '/')) return f; } }
    /* NEU 1.9 (datenordner_aufteilen): ein Sammelordner (backups, saves ...) ist in seine Dinge zerlegt - der Eintrag eines Dings darin */
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) { const char *q = f->PfadeBasis.e[j];
        if (strlen(q) > n && !strncmp(q, p, n) && q[n] == '/') return f; } }
    return NULL;
}
static bool zeile_mit(const char *t) { for (int i = 0; i < K->Funde.n; i++) if (strstr(z(K->Funde.e[i]), t)) return true; return false; }
static eintrag *kachel(const char *id)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->KachelId && !strcmp(f->KachelId, id)) return f; }
    return NULL;
}
static const char *z(const eintrag *f) { return f ? kern_zeile(A0, f) : "nicht gefunden"; }
static kblock *block_mit(int kat, const eintrag *f, int *n_teile)
{
    kblock *b; int nb = kern_bloecke(K, A0, kat, SORT_AZ, &b);
    for (int i = 0; i < nb; i++) for (int j = 0; j < b[i].teile.n; j++) if (b[i].teile.e[j] == f) { *n_teile = b[i].teile.n; return &b[i]; }
    *n_teile = 0; return NULL;
}

/* NEU 1.0.10: steht das Spiel (Kennung, Steam-App-Nummer) in Playdens Listen? */
static const char *lies_datei(const char *p)
{
    static char b[1 << 16]; FILE *f = fopen(VERB(A0, W, p), "rb"); if (!f) return NULL;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; return b;
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 15:19): ps4mount nachgestellt - holt die Stopp-Datei ab und schreibt wie das echte (gasb07/ps4mount src/main.c) */
#include <pthread.h>
static volatile int p4m_art = 0;   /* 0 = läuft nicht, 1 = beendet sich, 2 = weigert sich (Spiel offen), 3 = beendet sich wie der PS4Mount aus PS5-Cooling-Center (NEU 1.3),
                                       4 = weigert sich wegen PS5 Cleanup selbst als App (NEU 1.8, #1637) */
static volatile int p4m_aus = 0;
static void *p4m_faden(void *x)
{
    (void)x;
    while (!p4m_aus) {
        const char *st = VERB(A0, W, "/user/data/ps4mount/stop");
        if (p4m_art && access(st, F_OK) == 0) {
            usleep(300000); unlink(st);
            FILE *f = fopen(VERB(A0, W, "/user/data/ps4mount/log.txt"), "a");
            if (f) { fputs(p4m_art == 1 ? "[notify] PS4Mount v1.2 stopped: the games are unmounted\n" : p4m_art == 3 ? "2026-11-21 10:37:04.328 [notify] PS4Mount wurde beendet\n2026-11-21 10:37:04.328 [main] worker stopped\n"
                         : p4m_art == 4 ? "[main] not stopped: Close PSCL00001 before stopping PS4Mount\n[notify] PS4Mount v1.2 not stopped: Close PSCL00001 before stopping PS4Mount\n"
                         : "[main] not stopped: Close Wolkenreise before stopping PS4Mount\n[notify] PS4Mount v1.2 not stopped: Close Wolkenreise before stopping PS4Mount\n", f); fclose(f); }
        }
        usleep(100000);
    }
    return NULL;
}
static bool pl_hat(const char *id, const char *app)
{
    const char *j = lies_datei("/user/data/playden/runtime-state/installs.json"); bool in = j && strstr(j, VERB(A0, "\"", id, "\""));
    const char *g = lies_datei("/user/data/playden-games/.playden-games");
    bool zeile = g && (!strncmp(g, VERB(A0, app, "\t"), strlen(app) + 1) || strstr(g, VERB(A0, "\n", app, "\t")));
    return in && zeile;
}
static int pl_vor_n; static void pl_vor(void) { pl_vor_n++; }   /* F-130 */
static const eintrag *NOCHMAL_A, *NOCHMAL_B;
static bool nochmal_cb(void *c, const eintrag *f) { (void)c; return f == NOCHMAL_A || f == NOCHMAL_B; }
static bool pl_liste_gut(void)   /* nach dem Austragen: genau ein Eintrag und eine Reservierung weniger, alles andere Byte für Byte gleich */
{
    static const char soll[] = "{\"schema_version\":1,\"next_runtime_number\":3000000,\"reservations\":[{\"install_id\":\"steam-223850\",\"title_id\":\"FAKE78001\"},{\"install_id\":\"steam-1010\",\"title_id\":\"FAKE78010\"},{\"install_id\":\"steam-1012\",\"title_id\":\"FAKE78012\"},{\"install_id\":\"steam-1013\",\"title_id\":\"FAKE78013\"},{\"install_id\":\"gog-1454587428\",\"title_id\":\"FAKE78014\"},{\"install_id\":\"neu-77\",\"title_id\":\"FAKE78015\"},{\"install_id\":\"local-545e3a07-f56f-4bfb-b64a-b4ebf8994d21\",\"title_id\":\"FAKE78016\"},{\"install_id\":\"local-9186ac93-dc58-4d8b-86fb-239563627a32\",\"title_id\":\"FAKE78017\"},{\"install_id\":\"local-3c3c3c3c-0001-4222-8333-444455556666\",\"title_id\":\"FAKE78018\"}],\"installs\":["
        "{\"install_id\":\"steam-223850\",\"title_id\":\"FAKE78001\",\"app_id\":223850,\"install_path\":\"/data/playden-games/223850\",\"data_root\":\"/data/playden/games/steam-223850\",\"state\":\"ready\",\"last_failure\":null,\"journal\":null,\"size\":12345678901234567890},"
        "{\"title_id\":\"FAKE78003\"";
    const char *j = lies_datei("/user/data/playden/runtime-state/installs.json");
    if (!j || strncmp(j, soll, strlen(soll)) != 0) { printf("  installs.json danach: %.400s\n", j ? j : "(fehlt)"); return false; }
    const char *g = lies_datei("/user/data/playden-games/.playden-games");
    if (!g || strcmp(g, "223850\tinternal\t10224767053\n1010\tinternal\t5000\n1011\tinternal\t0\n1012\tinternal\t5000\n1013\tinternal\t5000\n1013\tinternal\t5000\ngog-14545874280\tinternal\t7\ngog-1454587428\tinternal\t5000\nneu-77\tinternal\t5000\nlocal-545e3a07-f56f-4bfb-b64a-b4ebf8994d21\tinternal\t5000\n") != 0) { printf("  .playden-games danach: %s\n", g ? g : "(fehlt)"); return false; }
    return true;
}
/* NEU 1.0.10: steht das Spiel noch irgendwo in Playdens Listen (Eintrag, Reservierung bzw. Zeile mit seinem Schlüssel)? */
static bool pl_irgendwo(const char *id, const char *app)
{
    const char *j = lies_datei("/user/data/playden/runtime-state/installs.json"), *g = lies_datei("/user/data/playden-games/.playden-games");
    return (j && strstr(j, VERB(A0, "\"", id, "\""))) || (g && (!strncmp(g, VERB(A0, app, "\t"), strlen(app) + 1) || strstr(g, VERB(A0, "\n", app, "\t"))));
}
/* NEU 1.0.10 (20:06): Sonys Titel-Liste im Test - nur die Kacheln ohne Dateien (sonst liest der Test keine app.db) */
static void test_appinfo(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert))
{
    zeile(k, "VERW71060", "APPDB", "u=1;l=2;t=0;h=0;x=0;g=0;c=cid:local:VERW71060;n=Verwaiste Kachel");
    zeile(k, "VERW71061", "APPDB", "u=1;l=2;t=0;h=0;x=0;g=0;c=cid:local:VERW71061;n=Mit Einhaengeordner");
    zeile(k, "VERW71062", "APPDB", "u=1;l=2;t=0;h=0;x=0;g=0;c=cid:local:VERW71062;n=Normal installiert");
    zeile(k, "VERW71063", "APPDB", "u=0;l=2;t=0;h=0;x=0;g=0;c=cid:local:VERW71063;n=System");
    zeile(k, "VERW71064", "APPDB", "u=1;l=2;t=0;h=0;x=0;g=0;c=cid:local:VERW71064;n=Sonys Kachel");   /* E-2712-24: ihr Bild liegt in push_resource */
    zeile(k, "CUSA77001", "APPDB", "u=1;l=0;t=0;h=0;x=0;g=0;c=cid:local:CUSA77001;n=Testrennen");   /* NEU 1.3: Name nur noch in Sonys Liste (zuordnung_baum.py) */
    zeile(k, "KOPI00001", "APPDB", "u=1;l=2;t=0;h=0;x=0;g=0;c=cid:local:KOPI00001;n=Kopie");   /* steht auch in der Test-Datenbank (kachel_db_baum.py) */
}
static int test_sony(const char *id) { return !strncmp(id, "VERW", 4) || !strcmp(id, "FAKE78012") || !strncmp(id, "KOPI0000", 8) ? 1 : !strncmp(id, "FAKE78", 6) ? 0 : -1; }   /* Playden-Spiele: nach dem Löschen nicht mehr bei Sony */
/* NEU 1.0.10 (21:56): Sonys Datenbank im Test - die echte Bereinigung (app/spielstand_db.c) auf einer nachgebauten app.db/appinfo.db */
static const char *KZ_ORDNER = NULL;
static antwort test_kachel_db(arena *a, const char *id, bool np)
{
    char g[1200] = "", v[300] = ""; int z = 0;
    int r = KZ_ORDNER ? kachel_db_austragen(KZ_ORDNER, id, np, &z, g, sizeof g, v, sizeof v) : -2;
    antwort x = { r == 0 ? 200 : 550, a_fmt(a, "%d %s", r == 0 ? 200 : 550, g), r != 0 && KZ_ORDNER && spielstand_db_anders() ? ANTW_ANDERS : 0 };   /* 2.1 */
    return x;
}
static eintrag *nur_liste(const char *id) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->PlNurListe && !strcmp(f->PlNurListe, id)) return f; } return NULL; }
/* E-2712-19: Antworten der Rückfrage nach selbst Hochgeladenem; die Abschlussfrage wird immer abgebrochen (hier wird nie gelöscht) */
static int HF_n, HF_mit; static bool HF_ja, HF_echt; static char HF_text[4000];
static bool hoch_frage(void *c, const char *text, const char *titel, const char *sicher, const char *gef)
{
    (void)c; (void)sicher; (void)gef;
    if (!strcmp(titel, "Selbst hochgeladene Programme")) { HF_n++; snprintf(HF_text, sizeof HF_text, "%s", text); return HF_ja; }
    if (!strcmp(titel, "Endgültig löschen?")) { HF_mit = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Wahl && kern_selbst_hochgeladen(f)) HF_mit++; } return HF_echt; }
    return true;
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "Aufruf: test_zuordnung <hier> 0|2|3\n"); return 2; }
    A0 = arena_neu();
    int lauf = atoi(argv[2]);
    W = a_fmt(A0, "%s/%s", argv[1], lauf >= 2 ? "w2" : "w");
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
    volatile int fe = 0;
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    /* wie in der Oberfläche: erst den Selbstschutz ermitteln (Codex-Prüfung 93 - eine Kopie von PS5 Cleanup liegt im Testbaum) */
    if (lauf == 0) { K->appinfo_lesen = test_appinfo; kern_ps4_sony_eingetragen = test_sony; zugriff_kachel_db = test_kachel_db; KZ_ORDNER = a_fmt(A0, "%s/kz", argv[1]); }   /* NEU 1.0.10: Kachel ohne Dateien */
    if (lauf == 15) { K->appinfo_lesen = test_appinfo; K->APPDB_FEHLER = true; }   /* Prüfung 761 P3-4: ein früheres Teil-Lesen darf nicht hängen bleiben */   /* F-031: Kachelbilder nur, wenn Sonys Titel-Liste gelesen ist und den Titel nicht mehr führt */
    VERSUCHE { kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); kern_suche_funde(K); }
    FANGE { printf("FAIL Suche abgebrochen: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (fe) { printf("FEHLERZAHL 1\n"); return 1; }
    double sek = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;

    {   /* immer: kein Pfad steht in zwei Einträgen */
        mtab gesehen = mt_neu(false); const char *dp = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) {
            if (mt_hat(&gesehen, f->PfadeBasis.e[j])) dp = f->PfadeBasis.e[j]; else mt_setze(A0, &gesehen, f->PfadeBasis.e[j], (void *)1); } }
        pruefe(!dp, a_fmt(A0, "kein Pfad in zwei Einträgen (%s)", dp ? dp : "-"));
    }
    {   /* NEU 1.8 (da_Chris86 12.12.2026, "Universell bitte"): immer - was im Block einer Kachel angezeigt wird, steht in ihrem Bereich */
        const eintrag *fk = NULL;
        for (int i = 0; i < K->Funde.n; i++) { const eintrag *f = K->Funde.e[i]; if (f->Erkannt && f->Begleit && f->Begleit->Kat != f->Kat) fk = f; }
        pruefe(!fk, a_fmt(A0, "angezeigt im Block einer Kachel = im Bereich dieser Kachel (%s)", fk ? z((eintrag *)fk) : "-"));
    }
    if (lauf == 13) {   /* NEU 1.8 (Blindtest 12.12.2026): übersetzt mit BELEG_DATEI_MAX=200000 */
        printf("== Große, hier nicht gelesene Programmdatei einer anderen App\n");
        eintrag *hk = kachel("PPSA99971"), *hd = mit_pfad("/user/data/zk-ablage"), *tk = kachel("PPSA99973"), *td = mit_pfad("/user/data/qx-ablage");
        if (getenv("TEST_OHNE_NENNT"))   /* Prüfung 668: ohne das Wissen des Rezepts bleibt er unsicher - die große Datei wurde hier wirklich nicht gelesen */
            pruefe(hk && hd && hd->ToolKachel != hk, a_fmt(A0, "Gegenprobe ohne Rezept-Wissen: nicht fest bei Hydrowerk - die große Datei blieb hier wirklich ungelesen (%s)", z(hd)));
        else
            pruefe(hk && hd && hd->ToolKachel == hk && !hd->Erkannt && hd->Kat == hk->Kat,
                   a_fmt(A0, "Daten-Ordner fest im Block seiner App, obwohl die große Programmdatei einer anderen App hier nicht gelesen wurde - das Rezept weiß, dass sie ihn nicht nennt (%s)", z(hd)));
        {   eintrag *rk = kachel("PPSA99975"), *rd = mit_pfad("/user/data/rx-ablage");
            pruefe(rk && rd && rd->ToolKachel != rk, a_fmt(A0, "Gegenprobe Groß/Klein: nennt die große Datei den Ordner in anderer Schreibweise, bleibt er unsicher (%s)", z(rd))); }
        pruefe(td && td->ToolKachel != tk && !(td->Begleit == tk && !td->Erkannt),
               a_fmt(A0, "Gegenprobe: nennt die nicht gelesene Datei den Ordner, bleibt die Zuordnung unsicher - nicht fest bei Tauwerk (%s)", z(td)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 14) {   /* NEU 1.9 (Zuordnungs-Test 16.12.2026): Spuren im Ordner selbst, Wörter-Vergleich mit dem Kachelnamen */
        printf("== Selbstauskunft der Ordner (Programmdatei nicht auf der Konsole)\n");
        eintrag *sk = kachel("PPSA99981"), *qk = kachel("PPSA99982"), *mk = kachel("PPSA99983");
        eintrag *pw = mit_pfad("/user/data/patchwerk"), *zx = mit_pfad("/user/data/zxfr"), *qf = mit_pfad("/user/data/qq-fg");
        eintrag *ql = mit_pfad("/user/data/qq-framegen-logs"), *qc = mit_pfad("/user/data/QX-Cooling-Center");
        eintrag *wi = mit_pfad("/user/data/wirr-ordner"), *bi = mit_pfad("/user/data/binaer-ordner"), *mc = mit_pfad("/user/data/dungeons");
        eintrag *sw = mit_pfad("/user/data/startwerk");
        pruefe(sk && sw && (sw->ToolKachel == sk || sw->Begleit == sk), a_fmt(A0, "Startwerks eigener Ordner bleibt bei Startwerk (%s)", z(sw)));
        pruefe(pw && pw->Begleit != sk && pw->ToolKachel != sk && pw->SelbstName && !strcmp(pw->SelbstName, "Patchwerk") && strstr(z(pw), "Patchwerk"),
               a_fmt(A0, "Ordner, den Startwerk nur kennt, nennt sich selbst \"Patchwerk\": nicht bei Startwerk, der Name steht in der Zeile (%s)", z(pw)));
        pruefe(zx && zx->SelbstName && !strcmp(zx->SelbstName, "ZXFR Framegen") && strstr(z(zx), "ZXFR Framegen"), a_fmt(A0, "Tool ohne Kachel: Name aus der ersten Zeile seines Protokolls (%s)", z(zx)));
        pruefe(ql && qf && ql->Begleit == qf, a_fmt(A0, "zweiter Ordner, der den Namen des ersten nennt, steht bei ihm (%s | %s)", z(ql), ql && ql->Begleit ? z(ql->Begleit) : "-"));
        pruefe(qc && qk && qc->Begleit == qk && qc->Erkannt && strstr(z(qc), "erkannt, nicht bewiesen"),
               a_fmt(A0, "Ordnername Wort für Wort im längeren Kachelnamen: im Block der Kachel, nur erkannt (Löschen wie bisher) (%s)", z(qc)));
        pruefe(wi && !wi->SelbstName && !wi->Begleit && !wi->ToolKachel, a_fmt(A0, "Gegenprobe: \"Version 2.1\" und \"Error:\" sind keine Namen (%s)", z(wi)));
        pruefe(bi && !bi->SelbstName, a_fmt(A0, "Gegenprobe: Binärdatei wird nicht als Text gelesen (%s)", z(bi)));
        pruefe(mc && mk && mc->ToolKachel != mk && mc->Begleit != mk, a_fmt(A0, "Gegenprobe: ein einzelnes Wort reicht nicht für den Wörter-Vergleich (%s)", z(mc)));
        {   eintrag *gk = kachel("PPSA99984"), *mg = mit_pfad("/user/data/mgbx");
            pruefe(gk && mg && (mg->ToolKachel == gk || mg->Begleit == gk) && !mg->Erkannt,
                   a_fmt(A0, "Prüfung 683 (P2-3): kurzer Name \"mGBX\" hält die Kachel \"Mgbx Emulator\" nicht ab - fest in ihrem Block (%s)", z(mg))); }
        {   eintrag *n1 = mit_pfad("/user/data/netzding"), *n2 = mit_pfad("/user/data/netzzeug"), *s1 = mit_pfad("/user/data/schalter"), *s2 = mit_pfad("/user/data/schalter2");
            pruefe(n1 && n2 && !n1->SelbstName && !n2->SelbstName && n1->Begleit != n2 && n2->Begleit != n1,
                   a_fmt(A0, "Prüfung 683 (P3-5): \"Listening on 0.0.0.0\" ist kein Name, zwei solche Ordner bleiben getrennt (%s | %s)", z(n1), z(n2)));
            eintrag *aa = mit_pfad("/user/data/aa-werk"), *bb = mit_pfad("/user/data/bb-werk");
            pruefe(aa && bb && aa->Begleit == bb && !bb->Begleit && strstr(z(bb), "BB Werkzeug"),
                   a_fmt(A0, "Prüfung 684 (C): Ordner, der einen anderen nennt, steht bei ihm - und der behält seinen eigenen Namen (%s | %s)", z(aa), z(bb)));
            eintrag *zf = mit_pfad("/user/data/zz-fg"), *zl = mit_pfad("/user/data/zz-framegen-logs");
            pruefe(zf && zl && zl->Begleit == zf, a_fmt(A0, "Prüfung 684 (D): ein Ordner, den ein Programm kennt, bleibt Ziel (%s | %s)", z(zl), zl && zl->Begleit ? z(zl->Begleit) : "-"));
            pruefe(s1 && s2 && !s1->SelbstName && s1->Begleit != s2 && s2->Begleit != s1,
                   a_fmt(A0, "Prüfung 683 (P3-5): \"log_level: info\" stellt zwei fremde Ordner nicht zusammen (%s | %s)", z(s1), z(s2))); }
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 12) {   /* NEU 1.8 (da_Chris86 12.12.2026 21:26): Besitzer über die Programme - für jede App gleich */
        printf("== Besitzer über die Programme (gemeinsame Programmdatei, Kopie im Payload Manager)\n");
        eintrag *zk = kachel("PPSA99961"), *gk = kachel("PPSA99962"), *ek = kachel("PPSA99963");
        eintrag *go = mit_pfad("/user/data/gx-gemein-dienst"), *gp = mit_pfad("/user/data/pldmgr/payloads/local/gx-gemein-dienst");
        eintrag *ep = mit_pfad("/user/data/pldmgr/payloads/local/ewtool"), *fp = mit_pfad("/user/data/pldmgr/payloads/local/fremd");
        eintrag *so = mit_pfad("/user/data/streitfall");
        pruefe(zk && gk && ek && zk->Kat == 1 && gk->Kat == 1, a_fmt(A0, "beide Apps melden sich als Spiel und stehen unter Spiele (Regel 02.11.2026) (%s | %s)", z(zk), z(gk)));
        pruefe(go && go->Begleit == gk && go->Erkannt && go->Kat == 1,
               a_fmt(A0, "gemeinsamer Daten-Ordner im Block der App, deren Name im Ordnernamen steht, im Bereich Spiele (%s | %s)", z(go), go && go->Begleit ? z(go->Begleit) : "-"));
        pruefe(go && go->Bezug && strstr(go->Bezug, "Zentrale Eins"), a_fmt(A0, "... der Info-Kasten nennt die andere App (%s)", go && go->Bezug ? go->Bezug : "-"));
        const eintrag *gpk = gp; for (int s2 = 0; s2 < 8 && gpk && gpk != gk; s2++) gpk = gpk->ToolKachel ? gpk->ToolKachel : gpk->Begleit;   /* Kopf-Kette */
        pruefe(gp && gpk == gk && gp->Kat == 1 && strstr(z(gp), "Programmdatei von Gemein Dienst") && !strstr(z(gp), "von dir hochgeladen"),
               a_fmt(A0, "Kopie der gemeinsamen Programmdatei im Payload Manager: im selben Block, \"Programmdatei von ...\" statt \"von dir hochgeladen\" (%s | Bereich %d, %d Pfade, Begleit %s, Tool-Kachel %s, %s)",
                     z(gp), gp ? gp->Kat : -1, gp ? gp->PfadeBasis.n : -1, gp && gp->Begleit ? z(gp->Begleit) : "-", gp && gp->ToolKachel ? z(gp->ToolKachel) : "-", gp && gp->PfadeBasis.n ? gp->PfadeBasis.e[0] : "-"));
        pruefe(ep && ek && ep->Begleit == ek && ep->Kat == ek->Kat && strstr(z(ep), "Programmdatei von Einzelwerk Pro"),
               a_fmt(A0, "Kopie des Werkzeugs einer App im Payload Manager: im Block dieser App, in ihrem Bereich (%s)", z(ep)));
        pruefe(fp && !fp->Begleit && strstr(z(fp), "von dir hochgeladen"), a_fmt(A0, "Gegenprobe: eigene Datei ohne gleiche Datei in einer App bleibt \"von dir hochgeladen\" (%s)", z(fp)));
        pruefe(so && so->Begleit != ek && !so->ToolKachel, a_fmt(A0, "Gegenprobe: nennt zusätzlich ein fremdes Programm den Ordner, bleibt er stehen (%s)", z(so)));
        pruefe(go && gp && ep && ablauf_block_nur_einzeln(go) && ablauf_block_nur_einzeln(gp) && ablauf_block_nur_einzeln(ep),
               "Löschen unverändert: der Block-Haken nimmt diese Einträge nicht mit, einzeln anhaken geht");
        pruefe(go && gp && gk && !strcmp(ablauf_block_schluessel(A0, go), ablauf_block_schluessel(A0, gk)) && !strcmp(ablauf_block_schluessel(A0, gp), ablauf_block_schluessel(A0, gk)),
               "... und beim Bestätigen zählen sie mit dem Block der App (auch die Programmdatei eine Stufe tiefer, Prüfung 667)");
        {   int ig = -1, ip = -1; for (int i = 0; i < K->Funde.n; i++) { if (K->Funde.e[i] == go) ig = i; if (K->Funde.e[i] == gp) ip = i; }
            pruefe(ig >= 0 && ip == ig + 1, a_fmt(A0, "Daten-Ordner und seine Programmdatei stehen zusammen im Block (Stelle %d und %d)", ig, ip)); }
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }

    if (lauf == 15) {   /* NEU 2.0 (Arbeitsplan Punkt 9 b/c, Prüfungen 741/742): ElNino-Kachel und Store-Bilder je Spiel */
        printf("== ElNino-Kachel und Store-Bilder je Spiel\n");
        eintrag *wk = kachel("WKAL00001"), *br = mit_pfad("/user/home/u1/webkit/shell/local");
        pruefe(wk && wk->Jailbreak && !strcmp(kern_jb_weg_eintrag(wk), "ElNino"), a_fmt(A0, "Kachel „ElNino Autoloader“ (WKAL00001) gehört zum Jailbreak ElNino (%s)", z(wk)));
        pruefe(br && br->Jailbreak && !strcmp(kern_jb_weg_eintrag(br), "ElNino"), a_fmt(A0, "Browserspeicher gehört mit ElNino-Kachel zu ElNino (%s)", z(br)));
        const char *jw = NULL, *jb = kern_jailbreak_erkannt(K, A0, &jw);
        pruefe(jb && strstr(jb, "ElNino") && !strstr(jb, "WebKit-Autoloader") && !strstr(jb, "WebKit im Browser"), a_fmt(A0, "Konsole-Karte nennt ElNino (%s)", jb ? jb : "-"));
        eintrag *kl = mit_pfad("/user/data/kstuff_p3.log");
        printf("INFO kstuff_p3.log: %s | Art %d | Hinweis: %s\n", z(kl), kl ? kl->Art : -1, kl ? kern_art_info(A0, kl) : "-");
        pruefe(kl && kl->Kat == 6 && strstr(z(kl), "kstuff_p3.log") && strstr(z(kl), "gehört zu kstuff") && !strstr(kern_art_info(A0, kl), "nennt keines"),
               a_fmt(A0, "kstuff_p3.log steht als Daten von kstuff unter Apps, nicht als Rest (%s)", z(kl)));
        int nt;
        eintrag *s1 = mit_pfad("/user/catalog_downloader/appmeta/PPSA70100"), *k1 = kachel("PPSA70100");
        kblock *b1 = (s1 && k1) ? block_mit(k1->Kat, s1, &nt) : NULL;
        pruefe(s1 && s1->MitApp == 2 && s1->ToolKachel == k1 && s1 == mit_pfad("/user/catalog_downloader/conceptmeta/70100") && b1 && b1->kopf == k1,
               a_fmt(A0, "Store-Bilder (appmeta + conceptmeta) im Block des installierten Spiels, gehen nur mit ihm (%s)", z(s1)));
        eintrag *s3 = mit_pfad("/user/catalog_downloader/conceptmeta/70103"), *k3 = kachel("PPSA70103");
        kblock *b3 = (s3 && k3) ? block_mit(k3->Kat, s3, &nt) : NULL;
        pruefe(s3 && s3->MitApp == 2 && s3->ToolKachel == k3 && b3 && b3->kopf == k3, a_fmt(A0, "Schwester-Kennung nur als Rest: die conceptId geht an das installierte Spiel (%s)", z(s3)));
        eintrag *s4 = mit_pfad("/user/catalog_downloader/conceptmeta/70104");
        pruefe(s4 && s4 == mit_pfad("/user/catalog_downloader/appmeta/PPSA70104") && s4->MitApp == 0 && strstr(s4->Text, "Store-Bildercache (") && s4->Achtung && s4->Achtung[0],
               a_fmt(A0, "nicht installiertes Spiel: Sammeleintrag mit Hinweis wie in 1.9 (%s)", z(s4)));
        {   /* NEU 2.0 (Abgleich 1.9 E5): 1.9 nahm bei "Alles bereinigen" den ganzen Store-Bildercache (1.9 kern_suche.c:10298) */
            eintrag *s5 = mit_pfad("/user/catalog_downloader/appmeta/PPSA70105"), *k5 = kachel("PPSA70105");
            pruefe(s5 && k5 && s5->MitApp == 2 && s5->ToolKachel == k5 && k5->Ort == ORT_M2 && kern_nur_mit_spiel(K, s5),
                   a_fmt(A0, "Store-Bilder eines Spiels auf der M.2: im Block des Spiels, \"Selbst auswählen\" nur mit dem Spiel (%s | %s)", z(s5), z(k5)));
            kern_waehle_komplett(K, false, false);
            pruefe(s5 && s5->Wahl && k5 && !k5->Wahl && s1 && s1->Wahl && kern_komplett_dabei(K, s5, false, false),
                   "Alles bereinigen ohne M.2: die Store-Bilder auf der internen SSD gehen mit, das Spiel auf der M.2 bleibt (wie 1.9)");
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        }
        {   /* NEU 2.0 (Abgleich 1.9 K2): Kachelbilder (push_resource) nie von Systemprogrammen oder PS5 Cleanup */
            eintrag *pr = mit_pfad("/user/appmeta/push_resource/PPSA70199"); const char *nie_p = NULL;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++)
                if (strstr(f->PfadeBasis.e[j], "push_resource/NPXS") || strstr(f->PfadeBasis.e[j], "push_resource/PSCL")) nie_p = f->PfadeBasis.e[j]; }
            pruefe(pr && pr->Kat == 5 && !nie_p, a_fmt(A0, "Kachelbilder (push_resource): Spiel nicht mehr da angeboten, Systemprogramm (NPXS) und PS5 Cleanup (PSCL) nie (%s | %s)", z(pr), nie_p ? nie_p : "-"));
            pruefe(pr && strstr(z(pr), "nicht mehr auf der Konsole") && pr->Art == ART_REST && kern_ampel(pr) == AMPEL_GRUEN, a_fmt(A0, "... es ist ein Rest: nichts geht verloren (%s)", pr ? kern_folge_kurz(pr) : "-"));
            /* E-2712-24 (da_Chris86 27.12.2026 23:33: "es wird alles zum Löschen angeboten, was die Konsole findet"; vorher F-031: gar nicht) */
            eintrag *pv = mit_pfad("/user/appmeta/push_resource/VERW71060");
            pruefe(pv && strstr(pv->TextBasis, "Kachelbilder: VERW71060 (Verwaiste Kachel)") && !strstr(pv->TextBasis, "nicht mehr auf der Konsole") && pv->Achtung && strstr(pv->Achtung, "noch im Menü") && kern_ampel(pv) == AMPEL_GELB,
                   a_fmt(A0, "Kachelbilder einer Kachel, die Sony noch führt: angeboten, gelb, mit Hinweis (%s | %s)", z(pv), pv ? kern_folge_kurz(pv) : "-"));
        }
        {   /* NEU 2.0 (Abgleich 1.9 K1, Prüfung 753 B3): Reste ohne Aufnahme - wie 1.9 nur einzeln (dort Teil des roten Eintrags "Aufnahmen von ...") */
            eintrag *ar = NULL;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->AufnRest && f->AufnSpiel && !strcmp(f->AufnSpiel, "PPSA70100")) ar = f; }
            pruefe(ar && ar->Rot, a_fmt(A0, "Reste ohne Aufnahme: nur einzeln wie 1.9 (%s)", z(ar)));
            pruefe(ar && kern_ampel(ar) == AMPEL_GRUEN, "Reste ohne Aufnahme: Farbe passt zum Satz \"nichts geht verloren\"");
        }
        {   /* NEU 2.0 (Abgleich 1.9 E1-E4): Bilder & Videos ohne Titel unter Weiteres; Aufnahmen aus PS5 Cleanup in seiner Kachel */
            const ktitel *kb = NULL, *tc = NULL, *t100 = NULL; const char *falsch = NULL; int n_ps5c = 0;
            for (int r = 0; r < 3; r++) {
                ktitel *tt = NULL; int nt = kern_reiter_titel(K, A0, r, SORT_AZ, &tt);
                for (int i = 0; i < nt; i++) {
                    const ktitel *t = &tt[i];
                    for (int b = 0; b < t->bloecke.n; b++) { const kblock *q = t->bloecke.e[b]; if (q->kopf && q->kopf->Kat == 4) printf("INFO Reiter %d Kachel %s [%s]: %s\n", r, t->name, t->id, q->name ? q->name : "-"); }
                    if (r == REITER_WEITERES) { if (!strcmp(t->id, "KAT4")) kb = t; continue; }
                    if (t->name && !strcmp(t->name, "PS5 Cleanup")) n_ps5c++;
                    if (!strncmp(t->id, "NPXS", 4) || !strcmp(t->id, "PSCL00002") || !strcmp(t->id, "PPSA77777") || !strcmp(t->id, "PPSA77778") || !strcmp(t->id, "CUSA22222")) falsch = t->id;
                    if (!strcmp(t->id, "PSCL00001")) tc = t;
                    if (!strcmp(t->id, "PPSA70100")) t100 = t;
                }
            }
            bool s40 = false, s41 = false, vs = false, lz = false, pc = false, uf = false, au = false;
            for (int b = 0; kb && b < kb->bloecke.n; b++) { const kblock *q = kb->bloecke.e[b]; const char *n = q->name ? q->name : "";
                if (strstr(n, "NPXS40140")) s40 = true;
                if (strstr(n, "NPXS40141")) s41 = true;
                if (strstr(n, "Vorschaubilder ohne Aufnahme")) vs = true;
                if (strstr(n, "Leere Aufnahme-Zwischenordner")) lz = true; }
            for (int b = 0; tc && b < tc->bloecke.n; b++) { const kblock *q = tc->bloecke.e[b]; if (q->kopf && q->kopf->Kat == 4) pc = true; }
            for (int b = 0; t100 && b < t100->bloecke.n; b++) { const kblock *q = t100->bloecke.e[b]; if (!q->kopf || q->kopf->Kat != 4) continue;
                if (q->name && strstr(q->name, "Unfertige Aufnahme")) uf = true;
                if (q->kopf->AufnSpiel) au = true; }
            pruefe(!falsch && s40 && s41 && vs && lz,
                   a_fmt(A0, "Weiteres → Bilder & Videos: Systemmenü (Sammeleintrag und einzelne Aufnahme), Vorschaubilder ohne Aufnahme, leere Aufnahme-Zwischenordner – keine Spiele-Kachel dafür (%s)", falsch ? falsch : "-"));
            pruefe(tc && pc && n_ps5c == 1, a_fmt(A0, "Aufnahmen aus PS5 Cleanup (PSCL00002) in der Kachel PS5 Cleanup – keine zweite Kachel „PS5 Cleanup“ (%d Kacheln)", n_ps5c));
            pruefe(t100 && uf && au, "Gegenprobe: Aufnahmen und unfertige Aufnahme eines Spiels (Kennung im Text) bleiben in seiner Kachel");
        }
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 5) {   /* Codex-Prüfung 137: ProsperoStore ohne journal.json - keine angefangene Arbeit, auch PPSA99713 wird herausgelöst */
        printf("== ProsperoStore ohne journal.json\n");
        eintrag *z1 = mit_pfad("/user/data/prosperostore/staging/PPSA99713.zip"), *z2 = mit_pfad("/user/data/prosperostore/staging/PPSA99713");
        eintrag *fa = mit_pfad("/user/data/prosperostore/previous/PPSA99708");
        pruefe(z1 && z1->StoreTeil == STORE_REST && !z1->ToolKachel && z2 && z2 != z1 && z2->StoreTeil == STORE_REST && fa && fa->StoreTeil == STORE_FASSUNG,
               a_fmt(A0, "ohne journal.json werden auch die Teile von PPSA99713 herausgelöst (%s | %s)", z(z1), z(z2)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 10) {   /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026): Bild und Block über den Namen des Programms */
        printf("== Bild und Block über den Programmnamen\n");
        eintrag *leer = NULL;
        for (int i = 0; i < K->Funde.n; i++) if (strstr(((eintrag *)K->Funde.e[i])->Text, "ps4mount – leere Ordner")) leer = K->Funde.e[i];
        pruefe(leer && leer->Kat == 6 && leer->BildDatei && !strcmp(leer->BildDatei, "/mnt/usb0/ps4mount.elf"),
               a_fmt(A0, "\"ps4mount – leere Ordner\" zeigt das Bild von ps4mount.elf (%s | %s)", z(leer), leer && leer->BildDatei ? leer->BildDatei : "-"));
        eintrag *sk = mit_pfad("/user/data/Sternbibliothek"), *se = mit_pfad("/mnt/usb0/Sternbibliothek_1.4.8.elf");
        eintrag *sp = mit_pfad("/mnt/usb0/PKG/Stern Bibliothek.pkg"), *su = mit_pfad("/mnt/usb0/PKG/Stern Bibliothek Update.pkg");
        pruefe(sk && sk->OhneKachel && se && se->Begleit == sk && sp && sp->Begleit == sk && sp->Kat == 6 && su && su->Begleit == sk && su->Kat == 6 && !sp->BlockName,
               a_fmt(A0, "PKG \"Stern Bibliothek\" (nicht installiert) samt Update steht im Block Sternbibliothek unter Apps (%s | %s | %s)", z(sk), z(sp), z(su)));
        int ia = -1, ib = -1, ic = -1;
        for (int i = 0; i < K->Funde.n; i++) { if (K->Funde.e[i] == sk) ia = i; if (K->Funde.e[i] == sp) ib = i; if (K->Funde.e[i] == su) ic = i; }
        bool dicht = ia >= 0 && ib > ia && ic > ia;
        for (int i = ia + 1; dicht && i <= (ib > ic ? ib : ic); i++) if (((eintrag *)K->Funde.e[i])->Begleit != sk) dicht = false;
        pruefe(dicht, "... direkt unter seinem Kopf (keine fremde Zeile dazwischen)");
        pruefe(sp && su && sk && !strcmp(ablauf_block_schluessel(A0, sp), ablauf_block_schluessel(A0, sk)) && !strcmp(ablauf_block_schluessel(A0, su), ablauf_block_schluessel(A0, sk)),
               "... und zählt beim Bestätigen mit ihm als EIN Block (Codex-Prüfung 574, P3)");
        eintrag *ee = mit_pfad("/mnt/usb0/Einzelwerk_2.0.elf"), *ep = mit_pfad("/mnt/usb0/PKG/Einzelwerk.pkg");
        pruefe(ee && ee->OhneKachel && ee->Kat == 6 && ep && ep->Begleit == ee && ep->Kat == 6,
               a_fmt(A0, "PKG \"Einzelwerk\" steht unter der einzelnen Programmdatei Einzelwerk_2.0.elf (%s | %s)", z(ee), z(ep)));
        pruefe(sk && sk->BildDatei && !strcmp(sk->BildDatei, "/mnt/usb0/Sternbibliothek_1.4.8.elf"),
               a_fmt(A0, "Kopf ohne eigenes Bild (Daten-Ordner) zeigt das Bild seiner Programmdatei im Block (%s)", sk && sk->BildDatei ? sk->BildDatei : "-"));
        eintrag *am = mit_pfad("/user/data/AMPRStudio"), *lz = mit_pfad("/mnt/usb0/LZ4-Game-Compressor.elf");
        pruefe(am && lz && am->Begleit == lz && lz->OhneKachel && am->Kat == 6 && am->BildDatei && !strcmp(am->BildDatei, "/mnt/usb0/LZ4-Game-Compressor.elf"),
               a_fmt(A0, "AMPRStudio (feste Liste: LZGC50001, Kachel fehlt) steht unter der Programmdatei mit dieser Kennung, mit ihrem Bild (%s | %s)", z(am), z(lz)));
        pruefe(am && lz && !strcmp(ablauf_block_schluessel(A0, am), ablauf_block_schluessel(A0, lz)), "... und zählt beim Bestätigen mit ihr als EIN Block (Codex-Prüfung 580)");
        {   eintrag *ad = mit_pfad("/user/data/pldmgr/payloads/repo/amprstudio@e8cce5d1");
            pruefe(ad && (!ad->Begleit || ablauf_block_nur_einzeln(ad)), a_fmt(A0, "Download \"amprstudio\" hängt nur über die Spur am Block - der Block-Haken nimmt ihn nie mit (Codex-Prüfung 586) (%s)", z(ad))); }
        pruefe(am && am->Erkannt && strstr(z(am), "erkannt, nicht bewiesen"), a_fmt(A0, "... ist aber nur einzeln wählbar und so beschriftet (erkannt, nicht bewiesen) - der Block-Haken der Programmdatei nimmt sie nie mit (Codex-Prüfung 583/584) (%s)", z(am)));
        eintrag *gc = mit_pfad("/user/data/GameCompressor"), *dg = mit_pfad("/mnt/usb0/Diagnose.elf");
        pruefe(gc && (!gc->Begleit || gc->Begleit != dg), a_fmt(A0, "Gegenprobe: Programm mit zwei Kennungen der festen Liste bekommt keinen Ordner (Codex-Prüfung 580) (%s)", z(gc)));
        pruefe(gc && !gc->Begleit, a_fmt(A0, "Gegenprobe: Programm nennt einen anderen Ordner mit gleichem Schlüssel (Game_Compressor) - GameCompressor bleibt für sich (Codex-Prüfung 581) (%s)", z(gc)));
        eintrag *pk = mit_pfad("/user/data/pkgmgr");
        pruefe(pk && !pk->Begleit, a_fmt(A0, "Gegenprobe: pkgmgr - kein Programm trägt PKGM00001, bleibt für sich (%s)", z(pk)));
        eintrag *sw = mit_pfad("/mnt/usb0/Schlosswerk_1.0.elf"), *sl = mit_pfad("/user/data/Schlosswerk.instance.lock");
        pruefe(sw && sl && sl->Begleit == sw && sl->BildDatei && !strcmp(sl->BildDatei, "/mnt/usb0/Schlosswerk_1.0.elf"),
               a_fmt(A0, "Sperrdatei im Block ihres Programms zeigt sein Bild (%s)", z(sl)));
        {   /* NEU 1.5 (da_Chris86 03.12.2026: CheatRunner-PKG „kommt in Cheatrunner rein“) */
            eintrag *cp = mit_pfad("/user/data/cheatrunner/cheatrunner-tile.pkg"), *cd = NULL;
            for (int i = 0; i < K->Funde.n && !cd; i++) { eintrag *f = K->Funde.e[i]; if (f == cp) continue; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], "/user/data/cheatrunner", 22)) cd = f; }
            pruefe(cp && cd && cp->Begleit == cd && cp->Kat == 6 && cd->Kat == 6 && !cp->BlockName && !cp->PkgOhneSpiel,
                   a_fmt(A0, "1.5: PKG im Ordner von CheatRunner steht in dessen Block unter Apps (%s | %s)", z(cd), z(cp)));
            pruefe(cd && !cd->Begleit, "... der Daten-Ordner bleibt Kopf seines Blocks");
            pruefe(cp && cd && !strcmp(ablauf_block_schluessel(A0, cp), ablauf_block_schluessel(A0, cd)), "... und zählt beim Bestätigen mit ihm als EIN Block (Codex-Prüfung 598, P3)");
            const char *ci = cp ? kern_art_info(A0, cp) : "";
            pruefe(strstr(ci, "von CheatRunner") && !strstr(ci, "ließ sich nicht lesen"), a_fmt(A0, "... Info-Kasten nennt das Programm statt \"ließ sich nicht lesen\" (Codex-Prüfung 598, P3) (%s)", ci));
            eintrag *wu = mit_pfad("/user/data/Wunderkiste/wunder.pkg");
            pruefe(wu && !wu->Begleit && wu->BlockName && strstr(wu->BlockName, "nicht installiert"),
                   a_fmt(A0, "Gegenprobe: PKG in einem unbekannten Ordner (Sonstiges) bleibt \"· nicht installiert\" (%s)", z(wu)));
        }
        eintrag *mp = mit_pfad("/mnt/usb0/PKG/Mondbibliothek.pkg");
        pruefe(mp && !mp->Begleit && mp->BlockName && strstr(mp->BlockName, "nicht installiert"), a_fmt(A0, "Gegenprobe: ohne Programm dieses Namens bleibt \"· nicht installiert\" (%s)", z(mp)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 11) {   /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026 18:16): ps4mount-Daten einer nicht mehr installierten App im Block von ps4mount */
        printf("== ps4mount-Reste im Block von ps4mount\n");
        eintrag *pm = kachel("PMNT00001"), *r = mit_pfad("/system_data/ps4mount/stage/LZGC50001");
        pruefe(pm && r && r->Begleit == pm && r->Kat == 6, a_fmt(A0, "ps4mount-Daten von LZGC50001 stehen im Block der Kachel PS4Mount (%s | %s)", z(r), z(pm)));
        pruefe(pm && r && !strcmp(ablauf_block_schluessel(A0, r), ablauf_block_schluessel(A0, pm)), "... und zählen beim Bestätigen mit ihr als EIN Block (Codex-Prüfung 580)");
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 7) {   /* NEU 1.3: ein Abbild mit abgebrochener FAT-Kette ist nicht ganz lesbar - zählt als offen, nichts wird über Programme geraten */
        printf("== App als exFAT-Abbild mit abgebrochener FAT-Kette\n");
        eintrag *ak = kachel("PPSA71050"), *ad = mit_pfad("/user/data/geruest-x"), *bk = kachel("PPSA71052"), *bd = mit_pfad("/user/data/geruest-z");
        pruefe(ak && bk && ad && bd && ad->ToolKachel != ak && bd->ToolKachel != bk,
               a_fmt(A0, "ein nicht ganz lesbares Programm könnte jeden Ordner nennen: keiner wird zugeordnet (%s | %s)", z(ad), z(bd)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 9) {   /* NEU 1.3 (da_Chris86 21.11.2026 11:29): ohne kennung_unterordner muss die Schlussprüfung die Daten der Apps schützen */
        printf("== Schlussprüfung: Kennungs-Unterordner ohne Herauslösen (Testschalter TEST_OHNE_KENNUNG_UNTERORDNER)\n");
        eintrag *zb = mit_pfad("/user/data/zweibau"), *rw = mit_pfad("/user/data/rahmenwerk"), *pr = mit_pfad("/user/data/ps5-react");
        pruefe(zb && zb->Gesperrt && zb->SperrGrund && (strstr(zb->SperrGrund, "Erste Kiste") || strstr(zb->SperrGrund, "Zweite Kiste")),
               a_fmt(A0, "Ordner mit zwei Kennungs-Unterordnern ist gesperrt, der Grund nennt die App (%s | %s)", z(zb), zb && zb->SperrGrund ? zb->SperrGrund : "-"));
        pruefe(rw && rw->Gesperrt && rw->SperrGrund && strstr(rw->SperrGrund, "Einzelapp"), a_fmt(A0, "Ordner mit einem Kennungs-Unterordner ist gesperrt (%s)", z(rw)));
        pruefe(pr && pr->Gesperrt, a_fmt(A0, "ps5-react mit den Ordnern von Jobee'sLair und Overdrive ist gesperrt (%s)", z(pr)));
        eintrag *fb = mit_pfad("/user/data/fremdbau");
        pruefe(fb && !fb->Gesperrt, a_fmt(A0, "Kennung ohne Kachel: nichts gesperrt (%s)", z(fb)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 8) {   /* NEU 1.3 (Codex-Prüfung 372): Hauptverzeichnis eines Abbilds nicht ganz lesbar - offen, nicht "kein Programm" */
        printf("== App als exFAT-Abbild mit nicht ganz lesbarem Hauptverzeichnis\n");
        eintrag *ak = kachel("PPSA71050"), *ad = mit_pfad("/user/data/geruest-x"), *vk = kachel("PPSA71053");
        pruefe(ak && vk && ad && ad->ToolKachel != ak && ad->ToolKachel != vk,
               a_fmt(A0, "das Programm von Verzeichnisladen ist nicht lesbar und könnte denselben Ordner nennen: keiner wird zugeordnet (%s)", z(ad)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 4 || lauf == 6) {   /* NEU 1.0.9 (#145): journal.json von ProsperoStore nicht lesbar (4) oder kein JSON (6, Codex-Prüfung 138) - nichts herausgelöst, wie bis 1.0.8 */
        printf("%s\n", lauf == 4 ? "== ProsperoStore mit unlesbarem journal.json (gültiger Inhalt hinter einer Verknüpfung)" : "== ProsperoStore mit journal.json ohne gültiges JSON");
        if (lauf == 4) {   /* Codex-Prüfung 138: der Lesefehler tritt wirklich ein (auch unter root) - gelesen nennte der Inhalt eine gültige Kennung */
            const unsigned char *d = NULL; size_t n = 0;
            bool lesbar = s_kopf(K->S, "/user/data/prosperostore/journal.json", 64, &d, &n);
            bool gueltig = s_kopf(K->S, "/user/data/prosperostore/journal_daten.json", 4096, &d, &n) && d && strstr(a_kopie_n(A0, (const char *)d, n), "\"titleId\":\"PPSA99713\"") != NULL;
            pruefe(!lesbar && gueltig, a_fmt(A0, "Voraussetzung: journal.json lässt sich nicht lesen (%s), dahinter steht gültig PPSA99713 (%s)", lesbar ? "lesbar!" : "Lesefehler", gueltig ? "ja" : "nein"));
        }
        int teile = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->StoreTeil) teile++;
        eintrag *ps = kachel("PPSA99000"), *g = mit_pfad("/user/data/prosperostore"), *m = mit_pfad("/mnt/ext1/prosperostore/previous/PPSA99709");
        eintrag *ms = mit_pfad("/mnt/ext1/prosperostore/staging");
        pruefe(teile == 0 && g && g->ToolKachel == ps && g->PfadeBasis.n == 1 && m && ms && ms->PfadeBasis.n == 1,
               a_fmt(A0, "nichts herausgelöst: der Ordner ist EIN Eintrag bei ProsperoStore, auf der M.2 wie bisher aufgeklappt (%d Teile | %s | %s | %s)", teile, z(g), z(m), z(ms)));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 3) {   /* Codex-Prüfung 96: übersetzt mit -DPKG_DATEIEN_MAX=1000 - Ordner, deren PKG-Dateien nicht mehr hineinpassen, bleiben rot */
        printf("== Grenze der PKG-Dateien je Suche (Test: 1000) bei 2000 PKG-Dateien in 4 Ordnern\n");
        static const char *const ORD[4] = { "/mnt/usb0/PS4", "/mnt/usb0/DLC", "/mnt/ext1/PKG", "/user/data/pkg" };
        int geteilt = 0, offen = 0, falsch = 0;
        for (int o = 0; o < 4; o++) {
            size_t l = strlen(ORD[o]); int n_pkg = 0;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (!f->PkgArt) continue;
                for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], ORD[o], l) && f->PfadeBasis.e[j][l] == '/') { n_pkg++; break; } }
            eintrag *g = mit_pfad(ORD[o]); bool off = g && g->PkgOffen && g->Rot;
            if (n_pkg > 0 && !g) geteilt++; else if (n_pkg == 0 && off) offen++; else falsch++;
            printf("   %s: %d PKG-Zeilen, %s\n", ORD[o], n_pkg, off ? "rot (PkgOffen)" : g ? "ein Eintrag, NICHT rot" : "aufgeteilt");
        }
        pruefe(K->PKG_GEFUNDEN > 0 && K->PKG_GEFUNDEN <= 1000, a_fmt(A0, "höchstens 1000 PKG-Dateien aus Ordnern angelegt (%d)", K->PKG_GEFUNDEN));
        pruefe(geteilt > 0 && offen > 0 && falsch == 0, a_fmt(A0, "jeder Ordner ist entweder aufgeteilt (%d) oder rot, nur einzeln (%d) - sonst nichts (%d)", geteilt, offen, falsch));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 27) {   /* NEU 2.0 (27.12.2026 15:29/15:36/15:40): Testbaum echt_43 mit den 14 PKG-Dateien von GTA VI wie auf der .43 (paket27_baum.py) */
        printf("== Paket 27.12.2026: PKG-Dateien einzeln, Zusatzinhalte am Kopf der Datei erkannt\n");
        eintrag *sp = kachel("PPSA38500"); int n = 0, dlc = 0, einz = 0; bool block = true, namen = true;
        static const char ORT[] = "/mnt/usb0/homebrew/";
        for (int i = 0; i < K->Funde.n; i++) {
            eintrag *f = K->Funde.e[i]; if (!f->PkgArt || f->PfadeBasis.n < 1 || strncmp(f->PfadeBasis.e[0], ORT, sizeof ORT - 1)) continue;
            if (!f->PkgId || strcmp(f->PkgId, "PPSA38500")) continue;
            n++; if (f->PkgAnzahl == 1 && f->PfadeBasis.n == 1) einz++; if (f->PkgArt == PKG_DLC) dlc++;
            if (f->ToolKachel != sp && f->Begleit != sp) block = false;
            const char *kw = strstr(f->PfadeBasis.e[0], "PPSA38500_00-");   /* Kennwort im Dateinamen: steht in der Zeile, damit man sie unterscheiden kann */
            if (kw && !strstr(f->PfadeBasis.e[0], "FREISCHALTUNG")) { const char *k = a_kopie_n(A0, kw + 13, 16); if (!strstr(z(f), a_fmt(A0, "Zusatzinhalt-Datei: %s", k))) { namen = false; printf("   %s\n", z(f)); } }
        }
        pruefe(sp && n == 15 && einz == 15, a_fmt(A0, "GTA VI: 15 PKG-Dateien auf dem USB-Laufwerk, jede eine eigene Zeile (%d, einzeln %d)", n, einz));
        pruefe(dlc == 14 && block, a_fmt(A0, "davon 14 Zusatzinhalte (Feld 0x74 = 0x21 bzw. 0x22 ohne Programmart), alle beim installierten Spiel (%d)", dlc));
        pruefe(namen, "jeder Zusatzinhalt heißt nach seinem Kennwort");
        eintrag *g = mit_pfad("/mnt/usb0/homebrew/Grand Theft Auto VI - PPSA38500 - v1.2.1 - EU.pkg"), *fr = mit_pfad("/mnt/usb0/homebrew/EP1004-PPSA38500_00-FREISCHALTUNG001.pkg"), *gp = mit_pfad("/mnt/usb0/homebrew/Gegenprobe - PPSA38501 - v1.0.pkg");
        pruefe(g && g->PkgArt == PKG_SPIEL && strstr(z(g), "– Installationsdatei"), a_fmt(A0, "die Spieldatei bleibt eine Installationsdatei (%s)", z(g)));
        pruefe(fr && fr->PkgArt == PKG_DLC && strstr(z(fr), "Zusatzinhalt-Datei: Goldpaket"), a_fmt(A0, "Zusatzinhalt mit eigenem Namen (%s)", z(fr)));
        pruefe(gp && gp->PkgArt == PKG_SPIEL, a_fmt(A0, "Gegenprobe: 0x22, aber param.json nennt eine Programmart - Installationsdatei (%s)", z(gp)));
        int uz = 0, ug = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->PkgId && !strcmp(f->PkgId, "PPSA38502")) { uz++; ug = f->PkgAnzahl; } }
        pruefe(uz == 1 && ug == 41, a_fmt(A0, "Gegenprobe: 41 Updates desselben Spiels auf einem Laufwerk bleiben EINE Zeile (%d Zeilen, %d Dateien)", uz, ug));
        printf("== Paket 27.12.2026: Programme ohne Kachel einzeln unter Medien\n");
        ktitel *tm = NULL, *tm2 = NULL, *tw = NULL; int nm = kern_reiter_titel(K, A0, REITER_MEDIEN, SORT_GROESSTE, &tm), nm2 = kern_reiter_titel(K, A0, REITER_MEDIEN, SORT_AZ, &tm2), nw = kern_reiter_titel(K, A0, REITER_WEITERES, SORT_AZ, &tw);
        kblock *b6 = NULL; int nb6 = kern_bloecke(K, A0, 6, SORT_AZ, &b6), soll = 0;
        for (int i = 0; i < nb6; i++) { const eintrag *e = b6[i].kopf; bool kach = e && ((e->KachelId && e->KachelId[0]) || e->Kachel) && b6[i].gruppe == 0 && !b6[i].ohne_kachel; if (!kach && !(e && e->PkgOhneSpiel)) soll++; }
        /* E-2712-18: Programme, die ganz beim Payload Manager bzw. auf dem Stick liegen, haben keine eigene Kachel mehr */
        for (int i = 0; i < nb6; i++) {
            const eintrag *e = b6[i].kopf; bool kach = e && ((e->KachelId && e->KachelId[0]) || e->Kachel) && b6[i].gruppe == 0 && !b6[i].ohne_kachel; if (kach || (e && e->PkgOhneSpiel)) continue;
            bool weg = true; for (int j = 0; j < b6[i].teile.n; j++) { const eintrag *f = b6[i].teile.e[j]; const char *p = f->PfadeBasis.n == 1 ? f->PfadeBasis.e[0] : ""; const char *x = strrchr(p, '.'); if (strncmp(p, "/user/data/pldmgr/payloads/", 27) && !(!strncmp(p, "/mnt/usb", 8) && x && (!strcmp(x, ".elf") || !strcmp(x, ".bin")))) weg = false; }
            if (weg) soll--;
        }
        int ohk = 0, vor = 0; bool reihe = true, eins = true, gleich = true, frei6 = true; const ktitel *t1 = NULL, *t2 = NULL;
        for (int i = 0; i < nm; i++) {
            const ktitel *t = &tm[i]; int r = t->installiert ? 0 : t->ohne_kachel ? 1 : t->nur_pkg ? 2 : 3; if (r < vor) reihe = false; vor = r;
            if (!t->ohne_kachel || t->stick) continue;
            ohk++; if (t->installiert || t->nur_pkg || t->bloecke.n != 1 || !t->haupt || !t->name || !t->name[0]) eins = false;
            int da = 0; for (int j = 0; j < nm; j++) if (!strcmp(tm[j].id, t->id)) da++; if (da != 1) eins = false;
            da = 0; for (int j = 0; j < nm2; j++) if (!strcmp(tm2[j].id, t->id) && !strcmp(tm2[j].name, t->name)) da++; if (da != 1) gleich = false;
            if (strstr(t->name, "steinwerk27")) t1 = t; if (strstr(t->name, "nebelwerk27")) t2 = t;
        }
        for (int i = 0; i < nw; i++) if (tw[i].kat == 6 || !strcmp(tw[i].id, "KAT6")) frei6 = false;
        pruefe(soll >= 2 && ohk == soll && eins, a_fmt(A0, "jedes Programm ohne Kachel hat genau eine eigene Kachel mit eigener Kennung (%d von %d)", ohk, soll));
        pruefe(gleich, "die Kennungen bleiben bei anderer Sortierung gleich");
        pruefe(reihe, "Reihenfolge unter Medien: installiert, Programme ohne Kachel, nur Installationsdateien, Reste");
        pruefe(frei6, "unter Weiteres gibt es keine Sammelkachel mehr");
        pruefe(t1 && t2 && t1->haupt->teile.n == 2 && t2->haupt->teile.n == 2, a_fmt(A0, "Programm und sein Daten-Ordner in einer Kachel (\"%s\" %d Teile, \"%s\" %d Teile)", t1 ? t1->name : "-", t1 ? t1->haupt->teile.n : 0, t2 ? t2->name : "-", t2 ? t2->haupt->teile.n : 0));
        printf("== E-2712-18 (27.12.2026 17:54): Programme des Payload Managers in seiner Kachel, USB-Stick eine Kachel\n");
        for (int s = 0; s < 2; s++) {
            const ktitel *tt = s ? tm2 : tm; int n = s ? nm2 : nm; const ktitel *pm = NULL, *sk = NULL, *sm = NULL, *nd = NULL, *fr = NULL;
            /* jeder Eintrag aus dem Bereich Apps steht in genau einer Kachel - keiner fehlt, keiner doppelt; Größe und Anzahl passen */
            int summe = 0, doppelt = 0, fehlt = 0; bool zahlen = true;
            for (int i = 0; i < n; i++) {
                long long by = 0; int anz = 0;
                for (int j = 0; j < tt[i].bloecke.n; j++) { const kblock *q = tt[i].bloecke.e[j]; by += q->bytes; if (q->kopf && q->kopf->Kat == 6) { summe += q->teile.n; anz += q->teile.n; } if (q->teile.n < 1 || q->kopf == NULL) zahlen = false; bool kd = false; for (int x = 0; x < q->teile.n; x++) if (q->teile.e[x] == q->kopf) kd = true; if (!kd) zahlen = false; }
                if (by != tt[i].bytes || anz != tt[i].anz[6]) zahlen = false;
                if (!strcmp(tt[i].id, "PLDM00001")) pm = &tt[i]; if (tt[i].stick) sk = &tt[i]; if (!strcmp(tt[i].id, "FAKE10101")) sm = &tt[i]; if (strstr(tt[i].name, "nanoDNS")) nd = &tt[i]; if (strstr(tt[i].name, "werk27d")) fr = &tt[i];
            }
            int alle6 = 0;
            for (int i = 0; i < nb6; i++) for (int j = 0; j < b6[i].teile.n; j++) {
                alle6++; int da = 0; for (int a = 0; a < n; a++) for (int b = 0; b < tt[a].bloecke.n; b++) { const kblock *q = tt[a].bloecke.e[b]; for (int x = 0; x < q->teile.n; x++) if (q->teile.e[x] == b6[i].teile.e[j]) da++; }
                if (da > 1) doppelt++; if (!da) fehlt++;
            }
            pruefe(alle6 > 10 && summe == alle6 && !doppelt && !fehlt && zahlen, a_fmt(A0, "%s: alle %d Einträge aus Apps stehen in genau einer Kachel (doppelt %d, fehlt %d, Größe/Anzahl %s)", s ? "A-Z" : "größte zuerst", alle6, doppelt, fehlt, zahlen ? "stimmen" : "FALSCH"));
            const kblock *dl = NULL, *up = NULL; for (int j = 0; pm && j < pm->bloecke.n; j++) { const kblock *q = pm->bloecke.e[j]; if (q->sammel == SAMMEL_GELADEN) dl = q; if (q->sammel == SAMMEL_HOCH) up = q; }
            pruefe(pm && pm->verwalter && pm->installiert && dl && dl->teile.n == 5 && up && up->teile.n == 3, a_fmt(A0, "Payload Manager: 5 heruntergeladene und 3 selbst hochgeladene Programme in seiner Kachel (%d, %d)", dl ? dl->teile.n : 0, up ? up->teile.n : 0));
            bool ort = dl && up; for (int x = 0; ort && x < dl->teile.n; x++) if (strncmp(((eintrag *)dl->teile.e[x])->PfadeBasis.e[0], "/user/data/pldmgr/payloads/repo/", 32)) ort = false;
            for (int x = 0; ort && x < up->teile.n; x++) if (!kern_selbst_hochgeladen(up->teile.e[x])) ort = false;
            pruefe(ort && !strcmp(dl->name, "Heruntergeladene Programme (5)") && !strcmp(up->name, "Selbst hochgeladene Programme (3)"), a_fmt(A0, "getrennt nach heruntergeladen und selbst hochgeladen (\"%s\", \"%s\")", dl ? dl->name : "-", up ? up->name : "-"));
            const char *a1 = NULL, *a2 = NULL, *a3 = NULL, *a4 = "x"; for (int x = 0; dl && x < dl->teile.n; x++) { const char *p = ((eintrag *)dl->teile.e[x])->PfadeBasis.e[0]; if (strstr(p, "ftpsrv")) a1 = dl->auch[x]; if (strstr(p, "nanoDNS")) a2 = dl->auch[x]; if (strstr(p, "shadowmount")) a3 = dl->auch[x]; if (strstr(p, "werk27a")) a4 = dl->auch[x]; }
            pruefe(a1 && !strcmp(a1, "USB-Stick") && a2 && strstr(a2, "nanoDNS") && a3 && strstr(a3, "ShadowMount") && !a4, a_fmt(A0, "die Zeile sagt, wo es noch eine Kopie gibt (ftpsrv: %s, nanoDNS: %s, ShadowMount: %s, werk27a: %s)", a1 ? a1 : "-", a2 ? a2 : "-", a3 ? a3 : "-", a4 ? a4 : "-"));
            if (s) { bool az = dl != NULL; for (int x = 1; az && x < dl->teile.n; x++) if (kern_vergleich_namen(kern_name(A0, dl->teile.e[x - 1]), kern_name(A0, dl->teile.e[x])) > 0) az = false; pruefe(az, "Downloads von A bis Z"); }
            else { bool gr = dl != NULL; for (int x = 1; gr && x < dl->teile.n; x++) { groesse *g1 = kern_eintrag_groesse_in(K, A0, dl->teile.e[x - 1], true), *g2 = kern_eintrag_groesse_in(K, A0, dl->teile.e[x], true); if (g1 && g2 && dl->groesse_da && g1->Bytes < g2->Bytes) gr = false; } pruefe(gr, "Downloads: größte zuerst"); }
            bool stick = sk != NULL, au = false; int ns = 0; for (int j = 0; sk && j < sk->bloecke.n; j++) { const kblock *q = sk->bloecke.e[j]; for (int x = 0; x < q->teile.n; x++) { const eintrag *e = q->teile.e[x]; ns++; if (strncmp(e->PfadeBasis.e[0], "/mnt/usb0/", 10) || !strstr(e->PfadeBasis.e[0], ".elf") || strstr(e->PfadeBasis.e[0], "werk27")) stick = false; if (strstr(e->PfadeBasis.e[0], "ftpsrv") && q->auch[x] && !strcmp(q->auch[x], "Payload Manager")) au = true; } }
            pruefe(stick && ns == 4 && sk->ohne_kachel && !sk->installiert, a_fmt(A0, "USB-Stick: 4 Programmdateien in einer Kachel, keine mit eigener Kachel (%d)", ns));
            pruefe(au, "ftpsrv auf dem Stick: Kopie auch beim Payload Manager");
            int eig = 0; for (int j = 0; j < n; j++) if (tt[j].ohne_kachel && (strstr(tt[j].name, "steinwerk27") || strstr(tt[j].name, "nebelwerk27"))) for (int b = 0; b < tt[j].bloecke.n; b++) { const kblock *q = tt[j].bloecke.e[b]; for (int x = 0; x < q->teile.n; x++) if (!strncmp(((eintrag *)q->teile.e[x])->PfadeBasis.e[0], "/mnt/usb0/", 10)) eig++; }
            pruefe(eig == 2, a_fmt(A0, "Programme mit eigenen Einstellungen behalten ihre ELF vom Stick in ihrer Kachel (%d)", eig));
            pruefe(sm && nd && sm->installiert && nd->ohne_kachel, "ShadowMount+ und nanoDNS behalten ihre Kachel");
            pruefe(fr && fr->ohne_kachel && !fr->stick, "Gegenprobe: von einem Verwalter ist sonst nichts da - sein Programm steht wie bisher für sich");
            int st = 0; for (int i = 0; i < n; i++) if (tt[i].ohne_kachel) { st = i; break; } pruefe(sk == &tt[st], "die Stick-Kachel steht als erste unter \"Programme ohne Kachel\"");
        }
        {   /* Prüfung 759 P3-1/P3-3: eine Regel dafür, was der Verwalter selbst ist */
            static const struct { int kat; const char *p1, *p2; bool soll; } V[] = {
                { 6, "/user/data/pldmgr", NULL, true }, { 6, "/user/data/pldmgr/config.json", "/user/data/pldmgr/payloads/repo/katalog.json", true }, { 6, "/user/data/pldmgr/payloads/repo/katalog.json", NULL, false },
                { 6, "/user/data/pldmgr-alt/config.json", NULL, false }, { 6, "/user/data/pldmgr/config.json", "/user/data/anderes", false }, { 1, "/user/data/pldmgr/spiele/abbild.exfat", NULL, false } };
            bool gut = true; for (size_t i = 0; i < sizeof V / sizeof *V; i++) { eintrag x; memset(&x, 0, sizeof x); x.Kat = V[i].kat; sl_add(A0, &x.PfadeBasis, V[i].p1); if (V[i].p2) sl_add(A0, &x.PfadeBasis, V[i].p2); if (kern_verwalter_eigen(&x, "/user/data/pldmgr") != V[i].soll) { gut = false; printf("   falsch: %s\n", V[i].p1); } }
            pruefe(gut, "Zeile des Verwalters selbst: Ordner, lose Dateien ja - nur Programme, fremder Ordner, Spiel-Abbild nein");
        }
        printf("== E-2712-19 (27.12.2026 18:00): Payload Manager löschen - selbst Hochgeladenes nur nach Rückfrage\n");
        {
            eintrag *ap = kachel("PLDM00001"), *einst = NULL, *sch = kachel("FAKE10101"); int hoch = 0;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false; if (kern_selbst_hochgeladen(f) && !strncmp(f->PfadeBasis.e[0], "/user/data/pldmgr/", 18)) hoch++; if (f->ToolKachel == ap && ap) einst = f; }
            for (int fall = 0; fall < 5; fall++) {   /* 0: App, nein  1: App, ja, am Ende abgebrochen  2: nur ShadowMount+  3: nur die Einstellungen  4: App, ein Hochgeladenes schon angehakt */
                ablauf ab; ablauf_ui ui; memset(&ui, 0, sizeof ui); ui.frage_wahl = hoch_frage; ablauf_init(&ab, K, &ui); bool sv = K->simulation; K->simulation = true;
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                HF_n = 0; HF_ja = fall == 1; HF_mit = -1; HF_text[0] = 0; eintrag *eins = NULL;
                for (int i = 0; i < K->Funde.n && fall == 4 && !eins; i++) { eintrag *f = K->Funde.e[i]; if (kern_selbst_hochgeladen(f) && !strncmp(f->PfadeBasis.e[0], "/user/data/pldmgr/", 18)) eins = f; }
                eintrag *w = fall == 2 ? sch : fall == 3 ? einst : ap; if (w) ablauf_eintrag_setzen(&ab, w, true); if (eins) ablauf_eintrag_setzen(&ab, eins, true);
                ablauf_auswahl(&ab); ablauf_hintergrund_anhalten(&ab); K->simulation = sv;
                int danach = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Wahl && kern_selbst_hochgeladen(f)) danach++; }
                if (fall == 0) pruefe(w && hoch == 3 && HF_n == 1 && strstr(HF_text, "Auch die 3 Programme löschen, die du selbst hochgeladen hast (Payload Manager)?") && strstr(HF_text, "werk27c_v1.0.elf") && HF_mit == 0 && danach == 0, a_fmt(A0, "App gewählt, Antwort Behalten: einmal gefragt, keins geht mit (%d mal, %d)", HF_n, HF_mit));
                if (fall == 1) pruefe(HF_n == 1 && HF_mit == 3 && danach == 0, a_fmt(A0, "Antwort Auch löschen: alle 3 gehen mit; am Ende abgebrochen - wieder abgewählt (%d, %d)", HF_mit, danach));
                if (fall == 2) pruefe(w && HF_n == 0, "ShadowMount+ gewählt: keine Rückfrage");
                if (fall == 3) pruefe(w && HF_n == 0, "nur die Einstellungen des Payload Managers gewählt: keine Rückfrage");
                if (fall == 4) pruefe(HF_n == 1 && strstr(HF_text, "Auch die 2 Programme") && HF_mit == 1 && danach == 1, a_fmt(A0, "eins schon einzeln angehakt: nur nach den anderen gefragt, das eine bleibt angehakt (%d, %d)", HF_mit, danach));
            }
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            /* im Testbaum wirklich gelöscht: App, Downloads (wie der Haken auf "App") und nach der Rückfrage das selbst Hochgeladene - es bleibt kein leerer Rest */
            ablauf ab; ablauf_ui ui; memset(&ui, 0, sizeof ui); ui.frage_wahl = hoch_frage; ablauf_init(&ab, K, &ui); bool sv = K->simulation; K->simulation = false; HF_ja = true; HF_echt = true; HF_n = 0;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; const char *p = f->PfadeBasis.n ? f->PfadeBasis.e[0] : ""; if (f == ap || f == einst || !strncmp(p, "/user/data/pldmgr/payloads/repo/", 32)) ablauf_eintrag_setzen(&ab, f, true); }
            bool vor = s_existiert(K->S, "/user/data/pldmgr/payloads/repo"); ablauf_auswahl(&ab); ablauf_hintergrund_anhalten(&ab);
            bool rest = s_existiert(K->S, "/user/data/pldmgr"), rp = s_existiert(K->S, "/user/data/pldmgr/payloads"), sm = s_existiert(K->S, "/user/data/nanodns") || s_existiert(K->S, "/user/data/nanoDNS"), st = s_existiert(K->S, "/user/data/fremdlader/payloads/local/werk27d");
            K->simulation = sv; HF_echt = false;
            pruefe(vor && HF_n == 1 && !rp && !rest, a_fmt(A0, "Payload Manager samt allem gelöscht: von /user/data/pldmgr bleibt nichts (payloads %s, Ordner %s)", rp ? "NOCH DA" : "weg", rest ? "NOCH DA" : "weg"));
            pruefe(st && sm, "... der zweite Verwalter und die Einstellungen von nanoDNS sind noch da");
        }
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (lauf == 2) {
        printf("== 2000 PKG-Dateien auf USB-Laufwerk, M.2 und intern\n");
        int summe = 0, zeilen = 0, ohne = 0, unter = 0, zusammen = 0; bool rot = true;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (!f->PkgArt) continue;
            zeilen++; summe += f->PkgAnzahl; if (f->PkgAnzahl > 1) zusammen++;
            if (f->ToolKachel) unter++; else if (f->PkgOhneSpiel || (f->Begleit && f->Begleit->PkgOhneSpiel)) ohne++;
            if (kern_ampel(f) != AMPEL_ROT) rot = false; }
        pruefe(summe == 2000, a_fmt(A0, "alle 2000 PKG-Dateien gefunden (%d, in %d Zeilen, davon %d zusammengefasst)", summe, zeilen, zusammen));
        pruefe(zeilen < 400 && zusammen > 0, a_fmt(A0, "ab 6 gleicher Art je Spiel und Speicher eine Zeile: %d Zeilen statt 2000", zeilen));
        pruefe(unter + ohne == zeilen, a_fmt(A0, "jede Zeile bei ihrem Spiel: %d unter installierten Spielen, %d in Blöcken \"nicht installiert\"", unter, ohne));
        pruefe(rot, "alle PKG-Zeilen rot (endgültig weg)");
        kblock *b; int nb = kern_bloecke(K, A0, 1, SORT_AZ, &b), nni = 0;
        for (int i = 0; i < nb; i++) if (strstr(b[i].name, " · nicht installiert")) nni++;
        pruefe(nni == 30, a_fmt(A0, "30 Blöcke \"nicht installiert\" (10 von 40 Spielen installiert): %d", nni));
        pruefe(sek < 20.0, a_fmt(A0, "Suche mit 2000 PKG-Dateien in %.1f s (Grenze 20 s am PC)", sek));
        pruefe(K->PKG_GELISTET > 0 && K->PKG_GELISTET <= 100000, a_fmt(A0, "Grenze der PKG-Suche je Suche eingehalten: %d gelistete Einträge (höchstens 100000)", K->PKG_GELISTET));
        /* aus Ordnern: USB PS4 600 + DLC 600 + intern 300 (die 500 auf der M.2 stehen direkt in einem aufgeklappten Ordner) */
        pruefe(K->PKG_GEFUNDEN == 1500, a_fmt(A0, "PKG-Dateien aus Ordnern unter der Grenze von 20000: %d (erwartet 1500)", K->PKG_GEFUNDEN));
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }

    printf("== Befund 12: PKG-Dateien beim installierten Spiel (USB-Laufwerk und intern, auch in Ordnern)\n");
    eintrag *sp = kachel("CUSA40001");
    eintrag *p1 = mit_pfad("/mnt/usb0/PS4/Wolkenreise - CUSA40001 - v1.00 - EU.pkg"), *p2 = mit_pfad("/mnt/usb0/PS4/Wolkenreise - CUSA40001 - v1.02 - EU - Update.pkg");
    eintrag *p3 = mit_pfad("/user/data/pkg/Wolkenreise - CUSA40001 - v1.03 - EU - Update.pkg");
    pruefe(sp && p1 && p1->ToolKachel == sp && p1->Kat == sp->Kat && p1->KatHer == 5 && p1->Art == ART_PAKET_DATEI && kern_ampel(p1) == AMPEL_ROT
           && !strcmp(kern_folge_kurz(p1), "endgültig weg") && strstr(z(p1), "USB-Laufwerk – Wolkenreise – Installationsdatei"),
           a_fmt(A0, "Installationsdatei im Ordner PS4: im Block des Spiels, rot (%s, Bereich %d)", z(p1), p1 ? p1->Kat : -1));
    pruefe(p2 && p2->ToolKachel == sp && strstr(z(p2), "Wolkenreise – Update-Datei 01.02"), a_fmt(A0, "Update-Datei beim Spiel: %s", z(p2)));
    pruefe(p3 && p3->ToolKachel == sp && strstr(z(p3), "Wolkenreise – Update-Datei 01.03") && p3->Ort == ORT_INTERN, a_fmt(A0, "Update-Datei intern (/data/pkg) beim Spiel: %s", z(p3)));
    pruefe(p1 && strstr(kern_art_info(A0, p1), "Was installiert ist, bleibt"), a_fmt(A0, "Kasten: %s", p1 ? kern_art_info(A0, p1) : "-"));
    {
        int nt = 0; kblock *b = block_mit(sp ? sp->Kat : 1, p1, &nt);
        pruefe(b && b->kopf == sp && nt >= 4, a_fmt(A0, "Block \"%s\": Spiel und seine PKG-Dateien (%d Zeilen)", b ? b->name : "-", nt));
    }
    eintrag *ap = kachel("CUSA40003"), *a1 = mit_pfad("/mnt/usb0/PS4/Notizbuch - CUSA40003 - v1.00.pkg");
    pruefe(ap && ap->Kat == 6 && a1 && a1->ToolKachel == ap && a1->Kat == 6, a_fmt(A0, "PKG einer installierten App unter Apps bei der App: %s (Bereich %d)", z(a1), a1 ? a1->Kat : -1));

    printf("== Befund 12: nicht installiert - eigener Block mit Installationsdatei, Update und Zusatzinhalten\n");
    eintrag *nu = mit_pfad("/mnt/usb0/PS4/Nebelpfad - CUSA40002 - v1.00 - EU.pkg"), *nm = mit_pfad("/mnt/ext1/PKG/Nebelpfad - CUSA40002 - v1.00 - EU.pkg");
    eintrag *nup = mit_pfad("/mnt/usb0/PS4/Nebelpfad - CUSA40002 - v1.05 - EU - Update.pkg"), *ndl = mit_pfad("/mnt/usb0/DLC/EP0001-CUSA40002_00-NEBELDLC00000000.pkg");
    eintrag *nm10 = mit_pfad("/mnt/ext1/PKG/EP0001-CUSA40002_00-NEBELDLC00000010.pkg");
    eintrag *kopf = nu && nu->PkgOhneSpiel ? nu : nm && nm->PkgOhneSpiel ? nm : NULL;
    pruefe(kopf && kopf->Kat == 1 && kopf->BlockName && !strcmp(kopf->BlockName, "Nebelpfad · nicht installiert") && !kopf->ToolKachel,
           a_fmt(A0, "Kopf: eine Installationsdatei, Block \"%s\" unter Spiele", kopf && kopf->BlockName ? kopf->BlockName : "-"));
    eintrag *andere = kopf == nu ? nm : nu;
    pruefe(andere && andere->Begleit == kopf && nup && nup->Begleit == kopf && ndl && ndl->Begleit == kopf && nm10 && nm10->Begleit == kopf,
           "Installationsdatei, Update und Zusatzinhalte im selben Block");
    eintrag *nd8[8]; bool nd_einzeln = true;   /* die acht Dateien; echte Grenze (40, E-2712-13): jede ihre eigene Zeile im selben Block */
    for (int i = 0; i < 8; i++) { nd8[i] = mit_pfad(a_fmt(A0, "/mnt/usb0/DLC/EP0001-CUSA40002_00-NEBELDLC0000000%d.pkg", i)); if (!nd8[i] || nd8[i]->PkgAnzahl != 1 || nd8[i]->Pfade.n != 1 || nd8[i]->Begleit != kopf || !strstr(z(nd8[i]), "Zusatzinhalt-Datei: ")) nd_einzeln = false; for (int j = 0; j < i; j++) if (nd8[j] == nd8[i]) nd_einzeln = false; }
    if (PKG_EINZELN_MAX < 8) pruefe(ndl && ndl->PkgAnzahl == 8 && ndl->Pfade.n == 8 && strstr(z(ndl), "Nebelpfad · nicht installiert – Zusatzinhalte (8 PKG-Dateien)"),
           a_fmt(A0, "8 Zusatzinhalte auf dem USB-Laufwerk: eine Zeile (%s, %d Pfade)", z(ndl), ndl ? ndl->Pfade.n : 0));
    else pruefe(nd_einzeln, a_fmt(A0, "8 Zusatzinhalte auf dem USB-Laufwerk: acht Zeilen im selben Block (%s)", z(ndl)));
    pruefe(nm10 && nm10->PkgAnzahl == 1 && strstr(z(nm10), "Zusatzinhalt-Datei: Nebelpfad Paket 10"), a_fmt(A0, "2 Zusatzinhalte auf der M.2: einzeln (%s)", z(nm10)));
    pruefe(nup && strstr(z(nup), "Nebelpfad · nicht installiert – Update-Datei 01.05"), a_fmt(A0, "Update: %s", z(nup)));
    pruefe(kopf && strstr(kern_art_info(A0, kopf), "gerade nicht installiert") && kern_ampel(kopf) == AMPEL_ROT, a_fmt(A0, "Kasten: %s", kopf ? kern_art_info(A0, kopf) : "-"));
    {
        int nt = 0; kblock *b = block_mit(1, kopf, &nt);
        bool reihe = b != NULL;
        for (int i = 1; b && i < b->teile.n; i++) { const eintrag *x = b->teile.e[i - 1], *y = b->teile.e[i];
            int rx = x->PkgArt == PKG_UPDATE ? 1 : x->PkgArt == PKG_DLC ? 2 : 0, ry = y->PkgArt == PKG_UPDATE ? 1 : y->PkgArt == PKG_DLC ? 2 : 0;
            if (i > 1 && rx > ry) reihe = false; }
        int soll_nt = PKG_EINZELN_MAX < 8 ? 10 : 17;
        pruefe(b && nt == soll_nt && b->kopf == kopf && reihe && !strcmp(b->name, "Nebelpfad · nicht installiert"),
               a_fmt(A0, "Block \"%s\": alle Zeilen, oben die Installationsdateien, dann Update, dann Zusatzinhalte (%d)", b ? b->name : "-", nt));
        /* Codex-Prüfung 83 (P3): die Reihenfolge bleibt, auch wenn die Größen bekannt sind (kern_bloecke sortiert dann nach Größe) */
        kern_groessen_im_hintergrund(K, nie, NULL, nichts, NULL);   /* alles zählen - die Zeile mit 8 Zusatzinhalten ist dann die größte */
        b = block_mit(1, kopf, &nt); reihe = b != NULL;
        for (int i = 2; b && i < b->teile.n; i++) { const eintrag *x = b->teile.e[i - 1], *y = b->teile.e[i];
            int rx = x->PkgArt == PKG_UPDATE ? 1 : x->PkgArt == PKG_DLC ? 2 : 0, ry = y->PkgArt == PKG_UPDATE ? 1 : y->PkgArt == PKG_DLC ? 2 : 0;
            if (rx > ry) reihe = false; }
        pruefe(reihe && kern_eintrag_groesse(K, ndl, true), "Reihenfolge Installationsdatei, Update, Zusatzinhalte auch nach dem Zählen (Zusatzinhalte größer)");
    }
    printf("== Befund 12: doppelt, App nicht installiert, ohne Spielnummer, Rest des Ordners, Tiefe\n");
    pruefe(nu && nm && nu->Doppelt.n == 1 && nu->Doppelt.e[0] == nm && strstr(z(nu), "doppelt: auch auf der M.2-SSD") && strstr(z(nm), "doppelt: auch auf dem USB-Laufwerk"),
           a_fmt(A0, "gleiche Datei (Name und Größe) auf USB-Laufwerk und M.2: %s | %s", z(nu), z(nm)));
    eintrag *zb = mit_pfad("/mnt/usb0/PS4/Zeichenbrett - CUSA40004.pkg");
    pruefe(zb && zb->Kat == 6 && zb->PkgOhneSpiel && !strcmp(zb->BlockName, "Zeichenbrett · nicht installiert"), a_fmt(A0, "App nicht installiert: Block unter Apps (%s, Bereich %d)", z(zb), zb ? zb->Kat : -1));
    {   /* NEU 2.0 (Konsolentest .43 26.12.2026): GTA VI hieß "00000000PREORDER", Titel nur mit PKG-Dateien standen unter INSTALLIERT */
        printf("== 2.0: nicht installiert (nur PKG-Dateien) - Name und Abschnitt in der Übersicht\n");
        eintrag *pre = mit_pfad("/mnt/usb0/GTA/EP0001-CUSA40030_00-00000000PREORDER.pkg"), *ste = mit_pfad("/mnt/usb0/GTA/Sternenfall - CUSA40030 - v1.00 - EU.pkg");
        eintrag *kw = mit_pfad("/mnt/usb0/GTA/CUSA40031.pkg"), *g16 = mit_pfad("/mnt/usb0/GTA/ABCDEFGHIJKLMNOP - CUSA40032.pkg");
        eintrag *gk = pre && pre->PkgOhneSpiel ? pre : ste && ste->PkgOhneSpiel ? ste : NULL;
        pruefe(pre && (!pre->PkgTitel || !pre->PkgTitel[0]) && ste && ste->PkgTitel && !strcmp(ste->PkgTitel, "Sternenfall") && gk && gk->BlockName
               && !strcmp(gk->BlockName, "Sternenfall · nicht installiert") && gk->PkgOhneTitel && !strcmp(gk->PkgOhneTitel, "Sternenfall") && !strstr(z(pre), "PREORDER (")
               && !zeile_mit("00000000PREORDER ·"),
               a_fmt(A0, "Kennwort der Inhaltskennung (00000000PREORDER) ist kein Name: Block \"%s\", Name \"%s\" (%s | %s)", gk && gk->BlockName ? gk->BlockName : "-",
                     gk && gk->PkgOhneTitel ? gk->PkgOhneTitel : "-", z(pre), z(ste)));
        pruefe(kw && kw->PkgOhneSpiel && (!kw->PkgTitel || !kw->PkgTitel[0]) && kw->PkgOhneTitel && !strcmp(kw->PkgOhneTitel, "CUSA40031"),
               a_fmt(A0, "Kennwort im Kopf der PKG-Datei: kein Name, es steht die Spielnummer da (%s, Name \"%s\")", z(kw), kw && kw->PkgOhneTitel ? kw->PkgOhneTitel : "-"));
        pruefe(g16 && g16->PkgOhneSpiel && g16->PkgOhneTitel && !strcmp(g16->PkgOhneTitel, "ABCDEFGHIJKLMNOP"),
               a_fmt(A0, "Gegenprobe: ein echter Name aus 16 Großbuchstaben bleibt (%s)", z(g16)));
        ktitel *ts = NULL, *tm = NULL; int ns = kern_reiter_titel(K, A0, REITER_SPIELE, SORT_GROESSTE, &ts), nm2 = kern_reiter_titel(K, A0, REITER_MEDIEN, SORT_GROESSTE, &tm);
        const ktitel *t30 = NULL, *t02 = NULL, *t01 = NULL, *t04 = NULL, *t03 = NULL; bool reihe = true; int vor = 0, n_np = 0;
        for (int i = 0; i < ns; i++) {
            const ktitel *t = &ts[i]; int r = t->installiert ? 0 : t->nur_pkg ? 1 : 2;
            if (r < vor) reihe = false; vor = r; if (t->nur_pkg) n_np++;
            if (t->installiert && t->nur_pkg) reihe = false;
            if (!strcmp(t->id, "CUSA40030")) t30 = t; else if (!strcmp(t->id, "CUSA40002")) t02 = t; else if (!strcmp(t->id, "CUSA40001")) t01 = t;
        }
        for (int i = 0; i < nm2; i++) { const ktitel *t = &tm[i]; if (!strcmp(t->id, "CUSA40004")) t04 = t; else if (!strcmp(t->id, "CUSA40003")) t03 = t; }
        pruefe(t30 && !t30->installiert && t30->nur_pkg && !strcmp(t30->name, "Sternenfall") && t30->haupt && t30->haupt->kopf == gk,
               a_fmt(A0, "Kachel nur mit PKG-Dateien: nicht installiert, Abschnitt \"nur Installationsdateien\", Name ohne Zusatz (\"%s\", installiert %d, nur_pkg %d)",
                     t30 ? t30->name : "-", t30 ? t30->installiert : -1, t30 ? t30->nur_pkg : -1));
        pruefe(t02 && !t02->installiert && t02->nur_pkg && !strcmp(t02->name, "Nebelpfad"), a_fmt(A0, "Nebelpfad (PKG auf USB und M.2): nur_pkg, \"%s\"", t02 ? t02->name : "-"));
        pruefe(t01 && t01->installiert && !t01->nur_pkg, "Gegenprobe: installiertes Spiel mit PKG-Dateien bleibt installiert");
        pruefe(reihe && n_np >= 4, a_fmt(A0, "Reihenfolge Spiele: installiert, dann nur Installationsdateien (%d), dann Reste", n_np));
        pruefe(t04 && !t04->installiert && t04->nur_pkg && !strcmp(t04->name, "Zeichenbrett") && t03 && t03->installiert && !t03->nur_pkg,
               a_fmt(A0, "Medien: App nur als PKG unter Medien, nicht installiert (\"%s\"); installierte App bleibt installiert", t04 ? t04->name : "nicht unter Medien"));
    }
    eintrag *un = mit_pfad("/mnt/usb0/PS4/unbekannt.pkg");
    pruefe(un && un->Kat == 5 && !un->PkgId && !un->Begleit && !un->ToolKachel && kern_ampel(un) == AMPEL_ROT && strstr(kern_art_info(A0, un), "ließ sich nicht lesen"),
           a_fmt(A0, "PKG ohne lesbare Spielnummer: unter Sonstiges, rot (%s)", z(un)));
    eintrag *rest = mit_pfad("/mnt/usb0/PS4/Cover");
    bool pkg_drin = false; for (int j = 0; rest && j < rest->PfadeBasis.n; j++) if (strstr(rest->PfadeBasis.e[j], ".pkg")) pkg_drin = true;
    pruefe(rest && rest == mit_pfad("/mnt/usb0/PS4/liesmich.txt") && rest->PfadeBasis.n == 2 && !pkg_drin && strstr(rest->Text, "PS4  (ohne PKG-Dateien)"),
           a_fmt(A0, "der Rest des Ordners PS4 ist EIN Eintrag ohne die PKG-Dateien (%s)", rest ? rest->Text : "-"));
    {   /* 1.0.10 (PS5-Test da_Chris86 12.11.2026, Bild von 1.0.9): ps4mounts Notiz origin.txt geht mit ihrer PKG-Datei, ohne PKG ein Rest */
        eintrag *bp = mit_pfad("/mnt/usb0/ps4/CUSA40021/app.pkg"), *bn = mit_pfad("/mnt/usb0/ps4/CUSA40021/origin.txt"), *bw = mit_pfad("/mnt/usb0/ps4/CUSA40022/origin.txt");
        pruefe(bp && bp == bn && bp->PfadeBasis.n == 2 && bp->Art == ART_PAKET_DATEI, a_fmt(A0, "ps4mount-Notiz im Eintrag ihrer PKG-Datei (%s)", bp ? bp->Text : "-"));
        pruefe(!mit_pfad("/mnt/usb0/ps4/CUSA40022") && !mit_pfad("/mnt/usb1/ps4/CUSA40023"), "Notiz ohne PKG: nur die Datei, nie der ganze Ordner (Codex-Prüfung 168)");
        pruefe(bw && bw != bp && bw->PfadeBasis.n == 1 && bw->Art == ART_REST && strstr(bw->Text, "Notiz von ps4mount ohne PKG-Datei"),
               a_fmt(A0, "ps4mount-Notiz ohne PKG-Datei: ein Rest (%s, Art %d)", bw ? bw->Text : "-", bw ? bw->Art : -1));
        eintrag *oz = mit_pfad("/mnt/usb0/ps4/CUSA40024/origin.txt"), *fp = mit_pfad("/mnt/usb0/ps4/CUSA40024/app.pkg"), *eb = mit_pfad("/mnt/usb1/ps4/CUSA40023/origin.txt");
        pruefe(oz && fp && oz != fp && fp->PfadeBasis.n == 1 && !fp->PkgNotiz && oz->Art != ART_REST && strstr(oz->Text, "ps4  (ohne PKG-Dateien)") && oz->PfadeBasis.n == 1,
               a_fmt(A0, "Ordner \"origin.txt\" ist keine Notiz: bleibt im Rest, nicht bei der PKG-Datei (%s, Art %d)", oz ? oz->Text : "-", oz ? oz->Art : -1));
        pruefe(eb && eb->PfadeBasis.n == 1 && eb->Art == ART_REST && strstr(eb->Text, "Notiz von ps4mount ohne PKG-Datei"),
               a_fmt(A0, "Bibliothek nur mit einer Notiz ohne PKG: ein Rest (%s)", eb ? eb->Text : "-"));
        pruefe(bp && bp->PkgNotiz && !strcmp(bp->PkgNotiz, "/mnt/usb0/ps4/CUSA40021/origin.txt"), "PKG-Eintrag kennt seine Notiz (PkgNotiz)");
        eintrag *mp = mit_pfad("/mnt/ext1/ps4/CUSA40025/app.pkg"), *mn = mit_pfad("/mnt/ext1/ps4/CUSA40025/origin.txt"), *mw = mit_pfad("/mnt/ext1/ps4/CUSA40026/origin.txt");
        pruefe(mp && mp == mn && mp->PkgNotiz, a_fmt(A0, "M.2: Notiz im Eintrag ihrer PKG-Datei (Codex-Prüfung 167) (%s)", mp ? mp->Text : "-"));
        pruefe(mw && mw->Art == ART_REST && strstr(mw->Text, "Notiz von ps4mount ohne PKG-Datei"), a_fmt(A0, "M.2: Notiz ohne PKG ein Rest (%s)", mw ? mw->Text : "-"));
    }
    eintrag *ts = mit_pfad("/mnt/usb0/Sammlung/A/B/C/Tiefsee - CUSA40005 - v1.00.pkg"), *zt = mit_pfad("/mnt/usb0/Sammlung/A/B/C/D/Zu tief - CUSA40006.pkg");
    eintrag *sa = mit_pfad("/mnt/usb0/Sammlung/A/notiz.txt");
    pruefe(ts && ts->PkgOhneSpiel && zt && zt->PkgOhneSpiel && sa && sa->PfadeBasis.n == 1 && strstr(sa->Text, "Sammlung  (ohne PKG-Dateien)") && !mit_pfad("/mnt/usb0/Sammlung/A/B/C/D"),
           a_fmt(A0, "PKG vier und fünf Ordner tief gefunden, der Rest ohne PKG-Datei (%s)", sa ? sa->Text : "-"));

    printf("== Codex-Prüfung 83\n");
    {   /* P1: kein Rest-Eintrag "(ohne PKG-Dateien)" darf eine PKG-Datei enthalten */
        const char *pk = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (!strstr(f->TextBasis, "ohne PKG-Dateien")) continue;
            for (int j = 0; j < f->PfadeBasis.n; j++) if (strstr(f->PfadeBasis.e[j], ".pkg")) pk = f->PfadeBasis.e[j]; }
        pruefe(!pk, a_fmt(A0, "kein Eintrag \"(ohne PKG-Dateien)\" mit einer PKG-Datei (%s)", pk ? pk : "-"));
    }
    {   /* NEU 1.0.10 (PS5-Test 11.11.2026, Playden): 9 Ebenen werden geprüft (Grenze 64 wie die Löschprüfung) - beide PKG-Dateien stehen bei
         * ihrem Spiel. Erst unter 64 Ebenen bleibt ein Ordner ungeprüft: EIN Eintrag, rot, nie "(ohne PKG-Dateien)" (Codex-Prüfung 83) */
        eintrag *fl = mit_pfad("/mnt/usb0/Tief/1/Flach - CUSA40008.pkg"), *gr = mit_pfad("/mnt/usb0/Tief/1/2/3/4/5/6/7/8/9/Grund - CUSA40007.pkg");
        pruefe(fl && fl->PkgArt && gr && gr->PkgArt, a_fmt(A0, "9 Ebenen tief: beide PKG-Dateien gefunden und bei ihrem Spiel (%s | %s)", z(fl), z(gr)));
        eintrag *gt = mit_pfad("/mnt/usb0/Ganztief"); const char *ohne = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f == gt) continue;
            for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], "/mnt/usb0/Ganztief/", 19)) ohne = f->PfadeBasis.e[j]; }
        pruefe(gt && gt->PkgOffen && gt->PfadeBasis.n == 1 && !strcmp(gt->PfadeBasis.e[0], "/mnt/usb0/Ganztief") && !ohne,
               a_fmt(A0, "tiefer als 64 Ebenen: der Ordner bleibt EIN Eintrag, rot (%s%s%s)", z(gt), ohne ? " | einzeln: " : "", ohne ? ohne : ""));
    }
    eintrag *tf = mit_pfad("/mnt/usb0/Viele");
    pruefe(tf && !tf->PkgArt && !mit_pfad("/mnt/usb0/Viele/Paket - CUSA40011.pkg") && tf->PkgOffen && tf->Rot && kern_ampel(tf) == AMPEL_ROT
           && strstr(kern_art_info(A0, tf), "Nach PKG-Dateien konnte PS5 Cleanup hier nicht suchen") && strstr(kern_art_info(A0, tf), "darum nur einzeln wählbar") && strstr(kern_folge(tf), "kann PKG-Dateien enthalten"),
           a_fmt(A0, "Ordner mit über 10000 Dateien (PKG-Suche nicht möglich): EIN Eintrag, rot, nur einzeln, mit Grund (Codex-Prüfung 90) (%s)", z(tf)));
    {   /* Gegenprobe: ein geprüfter Ordner ohne PKG-Datei bleibt, wie er war */
        int offen = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->PkgOffen) offen++;
        pruefe(offen == 2, a_fmt(A0, "nur die ungeprüften Ordner sind so markiert (Viele, Ganztief: %d)", offen));
    }
    eintrag *ur = mit_pfad("/user/data/ps5upload/backups"), *up = mit_pfad("/user/data/ps5upload/Wolkenreise - CUSA40001 - v1.04 - EU - Update.pkg");
    pruefe(ur && ur->ToolOrdner && !strcmp(ur->ToolOrdner, "/user/data/ps5upload") && ur->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(ur) == AMPEL_ROT && ur->Kat == 6
           && up && up->ToolKachel == sp, a_fmt(A0, "Rest eines Tool-Ordners mit Sicherung bleibt rot unter Apps (%s, Bereich %d), seine PKG-Datei beim Spiel (%s)", z(ur), ur ? ur->Kat : -1, z(up)));
    eintrag *u1 = mit_pfad("/mnt/usb1/DLC/EP0001-CUSA40002_00-NEBELDLC00000020.pkg");
    pruefe(ndl && (PKG_EINZELN_MAX < 8 ? ndl->PkgAnzahl == 8 : nd_einzeln) && u1 && u1->PkgAnzahl == 1 && u1->Begleit == kopf,
           a_fmt(A0, "zweites USB-Laufwerk: seine 3 Zusatzinhalte bleiben einzeln, nicht in der Zeile des ersten (%s)", z(u1)));
    eintrag *w0 = p2, *w1u = mit_pfad("/mnt/usb1/PS4/Wolkenreise - CUSA40001 - v1.02 - EU - Update.pkg");
    pruefe(w0 && w1u && w0->Doppelt.n == 1 && w0->Doppelt.e[0] == w1u && strstr(z(w0), "doppelt: auch auf einem anderen USB-Laufwerk"),
           a_fmt(A0, "dieselbe Datei auf zwei USB-Laufwerken: doppelt (%s)", z(w0)));
    eintrag *ll = mit_pfad("/mnt/usb0/PS4/Leerlauf - CUSA40009 - v1.00.pkg"), *lk = kachel("CUSA40009");
    /* PS5-Test 07.11.2026 (da_Chris86 08:46 "Doppelteinträge"): bis dahin eigener Block "· nicht installiert" (Codex-Prüfung 83) - jetzt im
     * Block des Spiels, mit eigenem Text */
    pruefe(lk && ll && ll->ToolKachel == lk && ll->PkgSpielFehlt && !ll->PkgOhneSpiel && strstr(kern_art_info(A0, ll), "nur ein Rest") && kern_ampel(ll) == AMPEL_ROT,
           a_fmt(A0, "leerer Rest /user/app/CUSA40009: PKG im Block des Spiels, Text \"nur ein Rest\" (PS5-Test 07.11.2026) (%s | Kopf: %s)", z(ll), z(lk)));
    eintrag *m0 = mit_pfad("/mnt/ext1/PKG/EP0001-CUSA40002_00-NEBELDLC00000000.pkg");
    bool nd_dopp = ndl && ndl->Doppelt.n == 1 && ndl->Doppelt.e[0] == m0 && strstr(z(ndl), "doppelt: auch auf der M.2-SSD"); for (int i = 1; i < 8; i++) if (!nd8[i] || nd8[i]->Doppelt.n) nd_dopp = false;
    if (PKG_EINZELN_MAX >= 8) pruefe(m0 && m0->Doppelt.n == 1 && m0->Doppelt.e[0] == ndl && strstr(z(m0), "doppelt: auch auf dem USB-Laufwerk") && nd_dopp,
           a_fmt(A0, "nur 1 von 8 Dateien auch auf der M.2: genau diese beiden sagen doppelt, die anderen 7 nicht (%s | %s)", z(m0), z(ndl)));
    else pruefe(m0 && m0->PkgAnzahl == 1 && m0->Doppelt.n == 1 && m0->Doppelt.e[0] == ndl && ndl && ndl->Doppelt.n == 0 && strstr(z(m0), "doppelt: auch auf dem USB-Laufwerk") && !strstr(z(ndl), "doppelt"),
           a_fmt(A0, "nur 1 von 8 Dateien auch auf der M.2: die einzelne Datei sagt doppelt, die Zeile mit 8 nicht (Codex-Prüfung 85) (%s | %s)", z(m0), z(ndl)));
    eintrag *te = kachel("TEMU71030"), *tr = mit_pfad("/user/data/TestEmulator/backups");
    pruefe(te && tr && tr->ToolKachel == te && tr->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(tr) == AMPEL_ROT,
           a_fmt(A0, "unbekanntes Tool mit Kachel: Rest mit Sicherungen bleibt rot bei seiner Kachel (Codex-Prüfung 85) (%s, Art %d)", z(tr), tr ? tr->Art : -1));
    eintrag *tk = kachel("PPSA40010"), *tp = mit_pfad("/mnt/usb0/PS5/Totenreich - PPSA40010 - v1.00.pkg");
    pruefe(tk && strstr(tk->TextBasis, " - ShadowMount: ") && tp && tp->ToolKachel == tk && tp->PkgSpielFehlt && !tp->PkgOhneSpiel && strstr(kern_art_info(A0, tp), "nur ein Rest"),
           a_fmt(A0, "tote ShadowMount-Kachel: PKG im Block der Kachel, Text \"nur ein Rest\" (Codex-Prüfung 85, PS5-Test 07.11.2026) (%s | Kachel: %s)", z(tp), z(tk)));
    eintrag *lw = kachel("LEER71033"), *lp = mit_pfad("/mnt/usb0/Leerwerkzeug-LEER71033.pkg"), *vw = kachel("VOLL71034"), *vp = mit_pfad("/mnt/usb0/Vollwerkzeug-VOLL71034.pkg");
    pruefe(lw && lp && lp->ToolKachel == lw && lp->PkgSpielFehlt && !lp->PkgOhneSpiel && strstr(kern_art_info(A0, lp), "nur ein Rest"),
           a_fmt(A0, "Tool-Kachel mit leerem App-Ordner: PKG bei ihr, Text \"nur ein Rest\" (Codex-Prüfung 90, PS5-Test 07.11.2026) (%s)", z(lp)));
    pruefe(vw && vp && vp->ToolKachel == vw && !vp->PkgOhneSpiel && !vp->PkgSpielFehlt && !strstr(kern_art_info(A0, vp), "nur ein Rest"),
           a_fmt(A0, "Gegenprobe: Tool-Kachel mit Inhalt - PKG steht bei ihr (%s)", z(vp)));
    {   /* Codex-Prüfung 93: PKG-Datei neben einer Kopie von PS5 Cleanup steht bei ihrem Spiel, nicht in "alles außer PS5 Cleanup" */
        eintrag *pp = mit_pfad("/user/data/pldmgr/Pakete/Wolkenreise - CUSA40001 - v1.06 - EU - Update.pkg"), *pr = mit_pfad("/user/data/pldmgr/local/notiz.txt");
        const char *drin = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f == pp) continue;
            for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], "/user/data/pldmgr/Pakete", 24)) drin = f->PfadeBasis.e[j]; }
        (void)pr; (void)drin; (void)pp;
        /* NEU 1.4 (#312): Kopien von PS5 Cleanup sind nicht mehr geschützt - der Ordner mit der Kopie ist ein Ordner wie jeder andere (keine
         * Sammelzeile "alles außer PS5 Cleanup" mehr), die PKG-Datei und die Kopie stehen in wählbaren Einträgen */
        eintrag *ep = enthalten("/user/data/pldmgr/Pakete/Wolkenreise - CUSA40001 - v1.06 - EU - Update.pkg"), *ec = enthalten("/user/data/pldmgr/local/ps5c/ps5c.elf");
        pruefe(ep && !ep->Gesperrt && ec && !ec->Gesperrt && !zeile_mit("alles außer PS5 Cleanup"),
               a_fmt(A0, "seit #312: PKG-Datei und Kopie von PS5 Cleanup in einem Ordner - beide wählbar, keine Sonderzeile \"alles außer PS5 Cleanup\" (%s | %s)", z(ep), z(ec)));
    }
    {   /* Codex-Prüfung 98 (P1): die Sammelzeile "alles außer PS5 Cleanup" eines Tool-Ordners mit Spielstand-Sicherung bleibt Daten des
         * Tool-Ordners (rot, nicht "neu herunterladen"), ebenso der Rest eines dort aufgeteilten Unterordners; die PKG-Dateien stehen einzeln */
        eintrag *sr = mit_pfad("/user/data/ps5save/backups"), *sa = mit_pfad("/user/data/ps5save/ablage/notiz.txt"), *su = mit_pfad("/user/data/sicherer/backups");
        eintrag *s1 = mit_pfad("/user/data/ps5save/Sternfall - CUSA40041 - v1.00.pkg"), *s2 = mit_pfad("/user/data/ps5save/ablage/Sternfall - CUSA40041 - v1.01 - Update.pkg");
        pruefe(sr && sr->ToolOrdner && !strcmp(sr->ToolOrdner, "/user/data/ps5save") && sr->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(sr) == AMPEL_ROT && sr->Rot,
               a_fmt(A0, "Sammelzeile neben PS5 Cleanup mit Spielstand-Sicherung bleibt rot (Codex-Prüfung 98) (%s, Art %d)", z(sr), sr ? sr->Art : -1));
        (void)sa; (void)s1; (void)s2; (void)su;
        /* NEU 1.4 (#312): ohne Schutz der Kopie gibt es die Sammelzeile nicht mehr - der Unterordner und der unbekannte Ordner sind wählbar,
         * die Spielstand-Sicherung bleibt rot (oben), der unbekannte Ordner ist nicht "neu herunterladen" */
        eintrag *ea = enthalten("/user/data/ps5save/ablage/notiz.txt"), *eu = enthalten("/user/data/sicherer/backups");
        pruefe(ea && !ea->Gesperrt && eu && !eu->Gesperrt && !strstr(kern_art_info(A0, eu), "neu herunterladen"),
               a_fmt(A0, "seit #312: Unterordner und unbekannter Ordner neben einer Kopie wählbar, der unbekannte nicht \"neu herunterladen\" (%s | %s, Art %d)", z(ea), z(eu), eu ? eu->Art : -1));
    }
    {   /* PS5-Test 07.11.2026 (da_Chris86 08:46): der Entpack-Ordner von Orbit Store gehört zu dem Spiel darin (Gegenprobe: zwei verschiedene
         * Spielnummern - bleibt für sich); eine PKG-Datei im PS5-Format (Nummer nicht lesbar) im Daten-Ordner eines Tools steht beim Tool */
        eintrag *sw = kachel("PPSA40042"), *ox = mit_pfad("/mnt/ext1/homebrew/.orbit-extract-a1b2c3d4"), *oy = mit_pfad("/mnt/ext1/homebrew/.orbit-extract-e5f6a7b8");
        pruefe(sw && ox && ox->ToolKachel == sw && ox->Kat == sw->Kat && oy && !oy->ToolKachel,
               a_fmt(A0, "Entpack-Ordner von Orbit steht beim Spiel darin, ein gemischter bleibt für sich (PS5-Test 07.11.2026) (%s | %s)", z(ox), z(oy)));
        eintrag *fp = mit_pfad("/user/data/TestEmulator/TestEmulator_2.0.pkg");
        pruefe(fp && te && fp->ToolKachel == te && !fp->PkgId && fp->Kat == te->Kat && kern_ampel(fp) == AMPEL_ROT && strstr(kern_art_info(A0, fp), "im Ordner von TestEmulator")
               && strstr(z(fp), "TestEmulator_2.0.pkg"),
               a_fmt(A0, "PKG ohne lesbare Nummer im Daten-Ordner eines Tools steht beim Tool, mit Dateinamen (PS5-Test 07.11.2026) (%s, Bereich %d)", z(fp), fp ? fp->Kat : -1));
        eintrag *nk = kachel("NURP71035"), *np = mit_pfad("/user/data/Nurpaket/Nurpaket_1.0.pkg"), *fr = mit_pfad("/user/data/Fremdablage/fremd.pkg");
        pruefe(nk && np && np->ToolKachel == nk && np->Kat == nk->Kat && strstr(z(np), "Nurpaket_1.0.pkg") && fr && !fr->ToolKachel && fr->Kat == 5,
               a_fmt(A0, "nur eine PKG-Datei im Ordner (kein Rest): steht trotzdem beim Tool; Ordner ohne Kachel bleibt unter Sonstiges (Codex-Prüfung 102) (%s | %s)", z(np), z(fr)));
        eintrag *wk = kachel("WEBD71036"), *wp = mit_pfad("/user/data/ps5-webdateien/setup.pkg");
        pruefe(wk && wp && wp->ToolKachel == wk, a_fmt(A0, "dieselbe Namensregel wie für den Ordner, auch \"ps5-\" vorne (Codex-Prüfung 103) (%s)", z(wp)));
        eintrag *oz = mit_pfad("/mnt/ext1/homebrew/.orbit-extract-c9c9c9c9");
        pruefe(oz && !oz->ToolKachel, a_fmt(A0, "Verknüpfung .orbit-extract-... gehört zu keinem Spiel (Codex-Prüfung 102) (%s)", z(oz)));
    }
    {   /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86: Orbit Store "in einem Block unter Apps"): Tool-Kachel und App über ShadowMount mit
         * GENAU demselben Namen sind ein Block unter Apps - mit der Spieldatei-Zeile; Gegenprobe: zwei gleichnamige Kacheln unter Apps */
        eintrag *tk = kachel("ORBT71040"), *sm = kachel("PPSA71041"), *sd = mit_pfad("/mnt/ext1/homebrew/PPSA71041.ffpkg");
        int nt = 0; kblock *b = tk ? block_mit(6, tk, &nt) : NULL;
        bool alle = b && b->kopf == tk;
        bool sm_drin = false, sd_drin = false;
        for (int j = 0; b && j < b->teile.n; j++) { if (b->teile.e[j] == sm) sm_drin = true; if (b->teile.e[j] == sd) sd_drin = true; }
        pruefe(tk && sm && sd && sm->Begleit == tk && !sm->ToolKachel && sm->Kat == 6 && sm->KatHer == 1 && sd->SmDatei && sd->Kat == 6 && alle && sm_drin && sd_drin,
               a_fmt(A0, "Sternhafen: Tool-Kachel, ShadowMount-Kachel und Spieldatei in EINEM Block unter Apps, die ShadowMount-Kachel nur zur Anzeige (Begleit, Codex-Prüfung 108) (%d Teile: %s | %s | %s)", nt, z(tk), z(sm), z(sd)));
        eintrag *zw = kachel("PPSA71044");
        pruefe(zw && zw->Kat == 1 && !zw->ToolKachel, a_fmt(A0, "Gegenprobe: zwei gleichnamige Kacheln unter Apps - ShadowMount-Kachel bleibt unter Spiele (%s, Bereich %d)", z(zw), zw ? zw->Kat : -1));
        eintrag *lf = kachel("PPSA71045"), *lfd = mit_pfad("/mnt/ext1/homebrew/PPSA71045.ffpkg");
        pruefe(lf && lf->Kat == 6 && lf->KatHer == 1 && lfd && lfd->Kat == 6 && lfd->KatHer == 1, a_fmt(A0, "App über ShadowMount (laut Angaben eine App) steht unter Apps, samt Spieldatei, und wird gelöscht wie unter Spiele (Codex-Prüfung 108) (%s, Bereich %d/%d | %s, Bereich %d/%d)",
               z(lf), lf ? lf->Kat : -1, lf ? lf->KatHer : -1, z(lfd), lfd ? lfd->Kat : -1, lfd ? lfd->KatHer : -1));
        /* Codex-Prüfung 109 (P3): Reihenfolge im Block und Zählen als EIN Block; tote ShadowMount-App */
        int ism = -1, isd = -1;
        for (int j = 0; b && j < b->teile.n; j++) { if (b->teile.e[j] == sm) ism = j; if (b->teile.e[j] == sd) isd = j; }
        groesse *gsm = sm ? kern_eintrag_groesse_in(K, A0, sm, true) : NULL, *gsd = sd ? kern_eintrag_groesse_in(K, A0, sd, true) : NULL;
        pruefe(gsm && gsd && gsd->Bytes > gsm->Bytes && ism > 0 && isd == ism + 1,
               a_fmt(A0, "Sternhafen: Spieldatei (%lld Byte) steht direkt hinter ihrer Kachel (%lld Byte), obwohl sie größer ist (Codex-Prüfung 109) (Platz %d und %d)",
                     gsd ? gsd->Bytes : -1LL, gsm ? gsm->Bytes : -1LL, ism, isd));
        const char *btk = tk ? ablauf_block_schluessel(A0, tk) : "-";
        pruefe(tk && sm && sd && !strcmp(ablauf_block_schluessel(A0, sm), btk) && !strcmp(ablauf_block_schluessel(A0, sd), btk),
               "Sternhafen zählt beim Bestätigen als EIN Block, wie in der Auswahl (Codex-Prüfung 109)");
        eintrag *dapp = kachel("APPN71047"), *dsm = kachel("PPSA71048");
        int ndt = 0; kblock *db = dapp ? block_mit(6, dapp, &ndt) : NULL; bool dsm_drin = false;
        for (int j = 0; db && j < db->teile.n; j++) if (db->teile.e[j] == dsm) dsm_drin = true;
        pruefe(dapp && dsm && dsm->Begleit == dapp && db && db->kopf == dapp && dsm_drin && !strcmp(ablauf_block_schluessel(A0, dsm), ablauf_block_schluessel(A0, dapp)),
               a_fmt(A0, "Doppelapp: installierte App und dieselbe App über ShadowMount - ein Block, auch beim Zählen (Prüfer 110) (%s | %s)", z(dapp), z(dsm)));
        eintrag *ll = kachel("PPSA71046");
        pruefe(ll && ll->Kat == 6 && ll->KatHer == 1 && ll->Art == ART_SM_TOT && kern_ampel(ll) != AMPEL_GELB,
               a_fmt(A0, "App über ShadowMount ohne Spieldatei (tote Kachel): unter Apps, Art wie unter Spiele (Codex-Prüfung 109) (%s, Bereich %d/%d, Art %d)",
                     z(ll), ll ? ll->Kat : -1, ll ? ll->KatHer : -1, ll ? ll->Art : -1));
    }
    {   /* NEU 1.0.10 (da_Chris86 12.11.2026, Durchsicht seiner PS5): Web-Zwischenspeicher und ps4mount-Daten je Kennung, Sicherungen eines Tools
         * neben Sonys App-Datenbank */
        eintrag *vk = kachel("VOLL71034"), *vw = mit_pfad("/system_data/httpcache/nobackup/VOLL71034"), *vs = mit_pfad("/system_data/ps4mount/stage/VOLL71034");
        pruefe(vk && vw && vs && vw != vs && vw->ToolKachel == vk && vs->ToolKachel == vk && vw->Kat == vk->Kat && strstr(z(vw), "Web-Zwischenspeicher") && strstr(z(vs), "ps4mount-Daten")
               && !strstr(z(vw), "nicht mehr installiert") && vw->Art == ART_REST && vs->Art == ART_TOOL_DATEN,
               a_fmt(A0, "Web-Zwischenspeicher und ps4mount-Daten einer installierten App: zwei Einträge unter ihrer Kachel, der Zwischenspeicher grün (da_Chris86 12.11.2026 06:48) (%s [%s] | %s [%s])",
                     z(vw), kern_folge_kurz(vw), z(vs), kern_folge_kurz(vs)));
        {   /* NEU 1.5 (#587): Spiel auf der M.2, intern nur der leere App-Ordner - Web-Zwischenspeicher und Zusatzinhalt-Infos im Block des
             * installierten Spiels (nicht unter Sonstiges), einzeln wählbar und frei (kein Schutz) */
            eintrag *bw = mit_pfad("/system_data/httpcache/nobackup/CUSA45870"), *ba = mit_pfad("/user/appmeta/addcont/CUSA45870");
            const eintrag *bkw = bw ? bw->ToolKachel : NULL, *bka = ba ? ba->ToolKachel : NULL;
            bool m2 = false;
            for (int q = 0; bkw && q < bkw->PfadeBasis.n; q++) if (strstr(bkw->PfadeBasis.e[q], "/mnt/ext1/user/app/CUSA45870")) m2 = true;
            pruefe(bw && ba && bw->MitApp == 1 && ba->MitApp == 1 && bkw && bkw == bka && m2 && bw->Kat == bkw->Kat && ba->Kat == bkw->Kat
                   && !bw->Gesperrt && !ba->Gesperrt && kern_erlaubt(K, "/system_data/httpcache/nobackup/CUSA45870") && kern_erlaubt(K, "/user/appmeta/addcont/CUSA45870"),
                   a_fmt(A0, "#587: Web-Zwischenspeicher und Zusatzinhalt-Infos eines Spiels auf der M.2 (intern leerer Ordner) im Block des installierten Spiels (%s | %s | Kopf %s)",
                         z(bw), z(ba), bkw ? z(bkw) : "-"));
        }
        eintrag *yt = kachel("PPSA01650"), *yw = mit_pfad("/system_data/httpcache/nobackup/PPSA01650");
        pruefe(yt && yw && yw->ToolKachel == yt && yw->Art == ART_REST, a_fmt(A0, "Zwischenspeicher eines Jailbreak-Einstiegs (YouTube, Y2JB): bei YouTube, nicht unter Sonstiges (%s)", z(yw)));
        {   /* da_Chris86 12.11.2026 06:44-06:59: Playden und seine Spiele */
            eintrag *pk = kachel("FAKE77031"), *k1 = kachel("FAKE78001"), *k2 = kachel("FAKE78002");
            eintrag *s1 = mit_pfad("/user/data/playden-games/223850"), *d1 = mit_pfad("/user/data/playden/games/steam-223850");
            eintrag *s2 = mit_pfad("/mnt/ext1/playden/games/22380"), *d2 = mit_pfad("/user/data/playden/games/steam-22380");
            eintrag *rest = mit_pfad("/user/data/playden-games/999");
            pruefe(pk && k1 && k2 && kern_kopf_von(K, k1, k1->Kat) == pk && kern_kopf_von(K, k2, k2->Kat) == pk,
                   a_fmt(A0, "die Kacheln der Playden-Spiele stehen im Block von Playden (%s | %s)", z(k1), z(k2)));
            /* NEU 1.0.10 (da_Chris86 12.11.2026 15:25): die Spielstände stehen im Bereich Spielstände, nicht im Block (bestätigt 16.11.2026 16:59) */
            pruefe(s1 && s1->ToolKachel == k1 && strstr(z(s1), "3DMark – Spieldateien") && s1->PfadeBasis.n == 1 && s1->PlSpiel && !strcmp(s1->PlSpiel, "FAKE78001")
                   && d1 && d1->Kat == 2 && !d1->ToolKachel && d1->PlSpst && !strcmp(d1->PlSpst, "FAKE78001") && d1 != s1 && strstr(z(d1), "3DMark – Spielstände und Einstellungen") && d1->Art == ART_TOOL_DATEN_WICHTIG && d1->Rot,
                   a_fmt(A0, "3DMark: Spieldateien unter seiner Kachel, Spielstände (rot) im Bereich Spielstände (%s [%s] | %s [%s])", z(s1), s1 ? kern_folge_kurz(s1) : "-", z(d1), d1 ? kern_folge_kurz(d1) : "-"));
            pruefe(s2 && s2->ToolKachel == k2 && d2 && d2->Kat == 2 && !d2->ToolKachel && k1->PlSpiel && k2->PlSpiel && !strcmp(k2->PlSpiel, "FAKE78002"),
                   a_fmt(A0, "Fallout: Spieldateien auf der M.2 unter seiner Kachel, Spielstände im Bereich Spielstände (%s | %s)", z(s2), z(d2)));
            {   /* NEU 1.1 (Codex-Prüfungen 349/350): "Alles bereinigen" mit M.2 - die Spieldateien eines Playden-Spiels auf der M.2 zählen dort als
                 * Spiel (sonst fehlt der Warnhinweis "Auch die Spiele auf M.2 werden gelöscht"), unabhängig vom Bereich */
                kern_kv kv1[4], kv2[4]; kern_komplett_vorschau(K, true, false, kv1);
                const char *alt = s2 ? s2->PlSpiel : NULL; int kat = s2 ? s2->Kat : 0;
                if (s2) s2->PlSpiel = NULL;
                kern_komplett_vorschau(K, true, false, kv2);
                int mit_apps = -1; if (s2) { s2->PlSpiel = alt; s2->Kat = 6; kern_kv kv3[4]; kern_komplett_vorschau(K, true, false, kv3); mit_apps = kv3[ORT_M2].spiele; s2->Kat = kat; }
                pruefe(s2 && kv1[ORT_M2].spiele == kv2[ORT_M2].spiele + 1 && mit_apps == kv1[ORT_M2].spiele,
                       a_fmt(A0, "Alles bereinigen mit M.2: Playden-Spieldateien auf der M.2 zählen dort als Spiel, auch im Bereich Apps (M.2: %d Spiele, ohne: %d, unter Apps: %d)",
                             kv1[ORT_M2].spiele, kv2[ORT_M2].spiele, mit_apps));
            }
            {   eintrag *sv = mit_pfad("/user/data/playden/games/steam-223850.saves"), *kp = mit_pfad("/user/data/playden/games/steam-400.kept");
                pruefe(sv && sv->Kat == 2 && sv->PlSpst && strstr(z(sv), "3DMark – Sicherung der Spielstände") && kp && kp->Kat == 2 && kp->PlSpst && !kp->PlSpst[0]
                       && strstr(z(kp), "Portal – Spielstände und Einstellungen (Playden, Spiel nicht mehr installiert)") && kp->Rot,
                       a_fmt(A0, "Sicherung der Spielstände und aufgehobene Spielstände eines deinstallierten Spiels: im Bereich Spielstände (%s | %s)", z(sv), z(kp))); }
            pruefe(rest && rest->ToolKachel == pk && !strstr(z(rest), "Spieldateien (Playden)"), a_fmt(A0, "ein Ordner, den die Liste keinem Playden-Spiel zuordnet, bleibt bei Playden (%s)", z(rest)));
            {   /* Codex-Prüfung 160 */
                eintrag *g7 = mit_pfad("/user/data/playden-games/777"), *g6 = mit_pfad("/user/data/playden/games/steam-6");
                pruefe(g7 && g7->ToolKachel == pk && g6 && g6->Kat == 2 && g6->PlSpst && !strcmp(g6->PlSpst, "FAKE78006"),
                       a_fmt(A0, "derselbe Ordner bei zwei Spielen: bleibt bei Playden, die eigenen Spielstände je Spiel (Codex-Prüfung 160 (1)) (%s | %s)", z(g7), z(g6)));
                eintrag *m8 = mit_pfad("/user/data/playden/games/steam-888/save.dat"), *c8 = mit_pfad("/user/data/playden/games/steam-888/ps5c.elf");
                (void)m8; (void)c8;
                eintrag *e8 = enthalten("/user/data/playden/games/steam-888/save.dat"), *k8 = enthalten("/user/data/playden/games/steam-888/ps5c.elf");
                pruefe(e8 && e8->Kat == 2 && e8->PlSpst && k8 && !k8->Gesperrt,   /* NEU 1.4 (#312): die Kopie ist nicht mehr gesperrt */
                       a_fmt(A0, "seit #312: Spielstände mit Kopie von PS5 Cleanup - Spielstände beim Spiel, die Kopie wählbar (%s | %s)", z(e8), z(k8)));
                eintrag *o5 = mit_pfad("/user/data/playden-games/555"), *o5d = mit_pfad("/user/data/playden/games/steam-555");
                pruefe((!o5 || o5->ToolKachel == pk) && o5d && o5d->Kat == 2 && o5d->PlSpst && !o5d->PlSpst[0] && (o5 || mit_pfad("/user/data/playden-games")) ,   /* Codex-Prüfung 163 (9): seine Spielstände unter Spielstände */
                       a_fmt(A0, "Spiel in der Liste ohne Kachel: seine Ordner bleiben bei Playden (Codex-Prüfung 160 (4)) (%s | %s)", z(o5), z(o5d)));
                eintrag *st1 = mit_pfad("/user/data/homebrew/FAKE78001");
                pruefe(st1 && !st1->Rot,   /* hier keine ShadowMount-Spieldatei - gelb/rot nach Beleg prüft test_sm (Modus playden) */
                       a_fmt(A0, "Starter eines Playden-Spiels: gelb, nicht rot (da_Chris86 12.11.2026 07:49) (%s [%s])", z(st1), st1 ? kern_folge_kurz(st1) : "-"));
            }
            bool unsinn = false;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; const char *t = f->TextBasis ? f->TextBasis : "";
                if (strstr(t, "FAKE78003") || strstr(t, "FAKE78004") || (strstr(t, "(Playden)") && !f->PlSpst && !(f->ToolKachel && f->ToolKachel->KachelId && !strncmp(f->ToolKachel->KachelId, "FAKE78", 6)))) unsinn = true; }
            pruefe(!unsinn && !mit_pfad("/user/data/homebrew") && !mit_pfad("/user/data/pldmgr/payloads"),
                   "Pfade außerhalb von Playdens Spiele-Ordnern und fremde Kennungen in der Liste: nicht beachtet");
            /* der ganze Block Playden: alle Zeilen; die Kachel eines Spiels: nur das Spiel */
            kblock *b = NULL, *bp = NULL; int nb = pk ? kern_bloecke(K, A0, pk->Kat, SORT_AZ, &b) : 0;
            for (int x = 0; x < nb; x++) if (b[x].kopf == pk) bp = &b[x];
            bool alle = bp != NULL; const eintrag *soll[] = { k1, k2, s1, s2, rest };
            for (int t = 0; bp && t < bp->teile.n; t++) if (bp->teile.e[t] == d1 || bp->teile.e[t] == d2) alle = false;   /* Spielstände nicht im Block */
            for (int q = 0; bp && q < 5; q++) { bool drin = false; for (int t = 0; t < bp->teile.n; t++) if (bp->teile.e[t] == soll[q]) drin = true; if (!drin) alle = false; }
            /* NEU 1.1 (da_Chris86 16.11.2026 15:55): jedes Spiel ist eine Untergruppe im Block - seine Kachel (Ebene 2), direkt darunter seine
             * Spieldateien (Ebene 3) */
            int ik1 = -1, is1 = -1, ik2 = -1, is2 = -1;
            for (int t = 0; bp && t < bp->teile.n; t++) { const eintrag *e = bp->teile.e[t]; if (e == k1) ik1 = t; if (e == s1) is1 = t; if (e == k2) ik2 = t; if (e == s2) is2 = t; }
            bool gruppen = bp && bp->ebene && ik1 > 0 && is1 > ik1 && ik2 > 0 && is2 > ik2 && bp->ebene[ik1] == 2 && bp->ebene[is1] == 3 && bp->ebene[ik2] == 2 && bp->ebene[is2] == 3;
            for (int t = ik1 + 1; gruppen && t <= is1; t++) if (bp->ebene[t] != 3) gruppen = false;
            for (int t = ik2 + 1; gruppen && t <= is2; t++) if (bp->ebene[t] != 3) gruppen = false;
            pruefe(alle && gruppen, a_fmt(A0, "Block Playden: jedes Spiel als Untergruppe mit seinen Spieldateien, ohne Spielstände (%d Zeilen)", bp ? bp->teile.n : 0));
            if (pk && k1 && k2 && s1 && s2 && d1 && d2 && bp) {
                /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12): Playden läuft und lässt sich nicht beenden - alles von Playden bleibt diesmal */
                unlink("playden_web.zu");
                setenv("PLAYDEN_WEB", "bleibt", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                k2->Wahl = true; kern_abhaengige_mitnehmen(K);
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                pruefe(r.Unveraendert >= 2 && da("/user/app/FAKE78002") && da("/mnt/ext1/playden/games/22380/FalloutNV.exe") && pl_hat("FAKE78002", "22380"),
                       a_fmt(A0, "Playden lässt sich nicht beenden: Fallout bleibt ganz, auch in Playdens Listen (unverändert %d)", r.Unveraendert));
                {   /* NEU 2.1 (E-0201-09): "Alles bereinigen" ohne M.2, die Kachel scheitert, "Noch einmal versuchen": die Spieldateien auf der M.2 bleiben - auch wenn man danach noch etwas anderes an- oder abhakt */
                    ablauf ab; ablauf_ui ui; memset(&ui, 0, sizeof ui); ablauf_init(&ab, K, &ui);
                    kern_waehle_komplett(K, false, false); kern_abhaengige_mitnehmen(K); bool c1 = !s2->Wahl; int beh = K->PL_BEHALTEN;
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    K->PL_BEHALTEN = 0; K->LAUF_BEHALTEN = beh;   /* wie nach dem neuen Nachschauen */
                    ablauf_eintrag_setzen(&ab, k2, true); bool c2 = s2->Wahl;   /* ohne die Begrenzung käme die M.2 mit */
                    NOCHMAL_A = k2; NOCHMAL_B = NULL; ablauf_nochmal_begrenzen(&ab, nochmal_cb, NULL); bool c3 = k2->Wahl && !s2->Wahl;
                    eintrag *x = d1 ? d1 : d2; ablauf_eintrag_setzen(&ab, x, true); ablauf_eintrag_setzen(&ab, x, false); bool c4 = k2->Wahl && !s2->Wahl;
                    ablauf_eintrag_setzen(&ab, s2, true); bool c5 = s2->Wahl;   /* ausdrücklich angehakt: geht mit */
                    ablauf_eintrag_setzen(&ab, k2, false); ablauf_eintrag_setzen(&ab, k2, true); bool c6 = s2->Wahl; K->LAUF_BEHALTEN = 0;
                    pruefe(c1 && c2 && c3 && c4 && c5 && c6, a_fmt(A0, "E-0201-09: nach \"Alles bereinigen\" ohne M.2 nimmt \"Noch einmal versuchen\" nichts von der M.2 mit, nur ausdrücklich Angehaktes (%d%d%d%d%d%d)", c1, c2, c3, c4, c5, c6));
                }
                /* nur die Kachel gewählt: das ganze Spiel geht mit (wie Playdens Uninstall) - Playden läuft, PS5 Cleanup beendet es vorher */
                setenv("PLAYDEN_WEB", "laeuft", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                k2->Wahl = true; kern_abhaengige_mitnehmen(K);
                pruefe(s2->Wahl && !d2->Wahl, "nur die Kachel gewählt: die Spieldateien gehen mit, die Spielstände nicht");
                r = kern_fuehre_loeschung(K, ja, NULL);
                setenv("PLAYDEN_WEB", "zu", 1);
                pruefe(r.Fehler == 0 && r.Teilweise == 0 && access("playden_web.zu", F_OK) == 0 && !da("/mnt/ext1/playden/games/22380") && da("/user/data/playden/games/steam-22380/save.dat") && !da("/user/app/FAKE78002")
                       && da("/user/data/playden-games/223850/3DMark.exe") && da("/user/data/playden/games/steam-223850/save.dat") && da("/user/app/FAKE78001")
                       && da("/user/data/playden/kits/playden-kit/wine.bin") && da("/user/app/FAKE77031"),
                       a_fmt(A0, "nur Fallout gewählt: Playden beendet, Fallout weg, seine Spielstände bleiben, 3DMark und Playden bleiben (Fehler %d, teilweise %d)", r.Fehler, r.Teilweise));
                pruefe(!pl_hat("FAKE78002", "22380") && pl_hat("FAKE78001", "223850") && pl_liste_gut(),
                       "Fallout aus Playdens Listen ausgetragen (Eintrag, Reservierung, Zeile der Spieleliste), 3DMark und alles andere unverändert");
                /* Codex-Prüfung 163 (4): läuft 3DMark gerade, bleiben Spieldateien und Spielstände - auch wenn nur die Spielstände gewählt sind */
                setenv("LAEUFT", "FAKE78001", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                d1->Wahl = true; s1->Wahl = true; kern_abhaengige_mitnehmen(K);
                r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("LAEUFT");
                pruefe(da("/user/data/playden/games/steam-223850/save.dat") && da("/user/data/playden-games/223850/3DMark.exe") && da("/user/app/FAKE78001") && pl_hat("FAKE78001", "223850") && r.Unveraendert >= 2,
                       a_fmt(A0, "das Spiel läuft gerade: Spielstände, Spieldateien, Kachel und Playdens Listen bleiben (unverändert %d)", r.Unveraendert));
                /* da_Chris86 12.11.2026 16:00: läuft das Spiel gerade (Playden ist dann zu), lehnt Sony die Kachel ab - dann bleibt alles */
                setenv("UNINSTALL", "ok", 1); setenv("UNINSTALL_NIE", "FAKE78001", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                k1->Wahl = true; kern_abhaengige_mitnehmen(K);
                r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("UNINSTALL"); unsetenv("UNINSTALL_NIE");
                pruefe(da("/user/app/FAKE78001") && da("/user/data/playden-games/223850/3DMark.exe") && pl_hat("FAKE78001", "223850") && r.Unveraendert >= 1,
                       a_fmt(A0, "Sony lehnt die Kachel ab (z. B. das Spiel läuft): Kachel, Spieldateien und Playdens Listen bleiben (unverändert %d, Fehler %d)", r.Unveraendert, r.Fehler));
                /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, PS5-Test 19:49): ein Spiel, das nur noch in Playdens Listen steht - angeboten (ohne Datei,
                 * in Playdens Block, grün), gelöscht wird nur der Eintrag; arbeitet Playden gerade daran, wird es nicht angeboten */
                eintrag *nl = nur_liste("FAKE78010");
                pruefe(nl && nl->Pfade.n == 0 && kern_kopf_von(K, nl, nl->Kat) == pk && nl->Art == ART_REST && !nl->Rot && strstr(z(nl), "Nur noch in Playdens Liste") && !nur_liste("FAKE78011"),
                       a_fmt(A0, "nur noch in Playdens Liste: angeboten ohne Datei, in Playdens Block, grün - nicht, wenn Playden gerade daran arbeitet (%s [%s])", z(nl), nl ? kern_folge_kurz(nl) : "-"));
                if (nl) {
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    nl->Wahl = true; kern_abhaengige_mitnehmen(K);
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    pruefe(r.Fehler == 0 && r.Teilweise == 0 && !pl_irgendwo("FAKE78010", "1010") && pl_irgendwo("FAKE78011", "1011") && pl_hat("FAKE78001", "223850")
                           && da("/user/app/FAKE78001") && da("/user/data/playden-games/223850/3DMark.exe") && da("/user/app/FAKE77031"),
                           a_fmt(A0, "nur noch in Playdens Liste: ausgetragen (Eintrag, Reservierung, Zeile), alles andere bleibt (Fehler %d, teilweise %d)", r.Fehler, r.Teilweise));
                }
                /* NEU 1.0.10 (20:06): lässt sich Playdens Liste vor dem Löschen nicht als änderbar prüfen (hier: installs.json hat zwei Namen -
                 * so ersetzt PS5 Cleanup sie nie), bleibt das ganze Spiel unverändert - keine halbe Deinstallation (19:49: Kachel und Dateien weg,
                 * Playden zeigte das Spiel weiter) */
                {
                    const char *ij = VERB(A0, W, "/user/data/playden/runtime-state/installs.json"), *hart = VERB(A0, W, "/user/data/playden/runtime-state/zweiter-name");
                    pruefe(link(ij, hart) == 0, "Vorbereitung: zweiter Name für installs.json");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    k1->Wahl = true; kern_abhaengige_mitnehmen(K);
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    unlink(hart);
                    pruefe(da("/user/app/FAKE78001") && da("/user/data/playden-games/223850/3DMark.exe") && da("/user/data/homebrew/FAKE78001") && pl_hat("FAKE78001", "223850")
                           && r.Teilweise == 0 && r.Fehler == 0 && r.Unveraendert >= 2,
                           a_fmt(A0, "Playdens Liste vorher nicht änderbar: 3DMark bleibt ganz - Kachel, Starter, Spieldateien, Listen (unverändert %d, teilweise %d, Fehler %d)", r.Unveraendert, r.Teilweise, r.Fehler));
                }
                {   /* NEU 1.0.10 (da_Chris86 22:40, Fallout-Test 19:49): Rechte-Bits sehen gut aus, das Schreiben selbst geht aber nicht - bis hier
                     * zeigte das erst der Versuch NACH dem Löschen (10,3 GB weg, Playden zeigte das Spiel weiter). Jetzt schreibt die Vorprüfung
                     * die Liste mit gleichem Inhalt neu - scheitert das, bleibt das ganze Spiel */
                    setenv("PL_KEIN_SCHREIBEN", "1", 1);
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    k1->Wahl = true; kern_abhaengige_mitnehmen(K);
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    unsetenv("PL_KEIN_SCHREIBEN");
                    pruefe(da("/user/app/FAKE78001") && da("/user/data/playden-games/223850/3DMark.exe") && da("/user/data/homebrew/FAKE78001") && pl_hat("FAKE78001", "223850")
                           && r.Teilweise == 0 && r.Fehler == 0 && r.Unveraendert >= 2,
                           a_fmt(A0, "Schreiben in Playdens Liste geht nicht (Rechte sehen gut aus): 3DMark bleibt ganz, nichts gelöscht (unverändert %d, teilweise %d, Fehler %d)", r.Unveraendert, r.Teilweise, r.Fehler));
                }
                {   /* NEU 2.1 (F-131, #3366): GOG wie Steam; (F-130, #4054): Playden antwortet erst beim dritten Mal eindeutig */
                    eintrag *n14 = nur_liste("FAKE78014");
                    pruefe(n14 != NULL && !nur_liste("FAKE78015"), "F-131 GOG-Spiel nur noch in Playdens Liste: angeboten, ein unbekannter Laden nicht");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    if (n14) n14->Wahl = true;
                    setenv("PLAYDEN_WEB", "unklar", 1); unlink("playden_web.zu"); K->vor_anhalten = pl_vor; pl_vor_n = 0;
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    setenv("PLAYDEN_WEB", "zu", 1); K->vor_anhalten = NULL;
                    pruefe(r.Unveraendert == 0 && r.Fehler == 0 && pl_vor_n >= 1, a_fmt(A0, "F-130 Playden antwortet erst nicht eindeutig: gewähltes Programm schließen, nachfragen, dann löschen (unverändert %d, geschlossen %d)", r.Unveraendert, pl_vor_n));
                    pruefe(n14 && !pl_irgendwo("FAKE78014", "gog-1454587428") && pl_irgendwo("FAKE78015", "neu-77") && lies_datei("/user/data/playden-games/.playden-games") && strstr(lies_datei("/user/data/playden-games/.playden-games"), "gog-14545874280\t"),
                           "F-131 GOG-Spiel aus Playdens Listen ausgetragen, die anderen Zeilen bleiben");
                }
                {   /* NEU 2.1 (F-131, PS5 .24 am 2.1.2027): importierte Spiele - auch aus Playdens Importliste, wie Playdens eigenes Entfernen */
#define PL_U1 "545e3a07-f56f-4bfb-b64a-b4ebf8994d21"
#define PL_U2 "9186ac93-dc58-4d8b-86fb-239563627a32"
#define PL_U3 "3c3c3c3c-0001-4222-8333-444455556666"
                    static const char IM[] = "/user/data/playden/runtime-state/imports.json";
                    static const char Z2[] = "{\"id\":\"" PL_U2 "\",\"title\":\"Zweites \\\"Ä\\\"\",\"volume\":\"internal\",\"folder\":\"playden-import/Zweites Testspiel\",\"program\":\"bin/b.exe\",\"state\":\"in_place\",\"added_at\":1798892658}";
                    static const char Z3[] = "{\"id\":\"" PL_U3 "\",\"title\":\"Drittes\",\"volume\":\"internal\",\"folder\":\"playden-import/Drittes\",\"program\":\"d.exe\",\"state\":\"in_place\",\"added_at\":1798892700}";
                    static const char R3[] = "{\"id\":\"" PL_U3 "\",\"volume\":\"internal\",\"folder\":\"playden-import/Drittes\",\"program\":\"d.exe\"}";
                    static const char R4[] = "{\"id\":\"66666666-7777-4888-9999-aaaaaaaaaaaa\",\"volume\":\"usb1\",\"folder\":\"playden/import/X\",\"program\":\"x.exe\"}";
                    static const char R1[] = "{\"id\":\"" PL_U1 "\",\"volume\":\"internal\",\"folder\":\"playden-import/Erstes Spiel\",\"program\":\"a.exe\"}";
                    static const char R2[] = "{\"id\":\"" PL_U2 "\",\"volume\":\"internal\",\"folder\":\"playden-import/Zweites Testspiel\",\"program\":\"bin/b.exe\"}";
                    eintrag *n16 = nur_liste("FAKE78016"), *k17 = kachel("FAKE78017"), *s17 = mit_pfad("/user/data/playden-import/Zweites Testspiel");
                    pruefe(n16 && k17 && s17 && k17->PlSpiel && s17->PlSpiel && !strcmp(s17->PlSpiel, "FAKE78017"), "F-131 importierte Spiele: nur noch in Playdens Liste angeboten; aus dem Importordner gespielt - sein Ordner gehört zum Spiel");
                    eintrag *s01 = mit_pfad("/user/data/playden-games/223850");
                    pruefe(s17 && s17->PlImport && s17->Art == ART_SPIEL_SICHERUNG && s17->Rot && s01 && !s01->PlImport && s01->Art == ART_DATEI && !s01->Rot, "F-135 importiertes Spiel: eigene Dateien, endgültig weg (rot); ein Spiel aus Steam bleibt: neu herunterladen");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    {   /* F-136 (Test an der .24 am 2.1.2027): neben einem importierten Spiel liegt ein noch nicht importiertes - es ist genauso selbst kopiert */
                        eintrag *ni = mit_pfad("/user/data/playden-import/Noch nicht importiert"); const char *sz = "";
                        if (ni) { ni->Wahl = true; sz = a_kopie(A0, kern_endgueltig_satz(K, A0)); ni->Wahl = false; }
                        eintrag *ps = NULL; for (int i = 0; i < K->Funde.n && !ps; i++) { eintrag *q = K->Funde.e[i]; if (q->PlSpst && !q->Gesperrt) ps = q; }
                        if (ps) { ps->Wahl = true; const char *s2 = a_kopie(A0, kern_endgueltig_satz(K, A0)); ps->Wahl = false; pruefe(strstr(s2, "1 Spielstand") != NULL, a_fmt(A0, "F-139 Abschlussfrage nennt die Spielstände eines Playden-Spiels (%s)", s2)); }
                        pruefe(ni && !ni->PlSpiel && ni->Art == ART_TOOL_DATEN_WICHTIG && ni->Rot && !strcmp(kern_folge_kurz(ni), "endgültig weg") && strstr(z(ni), "zum Importieren abgelegt"),
                               a_fmt(A0, "F-136 noch nicht importiertes Spiel im Importordner: endgültig weg (rot), nicht \"neu herunterladen\" (%s)", z(ni)));
                        pruefe(strstr(sz, "zum Importieren abgelegt hast (playden-import)") != NULL, a_fmt(A0, "F-136 die Abschlussfrage nennt die abgelegten PC-Spiele (%s)", sz));
                    }
                    {   /* Prüfung 817 P3-2: die Importliste lässt sich (erst beim Austragen) nicht ändern - die beiden anderen Listen stehen danach wieder Byte für Byte da */
                        const char *LI = "/user/data/playden/runtime-state/installs.json", *LG = "/user/data/playden-games/.playden-games";
                        const char *v1 = a_kopie(A0, lies_datei(LI)), *v2 = a_kopie(A0, lies_datei(LG)), *v3 = a_kopie(A0, lies_datei(IM));
                        if (n16) n16->Wahl = true;
                        setenv("PL_KEIN_SCHREIBEN", "imports.json", 1);
                        r = kern_fuehre_loeschung(K, ja, NULL);
                        unsetenv("PL_KEIN_SCHREIBEN");
                        bool g1 = !strcmp(v1, lies_datei(LI)), g2 = !strcmp(v2, lies_datei(LG)), g3 = !strcmp(v3, lies_datei(IM));
                        pruefe(g1 && g2 && g3 && strstr(v1, "FAKE78016") && r.Unveraendert == 1 && r.Teilweise == 0 && r.Fehler == 0,
                               a_fmt(A0, "F-131 Importliste nicht änderbar: alle drei Listen wie vorher, als unverändert gezählt (%d%d%d, unverändert %d, teilweise %d, Fehler %d)", g1, g2, g3, r.Unveraendert, r.Teilweise, r.Fehler));
                        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    }
                    if (n16) n16->Wahl = true;
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    bool weg16 = !pl_irgendwo("FAKE78016", "local-" PL_U1);   /* erst das: lies_datei hat nur einen Puffer */
                    const char *im = lies_datei(IM);
                    pruefe(r.Unveraendert == 0 && r.Teilweise == 0 && r.Fehler == 0 && weg16 && im && !strcmp(im, VERB(A0, "{\"version\":1,\"games\":[", Z2, ",", Z3, "],\"removed\":[", R4, ",", R1, "]}")),
                           "F-131 importiertes Spiel: aus allen drei Listen von Playden ausgetragen, in der Importliste als entfernt, der Rest Byte für Byte gleich");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    if (k17) k17->Wahl = true;
                    kern_abhaengige_mitnehmen(K);
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    bool weg17 = !pl_irgendwo("FAKE78017", "local-" PL_U2);
                    im = lies_datei(IM);
                    pruefe(r.Unveraendert == 0 && r.Teilweise == 0 && r.Fehler == 0 && !da("/user/app/FAKE78017") && !da("/user/data/playden-import/Zweites Testspiel") && da("/user/data/playden-import/Noch nicht importiert/c.exe")
                           && weg17 && im && !strcmp(im, VERB(A0, "{\"version\":1,\"games\":[", Z3, "],\"removed\":[", R4, ",", R1, ",", R2, "]}")),
                           a_fmt(A0, "F-131 aus dem Importordner gespielt: Kachel, Ordner und Listeneintrag weg, andere Ordner dort bleiben (unverändert %d, teilweise %d, Fehler %d)", r.Unveraendert, r.Teilweise, r.Fehler));
                    {   /* Prüfung 817 P2-2: nur beim eigenen Ordner den Haken weg - Kachel und Eintrag gehen, der Ordner bleibt (wie Playdens eigenes "Remove") */
                        eintrag *k18 = kachel("FAKE78018"), *s18 = mit_pfad("/user/data/playden-import/Drittes");
                        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                        ablauf ab; ablauf_ui ui; memset(&ui, 0, sizeof ui); ablauf_init(&ab, K, &ui);
                        bool a1 = false, a2 = false, a3 = false, a4 = false;
                        if (k18 && s18) {
                            ablauf_eintrag_setzen(&ab, k18, true); a1 = k18->Wahl && s18->Wahl;
                            ablauf_eintrag_setzen(&ab, s18, false); a2 = k18->Wahl && !s18->Wahl;
                            ablauf_eintrag_setzen(&ab, k18, false); ablauf_eintrag_setzen(&ab, k18, true); a3 = k18->Wahl && s18->Wahl;   /* alles abgewählt und neu gewählt: wieder das ganze Spiel */
                            ablauf_eintrag_setzen(&ab, k18, false); a4 = !k18->Wahl && !s18->Wahl;
                            /* Prüfung 818 P1-1: "Noch einmal versuchen" hakt nach dem Nachschauen nur die Kachel an - der behaltene Ordner bleibt, ein vorher gewählter kommt wieder mit */
                            K->LAUF_BEHALTEN = 0; s18->PlBleibt = false; ablauf_eintrag_setzen(&ab, k18, true); bool b1 = s18->Wahl;
                            NOCHMAL_A = k18; NOCHMAL_B = s18; ablauf_nochmal_begrenzen(&ab, nochmal_cb, NULL); bool b2 = k18->Wahl && s18->Wahl;
                            NOCHMAL_B = NULL; ablauf_nochmal_begrenzen(&ab, nochmal_cb, NULL); bool b3 = k18->Wahl && !s18->Wahl;
                            kern_abhaengige_mitnehmen(K); bool b4 = k18->Wahl && !s18->Wahl;
                            pruefe(b1 && b2 && b3 && b4, a_fmt(A0, "importiertes Spiel, noch einmal versuchen: ein behaltener Ordner wird nicht wieder angehakt (%d%d%d%d)", b1, b2, b3, b4));
                            ablauf_eintrag_setzen(&ab, k18, false); s18->Ort = ORT_USB_LAUFWERK; ablauf_eintrag_setzen(&ab, k18, true);   /* Prüfung 821 P3-1: wie auf dem USB-Laufwerk - der Ordner geht nie von selbst mit, angefasst hat ihn niemand */
                            pruefe(k18->Wahl && !s18->Wahl && !s18->PlBleibt, "importiertes Spiel auf dem USB-Laufwerk: sein Ordner wird nicht mit angehakt");
                            pruefe(!strcmp(kern_folge(s18), "deine Daten – endgültig weg"), "importiertes Spiel: die Zeile sagt \"deine Daten\", nicht \"Original-Spiele\"");
                        }
                        pruefe(a1 && a2 && a3 && a4, a_fmt(A0, "importiertes Spiel: Kachel nimmt den Ordner mit, der Ordner lässt sich einzeln behalten, neu gewählt ist wieder alles dabei (%d%d%d%d)", a1, a2, a3, a4));
                        r = kern_fuehre_loeschung(K, ja, NULL);
                        bool weg18 = !pl_irgendwo("FAKE78018", "local-" PL_U3);
                        im = lies_datei(IM);
                        pruefe(r.Unveraendert == 0 && r.Teilweise == 0 && r.Fehler == 0 && !da("/user/app/FAKE78018") && da("/user/data/playden-import/Drittes/d.exe") && weg18
                               && im && !strcmp(im, VERB(A0, "{\"version\":1,\"games\":[],\"removed\":[", R4, ",", R1, ",", R2, ",", R3, "]}")),
                               a_fmt(A0, "importiertes Spiel, Ordner behalten: Kachel und Listeneinträge weg, der Ordner bleibt (unverändert %d, teilweise %d, Fehler %d)", r.Unveraendert, r.Teilweise, r.Fehler));
                    }
                }
                {   /* Codex-Prüfung 169 (2): Sony führt die Kachel noch - der Listeneintrag bleibt, unverändert (nicht "teilweise") */
                    eintrag *n12 = nur_liste("FAKE78012");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    if (n12) n12->Wahl = true;
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    pruefe(n12 && pl_hat("FAKE78012", "1012") && r.Unveraendert == 1 && r.Teilweise == 0 && r.Fehler == 0,
                           a_fmt(A0, "nur noch in Playdens Liste, Sony führt die Kachel aber noch: Eintrag bleibt (unverändert %d, teilweise %d)", r.Unveraendert, r.Teilweise));
                    /* Codex-Prüfung 169 (1): scheitert die Vorprüfung, bleiben auch die aufgehobenen Spielstände dieses Spiels */
                    eintrag *n13 = nur_liste("FAKE78013"), *s13 = mit_pfad("/user/data/playden/games/steam-1013");
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    if (n13) n13->Wahl = true;
                    if (s13) s13->Wahl = true;
                    r = kern_fuehre_loeschung(K, ja, NULL);
                    pruefe(n13 && s13 && s13->PlSpst && da("/user/data/playden/games/steam-1013/drive_c/save.sav") && pl_irgendwo("FAKE78013", "1013") && r.Unveraendert == 2 && r.Teilweise == 0 && r.Fehler == 0,
                           a_fmt(A0, "Vorprüfung scheitert (zwei Zeilen): Listeneintrag und aufgehobene Spielstände bleiben (unverändert %d, teilweise %d)", r.Unveraendert, r.Teilweise));
                }
            }
        }
        if (lauf == 0) {   /* NEU 1.3 (da_Chris86 21.11.2026, PS5-Test DRIVECLUB): Dateien an Sony vorbei gelöscht - Name aus Sonys Titel-Liste */
            const char *pn = "";
            for (int i = 0; i < K->PS4.n; i++) { const ps4_spiel *s = K->PS4.e[i]; if (!strcmp(s->id, "CUSA77001")) pn = s->name; }
            eintrag *g = kachel("CUSA77001");
            pruefe(!strcmp(pn, "Testrennen") && g && strstr(z(g), "Testrennen") && !strstr(z(g), "unbekannt"),
                   a_fmt(A0, "Spiel ohne Dateien: Name aus Sonys Titel-Liste statt \"unbekannter Name\" (PS4-Liste \"%s\", Eintrag \"%s\")", pn, g ? z(g) : "-"));
        }
        if (lauf == 0) {   /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, TabShifter TBSH00001): Kachel ohne jede Datei */
            eintrag *v0 = kachel("VERW71060"), *v1 = kachel("VERW71061"), *v2 = kachel("VERW71062"), *v3 = kachel("VERW71063");
            pruefe(v0 && v0->Pfade.n == 0 && v0->Kat == 6 && v0->Art == ART_REST && !v0->KachelOrdner && strstr(z(v0), "Kachel ohne Dateien: Verwaiste Kachel (VERW71060)")
                   && !v1 && v2 && v2->Pfade.n > 0 && !strstr(z(v2), "ohne Dateien") && !v3,
                   a_fmt(A0, "Kachel ohne Dateien: angeboten (über Sony, grün); nicht bei Einhängeordner eines Tools, installiert oder System (%s [%s])", z(v0), v0 ? kern_folge_kurz(v0) : "-"));
            pruefe(v0 && !v0->SonyKachel && kern_ampel(v0) == AMPEL_GRUEN, a_fmt(A0, "... eine verwaiste Kachel bleibt grün: nichts geht verloren (%s)", v0 ? kern_folge_kurz(v0) : "-"));
            {   /* E-2712-24: Sonys Kachel, deren Programm nie geladen wurde (Share Factory auf 13.60/14.42) - angeboten, aber mit dem, was dann weg ist; ihre Bilder im selben Block */
                eintrag *v4 = kachel("VERW71064"), *b4 = mit_pfad("/user/appmeta/push_resource/VERW71064");
                pruefe(v4 && v4->Kat == 6 && v4->SonyKachel && strstr(z(v4), "Sonys Kachel, nicht heruntergeladen") && kern_ampel(v4) == AMPEL_GELB && !strcmp(kern_folge_kurz(v4), "Kachel ist danach weg"),
                       a_fmt(A0, "Sonys Kachel ohne Download: angeboten, gelb, \"Kachel ist danach weg\" (%s [%s])", z(v4), v4 ? kern_folge_kurz(v4) : "-"));
                pruefe(b4 && b4->ToolKachel == v4 && b4->MitApp == 1 && b4->Kat == 6 && !kern_nur_mit_spiel(K, b4), a_fmt(A0, "... ihre Kachelbilder stehen in ihrem Block, einzeln wählbar (%s)", z(b4)));
            }
            if (v0) {
                setenv("UNINSTALL", "ablehnen", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                v0->Wahl = true;
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                pruefe(r.Unveraendert == 1 && r.Fehler == 0 && r.Teilweise == 0, a_fmt(A0, "Kachel ohne Dateien, Sony lehnt ab, steht auch nicht in Sonys Datenbank: unverändert, sonst nichts (unverändert %d)", r.Unveraendert));
                pruefe(!strstr(kern_rest_text(K, A0), "bewusst in Ruhe") && strstr(kern_rest_text(K, A0), "schick mir das Protokoll"), "Gegenprobe: gewöhnliche Ablehnung ohne \"bewusst in Ruhe\", mit Bitte ums Protokoll");
                setenv("UNINSTALL", "ok", 1);
                r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("UNINSTALL");
                pruefe(r.Unveraendert == 0 && r.Fehler == 0 && r.Teilweise == 0, a_fmt(A0, "Kachel ohne Dateien, Sony entfernt sie: erledigt (Fehler %d)", r.Fehler));
                v0->Wahl = false;
            }
            /* NEU 1.0.10 (da_Chris86 21:56): direkt eingetragene Homebrew-Kachel (wie TabShifter) - Sony lehnt ab, dann gezielt aus Sonys
             * Datenbank: nur ihre Zeilen, alles andere gleich (kachel_db_vergleich.py im Lauf-Skript prüft die Dateien danach) */
            eintrag *kp = kachel("KOPI00001");
            pruefe(kp && kp->Pfade.n == 0 && strstr(z(kp), "Kachel ohne Dateien: Kopie (KOPI00001)"), a_fmt(A0, "direkt eingetragene Kachel ohne Dateien erkannt (%s)", z(kp)));
            {   /* NEU 1.0.10 (da_Chris86 23:43): ihr Programm (beim Payload Manager hochgeladen) steht unter ihr, wie bei jeder Kachel - beide unter Apps */
                eintrag *ke = mit_pfad("/user/data/pldmgr/payloads/local/kopie");
                pruefe(kp && ke && ke->ToolKachel == kp && kp->Kat == 6, a_fmt(A0, "Kachel ohne Dateien ist Kopf ihres Blocks: ihr Programm steht unter ihr (%s | %s, Bereich %d)", ke ? z(ke) : "-", kp ? z(kp) : "-", kp ? kp->Kat : -1));
            }
            if (kp) {
                char g[1200] = "", v[300] = ""; int zz = 0;
                pruefe(kachel_db_austragen(KZ_ORDNER, "KOPI00001", 1, &zz, g, sizeof g, v, sizeof v) == 0, a_fmt(A0, "vorher: KOPI00001 in Sonys Test-Datenbank austragbar (%s)", g));
                {   /* NEU 2.1 (E-0101-02): Sony lehnt ab, und ihre Kennung steht noch in einer Tabelle, in die sie nicht gehört - bewusst in Ruhe lassen, ohne nach einem
                     * Fehler zu klingen (rot: bis 2.0 "Bitte schick mir das Protokoll, damit ich das beheben kann") */
                    const char *py = "python3 -I -c \"import sqlite3,sys; a=sqlite3.connect(sys.argv[1]+'/app.db'); a.execute(sys.argv[2]); a.commit()\" '%s' \"%s\"";
                    char b[900]; snprintf(b, sizeof b, py, KZ_ORDNER, "INSERT INTO tbl_playlist_0437918234 VALUES (7, 'KOPI00001')");
                    bool ein = system(b) == 0;
                    setenv("UNINSTALL", "ablehnen", 1);
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    kp->Wahl = true; K->RM_FEHLER_N = 0; K->FEHLER_ZAHL = 0;
                    ergebnis ra = kern_fuehre_loeschung(K, ja, NULL);
                    unsetenv("UNINSTALL");
                    const char *rt = kern_rest_text(K, A0); bool kz = false;
                    for (int i = 0; i < K->RM_FEHLER_N; i++) if (strstr(K->RM_FEHLER[i], ".g-anders")) kz = true;
                    pruefe(ein && ra.Unveraendert == 1 && ra.Fehler == 0 && ra.Teilweise == 0 && strstr(rt, "bewusst in Ruhe") && strstr(rt, "kein Fehler") && !strstr(rt, "schick mir das Protokoll"),
                           a_fmt(A0, "Kennung steht an einer fremden Stelle: bleibt, klar gesagt, kein Fehler (unverändert %d:%s)", ra.Unveraendert, rt));
                    pruefe(kz && K->FEHLER_ZAHL == 0, a_fmt(A0, "Rückmeldung: Kennung g-anders, in der Liste \"unverändert\" statt \"Fehler\" (Fehlerzahl %d)", K->FEHLER_ZAHL));
                    snprintf(b, sizeof b, py, KZ_ORDNER, "DELETE FROM tbl_playlist_0437918234 WHERE id = 7");
                    pruefe(system(b) == 0 && kachel_db_austragen(KZ_ORDNER, "KOPI00001", 1, &zz, g, sizeof g, v, sizeof v) == 0, "danach ist die Test-Datenbank wieder wie vorher");
                }
                {   /* Codex-Prüfung 171 (1): Sony hat den Auftrag ANGENOMMEN, die Kachel steht aber noch da - Sony arbeitet vielleicht noch daran:
                     * dann nie an die Datenbank, die Kachel bleibt (nicht als gelöscht gemeldet) */
                    setenv("UNINSTALL", "angenommen", 1);
                    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                    kp->Wahl = true;
                    ergebnis r0 = kern_fuehre_loeschung(K, ja, NULL);
                    unsetenv("UNINSTALL");
                    int r1 = kachel_db_austragen(KZ_ORDNER, "KOPI00001", 1, &zz, g, sizeof g, v, sizeof v);
                    pruefe(r1 == 0 && r0.Unveraendert + r0.Fehler + r0.Teilweise > 0,
                           a_fmt(A0, "Sony nimmt an, Kachel bleibt: Sonys Datenbank unberührt, nicht als gelöscht gemeldet (unverändert %d, Fehler %d, teilweise %d; %s)", r0.Unveraendert, r0.Fehler, r0.Teilweise, g));
                }
                setenv("UNINSTALL", "ablehnen", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                kp->Wahl = true;
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("UNINSTALL");
                int rr = kachel_db_austragen(KZ_ORDNER, "KOPI00001", 1, &zz, g, sizeof g, v, sizeof v);
                pruefe(r.Fehler == 0 && r.Teilweise == 0 && r.Unveraendert == 0 && rr == -1 && strstr(g, "nicht genau einmal"),
                       a_fmt(A0, "Sony lehnt ab: aus Sonys Datenbank ausgetragen, als gelöscht gemeldet (Fehler %d, unverändert %d; danach: %s)", r.Fehler, r.Unveraendert, g));
                kp->Wahl = false;
            }
            /* dasselbe mit Dateien (aktive Kachel, wie TabShifter vor dem Löschen): Sony lehnt ab -> aus Sonys Datenbank, dann die Dateien */
            eintrag *k2 = kachel("KOPI00002");
            pruefe(k2 && k2->KachelOrdner && da("/user/app/KOPI00002"), a_fmt(A0, "aktive direkt eingetragene Kachel mit App-Ordner (%s)", z(k2)));
            if (k2) {
                setenv("UNINSTALL", "ablehnen", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                k2->Wahl = true; kern_abhaengige_mitnehmen(K);
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("UNINSTALL");
                char g[1200] = "", v[300] = ""; int zz = 0;
                int rr = kachel_db_austragen(KZ_ORDNER, "KOPI00002", 1, &zz, g, sizeof g, v, sizeof v);
                pruefe(r.Fehler == 0 && r.Teilweise == 0 && r.Unveraendert == 0 && rr == -1 && !da("/user/app/KOPI00002") && !da("/user/appmeta/KOPI00002") && !da("/system_data/priv/appmeta/KOPI00002"),
                       a_fmt(A0, "aktive Kachel, Sony lehnt ab: aus Sonys Datenbank ausgetragen, Dateien gelöscht (Fehler %d, teilweise %d, unverändert %d)", r.Fehler, r.Teilweise, r.Unveraendert));
                k2->Wahl = false;
            }
        }
        {   /* NEU 1.0.10 (da_Chris86 22:40): Zusatzinhalt allein gewählt - zuerst Sonys Eintrag (addcont.db) über Sony, nachgewiesen, dann die Dateien.
             * Lehnt Sony ab, bleiben die Dateien (sonst stünde ein Zusatzinhalt ohne Dateien in Sonys Liste) */
            eintrag *dl = mit_pfad("/user/addcont/PPSA55555/dlc1");
            pruefe(dl != NULL && !dl->KachelId, a_fmt(A0, "Zusatzinhalt PPSA55555/dlc1 ist ein eigener Eintrag (%s)", dl ? z(dl) : "-"));
            if (dl) {
                setenv("ZUSATZ", "ablehnen", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                dl->Wahl = true;
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                pruefe(da("/user/addcont/PPSA55555/dlc1") && r.Unveraendert == 1 && r.Fehler == 0 && r.Teilweise == 0,
                       a_fmt(A0, "Sony trägt den Zusatzinhalt nicht aus: Dateien bleiben, unverändert (unverändert %d, Fehler %d)", r.Unveraendert, r.Fehler));
                setenv("ZUSATZ", "ok", 1);
                r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("ZUSATZ");
                pruefe(!da("/user/addcont/PPSA55555/dlc1") && da("/user/app/PPSA55555") && r.Unveraendert == 0 && r.Fehler == 0 && r.Teilweise == 0,
                       a_fmt(A0, "Sony trägt den Zusatzinhalt aus: weg, das Spiel bleibt (unverändert %d, Fehler %d, teilweise %d)", r.Unveraendert, r.Fehler, r.Teilweise));
                dl->Wahl = false;
            }
            eintrag *d2 = mit_pfad("/user/addcont/PPSA77700/DLC1");
            if (d2) {   /* Codex-Prüfung 172 (2): Sony hat schon einen Teil ausgetragen (551) - das ist "teilweise", nie "unverändert" */
                setenv("ZUSATZ", "teil", 1);
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                d2->Wahl = true;
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                unsetenv("ZUSATZ");
                pruefe(r.Teilweise == 1 && r.Unveraendert == 0 && r.Fehler == 0, a_fmt(A0, "Sony trägt nur einen Teil aus: teilweise, nicht unverändert (teilweise %d, unverändert %d)", r.Teilweise, r.Unveraendert));
                d2->Wahl = false;
            } else pruefe(false, "Zusatzinhalt PPSA77700/DLC1 fehlt");
        }
        {   /* NEU 1.0.10 (da_Chris86 13.11.2026): ein Download allein gewählt - nur sein Ordner geht, die Programmdatei auf dem USB-Laufwerk
             * und der übrige Verwalter bleiben */
            eintrag *sr = mit_pfad("/user/data/pldmgr/payloads/repo/schattenwerk@e8cce5d1");
            if (sr) {
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                sr->Wahl = true;
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
                pruefe(!da("/user/data/pldmgr/payloads/repo/schattenwerk@e8cce5d1") && da("/mnt/usb0/Schattenwerk_1.7-beta11.elf") && da("/user/data/pldmgr/payloads/repo/klogsrv@e8cce5d1")
                       && da("/user/data/pldmgr/payloads/repo/kachelwerk@e8cce5d1") && da("/user/data/pldmgr/payloads/local/tabshifter") && da("/user/data/pldmgr/payloads/repo/schutzwerk@e8cce5d1/ps5c.elf")
                       && r.Fehler == 0 && r.Teilweise == 0 && r.Unveraendert == 0,
                       a_fmt(A0, "Download allein gelöscht: nur sein Ordner, sonst nichts (Fehler %d, teilweise %d, unverändert %d)", r.Fehler, r.Teilweise, r.Unveraendert));
                sr->Wahl = false;
            } else pruefe(false, "Download schattenwerk fehlt");
        }
        eintrag *ge = mit_pfad("/mnt/usb0/garlic-savemgr_v1.15-beta1.elf"), *gl = mit_pfad("/user/data/garlic-savemgr.instance.lock");
        pruefe(ge && gl && gl->Begleit && gl->Begleit == (ge->Begleit ? ge->Begleit : ge) && gl->Kat == 6 && strcmp(kern_folge_kurz(gl), "Inhalt unbekannt") != 0,
               a_fmt(A0, "Sperrdatei eines Payloads ohne Kachel (garlic-savemgr.instance.lock): bei seiner ELF-Datei, nicht \"Inhalt unbekannt\" (%s [%s] | %s)",
                     z(gl), gl ? kern_folge_kurz(gl) : "-", z(ge)));
        eintrag *rw = mit_pfad("/system_data/httpcache/nobackup/PPSA79999"), *rp = mit_pfad("/system_data/ps4mount/app/CUSA79998");
        pruefe(rw && !rw->ToolKachel && rw->Kat == 5 && !rw->Gesperrt && strstr(z(rw), "nicht mehr installierten App") && rp && !rp->ToolKachel && rp->Kat == 6 && !rp->Gesperrt
               && rw->Art == ART_REST && rp->Art == ART_REST
               && strstr(z(rp), "ps4mount – Daten einer nicht mehr installierten App"),
               a_fmt(A0, "dasselbe ohne App: Web-Zwischenspeicher Rest unter Sonstiges, ps4mount-Daten (GEÄNDERT 1.3, 22.11.2026) unter Apps bei ps4mount, beide wählbar (%s | %s)", z(rw), z(rp)));
        /* NEU 1.0.10 (da_Chris86 14.11.2026 19:36, Spider-Man 2) */
        {   /* NEU 1.3 (PS5-Test 21.11.2026 15:59): alles, was ps4mount je Spiel führt, steht in EINEM Eintrag - nichts bleibt liegen */
            eintrag *ra = mit_pfad("/system_data/ps4mount/addcont/CUSA79998"), *rs = mit_pfad("/user/data/ps4mount/CUSA79998.src"),
                    *rg = mit_pfad("/user/data/ps4mount/EP0001-CUSA79998_00-BONUS00000000001.acpg");
            pruefe(rp && ra == rp && rs == rp && rg == rp,
                   a_fmt(A0, "ps4mount-Daten je Spiel: auch addcont/<Kennung>, <Kennung>.src und <Inhalts-ID>.acpg im selben Eintrag (%d Pfade)", rp ? rp->PfadeBasis.n : -1));
            /* Codex-Prüfung 525 (1): der Ordner von ps4mount enthält die Dateien je Spiel nicht mehr - nur noch seinen Rest (Einstellungen) */
            eintrag *pc = mit_pfad("/user/data/ps4mount/config.txt");
            bool sauber = pc && pc != rp && !mit_pfad("/user/data/ps4mount");
            for (int q = 0; pc && q < pc->PfadeBasis.n; q++) if (strstr(pc->PfadeBasis.e[q], ".src") || strstr(pc->PfadeBasis.e[q], ".acpg")) sauber = false;
            pruefe(sauber, a_fmt(A0, "Ordner von ps4mount: ohne die Dateien je Spiel, nur der Rest (%s, %d Pfade)", z(pc), pc ? pc->PfadeBasis.n : -1));
            /* Codex-Prüfung 525 (2): nur eine Datei je Spiel zu einer Jailbreak-Kachel - hängt trotzdem an der Kachel und geht nur mit ihr */
            eintrag *yk = kachel("PPSA01650"), *ys = mit_pfad("/user/data/ps4mount/PPSA01650.src");
            pruefe(yk && ys && ys->MitApp == 2 && ys->ToolKachel == yk && kern_nur_mit_spiel(K, ys) && !kern_komplett_dabei(K, ys, true, true) == !kern_komplett_dabei(K, yk, true, true),
                   a_fmt(A0, "ps4mount-Datei einer Jailbreak-Kachel: an der Kachel, nur mit ihr (%s, Kachel %s)", z(ys), ys && ys->ToolKachel ? z(ys->ToolKachel) : "-"));
            /* NEU 1.3: gleichnamiger Daten-Ordner und Programm ohne Kachel stehen zusammen;
             * ein allgemeiner Name ("data") wird nie per Name zugeordnet */
            eintrag *zk = mit_pfad("/mnt/usb0/ZetaKit_v1.2.elf"), *zo = mit_pfad("/user/data/zetakit");
            const eintrag *zkk = zk ? (zk->Begleit ? zk->Begleit : zk) : NULL;
            const eintrag *zok = zo ? (zo->Begleit ? zo->Begleit : zo) : NULL;
            pruefe(zk && zo && zkk == zok, a_fmt(A0, "Programm ohne Kachel und gleichnamiger Daten-Ordner in EINEM Block (%s | %s)", z(zo), z(zk)));
            eintrag *dd = mit_pfad("/user/data/data");
            pruefe(dd && !dd->Begleit && !dd->ToolKachel, a_fmt(A0, "letzter Durchgang: allgemeiner Name \"data\" bleibt für sich (%s)", z(dd)));
            /* Codex-Prüfung 527 (3): nur WK_Store*.elf gehört zum Jailbreak, nicht ein fremdes Programm in einem ähnlich benannten Ordner */
            eintrag *we = mit_pfad("/user/data/pldmgr/payloads/local/wk_store"), *wn = mit_pfad("/user/data/pldmgr/payloads/local/wk_store_notes");
            pruefe(we && we->Jailbreak && wn && !wn->Jailbreak && wn->Kat != 7,
                   a_fmt(A0, "WK Store: Einrichtungs-Datei im Jailbreak-Block, fremdes Programm im Ordner wk_store_notes nicht (%s | %s)", z(we), z(wn)));
            /* Codex-Prüfung 527 (1): Sicherung von Sonys App-Datenbank im Ordner eines Programms ohne Kachel bleibt als Sicherung erkannt */
            /* NEU 1.3 (da_Chris86 22.11.2026 09:10): leere Datei im Kachel-Ordner (wie KRKN00001) - grüner Rest unter Sonstiges, geht mit "Alles
             * bereinigen"; eine Datei mit Inhalt dort wird nicht angeboten */
            eintrag *ld = mit_pfad("/user/app/ZZLR00007"), *ldi = mit_pfad("/user/app/ZZLR00008");
            pruefe(ld && ld->Kat == 5 && ld->Art == ART_REST && kern_ampel(ld) == AMPEL_GRUEN && strstr(ld->Text, "ZZLR00007") && kern_komplett_dabei(K, ld, false, false) && !ldi,
                   a_fmt(A0, "leere Datei im Kachel-Ordner: Rest unter Sonstiges, in \"Alles bereinigen\"; Datei mit Inhalt nicht angeboten (%s | %s)", z(ld), z(ldi)));
            eintrag *lg = mit_pfad("/user/data/ledger");
            pruefe(lg && kern_db_sicherung(lg) && lg->Kat != 7 && kern_komplett_dabei(K, lg, true, true),
                   a_fmt(A0, "Sicherung von Sonys App-Datenbank im Ordner eines Programms ohne Kachel: als Sicherung erkannt, geht seit 22.11.2026 mit \"Alles bereinigen\" (%s)", z(lg)));
            /* Codex-Prüfung 528 (1): nach dem Herauslösen der PKG-Datei bleibt der Rest des Ordners Sicherung; (2): mit gleichnamigem Original auf
             * dem USB-Stick bleibt die WK-Store-Datei im Jailbreak-Block und geht nicht mit "Alles bereinigen" */
            eintrag *l2 = mit_pfad("/user/data/ledger2/app.db");
            if (!l2) l2 = mit_pfad("/user/data/ledger2");
            pruefe(l2 && kern_db_sicherung(l2) && l2->Kat != 7 && kern_komplett_dabei(K, l2, true, true),
                   a_fmt(A0, "Sicherung von Sonys App-Datenbank neben einer PKG-Datei: Rest bleibt Sicherung, geht seit 22.11.2026 mit \"Alles bereinigen\" (%s)", z(l2)));
            pruefe(we && we->Jailbreak && we->Kat == 7 && !kern_komplett_dabei(K, we, true, true),
                   a_fmt(A0, "WK Store: Einrichtungs-Datei mit Original auf dem USB-Stick bleibt Jailbreak, nicht in \"Alles bereinigen\" (%s)", z(we)));
        }
        eintrag *sk = mit_pfad("/mnt/ext1/PKG/Sternfall - CUSA40071 - v1.00 - EU.pkg"), *sr = mit_pfad("/system_data/ps4mount/app/CUSA40071");
        pruefe(sk && sr && sk->PkgOhneSpiel && sr->Begleit == sk && sr->Kat == sk->Kat && sk->Kat == 1 && sr->KatHer == 6 && !sr->Gesperrt && sr->Art == ART_REST
               && strstr(z(sr), "ps4mount – Daten einer nicht mehr installierten App"),
               a_fmt(A0, "ps4mount-Daten eines nicht installierten Spiels: im Block seiner PKG-Datei unter Spiele, bleibt ein Rest (%s [Bereich %d, Art %d] | %s)",
                     z(sr), sr ? sr->Kat : -1, sr ? sr->Art : -1, z(sk)));
        pruefe(!mit_pfad("/system_data/httpcache/nobackup/NPXS40002") && !kern_erlaubt(K, "/system_data/httpcache/nobackup/NPXS40002"),
               "Web-Zwischenspeicher einer Sony-App (NPXS): nie angeboten, nie erlaubt");
        eintrag *tk = kachel("TBSH71050"), *tb = mit_pfad("/system_data/priv/mms/app.db.tabshifter.bak"), *fb = mit_pfad("/system_data/priv/mms/app.db.fremdtool.bak");
        pruefe(tb && tb->Art == ART_ALTE_SICHERUNG && kern_ampel(tb) != AMPEL_ROT && !strcmp(kern_folge_kurz(tb), "nicht mehr gebraucht"),
               a_fmt(A0, "Sicherung unter der Kachel ihres Programms: \"nicht mehr gebraucht\", nicht rot - der Haken auf den Block nimmt sie mit (da_Chris86 13.11.2026) (%s)", tb ? kern_folge_kurz(tb) : "-"));
        pruefe(tk && tb && tb == mit_pfad("/system_data/priv/mms/appinfo.db.tabshifter.bak") && tb->ToolKachel == tk && strstr(z(tb), "angelegt von tabshifter"),
               a_fmt(A0, "TabShifters Sicherungen von Sonys App-Datenbank: EIN Eintrag unter der Kachel TabShifter (%s)", z(tb)));
        pruefe(fb && !fb->ToolKachel && fb->Kat == 5 && !fb->Gesperrt && fb->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(fb) == AMPEL_ROT,
               a_fmt(A0, "Sicherung eines Tools ohne Kachel: Rest unter Sonstiges, rot (%s)", z(fb)));
        bool sony = false; const char *sn[4] = { "app.db.bak", "app.db", "app.bckdb", "addcont_backup.db" };
        for (int i = 0; i < 4; i++) { const char *sp = VERB(A0, "/system_data/priv/mms/", sn[i]); if (mit_pfad(sp) || kern_erlaubt(K, sp)) sony = true; }
        pruefe(!sony, "Sonys eigene Dateien (app.db, app.bckdb, addcont_backup.db) und ein namenloses app.db.bak: nie angeboten, nie erlaubt");
        /* selbst Hochgeladenes beim Payload Manager (da_Chris86 12.11.2026 05:59) */
        eintrag *pt = mit_pfad("/user/data/pldmgr/payloads/local/tabshifter"), *pe = mit_pfad("/user/data/pldmgr/payloads/local/einzelwerk");
        eintrag *pr = mit_pfad("/user/data/pldmgr/payloads/repo"), *pc = mit_pfad("/user/data/pldmgr/local/ps5c/ps5c.elf");
        if (!pr) pr = mit_pfad("/user/data/pldmgr/payloads/repo/klogsrv@e8cce5d1");   /* 1.0.10 (13.11.2026): repo aufgeteilt - klogsrv bleibt beim Verwalter */
        bool doppelt = false;   /* kein anderer Eintrag enthält die herausgelösten Ordner noch (als Ganzes oder als Ordner darüber) */
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f == pt || f == pe) continue;
            for (int j = 0; j < f->PfadeBasis.n; j++) { const char *q = f->PfadeBasis.e[j];
                if (!strcmp(q, "/user/data/pldmgr") || !strcmp(q, "/user/data/pldmgr/payloads") || !strcmp(q, "/user/data/pldmgr/payloads/local") || (strstr(q, "/pldmgr/payloads/local/") && !strstr(q, "/pldmgr/payloads/local/mitkopie/") && !strstr(q, "/pldmgr/payloads/local/mitkopie") && !strstr(q, "/pldmgr/payloads/local/kopie") && !strstr(q, "/pldmgr/payloads/local/upkg") && !strstr(q, "/pldmgr/payloads/local/wk_store") && !strstr(q, "/pldmgr/payloads/local/zweiwerk") && !strstr(q, "/pldmgr/payloads/local/dreiwerk"))) { doppelt = true; fprintf(stderr, "doppelt: %s\n", q); } } }   /* upkg: PKG darin, bleibt beim Verwalter (Codex-Prüfung 174 (P2)); zweiwerk/dreiwerk: eigene Fälle 2.0 (26.12.2026); wk_store*: eigene Fälle (Codex-Prüfung 527) */   /* mitkopie: eigener Fall (Codex-Prüfung 159 (3)); kopie: Programm der Kachel ohne Dateien (23:43) */
        pruefe(tk && pt && pt->ToolKachel == tk && pt->PfadeBasis.n == 1 && !pt->Gesperrt && strstr(z(pt), "von dir hochgeladen"),
               a_fmt(A0, "selbst hochgeladenes TabShifter.elf (payloads/local) steht unter der Kachel TabShifter (%s)", z(pt)));
        pruefe(pe && !pe->ToolKachel && pe->PfadeBasis.n == 1 && !pe->Gesperrt && pe != pr, a_fmt(A0, "selbst hochgeladen ohne passende Kachel: eigener Eintrag (%s)", z(pe)));
        pruefe(pr && pr != pt && !doppelt, a_fmt(A0, "Downloads aus einer Quelle (payloads/repo) bleiben beim Payload-Manager-Ordner, nichts doppelt (%s)", z(pr)));
        (void)pc; eintrag *ecp = enthalten("/user/data/pldmgr/local/ps5c/ps5c.elf");
        pruefe(ecp && !ecp->Gesperrt && ecp != pr && ecp != pt, a_fmt(A0, "seit #312: Kopie von PS5 Cleanup daneben ist wählbar (%s)", z(ecp)));
        {   /* NEU 1.0.10 (da_Chris86 13.11.2026): Downloads des Payload-Verwalters (payloads/repo) beim selben Programm - nur Anzeige */
            const char *R = "/user/data/pldmgr/payloads/repo/";
            eintrag *su = mit_pfad("/mnt/usb0/Schattenwerk_1.7-beta11.elf"), *sr = mit_pfad(VERB(A0, R, "schattenwerk@e8cce5d1"));
            eintrag *kw = kachel("KWRK71052"), *kr = mit_pfad(VERB(A0, R, "kachelwerk@e8cce5d1"));
            eintrag *dw = mit_pfad("/user/data/datenwerk"), *dr = mit_pfad(VERB(A0, R, "ps5-datenwerk@e8cce5d1"));
            eintrag *sc = mit_pfad(VERB(A0, R, "schutzwerk@e8cce5d1/ps5c.elf")), *kl = mit_pfad(VERB(A0, R, "klogsrv@e8cce5d1"));
            int drin = 0;   /* jeder Download-Ordner steht in genau EINEM Eintrag, nirgends zusätzlich ein Ordner darüber */
            const char *ns[3] = { "schattenwerk@e8cce5d1", "kachelwerk@e8cce5d1", "ps5-datenwerk@e8cce5d1" };
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
                for (int j = 0; j < f->PfadeBasis.n; j++) { const char *q = f->PfadeBasis.e[j];
                    for (int x = 0; x < 3; x++) { const char *c = VERB(A0, R, ns[x]); if (!strcmp(q, c) || txt_beginnt(c, VERB(A0, q, "/")) || txt_beginnt(q, VERB(A0, c, "/"))) drin++; } } }
            pruefe(su && sr && sr != su && sr->RepoName && sr->Begleit == su && sr->PfadeBasis.n == 1 && strstr(z(sr), "(heruntergeladen)") && sr->Art == ART_DATEI
                   && !strcmp(kern_folge_kurz(sr), "neu herunterladen") && kern_kopf_von(K, sr, sr->Kat) == su,
                   a_fmt(A0, "Download neben der Programmdatei auf dem USB-Laufwerk: im selben Block, eigene Zeile, \"neu herunterladen\" (%s | %s)", z(sr), z(su)));
            pruefe(kw && kr && kr->RepoName && kr->Begleit == kw && kern_kopf_von(K, kr, kr->Kat) == kw,
                   a_fmt(A0, "Download unter der Kachel desselben Programms (%s | %s)", z(kr), z(kw)));
            pruefe(dw && dr && dr->RepoName && dr->Begleit == dw && dw->OhneKachel && kern_kopf_von(K, dr, dr->Kat) == dw,
                   a_fmt(A0, "Download bei seinem Daten-Ordner (\"ps5-\" vorne zählt nicht) (%s | %s)", z(dr), z(dw)));
            pruefe(drin == 3, a_fmt(A0, "jeder zugeordnete Download steht genau einmal, nicht zusätzlich beim Verwalter (%d)", drin));
            {   /* NEU 2.0 (da_Chris86 26.12.2026 22:29, .43: "pldmgr/pay..." als eigene Kachel neben "etaHEN_2.5B.bin") */
                const char *L = "/user/data/pldmgr/payloads/local/";
                eintrag *zl = mit_pfad(VERB(A0, L, "zweiwerk")), *zr = mit_pfad(VERB(A0, R, "zweiwerk@e8cce5d1"));
                const char *zz = zr ? kern_zeile(A0, zr) : "-";
                pruefe(zl && zr && zr->Begleit == zl && kern_kopf_von(K, zr, zr->Kat) == zl && zr->PfadeBasis.n == 1 && !strcmp(zr->PfadeBasis.e[0], VERB(A0, R, "zweiwerk@e8cce5d1"))
                       && !strcmp(ablauf_block_schluessel(A0, zr), ablauf_block_schluessel(A0, zl)) && !strcmp(kern_name(A0, zr), "Zweiwerk_2.5B.bin") && !strcmp(kern_name(A0, zl), "Zweiwerk_2.5B.bin")
                       && !strstr(zz, "payloads") && strstr(zz, "Zweiwerk_2.5B.bin") && strstr(zz, "heruntergeladen") && strstr(zz, "im Payload Manager"),
                       a_fmt(A0, "hochgeladen + heruntergeladen, sonst nirgends: EIN Block, Download als eigene Zeile mit Namen der Programmdatei (%s | %s)", zz, zl ? kern_zeile(A0, zl) : "-"));
                eintrag *du = mit_pfad("/mnt/usb0/Dreiwerk_1.0.elf"), *dl = mit_pfad(VERB(A0, L, "dreiwerk")), *dd = mit_pfad(VERB(A0, R, "ps5-dreiwerk@e8cce5d1"));
                pruefe(du && dl && dd && kern_kopf_von(K, dl, dl->Kat) == du && kern_kopf_von(K, dd, dd->Kat) == du && !strcmp(ablauf_block_schluessel(A0, dd), ablauf_block_schluessel(A0, du)),
                       a_fmt(A0, "dazu auf dem USB-Laufwerk: hochgeladen und heruntergeladen im Block der USB-Datei (%s | %s | %s)", du ? kern_zeile(A0, du) : "-", dl ? kern_zeile(A0, dl) : "-", dd ? kern_zeile(A0, dd) : "-"));
                const char *kz = kl ? kern_zeile(A0, kl) : "-";
                pruefe(kl && !kl->Begleit && !strstr(kz, "payloads") && strstr(kz, "klogsrv.elf") && strstr(kz, "heruntergeladen") && !strcmp(kern_name(A0, kl), "klogsrv.elf"),
                       a_fmt(A0, "Gegenprobe: Download ohne Gegenstueck bleibt fuer sich, Name der Programmdatei statt Pfad (%s)", kz));
            }
            {   /* NEU 1.1 (da_Chris86 16.11.2026 17:22): Spuren in den Programmen (spur_von) - kein Name passt */
                eintrag *sk = kachel("SPRW71060"), *kk = kachel("KNWK71061");
                eintrag *kn = mit_pfad(VERB(A0, R, "kennwerk@e8cce5d1")), *sl = mit_pfad(VERB(A0, R, "spurlader@e8cce5d1")), *dp = mit_pfad(VERB(A0, R, "doppelwerk@e8cce5d1"));
                eintrag *sd = mit_pfad("/user/data/spurdaten");
                pruefe(sk && kk && kn && kn->RepoName && kn->Begleit == kk && kern_kopf_von(K, kn, kn->Kat) == kk && ablauf_block_nur_einzeln(kn),
                       a_fmt(A0, "Download, dessen Programm die Kennung einer Kachel trägt: in ihrem Block (%s | %s)", z(kn), z(kk)));
                pruefe(sk && sl && sl->RepoName && sl->Begleit == sk && sl->Erkannt && ablauf_block_nur_einzeln(sl),
                       a_fmt(A0, "Download, dessen Programm einen Daten-Ordner nennt, dessen Programm die Kennung trägt: in ihrem Block (%s | %s)", z(sl), z(sk)));
                pruefe(sk && sd && sd->Erkannt && sd->Begleit == sk && !sd->Wahl,
                       a_fmt(A0, "Daten-Ordner, dessen Programm die Kennung trägt: in ihrem Block, eigener Haken; \"XKNWK71061\" zählt nicht (%s)", z(sd)));
                pruefe(dp && dp->RepoName && !dp->Begleit, a_fmt(A0, "Programm mit zwei Kennungen: nicht raten, eigene Zeile (%s)", z(dp)));
                {   /* Codex-Prüfung 582-584 */
                    const char *um[] = { "umweglader@e8cce5d1", "leerweglader@e8cce5d1", "grenzweglader@e8cce5d1" };
                    for (int u = 0; u < 3; u++) { eintrag *ul = mit_pfad(VERB(A0, R, um[u]));
                        pruefe(ul && ul->RepoName && !ul->Begleit, a_fmt(A0, "Gegenprobe: Weg führt aus /data/spurdaten hinaus (%s) - kein Beleg, eigene Zeile (%s)", um[u], z(ul))); }
                    eintrag *pl = mit_pfad(VERB(A0, R, "punktlader@e8cce5d1"));
                    pruefe(sk && pl && pl->RepoName && pl->Begleit == sk, a_fmt(A0, "Weg /data/spurdaten/./bin/../bin bleibt im Ordner: zählt (%s)", z(pl)));
                }
                eintrag *bw = mit_pfad(VERB(A0, R, "bildwerk@e8cce5d1"));
                const char *kb = kern_elf_bildschluessel(A0, VERB(A0, R, "bildwerk@e8cce5d1"));
                pruefe(bw && bw->RepoName && mt_hat(&K->BILD_ORT, kb) && mt_hat(&K->ELF_BILD_VON, kb) && !strcmp((const char *)mt_hole(&K->ELF_BILD_VON, kb), VERB(A0, R, "bildwerk@e8cce5d1")),
                       a_fmt(A0, "Download-Ordner mit einer Programmdatei: ihr Bild gilt für den Ordner (%s)", z(bw)));
                {   /* Codex-Prüfung 343 */
                    eintrag *gw = mit_pfad(VERB(A0, R, "grenzwerk@e8cce5d1")), *mp = mit_pfad(VERB(A0, R, "mehrpfad@e8cce5d1")), *vw = mit_pfad(VERB(A0, R, "vielwerk@e8cce5d1"));
                    eintrag *wz = mit_pfad(VERB(A0, R, "wz6ps3axkb@e8cce5d1"));
                    const char *kz = kern_elf_bildschluessel(A0, VERB(A0, R, "wz6ps3axkb@e8cce5d1"));
                    pruefe(gw && gw->RepoName && !gw->Begleit, a_fmt(A0, "Kennung am Ende eines Lese-Stücks, danach \"X\": zählt nicht (Codex-Prüfung 343 (1)) (%s)", z(gw)));
                    pruefe(mp && mp->RepoName && !mp->Begleit, a_fmt(A0, "zwei Kennungen und ein Daten-Pfad: der Pfad macht es nicht eindeutig (Codex-Prüfung 343 (2)) (%s)", z(mp)));
                    pruefe(vw && vw->RepoName && !vw->Begleit, a_fmt(A0, "über 64 Kennungen: keine zählt (Codex-Prüfung 343 (3)) (%s)", z(vw)));
                    pruefe(wz && !mt_hat(&K->BILD_ORT, kz), a_fmt(A0, "gleicher Bild-Schlüssel einer anderen Programmdatei: kein fremdes Bild (Codex-Prüfung 343 (6)) (%s)", z(wz)));
                }
            }
            bool sw = false, lk = false;
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->RepoName && strstr(f->RepoName, "schutzwerk")) sw = true;
                for (int j = 0; j < f->PfadeBasis.n; j++) if (strstr(f->PfadeBasis.e[j], "linkwerk-ziel") || strstr(f->PfadeBasis.e[j], "/linkwerk@e8cce5d1/")) lk = true; }
            (void)sc; (void)sw; eintrag *esc = enthalten(VERB(A0, R, "schutzwerk@e8cce5d1/ps5c.elf"));
            pruefe(esc && !esc->Gesperrt && kl && kl->RepoName, a_fmt(A0, "seit #312: Download mit Kopie von PS5 Cleanup darin ist wählbar, ohne passendes Programm bekommt der Download seine eigene Zeile (%s | %s)", z(esc), z(kl)));
            pruefe(!lk, "verknüpfter Download-Ordner: nie dahinter (nur die Verknüpfung selbst)");
            /* Codex-Prüfung 174 (P3): Programm und Download zählen als EIN Block (Zusammenfassung, vollständige Bereinigung) */
            pruefe(sr && su && kr && kw && dr && dw && !strcmp(ablauf_block_schluessel(A0, sr), ablauf_block_schluessel(A0, su))
                   && !strcmp(ablauf_block_schluessel(A0, kr), ablauf_block_schluessel(A0, kw)) && !strcmp(ablauf_block_schluessel(A0, dr), ablauf_block_schluessel(A0, dw)),
                   "Download und sein Programm zählen als ein Block (Codex-Prüfung 174 (P3))");
            /* Codex-Prüfung 174 (P2) / 175: eine PKG-Datei darin bleibt eine eigene rote Zeile mit Warnung; Download bzw. Upload werden
             * trotzdem herausgelöst - ohne die PKG-Datei (kein Pfad des neuen Eintrags enthält sie) */
            const char *PK = VERB(A0, R, "pkgwerk@e8cce5d1/Pkgwerk - CUSA40061 - v1.00.pkg"), *UK = "/user/data/pldmgr/payloads/local/upkg/Upkg - CUSA40062 - v1.00.pkg";
            eintrag *pp = mit_pfad(PK), *up = mit_pfad(UK), *pw = NULL, *uw = NULL;
            bool ueber = false;   /* enthält irgendein ANDERER Eintrag die PKG-Datei (als sie selbst oder über einen Ordner darüber)? */
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
                if (f->RepoName && !strcmp(f->RepoName, "pkgwerk")) pw = f;
                if (kern_selbst_hochgeladen(f) && !f->PkgArt && f->PfadeBasis.n > 0 && strstr(f->PfadeBasis.e[0], "/payloads/local/upkg")) uw = f;
                for (int j = 0; j < f->PfadeBasis.n; j++) { const char *q = f->PfadeBasis.e[j];
                    if ((f != pp && (!strcmp(q, PK) || txt_beginnt(PK, VERB(A0, q, "/")))) || (f != up && (!strcmp(q, UK) || txt_beginnt(UK, VERB(A0, q, "/"))))) ueber = true; } }
            pruefe(pp && pp->PkgArt && kern_ampel(pp) == AMPEL_ROT && up && up->PkgArt && kern_ampel(up) == AMPEL_ROT && pw && pw != pp && uw && uw != up && !ueber,
                   a_fmt(A0, "PKG-Datei im Download- bzw. Upload-Ordner: eigene rote Zeile; Download und Upload ohne sie herausgelöst (Codex-Prüfung 174/175) (%s | %s | %s | %s)", z(pp), z(up), z(pw), z(uw)));
            /* selbst Hochgeladenes heißt "neu hochladen", die Programmdatei vom USB-Laufwerk weiter "neu herunterladen" */
            pruefe(pt && kern_selbst_hochgeladen(pt) && !strcmp(kern_folge_kurz(pt), "neu hochladen") && su && !kern_selbst_hochgeladen(su) && !strcmp(kern_folge_kurz(su), "neu herunterladen"),
                   a_fmt(A0, "selbst hochgeladen: \"neu hochladen\", USB-Datei: \"neu herunterladen\" (%s | %s)", pt ? kern_folge_kurz(pt) : "-", su ? kern_folge_kurz(su) : "-"));
        }
        /* Codex-Prüfung 159 */
        eintrag *nt = mit_pfad("/user/data/nurlader/payloads/local/tabshifter");
        pruefe(nt && nt->ToolKachel == tk && nt->PfadeBasis.n == 1 && !mit_pfad("/user/data/nurlader"),
               a_fmt(A0, "Verwalter, in dem NUR das Hochgeladene liegt: herausgelöst, unter der Kachel, kein leerer Eintrag (Codex-Prüfung 159 (1)) (%s)", z(nt)));
        eintrag *lv = mit_pfad("/user/data/linklader"); bool hinter = false;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (strstr(f->PfadeBasis.e[j], "/linklader/payloads/") || strstr(f->PfadeBasis.e[j], "/extern/")) hinter = true; }
        pruefe(lv && !hinter, a_fmt(A0, "payloads als Verknüpfung: nicht dahinter aufgeteilt, der Verwalter bleibt EIN Eintrag (Codex-Prüfung 159 (2)) (%s)", z(lv)));
        eintrag *mk = mit_pfad("/user/data/pldmgr/payloads/local/mitkopie/werk.elf"), *mc = mit_pfad("/user/data/pldmgr/payloads/local/mitkopie/ps5c.elf");
        (void)mk; (void)mc; eintrag *emk = enthalten("/user/data/pldmgr/payloads/local/mitkopie/werk.elf");
        pruefe(emk && emk == enthalten("/user/data/pldmgr/payloads/local/mitkopie/ps5c.elf") && !emk->Gesperrt && strstr(z(emk), "von dir hochgeladen"),
               a_fmt(A0, "seit #312: Upload-Ordner mit Kopie von PS5 Cleanup ist EIN wählbarer Eintrag \"von dir hochgeladen\" (%s)", z(emk)));
        eintrag *mw = kachel("MISC71051"), *mb = mit_pfad("/system_data/priv/mms/app.db.MischWerk.bak");
        pruefe(mw && mb && mb == mit_pfad("/system_data/priv/mms/appinfo.db.mischwerk.bak") && mb->ToolKachel == mw,
               a_fmt(A0, "Sicherungen in gemischter Schreibweise: EIN Eintrag unter der Kachel (Codex-Prüfung 159 (4)) (%s)", z(mb)));
        eintrag *zt = mit_pfad("/user/data/zweitlader/payloads/local/tabshifter"), *zr = mit_pfad("/user/data/zweitlader/einstellungen.txt");
        bool zganz = mit_pfad("/user/data/zweitlader") || mit_pfad("/user/data/zweitlader/payloads") || mit_pfad("/user/data/zweitlader/payloads/local");
        pruefe(zt && zt->ToolKachel == tk && zr && zr != zt && !zganz && h_hat(&K->AUFGEKLAPPT, "/user/data/zweitlader") && h_hat(&K->AUFGEKLAPPT, "/user/data/zweitlader/payloads/local"),
               a_fmt(A0, "anderer Verwalter, bisher EIN Eintrag: aufgeteilt, das Hochgeladene unter seiner Kachel, der Rest für sich (%s | %s)", z(zt), z(zr)));
    }
    {   /* Codex-Prüfung 94: aufgeteilte Ordner stehen in AUFGEKLAPPT - leer nach dem Löschen werden sie mit entfernt (äußere vor inneren) */
        int i1 = -1, i2 = -1, i3 = -1, i4 = -1;
        for (int i = 0; i < K->AUFGEKLAPPT.n; i++) { const char *o = K->AUFGEKLAPPT.e[i];
            if (!strcmp(o, "/user/data/pldmgr/Pakete")) i1 = i; if (!strcmp(o, "/mnt/usb0/PS4")) i2 = i;
            if (!strcmp(o, "/mnt/usb0/Sammlung")) i3 = i; if (!strcmp(o, "/mnt/usb0/Sammlung/A/B/C/D")) i4 = i; }
        pruefe(i1 >= 0 && i2 >= 0 && i3 >= 0 && i4 > i3, a_fmt(A0, "aufgeteilte Ordner werden nach dem Löschen mit entfernt, wenn sie leer sind (Codex-Prüfung 94) (%d %d %d %d)", i1, i2, i3, i4));
    }
    eintrag *bk = kachel("BACK71031");
    pruefe(bk && tr && ur && tr->ToolKachel == te && ur->ToolKachel != bk && kern_ampel(ur) == AMPEL_ROT,
           a_fmt(A0, "Kachel \"Backups\" bekommt keinen Rest eines Tool-Ordners, der Rest bleibt bei seinem Besitzer (Codex-Prüfung 86) (%s | %s)", z(tr), z(ur)));
    {
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        for (int i = 0; i < 8; i++) if (nd8[i]) nd8[i]->Wahl = true;
        const char *s = kern_endgueltig_satz(K, A0);
        pruefe(strstr(s, "8 Installationsdateien (PKG)") != NULL, a_fmt(A0, "Satz vor dem Löschen: %s", s));
        for (int i = 0; i < 8; i++) if (nd8[i]) nd8[i]->Wahl = false;
    }

    printf("== NEU 1.3 (Wächter 18.11.2026): Kraken Mount und PS5Upload-Sicherungen auf M.2/USB\n");
    {
        eintrag *kp = mit_pfad("/user/data/homebrew/Krakentest_PPSA12001.pkg"), *kk = kachel("PPSA12001"), *ko = mit_pfad("/user/data/homebrew/Ordnerspiel");
        eintrag *kc1 = mit_pfad("/user/data/krakenmount/caches/PPSA12001"), *kc3 = mit_pfad("/user/data/krakenmount/caches/PPSA12003");
        eintrag *kc4 = mit_pfad("/user/data/krakenmount/caches/PPSA12004"), *km = mit_pfad("/user/data/krakenmount/config.toml");
        pruefe(kp && kp->KrakenId && !strcmp(kp->KrakenId, "PPSA12001") && kern_ampel(kp) == AMPEL_ROT && strstr(z(kp), "Spieldatei (Kraken Mount)"),
               a_fmt(A0, "PKG-Datei eines Kraken-Spiels ist das Spiel selbst, rot (%s)", z(kp)));
        int n1 = 0, n2 = 0; kblock *b1 = block_mit(kk ? kk->Kat : 6, kk, &n1), *b2 = block_mit(kp ? kp->Kat : 6, kp, &n2);
        pruefe(b1 && b2 && b1->kopf == b2->kopf && n1 == n2, "PKG-Datei steht im Block ihrer Kachel");
        pruefe(kk && kc1 == kk && kk->Pfade.n == kk->PfadeBasis.n, a_fmt(A0, "Zwischenspeicher steht im Eintrag der Kachel und geht nur mit ihr (%s)", z(kc1)));
        pruefe(ko && ko->KrakenId && !strcmp(ko->KrakenId, "PPSA12002") && kern_ampel(ko) == AMPEL_ROT && kachel("PPSA12002") == mit_pfad("/user/data/krakenmount/caches/PPSA12002"),
               a_fmt(A0, "Kraken-Spiel aus einem Ordner: Ordner rot, Zwischenspeicher bei der Kachel (%s)", z(ko)));
        pruefe(kc3 && kc3->Art == ART_REST && kc3->PfadeBasis.n == 1 && !kc3->Kachel, a_fmt(A0, "Zwischenspeicher ohne Spiel und ohne Kachel ist ein Rest (%s)", z(kc3)));
        pruefe(kc4 && kc4 != kc3 && kc4->Art == ART_REST && !kc4->KrakenId, a_fmt(A0, "ungewöhnliche Schreibweise im Stempel: keine Spieldatei zugeordnet, der Zwischenspeicher ohne Spiel ist ein Rest (%s)", z(kc4)));
        pruefe(km && km->ToolOrdner && !strcmp(km->ToolOrdner, "/user/data/krakenmount") && km->Art == ART_TOOL_DATEN, a_fmt(A0, "Rest von /data/krakenmount bleibt \"Einstellungen\" (%s)", z(km)));
        eintrag *um = NULL, *uu = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) {
            if (!strncmp(f->PfadeBasis.e[j], "/mnt/ext1/ps5upload", 19)) um = f;
            if (!strncmp(f->PfadeBasis.e[j], "/mnt/usb0/ps5upload", 19)) uu = f; } }
        pruefe(um && um->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(um) == AMPEL_ROT, a_fmt(A0, "PS5Upload-Sicherungen auf der M.2 rot (%s)", z(um)));
        pruefe(uu && uu->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(uu) == AMPEL_ROT, a_fmt(A0, "PS5Upload-Sicherungen auf dem USB-Laufwerk rot (%s)", z(uu)));
        /* NEU 1.3 (20.11.2026): der Zwischenspeicher steht sichtbar in der Zeile des Spiels */
        pruefe(kk && strstr(kk->Text, "mit Zwischenspeicher von Kraken Mount"), a_fmt(A0, "Zeile des Spiels nennt den Zwischenspeicher (%s)", kk ? kk->Text : "-"));
        /* NEU 2.1 (F-127): die Notiz zu einem installierten Spiel steht bei Kraken Mount, nicht beim Spiel */
        eintrag *i7 = kachel("PPSA12007"), *n7 = mit_pfad("/user/data/krakenmount/caches/PPSA12007"), *n9 = mit_pfad("/user/data/krakenmount/caches/PPSA12009");
        pruefe(i7 && n7 && n7 != i7 && n7 == km && i7->KrakenNotiz.n == 1 && !strstr(i7->Text, "Zwischenspeicher"), a_fmt(A0, "F-127: Notiz zu einem installierten Spiel steht bei den Daten von Kraken Mount (%s | %s)", z(i7), z(n7)));
        pruefe(n9 && n9 != km && n9->Art == ART_REST, a_fmt(A0, "F-127: Notiz zu einem Spiel, das es nicht mehr gibt, ist ein Rest (%s)", z(n9)));
    }
    printf("== NEU 1.3 (Rückmeldung #70): TITAN CORE - Kraken-Aufbau in einem anderen Ordner\n");
    {
        eintrag *tp = mit_pfad("/user/data/homebrew/Titantest_PPSA12005.pkg"), *tk = kachel("PPSA12005"), *tc = mit_pfad("/user/data/titan-core/caches/PPSA12005");
        eintrag *ts = mit_pfad("/user/data/titan-core/settings.json"), *fk = kachel("PPSA12006"), *fc = mit_pfad("/user/data/fremdtool/caches/PPSA12006");
        pruefe(tp && tp->KrakenId && !strcmp(tp->KrakenId, "PPSA12005") && kern_ampel(tp) == AMPEL_ROT && strstr(z(tp), "Spieldatei (TITAN CORE)"),
               a_fmt(A0, "PKG-Datei eines TITAN-CORE-Spiels ist das Spiel selbst, rot (%s)", z(tp)));
        pruefe(tk && tc == tk && strstr(tk->Text, "mit Zwischenspeicher von TITAN CORE"), a_fmt(A0, "TITAN-CORE-Zwischenspeicher im Eintrag der Kachel, sichtbar in ihrer Zeile (%s)", tk ? tk->Text : "-"));
        pruefe(ts && ts->ToolOrdner && !strcmp(ts->ToolOrdner, "/user/data/titan-core"), a_fmt(A0, "Rest von /data/titan-core bleibt der Ordner selbst (%s)", z(ts)));
        bool fk_cache = false; for (int j = 0; fk && j < fk->PfadeBasis.n; j++) if (strstr(fk->PfadeBasis.e[j], "/fremdtool/")) fk_cache = true;
        for (int i = 0; !fc && i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (strstr(f->PfadeBasis.e[j], "/user/data/fremdtool")) fc = f; }
        pruefe(fk && fc && fc != fk && !fk_cache && !strstr(fk->Text, "Zwischenspeicher"), a_fmt(A0, "Ordner caches ohne Kraken-Stempel: nicht zum Spiel gezählt (%s)", z(fc)));
        const char *g = "";
        int r1 = kern_geist_regel("PPSA12005", 1, "nullfs", "/data/titan-core/caches/PPSA12005", "/user/data/titan-core/caches/PPSA12005", &g);
        pruefe(r1 == GEIST_EIGENES_SPIEL && strstr(g, "Zwischenspeicher"), a_fmt(A0, "Einbindung des eigenen Zwischenspeichers wird vor Sony gelöst (%d: %s)", r1, g));
        int r2 = kern_geist_regel("PPSA12005", 1, "nullfs", "/data/titan-core/caches/PPSA99999", "/user/data/titan-core/caches/PPSA12005", &g);
        pruefe(r2 == GEIST_UNVERAENDERT, a_fmt(A0, "Einbindung eines fremden Zwischenspeichers bleibt unverändert (%d)", r2));
    }
    printf("== NEU 1.3 (PS5-Test 19.11.2026): Unterordner mit der Kennung einer Kachel im Ordner eines Baukastens\n");
    {
        eintrag *jk = kachel("PPSA99471"), *ok_ = kachel("PPSA99058"), *ek = kachel("PPSA77777");
        eintrag *jd = mit_pfad("/user/data/ps5-react/PPSA99471"), *od = mit_pfad("/user/data/ps5-react/PPSA99058"), *gm = mit_pfad("/user/data/ps5-react/gemeinsam.json");
        eintrag *ed = mit_pfad("/user/data/rahmenwerk/PPSA77777"), *fb = mit_pfad("/user/data/fremdbau");
        /* 1.3 (20.11.2026 17:47): nur am Namen erkannt - im Block der Kachel, aber eigener Haken (Erkannt), keine feste Zuordnung */
        pruefe(jk && jd && jd != jk && jd->Erkannt && jd->Begleit == jk && !jd->ToolKachel && jd->PfadeBasis.n == 1, a_fmt(A0, "ps5-react/PPSA99471 steht erkannt unter Jobee'sLair (%s)", z(jd)));
        pruefe(ok_ && od && od->Erkannt && od->Begleit == ok_ && od != jd, a_fmt(A0, "ps5-react/PPSA99058 steht erkannt unter Overdrive (%s)", z(od)));
        { int nb = 0; kblock *bj = block_mit(jk ? jk->Kat : 6, jd, &nb); pruefe(bj && bj->kopf == jk, "ps5-react/PPSA99471 steht im Block von Jobee'sLair"); }
        pruefe(jd && kern_komplett_dabei(K, jd, true, true), "erkannter Kennungs-Unterordner geht seit 22.11.2026 mit der vollständigen Bereinigung");
        pruefe(gm && gm != jd && gm != od && gm->ToolKachel != jk && gm->ToolKachel != ok_, a_fmt(A0, "was sonst in ps5-react liegt, bleibt der Ordner selbst (%s)", z(gm)));
        {   /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 11:17): genau zwei Kennungs-Unterordner, sonst nichts - beide bei ihrer Kachel */
            eintrag *k1 = kachel("PPSA77781"), *k2 = kachel("PPSA77782"), *d1 = mit_pfad("/user/data/zweibau/PPSA77781"), *d2 = mit_pfad("/user/data/zweibau/PPSA77782");
            pruefe(k1 && d1 && d1->Erkannt && d1->Begleit == k1 && strstr(kern_zeile(A0, d1), "Erste Kiste"), a_fmt(A0, "zwei Kennungs-Unterordner: der erste bei seiner Kachel (%s)", z(d1)));
            pruefe(k2 && d2 && d2->Erkannt && d2->Begleit == k2 && strstr(kern_zeile(A0, d2), "Zweite Kiste") && !strstr(kern_zeile(A0, d2), "zweibau"),
                   a_fmt(A0, "... und der zweite, der danach allein übrig bleibt, auch - nicht unter dem Namen des Ordners (%s)", z(d2)));
            pruefe(!mit_pfad("/user/data/zweibau"), "der Ordner selbst steht nicht mehr für sich");
        }
        pruefe(ek && ed && ed->Erkannt && ed->Begleit == ek && !mit_pfad("/user/data/rahmenwerk") && h_hat(&K->AUFGEKLAPPT, "/user/data/rahmenwerk"),
               a_fmt(A0, "nur ein Kennungs-Unterordner: unter der Kachel, der leere Ordner geht nach dem Löschen mit weg (%s)", z(ed)));
        if (!fb) for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (strstr(f->PfadeBasis.e[j], "fremdbau")) printf("     fremdbau steht in: %s (%s)\n", f->PfadeBasis.e[j], z(f)); }
        pruefe(fb && fb->PfadeBasis.n == 1 && !strcmp(fb->PfadeBasis.e[0], "/user/data/fremdbau"), a_fmt(A0, "Kennung ohne Kachel: Ordner bleibt, wie er war (%s)", z(fb)));
        /* NEU 1.3 (21.11.2026, kennung_ohne_kachel): ohne Kachel und ohne bekannten Namen bleibt auch die Zeile, wie sie war (nicht raten) */
        pruefe(fb && !strstr(fb->Text ? fb->Text : "", "Daten von") && !strstr(fb->Text ? fb->Text : "", "data of"), a_fmt(A0, "Kennung ohne Kachel und ohne Namen: Zeile unverändert (%s)", z(fb)));
        eintrag *ak = kachel("PPSA71050"), *ad = mit_pfad("/user/data/geruest-x"), *bk = kachel("PPSA71051"), *bd = mit_pfad("/user/data/geruest-y");
        pruefe(ak && ad && ad->ToolKachel == ak, a_fmt(A0, "App als exFAT-Abbild: ihre eboot.bin im Abbild nennt den Ordner - er steht unter ihr (%s)", z(ad)));
        pruefe(bk && bd && bd->ToolKachel == bk, a_fmt(A0, "eboot.bin im Abbild über die FAT verstreut: der Kette gefolgt, Ordner steht unter ihr (%s)", z(bd)));
    }

    printf("== E1 (1.8): heruntergeladenes Systemupdate - nur gemeldet, nie angeboten\n");
    {
        bool w = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Systemupdate ist schon heruntergeladen (/update/PS5UPDATE.PUP")) w = true;
        bool ang = false; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], "/update", 7)) ang = true; }
        pruefe(w, "Warnzeile \"Systemupdate ist schon heruntergeladen\" im Protokoll");
        pruefe(!ang, "/update wird nie zum Löschen angeboten");
        /* 1.8 (da_Chris86 10.12.2026 09:35): Löschen wieder ausgebaut - nicht belegbar, ob Sony danach etwas stehen lässt */
        pruefe(!kern_erlaubt(K, "/update/PS5UPDATE.PUP") && !kern_erlaubt(K, "/update") && !kern_erlaubt(K, "/update/PS5UPDATE.PUP.net.temp"),
               "die Löschschicht lässt nichts in /update zu, auch nicht die fertige Update-Datei");
        const char *wz = NULL; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Systemupdate ist schon heruntergeladen")) wz = K->SID_WARNUNG.e[i];
        pruefe(wz && strstr(wz, "PS5 Cleanup löscht die Datei nicht") && strstr(wz, "Benachrichtigungen > OPTIONS > Löschen") && !strstr(wz, "unter Sonstiges"),
               "Warnung nennt Sonys eigenen Weg zum Löschen, nicht PS5 Cleanup");
    }

    printf("== Playden-Papierkorb (1.8, Wächter): abgebrochene Deinstallation gemeldet, keine eigene Zeile\n");
    {
        const char *w = NULL; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Playden: Deinstallation nicht abgeschlossen")) w = K->SID_WARNUNG.e[i];
        pruefe(w && strstr(w, "(FAKE78012)") && !strstr(w, "notiz"), a_fmt(A0, "Hinweis nennt nur den Titel im Papierkorb (%s)", w ? w : "-"));
        int eigen = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++)
            if (strstr(f->PfadeBasis.e[j], "runtime-state/trash")) eigen++; }
        pruefe(eigen == 0, a_fmt(A0, "keine eigene Zeile für den Papierkorb - er bleibt Teil von Playdens Datenordner (%d)", eigen));
    }

    printf("== R2 (1.8): Werkzeug-, Sammel- und Patch-Ordner nicht per Dateiname unter eine Kachel\n");
    {
        eintrag *sk = kachel("PPSA71090"), *wf = mit_pfad("/user/data/wfm"), *pl = mit_pfad("/user/data/payloads"), *fg = mit_pfad("/user/data/fg-patches"), *sw = mit_pfad("/user/data/sonnenwerk");
        pruefe(sk && sw && sw->Erkannt && sw->Begleit == sk, a_fmt(A0, "fremder Ordner mit PPSA71090.json steht erkannt unter Sonnenkind (%s)", z(sw)));
        pruefe(sk && (!wf || wf->Begleit != sk), a_fmt(A0, "bekanntes Tool wfm nicht unter Sonnenkind (%s)", wf ? z(wf) : "-"));
        pruefe(sk && (!pl || pl->Begleit != sk), a_fmt(A0, "Sammelordner payloads nicht unter Sonnenkind (%s)", pl ? z(pl) : "-"));
        pruefe(sk && (!fg || fg->Begleit != sk), a_fmt(A0, "Patch-Sammlung fg-patches nicht unter Sonnenkind (%s)", fg ? z(fg) : "-"));
    }

    printf("== Befund 14 und 17:47: ELF-Dateien bei ihrem Programm\n");
    eintrag *wk = kachel("WKAL00001"), *w1 = mit_pfad("/mnt/usb0/webkit-autoloader-installer_v0.6.2.elf"), *w2 = mit_pfad("/mnt/usb0/webkit-autoloader-installer_v0.7.0-dev-3a34c3b.elf");
    eintrag *wa = mit_pfad("/user/data/ps5_autoloader");
    pruefe(wk && wk->Jailbreak && wk->Kat == 7, a_fmt(A0, "WebKit Autoloader ist ein Jailbreak-Einstieg (Bereich %d)", wk ? wk->Kat : -1));
    pruefe(w1 && w2 && w1->ToolKachel == wk && w2->ToolKachel == wk && w1->Kat == 7 && w1->KatHer == 6 && !w1->Jailbreak && w1->Art != ART_JAILBREAK,
           a_fmt(A0, "Installer-ELFs (zwei Versionen) unter der Kachel im Bereich Jailbreak, selbst kein Einstieg (%s, Art %d)", z(w1), w1 ? w1->Art : -1));
    /* 1.8 (da_Chris86 09.12.2026: "ps5_autoloader gehört zu keinem JB"): die Startliste steht für sich unter Sonstiges */
    pruefe(wa && !wa->ToolKachel && !wa->Begleit && wa->Kat == 5 && !wa->Jailbreak && strstr(z(wa), "Autoloader-Startliste (ps5_autoloader)"),
           a_fmt(A0, "Ordner ps5_autoloader (autoload.txt) für sich unter Sonstiges (%s, Bereich %d)", z(wa), wa ? wa->Kat : -1));
    {
        int nt = 0; kblock *b = block_mit(7, wk, &nt);
        pruefe(b && b->kopf == wk && nt == 3 && !strcmp(b->name, "WebKit Autoloader v0.4.0") && strstr(z(wk), "WebKit Autoloader v0.4.0 – Kachel – Jailbreak-Start: WebKit-Autoloader"),
               a_fmt(A0, "Block \"%s\" im Bereich Jailbreak: Kachel, 2 ELF-Dateien (%d Zeilen; Kachel: %s)", b ? b->name : "-", nt, z(wk)));
    }
    eintrag *wz = kachel("WERK71020"), *e1 = mit_pfad("/mnt/usb0/werkzeugkiste_v2.0.elf"), *e2 = mit_pfad("/mnt/usb0/Werkzeugkiste-2.1.elf");
    pruefe(wz && e1 && e2 && e1->ToolKachel == wz && e2->ToolKachel == wz, a_fmt(A0, "Version im Namen der Kachel (\"Werkzeugkiste v2.1\") stört nicht: %s | %s", z(e1), z(e2)));
    eintrag *sz = kachel("SPUR71021"), *s1 = mit_pfad("/mnt/usb0/spurensuche_v1.elf");
    pruefe(sz && s1 && s1->ToolKachel == sz, a_fmt(A0, "Kachel \"Spurensuche 3\" (Zahl ohne Version): ELF darunter (%s)", z(s1)));
    {   /* NEU 1.5 (da_Chris86 02.12.2026: vlc_helper_0.6.1.elf stand neben VLC): kurzer App-Name - mit der Kennung in der Programmdatei
         * darunter, ohne sie nicht (kein Raten bei kurzen Namen) */
        eintrag *uk = kachel("KURZ71050"), *u1 = mit_pfad("/mnt/usb0/uhu_helper_0.2.elf"), *u2 = mit_pfad("/mnt/usb0/uhu_werkzeug.elf"), *u3 = mit_pfad("/mnt/usb0/uhu_ding.elf");
        pruefe(uk && u1 && u2 && u3 && u1->ToolKachel == uk && u2->ToolKachel != uk && u3->ToolKachel != uk,
               a_fmt(A0, "kurzer App-Name \"Uhu\": Helfer, der die Kennung nennt, darunter (%s), Datei ohne Kennung nicht (%s), Teiltreffer KURZ710501 nicht (%s)", z(u1), z(u2), z(u3)));
    }
    {   /* NEU 1.5 (da_Chris86 03.12.2026: /user/data/GTAIV stand unter Sonstiges): Kürzel-Regel */
        eintrag *g4 = kachel("KUER71061"), *g5 = kachel("KUER71062"), *tt = kachel("KUER71063"), *ns = kachel("KUER71067");
        eintrag *d4 = mit_pfad("/user/data/GTAIV"), *dt = mit_pfad("/user/data/TTT2"), *da = mit_pfad("/user/data/ABC"), *dm = mit_pfad("/user/data/SMGX");
        eintrag *dg = mit_pfad("/user/data/GTAVI"), *d5 = mit_pfad("/user/data/GTAV"), *dn = mit_pfad("/user/data/Shinobi");
        pruefe(g4 && g5 && d4 && d4->ToolKachel == g4, a_fmt(A0, "GTAIV gehört zu Grand Theft Auto IV, nicht zu GTA V (%s)", z(d4)));
        pruefe(tt && dt && dt->ToolKachel == tt, a_fmt(A0, "TTT2 gehört zu Tekken Tag Tournament 2 (%s)", z(dt)));
        pruefe(ns && dn && dn->ToolKachel == ns, a_fmt(A0, "Shinobi gehört über die Content-ID zu Ninja Ronin Saga (%s)", z(dn)));
        pruefe(da && !da->ToolKachel, a_fmt(A0, "ABC (3 Zeichen) bleibt für sich (%s)", z(da)));
        pruefe(dm && !dm->ToolKachel, a_fmt(A0, "SMGX passt zu zwei Spielen: nicht raten (%s)", z(dm)));
        pruefe(dg && !dg->ToolKachel, a_fmt(A0, "GTAVI bleibt für sich (%s)", z(dg)));
        pruefe(d5 && d5->ToolKachel == g5, a_fmt(A0, "GTAV gehört zu Grand Theft Auto V (%s)", z(d5)));
        eintrag *xk = kachel("KUER71068"), *xd = mit_pfad("/user/data/xemu");
        pruefe(xk && xd && xd->ToolKachel != xk, a_fmt(A0, "Codex 594: xemu (bekannte App XPSemu, ohne Kachel) nicht per Kürzel zu \"Xeno Echo Moon Uprising\" (%s)", z(xd)));
    }
    eintrag *g1 = mit_pfad("/mnt/usb0/Zangenwerk_v0.4.4.elf"), *g2 = mit_pfad("/mnt/usb0/Zangenwerk_v0.4.9-pre.elf");
    eintrag *gk = g1 && g1->OhneKachel ? g1 : g2 && g2->OhneKachel ? g2 : NULL, *go = gk == g1 ? g2 : g1;
    {
        int nt = 0; kblock *b = block_mit(6, gk, &nt);
        pruefe(gk && go && go->Begleit == gk && gk->BlockName && !strcmp(gk->BlockName, "Zangenwerk") && b && b->ohne_kachel && nt == 2,
               a_fmt(A0, "zwei Versionen ohne Kachel: ein Block \"%s\" (%d Zeilen, ohne Kachel)", b ? b->name : "-", nt));
    }
    eintrag *h1 = mit_pfad("/mnt/usb0/ps5-hammer_v1.elf"), *h2 = mit_pfad("/mnt/usb0/hammer-ps5-v2.elf");
    eintrag *hk = h1 && h1->OhneKachel ? h1 : h2 && h2->OhneKachel ? h2 : NULL;
    pruefe(hk && (hk == h1 ? h2 : h1)->Begleit == hk && !strcmp(hk->BlockName, "hammer"), a_fmt(A0, "\"ps5-\" vorne und \"-ps5\" hinten zählen nicht: Block \"%s\"", hk ? hk->BlockName : "-"));
    eintrag *ez = mit_pfad("/mnt/usb0/einzeln_v1.elf");
    pruefe(ez && !ez->Begleit && !ez->OhneKachel && !ez->ToolKachel && ez->Kat == 6, "eine einzelne ELF ohne Programm bleibt für sich unter Apps");

    printf("== Befund 2: bekannter wichtiger Ordner ohne Inhalt\n");
    eintrag *et = mit_pfad("/user/data/etaHEN"), *ga = mit_pfad("/user/data/garlic") ?: (ordner_rest("/user/data/garlic") ?: teil_in("/user/data/garlic"));   /* 1.9: aufgeteilt */
    pruefe(et && et->Art == ART_TOOL_DATEN && et->WichtigLeer && kern_ampel(et) == AMPEL_GELB && !strstr(z(et), "Cheats") && strstr(kern_art_info(A0, et), "keine Datei mit Inhalt"),
           a_fmt(A0, "etaHEN ohne Datei mit Inhalt: gelb, nur Einstellungen (%s)", z(et)));
    pruefe(ga && ga->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(ga) == AMPEL_ROT, a_fmt(A0, "garlic mit Spielstand-Sicherung bleibt rot (%s)", z(ga)));

    printf("== NEU 1.0.9 (#145): ProsperoStore - Beleg, aufgehobene Fassung und Reste bei ihrer App, der Rest bei ProsperoStore\n");
    eintrag *st_mo = NULL;
    {
        const char *S = "/user/data/prosperostore", *M = "/mnt/ext1/prosperostore";
        eintrag *ps = kachel("PPSA99000"), *eh = kachel("PPSA99708"), *ki = kachel("PPSA99716");
        eintrag *bl = mit_pfad(a_fmt(A0, "%s/receipts/PPSA99708.json", S)), *fa = mit_pfad(a_fmt(A0, "%s/previous/PPSA99708", S)), *tr = mit_pfad(a_fmt(A0, "%s/trash/PPSA99708", S));
        pruefe(eh && bl && bl->StoreTeil == STORE_BELEG && bl->ToolKachel == eh && bl->Art == ART_REST && kern_ampel(bl) == AMPEL_GRUEN && strstr(z(bl), "Beleg von ProsperoStore")
               && strstr(kern_art_info(A0, bl), "Beleg"), a_fmt(A0, "Beleg steht bei seiner App, grün (%s)", z(bl)));
        pruefe(fa && fa->StoreTeil == STORE_FASSUNG && fa->ToolKachel == eh && fa->Art == ART_STORE_FASSUNG && kern_ampel(fa) == AMPEL_ROT && fa->Rot
               && strstr(z(fa), "ältere Fassung, von ProsperoStore aufgehoben") && !strstr(z(fa), "Eichenhain") && strstr(kern_art_info(A0, fa), "vorige Fassung")
               && !strcmp(kern_folge_kurz(fa), "endgültig weg"), a_fmt(A0, "aufgehobene Fassung samt selbst hineingelegter Dateien steht bei ihrer App, rot (%s)", z(fa)));
        pruefe(tr && tr->StoreTeil == STORE_REST && tr->ToolKachel == eh && tr->Art == ART_REST && strstr(z(tr), "Rest einer Deinstallation durch ProsperoStore"),
               a_fmt(A0, "nicht fertig gelöschte App (trash) steht bei ihrer App, grün (%s)", z(tr)));
        eintrag *kp = mit_pfad(a_fmt(A0, "%s/previous/PPSA99716/pakete/Wolkenreise - CUSA40001 - v1.07 - EU - Update.pkg", S)), *kn = mit_pfad(a_fmt(A0, "%s/previous/PPSA99716/notiz.txt", S));
        eintrag *kz = mit_pfad(a_fmt(A0, "%s/staging/PPSA99716.zip", S));
        pruefe(ki && kp && kp->PkgArt == PKG_UPDATE && kp->ToolKachel == sp && !kp->StoreTeil && kn && kn->StoreTeil == STORE_FASSUNG && kn->ToolKachel == ki
               && kz && kz->StoreTeil == STORE_REST && kz->ToolKachel == ki && strstr(z(kz), "angefangener Download von ProsperoStore"),
               a_fmt(A0, "PKG-Datei in einer aufgehobenen Fassung steht bei ihrem Spiel, der Rest der Fassung und der Download bei der App (%s | %s | %s)", z(kp), z(kn), z(kz)));
        eintrag *mo = mit_pfad(a_fmt(A0, "%s/previous/PPSA99709", M)), *mz = mit_pfad(a_fmt(A0, "%s/staging/PPSA99709.zip", M));
        pruefe(mo && mo->StoreTeil == STORE_FASSUNG && !mo->ToolKachel && mo->Art == ART_STORE_FASSUNG && kern_ampel(mo) == AMPEL_ROT && strstr(z(mo), "M.2") && strstr(z(mo), "Moosgarten"),
               a_fmt(A0, "App gelöscht: ihre aufgehobene Fassung steht für sich, rot, mit dem Namen der App (%s)", z(mo)));
        pruefe(mz && mz->StoreTeil == STORE_REST && !mz->ToolKachel && mz->Art == ART_REST && strstr(z(mz), "angefangener Download"),
               a_fmt(A0, "angefangener Download einer gelöschten App steht für sich (%s)", z(mz)));
        st_mo = mo;
        eintrag *ko = mit_pfad(a_fmt(A0, "%s/settings.txt", S));
        static const char *const IM_REST[] = { "journal.json", "logs", "staging/PPSA99713.zip", "staging/PPSA99713", "receipts/PPSA99710.json",
                                               "receipts/PPSA99712.json", "previous/notiz.txt", "previous/ppsa99715", "previous/PPSA99714", NULL };
        const char *fehlt = NULL;
        for (int i = 0; IM_REST[i]; i++) if (!ko || mit_pfad(a_fmt(A0, "%s/%s", S, IM_REST[i])) != ko) fehlt = IM_REST[i];
        pruefe(ko && !ko->StoreTeil && ko->ToolOrdner && !strcmp(ko->ToolOrdner, S) && ko->ToolKachel == ps && !fehlt,
               a_fmt(A0, "der Rest (Einstellungen, falscher und kaputter Beleg, Verknüpfung, Kleinschreibung, angefangene Arbeit laut journal.json) ist EIN Eintrag bei ProsperoStore (%s%s%s)",
                     z(ko), fehlt ? " | nicht darin: " : "", fehlt ? fehlt : ""));
        eintrag *cp = mit_pfad(a_fmt(A0, "%s/cache/pakete/Notizbuch - CUSA40003 - v1.01 - Update.pkg", S)), *cr = mit_pfad(a_fmt(A0, "%s/cache/bild.png", S));
        pruefe(cp && cp->PkgArt == PKG_UPDATE && cp->ToolKachel == ap && cr && cr != ko && cr == mit_pfad(a_fmt(A0, "%s/cache/pakete/info.txt", S)) && !cr->StoreTeil
               && cr->ToolOrdner && !strcmp(cr->ToolOrdner, S) && cr->ToolKachel == ps,
               a_fmt(A0, "PKG-Datei im Rest steht bei ihrem Spiel, der Rest ihres Unterordners bleibt bei ProsperoStore (Codex-Prüfung 137) (%s | %s)", z(cp), z(cr)));
        {   /* Codex-Prüfung 137: kein Pfad eines Eintrags liegt in einem Pfad eines anderen (bei den Ordnern von ProsperoStore) */
            const char *ueber = NULL;
            for (int i = 0; i < K->Funde.n && !ueber; i++) { eintrag *f = K->Funde.e[i];
                for (int j = 0; j < f->PfadeBasis.n && !ueber; j++) { const char *a = f->PfadeBasis.e[j]; size_t la = strlen(a);
                    if (!strstr(a, "/prosperostore")) continue;
                    for (int i2 = 0; i2 < K->Funde.n && !ueber; i2++) { eintrag *g = K->Funde.e[i2]; if (g == f) continue;
                        for (int j2 = 0; j2 < g->PfadeBasis.n; j2++) if (!strncmp(g->PfadeBasis.e[j2], a, la) && g->PfadeBasis.e[j2][la] == '/') { ueber = g->PfadeBasis.e[j2]; break; } } } }
            pruefe(!ueber, a_fmt(A0, "kein Teil von ProsperoStore liegt in einem anderen Eintrag (Codex-Prüfung 137) (%s)", ueber ? ueber : "-"));
        }
        eintrag *mk = mit_pfad(a_fmt(A0, "%s/staging/teil.tmp", M));
        pruefe(mk && mk == mit_pfad(a_fmt(A0, "%s/backup", M)) && !mk->StoreTeil && mk->ToolKachel == ps, a_fmt(A0, "der Rest auf der M.2 ist EIN Eintrag bei ProsperoStore (%s)", z(mk)));
        int ia = -1, ib = -1, ic = -1;
        for (int i = 0; i < K->AUFGEKLAPPT.n; i++) { const char *o = K->AUFGEKLAPPT.e[i];
            if (!strcmp(o, S)) ia = i; if (!strcmp(o, a_fmt(A0, "%s/previous", S))) ib = i; if (!strcmp(o, a_fmt(A0, "%s/receipts", S))) ic = i; }
        pruefe(ia >= 0 && ib > ia && ic > ia, a_fmt(A0, "aufgeteilte Ordner von ProsperoStore stehen in AUFGEKLAPPT, äußere vor inneren (%d %d %d)", ia, ib, ic));
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        if (fa) fa->Wahl = true;
        const char *s = kern_endgueltig_satz(K, A0);
        pruefe(strstr(s, "1 ältere Fassung einer App (ProsperoStore)") != NULL, a_fmt(A0, "Satz vor dem Löschen: %s", s));
        if (fa) fa->Wahl = false;
    }

    printf("== NEU 1.0.9 (#146): Daten-Ordner bekannter Apps (aus ihrem Quellcode)\n");
    {
        eintrag *pc = kachel("PPSA11018"), *pw = mit_pfad("/user/data/prospero-win"), *sw = mit_pfad("/user/data/savagewind");
        eintrag *vl = mit_pfad("/user/data/vlc"), *vx = mit_pfad("/user/data/vlcx");
        pruefe(pc && pw && pw->ToolKachel == pc && kern_ampel(pw) == AMPEL_ROT && strstr(z(pw), "deine Windows-Spiele") && !strstr(z(pw), "gehört zu"),
               a_fmt(A0, "prospero-win steht bei PC5, obwohl es anders heißt - rot, eigene Spiele und Schlüssel (%s)", z(pw)));
        pruefe(sw && !sw->ToolKachel && sw->Kat == 6 && sw->Art == ART_TOOL_DATEN_WICHTIG && kern_ampel(sw) == AMPEL_ROT && strstr(z(sw), "gehört zu Breath of the Wild")
               && strstr(kern_art_info(A0, sw), "Spieldateien aus deinem eigenen Dump"),
               a_fmt(A0, "App nicht installiert: savagewind bleibt unter Apps, rot, mit dem Namen der App (%s)", z(sw)));
        pruefe(vl && !vl->ToolKachel && vl->Kat == 6 && vl->Art == ART_TOOL_DATEN && strstr(z(vl), "vlc – Einstellungen – gehört zu VLC"),
               a_fmt(A0, "App nicht installiert, nur Einstellungen: gelb, mit dem Namen der App (%s)", z(vl)));
        pruefe(vx && vx->Kat == 5 && !strstr(z(vx), "gehört zu"), a_fmt(A0, "Gegenprobe: unbekannter Ordner bleibt unter Sonstiges (%s, Bereich %d)", z(vx), vx ? vx->Kat : -1));
        eintrag *hp = mit_pfad("/user/data/homebrew/prospero-win");
        pruefe(hp && hp->ToolKachel != pc && !strstr(z(hp), "gehört zu"),
               a_fmt(A0, "gleichnamiger Ordner in homebrew ist nicht belegt - nicht fest bei PC5, kein \"gehört zu\" (Codex-Prüfung 137) (%s)", z(hp)));
        eintrag *kdk = kachel("PPSA99420"), *kdd = mit_pfad("/user/data/homebrew/kodi-psmc");   /* NEU 1.9 (Zuordnungs-Test .102 17.12.2026) */
        pruefe(kdk && kdd && kdd->ToolKachel == kdk && kern_ampel(kdd) == AMPEL_ROT && strstr(z(kdd), "deine Add-ons und Mediathek") && !strstr(z(kdd), "gehört zu"),
               a_fmt(A0, "homebrew/kodi-psmc steht fest bei PS5MC (Kodi) - rot, deine Add-ons und Mediathek (%s)", z(kdd)));
        eintrag *pmk = kachel("ILNY26228"), *pmu = mit_pfad("/user/data/user");   /* PS5-Test 09.11.2026: Patch Manager (ps-patch-system) */
        pruefe(pmk && pmu && pmu->ToolKachel == pmk && kern_ampel(pmu) == AMPEL_ROT && strstr(z(pmu), "Deine Spiel-Patches und ihre Sicherungen") && !strstr(z(pmu), "ps-patch-system") && !strstr(z(pmu), "user –"),
               a_fmt(A0, "Ordner \"user\" steht beim Patch Manager - rot, deine Spiel-Patches (%s)", z(pmu)));
        /* NEU 1.0.10 (Erkennungsliste): ein Ordner mit zwei Kennungen geht fest zu der Kachel, die wirklich da ist; neue App ohne Kachel */
        eintrag *ek = kachel("PPSA99016"), *ed = mit_pfad("/user/data/prosperoeden"), *mu = mit_pfad("/user/data/mupen64plus") ?: (ordner_rest("/user/data/mupen64plus") ?: teil_in("/user/data/mupen64plus"));   /* 1.9: aufgeteilt */
        pruefe(ek && ed && ed->ToolKachel == ek, a_fmt(A0, "prosperoeden steht bei der Spiegel-Kachel PPSA99016 (zweite Kennung) (%s)", z(ed)));
        pruefe(mu && !mu->ToolKachel && mu->Kat == 6 && kern_ampel(mu) == AMPEL_ROT && strstr(z(mu), "gehört zu Mupen64Plus PS5"),
               a_fmt(A0, "mupen64plus ohne Kachel: unter Apps, rot (deine ROMs), gehört zu Mupen64Plus PS5 (%s)", z(mu)));
        {   /* F-137, F-138 (Nutzer-Protokolle #3654, #3794): die Zeile sagt "neu einrichten"/"neu herunterladen", darin liegen aber Spielstände oder Sicherungen */
            eintrag *sw = mit_pfad("/user/data/SwanStationPS5/dev_hdd0"), *fb = mit_pfad("/user/data/fbneo"), *h1 = mit_pfad("/user/data/homebrew/PPSA50011"), *h2 = mit_pfad("/user/data/homebrew/PPSA50012"),
                    *m2 = mit_pfad("/mnt/ext1/fbneo/games") ?: mit_pfad("/mnt/ext1/fbneo"), *us = mit_pfad("/mnt/usb0/PS5-Cleanup-Sicherung_alt");
            pruefe(sw && sw->Rot && !strcmp(kern_folge_kurz(sw), "endgültig weg") && sw->WichtigFund && strstr(sw->WichtigFund, "savedata"), a_fmt(A0, "F-138 Rest eines Emulator-Ordners mit Spielständen tief darin: rot (%s / %s)", z(sw), sw ? kern_folge_kurz(sw) : "-"));
            pruefe(fb && !fb->Rot, a_fmt(A0, "F-138 Gegenprobe: leerer Ordner savedata - weiter nur Einstellungen (%s)", z(fb)));
            pruefe(h1 && h1->Rot && !strcmp(kern_folge_kurz(h1), "endgültig weg"), a_fmt(A0, "F-138 Ordner einer App ohne Kachel in homebrew mit saves darin: rot (%s / %s)", z(h1), h1 ? kern_folge_kurz(h1) : "-"));
            pruefe(h2 && !h2->Rot, a_fmt(A0, "F-138 Gegenprobe: Ordner in homebrew ohne Spielstände bleibt gelb (%s)", z(h2)));
            pruefe(m2 && m2->Rot, a_fmt(A0, "F-138 Spiele-Ordner eines Emulators auf der M.2: rot wie intern (%s / %s)", z(m2), m2 ? kern_folge_kurz(m2) : "-"));
            pruefe(us && us->Rot && !strcmp(kern_folge_kurz(us), "endgültig weg"), a_fmt(A0, "F-137 umbenannter Ordner der Sicherung von PS5 Cleanup: rot, nicht \"neu herunterladen\" (%s / %s)", z(us), us ? kern_folge_kurz(us) : "-"));
            eintrag *tw = mit_pfad("/user/data/Traumwerk");
            pruefe(tw && tw->Rot && !strcmp(kern_folge_kurz(tw), "endgültig weg") && tw->WichtigFund && strstr(tw->WichtigFund, "SAVEDATA"), a_fmt(A0, "F-138 Ordner eines gelöschten Emulators mit Spielständen: rot, nicht \"Rest\" (%s / %s)", z(tw), tw ? kern_folge_kurz(tw) : "-"));
            {   /* Prüfung 823 */
                eintrag *pb = mit_pfad("/user/data/Traumwerk.bak"), *sj = mit_pfad("/user/data/homebrew/Sternenjagd"), *m7 = mit_pfad("/mnt/ext1/meine_saves.7z"), *mz = mit_pfad("/mnt/ext1/Zeugs") ?: mit_pfad("/mnt/ext1/Zeugs/brief.txt"),
                        *db = mit_pfad("/user/data/dbsicherung_alt/app.db") ?: mit_pfad("/user/data/dbsicherung_alt");
                eintrag *sk = mit_pfad("/user/data/Spielkiste"), *wb = mit_pfad("/user/data/homebrew/Werkbank");
                pruefe(sk && sk->Rot && !strcmp(kern_folge_kurz(sk), "endgültig weg") && !strstr(kern_art_info(A0, sk), "Tools"), a_fmt(A0, "825 P2-3 entpacktes Spiel direkt in /data: rot, der Kasten spricht nicht von einem Tool (%s / %s / %s)", z(sk), sk ? kern_folge_kurz(sk) : "-", sk ? kern_art_info(A0, sk) : "-"));
                eintrag *rk = mit_pfad("/user/data/homebrew/Raetselkiste"); pruefe(rk && rk->Rot, a_fmt(A0, "826 P2-1 Spielordner mit nicht lesbarer param.json: rot (%s)", z(rk)));
                pruefe(wb && !wb->Rot && !strcmp(kern_folge_kurz(wb), "neu herunterladen"), a_fmt(A0, "825 P3-3 Programm mit eigener Kennung bleibt gelb (%s / %s)", z(wb), wb ? kern_folge_kurz(wb) : "-"));
                eintrag *mw = mit_pfad("/user/data/Mondwerk/memcards/Mcd001.ps2") ?: mit_pfad("/user/data/Mondwerk");
                pruefe(mw && mw->Rot && !strcmp(kern_folge_kurz(mw), "endgültig weg"), a_fmt(A0, "F-141 nur eine Speicherkarte im Ordner: rot (%s / %s)", z(mw), mw ? kern_folge_kurz(mw) : "-"));
                pruefe(pb && pb->Rot && !strcmp(kern_folge_kurz(pb), "endgültig weg"), a_fmt(A0, "823 P1-1 Ordner mit Punkt im Namen und Spielständen darin: rot (%s / %s)", z(pb), pb ? kern_folge_kurz(pb) : "-"));
                pruefe(sj && sj->Rot && !strcmp(kern_folge_kurz(sj), "endgültig weg"), a_fmt(A0, "823 P1-2 Spielordner ohne Kennung im Namen, ohne Kachel: rot (%s / %s)", z(sj), sj ? kern_folge_kurz(sj) : "-"));
                pruefe(m7 && !m7->Rot && !strcmp(kern_folge_kurz(m7), "Inhalt unklar") && mz && !mz->Rot && !strcmp(kern_folge_kurz(mz), "Inhalt unklar") && !strcmp(kern_folge_kurz(h2), "neu herunterladen"),
                       a_fmt(A0, "823 P2-3 eigene Dateien auf der M.2: \"Inhalt unklar\" wie auf USB, gelb (%s / %s, %s / %s)", z(m7), m7 ? kern_folge_kurz(m7) : "-", z(mz), mz ? kern_folge_kurz(mz) : "-"));
                if (db && pb && sj) {
                    const char *dk = db->DbKopie; db->DbKopie = NULL;   /* wie die Kopien in Sonys eigenem Ordner: nur am Text zu erkennen */
                    db->Wahl = pb->Wahl = sj->Wahl = true; const char *sz = a_kopie(A0, kern_endgueltig_satz(K, A0)); db->Wahl = pb->Wahl = sj->Wahl = false; db->DbKopie = dk;
                    pruefe(db->Rot && strstr(sz, "Sicherung von Sonys App-Datenbank (dbsicherung_alt") && strstr(sz, "(Traumwerk.bak)") && strstr(sz, "(Sternenjagd)"), a_fmt(A0, "823 P2-4 Abschlussfrage nennt die Kopie von Sonys App-Datenbank (%s)", sz));
                } else pruefe(false, a_fmt(A0, "823 P2-4 Einträge fehlen (%s)", z(db)));
                eintrag *ss = mit_pfad("/user/data/homebrew/PPSA50013"); pruefe(ss && ss->Rot, a_fmt(A0, "822 P3-1 savestates direkt im Ordner: rot (%s)", z(ss)));
                if (m2 && us) { m2->Wahl = true; const char *s3 = a_kopie(A0, kern_endgueltig_satz(K, A0)); m2->Wahl = false; pruefe(strstr(s3, "(fbneo/games)") != NULL, a_fmt(A0, "822 P3-3 Abschlussfrage nennt den Ordner wie die Zeile (%s)", s3)); }
                bool alt = h1 ? h1->PkgOffen : false; if (h2) {   /* P2-1: nicht ganz nach PKG-Dateien durchsucht */
                    h2->PkgOffen = true; h2->Wahl = true; const char *kz = kern_folge_kurz(h2), *sz = a_kopie(A0, kern_endgueltig_satz(K, A0)); h2->PkgOffen = alt; h2->Wahl = false;
                    pruefe(!strcmp(kz, "endgültig weg") && strstr(sz, "(PPSA50012)"), a_fmt(A0, "823 P2-1 Ordner, der PKG-Dateien enthalten kann: Schild und Abschlussfrage passen zur Farbe (%s / %s)", kz, sz));
                    h2->KrakenId = "PPSA50012"; h2->Wahl = true; const char *s2 = a_kopie(A0, kern_endgueltig_satz(K, A0)); h2->KrakenId = NULL; h2->Wahl = false;
                    pruefe(strstr(s2, "1 Spieldatei") != NULL, a_fmt(A0, "823 P2-2 Spiel von Kraken Mount zählt in der Abschlussfrage (%s)", s2));
                }
            }
            if (h1 && us) {   /* F-139: auch diese Ordner gehören in den Satz "Danach endgültig weg" */
                h1->Wahl = us->Wahl = true; const char *sz = a_kopie(A0, kern_endgueltig_satz(K, A0)); h1->Wahl = us->Wahl = false;
                pruefe(strstr(sz, "(PPSA50011)") && strstr(sz, "deine Sicherungen samt Spielständen (PS5-Cleanup-Sicherung_alt)"), a_fmt(A0, "F-139 Abschlussfrage nennt Ordner in homebrew und auf USB (%s)", sz));
            }
        }
    }

    printf("== Löschlauf: 8 Zusatzinhalte (eine Zeile) und der Rest des Ordners PS4\n");
    for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
    if (ndl && rest) {
        for (int i = 0; i < 8; i++) if (nd8[i]) nd8[i]->Wahl = true;   /* bis Grenze 5 achtmal dieselbe Zeile */
        rest->Wahl = true;
        if (st_mo) st_mo->Wahl = true;   /* NEU 1.0.9 (#145) */
        /* NEU 1.0.10 (Codex-Prüfung 172 (5)): eine gelöschte Quelle steht in ShadowMounts Liste, das Austragen dort scheitert - "teilweise" */
        const char *ML = VERB(A0, W, "/user/data/shadowmount/manual.lst"), *ML_INHALT = "/mnt/usb0/PS4/liesmich.txt\n/mnt/usb0/PS4/unbekannt.pkg\n";
        { FILE *mf = fopen(ML, "w"); if (mf) { fputs(ML_INHALT, mf); fclose(mf); } }
        setenv("SM_KEIN_SCHREIBEN", "1", 1);
        setenv("PS4MOUNT", "aus", 1);   /* 1.3: im Testbaum liegt jetzt der Datenordner von ps4mount (CUSA79998.src) - es läuft hier nicht (am PC gibt es den Sperr-Port nicht) */
        ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
        unsetenv("PS4MOUNT");
        unsetenv("SM_KEIN_SCHREIBEN");
        {   char ml[512] = ""; FILE *mf = fopen(ML, "r"); size_t mn = mf ? fread(ml, 1, sizeof ml - 1, mf) : 0; if (mf) fclose(mf); ml[mn] = 0; unlink(ML);
            pruefe(r.Teilweise == 1 && !strcmp(ml, ML_INHALT), a_fmt(A0, "ShadowMounts Liste ließ sich nicht ändern: als teilweise gemeldet, Liste unverändert (teilweise %d)", r.Teilweise)); }
        int weg = 0; for (int i = 0; i < 8; i++) if (!da(a_fmt(A0, "/mnt/usb0/DLC/EP0001-CUSA40002_00-NEBELDLC0000000%d.pkg", i))) weg++;
        pruefe(weg == 8 && r.Fehler == 0, a_fmt(A0, "alle 8 Dateien der Zeile gelöscht (%d, Fehler %d)", weg, r.Fehler));
        pruefe(da("/mnt/ext1/PKG/EP0001-CUSA40002_00-NEBELDLC00000010.pkg") && da("/mnt/ext1/PKG/Nebelpfad - CUSA40002 - v1.00 - EU.pkg"), "Zusatzinhalte und Installationsdatei auf der M.2 bleiben");
        pruefe(!da("/mnt/usb0/PS4/Cover/bild.jpg") && !da("/mnt/usb0/PS4/liesmich.txt"), "Rest des Ordners PS4 gelöscht");
        pruefe(da("/mnt/usb0/PS4/Wolkenreise - CUSA40001 - v1.00 - EU.pkg") && da("/mnt/usb0/PS4/Nebelpfad - CUSA40002 - v1.05 - EU - Update.pkg") && da("/mnt/usb0/PS4/unbekannt.pkg"),
               "die PKG-Dateien im Ordner PS4 bleiben (nicht gewählt)");
        pruefe(st_mo && !da("/mnt/ext1/prosperostore/previous/PPSA99709") && da("/mnt/ext1/prosperostore/staging/PPSA99709.zip") && da("/user/data/prosperostore/receipts/PPSA99708.json"),
               "aufgehobene Fassung einer gelöschten App gelöscht - ihr angefangener Download und die Belege bleiben (nicht gewählt) (NEU 1.0.9, #145)");
    } else pruefe(false, "Löschlauf: Einträge fehlen");
    {   /* NEU 1.0.10 (da_Chris86 12.11.2026): Reste in /system_data wirklich löschen - Verknüpfung nur selbst (nie ihr Ziel), Sonys Dateien bleiben */
        printf("== Löschlauf: Web-Zwischenspeicher, ps4mount-Rest, Sicherungen von TabShifter und eines Tools ohne Kachel\n");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        eintrag *rw = mit_pfad("/system_data/httpcache/nobackup/PPSA79999"), *rp = mit_pfad("/system_data/ps4mount/app/CUSA79998");
        eintrag *tb = mit_pfad("/system_data/priv/mms/app.db.tabshifter.bak"), *fb = mit_pfad("/system_data/priv/mms/app.db.fremdtool.bak");
        char ziel[4096] = {0}; ssize_t zl = readlink(VERB(A0, W, "/system_data/ps4mount/app/CUSA79998/app.pkg"), ziel, sizeof ziel - 1);   /* Codex-Prüfung 159 (5) */
        pruefe(zl > 0 && !strcmp(ziel, VERB(A0, W, "/mnt/usb0/ps4/CUSA79998/app.pkg")) && da("/mnt/usb0/ps4/CUSA79998/app.pkg"), "Vorprüfung: die Verknüpfung zeigt auf die geprüfte Datei im Testbaum");
        if (rw && rp && tb && fb) {
            /* NEU 1.0.10: ps4mount läuft - erst weigert es sich (Spiel offen): der ps4mount-Rest bleibt; dann beendet es sich */
            mkdir(VERB(A0, W, "/user/data/ps4mount"), 0777);
            FILE *lf = fopen(VERB(A0, W, "/user/data/ps4mount/log.txt"), "w"); if (lf) { fputs("[notify] PS4Mount v1.2 running\n", lf); fclose(lf); }
            /* Codex-Prüfung 163 (3): läuft es nicht (Sperr-Port frei), wird gar nicht erst gewartet */
            setenv("PS4MOUNT", "aus", 1);
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            eintrag *pk0 = mit_pfad("/mnt/usb0/PS4/unbekannt.pkg"); if (pk0) pk0->Wahl = true;
            ergebnis r0 = kern_fuehre_loeschung(K, ja, NULL);
            pruefe(pk0 && K->P4M == 1 && !da("/user/data/ps4mount/stop") && r0.Unveraendert == 0, "ps4mount läuft nicht: nichts angehalten, PKG-Datei gelöscht");
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            setenv("PS4MOUNT", "laeuft", 1);
            pthread_t pt; p4m_aus = 0; p4m_art = 2; pthread_create(&pt, NULL, p4m_faden, NULL);
            rp->Wahl = true;
            ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
            pruefe(!K->P4M_SELBST && K->UNV_P4M == 0 && strstr(kern_rest_text(K, A0), "schick mir das Protokoll"), "Gegenfall: weigert sich ps4mount wegen eines anderen Spiels, bleibt die Bitte ums Protokoll (kein 'kein Fehler')");
            pruefe(da("/system_data/ps4mount/app/CUSA79998") && r.Unveraendert == 1 && !da("/user/data/ps4mount/stop") && strstr(K->P4M_GRUND, "Close Wolkenreise"),
                   a_fmt(A0, "ps4mount weigert sich (Spiel offen): der ps4mount-Rest bleibt unverändert (%s)", K->P4M_GRUND));
            {   /* NEU 1.8 (#1637): ps4mount zählt PS5 Cleanup selbst (App, PSCL00001) als offenes Spiel - eigener, verständlicher Grund */
                p4m_art = 4;
                melde_sammel[0] = 0; melde_sammeln = true;
                ergebnis r4 = kern_fuehre_loeschung(K, ja, NULL);
                melde_sammeln = false;
                pruefe(strstr(melde_sammel, "So geht es: PS5 Cleanup schließen") && strstr(melde_sammel, "Web-Seite (Kachel PS4Mount oder Browser, Port 8770)")
                       && !strstr(melde_sammel, "ein offenes Spiel schließen"),
                       "1.8 (#1637, Prüfung 660 P3-4): das Protokoll nennt den Weg (App schließen, ps4mount auf seiner Web-Seite anhalten) statt \"ein offenes Spiel schließen\"");
                pruefe(da("/system_data/ps4mount/app/CUSA79998") && r4.Unveraendert == 1 && !da("/user/data/ps4mount/stop") && K->P4M == 0
                       && strstr(K->P4M_GRUND, "solange PS5 Cleanup als App läuft") && !strstr(K->P4M_GRUND, "PSCL00001"),
                       a_fmt(A0, "1.8 (#1637): ps4mount weigert sich wegen PS5 Cleanup selbst - der Rest bleibt, der Grund nennt die App statt PSCL00001 (%s)", K->P4M_GRUND));
                {   /* NEU 1.8 (PS5-Test 12.12.2026): das Ende sagt "kein Fehler" und den Weg - keine Bitte ums Protokoll */
                    const char *rt = kern_rest_text(K, A0);
                    pruefe(K->UNV_P4M == 1 && K->P4M_SELBST && strstr(rt, "Das ist kein Fehler: ps4mount") && strstr(rt, "Stop (before rest mode)") && !strstr(rt, "schick mir das Protokoll"),
                           a_fmt(A0, "1.8 (#1637): das Ende nennt den Weg statt der Bitte ums Protokoll (%s)", rt));
                }
            }
            p4m_art = 1;
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            rw->Wahl = rp->Wahl = tb->Wahl = fb->Wahl = true;
            r = kern_fuehre_loeschung(K, ja, NULL);
            pruefe(K->P4M == 1 && !da("/user/data/ps4mount/stop"), "ps4mount beendet sich auf die Stopp-Datei - danach wird gelöscht");
            {   /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 10:37): der PS4Mount aus PS5-Cooling-Center schreibt beim Beenden "[main] worker stopped" */
                ergebnis r3 = { 0 };
                p4m_art = 3;
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                eintrag *zb = mit_pfad("/mnt/usb0/PS4/Zeichenbrett - CUSA40004.pkg"); if (zb) zb->Wahl = true;
                if (zb) r3 = kern_fuehre_loeschung(K, ja, NULL);
                pruefe(zb && K->P4M == 1 && r3.Unveraendert == 0 && !da("/user/data/ps4mount/stop") && !da("/mnt/usb0/PS4/Zeichenbrett - CUSA40004.pkg"),
                       a_fmt(A0, "PS4Mount aus PS5-Cooling-Center (\"[main] worker stopped\") gilt als beendet - die PKG-Datei ist gelöscht (unverändert %d, %s)", r3.Unveraendert, K->P4M_GRUND));
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            }
            p4m_aus = 1; pthread_join(pt, NULL);
            unsetenv("PS4MOUNT");
            pruefe(!da("/system_data/ps4mount/addcont/CUSA79998") && !da("/user/data/ps4mount/CUSA79998.src") && !da("/user/data/ps4mount/EP0001-CUSA79998_00-BONUS00000000001.acpg")
                   && da("/user/data/ps4mount/log.txt"), "1.3: mit dem ps4mount-Rest sind auch addcont, .src und .acpg weg - das Protokoll von ps4mount (hier im Test angelegt) bleibt");
            pruefe(r.Fehler == 0 && !da("/system_data/httpcache/nobackup/PPSA79999") && !da("/system_data/ps4mount/app/CUSA79998"),
                   a_fmt(A0, "Web-Zwischenspeicher und ps4mount-Rest gelöscht (Fehler %d)", r.Fehler));
            pruefe(!da("/system_data/priv/mms/app.db.tabshifter.bak") && !da("/system_data/priv/mms/appinfo.db.tabshifter.bak") && !da("/system_data/priv/mms/app.db.fremdtool.bak"),
                   "Sicherungen von TabShifter und des Tools ohne Kachel gelöscht");
            pruefe(da("/system_data/priv/mms/app.db") && da("/system_data/priv/mms/app.bckdb") && da("/system_data/priv/mms/app.db.bak") && da("/system_data/priv/mms/addcont_backup.db")
                   && da("/system_data/httpcache/nobackup/NPXS40002") && da("/system_data/httpcache/nobackup/VOLL71034") && da("/system_data/ps4mount/stage/VOLL71034/mount.lnk"),
                   "Sonys Dateien, der Zwischenspeicher der Sony-App und die Daten der installierten App bleiben");
            pruefe(da("/mnt/usb0/ps4/CUSA79998/app.pkg"), "ps4mount-Rest: nur die Verknüpfung gelöscht, nie ihr Ziel (die PKG auf dem Stick bleibt)");
        } else pruefe(false, "Löschlauf /system_data: Einträge fehlen");
    }
    {   /* NEU 1.5 (#587): Web-Zwischenspeicher und Zusatzinhalt-Infos eines installierten Spiels einzeln gewählt - beide wirklich weg,
         * das Spiel auf der M.2 bleibt unberührt */
        printf("== Löschlauf #587: Web-Zwischenspeicher und Zusatzinhalt-Infos eines Spiels auf der M.2 einzeln\n");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        eintrag *bw = mit_pfad("/system_data/httpcache/nobackup/CUSA45870"), *ba = mit_pfad("/user/appmeta/addcont/CUSA45870");
        if (bw && ba) {
            bw->Wahl = ba->Wahl = true;
            ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
            pruefe(r.Fehler == 0 && r.Unveraendert == 0 && r.Teilweise == 0 && !da("/system_data/httpcache/nobackup/CUSA45870") && !da("/user/appmeta/addcont/CUSA45870")
                   && da("/mnt/ext1/user/app/CUSA45870/app.pkg") && da("/user/appmeta/CUSA45870/param.sfo"),
                   a_fmt(A0, "#587: beide gelöscht, das Spiel bleibt (Fehler %d, unverändert %d, teilweise %d)", r.Fehler, r.Unveraendert, r.Teilweise));
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        } else pruefe(false, "Löschlauf #587: Einträge fehlen");
    }
    {   /* NEU 2.1 (F-127, .44 2.1.2027): nach dem Löschen von Kraken Mount blieben die Notizen an den installierten Spielen hängen und gingen nur mit ihnen weg */
        printf("== Löschlauf F-127: Kraken Mounts Notizen zu installierten Spielen\n");
        eintrag *i7 = kachel("PPSA12007"), *km = mit_pfad("/user/data/krakenmount/config.toml");
        if (i7 && km) {
            for (int q = 0; q < 2; q++) {   /* erst das Spiel, dann Kraken Mounts Daten */
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                (q ? km : i7)->Wahl = true; kern_abhaengige_mitnehmen(K); setenv("UNINSTALL", "ok", 1);
                ergebnis r = kern_fuehre_loeschung(K, ja, NULL); unsetenv("UNINSTALL");
                if (!q) pruefe(r.Fehler == 0 && !da("/user/app/PPSA12007") && !da("/user/data/krakenmount/caches/PPSA12007") && da("/user/data/krakenmount/caches/PPSA12008/.done") && da("/user/data/krakenmount/config.toml"),
                               a_fmt(A0, "Spiel gewählt: seine Notiz geht mit, alles andere von Kraken Mount bleibt (Fehler %d, teilweise %d, unverändert %d)", r.Fehler, r.Teilweise, r.Unveraendert));
                else pruefe(r.Fehler == 0 && !da("/user/data/krakenmount/caches/PPSA12008") && !da("/user/data/krakenmount/config.toml") && da("/user/app/PPSA12008") && da("/user/data/krakenmount/caches/PPSA12001/.done"),
                            a_fmt(A0, "Kraken Mounts Daten gewählt: die Notizen gehen mit, das Spiel und der Zwischenspeicher eines Kraken-Spiels bleiben (Fehler %d, teilweise %d, unverändert %d)", r.Fehler, r.Teilweise, r.Unveraendert));
            }
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        } else pruefe(false, "Löschlauf F-127: Einträge fehlen");
    }
    {   /* da_Chris86 12.11.2026 06:55: "wenn Playden angehakt ist, die Kachel, dann soll alles weg" */
        printf("== Löschlauf: Playden ganz (der Block)\n");
        eintrag *pk = kachel("FAKE77031");
        kblock *b = NULL, *bp = NULL; int nb = pk ? kern_bloecke(K, A0, pk->Kat, SORT_AZ, &b) : 0;
        for (int x = 0; x < nb; x++) if (b[x].kopf == pk) bp = &b[x];
        if (bp) {
            /* Codex-Prüfung 160 (2): wie der Haken auf dem Block in der App (app.c block_setzen_p) - ohne Gesperrtes, Rotes, nur einzeln Wählbares */
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            for (int t = 0; t < bp->teile.n; t++) { eintrag *f = bp->teile.e[t]; if (!f->Gesperrt && !f->Rot && !f->NurEinzeln && !f->Paket) f->Wahl = true; }
            /* NEU 1.0.10 (22:40): ShadowMounts Liste manual.lst nennt den Starter von 3DMark (wie Playden ihn einträgt) und eine fremde Quelle */
            const char *ML = VERB(A0, W, "/user/data/shadowmount/manual.lst");
            { FILE *mf = fopen(ML, "w"); if (mf) { fputs("/mnt/usb0/games/BLEIBT00001\n/data/homebrew/FAKE78001/\r\n/data/homebrew/FAKE78099\n", mf); fclose(mf); } }
            ergebnis r = kern_fuehre_loeschung(K, ja, NULL);
            {   char ml[512] = ""; FILE *mf = fopen(ML, "r"); size_t mn = mf ? fread(ml, 1, sizeof ml - 1, mf) : 0; if (mf) fclose(mf); ml[mn] = 0;
                pruefe(!strcmp(ml, "/mnt/usb0/games/BLEIBT00001\n/data/homebrew/FAKE78099\n"),
                       a_fmt(A0, "ShadowMounts Liste manual.lst: nur die Zeile der gelöschten Quelle (FAKE78001) ausgetragen, alles andere gleich (%s)", ml)); }
            pruefe(r.Fehler == 0 && r.Teilweise == 0 && !da("/user/app/FAKE77031") && !da("/user/app/FAKE78001") && !da("/user/data/homebrew/FAKE78001") && !da("/user/data/playden-games/223850")
                   && da("/user/data/playden/games/steam-223850/save.dat"),
                   a_fmt(A0, "Haken auf den Block Playden: Kacheln, Starter und Spieldateien weg, die Spielstände (rot) bleiben (Fehler %d)", r.Fehler));
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            for (int t = 0; t < bp->teile.n; t++) { eintrag *f = bp->teile.e[t]; if (!f->Gesperrt) f->Wahl = true; }   /* das Rote einzeln dazu */
            for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->PlSpst && !f->Gesperrt) f->Wahl = true; }   /* NEU 1.0.10: und die Spielstände (Bereich Spielstände) */
            r = kern_fuehre_loeschung(K, ja, NULL);
            pruefe(!da("/user/data/playden/games/steam-223850") && !da("/user/data/playden-games/777") && !da("/user/data/playden/kits")
                   && !da("/user/data/playden/games/steam-888/ps5c.elf"),
                   a_fmt(A0, "dazu das Rote einzeln und die Spielstände: Playden ganz weg - seit #312 auch die Kopie von PS5 Cleanup (Fehler %d, %d Zeilen)", r.Fehler, bp->teile.n));
            pruefe(!da("/mnt/ext1/playden"), "NEU 1.0.10 (PS5-Test 12:25): der leere Ordner playden auf der M.2 geht mit");   /* Spieldateien von Fallout lagen darin */
            pruefe(da("/user/data/pldmgr") && da("/user/app/TBSH71050"), "anderes bleibt");
        } else pruefe(false, "Block Playden fehlt");
    }
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
