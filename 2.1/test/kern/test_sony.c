/* PS5 Cleanup - Test Sonys Deinstallations-Dienst (da_Chris86 28.10.2026):
 * Kacheln gehen über Sony (keine Geisterkachel); bei "Spiel + Kachel" seit 1.0.7 (da_Chris86 01.11.2026) erst die Kachel, dann die Spieldatei;
 * bei "nur Kachel" bleibt die Spieldatei; lehnt Sony ab -> 1.0.6: Dateien weg, Eintrag "TEILWEISE", Kachel in GEISTER;
 * NEU 1.0.7 (da_Chris86 31.10.2026 23:32, keine Geisterkacheln): lehnt Sony ab oder geht Sony nicht -> die App bleibt VOLLSTÄNDIG
 * erhalten ("unverändert", keine Datei gelöscht); ohne Sony-Dienst (PC/Windows-Kern) alles wie bisher.
 * NEU 1.0.7 (PS5-Test 01.11.2026 20:14): Daten eines Tools stehen unter seiner Kachel und gehen nur, wenn die Kachel wirklich weg ist;
 * Fall "einbindung": ob an der Kachel etwas eingebunden ist, laesst sich nicht feststellen -> Kachel und Daten bleiben.
 *   test_sony <hier> <fall>   fall: ok | sim | ablehnen | nie | ohne | langsam | einbindung   (Umgebung UNINSTALL setzt lauf_sony.sh) */
#include "../../kern/kern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
static double uhr(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }   /* NEU 1.8 (#1498) */

static bool sl_enthaelt(const sliste *l, const char *s) { for (int i = 0; i < l->n; i++) if (strcmp(l->e[i], s) == 0) return true; return false; }
static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static arena *A0; static kern *K; static sliste LOG;
static void melde_log(void *c, const char *t) { (void)c; sl_add(A0, &LOG, t); printf("LOG: %s\n", t); }
static bool nein(void *c) { (void)c; return false; }
static const char *H;
static bool da_w(const char *p) { struct stat st; return lstat(VERB(A0, H, "/w", p), &st) == 0; }
/* NEU 1.9 (Prüfung 657, Gegenprobe "vorher leer, danach nicht mehr leer"): Sony nimmt den Auftrag an, danach liegt wieder etwas im
 * Spielordner (wie Spieldaten, die gerade wieder eingehängt werden). Nur dieser Test legt die Datei an, nie der Kern. */
static antwort (*ECHT_BEFEHL)(zugriff *, arena *, const char *, const char *);
static antwort befehl_fuellen(zugriff *z, arena *a, const char *b, const char *p)
{
    antwort r = ECHT_BEFEHL(z, a, b, p);
    if (b && p && !strcmp(b, BEF_UNINSTALL)) { FILE *f = fopen(VERB(a, H, "/w", p, "/nachgelegt.bin"), "w"); if (f) { fputs("x", f); fclose(f); } }
    return r;
}
/* Codex-Prüfung 326 (1): Sonys Titel-Liste nachgebildet - LNCH00005 steht noch darin */
static void appdb_lnch(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert)) { zeile(k, "LNCH00005", "APPDB", "u=1;l=0;t=0;h=0;x=0"); }
/* Codex-Prüfung 327: gelesene Titel-Liste nur mit Sonys System-App */
static void appdb_system(kern *k, void (*zeile)(kern *k, const char *titel, const char *feld, const char *wert)) { zeile(k, "NPXS40001", "APPDB", "u=0;l=0;t=0;h=0;x=0"); }
static eintrag *mit_id(const char *id) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, id) && !f->Gesperrt && (ist_teil(f, "Spiel") || f->KachelId)) return f; } return NULL; }
static int log_zeile(const char *a, const char *b) { for (int i = 0; i < LOG.n; i++) if (strstr(LOG.e[i], a) && (!b || strstr(LOG.e[i], b))) return i; return -1; }
static int buch_zeile(const sliste *bu, const char *a) { for (int i = 0; i < bu->n; i++) if (strstr(bu->e[i], a)) return i; return -1; }
/* NEU 1.0.7 (PS5-Test 01.11.2026): bei TOOL61111 laesst sich die Einbindung nicht feststellen (wie statfs-Fehler ohne Ersatz), sonst nichts eingebunden */
static int einbindung_unklar(arena *a, const char *id, const char **fs, const char **q) { (void)a; (void)fs; (void)q; return strcmp(id, "TOOL61111") ? 0 : -1; }
/* NEU 1.0.7 (PS5-Test 01.11.2026 23:13): kstuff hat den Spielordner der Kachel PPSA63333 eingebunden (eigenes) oder einen fremden Ordner (fremd) */
static const char *EINB_Q = NULL;
static int einbindung_ordner(arena *a, const char *id, const char **fs, const char **q) { (void)a; if (strcmp(id, "PPSA63333")) return 0; *fs = "nullfs"; *q = EINB_Q; return 1; }

