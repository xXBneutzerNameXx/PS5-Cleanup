/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Vorschau am PC, Hauptschleife.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== Vorschau am PC: Ablauf aus einer Datei */
#ifdef VORSCHAU
static FILE *skript; static Uint32 skript_warte = 0;
static void bild_speichern(const char *name)
{
#ifdef VORSCHAU
    { char tp[512]; snprintf(tp, sizeof tp, "%s_texte.txt", name); vt_texte = fopen(tp, "w"); }
#endif
    zeichnen();
#ifdef VORSCHAU
    if (vt_texte) { fclose(vt_texte); vt_texte = NULL; }
#endif
    char p[512]; snprintf(p, sizeof p, "%s.bmp", name);
    ziel_speichern_bmp(p);   /* NEU 1.9: so, wie es am Fernseher erscheint (gespiegelt bei Arabisch) */
    printf("VORSCHAU Bild %s\n", p);
}
static void *skript_fehler(void *p)   /* NEU 1.0.8 (K5): Fehlerseite in der PC-Vorschau ansehen - Aufbau wie in ablauf_starte, Beispiel-Fehler */
{
    (void)p;
    char t[1024];
    snprintf(t, sizeof t, "%s%s%s%s%s", T("Es ist ein Fehler aufgetreten:\n", "An error occurred:\n"),
             T("Ordner nicht lesbar: /user/app/PPSA01650 (Beispiel aus der PC-Vorschau)", "Folder not readable: /user/app/PPSA01650 (example from the PC preview)"),
             T("\n\nDas Protokoll liegt hier:\n", "\n\nThe log is here:\n"), A.protokoll_datei ? A.protokoll_datei : "",
             T("\n\nBitte diese Datei bei einer Fehlermeldung mitschicken.", "\n\nPlease attach this file when reporting the problem."));
    ui_fehler(NULL, t);
    return NULL;
}
static void *skript_medium(void *x)   /* NEU 1.3 (Plan S5, PC-Vorschau): wie medium_loeschen den Auftrag an die TV-App geben */
{
    int e = 0; char g[200] = ""; int r = hg_md_auftrag((const char *)x, &e, g, sizeof g);
    printf("VORSCHAU MEDIUM %s: r=%d e=%d (%s)\n", (const char *)x, r, e, g); free(x); return NULL;
}
static void skript_schritt(void)
{
    if (!skript || SDL_GetTicks() < skript_warte) return;
    char z[512];
    for (;;) {
        if (!fgets(z, sizeof z, skript)) { fclose(skript); skript = NULL; laeuft = false; return; }
        size_t l = strlen(z); while (l && (z[l - 1] == '\n' || z[l - 1] == '\r')) z[--l] = 0;
        if (!l || z[0] == '#') continue;
        if (!strncmp(z, "TASTE ", 6)) { taste(tasten_name(z + 6)); skript_warte = SDL_GetTicks() + 60; return; }
        if (!strncmp(z, "WARTELOESCHEN ", 14)) {   /* 1.0.8 (4.5): bis der Kern beim Eintrag n ist (oder nichts mehr läuft) */
            if (G.beschaeftigt && A.lf_nr < atoi(z + 14)) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strcmp(z, "HALTE KREIS")) { kreis_seit = SDL_GetTicks(); if (!kreis_seit) kreis_seit = 1; skript_warte = SDL_GetTicks() + 60; return; }   /* 1.0.8 (4.5): ○ halten (Anhalten) */
        if (!strncmp(z, "HALTE X", 7)) {   /* NEU 1.0.8 (4.4): ✕ halten (Bestätigen); "HALTE X 700" = nach 700 ms weiter im Skript, der Kreis läuft weiter */
            halten_start(); int ms = atoi(z + 7); skript_warte = SDL_GetTicks() + (Uint32)(ms > 0 ? ms : HALTEN_MS + 400); return;
        }
        if (!strcmp(z, "LASSE X")) { halten_ende(); skript_warte = SDL_GetTicks() + 60; return; }   /* NEU 1.0.8 (5.1a): ✕ vor 1,5 s loslassen */
        if (!strncmp(z, "TEXT ", 5)) {   /* 1.0.8: "TEXT @WORT" = LÖSCHEN/DELETE je Sprache, "TEXT @KLEIN" = dasselbe klein (falsch) */
            const char *w = !strcmp(z + 5, "@WORT") ? T("LÖSCHEN", "DELETE") : !strcmp(z + 5, "@KLEIN") ? T("löschen", "delete") : z + 5;
            pthread_mutex_lock(&G.m); snprintf(G.eingabe, sizeof G.eingabe, "%.*s", (int)sizeof G.eingabe - 1, w); pthread_mutex_unlock(&G.m); tastatur_offen = false; return; }
        if (!strncmp(z, "BILD ", 5)) { bild_speichern(z + 5); return; }
        if (!strncmp(z, "DATEI ", 6)) { FILE *d = fopen(z + 6, "w"); if (d) fclose(d); continue; }   /* NEU 2.0 (Prüfung 751 Nr. 6): Zeichen an die TV-App (Bild und Daten sind fertig) */
#ifdef VORSCHAU   /* NEU 1.8 (Vergleich Browser/Fernseher, da_Chris86 09.12.2026): "JSON <pfad>" - was der Browser jetzt bekäme (/zustand, /liste) */
        if (!strncmp(z, "JSON ", 5)) {
            arena *alt = fa; fa = arena_oberflaeche(arena_neu());   /* wie fern_daten() */
            char *lj = fd_liste_ok() ? fd_liste_json() : NULL, *zj = fd_zustand_json(); char pf[600];
            arena_frei(fa); fa = alt; ablauf_texte_frei(&A);
            snprintf(pf, sizeof pf, "%s_z.json", z + 5); FILE *fz = fopen(pf, "wb"); if (fz) { if (zj) fputs(zj, fz); fclose(fz); }
            snprintf(pf, sizeof pf, "%s_l.json", z + 5); FILE *fl = fopen(pf, "wb"); if (fl) { if (lj) fputs(lj, fl); fclose(fl); }
            free(zj); free(lj); continue;
        }
#endif
        if (!strncmp(z, "MEDIUM ", 7)) {   /* NEU 1.3 (Plan S5): Übergabe an die TV-App prüfen - "MEDIUM /av_contents/..." im eigenen Faden */
            char *d = strdup(z + 7); pthread_t th;
            if (d && !pthread_create(&th, NULL, skript_medium, d)) pthread_detach(th); else free(d);
            continue;
        }
        if (!strcmp(z, "FEHLER")) { pthread_t th; if (!pthread_create(&th, NULL, skript_fehler, NULL)) pthread_detach(th); skript_warte = SDL_GetTicks() + 60; return; }   /* 1.0.8 (K5) */
        if (!strncmp(z, "WARTE ", 6)) { skript_warte = SDL_GetTicks() + (Uint32)atoi(z + 6); return; }
        if (!strcmp(z, "WARTEFREI")) {   /* bis keine Arbeit mehr läuft und die Größen gezählt sind */
            if (G.beschaeftigt || G.art != D_KEINER || (A.hintergrund && A.hg_n < A.hg_gesamt)) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 100; return; }
            continue;
        }
        if (!strcmp(z, "WARTESUCHE")) {   /* NEU 1.0.8 (PS5-Test 07.11.2026): bis das Nachschauen fertig ist - die Größen dürfen noch gezählt werden */
            if (G.beschaeftigt || G.art != D_KEINER) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strcmp(z, "WARTEDIALOG")) {
            if (G.art == D_KEINER || G.dlg_nr != dlg_gesehen || SDL_GetTicks() - dlg_seit < 450) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 100; return; }
            continue;
        }
        /* NEU 1.0.9: Bedienung im Browser in der PC-Vorschau (test/kern/lauf_fern_vorschau.sh) */
        if (!strcmp(z, "WARTEBROWSER")) { if (!fern_aktiv(3000)) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; } continue; }
        if (!strncmp(z, "WARTEZEILE ", 11)) {   /* bis diese Zeile im Protokoll steht (der Browser hat etwas getan) */
            bool da = false; pthread_mutex_lock(&G.m); for (int i = 0; i < G.log_n && !da; i++) if (strstr(G.log[i], z + 11)) da = true; pthread_mutex_unlock(&G.m);
            if (!da) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strncmp(z, "WARTEDATEI ", 11)) {   /* bis die Gegenstelle (Test) diese Datei angelegt hat */
            struct stat st;
            if (stat(z + 11, &st) != 0) { fseek(skript, -(long)strlen(z) - 1, SEEK_CUR); skript_warte = SDL_GetTicks() + 50; return; }
            continue;
        }
        if (!strncmp(z, "CONTROLLER ", 11)) { int tc = tasten_name(z + 11); if (!tv_vorrang(tc)) taste(tc); skript_warte = SDL_GetTicks() + 60; return; }   /* wie ein Druck am Controller */
        if (!strcmp(z, "ENDE")) { laeuft = false; return; }
    }
}
#endif

