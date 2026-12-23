/* PS5 Cleanup - Entscheidungen 26.10.2026 zur Sicherheitsprüfung (Punkte 6 und 7): Tests
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *
 *   test_m2 m2 <hier> [schutz]        M.2 und Browserspeicher wie 1.0.5 (Anforderungen 27.10.2026)
 *   test_m2 mehrfach <hier> [schutz]  Spieldatei auf der M.2, auf die zwei Kacheln zeigen -> gesperrt
 *   test_m2 m2weg <hier> [schutz]     M.2 nicht (richtig) erkannt -> Reste möglicher M.2-Spiele gesperrt
 * Der Testbaum liegt in <hier>/w (Kopie; bei "m2" und "m2weg" wird darin gelöscht).
 */
#include "../../kern/kern.h"
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>   /* NEU 1.9: rmdir */

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void melde_log(void *c, const char *t) { (void)c; (void)t; }
static bool nein(void *c) { (void)c; return false; }
static bool da(const char *p) { struct stat st; return lstat(p, &st) == 0; }
static kern *K; static arena *A0; static const char *W;

static void neu(bool schutz)
{
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
    volatile int fe = 0;
    VERSUCHE {
        if (schutz) { kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); }
        kern_suche_funde(K);
    } FANGE { printf("FAIL Suche: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    if (fe) { printf("FEHLERZAHL 1\n"); exit(0); }
}
static int zaehle(int kat, bool nurGewaehlt) { int n = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if ((kat == 0 || f->Kat == kat) && (!nurGewaehlt || f->Wahl)) n++; } return n; }
/* 1.0.6: statt Bereich 7 der Ort - Einträge mit Daten auf der M.2 (ohne ShadowMount-Kacheln) */
static int zaehle_m2(bool nurGewaehlt) { int n = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Ort == ORT_M2 && !f->Quelle[0] && (!nurGewaehlt || f->Wahl)) n++; } return n; }
static eintrag *finde(const char *teil) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (strstr(f->Text, teil)) return f; } return NULL; }
/* 27.10.2026: Text muss so ANFANGEN - der Kachel-Text "vermutlich verschoben nach /mnt/ext1/homebrew/<Datei>" enthaelt den Dateinamen auch */
static eintrag *finde_anfang(const char *anf) { size_t n = strlen(anf); for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (!strncmp(f->Text, anf, n)) return f; } return NULL; }
static bool hat_pfad(const eintrag *f, const char *p) { for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], p)) return true; return false; }
static void vs_fertig(void *c, eintrag *e) { (void)c; (void)e; }
static void alle_ab(void) { for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false; kern_sm_zuruecksetzen(K); }

/* Inhalt eines Ordners (rekursiv) als Zeilen "Pfad Größe" - für "vorher = nachher" */
static void baum(const char *wurzel, const char *rel, sliste *l)
{
    const char *p = VERB(A0, wurzel, rel);
    DIR *d = opendir(p); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *r = VERB(A0, rel, "/", e->d_name);
        struct stat st; if (lstat(VERB(A0, wurzel, r), &st) != 0) continue;
        sl_add(A0, l, a_fmt(A0, "%s %lld", r, S_ISDIR(st.st_mode) ? 0LL : (long long)st.st_size));
        if (S_ISDIR(st.st_mode)) baum(wurzel, r, l);
    }
    closedir(d);
}
static int vgl(const void *x, const void *y) { return strcmp(*(const char *const *)x, *(const char *const *)y); }
static const char *baum_text(const char *ordner) { sliste l = {0}; baum(VERB(A0, W, ordner), "", &l); if (l.n > 1) qsort(l.e, (size_t)l.n, sizeof(char *), vgl); return sl_join(A0, &l, "\n"); }

