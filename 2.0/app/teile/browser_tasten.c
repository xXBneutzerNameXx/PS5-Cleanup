/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.0 - Baustein Oberfläche, Teil von app/app.c: Bedienung im Browser am Fernseher, Tasten.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.9: Bedienung im Browser (fern.c) - am Fernseher
 * Neu am 08.11.2026 (da_Chris86 16:09-16:12: eigene Seite mit Maus, Tastatur und Touch, kein Fernsehbild, keine Freigabe, "Immer gleich an"):
 * die Browser-Bedienung läuft ab dem Start; die Adresse steht unten auf der Startseite, im Options-Menü zeigt ✕ sie groß mit QR-Code und
 * darunter, ob vom Browser schon etwas angekommen ist (da_Chris86 15:48). Bedient jemand im Browser, steht oben "IM BROWSER". */
static bool fern_info_offen = false;
static void fern_log(const char *t) { ui_log(NULL, t); }
static void fern_info_zeigen(void)
{
    if (fern_an()) { optionen_offen = false; fern_info_offen = true; neu_zeichnen(); return; }
    kurz(T("Die Browser-Bedienung ist nicht verfügbar – der Grund steht im Protokoll.", "Browser control is not available – the reason is in the log."));
}
static void fern_karte(int w, int h, int *x, int *y) { abdunkeln(); *x = (BREITE - w) / 2; *y = (HOEHE - h) / 2; karte_rund(*x, *y, w, h, 22, 1, N_RAND, N_KARTE); }
static void schirm_fern_info(void)
{
    char a[64]; fern_adresse(a, sizeof a);
    char st[300]; int sk = fern_kontakt(st, sizeof st);   /* (da_Chris86 08.11.2026 15:48): Port offen - kommt vom Browser etwas an? */
    int w = 1280, h = 600, x, y; fern_karte(w, h, &x, &y);
    text(x + 44, y + 72, 1, 34, N_TEXT, T("Bedienung im Browser", "Control in a browser"));
    int n = qr_kodieren(a), m = n > 0 ? 360 / (n + 8) : 0, qs = n > 0 && m >= 3 ? m * (n + 8) : 0;
    if (qs) qr_malen(x + 44, y + 112, n, m);
    int tx = x + 44 + (qs ? qs + 44 : 0), tw = x + w - 44 - tx, yy = y + 146;
    text(tx, yy, 0, 26, N_GRAU, T("Im Browser am Handy oder PC öffnen:", "Open in a browser on your phone or PC:"));
    text_passend(tx, yy + 62, 1, 44, 28, N_FOKUS, a, tw);
    yy += 122;
    if (st[0]) yy += absatz(tx, yy, 0, 24, sk == 1 ? N_GRUEN : sk == 2 ? N_GELB : N_GRAU, st, tw, 34) + 18;
    yy += absatz(tx, yy, 0, 24, N_TEXT, T("Einfach öffnen – ohne Anmeldung. Bedienen mit Maus, Tastatur oder Finger. Am Handy geht es auch über den QR-Code.",
                                          "Just open it – no sign-in. Use mouse, keyboard or touch. On a phone you can also scan the QR code."), tw, 34) + 14;
    absatz(tx, yy, 0, 24, N_GRAU, T("Gelöscht wird nur nach denselben Fragen wie am Fernseher. Die Seite gibt es nur im Heimnetz und nur, solange PS5 Cleanup läuft.",
                                    "Deleting needs the same confirmations as on the TV. The page is only available in the home network and only while PS5 Cleanup is running."), tw, 34);
    int kx = x + 44, ky = y + h - 42;
    knopf_glyph(KN_O, kx, ky, N_GRAU2, 0xE6EAF0); kx += knopf_breite(KN_O) + 12; text(kx, ky + 9, 0, 24, N_GRAU, T("schließen", "close"));
}