#ifdef ANZEIGE
#include "../anzeige.h"   /* NEU 1.3 (Hintergrundbetrieb): TV-App ohne Kern - zeigt und bedient den Hintergrund */
#endif
/* =================================================================== Hauptschleife */
/* NEU 2.0 (da_Chris86 27.12.2026 10:46: "Wenn ich der Konsole den Befehl gebe, die App zu schließen, dann soll sich die App auch schließen"):
 * über das PS-Menü geschlossen (oder abgestürzt) endet die App ohne Abmeldung - der Hintergrund lief weiter und zeigte beim nächsten Öffnen die
 * alte Stelle. Jetzt: ist ihr Prozess weg (zweimal gesehen) oder ein anderer, geht es zurück auf die Startseite, nichts ist mehr angehakt; ein
 * Nachschauen wird abgebrochen, die Rückfrage vor dem Löschen mit "Zurück" beantwortet. Bleibt die App APP_ZU_MS lang zu, beendet sich PS5
 * Cleanup ganz (wie "Beenden"). Weiter läuft es: bei Löschen/Sichern/Zurückholen - das Ergebnis steht beim nächsten Öffnen da -, solange ein
 * Handy oder PC es im Browser bedient, im Ruhemodus (der Prozess bleibt) und wenn sich nicht feststellen lässt, ob die App läuft.
 * Prüfung 755: Rückfragen VOR dem Löschen (auch M.2, vollständige Bereinigung, Deinstallieren) werden mit "Zurück" beantwortet, nie mit Ja; eine
 * Rückmeldeseite, nach der noch etwas aussteht (Beenden, Neustart), bleibt stehen; ein ladendes Update wird abgewartet. */