static int sysex_zu(arena *a, const char **text) { (void)a; *text = NULL; return -2; }   /* F-144: die PS5 gibt /system_ex bis zum Neustart nicht mehr her */
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "Aufruf: test_sony <hier> <fall>\n"); return 2; }
    H = argv[1]; const char *fall = argv[2];
    A0 = arena_neu();
    printf("== Sony-Deinstallation: %s\n", fall);
    datei_optionen o = { .wurzel = VERB(A0, H, "/w"), .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    zugriff *z = zugriff_datei(&o);
    bool sim = !strcmp(fall, "sim") || !strcmp(fall, "leer_sim");   /* leer_sim: NEU 1.9 (Prüfung 657) */
    if (sim) z = zugriff_sim(z);
    K = kern_neu(z); K->melde = melde_log; K->simulation = sim;
    if (!strcmp(fall, "leer_voll")) { ECHT_BEFEHL = z->befehl; z->befehl = befehl_fuellen; }   /* NEU 1.9 (Prüfung 657) */
    if (!strcmp(fall, "langsam") || !strcmp(fall, "leer_voll") || !strcmp(fall, "leer_kachel")) K->SONY_WARTEN_S = 3;   /* NEU 1.1: im Test nicht 5 Minuten warten (leer: NEU 1.8, Prüfung 656 B1 - mit dem echten Wert 300) */
    if (!strcmp(fall, "startordner_sony")) K->appinfo_lesen = appdb_lnch;   /* Codex-Prüfung 326 (1): Sony führt LNCH00005 noch */
    if (!strcmp(fall, "startordner_rest") || !strcmp(fall, "startordner_mount") || !strcmp(fall, "startordner_wieder") || !strcmp(fall, "startordner_unklar")) K->appinfo_lesen = appdb_system;   /* Codex 327: Titel-Liste gelesen */
    volatile int fe = 0;
    VERSUCHE { kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); kern_suche_funde(K); }
    FANGE { printf("FAIL Suche: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    if (fe) { printf("FEHLERZAHL 1\n"); return 1; }
    eintrag *spiel = mit_id("PPSA61111"), *tool = mit_id("TOOL61111"), *smmit = mit_id("PPSA62222"), *smohne = mit_id("PPSA63333"), *fake = mit_id("FAKE00000");
    printf("INFO spiel=%s\nINFO tool=%s\nINFO smmit=%s\nINFO smohne=%s\nINFO fake=%s\n", spiel ? spiel->Text : "-", tool ? tool->Text : "-", smmit ? smmit->Text : "-", smohne ? smohne->Text : "-", fake ? fake->Text : "-");
    if (strcmp(fall, "update_zwilling"))   /* dort mit Absicht eine zweite Kopie - dann keine Kachel für Sony */
        pruefe(spiel && spiel->KachelId && !strcmp(spiel->KachelOrdner, "/user/app/PPSA61111"), "normales Spiel hat eine Kachel für Sony (/user/app/PPSA61111)");
    pruefe(tool && tool->KachelId && !strcmp(tool->KachelId, "TOOL61111"), "Tool-Kachel hat eine Kachel für Sony");
    pruefe(smmit && smmit->KachelId && smmit->Quelle[0], "ShadowMount-Spiel (Spiel + Kachel) hat eine Kachel für Sony und eine Spieldatei");
    pruefe(smohne && smohne->KachelId, "ShadowMount-Spiel (nur Kachel) hat eine Kachel für Sony");
    pruefe(fake && fake->KachelId, "Homebrew Launcher FAKE00000 hat eine Kachel für Sony (1.0.6: PS5 Cleanup läuft nicht mehr darin)");
    if (!spiel || !tool || !smmit || !smohne || !fake) { printf("FEHLERZAHL %d\n", fehler); return 1; }
    /* NEU 1.0.7 (PS5-Test 01.11.2026 20:14): Daten des Tools stehen unter seiner Kachel */
    eintrag *td = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], "/user/data/Testtool")) td = f; }
    printf("INFO tooldaten=%s\n", td ? td->Text : "-");
    pruefe(td && td->Kat == 6 && td->ToolKachel == tool, "Daten des Tools (/user/data/Testtool) stehen unter seiner Kachel");
    /* NEU 1.0.7 (da_Chris86 01.11.2026 abends): auch die ELF des Tools auf dem USB-Stick steht unter der Kachel - nur einzeln waehlbar */
    eintrag *te = NULL, *fremd = NULL;
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) {
        if (!strcmp(f->PfadeBasis.e[j], "/mnt/usb0/Testtool_v1.2.elf")) te = f; if (!strcmp(f->PfadeBasis.e[j], "/mnt/usb0/homebrew/tool.elf")) fremd = f; } }
    printf("INFO tool-elf=%s | Zeile: %s\n", te ? te->Text : "-", te ? kern_zeile(A0, te) : "-");
    pruefe(te && te->Kat == 6 && te->ToolKachel == tool && te->Ort == ORT_USB_LAUFWERK && te->NurEinzeln, "ELF des Tools auf dem USB-Stick (Testtool_v1.2.elf) steht unter seiner Kachel, nur einzeln");
    pruefe(te && !strcmp(kern_zeile(A0, te), "USB-Laufwerk – Testtool_v1.2.elf"), "Zeile der ELF: Ort einmal, ohne Strich davor");
    { int it = -1, id = -1, ie = -1; for (int i = 0; i < K->Funde.n; i++) { if (K->Funde.e[i] == tool) it = i; if (K->Funde.e[i] == td) id = i; if (K->Funde.e[i] == te) ie = i; }
      pruefe(it >= 0 && id == it + 1 && ie == it + 2, "Reihenfolge: Kachel, darunter Daten und ELF"); }
    pruefe(fremd && fremd->ToolKachel == NULL, "andere ELF (tool.elf, passt zu keiner Kachel) bleibt fuer sich");
    {   /* NEU 1.0.7 (da_Chris86 01.11.2026 23:22): Game Compressor und LZ4-Game-Compressor nicht verwechseln */
        eintrag *lz = mit_id("LZGC50001"), *gc = mit_id("PSGC50001"), *gd = NULL, *ge = NULL, *ad = NULL, *le = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) { const char *p = f->PfadeBasis.e[j];
            if (!strcmp(p, "/user/data/GameCompressor")) gd = f; if (!strcmp(p, "/mnt/usb0/game-compressor_v1.0.4.elf")) ge = f;
            if (!strcmp(p, "/user/data/AMPRStudio")) ad = f; if (!strcmp(p, "/mnt/usb0/LZ4-Game-Compressor.elf")) le = f; } }
        printf("INFO lz4=%s gc=%s | GameCompressor->%s game-compressor.elf->%s AMPRStudio->%s LZ4.elf->%s\n", lz ? "ja" : "-", gc ? "ja" : "-",
               gd && gd->ToolKachel ? gd->ToolKachel->KachelId : "-", ge && ge->ToolKachel ? ge->ToolKachel->KachelId : "-",
               ad && ad->ToolKachel ? ad->ToolKachel->KachelId : "-", le && le->ToolKachel ? le->ToolKachel->KachelId : "-");
        pruefe(lz && gc && gd && ge && gd->ToolKachel == gc && ge->ToolKachel == gc, "Game Compressor: Daten und ELF unter Spielekompressor (PSGC50001), nicht unter LZ4");
        pruefe(lz && ad && le && ad->ToolKachel == lz && le->ToolKachel == lz, "LZ4-Game-Compressor: AMPRStudio und LZ4-Game-Compressor.elf unter LZ4 Game Compressor (LZGC50001)");
    }
    /* NEU 1.0.6: Jailbreak-Anzeige (da_Chris86 28.10.2026 23:16) und Jailbreak-Einstiege unter "Jailbreak & Homebrew" (22:55) */
    {
        const char *w = NULL, *jb = kern_jailbreak_erkannt(K, A0, &w);
        printf("INFO Jailbreak=%s | %s\n", jb ? jb : "-", w ? w : "-");
        pruefe(jb && strstr(jb, "Y2JB (YouTube)") && w && strstr(w, "YouTube (PPSA01650)") && strstr(w, "(unter „Jailbreak“)"), "Jailbreak-Anzeige: Y2JB (YouTube) erkannt, Warnung nennt den YouTube-Eintrag (unter „Jailbreak“, 1.0.7)");
        eintrag *yt = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "PPSA01650") && f->Jailbreak) yt = f; }
        pruefe(yt && yt->Kat == 7 && yt->NurEinzeln, "YouTube steht unter Jailbreak (Bereich 7, 1.0.7), nur einzeln");
        /* NEU 29.10.2026: Lua-Jailbreak-Spiel über ShadowMount bleibt unter "Spiele" (da_Chris86), geschützt + gewarnt */
        eintrag *rc = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "CUSA16074") && f->Quelle[0]) rc = f; }
        printf("INFO Lua-SM=%s\n", rc ? rc->Text : "-");
        pruefe(rc && rc->Jailbreak && rc->NurEinzeln && rc->Kat == 7 && rc->Quelle[0], "Lua-Spiel über ShadowMount: Jailbreak-Einstieg, nur einzeln, unter Jailbreak (1.0.7), Spieldatei-Regeln bleiben");
        pruefe(jb && strstr(jb, "Lua-Jailbreak") && w && strstr(w, "(CUSA16074)") && strstr(w, "unter „Jailbreak“"), "Konsole-Karte: Lua-Jailbreak erkannt, Warnung nennt das Spiel unter Jailbreak (1.0.7)");
        kern_waehle_komplett(K, false, false);
        pruefe(rc && !rc->Wahl, "vollständige Bereinigung hakt das Lua-Spiel (ShadowMount) nicht an");
        pruefe(yt && !yt->Wahl, "vollständige Bereinigung hakt YouTube/Y2JB nicht an");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        kern_sm_zuruecksetzen(K);   /* die vollständige Bereinigung hat bei ShadowMount-Spielen die Spieldatei dazugenommen */
    }
    /* Codex-Prüfung 36: Spiel-Abbild eines Lua-Spiels ohne Kachel */
    {
        eintrag *ab = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "CUSA17068")) ab = f; }
        printf("INFO Lua-Abbild=%s\n", ab ? ab->Text : "-");
        pruefe(ab && ab->Jailbreak && ab->NurEinzeln && ab->Kat == 7, "Spiel-Abbild eines Lua-Spiels ohne Kachel: Jailbreak-Einstieg, nur einzeln, unter Jailbreak (1.0.7)");
        kern_waehle_komplett(K, false, false);
        pruefe(ab && !ab->Wahl, "vollständige Bereinigung hakt das Lua-Spiel-Abbild nicht an");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        kern_sm_zuruecksetzen(K);
    }
    /* NEU 30.10.2026 (da_Chris86 06:58): ShadowMount-Spiel mit Spieldatei auf dem USB-Stick - die interne Kachel geht über "ganzen
     * Bereich" und die vollständige Bereinigung mit ("nur Kachel"), die Spieldatei auf dem Stick nie automatisch */
    {
        eintrag *vc = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "PPSA63530") && f->Quelle[0]) vc = f; }
        printf("INFO Stick-SM=%s\n", vc ? vc->Text : "-");
        pruefe(vc && vc->Ort == ORT_USB_LAUFWERK && !vc->NurEinzeln && vc->Kat == 1, "ShadowMount-Spiel mit Spieldatei auf dem USB-Stick: Kachel normal wählbar (nicht nur einzeln)");
        kern_waehle_komplett(K, false, false);
        bool stick_drin = false; if (vc) for (int j = 0; j < vc->Pfade.n; j++) if (strstr(vc->Pfade.e[j], "/mnt/usb0")) stick_drin = true;
        pruefe(vc && vc->Wahl && !stick_drin && strstr(vc->Text, "nur Kachel"), "vollständige Bereinigung: Kachel ja, Spieldatei auf dem Stick nicht (\"nur Kachel, Spiel bleibt\")");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        kern_sm_zuruecksetzen(K);
        int nst = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Ort == ORT_USB_LAUFWERK && !f->Quelle[0] && !f->Gesperrt) nst++; }
        int nst_einzeln = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Ort == ORT_USB_LAUFWERK && !f->Quelle[0] && !f->Gesperrt && f->NurEinzeln) nst_einzeln++; }
        pruefe(nst == nst_einzeln, "übrige Einträge auf dem USB-Stick bleiben nur einzeln wählbar");
        printf("INFO Stick-Einträge ohne Kachel: %d (nur einzeln: %d)\n", nst, nst_einzeln);
        /* NEU 30.10.2026 (da_Chris86 08:10): Spiel-Abbild ohne Kachel im Ordner homebrew auf dem Stick - Spiel unter "Spiele",
         * der Ordner wird aufgeklappt (nicht als Ganzes unter Jailbreak & Homebrew), die ELF daneben einzeln unter Bereich 6 */
        eintrag *ab = NULL, *ganz = NULL, *elf = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->Pfade.n; j++) {
                if (!strcmp(f->Pfade.e[j], "/mnt/usb0/homebrew/PPSA03530.exfat")) ab = f;
                if (!strcmp(f->Pfade.e[j], "/mnt/usb0/homebrew")) ganz = f;
                if (!strcmp(f->Pfade.e[j], "/mnt/usb0/homebrew/tool.elf")) elf = f; } }
        printf("INFO Stick-Abbild=%s\n", ab ? ab->Text : "-");
        pruefe(ab && ab->Kat == 1 && ab->Ort == ORT_USB_LAUFWERK && ab->NurEinzeln && strstr(ab->Text, "ohne Kachel"), "Spiel-Abbild ohne Kachel im Ordner homebrew auf dem Stick: unter Spiele, nur einzeln");
        pruefe(ganz == NULL, "Ordner homebrew auf dem Stick wird aufgeklappt, nicht als Ganzes angeboten");
        pruefe(elf && elf->Kat == 6, "ELF daneben einzeln unter Apps (Bereich 6, 1.0.7)");
        /* Backups: Abbild eines Einstiegs direkt im Ordner -> aufgeklappt, das Abbild selbst geschützt */
        eintrag *jk = NULL, *bg = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->Pfade.n; j++) {
                if (!strcmp(f->Pfade.e[j], "/user/data/homebrew/Backups/Jinki Resurrection - CUSA25179.exfat")) jk = f;
                if (!strcmp(f->Pfade.e[j], "/user/data/homebrew/Backups")) bg = f; } }
        pruefe(bg == NULL && jk && jk->Kat == 7 && jk->Jailbreak && jk->NurEinzeln, "Ordner mit Abbild eines Einstiegs direkt darin: aufgeklappt, Abbild geschützt (unter Jailbreak, nur einzeln, 1.0.7)");
    }
    /* Codex-Prüfung 37: gemeinsame Spieldatei einer Einstiegs- und einer normalen Kachel; Abbild im Unterordner */
    {
        eintrag *gm = NULL, *bk = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "gemeinsam.exfat")) gm = f; if (strstr(f->Text, "Archiv") && !f->Gesperrt) bk = f; }   /* 30.10.2026: Archiv statt Backups (siehe lauf_sony.sh) */
        printf("INFO gemeinsam=%s\nINFO Archiv=%s\n", gm ? gm->Text : "-", bk ? bk->Text : "-");
        pruefe(gm && gm->Jailbreak && gm->NurEinzeln && gm->Kat == 7, "gemeinsame Spieldatei (auch Kachel eines Lua-Spiels): Jailbreak-Einstieg, nur einzeln, unter Jailbreak (1.0.7)");
        if (gm) pruefe(!strcmp(kern_jb_weg_eintrag(gm), "Lua-Jailbreak"), "gemeinsame Spieldatei gehört zum Lua-Jailbreak (Kennung aus dem Namen)");
        if (!strcmp(fall, "jbordner")) {
            pruefe(bk != NULL, "Ordner Archiv (Abbild eine Ebene tiefer) wird als Ganzes angeboten");
            if (bk) {
                for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
                bk->Wahl = true;
                ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
                pruefe(e.Fehler >= 1 && log_zeile("SICHERHEITSSTOPP", "CUSA25179") >= 0, "Ordner mit Abbild eines Einstiegs: Sicherheitsstopp, nichts gelöscht");
                pruefe(da_w("/user/data/homebrew/Archiv/alt/Jinki Resurrection - CUSA25179.exfat") && da_w("/user/data/homebrew/Archiv/notiz.txt"), "Abbild und Ordner noch da");
            }
            printf("FEHLERZAHL %d\n", fehler);
            return fehler ? 1 : 0;
        }
    }
    if (!strcmp(fall, "selbstjb2")) {
        int f2 = kern_selbst_entfernen(K, false, false);
        printf("INFO Selbstentfernung2=%d\n", f2);
        pruefe(f2 >= 2 && log_zeile("BLEIBT", "/user/data/homebrew/PS5Cleanup") >= 0 && da_w("/user/data/homebrew/PS5Cleanup/mika.exfat"), "Selbstentfernung: Spieldatei ohne Kennung eines Lua-Spiels im eigenen Ordner bleibt");
        pruefe(log_zeile("BLEIBT", "/user/app/PSCL00001") >= 0 && log_zeile("Kachel PSCL00001", "(über Sony)") < 0 && da_w("/user/app/PSCL00001/Raspberry - CUSA16074.exfat"), "Selbstentfernung: eigener App-Ordner mit Abbild eines Einstiegs - nie über Sony, bleibt");
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (!strcmp(fall, "selbstjb")) {
        int f2 = kern_selbst_entfernen(K, false, false);
        printf("INFO Selbstentfernung=%d\n", f2);
        pruefe(f2 >= 1 && log_zeile("BLEIBT", "Lua-Jailbreak") >= 0, "Selbstentfernung: Ordner mit Lua-Spiel-Abbild bleibt, mit Grund (kein \"ganz entfernt\")");
        pruefe(da_w("/user/data/homebrew/PS5Cleanup/Fuyu Kiss - CUSA29745.exfat"), "Selbstentfernung: Lua-Spiel-Abbild im Ordner von PS5 Cleanup ist noch da");
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    const char *mitbild = smmit->Quelle, *ohnebild = smohne->Quelle;
    /* Auswahl: Spiel (+ Update), Tool, SM mit Spieldatei (Spieldatei vorne, wie kern_setze_sm_spieldateien), SM nur Kachel, Launcher */
    spiel->Wahl = tool->Wahl = smmit->Wahl = smohne->Wahl = true;
    eintrag *schloss = NULL, *geschuetzt = NULL;
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "PPSA64444")) schloss = f; if (strstr(f->Text, "PPSA65555") && ist_teil(f, "Spiel")) geschuetzt = f; }
    printf("INFO schloss=%s\nINFO geschuetzt=%s\n", schloss ? schloss->Text : "-", geschuetzt ? geschuetzt->Text : "-");
    if (!strcmp(fall, "nie") || !strcmp(fall, "ok") || !strcmp(fall, "sim")) { fake->Wahl = true; if (schloss) schloss->Wahl = true; if (geschuetzt) geschuetzt->Wahl = true; }
    if (!strcmp(fall, "ablehnen") && schloss) schloss->Wahl = true;   /* NEU 1.0.6: leere Kachel - Sony lehnt ab -> "Entfernung unvollständig" */
    if (!strcmp(fall, "langsam")) { tool->Wahl = smmit->Wahl = smohne->Wahl = false; }
    if (!strcmp(fall, "halb") || !strcmp(fall, "angenommen") || !strcmp(fall, "veraendert")
        || !strcmp(fall, "angenommen_merkmal") || !strcmp(fall, "veraendert_merkmal") || !strcmp(fall, "nur_wort")) { for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false; tool->Wahl = true; }   /* NEU 1.0.10: nur das Tool */   /* NEU 1.1: auch angenommen/veraendert */
    if (!strncmp(fall, "update", 6)) {   /* NEU 1.1: nur das Update des Spiels PPSA61111 - das Spiel bleibt */
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (ist_teil(f, "Update") && f->Gruppe && spiel && spiel->Gruppe && !strcmp(f->Gruppe, spiel->Gruppe)) f->Wahl = true; }
    }
    if (!strcmp(fall, "sm_dlc")) {   /* NEU 1.5 (Rückmeldung Muxi 04.12.2026): Update/Zusatzinhalt eines ShadowMount-Spiels gehören zu seiner Kachel */
        int rest = 0, gegen = 0;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            if (strstr(f->Text, "PPSA62222") && (strstr(f->Text, "Zusatzinhalt") || strstr(f->Text, "Update ohne Spiel")) && !(smmit && f->ToolKachel == smmit)) rest++;   /* 1.7: Teil der Kachel (M.2) ist kein Rest */
            if (strstr(f->Text, "Zusatzinhalt: ") && strstr(f->Text, "PPSA69999")) gegen++; }
        bool drin = smmit && sl_enthaelt(&smmit->PfadeBasis, "/user/addcont/PPSA62222") && sl_enthaelt(&smmit->PfadeBasis, "/user/patch/PPSA62222")
                    && sl_enthaelt(&smmit->PfadeBasis, "/user/appmeta/addcont/PPSA62222");
        pruefe(rest == 0 && drin, a_fmt(A0, "ShadowMount-Spiel: Update, Zusatzinhalt und Infos im Eintrag der Kachel, nicht als Rest (Reste mit PPSA62222: %d)", rest));
        pruefe(gegen == 1, "Gegenprobe: Zusatzinhalt ohne Spiel (PPSA69999) bleibt ein Rest");
        /* Codex-Prüfung 600: Zusatzinhalt auf der M.2 bleibt beim Spiel, aber nicht an der internen Kachel (M.2 behalten); die Kachel sagt ehrlich,
         * dass Update und Zusatzinhalte danach weg sind (nicht "kommt wieder") */
        pruefe(smmit && !sl_enthaelt(&smmit->PfadeBasis, "/mnt/ext1/user/addcont/PPSA62222"), "Zusatzinhalt auf der M.2: nicht an der internen Kachel (kein Rest, bleibt bei M.2 behalten)");
        {   /* NEU 1.7 (Punkt 4): der Zusatzinhalt auf der M.2 steht als eigener Eintrag im Block der Kachel (auf der M.2, nur mit dem Spiel) */
            eintrag *m2 = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (sl_enthaelt(&f->PfadeBasis, "/mnt/ext1/user/addcont/PPSA62222")) m2 = f; }
            pruefe(m2 && m2->ToolKachel == smmit && m2->Ort == ORT_M2 && m2->MitApp == 2, a_fmt(A0, "Zusatzinhalt auf der M.2: eigener Eintrag im Block der Kachel (%s)", m2 ? m2->Text : "-")); }
        pruefe(smmit && smmit->Art == ART_SM_KACHEL && kern_ampel(smmit) == AMPEL_ROT && strstr(kern_folge(smmit), "endgültig weg") && strstr(kern_art_info(A0, smmit), "Zusatzinhalten"),
               a_fmt(A0, "Kachel mit Zusatzinhalten: rot, \"%s\" statt \"kommt wieder\"", smmit ? kern_folge(smmit) : "-"));
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
    }
    if (!strcmp(fall, "sm_dlc_reste")) {   /* NEU 1.5 (Codex-Prüfung 602, P2): ShadowMount-Kachel samt Zusatzinhalt, Sony führt die Kachel nicht */
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        if (smmit) smmit->Wahl = true;
    }
    if (!strcmp(fall, "spiel_update_schutz")) {   /* NEU 1.5 (Codex-Prüfung 599 P3): Spiel PPSA61111 und sein Update, im Update liegt Geschütztes */
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Gruppe && spiel && spiel->Gruppe && !strcmp(f->Gruppe, spiel->Gruppe)) f->Wahl = true; }
    }
    eintrag *startrest = NULL; int startreste = 0;   /* NEU 1.1 (da_Chris86 15.11.2026): Startordner in /system_ex/app */
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "Startordner von")) { startreste++; startrest = f; } }
    if (!strncmp(fall, "startordner", 11)) {
        printf("INFO Startordner-Reste: %d (%s)\n", startreste, startrest ? startrest->Text : "-");
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        if ((!strcmp(fall, "startordner_rest") || !strcmp(fall, "startordner_wieder") || !strcmp(fall, "startordner_unklar")) && startrest) startrest->Wahl = true;
        if (!strcmp(fall, "startordner_kachel")) tool->Wahl = true;
    }
    /* NEU 1.8 (da_Chris86 10.12.2026, #1498 und #1277): PS4-Spiel mit Kachel, dessen Spielordner leer ist (Spieldaten von Kraken Mount oder
     * ps4mount eingebunden, gerade nicht eingehängt). Sony nimmt den Auftrag an und trägt die Kachel aus, lässt den leeren Ordner aber
     * stehen. Bis 1.7: 5 Minuten warten, dann TEILWEISE ("Sony löscht noch"). Jetzt: nach kurzer Zeit selbst weiter - Ordner und Update weg. */
    /* NEU 1.9 (Prüfung 657, fehlende Tests zum leeren Spielordner aus 1.8): Zusatzinhalt, den Sony austrägt; Gegenprobe "danach nicht mehr
     * leer"; Simulation */
    if (!strcmp(fall, "leer_zusatz") || !strcmp(fall, "leer_voll") || !strcmp(fall, "leer_sim")) {
        eintrag *ps4 = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "CUSA29510") && f->KachelId && ist_teil(f, "Spiel")) ps4 = f; }
        pruefe(ps4 != NULL, a_fmt(A0, "%s: PS4-Spiel mit leerem Ordner gefunden", fall));
        if (!ps4) { printf("FEHLERZAHL %d\n", fehler); return 1; }
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = strstr(f->Text, "CUSA29510") != NULL && !f->Gesperrt; }
        kern_abhaengige_mitnehmen(K);
        double t0 = uhr();
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        double dauer = uhr() - t0;
        printf("ERG %s Fehler=%d Teilweise=%d Unveraendert=%d Dauer=%.1f s\n", fall, e.Fehler, e.Teilweise, e.Unveraendert, dauer);
        const char *dlc = "/user/addcont/CUSA29510/CUSA29510DLC00001";
        if (!strcmp(fall, "leer_zusatz")) {
            pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0, "leer + Sony trägt den Zusatzinhalt aus: alles gelöscht, nichts teilweise");
            pruefe(!da_w("/user/app/CUSA29510") && !da_w("/user/patch/CUSA29510") && !da_w(dlc), "leerer Spielordner, Update und Zusatzinhalt sind weg");
            pruefe(log_zeile("CUSA29510", "leeren Spielordner aber stehen lassen") >= 0, "Protokoll nennt den stehen gelassenen leeren Ordner");
        } else if (!strcmp(fall, "leer_voll")) {
            pruefe(da_w("/user/app/CUSA29510/nachgelegt.bin"), "Gegenprobe: nach dem Auftrag nicht mehr leer - PS5 Cleanup löscht im Spielordner nichts selbst");
            pruefe(log_zeile("leeren Spielordner aber stehen lassen", NULL) < 0, "Gegenprobe: keine Meldung \"leeren Spielordner stehen lassen\"");
            pruefe(e.Teilweise + e.Unveraendert >= 1, "Gegenprobe: das Spiel zählt nicht als ganz gelöscht");
            pruefe(dauer >= 2.5, "Gegenprobe: bis zum Ende der Wartezeit gewartet (im Test 3 s)");
        } else {
            pruefe(da_w("/user/app/CUSA29510") && da_w("/user/patch/CUSA29510/sce_sys/param.sfo") && da_w(dlc), "Simulation: leerer Spielordner, Update und Zusatzinhalt bleiben");
            pruefe(log_zeile("leeren Spielordner aber stehen lassen", NULL) < 0, "Simulation: keine Meldung über einen stehen gelassenen Ordner");
            pruefe(dauer < 10, "Simulation: kein Warten auf Sony");
        }
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    /* NEU 1.9 (Prüfung 657 B2): Kachel ohne App-Ordner - zwischen Nachschauen und Löschen taucht ein leerer /user/app/<ID> auf */
    if (!strcmp(fall, "leer_kachel")) {
        eintrag *sl = mit_id("PPSA64444");
        pruefe(sl != NULL, "leere Kachel PPSA64444 (ohne App-Ordner) gefunden");
        if (!sl) { printf("FEHLERZAHL %d\n", fehler); return 1; }
        mkdir(VERB(A0, H, "/w/user/app/PPSA64444"), 0755);
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        sl->Wahl = true;
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        printf("ERG leer_kachel Fehler=%d Teilweise=%d Unveraendert=%d\n", e.Fehler, e.Teilweise, e.Unveraendert);
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0, "Kachel ohne App-Ordner, leerer Ordner tauchte auf: nichts teilweise, kein Fehler");
        pruefe(log_zeile("PPSA64444", "(Kachel über Sony entfernt)") >= 0, "Kachel über Sony entfernt");
        pruefe(log_zeile("PPSA64444", "leeren Spielordner aber stehen lassen") >= 0, "Protokoll nennt den leeren Ordner, den Sony stehen ließ");
        pruefe(!da_w("/system_data/priv/appmeta/PPSA64444"), "die eigenen Pfade der Kachel sind weg");
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (!strcmp(fall, "leer")) {
        eintrag *ps4 = NULL; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, "CUSA29510") && f->KachelId && ist_teil(f, "Spiel")) ps4 = f; }
        printf("INFO leer=%s\n", ps4 ? ps4->Text : "-");
        pruefe(ps4 && !strcmp(ps4->KachelOrdner, "/user/app/CUSA29510"), "PS4-Spiel mit leerem Ordner hat eine Kachel für Sony");
        if (!ps4) { printf("FEHLERZAHL %d\n", fehler); return 1; }
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = strstr(f->Text, "CUSA29510") != NULL && !f->Gesperrt; }
        kern_abhaengige_mitnehmen(K);
        double t0 = uhr();
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        double dauer = uhr() - t0;
        printf("ERG Fehler=%d Teilweise=%d Unveraendert=%d Dauer=%.1f s\n", e.Fehler, e.Teilweise, e.Unveraendert, dauer);
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 1, "leerer Spielordner: nichts TEILWEISE, kein Fehler; nur der Zusatzinhalt bleibt (Sony lehnt sein Austragen ab)");
        pruefe(da_w("/user/addcont/CUSA29510/CUSA29510DLC00001") && log_zeile("unverändert", "Zusatzinhalt") >= 0, "Zusatzinhalt: erst über Sony - lehnt Sony ab, bleibt er (Prüfung 656 B3)");
        pruefe(log_zeile("CUSA29510", "leeren Spielordner aber stehen lassen") >= 0, "Protokoll sagt: Sony hat die Kachel ausgetragen, den leeren Ordner aber stehen lassen");
        pruefe(log_zeile("5 Minuten", NULL) < 0, "kein \"5 Minuten\" mehr");
        pruefe(!da_w("/user/app/CUSA29510") && !da_w("/user/patch/CUSA29510"), "leerer Spielordner und Update sind weg");
        pruefe(dauer >= 19 && dauer < 60, "mit dem echten Wert (300): nach 20 s weiter statt 5 Minuten (Prüfung 656 B1); danach wartet das Update, bis es ruhig ist");
        printf("FEHLERZAHL %d\n", fehler);
        return fehler ? 1 : 0;
    }
    if (!strcmp(fall, "ohneapp_teil")) {   /* NEU 2.1 (Prüfung 805 Nr. 1): der App-Ordner eines Spiels ist inzwischen weg, sein Update ist gesperrt - Sony nähme es mit, also kein Auftrag (nur nicht gewählt gibt es nicht: das Löschen nimmt es selbst mit) */
        eintrag *sp = NULL, *up = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false; if (strstr(f->Text, "PPSA61111") && f->KachelId && ist_teil(f, "Spiel")) sp = f; else if (f->PfadeBasis.n && !strcmp(f->PfadeBasis.e[0], "/user/patch/PPSA61111")) up = f; }
        pruefe(sp && up, "Spiel PPSA61111 mit Update gefunden"); if (!sp || !up) { printf("FEHLERZAHL %d\n", fehler); return 1; }
        sp->Wahl = true; up->Gesperrt = true; if (system(VERB(A0, "rm -rf '", H, "/w/user/app/PPSA61111'")) != 0) pruefe(false, "Testaufbau: App-Ordner entfernen");
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        pruefe(log_zeile("App-Ordner inzwischen weg", "PPSA61111") < 0 && da_w("/user/patch/PPSA61111"), a_fmt(A0, "Update gesperrt: Sony bekommt keinen Auftrag, das Update bleibt (Teilweise=%d, Unveraendert=%d)", e.Teilweise, e.Unveraendert));
        /* Gegenprobe: das Update ist frei - jetzt geht die Kachel wie eine ohne Dateien über Sony */
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        up->Gesperrt = false; sp->Wahl = up->Wahl = true; e = kern_fuehre_loeschung(K, nein, NULL);
        pruefe(log_zeile("App-Ordner inzwischen weg", "PPSA61111") >= 0 && !da_w("/user/patch/PPSA61111"), a_fmt(A0, "Gegenprobe, Update frei: über Sony, beides weg (Teilweise=%d, Unveraendert=%d)", e.Teilweise, e.Unveraendert));
        printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
    }
    if (!strcmp(fall, "ohneapp_laufwerk")) {   /* NEU 2.1 (Prüfung 819 P2-1): das Laufwerk mit dem Spiel ist beim Löschen nicht mehr da - Sony bekommt keinen Auftrag, nichts gilt als gelöscht */
        eintrag *sp = NULL, *up = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = false; if (strstr(f->Text, "PPSA61111") && f->KachelId && ist_teil(f, "Spiel")) sp = f; else if (f->PfadeBasis.n && !strcmp(f->PfadeBasis.e[0], "/user/patch/PPSA61111")) up = f; }
        pruefe(sp && up, "Spiel PPSA61111 mit Update gefunden"); if (!sp || !up) { printf("FEHLERZAHL %d\n", fehler); return 1; }
        sp->KachelOrdner = "/mnt/ext7/user/app/PPSA61111"; sliste ps = {0}, pu = {0}; sl_add(A0, &ps, sp->KachelOrdner); sl_add(A0, &pu, "/mnt/ext7/user/patch/PPSA61111"); sp->Pfade = sp->PfadeBasis = ps; up->Pfade = up->PfadeBasis = pu; sp->Wahl = true;
        ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
        pruefe(log_zeile("App-Ordner inzwischen weg", "PPSA61111") < 0 && log_zeile("  gelöscht", "PPSA61111") < 0 && log_zeile("Kachel über Sony entfernt", NULL) < 0 && e.Unveraendert + e.Teilweise >= 1,
               a_fmt(A0, "Laufwerk abgezogen: kein Auftrag an Sony, nicht als gelöscht gemeldet (Teilweise=%d, Unveraendert=%d, Fehler=%d)", e.Teilweise, e.Unveraendert, e.Fehler));
        printf("FEHLERZAHL %d\n", fehler); return fehler ? 1 : 0;
    }
    if (!strcmp(fall, "ohneapp")) {   /* NEU 1.1: der App-Ordner des Tools ist nach der Suche verschwunden (z. B. Sony hat ihn inzwischen entfernt) */
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        tool->Wahl = true;
        if (system(VERB(A0, "rm -rf '", H, "/w/user/app/TOOL61111'")) != 0) pruefe(false, "Testaufbau: App-Ordner entfernen");
    }
    if (td) td->Wahl = tool->Wahl;   /* NEU 1.0.7: Kachel und Daten angehakt */
    if (!strcmp(fall, "einbindung")) { zugriff_einbindung = einbindung_unklar; if (te) te->Wahl = true; }   /* dazu die ELF auf dem Stick */
    if (!strcmp(fall, "eigenes") || !strcmp(fall, "fremd")) {
        EINB_Q = !strcmp(fall, "eigenes") ? "/data/homebrew/SM Ohne - PPSA63333.exfat/" : "/mnt/ext1/homebrew/Anderes Spiel - PPSA99999";
        zugriff_einbindung = einbindung_ordner;
    }
    { sliste p = {0}; sl_add(A0, &p, mitbild); sl_add_alle(A0, &p, &smmit->PfadeBasis); smmit->Pfade = p; }
    kern_abhaengige_mitnehmen(K);
    K->RM_ERFASSEN = true; K->RM_FEHLER_N = 0;   /* NEU 1.0.7: Fehler-Kürzel für die QR-Rückmeldung wie im Ablauf erfassen */
    if (!strcmp(fall, "sysex_zu")) zugriff_system_ex_oeffnen = sysex_zu;   /* F-144 */
    ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
    K->RM_ERFASSEN = false;
    zugriff_einbindung = NULL; zugriff_system_ex_oeffnen = NULL;
    printf("ERG Fehler=%d Teilweise=%d Unveraendert=%d SONY=%d GEISTER=%s\n", e.Fehler, e.Teilweise, e.Unveraendert, K->SONY, sl_join(A0, &K->GEISTER, " | "));
    if (!strcmp(fall, "ohne")) {
        pruefe(!K->SONY, "ohne Sony-Dienst: K->SONY aus");
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && K->GEISTER.n == 0, "ohne Sony-Dienst: keine Fehler, nichts teilweise");
        pruefe(log_zeile("über Sony", NULL) < 0 && log_zeile("TEILWEISE", NULL) < 0, "ohne Sony-Dienst: Protokoll wie bisher (kein Sony, kein TEILWEISE)");
        pruefe(!da_w("/user/app/PPSA61111") && !da_w("/user/app/TOOL61111") && !da_w(mitbild) && da_w(ohnebild), "ohne Sony-Dienst: Dateien wie bisher gelöscht, Spieldatei bei \"nur Kachel\" bleibt");
        pruefe(!da_w("/user/data/Testtool"), "ohne Sony-Dienst: Tool-Kachel weg, ihre Daten auch");
    } else if (!strcmp(fall, "ok") || !strcmp(fall, "sim")) {
        pruefe(K->SONY, "Sony-Dienst erkannt");
        /* 1.0.7: statt Sicherheitsstopp (Fehler) bleibt die App ganz - sie hat eine Kachel, die nicht über Sony gehen kann */
        pruefe(e.Fehler == 0 && e.Unveraendert == 1 && log_zeile("unverändert", "PPSA65555") >= 0 && log_zeile("PPSA65555", "(Kachel über Sony entfernt)") < 0
               && da_w("/user/app/PPSA65555") && da_w("/user/appmeta/PPSA65555"),
               "App-Ordner mit Geschütztem: Sony wird NICHT beauftragt, die App bleibt vollständig erhalten (Codex 32, 1.0.7: keine Geisterkachel)");
        /* NEU 1.5 (Rückmeldung #751): der Grund nennt den Pfad und was darin geschützt ist - bis 1.4 nur der allgemeine Satz */
        pruefe(log_zeile("hier nicht zu: /user/app/PPSA65555 enthält Geschütztes oder nicht Lesbares (", "NPXS20001") >= 0,
               "#751: Protokoll nennt Pfad und Fund, warum Sonys Deinstallation nicht zugelassen wurde");
        /* NEU 1.0.6 (da_Chris86 29.10.2026 21:25): keine neuen Geisterkacheln - Launcher und leere Kachel (ohne App-Ordner) über Sony */
        pruefe(e.Teilweise == 0 && K->GEISTER.n == 0, "keine Kachel bleibt im Menü (keine Geisterkacheln)");
        pruefe(log_zeile("FAKE00000", "(Kachel über Sony entfernt)") >= 0, "Homebrew Launcher FAKE00000: über Sony entfernt");
        pruefe(log_zeile("PPSA64444", "(Kachel über Sony entfernt)") >= 0, "leere Kachel (Schloss) ohne App-Ordner: über Sony mit der Kennung entfernt");
        /* NEU 03.11.2026 (da_Chris86 17:50, PS5-Test: 9 leere Einhängeordner blieben): Kachel über Sony weg -> leerer Einhängeordner auch bei "nur Kachel" */
        if (!strcmp(fall, "ok")) {
            pruefe(!da_w("/system_ex/app/PPSA63333") && da_w(ohnebild), "nur Kachel über Sony: leerer Einhängeordner weg, Spieldatei bleibt");
            pruefe(!da_w("/system_ex/app/PPSA62222"), "Spiel + Kachel: leerer Einhängeordner weg");
        } else pruefe(da_w("/system_ex/app/PPSA63333"), "Simulation: Einhängeordner bleibt");
        pruefe(log_zeile("PPSA61111", "(Kachel über Sony entfernt)") >= 0, "Spiel: über Sony entfernt");
        pruefe(log_zeile("TOOL61111", "(Kachel über Sony entfernt)") >= 0, "Tool-Kachel: über Sony entfernt");
        pruefe(log_zeile("Testtool", sim ? "würde gelöscht" : "gelöscht") >= 0 && log_zeile("die Kachel bleibt", NULL) < 0 && (sim ? da_w("/user/data/Testtool") : !da_w("/user/data/Testtool")),
               "Daten des Tools: mit der Kachel gelöscht (1.0.7)");
        pruefe(log_zeile("PPSA62222", "(Kachel über Sony entfernt)") >= 0 && log_zeile("PPSA63333", "(Kachel über Sony entfernt)") >= 0, "beide ShadowMount-Kacheln über Sony entfernt");
        pruefe(log_zeile("Update", sim ? "würde gelöscht" : "gelöscht") >= 0, "Update des Spiels ist mit weg");

        if (sim) {
            const sliste *bu = zugriff_sim_buch(z);
            int b1 = buch_zeile(bu, mitbild), u1 = buch_zeile(bu, "SITE UNINSTALL /user/app/PPSA62222");
            pruefe(u1 >= 0 && b1 > u1, "Spiel + Kachel: erst die Kachel über Sony, dann die Spieldatei (Reihenfolge im Buch, da_Chris86 01.11.2026)");
            pruefe(buch_zeile(bu, ohnebild) < 0 && buch_zeile(bu, "SITE UNINSTALL /user/app/PPSA63333") >= 0, "nur Kachel: Spieldatei unangetastet, Kachel über Sony");
            pruefe(buch_zeile(bu, "SITE UNINSTALL /user/app/FAKE00000") >= 0 && buch_zeile(bu, "SITE UNINSTALL /user/app/PPSA64444") >= 0, "Launcher und leere Kachel werden Sony übergeben");
            pruefe(buch_zeile(bu, "SITE UNINSTALL /user/app/PPSA65555") < 0, "Ordner mit Geschütztem wird Sony nie übergeben (Codex 32)");
            pruefe(da_w("/user/app/PPSA61111") && da_w(mitbild), "Simulation: auf der Platte ist nichts verändert");
        } else {
            pruefe(!da_w("/user/app/PPSA61111") && !da_w("/user/appmeta/PPSA61111") && !da_w("/user/patch/PPSA61111"), "Spiel samt Kachel-Infos und Update weg");
            pruefe(!da_w(mitbild) && da_w(ohnebild), "Spieldatei nur bei \"Spiel + Kachel\" gelöscht, bei \"nur Kachel\" bleibt sie");
            pruefe(!da_w("/user/app/FAKE00000") && !da_w("/system_data/priv/appmeta/PPSA64444"), "Launcher und leere Kachel: Dateien weg (nach Sony)");
            /* eigene Kachel über Sony */
            int f2 = kern_selbst_entfernen(K, false, false);
            pruefe(f2 == 0 && log_zeile("Kachel PSCL00001", "(über Sony)") >= 0 && !da_w("/user/app/PSCL00001"), "Selbstentfernung: eigene Kachel PSCL00001 über Sony");
        }
    } else if (!strcmp(fall, "sysex_zu")) {   /* F-144 (#4365, 02.01.2027): alles weg, nur der leere Ordner in /system_ex geht bis zum Neustart nicht - kein Fehler, nicht "teilweise" */
        pruefe(!da_w(mitbild) && !da_w("/user/app/PPSA62222") && log_zeile("PPSA62222", "(Kachel über Sony entfernt)") >= 0, "F-144: Spiel und Kachel sind weg");
        pruefe(da_w("/system_ex/app/PPSA62222") && log_zeile("bleibt      – leerer Einhängeordner", "nach einem Neustart") >= 0, "F-144: der leere Ordner steht mit Grund im Protokoll");
        pruefe(e.Teilweise == 0 && e.Fehler == 0 && e.Unveraendert == 0 && K->FEHLER_ZAHL == 0, "F-144: er zählt weder als Fehler noch als teilweise");
    } else if (!strcmp(fall, "ablehnen")) {
        /* NEU 1.0.7 (da_Chris86 31.10.2026 23:32): Sony lehnt ab -> keine Geisterkachel: nichts wird gelöscht - seit 01.11.2026 auch bei
         * "Spiel + Kachel" (ShadowMount): erst die Kachel über Sony, die Spieldatei zuletzt - lehnt Sony ab, bleibt auch die Spieldatei. */
        pruefe(K->SONY && e.Fehler == 0, "Sony-Dienst da, keine Fehler");
        {   /* NEU 1.0.7 (Codex-Prüfung 69): Sonys Ablehnung landet als Kürzel in der QR-Rückmeldung - ohne Namen, Kennung oder Pfad */
            bool sauber = K->RM_FEHLER_N >= 1;
            for (int i = 0; i < K->RM_FEHLER_N; i++) {
                printf("     QR-Fehler %d: %s\n", i + 1, K->RM_FEHLER[i]);
                if (strncmp(K->RM_FEHLER[i], "sony.", 5) || !strstr(K->RM_FEHLER[i], ".0x80990001") || strchr(K->RM_FEHLER[i], '/') || strstr(K->RM_FEHLER[i], "PPSA")) sauber = false;
            }
            pruefe(sauber && K->RM_FEHLER_N <= 5, "QR-Rückmeldung: Sonys Ablehnung als \"sony.<art>.<ort>.0x80990001\" (höchstens 5, keine Kennung, kein Pfad)");
        }
        pruefe(e.Unveraendert == 7 && e.Teilweise == 0 && K->GEISTER.n == 0,
               "Sony lehnt ab: Spiel, sein Update, Tool, Daten des Tools, \"Spiel + Kachel\", \"nur Kachel\" und leere Kachel unverändert - nichts teilweise, keine Geisterkachel");
        pruefe(log_zeile("die Kachel bleibt – darum bleiben auch ihre Daten", NULL) >= 0 && da_w("/user/data/Testtool/einstellungen.json"),
               "Daten des Tools: die Kachel bleibt -> die Daten bleiben auch (1.0.7, PS5-Test 01.11.2026)");
        pruefe(log_zeile("unverändert", "PPSA64444") >= 0 && da_w("/system_data/priv/appmeta/PPSA64444"), "leere Kachel ohne App-Ordner: Sony lehnt ab -> nichts gelöscht");
        pruefe(log_zeile("unverändert", "PPSA61111") >= 0 && log_zeile("unverändert", "Update") >= 0 && log_zeile("gelöscht: /user/app/PPSA61111", NULL) < 0,
               "Spiel: unverändert mit Grund, sein Update bleibt auch");
        pruefe(da_w("/user/app/PPSA61111") && da_w("/user/appmeta/PPSA61111") && da_w("/user/patch/PPSA61111") && da_w("/user/app/TOOL61111")
               && da_w("/user/app/PPSA63333") && da_w(ohnebild), "Spiel, Update, Tool und \"nur Kachel\": alle Dateien noch da");
        pruefe(da_w(mitbild) && da_w("/user/app/PPSA62222") && log_zeile("unverändert", "PPSA62222") >= 0 && log_zeile("TEILWEISE", "PPSA62222") < 0,
               "\"Spiel + Kachel\": Sony lehnt ab -> Spieldatei und Kachel samt App-Ordner bleiben (erst Kachel, dann Spieldatei - da_Chris86 01.11.2026)");
    } else if (!strcmp(fall, "halb")) {
        /* NEU 1.0.10 (PS5-Löschtest da_Chris86 12.11.2026, TabShifter): Sony lehnt ab, hat die App-Ordner aber schon entfernt - ehrlich melden */
        pruefe(log_zeile("TEILWEISE entfernt", "TOOL61111") >= 0 && log_zeile("die App bleibt vollständig erhalten", "TOOL61111") < 0 && log_zeile("ohne Inhalt", NULL) >= 0,
               "Sony lehnt ab, App-Ordner aber weg: \"TEILWEISE entfernt ... steht noch im Menü, ohne Inhalt\" statt \"bleibt vollständig erhalten\"");
        pruefe(!da_w("/user/app/TOOL61111") && da_w("/user/data/Testtool/einstellungen.json") && log_zeile("die Kachel bleibt – darum bleiben auch ihre Daten", NULL) >= 0,
               "die Daten des Tools bleiben (die Kachel steht noch in Sonys Liste)");
        /* NEU 1.1 (Bestandsaufnahme 14.11.2026): die Zeile sagte "TEILWEISE", gezählt und am Ende aufgeführt wurde das Tool aber als
         * "unverändert" - Überschrift und Schlusstext widersprachen der Zeile */
        bool tool_unv = false; for (int i = 0; i < K->UNVERAENDERT.n; i++) if (!strcmp(K->UNVERAENDERT.e[i], tool->Text)) tool_unv = true;
        pruefe(e.Teilweise == 1 && !tool_unv && K->GEISTER.n == 1,
               a_fmt(A0, "App-Ordner weg, Kachel bleibt: zählt als TEILWEISE (%d), nicht als unverändert, und steht bei den Kacheln, die im Menü bleiben (%d)", e.Teilweise, K->GEISTER.n));
        pruefe(log_zeile("Sony hat dabei die App-Ordner gelöscht", NULL) < 0 && log_zeile("TOOL61111", "die App-Ordner sind nicht mehr da") >= 0,
               "Grund ohne Vermutung, wer die App-Ordner gelöscht hat (sie können auch vorher schon weg gewesen sein)");
    } else if (!strcmp(fall, "angenommen") || !strcmp(fall, "angenommen_merkmal")) {   /* _merkmal: Codex-Prüfung 307 - Merkmal ohne das Wort im Text */
        /* NEU 1.1 (Schritt 5): Sony hat angenommen, die Kachel bleibt eingetragen - das sagt jetzt die Antwort selbst (ANTW_ANGENOMMEN),
         * bis 1.0.10 las der Kern das Wort "angenommen" aus dem Text */
        pruefe(e.Fehler == 0 && log_zeile("unverändert", "TOOL61111") >= 0 && log_zeile("TOOL61111", "Sony kann die App aber noch im Hintergrund entfernen") >= 0
               && log_zeile("TOOL61111", "die App bleibt vollständig erhalten") < 0,
               "Sony hat angenommen, Kachel noch eingetragen: Hinweis \"Sony kann die App noch im Hintergrund entfernen\", nicht \"bleibt vollständig erhalten\"");
        pruefe(da_w("/user/app/TOOL61111") && da_w("/user/data/Testtool/einstellungen.json"), "nichts selbst gelöscht");
    } else if (!strcmp(fall, "nur_wort")) {
        /* Codex-Prüfung 307: die Wörter "angenommen" und "bereits geändert:" im Text, aber KEIN Merkmal - dann zählt nur das Merkmal:
         * unverändert, "bleibt vollständig erhalten", kein Hinweis auf Sonys Hintergrund-Löschen, nicht TEILWEISE */
        bool tool_unv = false; for (int i = 0; i < K->UNVERAENDERT.n; i++) if (!strcmp(K->UNVERAENDERT.e[i], tool->Text)) tool_unv = true;
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && tool_unv && log_zeile("TOOL61111", "die App bleibt vollständig erhalten") >= 0
               && log_zeile("TOOL61111", "Sony kann die App aber noch im Hintergrund entfernen") < 0 && log_zeile("TEILWEISE entfernt", "TOOL61111") < 0,
               a_fmt(A0, "nur die Wörter im Text, kein Merkmal: unverändert, \"bleibt vollständig erhalten\" (Teilweise=%d, Unveraendert=%d)", e.Teilweise, e.Unveraendert));
        pruefe(da_w("/user/app/TOOL61111") && da_w("/user/data/Testtool/einstellungen.json"), "nichts selbst gelöscht");
    } else if (!strcmp(fall, "veraendert") || !strcmp(fall, "veraendert_merkmal")) {   /* _merkmal: Codex-Prüfung 307 - Merkmal ohne das Wort im Text */
        /* NEU 1.1 (Schritt 5): vor Sonys Ablehnung wurde schon etwas verändert (Einbindung gelöst) - ANTW_VERAENDERT -> TEILWEISE, nie "unverändert".
         * Bis 1.0.10 nur auf der PS5 erreichbar (der PC kannte die Antwort nicht) und am Text "bereits geändert:" erkannt */
        bool tool_unv = false; for (int i = 0; i < K->UNVERAENDERT.n; i++) if (!strcmp(K->UNVERAENDERT.e[i], tool->Text)) tool_unv = true;
        pruefe(e.Fehler == 0 && e.Teilweise == 1 && !tool_unv && log_zeile("TEILWEISE entfernt", "TOOL61111") >= 0
               && (strcmp(fall, "veraendert") || log_zeile("TOOL61111", "bereits geändert") >= 0),
               a_fmt(A0, "schon verändert, dann abgelehnt: TEILWEISE mit Grund, nicht unverändert (Teilweise=%d, Unveraendert=%d)", e.Teilweise, e.Unveraendert));
        pruefe(da_w("/user/app/TOOL61111") && da_w("/user/data/Testtool/einstellungen.json"), "nichts selbst gelöscht");
    } else if (!strcmp(fall, "update")) {
        /* NEU 1.1 (Vorbild ps5upload): das Update eines Spiels, das bleibt, geht über Sony - nicht nur seine Dateien */
        pruefe(e.Fehler == 0 && e.Unveraendert == 0 && e.Teilweise == 0 && log_zeile("gelöscht", "Update über Sony entfernt") >= 0,
               a_fmt(A0, "nur das Update gewählt: über Sony entfernt (Fehler=%d, Teilweise=%d, Unveraendert=%d)", e.Fehler, e.Teilweise, e.Unveraendert));
        pruefe(!da_w("/user/patch/PPSA61111") && da_w("/user/app/PPSA61111"), "Update-Ordner weg, das Spiel bleibt");
    } else if (!strcmp(fall, "update_ablehnen")) {
        pruefe(e.Unveraendert == 1 && log_zeile("unverändert", "Sony hat das Update nicht entfernt") >= 0 && da_w("/user/patch/PPSA61111"),
               "Sony lehnt das Update ab: unverändert mit Grund, die Dateien bleiben (kein Update ohne Dateien in Sonys Liste)");
    } else if (!strcmp(fall, "update_zwilling")) {   /* NEU 1.1 (Codex-Prüfung 323) */
        pruefe(log_zeile("Update über Sony entfernt", NULL) < 0 && !da_w("/user/patch/PPSA61111") && da_w("/user/app/PPSA61111") && da_w("/mnt/ext1/user/app/PPSA61111"),
               "zweite Kopie des Spiels auf der M.2: kein Sony-Auftrag (Sony kennt nur die Kennung) - das gewählte Update geht wie bisher, beide Spiele bleiben");
    } else if (!strcmp(fall, "update_schutz")) {   /* NEU 1.1 (Codex-Prüfung 323) */
        pruefe(log_zeile("Update über Sony entfernt", NULL) < 0 && da_w("/user/patch/PPSA61111/NPXS20001/x"),
               "geschützter Inhalt im Update: kein Sony-Auftrag, der geschützte Inhalt bleibt");
    } else if (!strcmp(fall, "sm_dlc_reste")) {   /* NEU 1.5 (Codex-Prüfung 602, P2) */
        /* die Kachel steht nicht bei Sony (Reste ohne Kachel) - der Zusatzinhalt muss vor dem eigenen Löschen aus Sonys Liste; lehnt Sony
         * das ab, bleibt alles (sonst ein Zusatzinhalt ohne Dateien in Sonys Liste) */
        pruefe(e.Unveraendert >= 1 && log_zeile("unverändert", "damit kein Zusatzinhalt ohne Dateien") >= 0 && da_w("/user/addcont/PPSA62222/DLC0000000000001/ac.pkg") && da_w(mitbild),
               a_fmt(A0, "Kachel ohne Sony-Eintrag, Sony lehnt das Austragen des Zusatzinhalts ab: alles bleibt, mit Grund (Unveraendert=%d)", e.Unveraendert));
    } else if (!strcmp(fall, "spiel_update_schutz")) {   /* NEU 1.5 (#751, Codex-Prüfung 599 P3) */
        pruefe(log_zeile("PPSA61111", "darum nicht über Sony: ") >= 0 && log_zeile("PPSA61111", "/user/patch/PPSA61111") >= 0 && da_w("/user/patch/PPSA61111/NPXS20001/x"),
               "Spiel + Update, im Update Geschütztes: der Grund nennt den Teil (Pfad), der geschützte Inhalt bleibt");
    } else if (!strcmp(fall, "startordner_rest")) {   /* NEU 1.1 (da_Chris86 15.11.2026 09:01) */
        pruefe(startreste == 1 && startrest && strstr(startrest->Text, "Launcher5 (LNCH00005)"), "Startordner ohne Kachel: als Rest angeboten (Launcher5), Spotify CUSA01780 (nur app.rif) nicht");
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0 && !da_w("/system_ex/app/LNCH00005") && da_w("/system_ex/app/CUSA01780/app.rif"),
               a_fmt(A0, "Startordner gelöscht, Spotify bleibt (Fehler=%d, Teilweise=%d, Unveraendert=%d)", e.Fehler, e.Teilweise, e.Unveraendert));
    } else if (!strcmp(fall, "startordner_wieder") || !strcmp(fall, "startordner_unklar")) {   /* Codex-Prüfung 328 */
        pruefe(startreste == 1 && e.Unveraendert == 1 && e.Fehler == 0 && da_w("/system_ex/app/LNCH00005/eboot.bin")
               && log_zeile("unverändert", !strcmp(fall, "startordner_wieder") ? "Sony führt die App wieder" : "ließ sich nicht prüfen") >= 0,
               !strcmp(fall, "startordner_wieder") ? "Sony führt die App inzwischen wieder: Startordner bleibt, unverändert mit Grund"
                                                   : "nicht prüfbar, ob Sony die App führt: Startordner bleibt, unverändert mit Grund");
    } else if (!strcmp(fall, "startordner_ohnedb")) {   /* Codex-Prüfung 327 */
        pruefe(startreste == 0 && da_w("/system_ex/app/LNCH00005/eboot.bin"), "Sonys Titel-Liste nicht gelesen: kein Startordner-Rest (nicht belegt, dass Sony die Kennung nicht mehr führt)");
    } else if (!strcmp(fall, "startordner_sony")) {   /* Codex-Prüfung 326 (1) */
        pruefe(startreste == 0 && da_w("/system_ex/app/LNCH00005/eboot.bin"), "Sony führt die Kennung noch (app.db): kein Startordner-Rest, nichts angefasst");
    } else if (!strcmp(fall, "startordner_mount")) {
        pruefe(startreste == 0 && da_w("/system_ex/app/LNCH00005/eboot.bin"), "eingehängter Ordner (wie ein Spiel von ShadowMount): kein Startordner-Rest, nichts angefasst");
    } else if (!strcmp(fall, "startordner_kachel")) {
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && !da_w("/user/app/TOOL61111") && !da_w("/system_ex/app/TOOL61111") && log_zeile("gelöscht", "Startordner") >= 0
               && da_w("/system_ex/app/CUSA01780/app.rif"),
               a_fmt(A0, "Kachel über Sony entfernt: ihr Startordner in /system_ex/app geht mit (Fehler=%d, Teilweise=%d)", e.Fehler, e.Teilweise));
    } else if (!strcmp(fall, "update_steuer")) {   /* NEU 1.1 (Codex-Prüfung 324) */
        pruefe(log_zeile("Update über Sony entfernt", NULL) < 0 && da_w("/user/patch/PPSA61111/reste\t/NPXS40106/x"),
               "Name mit Steuerzeichen im Update (vom Kern ungeprüft): kein Sony-Auftrag, der Inhalt bleibt");
    } else if (!strcmp(fall, "update_keins")) {
        pruefe(e.Fehler == 0 && !da_w("/user/patch/PPSA61111") && log_zeile("Update über Sony entfernt", NULL) < 0,
               "Spiel bei Sony nicht installiert: das Update ist nur ein Rest - die Dateien werden wie bisher gelöscht");
    } else if (!strcmp(fall, "ohneapp")) {
        /* NEU 1.1 (Bestandsaufnahme 14.11.2026): hier meldete die Zeile "TEILWEISE", gezählt wurde "unverändert" (Rückgabe nicht ausgewertet) */
        /* NEU 2.1 (F-106, Meldungen #2323 und #2959): die Kachel blieb dann leer im Menü stehen - jetzt geht sie den Weg einer Kachel ohne Dateien */
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0 && log_zeile("App-Ordner inzwischen weg", "TOOL61111") >= 0 && K->SONY == 1,
               a_fmt(A0, "App-Ordner vor dem Löschen verschwunden: die Kachel geht trotzdem, über Sony (Teilweise=%d, Unveraendert=%d)", e.Teilweise, e.Unveraendert));
        pruefe(log_zeile("TEILWEISE", "TOOL61111") < 0 && !da_w("/user/data/Testtool/einstellungen.json"),
               "nichts ist „teilweise“, die angehakten Daten des Tools gehen mit");
    } else if (!strcmp(fall, "einbindung")) {
        /* NEU 1.0.7 (PS5-Test 01.11.2026 20:14): Einbindung nicht feststellbar -> Kachel bleibt mit Grund, ihre Daten bleiben, der Rest geht normal */
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 3 && K->GEISTER.n == 0, "Einbindung unklar: Tool, seine Daten und seine ELF unverändert, sonst nichts, keine Geisterkachel");
        pruefe(da_w("/mnt/usb0/Testtool_v1.2.elf"), "ELF auf dem USB-Stick bleibt mit der Kachel");
        pruefe(log_zeile("unverändert", "TOOL61111") >= 0 && log_zeile("TOOL61111", "nicht feststellen") >= 0, "Tool-Kachel: unverändert mit Grund (Einbindung nicht feststellbar)");
        pruefe(log_zeile("die Kachel bleibt – darum bleiben auch ihre Daten", NULL) >= 0 && da_w("/user/app/TOOL61111") && da_w("/user/data/Testtool/einstellungen.json"),
               "Daten des Tools bleiben mit der Kachel - keine halbe Löschung");
        pruefe(log_zeile("PPSA61111", "(Kachel über Sony entfernt)") >= 0 && !da_w("/user/app/PPSA61111"), "andere Kacheln gehen normal über Sony");
    } else if (!strcmp(fall, "eigenes")) {
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 0 && K->GEISTER.n == 0, "Einbindung des eigenen Spielordners: nichts bleibt unverändert, keine Geisterkachel");
        pruefe(log_zeile("PPSA63333", "eigenen Spielordners") >= 0 && log_zeile("PPSA63333", "(Kachel über Sony entfernt)") >= 0, "Kachel PPSA63333: Einbindung wird gelöst, dann über Sony entfernt");
        pruefe(da_w(ohnebild), "nur Kachel: der Spielordner bzw. die Spieldatei bleibt");
    } else if (!strcmp(fall, "fremd")) {
        pruefe(e.Fehler == 0 && e.Teilweise == 0 && e.Unveraendert == 1 && log_zeile("unverändert", "PPSA63333") >= 0 && da_w("/user/app/PPSA63333"),
               "Einbindung eines fremden Ordners: Kachel bleibt unverändert, nichts gelöscht");
    } else if (!strcmp(fall, "langsam")) {
        pruefe(e.Teilweise == 2 && log_zeile("übrig:", "5 Minuten") >= 0 && log_zeile("übrig:", "Sony löscht das Spiel noch") >= 0 && da_w("/user/patch/PPSA61111"),
               "Sony nimmt an, wird aber nicht fertig: Spiel und sein Update TEILWEISE mit Grund, Update nicht selbst gelöscht (Codex 33)");
        pruefe(da_w("/user/app/PPSA61111"), "danach NICHT selbst weitergelöscht (kein Wettlauf mit Sony, Codex 32)");
    }
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
