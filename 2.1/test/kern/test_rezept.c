/* PS5 Cleanup 1.0.10 - Test "Rezept lesen" (da_Chris86 11.11.2026: universelle Erkennung - Homebrew-Daten liegen nur in festen Zonen; welcher
 * Ordner zu welchem Programm gehört, steht im Programm selbst). Unbekannte Programme auf allen Wegen an die Konsole (rezept_baum.py).
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later. Nur nachgebildete Dateisysteme - nie eine PS5. */
#include "../../kern/kern.h"
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int fehler = 0;
static kern *K;
static arena *A0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static void still(void *c, const char *t) { (void)c; if (strstr(t, "ohne Kachel") || strstr(t, " -> /data/")) printf("LOG %s\n", t); }
static eintrag *ordner(const char *o)
{
    const char *p = VERB(A0, "/user/data/", o);
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], p)) return f; }
    return NULL;
}
static const char *z(const eintrag *f) { return f ? kern_zeile(A0, f) : "nicht gefunden"; }
static void gehoert(const char *o, const char *prog)
{
    eintrag *f = ordner(o);
    pruefe(f && f->Kat == 6 && strstr(z(f), VERB(A0, "gehört zu ", prog)) && !f->Gesperrt && kern_ampel(f) == AMPEL_GELB,
           a_fmt(A0, "%s gehört zu %s, unter Apps, wählbar wie bisher (Bereich %d: %s)", o, prog, f ? f->Kat : -1, z(f)));
}
static void rest_wie(const char *o, const char *warum, const char *folge)
{
    eintrag *f = ordner(o);
    pruefe(f && f->Kat == 5 && !f->ToolKachel && strstr(kern_folge(f), folge),
           a_fmt(A0, "%s bleibt ein Rest unter Sonstiges - %s (Bereich %d: %s / %s)", o, warum, f ? f->Kat : -1, z(f), f ? kern_folge(f) : "-"));
}
static void rest(const char *o, const char *warum) { rest_wie(o, warum, "keinem Programm"); }
/* Codex-Prüfung 156: nennt ein Programm den Ordner (ohne klaren Gewinner), heißt es nicht "von keinem Programm genannt" */
static void rest_genannt(const char *o, const char *warum) { rest_wie(o, warum, "Inhalt unbekannt"); }
/* NEU 2.0 (28.12.2026, da_Chris86 19:23-19:26: Laufwerke gleichzeitig lesen): eigene Leseschicht, die jedes Laufwerk künstlich bremst und mitzählt, wie
 * viele Leser zugleich an ihm und insgesamt arbeiten. orte: intern, M.2, erweiterter USB-Speicher, zwei USB-Laufwerke */