#define APP_ZU_MS 30000
static void app_zurueck_zum_anfang(void)
{
    if (si_offen) sp_schliessen();
    optionen_offen = protokoll_offen = fern_info_offen = tastatur_offen = false;
    memset(&RM, 0, sizeof RM); if (UPD.stand != 1) UPD.offen = false;
    GESUCHT = false; AUSWAHL_OFFEN = false; deinst_kette = 0; hinweis_bis = 0; kreis_seit = 0; x_seit = 0; dlg_scroll = 0;
    neu_zeichnen();
}
static void app_zu_pruefen(void)
{
    static Uint32 naechste, zu_seit; static int pid, fehlt; static bool zu, anfang, ergebnis;   /* anfang: Zurücksetzen steht aus; ergebnis: erst zeigen */
    Uint32 j = SDL_GetTicks(), z = __atomic_load_n(&tv_zuletzt, __ATOMIC_ACQUIRE);
    if (!pid && !z) return;                                            /* noch nie eine App (nur ELF/Browser) */
    if ((Sint32)(j - naechste) >= 0) {
        naechste = j + (z && j - z < 1200 && !zu ? 1000 : 300);        /* meldet sie sich, reicht einmal je Sekunde */
        int p = plattform_app_prozess();
        if (p > 0) {
            if (zu) ui_log(NULL, TP("Die App PS5 Cleanup ist wieder geöffnet.", "The PS5 Cleanup app is open again."));
            else if (pid && p != pid && !fern_geraet_aktiv(20000)) { anfang = true; ui_log(NULL, TP("Die App PS5 Cleanup wurde geschlossen und gleich wieder geöffnet – es geht von vorn los.", "The PS5 Cleanup app was closed and reopened right away – starting over.")); }
            if (zu && anfang && fern_geraet_aktiv(20000)) anfang = false;   /* am Handy/PC ging es inzwischen weiter - nicht später noch zurücksetzen */
            ergebnis = false; pid = p; fehlt = 0; zu = false;
        } else if (p == 0 && pid && !zu && ++fehlt >= 2) {
            zu = anfang = true; zu_seit = j;
            ui_log(NULL, TP("Die App PS5 Cleanup wurde geschlossen.", "The PS5 Cleanup app was closed."));
        }
    }
    if (!anfang && !zu) return;
    if (fern_geraet_aktiv(20000)) { zu_seit = j; return; }             /* am Handy/PC bedient: nichts verstellen, nicht beenden */
    if (anfang) {
        bool vor_dem_loeschen_ = (G.art == D_WAHL || G.art == D_TEXT) && !A.loescht && !loeschseite && !nach_loeschen &&
                                 (auftrag_jetzt == AUF_AUSWAHL || auftrag_jetzt == AUF_KOMPLETT || auftrag_jetzt == AUF_DEINST);
        if (G.beschaeftigt && RW.offen) sp_schliessen();               /* Zurückholen wartet nur auf die Auswahl - nichts läuft */
        else if (G.beschaeftigt && vor_dem_loeschen_) { if (!G.beantwortet) antworten(false, false); }
        else if (G.beschaeftigt && auftrag_jetzt == AUF_SUCHEN && !nach_loeschen && !sl_da()) { if (A.abbrechbar && !K->abbruch) K->abbruch = true; }
        else if (G.beschaeftigt && auftrag_jetzt == AUF_VORSCHAU) { }  /* kurze Rechnung: gleich fertig */
        else if (G.beschaeftigt || G.art != D_KEINER || (RM.offen && RM.aktion) || nach_aktion) { anfang = false; ergebnis = true; }   /* echte Arbeit oder ihr Ergebnis: stehen lassen */
        else { anfang = false; app_zurueck_zum_anfang(); }
        return;
    }
    static Uint32 ende_ms; if (!ende_ms) {
        ende_ms = APP_ZU_MS;
#ifdef VORSCHAU
        if (getenv("VORSCHAU_APP_ZU_MS")) ende_ms = (Uint32)atoi(getenv("VORSCHAU_APP_ZU_MS"));
#endif
    }
    if (zu && !ergebnis && !G.beschaeftigt && G.art == D_KEINER && !nach_aktion && !RM.offen && UPD.stand != 1 && j - zu_seit >= ende_ms) {
        ui_log(NULL, TP("PS5 Cleanup beendet sich, weil die App geschlossen wurde. Die Kachel startet es wieder.", "PS5 Cleanup quits because the app was closed. The tile starts it again."));
        laeuft = false;
    }
}
static int programm(void)
{
#ifdef HINTERGRUND   /* NEU 1.3 (Probe Hintergrundbetrieb, da_Chris86 18.11.2026): ohne Bild und ohne Controller - nur Kern, Ablauf und Browser */
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("PS5 Cleanup: SDL_Init: %s\n", SDL_GetError()); return 1; }
#else
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) { printf("PS5 Cleanup: SDL_Init: %s\n", SDL_GetError()); return 1; }
#endif
    fenster = SDL_CreateWindow(FENSTER_TITEL, 0, 0, BREITE, HOEHE, 0);
    if (!fenster) { printf("PS5 Cleanup: SDL_CreateWindow: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    ziel = SDL_GetWindowSurface(fenster);
    if (!ziel) { printf("PS5 Cleanup: SDL_GetWindowSurface: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    stbtt_InitFont(&font[4], schrift_normal, stbtt_GetFontOffsetForIndex(schrift_normal, 0));
    stbtt_InitFont(&font[5], schrift_fett, stbtt_GetFontOffsetForIndex(schrift_fett, 0));
    /* NEU 1.1: Inter; lässt sie sich nicht öffnen, DejaVu an ihrer Stelle (nie ohne Schrift) */
    if (!stbtt_InitFont(&font[0], schrift_inter, 0)) font[0] = font[4];
    if (!stbtt_InitFont(&font[1], schrift_inter_fett, 0)) font[1] = font[5];
    if (!stbtt_InitFont(&font[2], schrift_inter_halb, 0)) font[2] = font[0];
    if (!stbtt_InitFont(&font[3], schrift_inter_extra, 0)) font[3] = font[1];
#ifdef GPU
    if (!plattform_gpu_start()) { printf("PS5 Cleanup: Grafikchip: kein GL-Kontext\n"); SDL_Quit(); return 1; }
    { float sk = plattform_gpu_skala(); if (!gz_start(BREITE, HOEHE, (int)(BREITE * sk + .5f), (int)(HOEHE * sk + .5f), glyph_hoch)) { printf("PS5 Cleanup: Grafikchip: %s\n", gz_fehler()); plattform_protokoll_zeile(gz_fehler()); SDL_Quit(); return 1; } }
#endif
    logo_laden();
#ifndef HINTERGRUND
    pad_oeffnen();
#endif

    sp_setzen(plattform_englisch() ? sp_aus_kuerzel(plattform_sprache_kuerzel()) : SP_DE);   /* NEU 1.5: auch es/pt */
    plattform_konsole(&KI);
    plattform_absturzmelder(SP_EN ? "PS5 Cleanup " VERSION_TEXT_EN : "PS5 Cleanup " VERSION_TEXT);   /* 1.0.6 Fix: ab hier jeder Absturz als Benachrichtigung + Protokoll (1.0.8: in der eingestellten Sprache) */
#ifdef MITSCHNITT
    ms_oeffnen();                                 /* NEU 1.0.8 (2.7): vor dem ersten Zugriff - so steht alles im Mitschnitt */
#endif
    K = kern_neu(app_zugriff());
    K->appinfo_lesen = plattform_appinfo_lesen;   /* NEU 1.0.7 (02.11.2026): Zuordnungen und kaputte Zusatzinhalt-Angaben aus appinfo.db (nur lesen) */
    /* Codex-Prüfungen 74/75: der Ordner der Test-Fassung an jedem möglichen Ort - in jeder Fassung, auch wenn der Mitschnitt diesmal nicht geht */
    for (size_t i = 0; i < sizeof TEST_ORDNER_ORTE / sizeof TEST_ORDNER_ORTE[0]; i++) sl_add(K->a, &K->TEST_ORDNER, TEST_ORDNER_ORTE[i]);
#ifdef MITSCHNITT
    if (ms_f) {
        K->appinfo_lesen = ms_appinfo_lesen;
        zugriff_mitschnitt_zustand = ms_db_zustand;
    }
#endif
#ifdef KERN_LOESCHEN
    K->simulation = false;                                  /* Release-Bau: löscht wirklich (nach Bestätigung) */
#else
    K->simulation = true;                                   /* dieser Bau löscht nie */
#endif
    K->MODELL_TYP = kern_modell_typ(K->a, KI.modell); K->MODELL_DIGITAL = kern_modell_digital(K->a, KI.modell); K->MODELL_NR = KI.modell;   /* NEU 1.5: genauer Name */
    K->DDD_BEKANNT = KI.ddd_bekannt; K->DDD_STATUS = KI.ddd;
    ablauf_ui ui = { ui_wahl, ui_text, ui_log, ui_stand, ui_fertig, ui_fehler, ui_liste_neu, NULL, ui_si_meldung, ui_rueck };   /* ui_rueck: NEU 1.9 (D4) */   /* ui_si_meldung: NEU 1.9 */
    ablauf_init(&A, K, &ui); ablauf_version = VERSION_HAUPT;
    K->melde = ui_log; K->melde_ctx = NULL;
    A.groesse_neu = groesse_neu_app; A.groesse_ctx = NULL;
    A.neue_verbindung = neue_verbindung;
#ifdef KERN_LOESCHEN
    A.protokoll_datei = T("in der Protokoll-Ansicht (Options) – als Datei auf dem USB-Laufwerk oder im Ordner /data/PS5-Cleanup-Logs", "in the log view (Options) – as a file on the USB drive or in the folder /data/PS5-Cleanup-Logs")   /* 1.7 (Prüfung 635): die Datei entsteht seit 1.6 schon beim Start */;
#else
    A.protokoll_datei = T("in der Protokoll-Ansicht (Options) – diese Fassung speichert es nicht als Datei", "in the log view (Options) – this version does not save it as a file");   /* Prüfung p8, Befund 6 */
#endif
#ifdef NUR_LESEN
    sim_hinweis_setzen();
    ui_log(NULL, VERB(K->a, "PS5 Cleanup ", VERSION_ANZEIGE, " (", plattform_name(), ") - ", TP("TEST: NUR LESEN", "TEST: READ ONLY")));
#elif defined(KERN_LOESCHEN)
    ui_log(NULL, VERB(K->a, "PS5 Cleanup ", VERSION_ANZEIGE, " (", plattform_name(), ")"));
#else
    ui_log(NULL, VERB(K->a, "PS5 Cleanup ", VERSION_ANZEIGE, " (", plattform_name(), ") - SIMULATION"));
#endif

    /* 02.11.2026 (da_Chris86 15:44/15:45): die Protokoll-Datei begann erst direkt vor dem ersten Löschen (protokoll_beginnen).
     * Seit 1.6 legt der Start sie schon an (auf dem USB-Laufwerk, "Protokoll auf dem USB-Laufwerk gespeichert" gleich nach der ersten Zeile);
     * protokoll_beginnen setzt sie vor dem Löschen fort bzw. legt sie an, wenn der Start keine anlegen konnte. 1.7: Kommentar angepasst (Prüfung 635). */
    A.vor_selbstweg = vor_selbstweg_app; A.vor_selbstweg_ctx = NULL;
    upd_starten();   /* NEU 1.0.9: Update-Hinweis - fragt im Hintergrund, die Oberfläche wartet nicht darauf */
    {   /* NEU 1.1: Schriften und Bilder der App für die Browserseite (Abbild der App) */
        static const fern_datei_t D[] = {
            { "inter0.otf", "font/otf", schrift_inter, schrift_inter_ende }, { "inter1.otf", "font/otf", schrift_inter_fett, schrift_inter_fett_ende },
            { "inter2.otf", "font/otf", schrift_inter_halb, schrift_inter_halb_ende }, { "inter3.otf", "font/otf", schrift_inter_extra, schrift_inter_extra_ende },
            { "dv0.ttf", "font/ttf", schrift_normal, schrift_normal_ende }, { "dv1.ttf", "font/ttf", schrift_fett, schrift_fett_ende },   /* NEU 1.9: Arabisch wie am Fernseher (DejaVu) */
            { "hg.png", "image/png", b11_hintergrund, b11_hintergrund_ende }, { "banner.jpg", "image/jpeg", b11_banner, b11_banner_ende },
            { "logo.png", "image/png", b11_logo, b11_logo_ende },
            { "k0.png", "image/png", b11_k_ps5_lw, b11_k_ps5_lw_ende }, { "k1.png", "image/png", b11_k_ps5_dig, b11_k_ps5_dig_ende },
            { "k2.png", "image/png", b11_k_slim_lw, b11_k_slim_lw_ende }, { "k3.png", "image/png", b11_k_slim_dig, b11_k_slim_dig_ende },
            { "k4.png", "image/png", b11_k_pro_lw, b11_k_pro_lw_ende }, { "k5.png", "image/png", b11_k_pro_dig, b11_k_pro_dig_ende },
            { "tp.png", "image/png", b11_touchpad, b11_touchpad_ende },   /* NEU 1.9: Touchpad (Backup-Pille) */
            { "g0.png", "image/png", b11_s_spiele_g, b11_s_spiele_g_ende }, { "g1.png", "image/png", b11_s_apps_g, b11_s_apps_g_ende },
            { "g2.png", "image/png", b11_s_spielst_g, b11_s_spielst_g_ende }, { "g3.png", "image/png", b11_s_troph_g, b11_s_troph_g_ende },
            { "g4.png", "image/png", b11_s_bilder_g, b11_s_bilder_g_ende }, { "g5.png", "image/png", b11_s_sonst_g, b11_s_sonst_g_ende },
            { "g6.png", "image/png", b11_s_jb_g, b11_s_jb_g_ende },
            /* NEU 2.0 (Bildschärfe 26.12.2026): s0..s6 sind dieselben großen Symbole (264 x 220) - das kleine 40 x 34 war im Browser auf 4K verwaschen */
            { "s0.png", "image/png", b11_s_spiele_g, b11_s_spiele_g_ende }, { "s1.png", "image/png", b11_s_apps_g, b11_s_apps_g_ende },
            { "s2.png", "image/png", b11_s_spielst_g, b11_s_spielst_g_ende }, { "s3.png", "image/png", b11_s_troph_g, b11_s_troph_g_ende },
            { "s4.png", "image/png", b11_s_bilder_g, b11_s_bilder_g_ende }, { "s5.png", "image/png", b11_s_sonst_g, b11_s_sonst_g_ende },
            { "s6.png", "image/png", b11_s_jb_g, b11_s_jb_g_ende } };
        fern_dateien(D, (int)(sizeof D / sizeof D[0]));
    }
    fern_einrichten(fern_log, neu_zeichnen);
#ifndef PS5_APP
    fern_hgbild_quelle(hgbild_laden_datei);   /* NEU 2.0: Spielbild für den Hintergrund der App */
#endif   /* NEU 1.0.9: Bedienung im Browser - ab dem Start an (da_Chris86 08.11.2026: "Immer gleich an") */
    /* NEU 2.0 (Prüfung 771 P2-1): auch Fragen und Nachschauen zählen über einen Neustart hinweg weiter - eine offen gebliebene TV-App (auch einer älteren Fassung) kann mit
     * ihren alten Nummern hier nichts mehr treffen */
    if (!such_nr) such_nr = zaehler_anfang();
    if (!G.dlg_nr) { G.dlg_nr = zaehler_anfang(); dlg_gesehen = G.dlg_nr; }
    { char ff[160] = ""; if (!fern_starten(SP_EN, ff, sizeof ff)) ui_log(NULL, VERB(K->a, TP("Browser-Bedienung nicht verfügbar: ", "Browser control not available: "), ff)); }
#ifdef HINTERGRUND
    {   /* NEU 1.3 (Probe): ohne Bild sieht man sonst nicht, dass PS5 Cleanup läuft */
        char ad[64]; fern_adresse(ad, sizeof ad);
        plattform_melden(ad[0] ? VERB(K->a, T("PS5 Cleanup läuft im Hintergrund – im Browser: ", "PS5 Cleanup is running in the background – in the browser: "), ad)
                               : T("PS5 Cleanup läuft im Hintergrund – Browser-Bedienung nicht verfügbar", "PS5 Cleanup is running in the background – browser control not available"));
    }
#endif
#ifdef MITSCHNITT
    if (ms_f) A.vor_neusuche = ms_neusuche;      /* NEU 1.0.8 (Codex-Prüfung 74): das Nachschauen nach dem Löschen als eigene Suche */
#endif
    A.sichtbar = spiele_sichtbar;   /* NEU 2.1 (F-126) */
    A.vor_loeschen = vor_dem_loeschen; A.vor_loeschen_ctx = NULL;   /* 02.11.2026: nur noch das Protokoll - keine Datenbank-Sicherung */
    fern_speicher_belegt = basis_speicher_belegt;   /* F-143: die Bilder für Browser und TV-App zählen zur Speichergrenze */
    plattform_md_bereit = hg_md_bereit; plattform_md_auftrag = hg_md_auftrag;   /* NEU 1.3 (Plan S5): nur die Fassung HINTERGRUND fragt danach (plattform_ps5.c) */
    plattform_meldung = ui_meldung;   /* NEU 1.0.7: jeder Schritt der Sony-Deinstallation ins Protokoll */
#ifdef PRUEFLAUF
    starte(AUF_SUCHEN);                  /* Prüflauf: Nachschauen beginnt von selbst (nur lesen) */
#endif
    while (laeuft) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: if (!G.beschaeftigt) laeuft = false; break;
            case SDL_CONTROLLERDEVICEADDED: pad_oeffnen(); neu_zeichnen(); break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) { SDL_GameControllerClose(pad); pad = NULL; kreis_seit = 0; }
                neu_zeichnen(); break;
            case SDL_CONTROLLERBUTTONDOWN: {
                int t = tastennr(e.cbutton.button);
                if (tv_vorrang(t)) { if (e.cbutton.button < SDL_CONTROLLER_BUTTON_MAX) tv_geschluckt[e.cbutton.button] = true; break; }   /* NEU 1.0.9 */
                pad_ereignis(t, true, false); break;   /* ○ erst beim Loslassen, ✕ auf "Löschen" gehalten (NEU 1.3: gemeinsam mit der TV-App) */
            }
            case SDL_CONTROLLERAXISMOTION: {   /* NEU 1.1: L2/R2 sind bei SDL Achsen - beim Durchdrücken einmal auslösen */
                static bool gedrueckt[2];
                int i = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0 : e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : -1;
                if (i < 0) break;
                if (!gedrueckt[i] && e.caxis.value > 20000) { gedrueckt[i] = true; int t = i ? T_R2 : T_L2; if (!tv_vorrang(t)) taste(t); }
                else if (gedrueckt[i] && e.caxis.value < 8000) gedrueckt[i] = false;
                break;
            }
            case SDL_CONTROLLERBUTTONUP:
                if (e.cbutton.button < SDL_CONTROLLER_BUTTON_MAX && tv_geschluckt[e.cbutton.button]) { tv_geschluckt[e.cbutton.button] = false; break; }   /* NEU 1.0.9: gehört zur verbrauchten Taste */
                { int t = tastennr(e.cbutton.button); if (t == T_KREIS || t == T_X) pad_ereignis(t, false, false); }
                break;
#ifdef VORSCHAU   /* Codex-Prüfung 79: Tasten der PC-Tastatur nur in der PC-Vorschau. Auf der PS5 kam von einer USB-Tastatur, die während des
                  * Haltens auf "Löschen" abgezogen wird, kein Loslassen - das Halten hätte trotzdem bestätigt. Eintippen über Sonys Tastatur
                  * (SDL_TEXTINPUT, darunter) bleibt. */
            case SDL_KEYUP:     /* nur zum Testen am PC */
                if (e.key.keysym.sym == SDLK_RETURN) halten_ende();
                break;
            case SDL_KEYDOWN:   /* nur zum Testen am PC */
                if (e.key.repeat) break;
                switch (e.key.keysym.sym) {
                case SDLK_RETURN: if (!halten_start()) taste(T_X); break; case SDLK_ESCAPE: taste(T_KREIS); break;
                case SDLK_s: taste(T_QUADRAT); break; case SDLK_t: taste(T_DREIECK); break; case SDLK_o: taste(T_OPTIONS); break;
                case SDLK_UP: taste(T_HOCH); break; case SDLK_DOWN: taste(T_RUNTER); break; case SDLK_LEFT: taste(T_LINKS); break; case SDLK_RIGHT: taste(T_RECHTS); break;
                default: break;
                }
                break;
#endif
            case SDL_TEXTINPUT:
                pthread_mutex_lock(&G.m); strncat(G.eingabe, e.text.text, sizeof G.eingabe - strlen(G.eingabe) - 1); pthread_mutex_unlock(&G.m);
                neu_zeichnen(); break;
            default: break;
            }
        }
        if (tastatur_offen) {
            bool sichtbar = SDL_IsScreenKeyboardShown(fenster);
            if (sichtbar) tastatur_gesehen = true;
            if ((tastatur_gesehen && !sichtbar) || (!tastatur_gesehen && SDL_GetTicks() - tastatur_seit > 3000)) {
                tastatur_offen = false; SDL_StopTextInput();
                if (!tastatur_gesehen && !G.eingabe[0]) kurz(T("Die Tastatur ließ sich nicht öffnen.", "The keyboard could not be opened."));
                else dlg_fokus = 2;        /* nach dem Eintippen steht der Fokus auf OK */
                neu_zeichnen();
            }
        }
#ifdef PRUEFLAUF
        if (pruef_fertig_ab && !G.beschaeftigt && SDL_GetTicks() - pruef_fertig_ab > 15000) laeuft = false;   /* zurück zum Home-Menü */
#endif
        if (KB.auto_an && G.art != D_KEINER && !G.beantwortet && SDL_GetTicks() - dlg_seit >= 150) komplett_auto();   /* NEU 1.1 (Entwurf 3b) */
        if (G.dlg_nr != dlg_gesehen) { dlg_gesehen = G.dlg_nr; dlg_fokus = 0; dlg_scroll = 0; dlg_seit = SDL_GetTicks(); neu_zeichnen();   /* neue Frage: sicherer Knopf */
            if (bestaetigen_aktiv()) { hinweis_bis = 0; x_seit = 0; }   /* NEU 1.0.8 (4.4): die Seite beginnt ohne alte Meldung */
            if (G.art == D_FERTIG) { hinweis_bis = 0; loeschseite = false; lz_n = 0; nach_loeschen = true; }   /* 4.5; Codex-Prüfung 76: danach sucht der Kern neu - keine alten Einträge mehr zeigen */
            if (G.art == D_WAHL || G.art == D_FEHLER) hinweis_bis = 0;   /* NEU 1.0.8 (K5): neue Frage - eine alte Meldung (z. B. "Testmodus aus ...") läge sonst auf der Karte */
#ifdef MITSCHNITT
            ms_taste();                            /* NEU 1.0.8 (2.7): jede neue Frage als Bild */
#endif
        }
        if (kreis_seit && kreis_vom_fern && SDL_GetTicks() - kreis_fern_puls > FERN_PULS_MS) { kreis_seit = 0; kreis_vom_fern = false; neu_zeichnen(); }   /* NEU 1.3: TV-App weg - nichts auslösen */
        if (kreis_seit) { if (!OHNE_BILD && SDL_GetTicks() - bild_zeit >= 16) neu_zeichnen();   /* 1.4: Ring beim Halten flüssig (vorher 33 ms) */ if (SDL_GetTicks() - kreis_seit >= 1000) { kreis_seit = 0; kreis_vom_fern = false; kreis_gehalten(); neu_zeichnen(); } }
        fern_befehle();                                                   /* NEU 1.0.9: Befehle aus dem Browser */
#ifdef HINTERGRUND
        tv_wache();                                                       /* NEU 1.6: Verbindung der App-Anzeige ins Protokoll */
#endif
#if !defined(ANZEIGE) && (defined(HINTERGRUND) || defined(VORSCHAU))
        app_zu_pruefen();                                                 /* NEU 2.0: App geschlossen - von vorn bzw. beenden */
#endif
        halten_pruefen();                                                 /* NEU 1.0.8 (4.4): ✕ lange genug gehalten? */
        /* NEU 1.4 (da_Chris86 25.11.2026: "auf Deinstallieren gehen, bestätigen und auf der Startbildschirmseite landen"): geglücktes
         * Deinstallieren beendet sofort - ohne Ergebnisseite und ohne Rückmeldung; Kachel, App und Rest entfernt danach der Hintergrundteil.
         * Ging etwas schief, bleibt die Seite stehen (der Nutzer soll sehen, was nicht ging) */
        if (auftrag_jetzt == AUF_DEINST && G.art == D_FERTIG && !G.beantwortet && !fertig_fehler()) {
            deinst_marke_setzen(); memset(&RM, 0, sizeof RM); RM.aktion = 1; rm_aktion_ausfuehren();
        }
        if (si_danach && G.art != D_KEINER && G.dlg_nr != si_danach_nr) si_danach = false;   /* Prüfung 683 (P3-6): der Ablauf ging mit einer neuen Frage weiter - die Tafel nicht später aufspringen lassen */
        if (si_danach && !G.beschaeftigt && G.art == D_KEINER) { si_danach = false; sp_oeffnen(-1); }   /* NEU 1.9 */
        sp_tick();   /* 1.9 (Umbau 19.12.): die Seite "Sichern & Wiederherstellen" startet Nachschauen bzw. Laden der Sicherung selbst */
        if (deinst_kette) {   /* NEU 1.4: Deinstallieren ohne vorheriges Nachschauen - nach dem Nachschauen die Rückfrage */
            if (G.beschaeftigt) deinst_kette = 2;
            else if (deinst_kette == 1 && SDL_GetTicks() - deinst_kette_seit > 5000) deinst_kette = 0;   /* Nachschauen lief gar nicht an */
            else if (deinst_kette == 2 && G.art == D_KEINER) { deinst_kette = 0; if (GESUCHT && ablauf_verbunden(&A) && !fw_ungeprueft()) starte(AUF_DEINST); }   /* abgebrochen: nichts */
        }
        {   /* F-109: die Liste des vorigen Nachschauens belegte ihren Speicher bis zum übernächsten - erst freigeben, wenn 3 s lang nichts lief (die Seiten sind dann längst neu gebaut) */
            static Uint32 alt_seit; Uint32 warte = 3000;
#ifdef VORSCHAU
            { const char *e = getenv("ALTE_LISTE_MS"); if (e) warte = (Uint32)atoi(e); }   /* Test: gleich freigeben, damit AddressSanitizer jeden alten Zeiger findet */
#endif
            if (G.beschaeftigt || K->SUCH_N < 2 || !GESUCHT || (A.hintergrund && A.hg_n < A.hg_gesamt)) alt_seit = 0;
            else if (!alt_seit) { alt_seit = SDL_GetTicks(); if (!alt_seit) alt_seit = 1; }
            else if (SDL_GetTicks() - alt_seit >= warte) {
                size_t vor = basis_speicher_belegt(); alt_seit = 0;
                if (kern_alte_suchen_frei(K) && vor) {
#ifdef VORSCHAU
                    printf("SPEICHER_ALT_FREI %zu %zu\n", vor, basis_speicher_belegt()); fflush(stdout);
#endif
                }
            }
        }
        upd_anzeigen();                                                   /* NEU 1.0.9: Update-Hinweis einmal als kurze Meldung */
        /* NEU 1.0.8 (Arbeitsplan 4.7): nur neu zeichnen, wenn sich etwas ändert. Bisher lief bei jeder Frage und bei "Fertig" alle 60 ms ein
         * ganzes Bild, solange der Arbeitsfaden auf die Antwort wartete - dort bewegt sich aber nichts (Halten, ○ und Laufschrift zeichnen
         * selbst). Regelmäßig gezeichnet wird nur noch auf den Arbeits-Seiten ("Nachschauen läuft", "Löschen läuft": Balken, Zeit). */
        Uint32 jetzt = SDL_GetTicks();
        if (__atomic_load_n(&neu_bald, __ATOMIC_ACQUIRE) && jetzt - bild_zeit >= 100) neu_zeichnen();   /* gesammelte Änderungen aus den Fäden */
        /* 1.9 (da_Chris86 18.12.2026: "mit offenem Sichern & Wiederherstellen ruckelt das Programm extrem"; Konsolentest 19.12.: 930 Bilder in 100 s,
         * je 19 ms): wartet das Zurückholen auf die Auswahl, ändert sich nichts von selbst - nicht neu zeichnen; der Fortschritt auf der Seite
         * braucht keine 16 Bilder je Sekunde (Text und Balken, ohne Bewegung) */
        if (G.beschaeftigt && G.art == D_KEINER && !RW.offen && jetzt - bild_zeit >= (si_offen ? 250u : 60u)) neu_zeichnen();
        if (hinweis_bis && (Sint32)(jetzt - hinweis_bis) >= 0) { hinweis_bis = 0; neu_zeichnen(); }   /* kurze Meldung abgelaufen: einmal ohne sie zeichnen */
        if (leucht_bis && (Sint32)(jetzt - leucht_bis) >= 0) { leucht_bis = 0; neu_zeichnen(); }   /* NEU 1.3: Aufleuchten vorbei */
        app_stand_pruefen();   /* NEU 1.4: App mit eigener Kachel */
        if (!OHNE_BILD && lauf_aktiv && (Sint32)(jetzt - lauf_naechst) >= 0 && jetzt - bild_zeit >= 33) neu_zeichnen();   /* NEU 1.0.6: Laufschrift (1.0.8: nicht in den Pausen); 1.3: der Hintergrund zeigt kein Bild - keine Bewegung zeichnen */
        if (nach_aktion && !G.beschaeftigt && G.art == D_KEINER) {         /* NEU 1.0.6: Auswahl am Ende der Bereinigung */
            int na = nach_aktion; nach_aktion = 0;
            if (na == 1 || na == 2) ende_kommt = true;   /* NEU 1.4 */
            if (na == 3) { if (GESUCHT && nochmal_warten) nochmal_anhaken(); else nochmal_warten = false; na = 0; }   /* NEU 1.1: "Noch einmal versuchen" - danach weder Beenden noch Neustart */
            else if (na == 1 && neustart_pflicht) {
                na = 2;
                ui_log(NULL, TP("Vollständige Bereinigung – die PS5 startet deshalb jetzt neu.",
                               "Full cleanup – the PS5 therefore restarts now."));
            }
            if (na == 0) { }
            else if (na == 1) {   /* ○ am Ende: Beenden (da_Chris86 02.11.2026) - der Hinweis "neu starten" kommt als Benachrichtigung */
                ui_log(NULL, TP("PS5 Cleanup beendet sich. Empfohlen: die PS5 bei Gelegenheit neu starten.", "PS5 Cleanup quits. Recommended: restart the PS5 when convenient."));
                ende_hinweis = 1;
#ifdef VORSCHAU
                ui_log(NULL, "PC-Vorschau: Beenden (das Fenster bleibt für den Rundgang offen)");
#else
                laeuft = false;
#endif
            } else if (K->simulation) {
                const char *t = T("SIMULATION: Hier würde die PS5 jetzt neu gestartet.", "SIMULATION: the PS5 would now restart.");
                ui_log(NULL, t); kurz(t);
                ende_kommt = false;   /* Prüfung 817 P3-3: sonst blieben Fernseher und Browser auf der leeren Seite */
            } else if (K->SELBST_UEBERGEBEN && plattform_neustart_uebergeben()) {
                /* NEU 1.0.6 (da_Chris86 29.10.2026 23:08): Kachel + Startordner entfernt der Hintergrundteil erst nach dem Ende der
                 * Oberfläche - ein sofortiger Neustart käme ihm zuvor. Darum startet ER neu, nach der Entfernung. */
                ui_log(NULL, TP("PS5 Cleanup beendet sich – die Kachel wird entfernt, danach startet die PS5 neu.", "PS5 Cleanup quits – the tile is removed, then the PS5 restarts."));
                laeuft = false;
            } else if (K->SELBST_UEBERGEBEN) {
                /* Prüfung p8, Befund 1: ein Neustart jetzt käme der Entfernung zuvor - dann bliebe eine Kachel ohne App stehen.
                 * Darum beenden: der Hintergrundteil entfernt Kachel und Startordner, danach selbst neu starten. */
                ui_log(NULL, TP("Der Hintergrundteil hat den Neustart nicht übernommen. PS5 Cleanup beendet sich, die Kachel wird entfernt – danach die PS5 bitte selbst neu starten.",
                               "The background part did not take over the restart. PS5 Cleanup quits and the tile is removed – then please restart the PS5 yourself."));
                ende_hinweis = 1;
                laeuft = false;
            } else {
                ui_log(NULL, TP("PS5 startet jetzt neu ...", "PS5 is restarting now ..."));
#ifdef KERN_LOESCHEN
                pthread_mutex_lock(&G.m); prot_technik_anhaengen(); pthread_mutex_unlock(&G.m);   /* NEU 1.4 */
#endif
#ifdef MITSCHNITT
                zeichnen(); ms_bild_malen(); fenster_zeigen(); ms_ende("NEUSTART");   /* NEU 1.0.8 (2.7): letzte Bilder vor dem Neustart */
#endif
                if (!plattform_neustart()) {
#ifdef MITSCHNITT
                    ms_bilder_ende = false; ms_zeile('I', "WEITER: der Neustart hat nicht geklappt", NULL, NULL);
#endif
                    const char *t = T("Das hat nicht geklappt – bitte die PS5 über das PS5-Menü neu starten.", "That did not work – please restart the PS5 via the PS5 menu."); ui_log(NULL, t); kurz(t);
                    ende_kommt = false;   /* Prüfung 818 P3-2 */
                }
            }
            neu_zeichnen();
        }
#ifdef VORSCHAU
        skript_schritt();
#endif
        /* NEU 1.3 (da_Chris86 19.11.2026: TV-App etwa 1 s hinter dem Browser): kam ein Befehl, geht der neue Stand sofort hinaus - nicht erst
         * nach dem Zeichnen und nicht erst nach der Wartezeit von 120 ms. Was erst beim Zeichnen entsteht, folgt gleich danach (wieder sofort). */
        if (fern_befehl_neu) { fern_befehl_neu = false; fd_dringend = true; fern_daten_raus(); fd_dringend = true; }
        /* Codex-Prüfung 78: beide Merker atomar zurücksetzen, BEVOR gezeichnet wird - was ein anderer Faden währenddessen meldet, kommt ins nächste Bild */
        bool gezeichnet = false;
        /* NEU 1.4 (da_Chris86 25.11.2026: beim "Weiter zum Löschen" blitzte die Seite "Einen Moment" halb durchsichtig über der Liste auf):
         * eine Arbeit zeigt ihre Seite erst nach 0,5 s - was schneller fertig ist, wechselt ruhig von der alten Seite zur neuen */
        bool arbeit_halten = !OHNE_BILD && G.beschaeftigt && arbeit_seit && (Sint32)(bild_zeit - arbeit_seit) < 0 && SDL_GetTicks() - arbeit_seit < 500;
        if (!arbeit_halten && __atomic_exchange_n(&G.neu, false, __ATOMIC_ACQ_REL)) {
            __atomic_store_n(&neu_bald, false, __ATOMIC_RELEASE);
            uint64_t mess_a = mess_ms();   /* NEU 1.3 */
            /* NEU 1.4: weicher Übergang, wenn sich Seite oder Bereich ändern (siehe uebergang) */
            SDL_Surface *ueb_s = SDL_GetWindowSurface(fenster);
            bool ueb_an = !OHNE_BILD && ueb_bereit(ueb_s) && ueb_seite >= 0;   /* NEU 1.4 (23.11.2026): der Hintergrund blendet nicht über - niemand sieht sein Bild (kostete je Seitenwechsel ~190 ms Rechenzeit, die der App fehlte) */
#ifdef VORSCHAU
            if (!getenv("VORSCHAU_UEBERGANG")) ueb_an = false;   /* Bildvergleiche der Tests bleiben unverändert */
#endif
#ifdef GPU   /* 2.0: das gerade sichtbare Bild bleibt auf dem Grafikchip (keine Kopie im Arbeitsspeicher) */
            ueb_an = !OHNE_BILD && ueb_seite >= 0;
#ifdef VORSCHAU
            if (!getenv("VORSCHAU_UEBERGANG")) ueb_an = false;
#endif
            if (ueb_an) gz_alt_merken();
#else
            if (ueb_an) memcpy(ueb_alt, ueb_s->pixels, ueb_groesse);   /* das Bild, das gerade zu sehen ist */
#endif
            int ueb_bereich_vorher = ueb_bereich;
            zeichnen();
            ueb_bereich = seite_id == 10 ? fokus_bereich : -1;
            if (ueb_an && !loeschseite) {
                if (seite_id != ueb_seite) uebergang(ueb_s, 0);
                else if (seite_id == 10 && ueb_bereich_vorher >= 0 && ueb_bereich != ueb_bereich_vorher) uebergang(ueb_s, ueb_bereich > ueb_bereich_vorher ? 1 : -1);
            }
            ueb_seite = seite_id;
            fenster_zeigen(); bild_zeit = SDL_GetTicks(); gezeichnet = true;
            uint64_t mess_b = mess_ms(); mess_dazu(&MW_BILD, mess_b - mess_a, 50);
            if (zm_befehl || mess_b - mess_a >= 30) ZM("ZEIT hg: Bild zeichnen %llu ms\n", (unsigned long long)(mess_b - mess_a));
            if (mess_taste_ab) { mess_dazu(&MW_TASTE, mess_b - mess_taste_ab, 100); mess_taste_ab = 0; }
            if (!mess_erstes_bild) {
                mess_erstes_bild = true; char z[160];
                snprintf(z, sizeof z, T("Zeit: Start bis erstes Bild %llu ms", "Time: start to first frame %llu ms"), (unsigned long long)(mess_b - mess_start));
                ui_log(NULL, z);
            }
        }
        (void)gezeichnet; fern_daten_raus();       /* NEU 1.0.9: Zustand, Liste und Bilder für den Browser */
#ifdef MITSCHNITT
        ms_bild_vielleicht();                      /* NEU 1.0.8 (2.7) */
#endif
#ifdef HINTERGRUND
        fern_befehl_warten(16);                    /* NEU 2.0 (27.12.2026): ein Tastendruck der TV-App weckt sofort */
#else
        SDL_Delay(16);
#endif
    }
    mess_bericht();   /* NEU 1.3 */
    /* NEU 1.0.7 (Plan 1.0.7, Punkt 2): nach ○ am Ende bleibt der Hinweis auch nach dem Beenden sichtbar - als Benachrichtigung.
     * Ist die Selbstentfernung übergeben, hängt ihn der Hintergrundteil an "PS5 Cleanup wurde entfernt." an (eine Meldung,
     * richtige Reihenfolge); sonst kommt er sofort. In der Simulation keine Benachrichtigung. */
    if (ende_hinweis && !K->simulation) {
        const char *hw = T("PS5 Cleanup: Fertig. Empfohlen: die PS5 bei Gelegenheit neu starten.", "PS5 Cleanup: Done. Recommended: restart the PS5 when convenient.");
        if (!(K->SELBST_UEBERGEBEN && plattform_hinweis_uebergeben(ende_hinweis, SP_EN))) plattform_melden(hw);
    }
    fern_stoppen();                                /* NEU 1.0.9: Browser-Bedienung endet mit der App */
    ablauf_hintergrund_anhalten(&A);