/* NEU 1.4 (da_Chris86 22.11.2026: "einen sauberen Übergang in den einzelnen Bereichen ... nicht so ruckartig"): weiche Übergänge.
 * Wechselt die Seite, wird vom alten zum neuen Bild übergeblendet; wechselt in der Liste der Bereich (L1/R1, ←/→), blendet der
 * neue Bereich ein und rückt dabei ein Stück aus der Richtung des Wechsels nach - nur die Zeilen, die sich wirklich ändern. Gerechnet wird über
 * den Prozessor auf zwei fertigen Bildern; die Seiten selbst zeichnen unverändert. Dauer UEB_MS, so viele Zwischenbilder, wie in die Zeit
 * passen (die Bildzeit wird gemessen). Nie während gelöscht wird (eigene Seite, ändert sich nicht) und nie in der PC-Vorschau der Tests. */
#ifndef UEB_MS
#define UEB_MS 190
#endif
static int seite_id = -1, ueb_seite = -1, ueb_bereich = -1;
static Uint8 *ueb_alt, *ueb_neu; static size_t ueb_groesse;
static inline Uint32 ueb_mische(Uint32 a, Uint32 b, Uint32 f)   /* f 0..256 */
{
    Uint32 ag = ((((a >> 8) & 0x00FF00FFu) * (256 - f) + ((b >> 8) & 0x00FF00FFu) * f)) & 0xFF00FF00u;
    Uint32 rb = ((((a & 0x00FF00FFu) * (256 - f) + (b & 0x00FF00FFu) * f)) >> 8) & 0x00FF00FFu;
    return ag | rb;
}
/* NEU 1.4 (PS5-Messung 23.11.2026: in der App mit eigener Kachel gab es keinen einzigen Übergang - "Puffer fehlt"): dort reicht malloc
 * für die zwei Bilder (je rund 8 MB) nicht; die App holt sich den Speicher direkt vom System (mmap). Ein Versuch, dann bleibt es dabei. */
#ifdef PS5_APP
#include <sys/mman.h>
static void *ueb_holen(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }
static void ueb_frei(void *p, size_t n) { if (p) munmap(p, n); }
#else
static void *ueb_holen(size_t n) { return malloc(n); }
static void ueb_frei(void *p, size_t n) { (void)n; free(p); }
#endif
static size_t ueb_versucht;   /* Größe, für die zuletzt Speicher angefordert wurde (kein neuer Versuch je Bild, wenn es nicht geht) */
static bool ueb_bereit(SDL_Surface *s)
{
    if (!s || !s->pixels || s->format->BytesPerPixel != 4) return false;
    size_t n = (size_t)s->pitch * (size_t)s->h;
    if (n != ueb_groesse && n != ueb_versucht) {
        ueb_frei(ueb_alt, ueb_groesse); ueb_frei(ueb_neu, ueb_groesse); ueb_alt = ueb_neu = NULL; ueb_groesse = 0;
        ueb_versucht = n; ueb_alt = ueb_holen(n); ueb_neu = ueb_holen(n);
        if (ueb_alt && ueb_neu) ueb_groesse = n; else { ueb_frei(ueb_alt, n); ueb_frei(ueb_neu, n); ueb_alt = ueb_neu = NULL; }
    }
    return ueb_groesse != 0;
}
typedef struct { Uint8 *ziel; int B, P; Uint32 g; } ueb_ctx;
static void ueb_zeilen(void *cv, int ya, int yb)
{
    const ueb_ctx *c = cv; const int B = c->B, P = c->P; Uint32 g = c->g; Uint8 *ziel = c->ziel;
    for (int y = ya; y < yb; y++) {
        const Uint32 *a = (const Uint32 *)(ueb_alt + (size_t)y * P), *b = (const Uint32 *)(ueb_neu + (size_t)y * P);
        Uint32 *z = (Uint32 *)(ziel + (size_t)y * P);
        if (!memcmp(a, b, (size_t)B * 4)) { memcpy(z, b, (size_t)B * 4); continue; }
        for (int x = 0; x < B; x++) z[x] = a[x] == b[x] ? b[x] : ueb_mische(a[x], b[x], g);
    }
}
#ifdef GPU
/* NEU 2.0: Überblenden auf dem Grafikchip - das neue Bild steht als Befehlsliste bereit, das alte liegt als Textur auf dem Chip.
 * Gleicher Verlauf wie die Prozessor-Fassung (UEB_MS, weich anfahren und abbremsen), nur ohne jeden Bildpunkt selbst zu mischen. */
