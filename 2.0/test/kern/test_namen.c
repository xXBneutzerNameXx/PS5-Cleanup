/* PS5 Cleanup - Test "Namen und Zuordnung von Resten nur aus Metadaten" (PS5-Test 02.11.2026: GTA V / Red Dead Redemption 2)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *   test_namen <hier>
 * da_Chris86 02.11.2026 23:05: "Verknüpfungen anhand der Metadaten belegen; nichts anhand ähnlicher IDs oder Namen raten. Bei unbekannter
 * Zuordnung ausdrücklich darauf hinweisen." - "Fehlerhafte Zusatzinhalt-Service-IDs beim Nachschauen erkennen und deutlich anzeigen." */
#include "../../kern/kern.h"
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void melde_log(void *c, const char *t) { (void)c; (void)t; }
/* F-048 (da_Chris86 29.12.2026, Video von der .44): Prozent beim Nachschauen. ist = Dauer je Schritt in ms, erw = was erwartet wird; bild = Abstand der Bilder */
static bool prozent_lauf(const unsigned *erw, const unsigned *ist, long voll, int vorlauf, int bild, int max_sprung, long max_still, int max_ab)   /* vorlauf: ms in Schritt 12, bevor das Zählen beginnt */
{
    long t = 0, still = 0, letzt = 0, ges = 0; double p = 0; int alt = 0, sprung = 0, ab = 0; bool rueck = false, genau = true; long pt = 0;
    for (int s = 0; s <= KERN_SUCHE_SCHRITTE; s++) ges += (long)ist[s];
    for (int s = 0; s <= KERN_SUCHE_SCHRITTE; s++) {
        long st = t;
        for (; t < st + (long)ist[s]; t += bild) {
            long vl = s == 12 ? vorlauf : 0, ef = t - st - vl; double f = (s == 10 || s == 12) && ef >= 0 ? (double)ef / (double)((long)ist[s] - vl) : -1.;
            long r = kern_suche_rest_ms(erw, s, t - st, f, ef, voll); if (f >= 0 && ef > 300 && f > .02 && (s == 10 || f >= .5 || ef >= voll)) { long soll = st + (long)ist[s] - t; for (int x = s + 1; x <= KERN_SUCHE_SCHRITTE; x++) soll += (long)erw[x]; if (r > soll + 50 || r < soll - 50) genau = false; }
            p = kern_suche_weiter(p, t - pt, r); pt = t; int q = (int)p;
            if (q < alt) rueck = true;
            if (q > alt) { if (q - alt > sprung) sprung = q - alt; if (t - letzt > still) still = t - letzt; letzt = t; alt = q; }
            int d = q - (int)(100 * t / ges); if (d < 0) d = -d; if (d > ab) ab = d;
        }
        t = st + (long)ist[s];
    }
    bool ok = !rueck && genau && alt <= 99 && alt >= 90 && sprung <= max_sprung && still <= max_still && ab <= max_ab;
    printf("     Dauer %ld ms: Ende %d %%, größter Sprung %d, längster Stillstand %ld ms, Abweichung von der Zeit höchstens %d\n", ges, alt, sprung, still, ab);
    return ok;
}
/* zweites Nachschauen der .44 (29.12.2026 22:49): Zeit in ms und gezählte Größen, wie die App sie zeigte; erwartet waren 4745 ms */
static bool rest_gemessen(const unsigned *erw)
{
    static const int P[][2] = { {0,0},{443,57},{743,95},{943,106},{1243,119},{1543,128},{1843,146},{2343,198},{2543,285},{2843,401},{3143,509},{3343,618},{3643,718},{3943,817},{4143,919},{4443,1017},{4743,1113},{5043,1258},{5243,1353},
                                {5543,1460},{5743,1558},{6043,1645},{6343,1748},{6643,1843},{6843,1980},{6979,2061} };
    int n = (int)(sizeof P / sizeof *P); long ab = 0, hoch = 0, tief = 0;
    for (int i = 0; i < n; i++) {
        long r = kern_suche_rest_ms(erw, 12, P[i][0], (double)P[i][1] / 2061., P[i][0], 10000), d = labs(r - (long)(P[n - 1][0] - P[i][0]));
        if (d > ab) ab = d;
        if (!i || r < tief) tief = r; else if (r - tief > hoch) hoch = r - tief;
    }
    printf("     Restzeit beim Zählen: höchstens %ld ms daneben, steigt höchstens um %ld ms\n", ab, hoch);
    return ab <= 2500 && hoch <= 2500;
}
static void prozent_pruefen(void)
{
    static const unsigned g44[KERN_SUCHE_SCHRITTE + 1] = { 0, 625, 0, 140, 1645, 0, 0, 0, 7502, 2219, 734, 276, 4517 };   /* .44, Testbau 70, 29.12.2026 21:59 */
    unsigned usb[KERN_SUCHE_SCHRITTE + 1], ohne[KERN_SUCHE_SCHRITTE + 1]; kern_suche_richtwerte(usb, true); kern_suche_richtwerte(ohne, false);
    pruefe(prozent_lauf(usb, g44, 5000, 0, 33, 2, 1000, 10), "F-048: .44 beim ersten Mal - gleichmäßig, kein Sprung, kein Stillstand (vorher 7 s auf 3 %, dann 85 % in 7 s)");
    pruefe(prozent_lauf(g44, g44, 10000, 0, 33, 2, 500, 4), "F-048: .44 beim zweiten Mal - läuft mit der Zeit");
    unsigned lang10[KERN_SUCHE_SCHRITTE + 1] = { 0, 500, 0, 100, 700, 0, 0, 50, 60, 900, 14000, 300, 2500 }, lang12[KERN_SUCHE_SCHRITTE + 1] = { 0, 500, 0, 100, 700, 0, 0, 50, 60, 900, 900, 300, 14500 };
    pruefe(prozent_lauf(ohne, lang10, 5000, 0, 33, 3, 1500, 20) && prozent_lauf(ohne, lang12, 5000, 0, 33, 3, 1500, 30), "F-048: viele Programme oder viele Größen - langsamer, aber nie Stillstand");
    pruefe(prozent_lauf(usb, g44, 5000, 0, 250, 6, 1500, 12), "F-048: seltener gezeichnet - derselbe Verlauf");
    pruefe(prozent_lauf(g44, g44, 10000, 900, 33, 3, 700, 6), "782 P3-2: Zählen beginnt erst nach einem Vorlauf - Restzeit stimmt trotzdem, kein Sprung");
    unsigned vor44[KERN_SUCHE_SCHRITTE + 1] = { 0, 630, 0, 139, 3103, 0, 0, 0, 7475, 2195, 3150, 277, 4745 }; pruefe(rest_gemessen(vor44), "F-048: Restzeit beim Zählen mit den echten Werten der .44 (sprang vorher von 5 auf 20 s)");
    pruefe(kern_suche_weiter(50, 0, 1000) == 50 && kern_suche_weiter(99, 1000000, 0) < 99.5 && kern_suche_weiter(0, 10, -5) > 0 && kern_suche_rest_ms(usb, 99, 0, 2., 0, 5000) >= 0 && kern_suche_rest_ms(usb, -3, 0, -1, 0, 0) > 0, "F-048: Grenzen (keine Zeit vergangen, nichts mehr übrig, falscher Schritt)");
}
static kern *K; static arena *A0;
static eintrag *mit_pfad(const char *p)
{
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], p)) return f; }
    /* 2.0 (B5/B10): Aufnahmen stehen einzeln (Dateien) - zu einem Spiel-Ordner der erste Eintrag mit einer Datei darunter */
    size_t pl = strlen(p);
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (!f->AufnSpiel) continue; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strncmp(f->PfadeBasis.e[j], p, pl) && f->PfadeBasis.e[j][pl] == '/') return f; }
    return NULL;
}
static const char *zeile(const eintrag *f) { return f ? kern_zeile(A0, f) : "(nicht gefunden)"; }
static void text_hat(const char *p, const char *soll, const char *was)
{
    eintrag *f = mit_pfad(p);
    pruefe(f && strstr(f->TextBasis, soll), a_fmt(A0, "%s: Text enthält \"%s\" (%s)", was, soll, f ? f->TextBasis : "nicht gefunden"));
}
static void zeile_hat(const char *p, const char *soll, const char *was)
{
    eintrag *f = mit_pfad(p);
    pruefe(f && strstr(zeile(f), soll), a_fmt(A0, "%s: Zeile enthält \"%s\" (%s)", was, soll, zeile(f)));
}
static void text_ohne(const char *p, const char *nicht, const char *was)
{
    eintrag *f = mit_pfad(p);
    pruefe(f && !strstr(f->TextBasis, nicht), a_fmt(A0, "%s: Text ohne \"%s\" (%s)", was, nicht, f ? f->TextBasis : "nicht gefunden"));
}
/* Sonys appinfo.db wie auf da_Chris86s PS5 (02.11.2026): GTA V PPSA04264 INSTALL_DIR_SAVEDATA = PPSA03420 - hier mit Test-Kennungen */
static int appinfo_aufrufe = 0;
static void test_appinfo(struct kern *k, void (*z)(struct kern *k, const char *titel, const char *feld, const char *wert))
{
    appinfo_aufrufe++;
    /* NEU 1.0.8 (PS5-Test 07.11.2026): Zeilen aus Sonys Spielstand-Liste (savedata.db) - Titel = Untertitel meldet die Plattform gar nicht */
    z(k, "CUSA72170", "SPIELSTAND_TITEL", "Kistenrennen"); z(k, "CUSA72170", "SPIELSTAND_TITEL", " Kistenrennen ");
    z(k, "CUSA72171", "SPIELSTAND_TITEL", "Kapitel 1"); z(k, "CUSA72171", "SPIELSTAND_TITEL", "Kapitel 2");   /* verschiedene Titel: nicht belegt */
    z(k, "CUSA72160", "SPIELSTAND_TITEL", "Anderer Titel");   /* das Protokoll geht vor */
    z(k, "PPSA72080", "SPIELSTAND_TITEL", "Auch falsch");     /* Widerspruch bleibt unbekannt */
    z(k, "CUSA72175", "SPIELSTAND_TITEL", "Gespeicherte Daten"); z(k, "CUSA72175", "SPIELSTAND_TITEL", "Saved Data");   /* NEU 1.0.8: allgemeine Titel */
    z(k, "PPSA72010", "INSTALL_DIR_SAVEDATA", "CUSA72190"); z(k, "PPSA72040", "INSTALL_DIR_SAVEDATA", "CUSA72190");   /* Codex 108: Widerspruch nur beim Spielstand */
    z(k, "PPSA72010", "INSTALL_DIR_SAVEDATA", "PPSA72011");              /* der GTA-Fall */
    z(k, "PPSA72010", "SERVICE_ID_ADDCONT_ADD_1", "EP1004-PPSA72080_00"); /* PPSA72001 nennt dieselbe Kennung -> widersprüchlich */
    z(k, "PPSA72010", "SERVICE_ID_ADDCONT_ADD_2", "0");                   /* unbenutzt */
    z(k, "PPSA72010", "INSTALL_DIR_SAVEDATA", "PPSA72001");              /* selbst installiert -> keine Zuordnung */
    z(k, "PPSA79990", "INSTALL_DIR_SAVEDATA", "PPSA79991");              /* Zeile eines nicht installierten Titels -> zählt nicht */
    for (int i = 1; i <= 7; i++) z(k, "CUSA72030", a_fmt(A0, "SERVICE_ID_ADDCONT_ADD_%d", i), "\r\n  ");   /* wie param.sfo - nicht doppelt zählen */
    z(k, "CUSA72020", "SERVICE_ID_ADDCONT_ADD_3", "\r\n  ");          /* Codex 42 (2): in param.sfo leer - die kaputte Angabe hier zählt trotzdem */
    z(k, "PPSA72070", "INSTALL_DIR_SAVEDATA", "PPSA72071");              /* Codex 42 (4): installiert, aber ohne lesbaren Namen */
    z(k, "PPSA72010", "INSTALL_DIR_SAVEDATA", "PPSA72005");              /* PPSA72001 nennt PPSA72005 als dasselbe Spiel -> widersprüchlich */
    z(k, "PPSA72010", "INSTALL_DIR_SAVEDATA", "PPSA72110");              /* Codex 43 (4): nicht installiert, eigene Angaben, Belege widersprechen sich */
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 2) { fprintf(stderr, "Aufruf: test_namen <hier>\n"); return 2; }
    prozent_pruefen();
    A0 = arena_neu();
    const char *W = a_fmt(A0, "%s/w", argv[1]);
    datei_optionen o = { .wurzel = W, .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = melde_log;
    K->appinfo_lesen = test_appinfo;
    volatile int fe = 0;
    VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche abgebrochen: %s\n", ausn_text); fe = 1; } ENDE_VERSUCHE;
    if (fe) { printf("FEHLERZAHL 1\n"); return 1; }
    pruefe(appinfo_aufrufe == 1, a_fmt(A0, "appinfo.db wird je Suche einmal gelesen (%d)", appinfo_aufrufe));

    printf("== Zuordnung über Metadaten (installiertes Spiel)\n");
    const char *H = "/user/home/1234abcd";
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72002", H), "Spielstand PPSA72002 (Strassenkönig V)", "serviceIdForSharing (param.json)");
    zeile_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72002", H), "Strassenkönig V – Spielstände", "Zeile mit dem Spielnamen");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72002", H), "nicht mehr", "installiertes Spiel: kein \"nicht mehr\"");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72003", H), "Spielstand CUSA72003 (Strassenkönig V)", "PS4-Kennung desselben Spiels (serviceIdForSharing)");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72011", H), "Spielstand PPSA72011 (Rennfahrer)", "GTA-Fall: INSTALL_DIR_SAVEDATA aus appinfo.db");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72021", H), "Spielstand CUSA72021 (Detektivspiel)", "SERVICE_ID_ADDCONT_ADD_1 (param.sfo)");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72022", H), "Spielstand CUSA72022 (Detektivspiel)", "INSTALL_DIR_SAVEDATA (param.sfo)");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72001", H), "Spielstand PPSA72001 (Strassenkönig V)", "selbst installiert bleibt bei sich");
    {
        eintrag *d = mit_pfad("/user/download/PPSA72002");
        pruefe(!d, a_fmt(A0, "App-Daten der verknüpften Kennung werden gebraucht - nicht als Rest angeboten (%s)", d ? d->TextBasis : "nicht angeboten"));
        eintrag *u = mit_pfad("/user/patch/PPSA72002");
        pruefe(!u, a_fmt(A0, "Update-Ordner der verknüpften Kennung wird nicht als Rest angeboten (Codex 42 (1)) (%s)", u ? u->TextBasis : "nicht angeboten"));
        eintrag *u2 = mit_pfad("/user/patch/PPSA72011");
        pruefe(u2 && strstr(u2->TextBasis, "Update ohne Spiel: PPSA72011 (Spiel/App unbekannt)"),
               a_fmt(A0, "INSTALL_DIR_SAVEDATA gilt nur für Spielstände - Update-Ordner dieser Kennung bleibt ein Rest ohne Namen (Codex 42 (3)) (%s)", u2 ? u2->TextBasis : "nicht gefunden"));
    }
    text_hat("/user/av_contents/photo/NPXS40087/PPSA72002", "Aufnahmen von Strassenkönig V (PPSA72002)", "Aufnahmen der verknüpften Kennung");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72140", H), "Spielstand PPSA72140 (Strassenkoenig IV, nicht mehr auf der Konsole)", "B13 (GTA V/VI .24): eigener Name aus der Galerie vor dem verknüpften Spiel");
    text_hat("/user/av_contents/photo/NPXS40087/PPSA72140", "Aufnahmen von Strassenkoenig IV (PPSA72140", "B13: Aufnahmen mit eigenem Namen");
    {   /* F-045 (.44 29.12.2026: Bilder aus GTA V in der Kachel von GTA VI): anderer Name = eigene Kachel; ohne eigenen Namen weiter bei seinem Spiel */
        ktitel *kt = NULL; int kn = kern_reiter_titel(K, A0, REITER_SPIELE, SORT_GROESSTE, &kt), eigen = 0, falsch = 0, richtig = 0, infos = 0, zusatz = 0, wort = 0, kurz = 0;
        for (int i = 0; i < kn; i++) for (int j = 0; j < kt[i].bloecke.n; j++) {
            const kblock *q = kt[i].bloecke.e[j]; const char *s = q->kopf ? q->kopf->AufnSpiel : NULL; if (!s) continue;
            if (!strcmp(s, "PPSA72140")) { if (!strcmp(kt[i].id, "PPSA72140") && strstr(kt[i].name, "Strassenkoenig IV")) eigen++; else falsch++; }
            if (!strcmp(s, "PPSA72002") && !strcmp(kt[i].id, "PPSA72001")) richtig++;
            if (!strcmp(s, "PPSA72141")) { if (!strcmp(kt[i].id, "PPSA72141") && strstr(kt[i].name, "Strassenkoenig III")) infos++; else infos = -9; }
            if (!strcmp(s, "PPSA72143")) wort = !strcmp(kt[i].id, "PPSA72143") && strstr(kt[i].name, "Nordwind") ? wort + 1 : -9;
            if (!strcmp(s, "PPSA72144")) kurz = !strcmp(kt[i].id, "PPSA72001") && !strstr(q->kopf->TextBasis, "Konsole") ? kurz + 1 : -9;
            if (!strcmp(s, "PPSA72142")) { if (!strcmp(kt[i].id, "PPSA72001")) zusatz++; else zusatz = -9; }
        }
        pruefe(eigen == 1 && falsch == 0, a_fmt(A0, "F-045: Aufnahmen eines anderen Spiels stehen in dessen eigener Kachel, nicht beim installierten (eigen %d, falsch %d)", eigen, falsch));
        pruefe(infos == 1, a_fmt(A0, "778 P2-1: anderes Spiel mit verbliebenen Kachel-Infos: eigene Kachel (%d)", infos));
        pruefe(zusatz == 1, a_fmt(A0, "778 P3-4: dasselbe Spiel mit Zusatz im Namen bleibt in seiner Kachel (%d)", zusatz));
        pruefe(wort == 1, a_fmt(A0, "779 P3-4: Fortsetzung mit Wort statt Zahl: eigene Kachel (%d)", wort));
        pruefe(kurz == 1, a_fmt(A0, "F-053: Kurzform des Namens (SV = Strassenkönig V) ist dasselbe Spiel (%d)", kurz));
        pruefe(richtig == 1, a_fmt(A0, "F-045: andere Ausgabe desselben Spiels bleibt in seiner Kachel (%d)", richtig));
    }
    for (int m2 = 0; m2 < 2; m2++) {   /* E-2912-08: Sicherung je Konsole und Konto, alles gesperrt, jede Datei genau einmal - auf USB und (Prüfung 779) auf der M.2 */
        const char *ort = m2 ? "/mnt/ext1/" : "/mnt/usb0/";
        int teile = 0, k1 = 0, k2 = 0, ohne = 0, bilder = 0, fremd = 0, falsch = 0, pfade = 0, alt = 0, zahl = 0; mtab da = mt_neu(true);
        for (int i = 0; i < K->Funde.n; i++) {
            const eintrag *e = K->Funde.e[i];
            if (!e->PfadeBasis.n || strncmp(e->PfadeBasis.e[0], ort, strlen(ort))) continue;
            if (!e->Sich) { for (int j = 0; j < e->PfadeBasis.n; j++) if (kern_sicherung_pfad(e->PfadeBasis.e[j])) alt++; continue; }
            teile++; if (!e->Gesperrt || !e->SperrGrund) { falsch++; printf("     nicht gesperrt oder ohne Grund: %s\n", e->TextBasis); }
            if (!e->Sich->folge) zahl++;
            for (int j = 0; j < e->PfadeBasis.n; j++) {
                const char *p = e->PfadeBasis.e[j]; pfade++; if (!kern_sicherung_pfad(p) || mt_hat(&da, p)) falsch++; mt_setze(A0, &da, p, (void *)1);
                if (strstr(p, ".tar") && !strstr(p, ".tar.0")) falsch++;   /* Prüfung 779 P2-1: so heißt auf dem Laufwerk keine Datei */
            }
            if (strstr(e->TextBasis, "1234abcd") || strstr(e->TextBasis, "0123456789ab")) { falsch++; printf("     Kennung im Text: %s\n", e->TextBasis); }   /* keine Kennung im Protokoll */
            if (!e->Sich->eigene) fremd += e->PfadeBasis.n == 1 && !e->Sich->n && e->Sich->art == SICH_GANZ ? 1 : 9;
            else if (strcmp(e->Sich->geraet, "PS5 Pro · 14.42")) { falsch++; printf("     Gerät: %s\n", e->Sich->geraet); }
            else if (e->Sich->art == SICH_APPS) ohne += e->Sich->n == 2 && !strcmp(e->Sich->inhalt, "Bergsteiger (Trophäen-Liste), Payload Manager") && e->PfadeBasis.n == 5 ? 1 : 9;   /* zwei Archive, Inhaltsliste, Bilder, unfertiges Stück; E-2912-09: Liste ohne Fortschritt */
            else if (e->Sich->art == SICH_AUFN) bilder += e->Sich->n == 1 && e->PfadeBasis.n == 1 && !e->Sich->konto ? 1 : 9;   /* Aufnahme ohne Kontoangabe, nicht mehr auf der PS5 */
            else if (!strcmp(e->Sich->konto, "1234abcd")) k1 += e->Sich->n == 1 && e->PfadeBasis.n == 1 && !e->Sich->name && !e->Sich->id ? 1 : 9;
            else if (!strcmp(e->Sich->konto, "5678abcd")) k2 += e->Sich->n == 4 && e->PfadeBasis.n == 5 && e->Sich->zeit == 1798230496 && e->Sich->name && !strcmp(e->Sich->name, "Testname_B") && e->Sich->id && !strcmp(e->Sich->id, "0123456789abcdef") ? 1 : 9;   /* mit der Trophäen-Liste zu seinem Fortschritt */
        }
        pruefe(teile == 5 && k1 == 1 && k2 == 1 && ohne == 1 && bilder == 1 && fremd == 1, a_fmt(A0, "E-2912-08/-09: Sicherung je Konsole, Konto, Apps und Aufnahmen auf %s (%d Teile: %d/%d/%d/%d/%d)", ort, teile, k1, k2, ohne, bilder, fremd));
        pruefe(falsch == 0 && alt == 0 && pfade == 13 && zahl == (m2 ? 2 : 1), a_fmt(A0, "E-2912-08: alles gesperrt, jede Datei genau einmal auf %s (%d falsch, %d alt, %d Pfade, zählt als %d)", ort, falsch, alt, pfade, zahl));
    }
    {   /* E-2912-07, zweiter Teil: kleine Reste eines Spiels, das noch da ist, bei ihm; die übrigen zusammen in einer Zeile */
        int notiz = 0, usb = 0, share = 0, notizen = 0, usbn = 0, sharen = 0;
        for (int i = 0; i < K->Funde.n; i++) {
            const eintrag *e = K->Funde.e[i]; const char *t = e->TextBasis ? e->TextBasis : "";
            bool bei = e->MitApp == 1 && e->ToolKachel && e->ToolKachel->KachelId && !strcmp(e->ToolKachel->KachelId, "PPSA72010") && kern_ampel(e) == AMPEL_GRUEN;
            if (strstr(t, "Notiz zum Cloud-Abgleich: PPSA72010")) { notiz += bei && e->PfadeBasis.n == 2 ? 1 : 9; if (notiz != 1) printf("     %s | bei %d | Pfade %d | MitApp %d | Kachel %s | Ampel %d\n", t, bei, e->PfadeBasis.n, e->MitApp, e->ToolKachel && e->ToolKachel->KachelId ? e->ToolKachel->KachelId : "-", kern_ampel(e)); }
            if (strstr(t, "Infos von einer USB-Platte: PPSA72010")) usb += bei ? 1 : 9;
            if (strstr(t, "Share-Einstellungen: PPSA72140")) share += e->Kat == 5 && !e->MitApp && kern_ampel(e) == AMPEL_GRUEN ? 1 : 9;
            if (strstr(t, "Notizen zum Cloud-Abgleich ohne Spielstand (1)")) notizen++;
            for (int j = 0; j < e->PfadeBasis.n; j++) {
                if (strstr(t, "Infos zu Spielen auf USB-Platten (") && strstr(e->PfadeBasis.e[j], "/external/PPSA79997")) usbn++;
                if (strstr(t, "Share-Einstellungen alter Spiele (") && strstr(e->PfadeBasis.e[j], "/share/PPSA79998")) sharen++;
            }
        }
        pruefe(notiz == 1 && usb == 1, a_fmt(A0, "E-2912-07: Cloud-Notiz und USB-Infos eines installierten Spiels stehen bei ihm (%d/%d)", notiz, usb));
        pruefe(share == 1, a_fmt(A0, "E-2912-07: Share-Einstellungen eines Spiels mit Aufnahmen einzeln (%d)", share));
        pruefe(notizen == 1 && usbn == 1 && sharen == 1, a_fmt(A0, "E-2912-07: ohne Spiel weiter je eine Zeile (%d/%d/%d)", notizen, usbn, sharen));
        ktitel *kt = NULL; int kn = kern_reiter_titel(K, A0, REITER_SPIELE, SORT_GROESSTE, &kt), da = 0;
        for (int i = 0; i < kn; i++) if (!strcmp(kt[i].id, "PPSA72140")) for (int j = 0; j < kt[i].bloecke.n; j++) { const kblock *q = kt[i].bloecke.e[j]; if (q->kopf && q->kopf->TextBasis && strstr(q->kopf->TextBasis, "Share-Einstellungen: ")) da++; }
        pruefe(da == 1, a_fmt(A0, "E-2912-07: Share-Einstellungen in der Kachel ihres Spiels (%d)", da));
    }
    {   /* E-2912-07: Reste eines Spiels in der Kachel ihres Spiels, sonst unter Sonstiges; nie eine neue Kachel */
        ktitel *kt = NULL; int kn = kern_reiter_titel(K, A0, REITER_SPIELE, SORT_GROESSTE, &kt), fremd = 0, da = 0; char id[10];
        for (int i = 0; i < kn; i++) for (int j = 0; j < kt[i].bloecke.n; j++) {
            const kblock *q = kt[i].bloecke.e[j]; if (!q->kopf || q->kopf->Kat != 5) continue;
            da++; for (int x = 0; x < q->teile.n; x++) { const eintrag *e = q->teile.e[x]; if (kern_ampel(e) == AMPEL_ROT || e->Gesperrt) fremd++; }
            if (kt[i].bloecke.n == 1) fremd++;
        }
        ktitel *kw = NULL; int wn = kern_reiter_titel(K, A0, REITER_WEITERES, SORT_GROESSTE, &kw), leer_dort = 0;
        for (int i = 0; i < wn; i++) if (kw[i].kat == 5) for (int j = 0; j < kw[i].bloecke.n; j++) { const kblock *q = kw[i].bloecke.e[j]; if (q->kopf && kern_leerer_spielordner(A0, q->kopf, id)) { leer_dort++; for (int x = 0; x < kn; x++) if (!strcmp(kt[x].id, id)) fremd++; } }
        pruefe(fremd == 0, a_fmt(A0, "E-2912-07: Reste nie endgültig weg und nur in vorhandenen Kacheln (%d in Spielen, %d leere Ordner unter Sonstiges)", da, leer_dort));
        eintrag l = { 0 }; l.Kat = 5; l.Art = ART_PROTOKOLL; l.PfadeBasis = (sliste){ 0 }; sl_add(A0, &l.PfadeBasis, "/mnt/usb0/ps5cleanup_log_2026-12-29_181627.txt"); l.NurEinzeln = true; pruefe(kern_cleanup_protokoll(&l) && !ablauf_block_nur_einzeln(&l), "E-2912-07: Protokoll auf dem USB-Laufwerk erkannt, geht mit seiner Zeile im Ganzen anzuhaken");
        l.PfadeBasis = (sliste){ 0 }; sl_add(A0, &l.PfadeBasis, "/mnt/usb0/PS5-Cleanup-Sicherung"); l.Art = ART_UNBEKANNT; pruefe(!kern_cleanup_protokoll(&l) && ablauf_block_nur_einzeln(&l), "E-2912-07: die Sicherung ist kein Protokoll und bleibt einzeln");
        l.NurLeer = true; l.TextBasis = "Reste: leerer Spielordner von Stray (CUSA24899) – Sony hat ihn beim Deinstallieren stehen lassen"; l.PfadeBasis = (sliste){ 0 }; sl_add(A0, &l.PfadeBasis, "/user/app/CUSA24899");
        const char *lo = kern_leerer_spielordner(A0, &l, id); pruefe(lo && !strcmp(lo, "Stray (CUSA24899)") && !strcmp(id, "CUSA24899"), a_fmt(A0, "E-2912-07: Name des leeren Spielordners (%s)", lo ? lo : "-"));
    }
    text_hat("/user/av_contents/photo/NPXS40087/PPSA72011", "Spiel/App unbekannt", "Aufnahmen unter einer Spielstand-Kennung: kein Name (Codex 42 (3))");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72071", H), "Spielstand PPSA72071 (PPSA72070)", "Besitzer ohne lesbaren Namen: seine Kennung (Codex 42 (4))");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72070", H), "Spielstand PPSA72070 (Spiel/App unbekannt)", "installiert ohne Namen: gehört nicht dem Spiel, das es nennt (Codex 42 (4))");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72120", H), "Spielstand PPSA72120 (Ohnename)", "Codex 45: installiert ohne lesbaren Namen, Name aus der Spielstand-Beschreibung");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72120", H), "nicht mehr", "Codex 45: installiert - kein \"nicht mehr auf der Konsole\"");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72042", H), "Spielstand PPSA72042 (Sternenflug)", "JSON-Escape \\u0045 wird richtig gelesen (Codex 42 (5))");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72023", H), "(Spiel/App unbekannt)", "Kennung mit Zeilenumbruch am Ende gilt nicht (Codex 42 (6))");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72005", H), "(Spiel/App unbekannt)", "Spielstand-Beleg und Zusatzinhalt-Beleg nennen verschiedene Spiele: unbekannt");
    pruefe(!mit_pfad("/user/patch/PPSA72080"), "Codex 43 (1): zwei Spiele nennen PPSA72080 - Besitzer unbekannt, der Update-Ordner wird trotzdem nicht angeboten");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72091", H), "Spielstand PPSA72091 (Zweitquelle)", "Codex 43 (2): serviceIdForSharing aus der zweiten param.json (ohne titleName)");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72110", H), "Spielstand PPSA72110 (Spiel/App unbekannt)", "Codex 43 (4): verbliebene eigene Angaben, Belege widersprechen sich, nicht installiert");
    text_ohne("/user/av_contents/photo/NPXS40087/PPSA72002", "nicht mehr", "Aufnahmen: kein \"nicht mehr\"");

    printf("== Nicht raten\n");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72003", H), "Spielstand PPSA72003 (Spiel/App unbekannt)", "ähnliche Kennung (PPSA72003) bekommt keinen Namen");
    zeile_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72003", H), "PPSA72003 (Spiel/App unbekannt) – Spielstände", "Zeile zeigt Kennung und \"unbekannt\"");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72080", H), "(Spiel/App unbekannt)", "zwei Spiele nennen dieselbe Kennung: widersprüchlich, keine Zuordnung");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72080", H), "Irgendwas", "Codex 44: bei Widerspruch auch kein Name aus der Spielstand-Beschreibung");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA79991", H), "(Spiel/App unbekannt)", "appinfo-Zeile eines nicht installierten Titels zählt nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72070", H), "Spielstand CUSA72070 (Spiel/App unbekannt)", "Spielstände mit verschiedenen Titeln: Name nicht belegt");

    printf("== Deinstallierte Spiele: Name aus verbliebenen Angaben\n");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72050", H), "Spielstand CUSA72050 (Nebelstadt, nicht mehr auf der Konsole)", "Name aus der Beschreibung der Spielstände (MAINTITLE)");
    zeile_hat(a_fmt(A0, "%s/savedata/CUSA72050", H), "Nebelstadt, nicht mehr auf der Konsole – Spielstände", "Zeile");
    text_hat("/user/license/fakeEP1004-CUSA72050_00-NEBELSTADT000000.rif", "Nebelstadt (Spiel nicht mehr installiert)", "Fake-Lizenz mit Namen");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72060", H), "Spielstand CUSA72060 (Bergrennen, nicht mehr auf der Konsole)", "Name aus der Begleitdatei einer Aufnahme");
    text_hat("/user/av_contents/photo/NPXS40087/CUSA72060", "Aufnahmen von Bergrennen (CUSA72060, Spiel nicht mehr auf der Konsole)", "Aufnahmen (wie bisher)");
    text_hat("/user/av_contents/photo/NPXS40087/CUSA72090", "(Spiel nicht mehr auf der Konsole, Spiel/App unbekannt)", "Aufnahmen ohne jeden Beleg: ausdrücklich unbekannt");
    /* NEU 1.0.8 (F4, da_Chris86s Bilder vom 04.11.2026): bis 1.0.7 "Aufnahmen von 20261104175554 (PSCL00002, Spiel nicht mehr auf der Konsole)" */
    text_hat("/user/av_contents/photo/NPXS40087/PSCL00002", "Aufnahmen von PS5 Cleanup (PSCL00002)", "Aufnahmen, während PS5 Cleanup lief: heißen nach PS5 Cleanup");
    text_hat("/user/trophy/conf/NPWR72099_00", "NPWR72099_00 (Spiel/App unbekannt)", "Trophäen-Liste ohne Beleg: ausdrücklich unbekannt");
    zeile_hat("/user/trophy/conf/NPWR72099_00", "NPWR72099_00 (Spiel/App unbekannt) – Trophäen-Liste", "Zeile der Trophäen-Liste");

    /* NEU 1.0.8 (PS5-Test 07.11.2026, L.A. Noire: "CUSA09172 (Spiel/App unbekannt)" und zwei Trophäen-Listen ohne Namen) */
    printf("== NEU 1.0.8: Namen aus früheren Protokollen, Sonys Spielstand-Liste und PKG-Dateien\n");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72160", H), "Spielstand CUSA72160 (Hafenkrimi, nicht mehr auf der Konsole)", "Name aus der Liste der PS4-Spiele im neuesten Protokoll (geht vor Spielstand-Liste)");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72161", H), "Spielstand PPSA72161 (Sternwarte, nicht mehr auf der Konsole)", "Name aus einer Löschzeile (M.2, ShadowMount-Spiel)");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72162", H), "(Spiel/App unbekannt)", "Protokoll: Zeile einer Tool-Kachel zählt nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72163", H), "(Spiel/App unbekannt)", "Protokoll: Platzhalter \"unbekannter Name\" zählt nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72164", H), "(Spiel/App unbekannt)", "Protokoll: eingerückte Zeile außerhalb der Liste der PS4-Spiele zählt nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72165", H), "(Spiel/App unbekannt)", "Protokoll: Reste-Zeile zählt nicht");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72167", H), "Spielstand PPSA72167 (Blockhafen, nicht mehr auf der Konsole)", "Codex-Prüfung 109 (P2): Löschzeile eines Teils im Block (eingerückt) - Name ohne die Einrückung");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72166", H), "Spielstand CUSA72166 (Echtname, nicht mehr auf der Konsole)", "Codex-Prüfung 109 (P3): Kennung als Name im Protokoll zählt nicht - der Name kommt dann aus der PKG-Datei");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72170", H), "Spielstand CUSA72170 (Kistenrennen, nicht mehr auf der Konsole)", "Titel aus Sonys Spielstand-Liste");
    /* NEU 1.7 (Prüfung 644): Protokolle aus Läufen in anderer Sprache */
    text_hat(a_fmt(A0, "%s/savedata/CUSA72176", H), "Spielstand CUSA72176 (Dünenfahrt, nicht mehr auf der Konsole)", "Protokoll auf Französisch: Name ohne \"Stockage étendu – \"");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72178", H), "Spielstand CUSA72178 (Lagunenlauf, nicht mehr auf der Konsole)", "Protokoll auf Italienisch: Name ohne \"Unità USB – \"");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72177", H), "Spielstand CUSA72177 (Echter Kistenname, nicht mehr auf der Konsole)", "Protokoll auf Französisch: Platzhalter \"nom inconnu\"/\"jeu retiré\" verdrängen den echten Namen nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72171", H), "(Spiel/App unbekannt)", "Spielstand-Liste mit verschiedenen Titeln: nicht belegt");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72172", H), "(Spiel/App unbekannt)", "Spielstand-Beschreibung mit Titel = Untertitel zählt nicht");
    /* NEU 1.0.8 (Protokoll 174343 vom PS5-Test 07.11.2026, Spielstand von GTA V als "Gespeicherte Daten"): allgemeine Titel sind kein Spielname */
    text_hat(a_fmt(A0, "%s/savedata/CUSA72173", H), "(Spiel/App unbekannt)", "allgemeiner Spielstand-Titel \"Gespeicherte Daten\" ist kein Spielname");
    text_ohne(a_fmt(A0, "%s/savedata/CUSA72173", H), "Gespeicherte Daten", "allgemeiner Spielstand-Titel steht nicht als Name da");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72174", H), "Spielstand CUSA72174 (Kristallhöhle, nicht mehr auf der Konsole)", "allgemeiner Titel (\"Saved Data 2\") zählt nicht, der echte Name daneben schon");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72175", H), "(Spiel/App unbekannt)", "allgemeine Titel aus Sonys Spielstand-Liste zählen nicht");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72180", H), "Spielstand CUSA72180 (Kistenspiel, nicht mehr auf der Konsole)", "Name aus der PKG-Datei, nach der Suche nachgetragen");
    zeile_hat(a_fmt(A0, "%s/savedata/CUSA72180", H), "Kistenspiel, nicht mehr auf der Konsole – Spielstände", "Zeile mit dem Namen aus der PKG-Datei");
    text_hat("/user/trophy/conf/NPWR72181_00", "Trophäen-Liste: Kistenspiel (NPWR72181_00)", "Trophäen-Liste: dieselbe Trophäen-Datei steckt in der PKG-Datei");
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72181_00", H), "Kistenspiel (NPWR72181_00)", "Trophäen-Fortschritt bekommt denselben Namen");
    text_hat(a_fmt(A0, "%s/savedata/CUSA72182", H), "(Spiel/App unbekannt)", "Zusatzinhalt-PKG nennt nicht den Spielnamen: zählt nicht");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72080", H), "Falschname", "Widerspruch bleibt unbekannt, auch mit Namen in einer PKG-Datei");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72080", H), "Auch falsch", "Widerspruch bleibt unbekannt, auch mit Titel in der Spielstand-Liste");
    text_ohne(a_fmt(A0, "%s/savedata/CUSA72190", H), "Falscher", "Codex-Prüfung 108 (P2): Widerspruch beim Spielstand bleibt, auch wenn eine Aufnahme derselben Kennung ohne Beleg ist");
    text_ohne("/user/av_contents/photo/NPXS40087/CUSA72190", "Falscher", "Codex-Prüfung 108 (P2): ... und auch die Aufnahme bekommt den Namen nicht");
    text_ohne("/user/license/fakeEP1004-CUSA72191_00-CUSA72180XXXXXXX.rif", "Kistenspiel", "Codex-Prüfung 108 (P2): Fake-Lizenz einer anderen Kennung bekommt nicht den Namen aus der Inhaltskennung");
    text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72195", H), "Spielstand PPSA72195 (Echtspiel)", "Prüfer 110 (P3): installiert ohne lesbaren Namen - Name aus der PKG-Datei");
    text_ohne(a_fmt(A0, "%s/savedata_prospero/PPSA72195", H), "nicht mehr", "Prüfer 110 (P3): ... ohne \"nicht mehr auf der Konsole\"");

    /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31, da_Chris86: "bei den PS4-Spielen sind die Bilder und die Beschriftung da, bei den PS5-Spielen nicht") */
    printf("== NEU 1.0.8: PS5-Trophäen-Listen und Spiele ohne Kachel mit Namen\n");
    text_hat("/user/trophy2/nobackup/conf/NPWR72196_00", "Trophäen-Liste: Sternenreise (NPWR72196_00)", "PS5-Trophäen-Liste: Name aus TROPHY.UCP (tropmeta_de-DE.json)");
    zeile_hat("/user/trophy2/nobackup/conf/NPWR72196_00", "Sternenreise – Trophäen-Liste", "Zeile der PS5-Trophäen-Liste");
    text_hat(a_fmt(A0, "%s/trophy2/nobackup/data/NPWR72196_00", H), "Trophäen-Fortschritt: Sternenreise (NPWR72196_00)", "PS5-Trophäen-Fortschritt bekommt denselben Namen");
    text_hat("/user/trophy2/nobackup/conf/NPWR72197_00", "NPWR72197_00 (Spiel/App unbekannt)", "TROPHY.UCP nennt eine andere Kennung: kein Name");
    text_ohne("/user/trophy2/nobackup/conf/NPWR72197_00", "Fremdliste", "... und auch nicht der fremde Name");
    {
        const char *og = "/mnt/usb0/homebrew/Ordnerspiel - PPSA72200 - v1.00";
        text_hat(og, "[Spiel: Ordnerspiel Echt (PPSA72200)]  [Spiel-Ordner ohne Kachel]", "Spiel-Ordner ohne Kachel: Name aus sce_sys/param.json");
        zeile_hat(og, "Spieldatei ohne Kachel: Ordnerspiel Echt (", "Zeile mit dem Spielnamen vorne");
        const char *b = mt_hat(&K->BILD_ORT, "PPSA72200") ? (const char *)mt_hole(&K->BILD_ORT, "PPSA72200") : "(keins)";
        pruefe(!strcmp(b, a_fmt(A0, "%s/sce_sys/icon0.png\n0\n0", og)), a_fmt(A0, "Bild des Spiel-Ordners: sce_sys/icon0.png (%s)", b));
        text_hat("/mnt/usb0/homebrew/PPSA72161.ffpkg", "[Spiel: Sternwarte (PPSA72161)]", "Spieldatei nicht lesbar: Name aus dem früheren Protokoll (Spielnummer im Dateinamen)");
        text_ohne("/mnt/usb0/homebrew/PPSA72201.ffpkg", "[Spiel:", "Spieldatei ohne jeden Beleg: kein Name");
        pruefe(!mt_hat(&K->BILD_ORT, "PPSA72161") && !mt_hat(&K->BILD_ORT, "PPSA72201"), "Spieldatei nicht lesbar: kein Bild gemerkt");
    }
    /* NEU 1.0.9 (08.11.2026, Nachprüfung kstuff-lite ps5-kstuff-ldr/src/image.c): .ufs ist ein UFS-Abbild wie .ffpkg. Bis 1.0.8 stand eine
     * .ufs ohne Kachel gelb als normale Datei, ein Ordner mit einer .ufs wurde nicht aufgeklappt. */
    printf("== NEU 1.0.9: .ufs ist ein Spiel-Abbild\n");
    {
        eintrag *u = mit_pfad("/mnt/usb0/homebrew/PPSA72202.ufs");
        pruefe(u && u->Kat == 1 && u->Art == ART_ABBILD && kern_ampel(u) == AMPEL_ROT, a_fmt(A0, ".ufs ohne Kachel: unter Spiele, rot (%s)", u ? u->TextBasis : "nicht gefunden"));
        text_hat("/mnt/usb0/homebrew/PPSA72202.ufs", "[ohne Kachel]", ".ufs ohne Kachel");
        eintrag *g = mit_pfad("/mnt/usb0/spiele/PPSA72203.UFS");
        pruefe(g && g->Kat == 1 && kern_ampel(g) == AMPEL_ROT, a_fmt(A0, "Ordner mit einer .UFS wird aufgeklappt, die Datei steht unter Spiele (%s)", g ? g->TextBasis : "nicht gefunden"));
        pruefe(!mit_pfad("/mnt/usb0/spiele"), "... der Ordner selbst ist kein Eintrag (sonst ginge das Abbild mit dem Ordner weg)");
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:31/17:32): Kopie des Fortschritts mit Endung, zweite Trophäen-Datei im PKG */
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72181_00_BK", H), "Trophäen-Fortschritt: Kistenspiel (NPWR72181_00)", "Kopie des Fortschritts (_BK): Name der Liste ohne Endung");
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72181_00_BK", H), "[Kopie: NPWR72181_00_BK]", "... der Ordnername bleibt sichtbar");
    zeile_hat(a_fmt(A0, "%s/trophy/data/NPWR72181_00_BK", H), "Kistenspiel – dein Trophäen-Fortschritt (Kopie)", "Zeile sagt \"Kopie\"");
    zeile_hat(a_fmt(A0, "%s/trophy/data/NPWR72181_00", H), "Kistenspiel – dein Trophäen-Fortschritt", "Original ohne \"Kopie\"");
    { eintrag *o = mit_pfad(a_fmt(A0, "%s/trophy/data/NPWR72181_00", H)); pruefe(o && !strstr(zeile(o), "Kopie"), a_fmt(A0, "Original: Zeile ohne \"Kopie\" (%s)", zeile(o))); }
    {   /* Codex-Prüfung 120 (P3): die Kopie steht im Block ihrer Liste, wie das Original - kein zweiter Block für dasselbe Spiel */
        eintrag *li = mit_pfad("/user/trophy/conf/NPWR72181_00"), *og = mit_pfad(a_fmt(A0, "%s/trophy/data/NPWR72181_00", H)), *ko = mit_pfad(a_fmt(A0, "%s/trophy/data/NPWR72181_00_BK", H));
        pruefe(li && og && ko && og->ToolKachel == li && ko->ToolKachel == li,
               a_fmt(A0, "Kopie (_BK) im Block ihrer Liste wie das Original (Kopf der Kopie: %s, Kopf des Originals: %s)", ko && ko->ToolKachel ? zeile(ko->ToolKachel) : "-", og && og->ToolKachel ? zeile(og->ToolKachel) : "-"));
    }
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72189_00", H), "Trophäen-Fortschritt: Altliste (NPWR72189_00)", "Fortschritt ohne Liste: Name aus der Löschzeile der Liste im Protokoll");
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72191_00", H), "Trophäen-Fortschritt: Blockliste (NPWR72191_00)", "... auch aus einer eingerückten Blockzeile");
    text_hat(a_fmt(A0, "%s/trophy/data/NPWR72190_00", H), "NPWR72190_00 (Spiel/App unbekannt)", "\"unbekannt\" im Protokoll ist kein Name");
    text_hat("/user/trophy/conf/NPWR72187_00", "Trophäen-Liste: Doppelrennen (NPWR72187_00)", "Trophäen-Liste aus der ersten Trophäen-Datei eines PKG (0x1400)");
    text_hat("/user/trophy/conf/NPWR72188_00", "Trophäen-Liste: Doppelrennen (NPWR72188_00)", "Trophäen-Liste aus der zweiten Trophäen-Datei eines PKG (0x1401, wie DRIVECLUB BIKES)");
    zeile_hat("/user/trophy/conf/NPWR72187_00", "Doppelrennen – Trophäen-Liste 1", "zwei Listen aus einem PKG: Nummer 1");
    zeile_hat("/user/trophy/conf/NPWR72188_00", "Doppelrennen – Trophäen-Liste 2", "zwei Listen aus einem PKG: Nummer 2");
    { eintrag *e1 = mit_pfad("/user/trophy/conf/NPWR72181_00"); pruefe(e1 && e1->ListeNr == 0, a_fmt(A0, "nur eine Liste im PKG: keine Nummer (%s)", zeile(e1))); }
    zeile_hat("/user/trophy/conf/NPWR72192_00", "Protokollrennen – Trophäen-Liste 2", "Codex-Prüfung 116: Name aus dem Protokoll, Nummer aus dem PKG");

    /* NEU 1.0.8 (PS5-Test 07.11.2026 22:53): da_Chris86s Ordner "PS5" auf dem USB-Laufwerk (Screenshots, von der Konsole kopiert) stand als
     * "neu herunterladen" unter "Sonstiges" - eigene Daten, endgültig weg. Alte Protokolle von PS5 Cleanup: kein "neu herunterladen". */
    printf("== NEU 1.0.8: Ordner der Konsole auf dem USB-Laufwerk, alte Protokolle\n");
    {
        eintrag *u = mit_pfad("/mnt/usb0/PS5");
        pruefe(u && u->Kat == 5 && u->Art == ART_USB_KOPIE && u->UsbKopie == USB_KOPIE_AUFNAHMEN && kern_ampel(u) == AMPEL_ROT && u->NurEinzeln,
               a_fmt(A0, "PS5/CREATE: eigene Daten, rot, nur einzeln (%s, Art %d)", zeile(u), u ? u->Art : -1));
        zeile_hat("/mnt/usb0/PS5", "USB-Laufwerk – PS5 – deine Screenshots und Videos", "Zeile sagt, was darin liegt");
        pruefe(u && !strcmp(kern_folge(u), "deine Daten – endgültig weg") && !strcmp(kern_folge_kurz(u), "endgültig weg"),
               a_fmt(A0, "Schild: endgültig weg (%s / %s)", u ? kern_folge(u) : "-", u ? kern_folge_kurz(u) : "-"));
        const char *ui = u ? kern_art_info(A0, u) : "";
        pruefe(strstr(ui, "Darin: deine Screenshots und Videos.") && strstr(ui, "endgültig weg"), a_fmt(A0, "Erklärung (%s)", ui));
        eintrag *s = mit_pfad("/mnt/usb1/PS4");
        pruefe(s && s->Art == ART_USB_KOPIE && s->UsbKopie == (USB_KOPIE_SPIELSTAENDE | USB_KOPIE_SICHERUNG),
               a_fmt(A0, "PS4/SAVEDATA und EXPORT: eigene Daten (%s)", zeile(s)));
        zeile_hat("/mnt/usb1/PS4", "USB-Laufwerk – PS4 – deine Spielstände und Datensicherung", "Spielstände und Datensicherung");
        eintrag *m = mit_pfad("/mnt/usb1/ps5");
        /* NEU 1.5 (Bild von Muxi 03.12.2026): fremde Ordner auf dem USB-Laufwerk sind "Inhalt unklar", nicht "neu herunterladen" */
        pruefe(m && m->Art == ART_UNBEKANNT && !m->UsbKopie && !strcmp(kern_folge_kurz(m), "Inhalt unklar"),
               a_fmt(A0, "eigener Ordner \"ps5\" ohne Sony-Unterordner: Inhalt unklar (%s, %s)", zeile(m), m ? kern_folge_kurz(m) : "-"));
        eintrag *fo = mit_pfad("/mnt/usb1/FOUND.000");
        pruefe(fo && fo->Art == ART_USB_KOPIE && fo->UsbKopie == USB_KOPIE_WINDOWS && kern_ampel(fo) == AMPEL_ROT && !strcmp(kern_folge_kurz(fo), "endgültig weg"),
               a_fmt(A0, "FOUND.000 (Windows-Laufwerksprüfung): angeboten, rot, endgültig weg (%s, Art %d)", zeile(fo), fo ? fo->Art : -1));
        zeile_hat("/mnt/usb1/FOUND.000", "FOUND.000 – Bruchstücke aus einer Windows-Laufwerksreparatur", "FOUND.000: Zeile sagt, was es ist");
        pruefe(fo && strstr(kern_art_info(A0, fo), "Diesen Ordner legt Windows an"), "FOUND.000: Erklärung nennt Windows");
        eintrag *k4 = mit_pfad("/mnt/usb0/PS4/Kistenspiel.pkg");
        pruefe(k4 && k4->Art == ART_PAKET_DATEI && !k4->UsbKopie, "Ordner \"PS4\" mit PKG-Dateien (wie bei da_Chris86): die PKG-Dateien bleiben PKG-Dateien");
        int falsch = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->UsbKopie && f != u && f != s && f != fo) falsch++; }
        pruefe(falsch == 0, a_fmt(A0, "sonst nichts als Kopie der Konsole markiert (%d)", falsch));
        eintrag *p = mit_pfad("/mnt/usb0/ps5cleanup_protokoll_2026-11-07_120028.txt");
        pruefe(p && p->Art == ART_PROTOKOLL && kern_ampel(p) == AMPEL_GELB && !strcmp(kern_folge_kurz(p), "nur zum Nachlesen"),
               a_fmt(A0, "altes Protokoll: nur zum Nachlesen, gelb (%s, Art %d)", zeile(p), p ? p->Art : -1));
        pruefe(p && strstr(kern_art_info(A0, p), "Ein Protokoll von PS5 Cleanup"), "Erklärung des Protokolls");
        if (u) {
            bool w = u->Wahl; u->Wahl = true;
            const char *es = kern_endgueltig_satz(K, A0);
            u->Wahl = w;
            pruefe(strstr(es, "1 Ordner mit deinen Daten auf dem USB-Laufwerk") != NULL, a_fmt(A0, "Satz \"Danach endgültig weg\" (%s)", es));
        }
    }

    printf("== Namensliste (1.8)\n");
    {
        const char *alt = getenv("PS5C_TITELLISTE_AUS"); char merk[8] = ""; if (alt) snprintf(merk, sizeof merk, "%s", alt);
        unsetenv("PS5C_TITELLISTE_AUS");
        const char *w = kern_titel_liste(A0, "PPSA03671"), *b = kern_titel_liste(A0, "PPSA11453"), *f = kern_titel_liste(A0, "FAKE78001"),
                   *h = kern_titel_liste(A0, "PPSA99180"), *c = kern_titel_liste(A0, "CUSA06014"), *x = kern_titel_liste(A0, "PPSA036712");
        pruefe(strstr(w, "Wolverine") != NULL, a_fmt(A0, "offizielle Nummer PPSA03671 -> offizieller Name (%s)", w));
        pruefe(strstr(b, "All Mighty Tower") && strstr(b, "BlackBox"), a_fmt(A0, "Homebrew auf offizieller Nummer PPSA11453 -> beide Namen (%s)", b));
        pruefe(!f[0], a_fmt(A0, "Playden FAKE78001 -> nie ein Name aus der Liste (%s)", f));
        pruefe(strstr(h, "PKG Folderizer") && strstr(h, "Port World"), a_fmt(A0, "zwei Homebrews mit PPSA99180 -> beide Namen (%s)", h));
        pruefe(strstr(c, "TEKKEN") != NULL, a_fmt(A0, "PS4-Nummer CUSA06014 -> offizieller Name (%s)", c));
        pruefe(!x[0], "längere Kennung (PPSA036712) -> kein Treffer");
        /* Liste vom Rückmelde-Server (GET /namen): nur gültige Zeilen, JobeesLair nie auf offiziellen Nummern, nur einmal je Lauf */
        const char *srv = "PPSA99777\tP\tTestApp\n"
                          "PPSA03671\tJ\tFalsch\n"
                          "PPSA11453\tP\tBlackBox\n"
                          "XYZW00001\tP\tNeuPraefix\r\n"
                          "PPSA99888\tP\tErstes\tZweites\n"
                          "FAKE78001\tP\tPlayden-Spiel\n"
                          "PPSA9\tP\tkaputt\n"
                          "PPSA99999\tP\tB\001se\n"
                          "PPSA99998\tX\tfalsche Quelle\n"
                          "PPSA99997\tP\n";
        int sn = kern_titel_online_setzen(srv, strlen(srv));
        pruefe(sn == 5, a_fmt(A0, "Server-Liste: 5 gültige Zeilen übernommen (%d)", sn));
        pruefe(kern_titel_online_setzen(srv, strlen(srv)) == 0, "Server-Liste: nur einmal je Lauf");
        const char *s1 = kern_titel_liste(A0, "PPSA99777"), *s2 = kern_titel_liste(A0, "PPSA03671"), *s3 = kern_titel_liste(A0, "XYZW00001"),
                   *s4 = kern_titel_liste(A0, "PPSA99888"), *s5 = kern_titel_liste(A0, "PPSA11453"), *s6 = kern_titel_liste(A0, "FAKE78001");
        pruefe(!strcmp(s1, "TestApp"), a_fmt(A0, "Server-Liste: neues Homebrew benannt (%s)", s1));
        pruefe(strstr(s2, "Wolverine") && !strstr(s2, "Falsch"), a_fmt(A0, "Server-Liste: JobeesLair nie auf offizieller Nummer (%s)", s2));
        pruefe(!strcmp(s3, "NeuPraefix"), a_fmt(A0, "Server-Liste: Präfix, den die eingebaute Liste nicht kennt (%s)", s3));
        pruefe(strstr(s4, "Erstes") && strstr(s4, "Zweites"), a_fmt(A0, "Server-Liste: zwei Programme -> beide Namen (%s)", s4));
        pruefe(strstr(s5, "All Mighty Tower") && strstr(s5, "BlackBox") && !strstr(strstr(s5, "BlackBox") + 1, "BlackBox"),
               a_fmt(A0, "Server-Liste: gleicher Name nicht doppelt (%s)", s5));
        pruefe(!s6[0], "Server-Liste: Playden-Nummer nie");
        if (merk[0]) setenv("PS5C_TITELLISTE_AUS", merk, 1);
        pruefe(!kern_titel_liste(A0, "PPSA03671")[0] || !merk[0], "mit PS5C_TITELLISTE_AUS keine Namen (Vergleichstests)");
    }

    printf("== Kaputte Zusatzinhalt-Angaben\n");
    {
        eintrag *w = mit_pfad("/user/app/CUSA72030"); if (!w) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->KachelId && !strcmp(f->KachelId, "CUSA72030") && f->Teil && !strcmp(f->Teil, "Spiel")) w = f; } }
        pruefe(w && w->SidKaputt == 7, a_fmt(A0, "Wilder Westen 2: 7 kaputte Angaben (param.sfo + appinfo.db nicht doppelt) (%d)", w ? w->SidKaputt : -1));
        pruefe(w && strstr(zeile(w), "ACHTUNG: kaputte Zusatzinhalt-Angaben"), a_fmt(A0, "Warnung in der Zeile (%s)", zeile(w)));
        pruefe(w && strstr(kern_art_info(A0, w), "ACHTUNG: Dieses Spiel hat kaputte Angaben"), "Warnung in der Erklärung");
        bool sw = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Wilder Westen 2 (CUSA72030) hat 7 kaputte")) sw = true;
        pruefe(sw, "Warnung fürs Protokoll (Wilder Westen 2, 7)");
        {   /* NEU 1.8 (R4): das erste kaputte Feld mit Wert steht in der Warnzeile */
            bool bsp = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Wilder Westen 2 (CUSA72030)") && strstr(K->SID_WARNUNG.e[i], "(z. B. SERVICE_ID_ADDCONT_ADD_")) bsp = true;
            pruefe(bsp, "R4: Warnzeile nennt das erste kaputte Feld mit Wert");
        }
        bool s2 = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Sternenflug (PPSA72040) hat 1 kaputte")) s2 = true;
        pruefe(s2, "kaputter Eintrag in serviceIdForSharing (param.json) wird erkannt");
        bool s3 = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Detektivspiel (CUSA72020) hat 2 kaputte")) s3 = true;
        pruefe(s3, "leer in param.sfo + kaputt in appinfo.db und Kennung mit Zeilenumbruch: 2 kaputte (Codex 42 (2)/(6))");
        bool s4 = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Dreifach (CUSA72100) hat 1 kaputte")) s4 = true;
        pruefe(s4, "Codex 43 (3): kaputte Angabe in der zweiten param.sfo wird erkannt, auch wenn die erste nur den Titel hat");
        bool s5 = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Nullfeld (CUSA72150) hat 1 kaputte")) s5 = true;
        pruefe(s5, "Codex 47 (2): \"  0\" ist kein unbenutzter Wert");
        pruefe(K->SID_WARNUNG.n == 5, a_fmt(A0, "nur die fünf kaputten Spiele werden gemeldet (%d)", K->SID_WARNUNG.n));
        bool platz = false; for (int i = 0; i < K->SID_WARNUNG.n; i++) if (strstr(K->SID_WARNUNG.e[i], "Platzhalter") || strstr(K->SID_WARNUNG.e[i], "Leerfeld")) platz = true;
        pruefe(!platz, "PS5-Test 03.11.2026: Felder aus lauter Leerzeichen (19 wie bei den GTA Definitive Editions) sind unbenutzt - keine Warnung");
        text_hat(a_fmt(A0, "%s/savedata_prospero/PPSA72041", H), "(Sternenflug)", "gültige Kennung neben einer kaputten wird trotzdem zugeordnet");
        int ohne = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->SidKaputt && !(f->KachelId && (!strcmp(f->KachelId, "CUSA72030") || !strcmp(f->KachelId, "PPSA72040") || !strcmp(f->KachelId, "CUSA72020") || !strcmp(f->KachelId, "CUSA72100") || !strcmp(f->KachelId, "CUSA72150")))) ohne++; }
        pruefe(ohne == 0, a_fmt(A0, "keine Warnung bei anderen Einträgen (%d)", ohne));
    }
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