#ifdef KERN_LOESCHEN
    pthread_mutex_lock(&G.m); prot_technik_anhaengen(); pthread_mutex_unlock(&G.m);   /* NEU 1.4: "Technische Angaben" zum Schluss */
#endif
#ifdef MITSCHNITT
    ms_ende("BEENDET");                            /* NEU 1.0.8 (2.7): letzte Bilder vor dem Beenden */
#endif
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyWindow(fenster);
    SDL_Quit();
    printf("PS5 Cleanup: sauber beendet.\n");
    return 0;
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    mess_start = mess_ms();   /* NEU 1.3 */
#ifdef VORSCHAU
    leucht_ohne_pause = getenv("VORSCHAU_SKRIPT") != NULL;
#endif
    setvbuf(stdout, NULL, _IOLBF, 0);
    plattform_start();
#ifdef VORSCHAU
    if (getenv("VORSCHAU_SKRIPT")) skript = fopen(getenv("VORSCHAU_SKRIPT"), "r");
#endif
#ifdef ANZEIGE
    int r = anzeige_programm();   /* NEU 1.3: TV-App des Hintergrundbetriebs */
#else
    int r = programm();
#endif
#ifndef HINTERGRUND   /* NEU 1.3 (Probe): ein Hintergrundprogramm endet einfach - kein Zurück zum Home-Menü */
    plattform_ende();
#endif
    return r;
}