static void gpu_bmp(const char *p)   /* Fläche speichern, ohne neu zu zeichnen (Zwischenbilder) */
{
    float sk = gz_skala(); int w = (int)(BREITE * sk + .5f), h = (int)(HOEHE * sk + .5f);
    unsigned char *b = malloc((size_t)w * h * 4); if (!b) return;
    if (gz_lesen(b, &w, &h)) { SDL_Surface *o = SDL_CreateRGBSurfaceWithFormatFrom(b, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32); if (o) { SDL_SaveBMP(o, p); SDL_FreeSurface_echt(o); } }
    free(b);
}
static void uebergang_gpu(void)
{
    Uint32 t0 = SDL_GetTicks();
#ifdef VORSCHAU
    const char *ueb_bilder_ordner = getenv("VORSCHAU_UEBERGANG_BILDER");
    static int ueb_bild_nr; int ueb_schritt = 0;
#endif
    const Uint32 dauer = UEB_MS;
    for (;;) {
        Uint32 dt = SDL_GetTicks() - t0;
#ifdef VORSCHAU
        if (ueb_bilder_ordner) { if (++ueb_schritt > 6) break; dt = (Uint32)(dauer * ueb_schritt / 7); }
#endif
        if (dt >= dauer) break;
#ifdef PS5_APP
        { extern int ps5app_eingabe_wartet(void); if (ps5app_eingabe_wartet()) break; }
#endif
        float f = (float)dt / dauer; f = f * f * (3 - 2 * f);
        gz_ende(); gz_ueberblenden(1.f - f); plattform_gpu_zeigen(); ueb_bilder++;
#ifdef VORSCHAU
        if (ueb_bilder_ordner) { char pf[600]; snprintf(pf, sizeof pf, "%s/ueb_%03d.bmp", ueb_bilder_ordner, ++ueb_bild_nr); gpu_bmp(pf); }
#endif
    }
    ueb_n++; ueb_ms_summe += SDL_GetTicks() - t0;
}
#endif
/* richtung: Seitenwechsel 0, Bereichswechsel -1/1 - seit 1.4 beides weiches Überblenden */
static void uebergang(SDL_Surface *s, int richtung)
{
    /* NEU 1.4 (da_Chris86 22.11.2026): auch der Bereichswechsel (L1/R1) blendet nur noch über - ohne Verschieben. Verschieben mit
     * Überblenden ergab am Rand gestreckte Streifen und doppelte Kästen; ganzes Schieben (Karussell) wirkte auf der PS5 wie ein harter
     * Wechsel ("voll der Rückschritt"). Beim Überblenden bleibt alles, was in beiden Bereichen gleich ist (Hintergrund, Karten,
     * Reiter), ruhig stehen; nur der Inhalt wechselt weich. */
    (void)richtung;
#ifdef GPU
    (void)s; uebergang_gpu(); return;
#endif
    const int B = s->w, H = s->h, P = s->pitch;
    memcpy(ueb_neu, s->pixels, ueb_groesse);
    Uint32 t0 = SDL_GetTicks();
#ifdef VORSCHAU
    const char *ueb_bilder_ordner = getenv("VORSCHAU_UEBERGANG_BILDER");   /* PC-Vorschau: Zwischenbilder als Datei, feste 6 Schritte */
    static int ueb_bild_nr; int ueb_schritt = 0;
#endif
    const Uint32 dauer = UEB_MS;
    for (;;) {
        Uint32 dt = SDL_GetTicks() - t0;
#ifdef VORSCHAU
        if (ueb_bilder_ordner) { if (++ueb_schritt > 6) break; dt = (Uint32)(dauer * ueb_schritt / 7); }
#endif
        if (dt >= dauer) break;
#ifdef PS5_APP
        {   /* NEU 1.4 (da_Chris86 23.11.2026: "dauert ewig, bis er switcht"): kommt während des Überblendens eine Taste, gleich das neue Bild -
             * der nächste Schritt wartet nicht auf das Ende des Übergangs */
            extern int ps5app_eingabe_wartet(void);
            if (ps5app_eingabe_wartet()) break;
        }
#endif
        float f = (float)dt / dauer; f = f * f * (3 - 2 * f);   /* weich anfahren und abbremsen */
        /* NEU 1.4: die Zeilen verteilen sich auf mehrere Kerne (ueb_zeilen) - mehr Zwischenbilder in derselben Zeit */
        ueb_ctx c = { s->pixels, B, P, (Uint32)(f * 256) };
        zk_zeilen(0, H, (long)B * H, ueb_zeilen, &c);
        fenster_zeigen(); ueb_bilder++;
#ifdef VORSCHAU
        if (ueb_bilder_ordner) { char pf[600]; snprintf(pf, sizeof pf, "%s/ueb_%03d.bmp", ueb_bilder_ordner, ++ueb_bild_nr); SDL_SaveBMP(s, pf); }
#endif
    }
    memcpy(s->pixels, ueb_neu, ueb_groesse);
    ueb_n++; ueb_ms_summe += SDL_GetTicks() - t0;
}