/* Bedienablauf "vollständige Bereinigung": merkt sich die Fragen, bricht bei der Texteingabe ab */
static sliste titel; static const char *erster_text, *m2_text;   /* m2_text NEU 1.9: Text der Frage "M.2 auch leeren?" */
static bool fw(void *c, const char *text, const char *t, const char *s, const char *g) { (void)c; (void)s; (void)g; if (!erster_text) erster_text = a_kopie(A0, text); if (!strcmp(t, "M.2-SSD")) m2_text = a_kopie(A0, text); sl_add(A0, &titel, a_kopie(A0, t)); return true; }
static const char *ft(void *c, const char *text, const char *t) { (void)c; (void)text; sl_add(A0, &titel, a_kopie(A0, t)); return NULL; }

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "Aufruf: test_m2 m2|mehrfach|m2weg <hier> [schutz]\n"); return 2; }
    const char *art = argv[1]; bool schutz = argc >= 4 && !strcmp(argv[3], "schutz");
    A0 = arena_neu(); W = VERB(A0, argv[2], "/w");
    printf("== %s %s\n", art, schutz ? "mit Selbstschutz" : "ohne Selbstschutz (wie 1.0.5)");
    if (!strcmp(art, "m2")) {
        /* Anforderungen 27.10.2026: M.2, Browserspeicher und ShadowMount-Spiele auf der M.2 wieder wie 1.0.5 -
         * mit und ohne Selbstschutz gleich (die Entscheidungen vom 26.10.2026, U18-U20, sind ersetzt). */
        neu(schutz);
        int n7 = zaehle_m2(false), e7 = 0, g7 = 0;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Ort == ORT_M2 && !f->Quelle[0]) { if (f->NurEinzeln) e7++; if (f->Gesperrt) g7++; } }
        eintrag *br = finde("Browserspeicher");
        printf("INFO M.2-Einträge %d (davon gesperrt %d), Browserspeicher %s\n", n7, g7, br ? br->Text : "-");
        pruefe(n7 > 2 && br != NULL, "Testbaum: M.2-Einträge und Browserspeicher vorhanden");
        /* da_Chris86 29.10.2026: der Browserspeicher ist ein Jailbreak-Einstieg (offline gespeicherter WebKit-Jailbreak) - nur einzeln */
        pruefe(e7 == 0 && br && br->NurEinzeln && br->Jailbreak, "nichts auf der M.2 ist \"nur einzeln\"; der Browserspeicher ist Jailbreak-Einstieg (nur einzeln, 29.10.2026)");
        /* 1 vollständige Bereinigung mit "M.2 auch leeren" */
        kern_waehle_komplett(K, true, true);
        int w7 = zaehle_m2(true); bool brw = br && br->Wahl;
        pruefe(w7 == n7 - g7 && !brw, a_fmt(A0, "vollständige Bereinigung mit \"M.2 auch leeren\": alle %d freien M.2-Einträge gewählt, der Browserspeicher nicht (Jailbreak-Einstieg)", w7));
        kern_waehle_komplett(K, false, false);
        pruefe(zaehle_m2(true) == 0 && br && !br->Wahl, "vollständige Bereinigung mit \"M.2 behalten\": nichts von der M.2, Browserspeicher nicht (Jailbreak-Einstieg)");
        /* 2 "ganzen Bereich wählen" */
        ablauf a; ablauf_ui ui = {0}; ablauf_init(&a, K, &ui);
        /* 1.0.6: kein eigener M.2-Bereich mehr - die M.2-Reste stehen in Bereich 5 und werden mit ihm gewählt */
        alle_ab(); ablauf_bereich_setzen(&a, 5, true);
        { int r = 0, rw = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Kat == 5 && f->Ort == ORT_M2 && !f->Gesperrt) { r++; if (f->Wahl) rw++; } }
          pruefe(r > 0 && rw == r, a_fmt(A0, "\"ganzen Bereich 5 wählen\" nimmt alle %d M.2-Reste mit (1.0.6)", r)); }
        alle_ab(); ablauf_bereich_setzen(&a, 6, true);
        pruefe(br && !br->Wahl, "Bereich 6 ganz wählen nimmt den Browserspeicher NICHT mit (Jailbreak-Einstieg, 29.10.2026)");
        /* 3 ShadowMount-Spiel auf der M.2 über Bereich 1 mit "Spiele + Kacheln" */
        alle_ab();
        eintrag *sm = NULL; for (int i = 0; i < K->Funde.n && !sm; i++) { eintrag *f = K->Funde.e[i]; if (f->Kat == 1 && f->Quelle[0] && h_like(f->Quelle, M2 "/*") && !f->Gesperrt) sm = f; }
        {   /* NEU 1.9 (Prüfung 719 P2-2): die Fake-Lizenz hängt an der Spieldatei des internen ShadowMount-Spiels, nicht als eigener Rest */
            bool rest = false; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->Pfade.n; j++) if (strstr(f->Pfade.e[j], "fakeEP0000-PPSA90001")) rest = true; }
            eintrag *s1 = NULL; for (int i = 0; i < K->Funde.n && !s1; i++) { eintrag *f = K->Funde.e[i]; if (f->Quelle[0] && strstr(f->Quelle, "PPSA90001") && !f->SmDatei) s1 = f; }
            pruefe(!rest && s1 && s1->QuelleMit.n == 2, a_fmt(A0, "Fake-Lizenz von PPSA90001 kein eigener Eintrag, hängt an der Spieldatei (%d Pfade)", s1 ? s1->QuelleMit.n : -1));
            if (s1) { s1->Wahl = true; kern_setze_sm_spieldateien(K, true); pruefe(hat_pfad(s1, "/user/license/fakeEP0000-PPSA90001.rif"), "\"Spiel + Kachel\": die Fake-Lizenz geht mit");
                      kern_setze_sm_spieldateien(K, false); s1->Pfade = sl_kopie(K->a, &s1->PfadeBasis); pruefe(!hat_pfad(s1, "/user/license/fakeEP0000-PPSA90001.rif"), "\"nur Kachel\": die Fake-Lizenz bleibt"); s1->Wahl = false; }
        }
        if (sm) {
            sm->Wahl = true; kern_setze_sm_spieldateien(K, true);
            printf("INFO %s\n", sm->Text);
            pruefe(hat_pfad(sm, sm->Quelle), "Bereich 1, \"Spiele + Kacheln\": die Spieldatei auf der M.2 geht mit (wie 1.0.5)");
        } else printf("INFO kein ShadowMount-Spiel auf der M.2 im Testbaum\n");
        /* 4 Bedienablauf: Frage "M.2 auch leeren?" */
        alle_ab();
        ui.frage_wahl = fw; ui.frage_text = ft; ablauf_init(&a, K, &ui);
        ablauf_komplett(&a);
        printf("INFO Fragen: %s\n", sl_join(A0, &titel, " / "));
        pruefe(h_hat(&titel, "M.2-SSD"), "vollständige Bereinigung: Frage \"M.2 auch leeren\" wie 1.0.5");
        pruefe(erster_text && !strstr(erster_text, "nur einzeln wählbar"), "erste Frage nennt keine \"nur einzeln\"-Ausnahmen mehr");
        /* 4a NEU 1.9 (Sichern D): liegt eine Sicherung von PS5 Cleanup auf der M.2, sagt die Frage, dass sie bleibt - sonst nichts davon */
        pruefe(m2_text && !strstr(m2_text, "Sicherung"), "Frage \"M.2 auch leeren\" ohne Sicherung auf der M.2: kein Satz zur Sicherung");
        {
            const char *s1 = VERB(A0, W, M2 "/PS5-Cleanup-Sicherung"), *s2 = VERB(A0, s1, "/PS5");
            mkdir(s1, 0755); mkdir(s2, 0755);
            alle_ab(); m2_text = NULL; ablauf_init(&a, K, &ui); ablauf_komplett(&a);
            pruefe(m2_text && strstr(m2_text, "Deine Sicherung von PS5 Cleanup darauf bleibt."), "Frage \"M.2 auch leeren\" mit Sicherung auf der M.2: \"Deine Sicherung von PS5 Cleanup darauf bleibt.\"");
            rmdir(s2); rmdir(s1);
        }
        /* 4b NEU 1.1 (BLOCKER PS5-Test da_Chris86 16.11.2026: Seite "Alles bereinigen" zeigte etwa 40 GB, gelöscht wurden 1,62 TB; Codex-Prüfung 345):
         * die Vorschau (kern_komplett_vorschau) muss genau das zählen, was kern_waehle_komplett wählt und das Löschen nimmt - je Wahl */
        {
            kern_groessen_im_hintergrund(K, nein, NULL, vs_fertig, NULL);
            bool wahl[3][2] = { { true, true }, { false, false }, { true, false } };
            for (int w = 0; w < 3; w++) {
                bool m2 = wahl[w][0], usb = wahl[w][1];
                kern_kv kv[4]; bool voll = kern_komplett_vorschau(K, m2, usb, kv);
                alle_ab(); kern_waehle_komplett(K, m2, usb);
                long long ist[4] = { 0, 0, 0, 0 }; bool istVoll = true; mtab gs = mt_neu(false);
                for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
                    /* Codex-Prüfung 346: PS5 Cleanup selbst geht am Ende mit (intern und die geleerten Speicher) - zählt zum Löschumfang */
                    int dorts = f->Quelle[0] ? ORT_INTERN : f->Ort;
                    bool selbst = kern_selbst_gesperrt(f) && (dorts == ORT_INTERN || (dorts == ORT_M2 && m2) || (dorts == ORT_ERW && usb));
                    if ((!f->Wahl && !selbst) || f->SmDatei) continue;
                    const sliste *pfl = selbst ? &f->PfadeBasis : &f->Pfade;
                    for (int j = 0; j < pfl->n; j++) { const char *p = pfl->e[j]; if (mt_hat(&gs, p)) continue; mt_setze(A0, &gs, p, (void *)1);
                        groesse *x = mt_hole(&K->PFAD_GROESSE, p); if (!x) { istVoll = false; printf("INFO ungezählt: %s\n", p); continue; }
                        int o = kern_pfad_ort(p); if (o < 0 || o > 3) o = ORT_INTERN; ist[o] += x->Bytes; } }
                const char *wt = a_fmt(A0, "M.2 %s, erw. %s", m2 ? "leeren" : "behalten", usb ? "leeren" : "behalten");
                printf("INFO Vorschau %s: intern %lld (%d Einträge, %d Spiele), M.2 %lld (%d, %d) - gewählt intern %lld, M.2 %lld\n", wt,
                       kv[ORT_INTERN].bytes, kv[ORT_INTERN].eintraege, kv[ORT_INTERN].spiele, kv[ORT_M2].bytes, kv[ORT_M2].eintraege, kv[ORT_M2].spiele, ist[ORT_INTERN], ist[ORT_M2]);
                pruefe(voll && istVoll, a_fmt(A0, "Vorschau %s: alle Größen gezählt", wt));
                bool gleich = true; for (int o = 0; o < 4; o++) if (kv[o].bytes != ist[o]) gleich = false;
                pruefe(gleich, a_fmt(A0, "Vorschau %s: Bytes je Speicher = was die vollständige Bereinigung wirklich wählt (samt Spieldateien und App-Daten)", wt));
                int smM2 = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Wahl && f->Quelle[0] && kern_pfad_ort(f->Quelle) == ORT_M2 && hat_pfad(f, f->Quelle)) smM2++; }
                pruefe(kv[ORT_M2].spiele >= smM2, a_fmt(A0, "Vorschau %s: jedes mitgelöschte ShadowMount-Spiel auf der M.2 zählt dort als Spiel (%d >= %d)", wt, kv[ORT_M2].spiele, smM2));
                if (!m2) pruefe(kv[ORT_M2].bytes == 0 && kv[ORT_M2].spiele == 0, a_fmt(A0, "Vorschau %s: von der M.2 nichts", wt));
                /* NEU 1.7 (Prüfung 633 P3-2): "Spieldaten gehen mit" - nie mehr als Spiele; M.2 aus: ShadowMount-Kacheln mit Spieldatei auf der
                 * M.2 zählen intern nicht als Spieldaten; M.2 an: jedes mitgelöschte ShadowMount-Spiel der M.2 zählt dort */
                { bool ok = true; for (int o = 0; o < 4; o++) if (kv[o].spieldaten > kv[o].spiele) ok = false;
                  pruefe(ok, a_fmt(A0, "Vorschau %s: Spieldaten nie mehr als Spiele", wt));
                  int kachelM2 = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Wahl && f->Art == ART_SM_KACHEL && f->Quelle[0] && kern_pfad_ort(f->Quelle) == ORT_M2 && !hat_pfad(f, f->Quelle)) kachelM2++; }
                  printf("INFO Spieldaten %s: intern %d, M.2 %d (Kacheln mit Spieldatei auf der M.2, die bleibt: %d)\n", wt, kv[ORT_INTERN].spieldaten, kv[ORT_M2].spieldaten, kachelM2);
                  if (!m2) pruefe(kv[ORT_INTERN].spieldaten <= kv[ORT_INTERN].spiele - kachelM2, a_fmt(A0, "Vorschau %s: Kacheln, deren Spieldatei auf der M.2 bleibt, zählen nicht als Spieldaten (%d)", wt, kachelM2));
                  if (m2) pruefe(kv[ORT_M2].spieldaten >= smM2, a_fmt(A0, "Vorschau %s: jedes mitgelöschte ShadowMount-Spiel der M.2 zählt dort als Spieldaten", wt)); }
                /* Codex-Prüfung 346: Gegenprobe der App vor der Abschlussfrage - die Vorschau ist nie kleiner als die wirkliche Wahl */
                { long long gw = 0; bool gv = kern_gewaehlt_bytes(K, &gw); long long vs = 0; for (int o = 0; o < 4; o++) vs += kv[o].bytes;
                  pruefe(gv && gw <= vs, a_fmt(A0, "Vorschau %s: Summe %lld >= wirklich gewählt %lld (Gegenprobe vor der Abschlussfrage)", wt, vs, gw)); }
            }
            /* Codex-Prüfung 346 (P1): eine gekappte Größe (Zeit-/Einträge-Grenze) gilt nicht als vollständig gezählt */
            {
                groesse *gk = NULL; const char *gp = NULL;
                for (int i = 0; i < K->Funde.n && !gk; i++) { eintrag *f = K->Funde.e[i]; if (!kern_komplett_dabei(K, f, true, true) || f->PfadeBasis.n == 0) continue;
                    gp = f->PfadeBasis.e[0]; gk = mt_hole(&K->PFAD_GROESSE, gp); }
                if (gk) { gk->Gekappt = true; kern_kv kv[4]; bool v = kern_komplett_vorschau(K, true, true, kv); gk->Gekappt = false;
                    pruefe(!v, a_fmt(A0, "Vorschau: gekappte Größe (%s) gilt als nicht vollständig gezählt - \"mindestens\", keine automatische Bestätigung", gp)); }
                else pruefe(false, "Vorschau: kein gezählter Pfad für den Test der gekappten Größe");
            }
            alle_ab();
        }
        /* 5 wirklich löschen (Testkopie) mit "M.2 behalten": die M.2 bleibt, der Browserspeicher bleibt (seit 29.10.2026 Jailbreak-Einstieg) */
        if (schutz) {
            const char *m2v = baum_text("/mnt/ext1");
            kern_waehle_komplett(K, false, false);
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d Abgebrochen=%s\n", e.Fehler, e.Abgebrochen ? "True" : "False");
            pruefe(e.Fehler == 0, "vollständige Bereinigung ohne Fehler");
            /* NEU 1.9 (Prüfung 719 P2-2, .102 21.12.2026 GTA IV): Fake-Lizenz eines ShadowMount-Spiels geht mit seiner Spieldatei auf der internen SSD */
            { bool sd = da(VERB(A0, W, "/user/data/homebrew/Spiel Eins - PPSA90001.exfat")), lr = da(VERB(A0, W, "/user/license/fakeEP0000-PPSA90001.rif")),
                   li = da(VERB(A0, W, "/user/license/fakeEP0000-PPSA90001.idx"));
              eintrag *s1 = NULL; for (int i = 0; i < K->Funde.n && !s1; i++) { eintrag *f = K->Funde.e[i]; if (f->Quelle[0] && strstr(f->Quelle, "PPSA90001") && !f->SmDatei) s1 = f; }
              /* im Testbaum ist die Kachel gesperrt - dann bleiben Spieldatei und Lizenz beide; gelöscht wird sie oben ("Spiel + Kachel") geprüft */
              pruefe(s1 && lr == sd && li == sd, a_fmt(A0, "Fake-Lizenz des internen ShadowMount-Spiels PPSA90001 teilt das Schicksal seiner Spieldatei (Kachel gesperrt %d; Spieldatei da %d, .rif da %d, .idx da %d)",
                                                    s1 ? s1->Gesperrt : -1, sd, lr, li)); }
            int zl = 1; for (const char *c = m2v; *c; c++) if (*c == '\n') zl++;
            pruefe(!strcmp(m2v, baum_text("/mnt/ext1")) && strlen(m2v) > 0, a_fmt(A0, "\"M.2 behalten\": M.2 danach unverändert (%d Dateien und Ordner verglichen)", zl));
            pruefe(da(VERB(A0, W, "/user/home/1a2b3c4d/webkit/shell/local")), "Browserspeicher bleibt (Jailbreak-Einstieg, \"Behalten\", 29.10.2026)");
            pruefe(da(VERB(A0, W, "/user/home/1a2b3c4d/savedata/PPSA11036")), "Spielstand bleibt unverändert - am PC gibt es Sonys Spielstand-Liste nicht (1.0.7: keine leeren Einträge)");
        }
    }
    else if (!strcmp(art, "mehrfach")) {
        neu(schutz);
        eintrag *f = finde("homebrew/Zwei - PPSA90002.exfat  [Spiel-Abbild");
        printf("INFO %s\n", f ? f->Text : "-");
        eintrag *k2 = finde("(PPSA90012)");
        printf("INFO %s\n", k2 ? k2->Text : "-");
        pruefe(k2 && !k2->Gesperrt && (!k2->Quelle || !k2->Quelle[0]), "zweite Kachel: nur Kachel, ohne Spieldatei");
        const char *g = NULL;
        if (f) { ablauf a; ablauf_ui ui = {0}; ablauf_init(&a, K, &ui); ablauf_eintrag_gesperrt(&a, f, &g); }
        /* da_Chris86 28.10.2026 13:41: Spieldatei, auf die zwei Kacheln zeigen = eigenes Spiel-Abbild in Bereich 1, löschbar, nie an einer Kachel */
        pruefe(f && !f->Gesperrt && f->Kat == 1 && f->Ort == ORT_M2 && strstr(f->Text, "mehrere Kacheln"), a_fmt(A0, "Spieldatei mit zwei Kacheln: eigenes Spiel-Abbild auf der M.2 (%s)", f ? f->Text : "-"));
        if (schutz) {
            kern_waehle_komplett(K, true, true); kern_abhaengige_mitnehmen(K);
            pruefe(f && f->Wahl, "\"M.2 auch leeren\": das Spiel-Abbild wird mit gewählt");
            kern_waehle_komplett(K, false, false);
            pruefe(f && !f->Wahl, "\"M.2 behalten\": das Spiel-Abbild bleibt");
        }
        (void)g;
    }
    else if (!strcmp(art, "m2weg")) {
        neu(schutz);
        printf("INFO M2_UNKLAR=%s m2Da=%s ohneUser=%s\n", K->M2_UNKLAR ? "ja" : "nein", K->m2Da ? "ja" : "nein", K->M2_OHNE_USER ? "ja" : "nein");
        int gesp = 0, frei = 0; sliste gl = {0};
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            if (f->Gesperrt && f->SperrGrund && strstr(f->SperrGrund, "M.2-SSD wird gerade nicht erkannt")) { gesp++; sl_add(A0, &gl, f->Text); }
            else if (!f->Gesperrt) frei++; }
        printf("INFO gesperrt: %s\n", sl_join(A0, &gl, " / "));
        const char *h = kern_speicher_hinweis(K);
        /* da_Chris86 27.10.2026 21:39: fehlt die M.2 oder wird sie nicht erkannt, werden die internen Kacheln und Reste ganz normal angeboten */
        pruefe(gesp == 0, a_fmt(A0, "M.2 fehlt/unklar: nichts pauschal gesperrt (%d)", gesp));
        pruefe(frei > 10, a_fmt(A0, "alles normal wählbar (%d Einträge)", frei));
        pruefe(strstr(h, "gesperrt") == NULL, "Hinweis spricht von keiner Sperre");
        if (schutz) {
            kern_waehle_komplett(K, true, true);
            int gw = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Gesperrt && f->Wahl) gw++; }
            pruefe(gw == 0 && zaehle(0, true) > 0, a_fmt(A0, "vollständige Bereinigung: nichts Gesperrtes gewählt, %d Einträge gewählt", zaehle(0, true)));
            ergebnis e = kern_fuehre_loeschung(K, nein, NULL);
            printf("ERG Fehler=%d\n", e.Fehler);
            pruefe(e.Fehler == 0, "vollständige Bereinigung ohne Fehler");
            pruefe(!da(VERB(A0, W, "/user/license/fakeEP0000-PPSA10481.rif")) && !da(VERB(A0, W, "/system_data/priv/appmeta/PPSA10481")), "Fake-Lizenz und Kachel-Reste des nicht sichtbaren M.2-Spiels PPSA10481 sind bereinigt");
            pruefe(da(VERB(A0, W, "/user/license/act.dat")), "Aktivierung (act.dat) bleibt");
        }
    }
    printf("FEHLERZAHL %d\n", fehler);
    return 0;
}