#include <pthread.h>
#include <time.h>
#define ORTE 5
static const char *const ORT_W[ORTE] = { "/user/", "/mnt/ext1/", "/mnt/ext0/", "/mnt/usb0/", "/mnt/usb1/" };
static const int ORT_MS[ORTE] = { 1, 2, 12, 20, 20 }, ORT_LESER[ORTE] = { 3, 2, 1, 1, 1 };
static antwort (*echt_stuecke)(zugriff *z, arena *a, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c);
static pthread_mutex_t zm = PTHREAD_MUTEX_INITIALIZER;
static int jetzt_da[ORTE], hoch[ORTE], alle_da, alle_hoch, gelesen[ORTE], orte_zugleich; static double zuletzt[ORTE];
static int besitzer_fragen, abbruch_nach; static const char *K_WURZEL; extern char kern_merkliste[200];
static double uhr(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static antwort bremse(zugriff *zz, arena *a, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c)
{
    int o = -1; for (int i = 0; i < ORTE; i++) if (!strncmp(pfad, ORT_W[i], strlen(ORT_W[i]))) o = i;
    if (o < 0) return echt_stuecke(zz, a, pfad, stueck, weiter, c);
    if (zugriff_kein_wechsel && strstr(pfad, "m2werk2")) { antwort r = { 552, "552 nur als Besitzer", 0 }; __atomic_add_fetch(&besitzer_fragen, 1, __ATOMIC_RELAXED); return r; }   /* wie eine Datei, die nur ihr Besitzer lesen darf */
    pthread_mutex_lock(&zm); if (++jetzt_da[o] > hoch[o]) hoch[o] = jetzt_da[o]; if (++alle_da > alle_hoch) alle_hoch = alle_da;
    { int n = 0; for (int i = 0; i < ORTE; i++) if (jetzt_da[i]) n++; if (n > orte_zugleich) orte_zugleich = n; } pthread_mutex_unlock(&zm);
    struct timespec w = { 0, ORT_MS[o] * 1000000L }; nanosleep(&w, NULL);
    antwort r = echt_stuecke(zz, a, pfad, stueck, weiter, c);
    pthread_mutex_lock(&zm); jetzt_da[o]--; alle_da--; gelesen[o]++; zuletzt[o] = uhr(); if (abbruch_nach > 0 && --abbruch_nach == 0) __atomic_store_n(&K->abbruch, true, __ATOMIC_RELAXED); pthread_mutex_unlock(&zm);
    return r;
}
/* alles, was die Suche ergab, in einem Text: Reihenfolge, Zeilen, Folgen, Pfade, Zuordnungen */
static const char *ganzes_ergebnis(void)
{
    sliste s = {0};
    for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
        sl_add(A0, &s, a_fmt(A0, "%d|%d|%d|%d|%d|%s|%s|%s|%s|%s", f->Kat, f->Ort, (int)f->Gesperrt, (int)f->Erkannt, (int)kern_ampel(f), z(f), kern_folge(f), sl_join(A0, &f->PfadeBasis, ";"),
                             f->ToolKachel ? z(f->ToolKachel) : "-", f->Begleit ? z(f->Begleit) : "-")); }
    return VERB(A0, sl_join(A0, &s, "\n"), a_fmt(A0, "\n%d %lld %d %s", K->MESS_REZ_DATEIEN, (long long)K->MESS_REZ_BYTES, K->MESS_REZ_VOLL, K->MESS_REZ_GRUND));
}
static void gleichzeitig(void)
{
    zugriff *zz = K->S->z;
    pruefe(zz->parallel, "2.0 gleichzeitig: echte Dateien dürfen von mehreren Fäden gelesen werden");
    echt_stuecke = zz->stuecke; zz->stuecke = bremse;
    zz->parallel = false; double t0 = uhr(); kern_suche_funde(K); double t_alt = uhr() - t0; const char *alt = ganzes_ergebnis();
    int alt_hoch = alle_hoch, n_alt[ORTE]; memcpy(n_alt, gelesen, sizeof n_alt);
    pruefe(alt_hoch == 1, a_fmt(A0, "2.0 gleichzeitig: Vergleichslauf liest nacheinander (höchstens %d zugleich)", alt_hoch));
    bool da = true; for (int i = 0; i < ORTE; i++) if (n_alt[i] < 1) da = false;
    pruefe(da, a_fmt(A0, "2.0 gleichzeitig: Programme auf allen fünf Orten (%d intern, %d M.2, %d erweitert, %d und %d USB)", n_alt[0], n_alt[1], n_alt[2], n_alt[3], n_alt[4]));
    bool gleich = true, anzahl = true, leser = true, lw = true; double t_neu = 0; int orte_max = 0;
    for (int lauf = 0; lauf < 6; lauf++) {
        memset(hoch, 0, sizeof hoch); memset(gelesen, 0, sizeof gelesen); alle_hoch = orte_zugleich = 0;
        zz->parallel = true; t0 = uhr(); kern_suche_funde(K); double t = uhr() - t0; if (!lauf || t < t_neu) t_neu = t;
        const char *neu = ganzes_ergebnis();
        if (strcmp(alt, neu)) { if (gleich) { size_t i = 0; while (alt[i] && alt[i] == neu[i]) i++; while (i > 0 && alt[i - 1] != '\n') i--; printf("ANDERS nacheinander: %.300s\nANDERS gleichzeitig: %.300s\n", alt + i, neu + i); } gleich = false; }
        for (int i = 0; i < ORTE; i++) { if (gelesen[i] != n_alt[i]) anzahl = false; if (hoch[i] > ORT_LESER[i]) leser = false; }
        if (orte_zugleich > orte_max) orte_max = orte_zugleich;
        for (int i = 0; i < 4; i++) if (K->SUCHE_LW_DA[i] != K->SUCHE_LW_GES[i] || K->SUCHE_LW_GES[i] <= 0) lw = false;
    }
    pruefe(gleich, "2.0 gleichzeitig: sechs Läufe ergeben Zeichen für Zeichen dasselbe wie nacheinander (Funde, Reihenfolge, Zuordnung, Zähler)");
    pruefe(anzahl, "2.0 gleichzeitig: jede Programmdatei wird genau einmal gelesen");
    pruefe(leser, "2.0 gleichzeitig: nie mehr Leser je Laufwerk als vorgesehen (intern 3, M.2 2, USB je 1)");
    pruefe(orte_max == ORTE, a_fmt(A0, "2.0 gleichzeitig: alle fünf Orte werden zugleich gelesen (%d)", orte_max));
    pruefe(lw, "2.0 gleichzeitig: je Speicher am Ende alles gelesen (Balken voll)");
    pruefe(t_neu < t_alt, a_fmt(A0, "2.0 gleichzeitig: schneller als nacheinander (%.0f statt %.0f ms)", t_neu * 1000, t_alt * 1000));
    pruefe(besitzer_fragen >= 6, a_fmt(A0, "2.0 gleichzeitig: eine nur als Besitzer lesbare Datei liest der Hauptablauf selbst (%d mal), Ergebnis gleich", besitzer_fragen));
    {   /* Abbrechen, während die Leser arbeiten - danach geht das Nachschauen wieder wie vorher */
        volatile bool ab = false; abbruch_nach = 5;
        VERSUCHE { kern_suche_funde(K); } FANGE { ab = ausn_art == AUSN_ABBRUCH; } ENDE_VERSUCHE;
        pruefe(ab && K->abbruch && alle_da == 0, "2.0 gleichzeitig: Abbrechen beim Lesen hält alle Leser an"); K->abbruch = false; abbruch_nach = 0;
        kern_suche_funde(K); pruefe(!strcmp(alt, ganzes_ergebnis()), "2.0 gleichzeitig: nach dem Abbrechen wieder dasselbe Ergebnis");
    }
    {   /* Lesezeit um, während die Leser arbeiten: nichts wird falsch zugeordnet, das Protokoll sagt es */
        setenv("TEST_REZ_ZEIT_MS", "25", 1); kern_suche_funde(K); unsetenv("TEST_REZ_ZEIT_MS");
        eintrag *sw = ordner("stickwz");
        pruefe(K->MESS_REZ_VOLL == 3 && alle_da == 0 && (!sw || K->MESS_REZ_DATEIEN < 33), a_fmt(A0, "2.0 gleichzeitig: Lesezeit um (%d von 33 Dateien) - gemeldet, kein Leser läuft weiter", K->MESS_REZ_DATEIEN));
        rest_genannt("altrest", "2.0 gleichzeitig: Lesezeit um - keine Aussage \"von keinem Programm genannt\"");
    }
    {   /* Programme der Kacheln: was das Rezept schon ganz gelesen hat, wird nicht noch einmal gelesen - Ergebnis wie mit Lesen */
        setenv("TEST_OHNE_NENNT", "1", 1); kern_suche_funde(K); unsetenv("TEST_OHNE_NENNT"); const char *mit = ganzes_ergebnis(); int g1 = K->MESS_BELEG_GELESEN, b1 = K->MESS_BELEG_BEKANNT;
        kern_suche_funde(K); const char *ohne = ganzes_ergebnis(); int g2 = K->MESS_BELEG_GELESEN, b2 = K->MESS_BELEG_BEKANNT;
        pruefe(!strcmp(mit, ohne) && b1 == 0 && b2 > 0 && g2 < g1 && g1 == g2 + b2, a_fmt(A0, "2.0 Programme der Kacheln: %d statt %d noch einmal gelesen, Ergebnis Zeichen für Zeichen gleich", g2, g1));
    }
    {   /* Merkliste zusammen mit den Lesern: was gemerkt ist, liest niemand noch einmal - genauso viel wie beim Nacheinander-Lesen, Ergebnis gleich */
        snprintf(kern_merkliste, sizeof kern_merkliste, "/mnt/usb0/ps5cleanup_merkliste.txt");
        int n[4] = { 0, 0, 0, 0 }; const char *e[4] = { "", "", "", "" };
        for (int l = 0; l < 4; l++) { zz->parallel = l != 1; memset(gelesen, 0, sizeof gelesen); kern_suche_funde(K); e[l] = ganzes_ergebnis(); for (int i = 0; i < ORTE; i++) n[l] += gelesen[i]; }
        pruefe(n[0] == 33 && n[1] == n[2] && n[2] == n[3] && n[1] < 20 && !strcmp(e[1], e[2]) && !strcmp(e[2], e[3]),
               a_fmt(A0, "2.0 gleichzeitig: mit Merkliste danach nur noch %d von %d Dateien, nacheinander ebenso %d, Ergebnis gleich", n[2], n[0], n[1]));
        kern_merkliste[0] = 0;
    }
    zz->stuecke = echt_stuecke;
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    A0 = arena_neu(); K_WURZEL = VERB(A0, argv[1], "/w");
    datei_optionen o = { .wurzel = VERB(A0, argv[1], "/w"), .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = still;
    kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup");
    kern_selbstschutz_eigener_pfad(K, "/mnt/usb2/ps5cleanup.elf");   /* Prüfung 750 Befund 12: Kopie auf dem USB-Laufwerk - gesperrt */
    kern_selbstschutz_ermitteln(K);
    kern_suche_funde(K);
    pruefe(kern_rezept_aktiv(), "Programme wurden gelesen");
    eintrag *od = ordner("ordner-daten");
    pruefe(od && od->ToolKachel && od->ToolKachel->KachelId && !strcmp(od->ToolKachel->KachelId, "PPSA77002"),
           a_fmt(A0, "Ordner-App: Daten-Ordner gehört fest zu ihrer Kachel (geht nur mit ihr) (%s)", z(od)));
    {   eintrag *zd = ordner("zipdaten");   /* NEU 1.9 (#2308/#2514): Ordner "<Kennung>-<Version>.zip-app" */
        pruefe(zd && zd->ToolKachel && zd->ToolKachel->KachelId && !strcmp(zd->ToolKachel->KachelId, "PPSA77008"),
               a_fmt(A0, "Ordner-App im Ordner PPSA77008-v1.2.zip-app: Daten-Ordner gehört fest zu ihrer Kachel (%s)", zd ? z(zd) : "fehlt")); }
    gehoert("meinwz", "meinwerkzeug");
    gehoert("stickwz", "stickwerkzeug");
    gehoert("plugdat", "plugwerk");
    {   /* NEU 1.0.10 (da_Chris86 14.11.2026 01:21): das Programm liegt im Kennungs-Ordner einer Kachel - der Daten-Ordner steht zur Anzeige in
         * ihrem Block (Erkannt, Begleit), mit eigenem Haken; KEINE feste Zuordnung (kein ToolKachel) */
        eintrag *pd = ordner("plugindaten");
        pruefe(pd && pd->Erkannt && !pd->ToolKachel && pd->Begleit && pd->Begleit->KachelId && !strcmp(pd->Begleit->KachelId, "ETAP00001")
               && pd->Kat == pd->Begleit->Kat && strstr(z(pd), "erkannt, nicht bewiesen"),
               a_fmt(A0, "plugindaten steht im Block von Pluginapp - nur Anzeige, eigener Haken, nicht fest zugeordnet (Bereich %d: %s)", pd ? pd->Kat : -1, z(pd)));
        int nach = -1, kopf = -1;   /* in der Liste direkt hinter dem Block der Kachel */
        for (int i = 0; i < K->Funde.n; i++) { if (K->Funde.e[i] == pd) nach = i; if (pd && K->Funde.e[i] == pd->Begleit) kopf = i; }
        pruefe(pd && kopf >= 0 && nach > kopf, a_fmt(A0, "plugindaten steht in der Liste hinter seiner Kachel (Kachel %d, Ordner %d)", kopf, nach));
        eintrag *od2 = ordner("ordner-daten"), *mw = ordner("meinwz");
        pruefe(od2 && !od2->Erkannt && mw && !mw->Erkannt, "fest zugeordnete Ordner und Ordner von Programmen ohne Kachel sind nie Erkannt");
        /* NEU 1.0.10 (Prüfung 14.11.2026, Punkt 1): ein nur erkannter Ordner wird nie automatisch gewählt - weder bei der vollständigen
         * Bereinigung (bis 22.11.2026, siehe unten) noch bei "ganzen Bereich wählen"; einzeln anhaken geht weiter */
        {
            /* GEÄNDERT 1.3 (da_Chris86 22.11.2026: "liegen geblieben muss auch weg"): die vollständige Bereinigung nimmt ihn jetzt mit */
            bool mit = true;
            for (int w = 0; w < 4 && pd; w++) { bool m2 = (w & 1) != 0, usb = (w & 2) != 0; kern_waehle_komplett(K, m2, usb);
                if (pd->Wahl != kern_komplett_dabei(K, pd, m2, usb) || (w == 3 && !pd->Wahl)) mit = false; }
            pruefe(pd && mit, "vollständige Bereinigung (M.2/USB ja/nein): plugindaten (erkannt, nicht bewiesen) geht mit");
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            ablauf ab; memset(&ab, 0, sizeof ab); ab.K = K;
            if (pd) ablauf_bereich_setzen(&ab, pd->Kat, true);
            pruefe(pd && !pd->Wahl, "ganzen Bereich wählen: plugindaten wird nicht gewählt");
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
            if (pd) { pd->Wahl = true; kern_abhaengige_mitnehmen(K); }
            pruefe(pd && pd->Wahl, "einzeln anhaken: plugindaten bleibt gewählt");
            for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        }
    }
    rest_genannt("fremdordner", "ein Programm nennt ihn nur nebenbei");
    rest_genannt("gleich-a", "zwei Ordner gleich oft genannt - nicht raten");
    rest_genannt("gleich-b", "zwei Ordner gleich oft genannt - nicht raten");
    rest("geheimdaten", "verschlüsselte Datei ist kein lesbares Programm");
    rest("altrest", "kein Programm nennt ihn");
    rest_genannt("streit", "zwei Programme wählen denselben Ordner - nicht raten (Codex-Prüfung 155)");
    rest_genannt("einmal", "nur einmal genannt - zu wenig für eine Zuordnung (Codex-Prüfung 155)");
    rest("pakdaten", "PKG-App: Programm verschlüsselt (Grenze)");
    rest("webwz", "Programm liegt nicht auf der Konsole (Grenze)");
    {   /* NEU 2.0 (Wächter 26.12.2026): NextPort Store - /data/nextport gehört fest zur Kachel, der gemeinsame Ordner /data/pkg nie */
        eintrag *np = ordner("nextport"), *pk = ordner("pkg"), *kn = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->KachelId && !strcmp(f->KachelId, "PPSA13099")) kn = f; }
        pruefe(np && np->ToolKachel && np->ToolKachel->KachelId && !strcmp(np->ToolKachel->KachelId, "PPSA13099"),
               a_fmt(A0, "NextPort Store: /data/nextport gehört fest zu ihrer Kachel PPSA13099 (%s)", z(np)));
        bool pk_fremd = pk && !(pk->ToolKachel && pk->ToolKachel->KachelId && !strcmp(pk->ToolKachel->KachelId, "PPSA13099"))
                        && !(pk->Begleit && pk->Begleit->KachelId && !strcmp(pk->Begleit->KachelId, "PPSA13099")) && !strstr(z(pk), "NextPort");
        pruefe(pk_fremd, a_fmt(A0, "gemeinsamer Ordner /data/pkg steht nicht bei NextPort, obwohl ihr Programm ihn nennt (Bereich %d: %s)", pk ? pk->Kat : -1, z(pk)));
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        {   /* Haken auf den Block von NextPort - dieselbe Regel wie Fernseher und Browser (ablauf_block_setzen, Block-Schlüssel) */
            pliste teile = {0}; const char *bk = kn ? ablauf_block_schluessel(A0, kn) : NULL; bool pk_im_block = false;
            for (int i = 0; bk && i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; const char *s2 = ablauf_block_schluessel(A0, f);
                if (s2 && !strcmp(s2, bk)) { pl_add(A0, &teile, f); if (f == pk) pk_im_block = true; } }
            ablauf ab; memset(&ab, 0, sizeof ab); ab.K = K;
            if (teile.n) ablauf_block_setzen(&ab, &teile);
            pruefe(kn && np && np->Wahl && pk && !pk->Wahl && !pk_im_block,
                   a_fmt(A0, "Haken auf den Block NextPort: /data/nextport geht mit, /data/pkg nicht (Block %d Teile, nextport %d, pkg %d, pkg im Block %d)",
                         teile.n, np ? np->Wahl : -1, pk ? pk->Wahl : -1, pk_im_block));
        }
        for (int i = 0; i < K->Funde.n; i++) ((eintrag *)K->Funde.e[i])->Wahl = false;
        printf("INFO /data/pkg bei der vollständigen Bereinigung (intern): %s\n", pk && kern_komplett_dabei(K, pk, false, false) ? "dabei" : "nicht dabei");
    }
    {   /* NEU 2.0 (Wächter 30.12.2026): Prospero Horizon, PartyLink, BuzzCast - ihre Ordner stehen bei der App bzw. mit ihrem Namen da. Jede Minecraft-Welt
         * ist ein eigener roter Eintrag (allgemeine Regel aus 1.9: Dinge in "saves" einzeln), der Rest heißt Einstellungen */
        const eintrag *welt = NULL, *anm = NULL, *pl = NULL, *bc = NULL, *hx = NULL;
        #define BEI_HORIZON(f) ((f) && (f)->ToolKachel && (f)->ToolKachel->KachelId && !strcmp((f)->ToolKachel->KachelId, "PPSA99364"))
        for (int i = 0; i < K->Funde.n; i++) { const eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->PfadeBasis.n; j++) { const char *p = f->PfadeBasis.e[j];
                if (!strcmp(p, "/user/data/horizon/saves/Welt1")) welt = f;
                if (!strcmp(p, "/user/data/horizon/accounts")) anm = f;
                if (!strcmp(p, "/user/data/partylink")) pl = f;
                if (!strcmp(p, "/user/data/buzzcast-installer")) bc = f;
                if (!strcmp(p, "/user/data/horizonx")) hx = f; } }
        pruefe(BEI_HORIZON(welt) && kern_ampel(welt) == AMPEL_ROT && welt != anm && !welt->Wahl, a_fmt(A0, "Prospero Horizon: jede Welt einzeln, rot, bei der App (%s | %s)", z(welt), welt ? kern_folge(welt) : "-"));
        pruefe(BEI_HORIZON(anm) && strstr(z(anm), "Einstellungen"), a_fmt(A0, "Prospero Horizon: der übrige Ordner steht bei der App (%s | %s)", z(anm), anm ? kern_folge(anm) : "-"));
        pruefe(pl && kern_ampel(pl) == AMPEL_ROT && strstr(z(pl), "PartyLink") && strstr(z(pl), "PSN-Anmeldung"), a_fmt(A0, "PartyLink ohne Kachel: Name und Hinweis auf die Anmeldung, rot (%s)", z(pl)));
        pruefe(bc && kern_ampel(bc) == AMPEL_ROT && strstr(z(bc), "BuzzCast PS5 Installer") && strstr(z(bc), "deine ursprünglichen Programmdateien von PS5SX3"), a_fmt(A0, "BuzzCast ohne Kachel: Name und was darin liegt, rot (%s)", z(bc)));
        pruefe(hx && !hx->ToolKachel && !strstr(z(hx), "Horizon"), a_fmt(A0, "Gegenprobe: /data/horizonx gehört nicht zu Prospero Horizon (%s)", z(hx)));
        #undef BEI_HORIZON
    }
    {   /* NEU 2.1 (Wächter 01.01.2027): die neuen Apps - bei ihrer Kachel bzw. mit ihrem Namen, Eigenes rot; ähnliche Namen gehören nicht dazu */
        static const char *const pfade[] = { "/user/data/ek-java", "/user/data/JEK004-20270101.log", "/user/data/triaevum", "/user/data/fruitystation", "/user/data/switchstore",
                                             "/user/data/switchstore.conf", "/user/data/ps3store.conf", "/user/data/actionstore", "/user/data/ek-javax", "/user/data/JEK005-a.log" };
        enum { EK, JEK, TRI, FRU, SW, SWC, PS3, ACT, EKX, JEX, ANZ };
        const eintrag *n6[ANZ] = {0};
        for (int i = 0; i < K->Funde.n; i++) { const eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->PfadeBasis.n; j++) for (int x = 0; x < ANZ; x++) if (!strcmp(f->PfadeBasis.e[j], pfade[x])) n6[x] = f; }
        for (int x = 0; x < ANZ; x++) printf("INFO neu 2.1 %s: %s | Kachel %s | Ampel %d | %s\n", pfade[x], z(n6[x]), n6[x] && n6[x]->ToolKachel ? n6[x]->ToolKachel->KachelId : "-",
                                               n6[x] ? (int)kern_ampel(n6[x]) : -1, n6[x] ? kern_folge(n6[x]) : "-");
        #define BEI(f, id) ((f) && (f)->ToolKachel && (f)->ToolKachel->KachelId && !strcmp((f)->ToolKachel->KachelId, id))
        pruefe(BEI(n6[EK], "PPSA99879") && kern_ampel(n6[EK]) == AMPEL_ROT && !n6[EK]->Wahl, a_fmt(A0, "Exiled Kingdoms Recompiled: /data/ek-java steht bei der App, rot (%s)", z(n6[EK])));
        pruefe(n6[JEK] && strstr(z(n6[JEK]), "Exiled Kingdoms Recompiled"), a_fmt(A0, "loses Protokoll JEK004-*.log: Name der App (%s)", z(n6[JEK])));
        pruefe(n6[TRI] && kern_ampel(n6[TRI]) == AMPEL_ROT && strstr(z(n6[TRI]), "Majora's Mask 3D") && strstr(z(n6[TRI]), "Ocarina of Time 3D"), a_fmt(A0, "/data/triaevum ohne Kachel: Name und rot (%s)", z(n6[TRI])));
        pruefe(n6[FRU] && kern_ampel(n6[FRU]) == AMPEL_ROT && strstr(z(n6[FRU]), "FruityStation"), a_fmt(A0, "/data/fruitystation ohne Kachel: Name und rot (%s)", z(n6[FRU])));
        pruefe(BEI(n6[SW], "PPSA99420"), a_fmt(A0, "/data/switchstore steht beim installierten alten Switch Store (%s)", z(n6[SW])));
        pruefe(BEI(n6[SWC], "PPSA99420"), a_fmt(A0, "switchstore.conf steht auch beim Switch Store (%s)", z(n6[SWC])));
        pruefe(n6[PS3] && strstr(z(n6[PS3]), "ActionSTORE PS3"), a_fmt(A0, "ps3store.conf: Name (%s)", z(n6[PS3])));
        pruefe(n6[ACT] && strstr(z(n6[ACT]), "ActionSTORE"), a_fmt(A0, "/data/actionstore: Name (%s)", z(n6[ACT])));
        pruefe(n6[EKX] && !n6[EKX]->ToolKachel && !strstr(z(n6[EKX]), "Exiled") && n6[JEX] && !strstr(z(n6[JEX]), "Exiled"), a_fmt(A0, "Gegenprobe: ek-javax und JEK005 gehören nicht dazu (%s | %s)", z(n6[EKX]), z(n6[JEX])));
        #undef BEI
    }
    {   /* Selbstprüfung 27.12.2026 (K1): wie 1.9 - <Programmdatei>.prev steht für sich, nicht in der Zeile der Programmdatei */
        eintrag *up = NULL, *upv = NULL, *pm = NULL, *pmv = NULL, *al = NULL, *tw = NULL, *twv = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->Pfade.n; j++) { const char *p = f->Pfade.e[j];
                if (!strcmp(p, "/mnt/usb0/ps5upload.elf")) up = f;
                if (!strcmp(p, "/mnt/usb0/ps5upload.elf.prev")) upv = f;
                if (!strcmp(p, "/user/data/pldmgr/payloads/local/ps5upload")) pm = f;
                if (strstr(p, "/payloads/local/ps5upload/ps5upload.elf")) pmv = f;
                if (!strcmp(p, "/mnt/usb1/alleinwerk.elf.prev")) al = f;
                if (!strcmp(p, "/mnt/usb1/textwerk.elf")) tw = f;
                if (!strcmp(p, "/mnt/usb1/textwerk.elf.prev")) twv = f; } }
        pruefe(up && upv && up != upv && up->PfadeBasis.n == 1,
               a_fmt(A0, "USB: ps5upload.elf.prev steht wie in 1.9 für sich, nicht in der Zeile von ps5upload.elf (%s / %s)", z(up), z(upv)));
        pruefe(pm && !pmv && pm->PfadeBasis.n == 1, a_fmt(A0, "Payload Manager: .prev geht wie die Programmdatei mit dem ganzen Ordner (%s)", z(pm)));
        pruefe(al && al->PfadeBasis.n == 1, a_fmt(A0, "Gegenprobe: .prev ohne Programmdatei daneben bleibt für sich - nicht raten (%s)", z(al)));
        pruefe(tw && twv && tw != twv, a_fmt(A0, "Gegenprobe: .prev ohne Programmkopf (ELF/SELF) bleibt für sich (%s / %s)", z(tw), z(twv)));
    }
    {   /* Prüfung 750 Befund 12: .prev neben einer GESPERRTEN Programmdatei kommt in deren Zeile - und ist damit genauso gesperrt */
        eintrag *cl = NULL, *clv = NULL, *up = NULL;
        for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i];
            for (int j = 0; j < f->Pfade.n; j++) { const char *p = f->Pfade.e[j];
                if (!strcmp(p, "/mnt/usb2/ps5cleanup.elf")) cl = f;
                if (!strcmp(p, "/mnt/usb2/ps5cleanup.elf.prev")) clv = f;
                if (!strcmp(p, "/mnt/usb2/einzelwerk.elf")) up = f; } }
        pruefe(cl && clv && cl != clv && cl->Gesperrt && cl->PfadeBasis.n == 1,
               a_fmt(A0, "K1 wie 1.9: .prev neben gesperrter Programmdatei steht für sich (gesperrt %d, Pfade %d: %s)", cl ? cl->Gesperrt : -1, cl ? cl->PfadeBasis.n : -1, z(cl)));
        /* Befund 4: die Zeile mit angehängter .prev steht weiter bei den einzelnen Programmdateien (Gruppe 1) - nur Anzeige */
        kblock *bl = NULL; int nb = up ? kern_bloecke(K, A0, up->Kat, SORT_AZ, &bl) : 0, gr = -1;
        int tn = -1; const char *kt = "-";
        for (int i = 0; i < nb; i++) for (int j = 0; j < bl[i].teile.n; j++) if (bl[i].teile.e[j] == up) { gr = bl[i].gruppe; tn = bl[i].teile.n; kt = z(bl[i].kopf); }
        pruefe(gr == 1 && tn == 1 && up && up->PfadeBasis.n == 1, a_fmt(A0, "750-4 einzelwerk.elf: bei den einzelnen Programmdateien (Gruppe %d, %d Teile, Kopf %s, %d Blöcke)", gr, tn, kt, nb));
    }
    {   /* Prüfung 750 Befund 5: gemeinsame Ablagen kommen nie über den Namen fest an eine Kachel ("Games Hub" beginnt mit games, "Music" heißt so) */
        eintrag *gm = ordner("games"), *mu = ordner("music");
        bool gm_ok = gm && !(gm->ToolKachel && gm->ToolKachel->KachelId && !strcmp(gm->ToolKachel->KachelId, "PPSA77051"));
        bool mu_ok = mu && !(mu->ToolKachel && mu->ToolKachel->KachelId && !strcmp(mu->ToolKachel->KachelId, "PPSA77052"));
        pruefe(gm_ok && mu_ok, a_fmt(A0, "750-5 /data/games und /data/music nicht fest bei Games Hub bzw. Music (%s / %s)", z(gm), z(mu)));
    }
    eintrag *hb = ordner("homebrew");
    pruefe(!hb || !strstr(z(hb), "gehört zu sammler"), "Sammelordner homebrew wird nie einem Programm zugeordnet");
    {   /* NEU 1.8 (#1391: 18 Minuten Programme lesen von einem langsamen USB-Stick): ist die Lesezeit um, hört das Lesen auf, steht im
         * Protokoll, und aus nicht Gelesenem wird nichts zugeordnet */
        setenv("TEST_REZ_ZEIT_MS", "0", 1);
        kern_suche_funde(K);
        unsetenv("TEST_REZ_ZEIT_MS");
        rest_genannt("altrest", "1.8 (#1391, Prüfung 660 P3-2): Lesezeit um - keine Aussage \"von keinem Programm genannt\"");
        eintrag *mw = ordner("meinwz");
        pruefe(K->MESS_REZ_VOLL == 3 && K->MESS_REZ_DATEIEN <= 1 && (!mw || !strstr(z(mw), "gehört zu meinwerkzeug")),
               a_fmt(A0, "1.8 (#1391): Lesezeit um - Lesen hört auf (Merker %d, %d Dateien), meinwz nicht zugeordnet (%s)", K->MESS_REZ_VOLL, K->MESS_REZ_DATEIEN, z(mw)));
        kern_suche_funde(K);
        pruefe(K->MESS_REZ_VOLL != 3 && ordner("meinwz") && strstr(z(ordner("meinwz")), "gehört zu meinwerkzeug"),
               a_fmt(A0, "1.8 (#1391): ohne Grenze wieder alles gelesen und zugeordnet (Merker %d)", K->MESS_REZ_VOLL));
    }
    gleichzeitig();
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