static void zeichnen_innen(void);
static void zeichnen(void)   /* NEU 1.4: die kurze Meldung zuletzt, über allem */
{
    kk_takt_ab = kk_takt;   /* F-041 */
#ifdef GPU
    gz_beginn();
#endif
    kurz11_offen = false; zeichnen_innen(); kurz11_nachholen();
}
/* NEU 1.4 (PS5-Test 25.11.2026 22:14: nach "Ohne Rückmeldung beenden" blitzte noch einmal die Startseite auf): wartet PS5 Cleanup nach der
 * letzten Antwort nur noch aufs Beenden bzw. den Neustart, kommt keine Seite mehr - nur der Hintergrund und die ruhige Ladeanzeige wie in der App */
static void schirm_leise(void)   /* da_Chris86 26.11.2026 07:05: beim Beenden kein drehender Ring ("hässlicher Ladebalken unten") */
{
    hintergrund11();
}
static void zeichnen_innen(void)
{
    if (fa) arena_frei(fa);
    fa = arena_oberflaeche(arena_neu());
    rechteck(0, 0, BREITE, HOEHE, F_HG);
    lauf_aktiv = false;
    if (G.beschaeftigt && A.loescht && !loeschseite) loeschseite_beginnen();   /* NEU 1.0.8 (4.5): vom ersten Löschen bis zum Ende der Arbeit */
    if (!G.beschaeftigt) loeschseite = false;
    int sid = 0;   /* NEU 1.4: welche Seite gerade gezeichnet wird (für die weichen Übergänge) */
    if (sp_ueber()) { hintergrund11(); sicherung11(); sid = 16000 + sp_tab; }   /* 1.9 (Umbau 19.12.): Seite "Sichern & Wiederherstellen" über allem außer Fragen */
    else if (ende_kommt || ((nach_aktion == 1 || nach_aktion == 2) && G.art != D_FERTIG)) { schirm_leise(); sid = 11; }   /* NEU 1.4: nach der letzten Antwort keine Seite mehr */
    else if (RM.offen && G.art != D_FERTIG && !G.beschaeftigt) { schirm_rueckmeldung(); sid = 1; }   /* NEU 1.1: Rückmeldung aus den Optionen */
    else if (G.art == D_FERTIG) { schirm_fertig(); sid = 2; }   /* NEU 1.0.8 (4.5): eigene Seite statt Fenster (das alte Fenster gab es bis 1.0.10 nur im Vergleichsmodus der Tests) */
    else if (KB.auto_an && G.art != D_KEINER && !G.beantwortet && (G.art == D_TEXT || G.art == D_WAHL)) { schirm_arbeit(); sid = 3; }   /* 1.1: gleich beantwortet */
    else if (komplett_frage()) { schirm_komplett11(); sid = 4; }             /* NEU 1.1 (Entwurf 3b) */
    else if (bestaetigen_aktiv()) { schirm_bestaetigen(); sid = 5; }        /* NEU 1.0.8 (4.4) */
    else if (G.art == D_WAHL || G.art == D_FEHLER) { schirm_frage(); sid = 6; }   /* NEU 1.0.8 (4.5, K5): Fragen und Fehler als eigene Seite */
    else {   /* (die Seiten oben zeichnen alles selbst - der Hintergrund darunter entfällt) */
        if (G.beschaeftigt && !arbeit_still()) { if (loeschseite) { schirm_loeschen(); sid = 7; } else if (sl_da()) { schirm_sichern_lauf(); sid = 12; } else if (auftrag_jetzt == AUF_SUCHEN && !nach_loeschen) { schirm_start11(); sid = 8; } else { schirm_arbeit(); sid = 3; } }
        else if (GESUCHT && AUSWAHL_OFFEN && ablauf_verbunden(&A)) { schirm_liste(); sid = 10; }
        else { schirm_start11(); sid = 8; }
        if (G.art != D_KEINER) { schirm_dialog(); sid += 100; }   /* altes Fenster nur noch: Texteingabe außer der vollständigen Bereinigung, Fertig im Vergleichsmodus 1.0.6 */
    }
    if (protokoll_offen) { schirm_protokoll(); sid += 1000; }   /* NEU 1.0.7: auch über einer Frage / dem Abschluss (Options) */
    if (fern_info_offen && !fern_an()) fern_info_offen = false;   /* NEU 1.0.9: Adresse der Browser-Bedienung mit QR-Code */
    if (fern_info_offen) { schirm_fern_info(); sid += 2000; }
    if (optionen_offen) sid += 4000;
    if (si_offen) sid += 8000;   /* NEU 1.9 */
    seite_id = sid;
}

/* =================================================================== Tasten */
static void tastatur_auf(void)
{
    if (tastatur_offen) return;
    pthread_mutex_lock(&G.m); G.eingabe[0] = 0; pthread_mutex_unlock(&G.m);
    tastatur_offen = true; tastatur_gesehen = false; tastatur_seit = SDL_GetTicks();
    SDL_StartTextInput();
}
static void taste_komplett11(int t)
{
    komplett_vorbereiten();
    int orte[3] = { ORT_INTERN, ORT_M2, ORT_ERW }, liste[3], n = 0;
    for (int i = 0; i < 3; i++) if (orte[i] == ORT_INTERN || KB.da[orte[i]]) liste[n++] = orte[i];
    if (t == T_HOCH && KB.fokus > 0) KB.fokus--;
    else if (t == T_RUNTER && KB.fokus < n - 1) KB.fokus++;
    else if (t == T_X) {
        int o = liste[KB.fokus < n ? KB.fokus : 0];
        if (o == ORT_INTERN) kurz(T("Die interne SSD ist immer dabei.", "The internal SSD is always included."));
        else KB.leeren[o] = !KB.leeren[o];
    }
    else if (t == T_DREIECK) {
        if (!eingabe_passt()) tastatur_auf();
        else {
            pthread_mutex_lock(&G.m); snprintf(KB.wort, sizeof KB.wort, "%s", G.eingabe); pthread_mutex_unlock(&G.m);
            KB.auto_an = true; memcpy(KB.auto_leeren, KB.leeren, sizeof KB.leeren);
            kv_da = false; komplett_vorschau_holen(); KB.auto_voll = kv_voll;
            KB.auto_gezeigt = 0; for (int o = ORT_INTERN; o <= ORT_ERW; o++) if (o == ORT_INTERN || KB.leeren[o]) KB.auto_gezeigt += kv_wahl[o].bytes;   /* 1.1 (Codex-Prüfung 345): Größen nicht alle bekannt - die Abschlussfrage wird gezeigt */
            pthread_mutex_lock(&G.m); KB.auto_nr = G.dlg_nr; pthread_mutex_unlock(&G.m);   /* die Kette beginnt bei dieser Frage */
            ui_log(NULL, VERB(fa, TP("Alles bereinigen: interne SSD", "Clean up everything: internal SSD"), KB.leeren[ORT_M2] ? TP(", M.2-SSD", ", M.2 SSD") : "",
                              KB.leeren[ORT_ERW] ? TP(", erweiterter Speicher", ", extended storage") : "", TP(" – LÖSCHEN eingetippt.", " – DELETE typed.")));
            antworten(true, false);   /* "Weiter" */
        }
    }
    else if (t == T_KREIS) antworten(false, false);
}
