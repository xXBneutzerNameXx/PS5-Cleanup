/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * seiten_11.h - NEU 1.1 (da_Chris86 15.11.2026, Entwurf "PS5 Cleanup 1.1 – Oberfläche"): die Seiten der neuen Oberfläche.
 * Maße aus dem Entwurf (1920 x 1080): Rand 80 links/rechts, 54 oben, 48 unten (Fernseh-Vorgaben), Abstände 8/16/24/32,
 * Schrift 24 (Hinweise, Fußleiste) / 26-28 (Text) / 30-34 (Titel in Zeilen) / 40 (Karten) / 52-64 (Seitentitel).
 * Wird von app.c eingebunden (vor schirm_start); alles static. Die Bedienlogik bleibt in app.c.
 */
#define R11_X 80
#define R11_O 54
#define R11_U 48
#define FUSS11_Y (HOEHE - R11_U - 44)   /* obere Kante der Fußleiste (Höhe 44) */

static int gl11(int oben, int h, int gr) { return oben + (h + gr * 727 / 1000) / 2; }   /* Grundlinie: Schrift mittig in einer Zeile der Höhe h (Inter: Versalhöhe 0,727) */

/* ------------------------------------------------------------------ Tasten der Fußleiste (Ring mit Zeichen, wie im Entwurf) */
static int knopf11_breite(knopfart k)
{
    if (k == KN_L1R1) return textbreite(1, 22, "L1") * 2 + 24 + 8 + 4;
    if (k == KN_R1) return textbreite(1, 22, "R1") + 14;
    return 42;
}
static int kappe11(int x, int cy, const char *t, uint32_t f);
/* NEU 1.4 (da_Chris86 25.11.2026: "wieso ist hier noch der Balken, wenn ich auf Zurück gehe?"): ○ gehalten - sichtbar erst nach 250 ms,
 * ein kurzer Druck (Zurück, Schließen) zeigt nichts; der Ring füllt sich bis zur Auslösung nach 1 s. 0 = nichts zeigen.
 * beim_arbeiten: auch während einer Arbeit (Löschen anhalten) */
static float halte_anteil11(bool beim_arbeiten)
{
    if (!kreis_seit || (G.beschaeftigt && !beim_arbeiten)) return 0.f;
    Uint32 d = SDL_GetTicks() - kreis_seit; if (d < 250) return 0.f;
    float a = (float)(d - 250) / 750.f; return a > 1.f ? 1.f : a;
}
static void knopf11(knopfart k, int x, int cy, uint32_t f)
{
    bool an = knopf_leuchtet(k);   /* NEU 1.3: gedrückte Taste leuchtet kurz auf */
    if (k == KN_L1R1) {
        int w = textbreite(1, 22, "L1") + 12;
        flaeche r = { false, V1(0, 0), f, 1, 1, 2, 0, 0 };
        bool l = an && leucht_lr != 1, rr = an && leucht_lr != 0;
        if (l) rund(x, cy - 17, w, 34, 9, LEUCHT_GRUND);
        if (rr) rund(x + w + 8, cy - 17, w, 34, 9, LEUCHT_GRUND);
        flaeche_zeichnen(x, cy - 17, w, 34, 9, &r); text(x + 6, gl11(cy - 17, 34, 22), 1, 22, l ? LEUCHT_ZEICHEN : f, "L1");
        flaeche_zeichnen(x + w + 8, cy - 17, w, 34, 9, &r); text(x + w + 14, gl11(cy - 17, 34, 22), 1, 22, rr ? LEUCHT_ZEICHEN : f, "R1");
        return;
    }
    if (k == KN_R1) {
        if (an) rund(x, cy - 17, textbreite(1, 22, "R1") + 14, 34, 9, LEUCHT_GRUND);
        kappe11(x, cy, "R1", f);
        if (an) text(x + 7, gl11(cy - 17, 34, 22), 1, 22, LEUCHT_ZEICHEN, "R1");
        return;
    }
    if (k == KN_TOUCH) {   /* NEU 1.9: Touchpad (Sichern & Wiederherstellen) - das Zeichen selbst, ohne Ring */
        if (an) rund(x + 1, cy - 20, 40, 40, 20, LEUCHT_GRUND);
        stil11_laden();
        if (b11_tp_b.px) { int bh = 30, bw = b11_tp_b.w * bh / b11_tp_b.h; bild11_zeichnen(&b11_tp_b, x + 21 - bw / 2, cy - bh * 17 / 44, bw, bh, 0); }   /* Bild (Vorlage da_Chris86/ChatGPT); da_Chris86 16.12.: saß links oben - kleiner, mittig, nach dem Schwerpunkt des Bilds (Zeile 17 von 44) ausgerichtet, damit die breite Oberkante nicht an die runde Pillenecke stößt */
        else symbol(SYM_TOUCHPAD, x + 3, cy - 18, 36, an ? LEUCHT_ZEICHEN : f);   /* Ersatz, falls das Bild fehlt */
        return;
    }
    if (an) { rund(x + 1, cy - 20, 40, 40, 20, LEUCHT_GRUND); }
    ring(x + 21, cy, 19.5f, 1.8f, f);
    if (an) f = LEUCHT_ZEICHEN;
    switch (k) {
    case KN_OPT: symbol(SYM_KN_OPTIONEN, x + 12, cy - 9, 18, f); break;
    case KN_HOCHRUNTER: symbol(SYM_KN_HOCH_RUNTER, x + 12, cy - 9, 18, f); break;
    case KN_LINKSRECHTS: symbol(SYM_KN_LINKS_RECHTS, x + 11, cy - 7, 20, f); break;
    default: {
        const float *s = k == KN_X ? SYM_KN_KREUZ : k == KN_O ? SYM_KN_KREIS : k == KN_DREIECK ? SYM_KN_DREIECK : SYM_KN_QUADRAT;
        symbol(s, x + 12, cy - 9, 18, f);
    } }
    if (k == KN_O) { float h = halte_anteil11(false); if (h > 0.f) ring_teil(x + 21, cy, 19.5f, 4.f, h, S_TUERKIS); }   /* NEU 1.4: der Ring sitzt im ○ selbst - auf jeder Seite */
}
/* "L2"/"R2" usw. als Tastenkappe */
static int kappe11(int x, int cy, const char *t, uint32_t f)
{
    int w = textbreite(1, 22, t) + 14;
    flaeche r = { false, V1(0, 0), f, 1, 1, 2, 0, 0 };
    flaeche_zeichnen(x, cy - 17, w, 34, 9, &r); text(x + 7, gl11(cy - 17, 34, 22), 1, 22, f, t);
    return w;
}
/* Versions-Pille unten rechts: grau, oder golden mit "Update x verfügbar" (da_Chris86 15.11.2026 13:29) */
static void lade_symbol(int x, int y, int s, uint32_t f)   /* Pfeil nach unten auf einem Strich (Herunterladen) */
{
    int d = s / 10 < 2 ? 2 : s / 10, cx = x + s / 2;
    rund(cx - d / 2, y + s / 12, d, s * 7 / 12, d / 2, f);
    symbol(SYM_RUNTER, x + s / 6, y + s / 3, s * 2 / 3, f);
    rund(x + s / 8, y + s - d - s / 12, s - s / 4, d, d / 2, f);
}
/* NEU 1.4 (da_Chris86 24.11.2026): Kennzeichnung "App" bzw. "ELF" vor der Version - der Nutzer sieht, wo er ist */
/* NEU 1.8: das App-Programm ist auch die Oberfläche der ELF - dann läuft es aus deren Startordner (Titel-Nummer PSCL00002 in seiner
 * param.json) und zeigt "ELF" */
#if defined(ANZEIGE) && defined(PS5_APP)
static const char *kennz11(void)
{
    static int elf = -1;
    if (elf < 0) {
        elf = 0;
        FILE *f = fopen("/app0/sce_sys/param.json", "r");
        if (f) { char b[2048]; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); elf = strstr(b, "\"PSCL00002\"") != NULL; }
    }
    return elf ? "ELF" : "App";
}
#else
static const char *kennz11(void) { return "ELF"; }
#endif
static int version_pille11(int xr, int cy, int xl)   /* xl: bis dahin reichen die Tasten links */
{
    char un[32]; upd_holen(un, sizeof un);
    if (un[0]) {
        const char *b = a_fmt(fa, T("Update %s verfügbar", "Update %s available"), un);
#ifdef VERSION_BAU   /* NEU 1.1 (da_Chris86 15.11.2026 23:24): Testfassungen zeigen hier die Bauzeit statt der Versionsnummer - sonst ist sie bei verfügbarem Update nirgends zu sehen */
        const char *a = VERB(fa, SP_EN ? VERSION_BAU_EN : VERSION_BAU, " · ");
        if (12 + 22 + 10 + textbreite(2, 24, a) + textbreite(1, 24, b) + 16 > xr - xl) a = VERB(fa, SP_EN ? "Build " : "Bau ", __TIME__, " · ");   /* zu eng neben den Tasten: nur die Uhrzeit */
#else
        (void)xl;
        const char *a = VERB(fa, kennz11(), " · Version ", VERSION_NUMMER, " · ");
#endif
        int w = 12 + 22 + 10 + textbreite(2, 24, a) + textbreite(1, 24, b) + 16, x = xr - w;
        gold11(x, cy - 20, w, 40, 20, 1);
        lade_symbol(x + 12, cy - 11, 22, S_GOLD);
        text(x + 44, gl11(cy - 20, 40, 24), 2, 24, S_GOLD_T, a);
        text(x + 44 + textbreite(2, 24, a), gl11(cy - 20, 40, 24), 1, 24, S_GOLD, b);
        return w;
    }
    /* NEU 1.4 (da_Chris86 25.11.2026: "völlig verschiedene Farbgestaltungen"): dieselbe Pille wie die Tasten links, Text in der Info-Farbe */
    const char *v = VERB(fa, kennz11(), " · ", VERSION_ANZEIGE);
    if (eigenbau()) { v = VERB(fa, EIGENBAU_TEXT, " · ", VERSION_ANZEIGE); if (textbreite(0, 24, v) + 36 > xr - xl) v = VERB(fa, T("Eigenbau", "Custom build"), " · ", VERSION_ANZEIGE); }   /* E-3012-02 */
    int w = textbreite(0, 24, v) + 36, x = xr - w;
    flaeche r = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, cy - 26, w, 52, 26, &r);
    text(x + 18, gl11(cy - 26, 52, 24), 0, 24, S_TEXT2, v);
    return w;
}
/* NEU 1.1 (da_Chris86 16.11.2026 17:58: "unten die Tasten deutlicher hervorstechen lassen"): jede Taste der Fußleiste auf einer eigenen
 * hellen Fläche mit Rahmen, Zeichen und Text weiß statt grau. Gibt die Breite der Fläche zurück (inhalt: Taste + Abstand + Text) */
#define FUSS_PILLE_L 6
#define FUSS_PILLE_R 18
static int fuss_pille11(int x, int cy, int inhalt)
{
    int w = FUSS_PILLE_L + inhalt + FUSS_PILLE_R;
    flaeche f = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 };
    flaeche_zeichnen(x, cy - 26, w, 52, 26, &f);
    return w;
}
/* NEU 1.4 (23.11.2026): die kurze Meldung lag teils unter der Optionen-Tafel - fuss11 merkt sie sich nur, gezeichnet wird sie
 * als Letztes über allem (kurz11_nachholen am Ende von zeichnen / az_zeichnen) */
static bool kurz11_offen; static int kurz11_mx, kurz11_ueber;
static void kurz11_nachholen(void)
{
    if (!kurz11_offen) return;
    kurz11_offen = false;
    if (!(hinweis_bis && (Sint32)(hinweis_bis - SDL_GetTicks()) > 0)) return;
    int mx = kurz11_mx ? kurz11_mx : BREITE / 2, mw = (kurz11_mx ? 2 * (kurz11_mx - R11_X) : BREITE - 2 * R11_X) - 48, hb = 0;
    passend p = einpassen(2, 26, 24, 22, hinweis_kurz, mw, 2); p.lh = p.gr + 8;
    for (int i = 0; i < p.z.n; i++) { int b = textbreite(2, p.gr, p.z.z[i]); if (b > hb) hb = b; }
    int hh = 28 + p.z.n * p.lh, hy = kurz11_ueber - hh;
    /* undurchsichtig (PS5-Test 15.11.2026: die Schrift dahinter schien durch) - dunkler Grund mit Schatten, darüber der goldene Rahmen */
    leuchten(mx - hb / 2 - 28, hy, hb + 56, hh, 16, 24, 0x000000, .55f);
    rund(mx - hb / 2 - 28, hy, hb + 56, hh, 16, 0x1C170C);
    gold11(mx - hb / 2 - 28, hy, hb + 56, hh, 16, 1);
    for (int i = 0; i < p.z.n; i++) text_mitte(mx, hy + 12 + p.gr + i * p.lh, 2, p.gr, S_GOLD_T, p.z.z[i]);
}
/* Fußleiste: Tasten links, rechts Zusatz (Adresse) und Versions-Pille; dazu die kurze Meldung und der Halten-Balken wie bisher */
static bool fuss11_ohne_version;
static int hinweis_mx11;   /* einmalig: Mitte der kurzen Meldung (sonst Bildmitte) */   /* einmalig: rechts steht ein eigener Knopf (Auswählen: "Weiter zum Löschen") */
/* NEU 1.4 (da_Chris86 25.11.2026: "die Tasten ... das ist alles so blass"): unter dem offenen Options-Fenster wurde die Fußleiste der Seite
 * nur abgedunkelt - blasse Tasten, die gerade gar nicht gelten. Jetzt fehlt sie dort; das Fenster zeigt seine eigenen Tasten hell.
 * fuss11_opt_app: in der App ist das Options-Fenster offen (anzeige.h setzt es je Bild) */
static bool fuss11_opt_app;
static void fuss11(const fussknopf *kn, int n, const char *rechts_zusatz)
{
    int cy = FUSS11_Y + 22, x = R11_X;
    bool unter_optionen = optionen_offen || fuss11_opt_app;
    if (unter_optionen) n = 0;
    /* NEU 1.4 (da_Chris86 25.11.2026: statt des Balkens am Bildschirmrand): ○ halten füllt den Ring im ○ (knopf11), daneben "Beenden …" */
    bool halt = halte_anteil11(false) > 0.f;
    for (int durch = 0; durch < 2; durch++) for (int i = 0; i < n; i++) {   /* erst die linken, dann die (früher rechts stehenden) Tasten */
        if (kn[i].rechts != (durch == 1)) continue;
        int w = fuss_pille11(x, cy, knopf11_breite(kn[i].k) + 12 + textbreite(1, 24, kn[i].t));
        knopf11(kn[i].k, x + FUSS_PILLE_L, cy, S_TEXT_W);
        const char *t = kn[i].t;
        if (halt && kn[i].k == KN_O) {
            /* ○ halten beendet (kreis_gehalten) - "Beenden …", wenn es in die Pille passt (sonst bleibt der Text, nichts verschiebt sich) */
            const char *nt = T("Beenden …", "Quitting …");
            if (textbreite(1, 24, nt) <= textbreite(1, 24, t)) t = nt;
        }
        text(x + FUSS_PILLE_L + knopf11_breite(kn[i].k) + 12, gl11(FUSS11_Y, 44, 24), 1, 24, S_TEXT_W, t); x += w + 12;
    }
    int xr = BREITE - R11_X;
    if (!fuss11_ohne_version && !unter_optionen) xr -= version_pille11(xr, cy, x - 4) + 24;
    fuss11_ohne_version = false;
    if (rechts_zusatz && !unter_optionen && xr - textbreite(0, 24, rechts_zusatz) - 18 - 26 - 10 - 18 > x) {   /* nur, wenn Platz neben den Tasten ist */
        /* NEU 1.4 (da_Chris86 25.11.2026): die Browser-Adresse in derselben Pille wie Tasten und Version - Info-Farbe statt Türkis ohne Rahmen */
        int tw = textbreite(0, 24, rechts_zusatz), w = 16 + 26 + 10 + tw + 18, x0 = xr - w;
        flaeche r = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x0, cy - 26, w, 52, 26, &r);
        symbol(SYM_KONSOLE, x0 + 16, cy - 13, 26, S_TEXT2);
        text(x0 + 16 + 26 + 10, gl11(cy - 26, 52, 24), 0, 24, S_TEXT2, rechts_zusatz);
    }
    if (hinweis_bis && (Sint32)(hinweis_bis - SDL_GetTicks()) > 0) {   /* kurze Meldung über der Fußleiste - gezeichnet erst ganz am Ende (kurz11_nachholen) */
        kurz11_offen = true; kurz11_mx = hinweis_mx11; kurz11_ueber = hinweis_ueber ? hinweis_ueber : FUSS11_Y - 16;
    }
    hinweis_ueber = 0; hinweis_mx11 = 0;
}
/* Testfassungen und Testmodus: immer sichtbar (gelbe Pillen hinter dem Seitentitel)
 * NEU 1.5 (da_Chris86 01.12.2026, Bild: auf Spanisch/Portugiesisch lief „MODO DE TESTE“ in den Optionen-Knopf): xr = rechte Grenze
 * (0 = keine). Passt es nicht, werden die Pillen kleiner; was dann noch nicht passt, wird gekürzt - nie über die Grenze. */
static int warn_pillen11_texte(const char **h)
{
    int n = 0;
#ifndef KERN_LOESCHEN
#ifdef NUR_LESEN
    h[n++] = T("TEST: NUR LESEN", "TEST: READ ONLY");
#else
    h[n++] = T("SIMULATION", "SIMULATION");
#endif
#endif
#ifndef NUR_LESEN
    if (testmodus) h[n++] = T("TESTMODUS", "TEST MODE");
#endif
    return n;
}
static int warn_pillen11_breite(int gr)   /* Platz aller Pillen samt Abstand dahinter */
{
    const char *h[2]; int n = warn_pillen11_texte(h), b = 0;
    for (int i = 0; i < n; i++) b += textbreite(1, gr, h[i]) + (gr >= 22 ? 28 : 20) + 12;
    return b;
}
static int warn_pillen11_bis(int x, int cy, int xr)
{
    const char *h[2]; int n = warn_pillen11_texte(h);
    int gr = (xr <= 0 || x + warn_pillen11_breite(22) <= xr) ? 22 : 18, pad = gr >= 22 ? 28 : 20, ph = gr >= 22 ? 36 : 30;
    for (int i = 0; i < n; i++) {
        int frei = xr > 0 ? xr - x - pad : 1 << 20;
        if (frei < 40) break;
        const char *t = textbreite(1, gr, h[i]) <= frei ? h[i] : kuerzen(1, gr, h[i], frei);
        int w = textbreite(1, gr, t) + pad; gold11(x, cy - ph / 2, w, ph, ph / 2, 1); text(x + pad / 2, gl11(cy - ph / 2, ph, gr), 1, gr, S_GOLD, t); x += w + 12;
    }
    return x;
}
static int warn_pillen11(int x, int cy) { return warn_pillen11_bis(x, cy, 0); }
/* Kopfzeile der inneren Seiten: Schriftzug | Seitentitel ... Schritte (1 Prüfen, 2 Auswählen, 3 Löschen)
 * NEU 1.3 (da_Chris86 20.11.2026: App und Browser sollen gleich aussehen): Kurzform kurz = nur der aktuelle Schritt mit Namen, die anderen
 * nur als Kreis - so passen Schritte und Optionen-Knopf nebeneinander. Gleiche Regel in fern_seite.html (schritte/schritteBreite). */
static int schritte11_breite_k(int schritt, bool kurz)
{
    const char *sn[3] = { T("Prüfen", "Scan"), T("Auswählen", "Select"), T("Löschen", "Delete") };
    int ges = 0; for (int i = 0; i < 3; i++) { bool nm = !kurz || i + 1 == schritt; ges += 40 + (nm ? 10 + textbreite(i + 1 == schritt ? 1 : 0, 24, sn[i]) : 0) + (i < 2 ? 12 + 40 + 12 : 0); }
    return ges;
}
static void schritte11_k(int xr, int cy, int schritt, bool kurz)
{
    const char *sn[3] = { T("Prüfen", "Scan"), T("Auswählen", "Select"), T("Löschen", "Delete") };
    int x = xr - schritte11_breite_k(schritt, kurz);
    for (int i = 0; i < 3; i++) {
        int nr = i + 1; char z[4]; snprintf(z, sizeof z, "%d", nr);
        if (nr < schritt) { kreis(x + 20, cy, 20, S_TEXT2); symbol(SYM_HAKEN, x + 10, cy - 10, 20, 0x0D1119); }
        else if (nr == schritt) { leuchten(x, cy - 20, 40, 40, 20, 12, S_TUERKIS, .5f); ring(x + 20, cy, 18.5f, 2.5f, S_TUERKIS); text_mitte(x + 20, gl11(cy - 20, 40, 22), 1, 22, S_TUERKIS, z); }
        else { ring(x + 20, cy, 19, 1.6f, S_GRAU3); text_mitte(x + 20, gl11(cy - 20, 40, 22), 0, 22, S_GRAU, z); }
        if (!kurz || nr == schritt) {
            x += 50;
            text(x, gl11(cy - 20, 40, 24), nr == schritt ? 1 : 0, 24, nr == schritt ? S_TEXT_W : S_GRAU, sn[i]);
            x += textbreite(nr == schritt ? 1 : 0, 24, sn[i]);
        } else x += 40;
        if (i < 2) { rechteck(x + 12, cy, 40, 2, S_LINIE); x += 64; }
    }
}
/* Schritte rechtsbündig an xr, wenn sie rechts von xl Platz haben: erst lang, sonst kurz, sonst gar nicht */
static void schritte11_passend(int xl, int xr, int cy, int schritt)
{
    if (schritt <= 0) return;
    if (xl + 12 <= xr - schritte11_breite_k(schritt, false)) schritte11_k(xr, cy, schritt, false);
    else if (xl + 12 <= xr - schritte11_breite_k(schritt, true)) schritte11_k(xr, cy, schritt, true);
}
static void kopf11(const char *titel, int schritt)
{
    int cy = R11_O + 22, x = R11_X;
    x += logo11(x, cy - 22) + 24;
    rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
    text(x, gl11(cy - 22, 44, 30), 1, 30, S_TEXT, titel); x += textbreite(1, 30, titel) + 24;
    if (schritt <= 0) return;   /* NEU 1.4 (PS5-Test 25.11.2026): Deinstallieren gehört nicht zu Prüfen/Auswählen/Löschen - ohne Schritte und Testmodus-Hinweis */
    x = warn_pillen11(x, cy);
    schritte11_passend(x, BREITE - R11_X, cy, schritt);   /* nur, wenn Platz ist (1.3: sonst in Kurzform) */
}

/* ------------------------------------------------------------------ obere Leiste der Startseite: Banner und drei Zeilen */
static const bild11 *konsole_bild11(void)
{
    stil11_laden();
    const char *t = K->MODELL_TYP; int i = !strcmp(t, "slim") ? 2 : !strcmp(t, "pro") ? 4 : 0;
    bool lw = !strcmp(t, "fat") ? !K->MODELL_DIGITAL : kern_kopplungs_stufe(K) == KOPPLUNG_BESTAETIGT;   /* Slim/Pro: Laufwerk gekoppelt = dran */
    return &b11_kon[i + (lw ? 0 : 1)];
}
static void chip11(int x, int y, int w, int h, int art, const float *sym, const bild11 *bild, const char *titel, const char *unter)
{   /* art: 0 Glas, 1 grün, 2 gold, 3 gestrichelt-grau (noch offen) */
    if (art == 1) gruen11(x, y, w, h, 16);
    else if (art == 2) gold11(x, y, w, h, 16, 1);
    else { flaeche f = F_KARTE11(); if (art == 3) { f.rand = S_GRAU3; f.rand_oben = f.rand_unten = .9f; } flaeche_zeichnen(x, y, w, h, 16, &f); }
    int ix = x + 24, tx = x + 24 + 58 + 20;
    if (bild && bild->px) { int bh = h - 16 > 90 ? 90 : h - 16, bw = bild->w * bh / bild->h; bild11_zeichnen(bild, ix + (58 - bw) / 2, y + (h - bh) / 2, bw, bh, 0); }
    else if (sym) symbol(sym, ix, y + (h - 58) / 2, 58, art == 1 ? S_GRUEN : art == 2 ? S_GOLD : S_GRAU2);
    int tb = x + w - 24 - tx, mitte = y + h / 2;
    text_passend(tx, mitte - 4, 1, 30, 26, art == 3 ? S_TEXT2 : S_TEXT_W, titel, tb);   /* 1.9 (Sprachtest 14.12.2026): erst kleiner, dann kürzen */
    text_passend(tx, mitte + 26, 0, 24, 20, art == 3 ? S_GRAU2 : S_GRAU, unter, tb);
}
/* NEU 1.1 (da_Chris86 15.11.2026: "Jailbreak über YouTube"): der Einstieg in Worten und als Kürzel */
static const char *jb_ueber11(const char *n, const char **kurz)
{
    *kurz = n;
    if (!n) return "";
    if (strstr(n, "YouTube") || strstr(n, "Y2JB")) { *kurz = "Y2JB"; return T("über YouTube", "via YouTube"); }
    if (strstr(n, "Netflix")) { *kurz = "NFNH"; return T("über Netflix", "via Netflix"); }
    if (strstr(n, "Ren'Py") || strstr(n, "yarpe")) { *kurz = "YARPE"; return T("über ein Ren'Py-Spiel", "via a Ren'Py game"); }
    if (strstr(n, "PS2")) { *kurz = "mast1c0re / Luac0re"; return T("über einen PS2-Spielstand", "via a PS2 save"); }
    if (strstr(n, "Lua")) { *kurz = "Lua"; return T("über ein Lua-Spiel", "via a Lua game"); }
    if (strstr(n, "ElNino")) { *kurz = "ElNino"; return T("über den Browser", "via the browser"); }   /* NEU 2.0 (Punkt 9 c, Prüfung 743 P3-1) */
    if (strstr(n, "Autoloader")) { *kurz = "WebKit-Autoloader"; return T("über den Browser", "via the browser"); }
    if (strstr(n, "WebKit") || strstr(n, "Browser")) { *kurz = "WebKit"; return strstr(n, T("möglich", "possible")) ? T("über den Browser (möglich)", "via the browser (possible)") : T("über den Browser", "via the browser"); }
    return n;
}
/* erster erkannter Jailbreak-Weg ("WebKit im Browser (möglich)"), NULL = keiner bzw. noch nicht nachgeschaut */
static const char *kopf_jb_name(void)
{
    if (!GESUCHT) return NULL;   /* während einer Frage ruht der Kern - dann darf gelesen werden */
    const char *warn = NULL, *jb = kern_jailbreak_erkannt(K, fa, &warn);
    if (!jb || !jb[0]) return NULL;
    sliste nm = r_split(fa, jb, ", ");
    return nm.n ? nm.e[0] : jb;
}
/* Jailbreak in Worten (da_Chris86 15.11.2026 13:42: der erkannte Weg, z. B. "über YouTube") */
static void start_oben11(bool fertig)
{
    int y = R11_O, h = 300, bw = 960;
    stil11_laden();
    leuchten(R11_X, y, bw, h, 24, 40, S_TUERKIS, .14f);
    if (b11_banner_b.px) bild11_zeichnen(&b11_banner_b, R11_X, y, bw, h, 24); else karte11(R11_X, y, bw, h, 24);
    { flaeche r = { false, V1(0, 0), 0x1E4A73, 1, 1, 1, 0, 0 }; flaeche_zeichnen(R11_X, y, bw, h, 24, &r); }
    int cx = R11_X + bw + 24, cw = BREITE - R11_X - cx, chh = (h - 32) / 3;
    /* Konsole: steht sofort fest (liest das System) */
    const char *reihe = kern_modell_name(K, T("Unbekanntes Modell", "Unknown model"));
    const char *titel = reihe;   /* 1.5 (da_Chris86 01.12.2026): das Laufwerk steht auf der eigenen Karte */
    const char *nr = kern_modell_nr(fa, KI.modell);
    chip11(cx, y, cw, chh, 0, SYM_KONSOLE, konsole_bild11(), titel, KI.firmware[0] ? VERB(fa, nr, " · Firmware ", KI.firmware) : nr);
    /* Laufwerks-Kopplung: liest PS5 Cleanup beim Start (nur lesen) */
    {
        /* 1.5 (da_Chris86 01.12.2026, mit Bild abgestimmt): Überschrift aus dem Kern, zweite Zeile je nach Konsole */
        const char *t = kern_laufwerk_text(K), *dp = strstr(t, ": ");
        int la = kern_laufwerk_art(K);
        chip11(cx, y + chh + 16, cw, chh, la, la == 1 ? SYM_SCHILD_HAKEN : SYM_SCHEIBE, NULL, dp ? a_kopie_n(fa, t, (size_t)(dp - t)) : t, kern_laufwerk_unter(K));
    }
    /* Jailbreak: erst nach dem Nachschauen bekannt */
    {
        int jy = y + 2 * (chh + 16);
        const char *warn = NULL, *jb = fertig && !G.beschaeftigt ? kern_jailbreak_erkannt(K, fa, &warn) : NULL;
        if (!fertig || G.beschaeftigt) chip11(cx, jy, cw, chh, 3, G.beschaeftigt ? SYM_LAEDT : SYM_JAILBREAK, NULL, T("Jailbreak", "Jailbreak"),   /* PS5-Test 15.11.2026: der stehende Dreh-Kreis sah aus wie ein halber Balken */ G.beschaeftigt ? T("wird erkannt …", "being detected …") : T("noch nicht geprüft", "not checked yet"));
        else if (!jb) chip11(cx, jy, cw, chh, 0, SYM_JAILBREAK, NULL, T("Jailbreak", "Jailbreak"), T("kein Einstieg gefunden", "no entry found"));
        else {
            sliste nm = r_split(fa, jb, ", ");
            const char *erst = nm.n ? nm.e[0] : jb;
            const char *kurz, *ueber = jb_ueber11(erst, &kurz);
            const char *unter = VERB(fa, kurz, " · ", nm.n > 2 ? a_fmt(fa, T("bleibt geschützt · %d weitere erkannt", "stays protected · %d more detected"), nm.n - 1) : nm.n == 2 ? T("bleibt geschützt · 1 weitere erkannt", "stays protected · 1 more detected") : T("bleibt geschützt", "stays protected"));
            chip11(cx, jy, cw, chh, 2, SYM_SCHILD_HAKEN, NULL, VERB(fa, T("Jailbreak", "Jailbreak"), " ", ueber), unter);
        }
    }
}

/* ------------------------------------------------------------------ Bereichskacheln (Startseite) */
static int kat_index11(int k) { switch (k) { case 1: return 0; case 6: return 1; case 2: return 2; case 3: return 3; case 4: return 4; case 5: return 5; default: return 6; } }
static void bereichskachel11_n(int x, int y, int w, int h, int k, const char *name, const char *gr, const char *zahl);
static void bereichskachel11(int x, int y, int w, int h, int k, const char *gr, const char *zahl) { bereichskachel11_n(x, y, w, h, k, kern_kat_name(k), gr, zahl); }
/* NEU 2.0 (Neuentwurf): mit eigenem Namen - für die Reiter Spiele / Medien / Weiteres auf der Weiche */
static void bereichskachel11_n(int x, int y, int w, int h, int k, const char *name, const char *gr, const char *zahl)
{
    bool jb = k == 7;
    flaeche f = { true, V2(180, 0x243140, .55f, 0x18212D, .62f), jb ? 0x4A3B16 : 0xFFFFFF, jb ? 1 : .14f, jb ? 1 : .09f, 1, .08f, 0xFFFFFF };
    leuchten(x, y + 8, w, h, 16, 20, 0x000000, .3f);
    flaeche_zeichnen(x, y, w, h, 16, &f);
    text_passend_mitte(x + 20, y + 22 + 26, 2, 26, 18, jb ? S_GOLD : S_TEXT, name, w - 40);   /* 1.7 (Rundgang 6 Sprachen): bis 18, dann erst kürzen; 1.9 (da_Chris86 14.12.2026): mittig wie das Symbol */
    const bild11 *b = &b11_sym_g[kat_index11(k)];
    int bh = h - 22 - 34 - 12 - 40 - 6 - 30 - 22; if (bh > 110) bh = 110; if (bh < 50) bh = 50;
    int bw = 132 * bh / 110;
    if (b->px) bild11_zeichnen(b, x + (w - bw) / 2, y + 22 + 34 + (h - 22 - 34 - 82 - 22 - bh) / 2, bw, bh, 0);
    text_passend_mitte(x + 22, y + h - 22 - 30 - 6, 3, 40, 26, S_TEXT_W, gr, w - 44);   /* NEU 1.1 (PS5-Test 15.11.2026: "487,8 …"): erst kleiner, dann kürzen; 1.9: mittig */
    text_passend_mitte(x + 22, y + h - 22, 0, 24, 24, S_GRAU, zahl, w - 44);
}
/* große Wege-Kachel unten (✕ Selbst auswählen / △ Alles bereinigen) */
static void weg11(int x, int y, int w, int h, bool blau, knopfart k, const char *titel, const char *satz)
{
    if (blau) { leuchten(x, y, w, h, 24, 32, S_BLAU, .40f); flaeche f = F_WEG11(); flaeche_zeichnen(x, y, w, h, 24, &f); }
    else { flaeche f = F_WEGGOLD11(); flaeche_zeichnen(x, y, w, h, 24, &f); }
    int cx = x + 28 + 29, cy = y + h / 2;
    bool an = knopf_leuchtet(k);   /* NEU 1.3: gedrückte Taste leuchtet kurz auf */
    kreis(cx, cy, 29, an ? (blau ? LEUCHT_GRUND : S_GOLD) : blau ? 0x3A5A8C : 0x2A2410);
    ring(cx, cy, 28, 2, blau ? 0xF0F4FA : S_GOLD);
    const float *s = k == KN_X ? SYM_KN_KREUZ : k == KN_DREIECK ? SYM_KN_DREIECK : k == KN_QUADRAT ? SYM_KN_QUADRAT : SYM_KN_KREIS;
    symbol(s, cx - 13, cy - 13, 26, an ? LEUCHT_ZEICHEN : blau ? S_TEXT_W : S_GOLD);
    int tx = x + 28 + 58 + 22, tb = x + w - 28 - tx;
    passend p = einpassen(0, 26, 24, 22, satz, tb, 2);
    int th = 34 + 6 + p.z.n * p.lh, ty = y + (h - th) / 2;
    text_passend(tx, ty + 30, 3, 32, 24, S_TEXT_W, titel, tb);
    for (int i = 0; i < p.z.n; i++) text(tx, ty + 34 + 6 + p.gr + i * p.lh, 0, p.gr, S_TEXT2, p.z.z[i]);
}

/* ------------------------------------------------------------------ Speicher der Laufwerke (alle 5 s neu gelesen) */
typedef struct { bool da[4]; long long frei[4], ges[4]; int usb_n; } speicher11;
static speicher11 speicher11_holen(void)
{
    static Uint32 zeit = 0; static speicher11 s;
    if (!zeit || SDL_GetTicks() - zeit > 5000) {
        for (int o = 0; o < 4; o++) s.da[o] = plattform_speicher(o, &s.frei[o], &s.ges[o]) && s.ges[o] > 0;
        s.usb_n = plattform_usb_anzahl(); zeit = SDL_GetTicks();
    }
    return s;
}
static const char *ort_name11(int o, int usb_n)
{
    switch (o) { case 0: return T("Interne SSD", "Internal SSD"); case 1: return T("M.2-SSD", "M.2 SSD"); case 2: return T("Erweiterter Speicher", "Extended storage");
    default: return usb_n > 1 ? a_fmt(fa, T("USB-Laufwerke (%d)", "USB drives (%d)"), usb_n) : T("USB-Laufwerk", "USB drive"); }
}

/* ------------------------------------------------------------------ Statusleiste rechts neben den Reitern
 * NEU 2.0 (Spez "Liste in der geöffneten Kachel" Punkt 1, da_Chris86 26.12.2026): Konsole (dasselbe Bild wie auf der Startseite, Modell,
 * Modellnummer · Firmware), je vorhandenes Laufwerk ein Balken mit "frei", Laufwerks-Kopplung und Jailbreak - Daten wie auf der Startseite
 * (start_oben11, speicher11_holen). Rechtsbündig bis BREITE - R11_X, Höhe th; links nie über xl hinaus (Reiter). Rückgabe: linke Kante.
 * NEU 2.0 (da_Chris86 26.12.2026 19:38, "was soll das denn" - Bild: nur noch Symbole): es wird NICHTS mehr weggelassen. Immer zu sehen:
 * Konsolenbild + Modell + Firmware, ALLE Laufwerke mit Balken und Größe, Kopplung und Jailbreak mit Text. Passt es nicht, wird nur gekürzt,
 * Stufe für Stufe: (1) "frei" weg, (2) Balken 70 -> 40, (3) Größe kürzer ("291 GB", TB mit einer Nachkommastelle "1,4 TB"), (4) Modell ohne
 * Modellnummer ("PS5 Pro · 14.23"), (5) Kopplung kurz ("Laufwerk" mit Haken-Schild / "Kein Laufwerk" / "Koppeln offen" / "Entkoppeln offen" /
 * "Kopplung unklar"), (6) Jailbreak kurz ("Kein Jailbreak" statt "Kein Jailbreak erkannt"; erkannt steht ohnehin nur der Name, z. B.
 * "ElNino"), (7) Schrift 21 -> 19, (8) Innenabstand 14 -> 10 und Lücken 10 -> 6, (9) Balken 24, (10) Schrift 17, (11) der jeweils längste
 * Text mit "…" (nie kürzer als 40 Punkte).
 * NEU 2.0 (Prüfung 750 Nr. 8): nie über die Reiter. Die Reiter fragen vorher die Breite der Leiste ab (statusleiste11_min) und geben Platz
 * (reiter11_stufe): reicht er nach Stufe 10 nicht, zeichnen sie sich kompakt (nur der gewählte mit Namen) - Kopplung und Jailbreak behalten so
 * ihren Text; reicht er auch nach Stufe 11 nicht, bekommt der Name des gewählten Reiters "…". Erst dann (12) Laufwerksname und Größe mit "…"
 * (nie kürzer als 40 Punkte). NEU 2.0 (Prüfung 751 Nr. 3): (13) harte Grenze - reicht auch das nicht, alle Texte weiter bis zum ersten
 * Buchstaben mit "…" (nichts fällt weg, nie über R1/Reiter). Dieselbe Funktion zeichnet Fernseher und TV-App (anzeige.h füllt stl11
 * aus tv.stl) - der Browser (fern_seite.html statusLeiste/stlStufen) macht dieselben Stufen. */
typedef struct {
    const bild11 *kb; const char *mn, *nr, *fw;   /* Konsolenbild, Modell ("PS5 Pro"), Modellnummer ("CFI-7216", sonst ""), Firmware ("14.23") */
    int la; const char *lt;                       /* Kopplung: 1 grün (Laufwerk da), 0 kein Laufwerk, 3 offen/unklar; lt = Titel (vor ": ") */
    const char *jk, *jt;                          /* Jailbreak: Kurzname ("" = keiner), Text ("ElNino" bzw. "Kein Jailbreak erkannt") */
    int nl; const char *lwn[4]; long long fr[4], ge[4];   /* Laufwerke: Name, frei, gesamt (in Byte) */
} stl11;
static const char *stl11_rund(long long b)   /* Stufe 3: "291 GB" ohne Nachkommastelle, TB mit einer ("1,4 TB") - Komma wie kern_groesse_text */
{
    const double KB = 1024, MB = KB * 1024, GB = MB * 1024, TB = GB * 1024; double v; const char *e;
    if (b >= TB) {   /* NEU 2.0 (Prüfung 750 Nr. 9): 1,45 TB frei wurde "1 TB", 1,5 TB "2 TB" */
        long long z = (long long)((double)b / TB * 10 + .5);
        return VERB(fa, kern_zahl_n0(fa, z / 10), SP_SPRACHE == SP_ENG ? "." : ",", a_fmt(fa, "%lld", z % 10), " TB");
    }
    if (b >= GB) { v = (double)b / GB; e = " GB"; }
    else if (b >= MB) { v = (double)b / MB; e = " MB"; } else return kern_groesse_text(fa, b);
    return VERB(fa, kern_zahl_n0(fa, (long long)(v + .5)), e);
}
static bool stl11_titel_ist(const char *lt, const char *satz)   /* lt = Titel des Kern-Satzes (kern_laufwerk_text, Teil vor ": ")? */
{
    const char *dp = strstr(satz, ": "); size_t n = dp ? (size_t)(dp - satz) : strlen(satz);
    while (n > 0 && satz[n - 1] == ' ') n--;
    size_t m = strlen(lt); while (m > 0 && lt[m - 1] == ' ') m--;
    return m == n && !strncmp(lt, satz, n);
}
static const char *stl11_kopplung_kurz(int la, const char *lt)
{
    if (la == 1) return T("Laufwerk", "Disc drive");   /* der grüne Schild mit Haken zeigt "gekoppelt" */
    if (la == 0) return T("Kein Laufwerk", "No disc drive");
    /* Zustand offen: die TV-App bekommt nur den Titel - am Titel erkennen (dieselben Sätze wie kern_laufwerk_text, gleiche Sprache).
     * Bewusst nicht "entkoppelt": Sonys Zustand 4 heißt "Entkoppeln begonnen, aber nicht abgeschlossen" */
    if (stl11_titel_ist(lt, T("Koppeln nicht abgeschlossen: Das Koppeln wurde begonnen, aber nicht abgeschlossen.", "Pairing not finished: pairing was started but not completed.")))
        return T("Koppeln offen", "Pairing open");
    if (stl11_titel_ist(lt, T("Entkoppeln nicht abgeschlossen: Das Entkoppeln wurde begonnen, aber nicht abgeschlossen.", "Unpairing not finished: unpairing was started but not completed.")))
        return T("Entkoppeln offen", "Unpairing open");
    return T("Kopplung unklar", "Pairing unclear");
}
typedef struct { const char *mn, *ku, *lt, *jt, *ln[4], *lf[4]; int gr, pad, gap, bar, iw, ih, stufe; } stl11_st;   /* stufe: erreichte Stufe (Prüfung 751: Messung) */
static int stl11_breiten(const stl11 *d, const stl11_st *s, int *kw, int *lw, int *jw, int *dw)
{
    int nl = d->nl > 4 ? 4 : d->nl < 0 ? 0 : d->nl;
    *kw = s->pad + (s->iw ? s->iw + 10 : 0) + textbreite(1, s->gr, s->mn) + (s->ku[0] ? 8 + textbreite(0, s->gr, s->ku) : 0) + s->pad;
    *lw = s->pad + 26 + 10 + textbreite(1, s->gr, s->lt) + s->pad;
    *jw = s->pad + 26 + 10 + textbreite(1, s->gr, s->jt) + s->pad;
    int ges = *kw + s->gap + *lw + s->gap + *jw;
    for (int o = 0; o < nl; o++) { dw[o] = s->pad + textbreite(1, s->gr, s->ln[o]) + 10 + s->bar + 10 + textbreite(0, s->gr, s->lf[o]) + s->pad; ges += dw[o] + s->gap; }
    return ges;
}
/* NEU 2.0 (Prüfung 751 Nr. 1): die Reiter fragen nur die Breite ab (statusleiste11_min) - dabei still kürzen: kein "ZU LANG", keine "~"-Zeile.
 * Beim Zeichnen ist das Kürzen in Stufe 11/12 gewollt (kuerzen_still: kein "ZU LANG", aber die "~"-Zeile für den Vergleich mit dem Browser) */
static bool stl11_messen;
static const char *stl11_kuerzen(int f, int gr, const char *t, int w)
{
#ifdef VORSCHAU
    if (stl11_messen) { FILE *v = vt_texte; vt_texte = NULL; const char *r = kuerzen_still(f, gr, t, w); vt_texte = v; return r; }
#endif
    return kuerzen_still(f, gr, t, w);
}
/* Stufe 11/12: von den n Texten jeweils den längsten mit "…" kürzen, bis die Leiste rechts von xl + 16 Platz hat (nie kürzer als 40 Punkte) */
/* NEU 2.0 (Prüfung 751 Nr. 3): Mindestmaß der letzten Stufe 13 - der erste Buchstabe mit "…" (der Text fällt nie ganz weg) */
static int stl11_mindest(int f, int gr, const char *t)
{
    const char *q = t; if (!*q) return 0; cp_naechstes(&q);
    return textbreite(f, gr, VERB(fa, a_kopie_n(fa, t, (size_t)(q - t)), "…"));
}
/* mind = kleinste Breite je Text: 40 (Stufe 11/12) oder 0 = stl11_mindest (Stufe 13) */
static int stl11_runden(const stl11 *d, stl11_st *s, const char **pp[], const int *fo, int n, int xl, int ges, int mind, int *kw, int *lw, int *jw, int *dw)
{
    int xr = BREITE - R11_X;
    for (int runde = 0; runde < 48 && xr - ges < xl + 16; runde++) {
        int bi = -1, bw = 0, bm = 0;
        for (int i = 0; i < n; i++) { int w = textbreite(fo[i], s->gr, *pp[i]), m = mind ? mind : stl11_mindest(fo[i], s->gr, *pp[i]); if (w > m && w > bw) { bw = w; bi = i; bm = m; } }
        if (bi < 0) break;
        int nw = bw - ((xl + 16) - (xr - ges)); if (nw < bm) nw = bm;
        *pp[bi] = stl11_kuerzen(fo[bi], s->gr, *pp[bi], nw);
        ges = stl11_breiten(d, s, kw, lw, jw, dw);
    }
    return ges;
}
/* Stufe wählen (höchstens bis smax: 11 = alle Stufen außer Laufwerksname/Größe, 12 = auch diese, 13 = alle Texte bis zum ersten Buchstaben mit "…") und die Maße füllen. Rückgabe: Gesamtbreite */
static int stl11_stufen(const stl11 *d, int xl, int th, int smax, stl11_st *s, int *kw, int *lw, int *jw, int *dw)
{
    int xr = BREITE - R11_X, nl = d->nl > 4 ? 4 : d->nl < 0 ? 0 : d->nl;
    int ih = th - 10, iw = d->kb && d->kb->px && d->kb->h > 0 ? d->kb->w * ih / d->kb->h : 0;
    const char *lt0 = d->lt ? d->lt : ""; { size_t m = strlen(lt0); while (m > 0 && lt0[m - 1] == ' ') m--; lt0 = a_kopie_n(fa, lt0, m); }   /* Französisch: "… terminé " */
    const char *lk = stl11_kopplung_kurz(d->la, lt0), *jt0 = d->jt ? d->jt : "", *jn = d->jk && d->jk[0] ? d->jk : T("Kein Jailbreak", "No jailbreak");
    const char *nr = d->nr ? d->nr : "", *fw = d->fw ? d->fw : "";
    const char *ku_l = VERB(fa, nr, nr[0] && fw[0] ? " · " : "", fw), *ku_k = fw[0] ? fw : nr;
    const char *f_l[4], *f_o[4], *f_r[4];
    for (int o = 0; o < nl; o++) { f_o[o] = kern_groesse_text(fa, d->fr[o]); f_l[o] = VERB(fa, f_o[o], T(" frei", " free")); f_r[o] = stl11_rund(d->fr[o]); }
    int ges = 0;
    for (int st = 0; st <= smax; st++) {
        s->mn = d->mn ? d->mn : ""; s->ku = st >= 4 ? ku_k : ku_l; s->lt = st >= 5 ? lk : lt0; s->jt = st >= 6 ? jn : jt0;
        s->gr = st >= 10 ? 17 : st >= 7 ? 19 : 21; s->pad = st >= 8 ? 10 : 14; s->gap = st >= 8 ? 6 : 10; s->bar = st >= 9 ? 24 : st >= 2 ? 40 : 70;
        s->iw = iw; s->ih = ih; s->stufe = st;
        for (int o = 0; o < nl; o++) { s->ln[o] = d->lwn[o] ? d->lwn[o] : ""; s->lf[o] = st >= 3 ? f_r[o] : st >= 1 ? f_o[o] : f_l[o]; }
        ges = stl11_breiten(d, s, kw, lw, jw, dw);
        if (xr - ges >= xl + 16) break;
        if (st >= 11) {   /* 11: die vier Texte der Schilder; 12: dazu Laufwerksname und Größe - nichts fällt weg */
            const char **pp[12] = { &s->lt, &s->jt, &s->ku, &s->mn }; int fo[12] = { 1, 1, 0, 1 }, n = 4;
            ges = stl11_runden(d, s, pp, fo, n, xl, ges, 40, kw, lw, jw, dw);
            if (st >= 12 && xr - ges < xl + 16) {
                for (int o = 0; o < nl; o++) { pp[n] = &s->ln[o]; fo[n++] = 1; pp[n] = &s->lf[o]; fo[n++] = 0; }
                ges = stl11_runden(d, s, pp + 4, fo + 4, n - 4, xl, ges, 40, kw, lw, jw, dw);
                /* NEU 2.0 (Prüfung 751 Nr. 3): 13 = harte Grenze - reicht auch das nicht, alle Texte weiter bis zum ersten Buchstaben mit "…"
                 * (nichts fällt weg, die Leiste zeichnet nie über R1/Reiter, solange die Mindestmaße Platz haben - gemessen: test/kern/lauf_browser_tv.sh eng) */
                if (st >= 13 && xr - ges < xl + 16) ges = stl11_runden(d, s, pp, fo, n, xl, ges, 0, kw, lw, jw, dw);
            }
            if (xr - ges >= xl + 16) break;   /* passt jetzt - die nächste Stufe käme zum selben Ergebnis (s->stufe bleibt die erreichte) */
        }
    }
    return ges;
}
/* NEU 2.0 (Prüfung 750 Nr. 8): Breite der Leiste nach Stufe smax (10 bzw. 11) - so viel Platz lassen die Reiter rechts frei (plus 16 Abstand) */
static int statusleiste11_min_d(const stl11 *d, int th, int smax) { stl11_st s; int kw, lw, jw, dw[4]; stl11_messen = true; int g = stl11_stufen(d, BREITE, th, smax, &s, &kw, &lw, &jw, dw); stl11_messen = false; return g; }
static int statusleiste11_d(const stl11 *d, int xl, int ty, int th)
{
    stil11_laden();
    int xr = BREITE - R11_X, nl = d->nl > 4 ? 4 : d->nl < 0 ? 0 : d->nl;
    stl11_st s; int kw = 0, lw = 0, jw = 0, dw[4] = { 0 };
    int ges = stl11_stufen(d, xl, th, 13, &s, &kw, &lw, &jw, dw), iw = s.iw, ih = s.ih;
#ifdef VORSCHAU   /* NEU 2.0 (Prüfung 751 Nr. 3): Luft zwischen R1/Reitern (+16) und der Leiste - test/kern/lauf_browser_tv.sh: negativ = Fehler */
    { static int a_l = -99999, a_r = -99999; if (xr - ges != a_l || xl != a_r) { a_l = xr - ges; a_r = xl; printf("VORSCHAU STATUSLEISTE links=%d reiter_ende=%d luft=%d stufe=%d\n", a_l, a_r, a_l - a_r - 16, s.stufe); fflush(stdout); } }
    if (vt_texte) fprintf(vt_texte, "#STL stufe=%d luft=%d\n", s.stufe, xr - ges - xl - 16);   /* Prüfung 751 Nr. 5: Stufe und Luft je Bild für den Vergleich mit dem Browser */
#endif
    int x = xr - ges, cy = ty + th / 2, bl = gl11(ty, th, s.gr), pad = s.pad, gap = s.gap, gr = s.gr;
    {   flaeche f = { true, V1(0x101826, .75f), 0x5B9BF0, .25f, .25f, 2, 0, 0 }; flaeche_zeichnen(x, ty, kw, th, 14, &f);
        int tx = x + pad;
        if (iw) { bild11_zeichnen(d->kb, tx, ty + 5, iw, ih, 0); tx += iw + 10; }
        text(tx, bl, 1, gr, S_TEXT_W, s.mn); tx += textbreite(1, gr, s.mn) + 8;
        if (s.ku[0]) text(tx, bl, 0, gr, 0xC0CADA, s.ku);
        x += kw + gap; }
    for (int o = 0; o < nl; o++) {
        flaeche f = { true, V1(0x101826, .75f), 0x5B9BF0, .25f, .25f, 2, 0, 0 }; flaeche_zeichnen(x, ty, dw[o], th, 14, &f);
        int tx = x + pad; text(tx, bl, 1, gr, S_TEXT_W, s.ln[o]); tx += textbreite(1, gr, s.ln[o]) + 10;
        float an = d->ge[o] > 0 ? (float)(d->ge[o] - d->fr[o]) / (float)d->ge[o] : 0.f; if (an < 0) an = 0; if (an > 1) an = 1;
        { flaeche sb = { false, V1(0xFFFFFF, .12f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(tx, cy - 5, s.bar, 10, 5, &sb); }
        if (an > 0) rund(tx, cy - 5, (int)(s.bar * an) < 10 ? 10 : (int)(s.bar * an), 10, 5, S_TUERKIS);
        tx += s.bar + 10; text(tx, bl, 0, gr, 0xC0CADA, s.lf[o]);
        x += dw[o] + gap;
    }
    {   if (d->la == 1) gruen11(x, ty, lw, th, 14);
        else { flaeche f = { true, V1(0x101826, .75f), 0x5B9BF0, .25f, .25f, 2, 0, 0 }; flaeche_zeichnen(x, ty, lw, th, 14, &f); }
        symbol(d->la == 1 ? SYM_SCHILD_HAKEN : SYM_SCHEIBE, x + pad, cy - 13, 26, d->la == 1 ? S_GRUEN : S_GRAU2);
        text(x + pad + 26 + 10, bl, 1, gr, S_TEXT_W, s.lt);
        x += lw + gap; }
    {   bool jb = d->jk && d->jk[0];
        if (jb) gold11(x, ty, jw, th, 14, 1);
        else { flaeche f = { true, V1(0x101826, .75f), 0x5B9BF0, .25f, .25f, 2, 0, 0 }; flaeche_zeichnen(x, ty, jw, th, 14, &f); }
        symbol(jb ? SYM_SCHILD_HAKEN : SYM_JAILBREAK, x + pad, cy - 13, 26, jb ? S_GOLD : S_GRAU2);
        text(x + pad + 26 + 10, bl, 1, gr, S_TEXT_W, s.jt); }
    return xr - ges;
}
static void stl11_kern(stl11 *d)   /* Fernseher: Daten aus dem Kern (wie fern_tv.h fd_statusleiste) */
{
    memset(d, 0, sizeof *d);
    speicher11 sp = speicher11_holen();
    const char *mn = kern_modell_name(K, T("PS5", "PS5")), *kl = strstr(mn, " (");
    if (kl) mn = a_kopie_n(fa, mn, (size_t)(kl - mn));
    const char *nr = kern_modell_nr(fa, KI.modell);
    if (strncmp(nr, "CFI", 3)) nr = "";
    d->mn = mn; d->nr = nr; d->fw = KI.firmware; d->kb = konsole_bild11();
    d->la = kern_laufwerk_art(K);
    const char *lt = d->la == 1 ? T("Laufwerk", "Disc drive") : d->la == 0 ? T("Kein Laufwerk", "No disc drive") : NULL;
    if (!lt) { const char *t = kern_laufwerk_text(K), *dp = strstr(t, ": "); lt = dp ? a_kopie_n(fa, t, (size_t)(dp - t)) : t; }
    d->lt = lt;
    const char *jn = kopf_jb_name(), *jk = NULL; if (jn) jb_ueber11(jn, &jk);
    d->jk = jk ? jk : ""; d->jt = jk && jk[0] ? jk : T("Kein Jailbreak erkannt", "No jailbreak detected");
    static const char *const LWK[4] = { "SSD", "M.2", NULL, "USB" };
    for (int o = 0; o < 4; o++) if (sp.da[o]) { d->lwn[d->nl] = o == 2 ? T("Erweitert", "Extended") : LWK[o]; d->fr[d->nl] = sp.frei[o]; d->ge[d->nl] = sp.ges[o]; d->nl++; }
}
static int statusleiste11(int xl, int ty, int th) { stil11_laden(); stl11 d; stl11_kern(&d); return statusleiste11_d(&d, xl, ty, th); }
static int statusleiste11_min(int th, int smax) { stil11_laden(); stl11 d; stl11_kern(&d); return statusleiste11_min_d(&d, th, smax); }
/* NEU 2.0 (Prüfung 750 Nr. 8): Reiter links neben der Statusleiste (rt_reiterleiste, rueckwahl_zeichnen, az_reiterleiste). n Reiter: grund[i] =
 * Breite ohne Namen (inkl. Lücke danach), nw[i] = Name + 8; x0 = Anfang des ersten Reiters, rest = was nach dem letzten noch kommt (20 + R1).
 * g10/g11 = rechte Kante, die die Leiste nach Stufe 10 bzw. 11 frei lässt (reiter11_grenze). Rückgabe: 0 alle mit Namen, 1 kompakt (nur der
 * gewählte mit Namen - wie seit 1.4 bei Platzmangel), 2 kompakt und der Name des gewählten mit "…" auf *nmax Punkte (nie kürzer als 40; reicht
 * auch das nicht, kürzt die Leiste in Stufe 12 Laufwerksname und Größe) */
static int reiter11_stufe(int n, const int *grund, const int *nw, int akt, int x0, int rest, int g10, int g11, int *nmax)
{
    int e0 = x0 + rest, e1 = x0 + rest;
    for (int i = 0; i < n; i++) { e0 += grund[i] + nw[i]; e1 += grund[i] + (i == akt ? nw[i] : 0); }
    *nmax = akt >= 0 && akt < n ? nw[akt] - 8 : 0;
    if (e0 <= g10) return 0;
    if (e1 <= g11 || akt < 0 || akt >= n) return 1;
    int w = *nmax - (e1 - g11); *nmax = w < 40 ? (*nmax < 40 ? *nmax : 40) : w;
    return 2;
}
/* F-065 (30.12.2026): ist es eng, steht die Zahl kurz da ("123/456" statt "123 von 456") - erst danach wird ein Name gekürzt. Browser: reiterKurz */
static const char *reiter11_kurz(const char *t)
{
    const char *p = t; while (*p >= '0' && *p <= '9') p++;
    if (p == t || !*p) return t;
    const char *q = p; while (*q && !(*q >= '0' && *q <= '9')) q++;
    return *q ? VERB(fa, a_kopie_n(fa, t, (size_t)(p - t)), "/", q) : t;
}
/* NEU 2.1 (Arbeitsplan C): auch dann zu lang (über 100 Titel in allen Reitern gewählt und alle Laufwerke da)? Erst kleinere Schrift, gekürzt wird nur, was auch
 * mit 18 nicht passt. *g = Schriftgröße */
static const char *reiter11_name(const char *t, int nmax, int *g)
{
    for (*g = 24; *g > 18 && textbreite(1, *g, t) > nmax; *g -= 2) {}
    return textbreite(1, *g, t) > nmax ? kuerzen(1, *g, t, nmax) : t;
}
static int reiter11_grenze(int stl_min) { return BREITE - R11_X - stl_min - 16; }

/* ------------------------------------------------------------------ Startseite (vor dem Nachschauen, beim Nachschauen, danach) */
/* NEU 1.3 (da_Chris86 20.11.2026: "Bekommt der Nutzer eine Info, was in 1.2 neu ist?" - bis 1.2 stand nur "Update x verfügbar" in
 * der Pille unten): gibt es eine neuere Version, steht im freien Platz der linken Karte, was darin neu ist - aus den Release-Notes
 * (upd_punkte_holen). Nur ganze Punkte bzw. ganze Sätze, so viele wie Platz haben - nichts wird mit "…" abgeschnitten (da_Chris86
 * 01.11.2026: "Um was bringen mir die ganzen Zusatztexte, wenn die Hälfte davon abgeschnitten wird?"). Alles steht im Protokoll. */
static void start_neu11(int x, int y, int w, int h)
{
    char un[32]; upd_holen(un, sizeof un);
    if (h < 120) return;
    char (*p)[UPD_NEU_LAENGE] = a_hole(fa, sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE]));
    bool saetze = false, eigen = !un[0]; int n;
    char kh[320] = ""; karte_aktuell(!eigen, NULL, kh, sizeof kh);   /* NEU 1.8: Hinweis vom Rückmelde-Server (z. B. ein bekanntes Problem) */
    if (eigen) {   /* NEU 1.7 (da_Chris86 08.12.2026: "es ist halt so leer"): ohne neuere Version - was in DIESER Version neu ist */
        /* 1.9 (da_Chris86 14.12.2026: "das soll ja nicht fest in der App sein ... Deswegen heißt es ja Live-Kachel", "Version 1.9 dürfte
         * da noch gar nicht stehen"): nur, was der Rückmelde-Server für diese Version schickt - keine feste Liste mehr im Programm. Ohne
         * Punkte keine Überschrift "Neu in x" (nur die Live-Zeile), ohne beides kein Kästchen. */
        n = karte_aktuell(false, p, NULL, 0);
        if (n == 0 && !kh[0]) return;
        if (n == 0) { int zn = umbrechen(0, 22, kh, w - 48).n; if (zn > 2) zn = 2; int bh = 64 + (zn - 1) * 28; y += h - bh; h = bh; }   /* nur die Live-Zeile: kleines Kästchen unten statt eines leeren Felds */
        snprintf(un, sizeof un, "%s", VERSION_HAUPT);
        flaeche f = F_FELD11(); flaeche_zeichnen(x, y, w, h, 16, &f);
        if (n > 0) text(x + 24, y + 36, 1, 22, S_TUERKIS, a_fmt(fa, T("NEU IN %s", "NEW IN %s"), un));
    } else {
        n = neu_punkte_update(p, &saetze);   /* NEU 1.8: Rückmelde-Server, sonst Release-Notes */
        gold11(x, y, w, h, 16, 1);
        text(x + 24, y + 36, 1, 22, S_GOLD, a_fmt(fa, T("NEU IN %s", "NEW IN %s"), un));
        const char *li = T("Alles dazu: github.com/xXBneutzerNameXx/PS5-Cleanup", "Details: github.com/xXBneutzerNameXx/PS5-Cleanup");
        if (n == 0) li = T("Was neu ist: github.com/xXBneutzerNameXx/PS5-Cleanup", "What's new: github.com/xXBneutzerNameXx/PS5-Cleanup");
        text_passend(x + 24, y + h - 20, 0, 20, 16, S_GRAU, li, w - 48);
    }
    int py = y + 36 + 40, unten = eigen ? y + h - 24 : y + h - 20 - 32;   /* Grundlinie der ersten Zeile; tiefer darf keine Zeile stehen */
    if (kh[0]) {   /* NEU 1.8: der Hinweis steht unten im Kästchen (goldfarben, höchstens zwei Zeilen) - die Punkte darüber */
        zeilen z = umbrechen(0, 22, kh, w - 48); int zn = z.n < 2 ? z.n : 2, hy = unten - (zn - 1) * 28;
        for (int q = 0; q < zn; q++) text(x + 24, hy + q * 28, 0, 22, S_GOLD_T, q == 1 && z.n > 2 ? kuerzen_still(0, 22, zeilen_rest(&z, 1), w - 48) : z.z[q]);
        unten = hy - 28 - 8;
    }
    if (n == 0) {   /* NEU 1.8 (Befund I3): nie ein leeres Kästchen - ehrlich sagen, dass die Neuerungen gerade fehlen */
        if (eigen) return;   /* 1.9: ohne Server-Punkte steht nur die Live-Zeile im Kästchen */
        absatz_max(x + 24, py, 0, 24, S_TEXT2, T("Was in dieser Version neu ist, konnte PS5 Cleanup gerade nicht laden.", "PS5 Cleanup could not load what is new in this version right now."), w - 48, 32, py + 64 <= unten ? 3 : 1);
        return;
    }
    if (saetze) {   /* ganze Sätze des englischen Kurztexts, solange sie passen */
        const char *t = NULL; zeilen zt = {0};
        for (int i = 0; i < n; i++) {
            const char *v = t ? VERB(fa, t, " ", p[i]) : a_kopie(fa, p[i]);
            zeilen z = umbrechen(0, 22, v, w - 48);
            if (py + (z.n - 1) * 30 > unten) break;
            t = v; zt = z;
        }
        for (int q = 0; q < zt.n; q++) text(x + 24, py + q * 30, 0, 22, S_TEXT2, zt.z[q]);
        return;
    }
    for (int i = 0; i < n; i++) {   /* je Punkt seine Überschrift, ganz oder gar nicht - passt einer nicht, die nächsten */
        zeilen z = umbrechen(0, 24, p[i], w - 48 - 24);
        if (z.n > 3 || py + (z.n - 1) * 32 > unten) continue;
        text(x + 24, py, 1, 24, eigen ? S_TUERKIS : S_GOLD, "•");
        for (int q = 0; q < z.n; q++) text(x + 24 + 24, py + q * 32, 0, 24, S_TEXT2, z.z[q]);
        py += z.n * 32 + 6;
    }
}
static void start_vorher11(int y, int h)
{
    /* links: Nachschauen; rechts: So geht's */
    int lw = 620, rx = R11_X + lw + 24, rw = BREITE - R11_X - rx;
    karte11(R11_X, y, lw, h, 20);
    text(R11_X + 32, y + 32 + 40, 3, 40, S_TEXT_W, T("Bereit zum Nachschauen", "Ready to scan"));
    int ah = absatz_max(R11_X + 32, y + 32 + 40 + 44, 0, 26, S_TEXT2, T("PS5 Cleanup schaut nach, was auf deiner PS5 liegt. Dabei wird nur gelesen – nichts wird verändert.",
                                                                       "PS5 Cleanup looks at what is on your PS5. It only reads – nothing is changed."), lw - 64, 36, 3);
    { int oben = y + 32 + 40 + 44 + ah - 6, by = y + h - 32 - 76; start_neu11(R11_X + 32, oben, lw - 64, by - 24 - oben); }   /* NEU 1.3 */
    { int by = y + h - 32 - 76; leuchten(R11_X + 32, by, lw - 64, 76, 18, 20, S_BLAU, .45f); flaeche f = F_HAUPT11(); flaeche_zeichnen(R11_X + 32, by, lw - 64, 76, 18, &f);
      const char *t = T("Nachschauen", "Scan"); int tw = textbreite(3, 30, t), gx = R11_X + 32 + (lw - 64 - (42 + 14 + tw)) / 2;
      knopf11(KN_X, gx, by + 38, S_TEXT_W); text(gx + 56, gl11(by, 76, 30), 3, 30, S_TEXT_W, t); }
    karte11(rx, y, rw, h, 20);
    /* PS5-Test 08.12.2026 (da_Chris86: zu viel leere Fläche, Schrift zu klein): die drei Schritte als drei Kacheln nebeneinander, die den
     * Platz bis zum Hinweis ausfüllen - große Nummer, Überschrift und Text größer, der Text umgebrochen statt abgeschnitten */
    text(rx + 32, y + 32 + 24, 1, 24, S_GRAU2, T("SO GEHT ES", "HOW IT WORKS"));
    const char *st[3][2] = { { T("Nachschauen", "Scan"), T("Nur lesen, nichts wird verändert.", "Read only, nothing is changed.") },
                             { T("Auswählen", "Select"), T("Du entscheidest, was weg soll – nichts ist vorher angehakt.", "You decide what should go – nothing is ticked beforehand.") },
                             { T("Löschen", "Delete"), T("Erst nach deiner Bestätigung.", "Only after you confirm.") } };
    int hh = 118, gy = y + h - 32 - hh;                      /* gelber Hinweis unten - NEU 1.8: 118 statt 88, zweite Zeile umbrochen (da_Chris86 13.12.2026) */
    int ky = y + 32 + 24 + 28, kh = gy - 20 - ky, ab = 20;   /* Kacheln dazwischen */
    int kw = (rw - 64 - 2 * ab) / 3;
    /* Schrift des Texts für alle drei gleich: 26, sonst 24/22 - bis 4 Zeilen, nie abgeschnitten (PS5-Test 08.12.2026: es/pt wurden gekürzt);
     * gemeinsame Höhe, damit Nummern und Überschriften auf einer Linie stehen */
    int gr = 26, zn = 0; zeilen zz[3];
    for (; gr >= 22; gr -= 2) { zn = 0; for (int i = 0; i < 3; i++) { zz[i] = umbrechen(0, gr, st[i][1], kw - 40); if (zz[i].n > zn) zn = zz[i].n; } if (zn <= 4) break; }
    if (gr < 22) gr = 22; if (zn > 4) zn = 4;
    int zh = gr + 8, bh = 68 + 26 + 40 + zn * zh;          /* Nummer, Abstand, Überschrift, Text */
    int by = ky + (kh - bh) / 2; if (by < ky + 16) by = ky + 16;
    for (int i = 0; i < 3; i++) {
        int kx = rx + 32 + i * (kw + ab), cx = kx + kw / 2;
        flaeche f = F_FELD11(); flaeche_zeichnen(kx, ky, kw, kh, 18, &f);
        zeilen z = zz[i]; if (z.n > 4) z.n = 4;
        char nr[4]; snprintf(nr, sizeof nr, "%d", i + 1);
        if (i == 0) { ring(cx, by + 34, 32, 3, S_TUERKIS); text_mitte(cx, gl11(by + 2, 64, 32), 1, 32, S_TUERKIS, nr); }
        else { ring(cx, by + 34, 32, 2, S_GRAU3); text_mitte(cx, gl11(by + 2, 64, 32), 1, 32, S_TEXT2, nr); }
        text_mitte(cx, by + 68 + 26 + 30, 3, 34, S_TEXT_W, st[i][0]);
        for (int q = 0; q < z.n; q++) text_mitte(cx, by + 68 + 26 + 40 + gr + q * zh, 0, gr, S_TEXT2, z.z[q]);
    }
    /* NEU 1.0.10 (da_Chris86 13.11.2026): vor dem Nachschauen die Programme schließen, die weg sollen - seit dem PS5-Test 08.12.2026 größer und mittig */
    gold11(rx + 32, gy, rw - 64, hh, 14, 1);
    {
        /* NEU 1.8 (da_Chris86 13.12.2026): 1.8 beendet zum Löschen gewählte laufende Programme selbst - "vorher alle schließen" stimmte nicht mehr */
        const char *h1 = kuerzen(1, 28, T("Am sichersten: PS5 vorher neu starten.", "Safest: restart the PS5 first."), rw - 64 - 90);
        zeilen h2 = umbrechen(0, 24, T("Dann nur Jailbreak und PS5 Cleanup laden. Läuft etwas, das du löschst, beendet PS5 Cleanup es vorher.",
                                       "Then load only the jailbreak and PS5 Cleanup. If something you delete is running, PS5 Cleanup closes it first."), rw - 64 - 90);
        if (h2.n > 2) h2.n = 2;
        int tb = textbreite(1, 28, h1); for (int q = 0; q < h2.n; q++) if (textbreite(0, 24, h2.z[q]) > tb) tb = textbreite(0, 24, h2.z[q]);
        int hx = rx + 32 + (rw - 64 - (66 + tb)) / 2; if (hx < rx + 32) hx = rx + 32;
        symbol(SYM_WARNUNG, hx + 18, gy + hh / 2 - 16, 32, S_GOLD);
        text(hx + 66, gy + 38, 1, 28, S_GOLD_T, h1);
        for (int q = 0; q < h2.n; q++) text(hx + 66, gy + 72 + q * 30, 0, 24, S_TEXT2, h2.z[q]);
    }
}
static Uint32 suche_seit11;   /* wann das Nachschauen begann (für "noch etwa …") */
/* NEU 2.0 (27.12.2026, da_Chris86 15:19: "noch etwa 25 Sek." - es waren höchstens 12): wann jeder Schritt dieses Nachschauens begann (ms seit
 * Beginn) und wie lange die Schritte beim letzten Mal dauerten. Die Prozente sind nach Schritten verteilt, nicht nach der Zeit - aus ihnen
 * lässt sich keine Restzeit rechnen. Gemessen im Hauptfaden (suche_pz11 läuft in jedem Bild). */
static Uint32 su_lauf, su_t[KERN_SUCHE_SCHRITTE + 1], su_dauer[KERN_SUCHE_SCHRITTE + 1]; static bool su_ok, su_fertig; static float su_hoch[4]; static double su_p; static long su_pt; static float su_bis; static long su_tz;   /* su_tz: ab hier wurden Größen gezählt (ms, 0 = noch nicht); su_p: Stand dieses Laufs in %, bei su_pt ms; su_bis: Stand am Ende von Schritt 10 */
static void suche_zeiten11(int schritt, bool ende)
{
    Uint32 jetzt = SDL_GetTicks() - suche_seit;
    if (su_lauf != suche_seit) { su_lauf = suche_seit; su_fertig = false; memset(su_t, 0, sizeof su_t); memset(su_hoch, 0, sizeof su_hoch); su_p = 0; su_pt = 0; su_bis = 0; su_tz = 0; }
    if (su_fertig) return;
    for (int s = 1; s <= schritt; s++) if (!su_t[s]) su_t[s] = jetzt ? jetzt : 1;
    if (!ende || schritt < KERN_SUCHE_SCHRITTE) return;
    su_fertig = su_ok = true; char z[300]; int n = snprintf(z, sizeof z, "%s", TP("Zeit: Schritte beim Nachschauen (ms):", "Time: steps of the scan (ms):"));
    for (int s = 1; s <= KERN_SUCHE_SCHRITTE; s++) {
        su_dauer[s] = (s < KERN_SUCHE_SCHRITTE ? su_t[s + 1] : jetzt) - su_t[s];
        if (n > 0 && n < (int)sizeof z) n += snprintf(z + n, sizeof z - (size_t)n, " %d: %u", s, (unsigned)su_dauer[s]);
    }
    ui_log(NULL, z);
}
/* F-048: Stand nach der Zeit (kern.h kern_suche_rest_ms). *belegt = die Restzeit ist gemessen: schon einmal nachgeschaut, oder nur noch das Zählen der Größen
 * ist übrig und läuft. Sonst steht "wird gezählt …" da - nie eine geratene Zahl (E-2712-16) */
static void su_erwartet(unsigned erw[KERN_SUCHE_SCHRITTE + 1])
{
    speicher11 sp = speicher11_holen(); kern_suche_richtwerte(erw, sp.da[3]);
    if (su_ok) for (int s = 1; s <= KERN_SUCHE_SCHRITTE; s++) erw[s] = su_dauer[s];
}
static bool su_zaehlt(void) { return K->SUCHE_SCHRITT >= KERN_SUCHE_SCHRITTE && A.hintergrund && A.hg_gesamt > 0; }   /* die Größen werden gerade gezählt */
static long su_rest(bool *belegt, long *ms)
{
    int schritt = K->SUCHE_SCHRITT; if (schritt < 0) schritt = 0; if (schritt > KERN_SUCHE_SCHRITTE) schritt = KERN_SUCHE_SCHRITTE;
    unsigned erw[KERN_SUCHE_SCHRITTE + 1]; su_erwartet(erw);
    *ms = (long)(SDL_GetTicks() - suche_seit); if (su_lauf != suche_seit) schritt = 0;
    long el = schritt > 0 && su_t[schritt] ? *ms - (long)su_t[schritt] : schritt ? 0 : *ms, ef = el; double f = -1;
    if (schritt == 10) f = (double)(K->SUCHE_TEIL < 0 ? 0 : K->SUCHE_TEIL > KERN_SUCHE_TEILE ? KERN_SUCHE_TEILE : K->SUCHE_TEIL) / KERN_SUCHE_TEILE;
    else if (schritt && su_zaehlt()) { f = (double)A.hg_n / (double)A.hg_gesamt; if (!su_tz) su_tz = *ms > 0 ? *ms : 1; ef = *ms - su_tz; }   /* Prüfung 782 P3-2 */
#ifdef VORSCHAU
    if (!getenv("VORSCHAU_UEBERGANG")) {   /* PC-Bilder: feste Uhr nach den Richtwerten, damit gleiche Schritte gleiche Bilder geben */
        kern_suche_richtwerte(erw, speicher11_holen().da[3]); el = f > 0 ? (long)(f * erw[schritt]) : 0; *ms = el; for (int s = 1; s < schritt; s++) *ms += (long)erw[s];
        *belegt = schritt == KERN_SUCHE_SCHRITTE && f > .1; return kern_suche_rest_ms(erw, schritt, el, f, el, 5000);
    }
#endif
    *belegt = su_ok || (schritt == KERN_SUCHE_SCHRITTE && ((f >= .34 && ef > 700) || (f > .02 && ef >= 10000)));
    long r = kern_suche_rest_ms(erw, schritt, el, f, ef, su_ok ? 10000 : 5000), nach = 0; for (int s = 11; s <= KERN_SUCHE_SCHRITTE; s++) nach += (long)erw[s];
    if (schritt <= 10) su_bis = *ms + r > 0 ? (float)(*ms + r - nach) / (float)(*ms + r) : 0;   /* so weit ist die Anzeige, wenn die Programme gelesen sind (suche_lw11) */
    return r;
}
static const char *suche_rest11(void)
{
    bool belegt; long ms, rest = su_rest(&belegt, &ms);
    if (!belegt) return T("wird gezählt …", "estimating …");
    rest = rest / 1000 + 1;
    return rest >= 60 ? a_fmt(fa, T("noch etwa %ld Min.", "about %ld min left"), (rest + 30) / 60) : a_fmt(fa, T("noch etwa %ld Sek.", "about %ld s left"), rest);
}
/* "Größen gezählt: 1200 von 2055", solange die Zahl der Einträge steht und nur noch gezählt wird (F-048); "" = noch nicht so weit */
/* so viele Einträge stehen da: die letzten kommen erst beim Aufbau der Liste dazu (.44, da_Chris86 29.12.2026 22:50: "2056" neben "von 2061") */
static int suche_gefunden11(void) { int n = K->bau.n > 0 ? K->bau.n : 0; return su_zaehlt() ? A.hg_gesamt : n; }
static const char *suche_groessen11(void) { int g = su_zaehlt() ? A.hg_gesamt : 0, n = A.hg_n; return g > 0 ? a_fmt(fa, T("Größen gezählt: %d von %d", "Sizes counted: %d of %d"), n < g ? n : g, g) : ""; }
static void suche_rest11_text(int cx, int y, const char *t) { int g = 24; while (g > 16 && textbreite(0, g, t) > 184) g--; text_mitte(cx, y, 0, g, S_GRAU, t); }   /* passt immer in den Ring */
/* Stand EINES Laufwerks: 1 läuft, 2 fertig; *an = sein Balken 0..1. NEU 2.0 (27.12.2026, da_Chris86 15:19: "wie kann das sein, dass das USB-Laufwerk
 * als fertig angegeben wird, das Laufwerk aber immer noch arbeitet? ... Balken vertauscht"): "fertig" stand da, sobald die Namen gelesen waren -
 * danach liest das Nachschauen aber noch Programmdateien (Schritt 10) und zählt Größen, auf allen Laufwerken. Jetzt gilt je Laufwerk, was
 * dort wirklich noch zu tun ist: gelesene Byte (K->SUCHE_LW_*), danach gezählte Einträge (A.hg_lw_*); fertig erst, wenn dort nichts mehr
 * gelesen wird. Der Balken läuft nie rückwärts. Für Fernseher, TV-App und Browser dieselbe Rechnung (fern_tv.h fd_suche). */
static int su_ab_pz[KERN_SUCHE_SCHRITTE + 1];   /* Prozent, als der Schritt begann (dieser Lauf) */
static int su_ab(int s) { int p = 0; for (int i = 1; i <= s; i++) if (su_ab_pz[i] > p) p = su_ab_pz[i]; return p; }
static int suche_lw11(int o, int schritt, int pz, float *an)
{
    int zu = 1; float a = pz / 100.f, von = su_ab(10) / 100.f, bis = schritt > 10 ? su_ab(11) / 100.f : su_bis > von ? su_bis : von, voll = su_ab(12) / 100.f;   /* F-048: Stand zu Beginn des Schritts */
    if (o < 0 || o > 3) { *an = a; return zu; }
    if (__atomic_load_n(&ring_ende, __ATOMIC_ACQUIRE)) { zu = 2; a = 1.f; }
    else if (schritt == 10) { long long g = K->SUCHE_LW_GES[o], d = K->SUCHE_LW_DA[o]; if (d > g) d = g; a = g > 0 ? von + (bis - von) * (float)((double)d / (double)g) : bis; }
    else if (schritt > 10) {
        a = bis;
        if (schritt >= KERN_SUCHE_SCHRITTE && A.hintergrund && A.hg_gesamt > 0) { int g = A.hg_lw_ges[o], n = A.hg_lw_n[o]; if (n >= g) { zu = 2; a = 1.f; } else a = voll + (1.f - voll) * (float)n / (float)g; }
    }
    if (su_lauf == suche_seit) { if (a < su_hoch[o]) a = su_hoch[o]; else su_hoch[o] = a; }
    *an = a > 1.f ? 1.f : a;
    return zu;
}
static Uint32 su_lauf_ab;
static int suche_pz11(void)
{
    int schritt = K->SUCHE_SCHRITT; if (schritt < 0) schritt = 0; if (schritt > KERN_SUCHE_SCHRITTE) schritt = KERN_SUCHE_SCHRITTE;
    suche_zeiten11(schritt, __atomic_load_n(&ring_ende, __ATOMIC_ACQUIRE));
    if (__atomic_load_n(&ring_ende, __ATOMIC_ACQUIRE)) { suche_pz11_jetzt = 100; return 100; }   /* NEU 1.4: Nachschauen fertig - Ring auf 100 % (app.c ring_auf_100) */
    bool belegt; long ms, rest = su_rest(&belegt, &ms); int pz;   /* F-048: nach der Zeit statt nach festen Anteilen je Schritt */
#ifdef VORSCHAU
    if (!getenv("VORSCHAU_UEBERGANG")) pz = ms + rest > 0 ? (int)(100. * (double)ms / (double)(ms + rest)) : 0; else
#endif
    { su_p = kern_suche_weiter(su_p, ms - su_pt, rest); su_pt = ms; pz = (int)su_p; }
    if (su_lauf_ab != suche_seit) { su_lauf_ab = suche_seit; memset(su_ab_pz, 0, sizeof su_ab_pz); }
    for (int s = 1; s <= schritt; s++) if (!su_ab_pz[s]) su_ab_pz[s] = pz > 0 ? pz : 1;
    suche_pz11_jetzt = pz;
    return pz;
}
static void start_suche11(int y, int h)
{
    /* NEU 1.1 (Entwurf "0 – Nachschauen"): links der Ring mit Prozent und Restzeit, rechts die Laufwerke mit Stand, ein wechselnder
     * Hinweis und "Bisher gefunden". Prozent und Stand kommen aus den Schritten der Suche (K->SUCHE_SCHRITT, nur Anzeige). */
    bool ab = K->abbruch;
    int schritt = K->SUCHE_SCHRITT;
    if (schritt < 0) schritt = 0; if (schritt > KERN_SUCHE_SCHRITTE) schritt = KERN_SUCHE_SCHRITTE;
    if (!suche_seit11 || schritt == 0) { if (!suche_seit11) suche_seit11 = SDL_GetTicks(); }
    int pz = (int)(weich(2, suche_pz11()) + .5);   /* NEU 1.1 (16.11.2026): nach dem echten Stand (siehe oben); 1.4: weich nachlaufen */
    int lw = 560, rx = R11_X + lw + 24, rw = BREITE - R11_X - rx;
    karte11(R11_X, y, lw, h, 20);
    {
        zeilen z = umbrechen(1, 30, ab ? T("Wird abgebrochen …", "Cancelling …")
                                   : __atomic_load_n(&laufwerk_warten, __ATOMIC_ACQUIRE) ? T("Ein Laufwerk war kurz weg – ich warte darauf", "A drive was briefly gone – waiting for it")   /* Prüfung 716 P3-1 */
                                   : T("Ich schaue nach, was auf deiner PS5 liegt", "Looking at what is on your PS5"), lw - 64);
        for (int i = 0; i < z.n && i < 2; i++) text_mitte(R11_X + lw / 2, y + 32 + 34 + i * 38, 1, 30, S_TEXT_W, z.z[i]);
    }
    float cx = R11_X + lw / 2.f, cy = y + 32 + 76 + 30 + 135;
    leuchten((int)cx - 135, (int)cy - 135, 270, 270, 135, 40, S_TUERKIS, .2f);
    kreis(cx, cy, 135, 0x2A3644);
    if (pz > 0) ring_teil(cx, cy, 126, 18, pz / 100.f, S_TUERKIS);
    kreis(cx, cy, 117, 0x161E28);
    text_mitte((int)cx, (int)cy + 20, 3, 72, S_TEXT_W, a_fmt(fa, "%d %%", pz));
    {
        suche_rest11_text((int)cx, (int)cy + 62, suche_rest11());
    }
    lauf_aktiv = true; lauf_naechst = SDL_GetTicks() + 200;
    {
        int gh = 96, gy = y + h - 32 - gh;
        gruen11(R11_X + 32, gy, lw - 64, gh, 14);
        symbol(SYM_SCHILD_HAKEN, R11_X + 32 + 20, gy + gh / 2 - 14, 28, S_GRUEN);
        zeilen z = umbrechen(0, 26, T("Es wird nur nachgeschaut – nichts wird verändert.", "Only looking – nothing is changed."), lw - 64 - 20 - 28 - 16 - 16);
        for (int i = 0; i < z.n && i < 2; i++) text(R11_X + 32 + 20 + 28 + 16, gy + gh / 2 - (z.n - 1) * 17 + 9 + i * 34, 0, 26, S_TEXT, z.z[i]);
    }
    /* rechts: Laufwerke */
    karte11(rx, y, rw, h, 20);
    text_gesperrt(rx + 28, y + 28 + 24, 1, 24, S_GRAU2, T("LAUFWERKE", "DRIVES"), .14f);
    speicher11 sp = speicher11_holen();
    int ly = y + 28 + 24 + 20;
    for (int o = 0; o < 4; o++) if (sp.da[o]) {
        float an; int zu = suche_lw11(o, schritt, suche_pz11_jetzt, &an);   /* 0 wartet, 1 läuft, 2 fertig */
        an = (float)(weich(3 + o, an * 100.0) / 100.0);   /* NEU 1.4: der Balken gleitet statt zu springen */
        int rh = 82;
        if (zu == 1) fokus11(rx + 28, ly, rw - 56, rh, 14, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(rx + 28, ly, rw - 56, rh, 14, &f); }
        const char *nm = ort_name11(o, sp.usb_n);
        text(rx + 28 + 20, ly + 40, 1, 28, S_TEXT_W, nm);
        text(rx + 28 + 20 + textbreite(1, 28, nm) + 16, ly + 40, 0, 24, S_GRAU, kern_groesse_text(fa, sp.ges[o]));
        const char *st = zu == 2 ? T("fertig", "done") : zu == 1 ? T("läuft …", "running …") : T("wartet", "waiting");
        text_rechts(rx + rw - 28 - 20, ly + 40, 1, 26, zu == 2 ? S_GRUEN : zu == 1 ? S_TUERKIS : S_GRAU, st);
        int bx = rx + 28 + 20, bw = rw - 56 - 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, ly + 58, bw, 10, 5, &sb); }
        if (an > 0) rund(bx, ly + 58, (int)(bw * an) < 10 ? 10 : (int)(bw * an), 10, 5, S_TUERKIS);
        ly += rh + 8;
    }
    wusstest11(rx + 28, ly + 6, rw - 56, 0);
    {
        int n = suche_gefunden11(), by = y + h - 36;
        /* NEU 1.1 (16.11.2026): während der Sicherheitsprüfung steht in K->bau noch die Liste vom letzten Nachschauen - keine alte Zahl zeigen */
        if (schritt == 0) text(rx + 28, by, 0, 28, S_TEXT2, T("Zuerst die Sicherheitsprüfung: was geschützt bleiben muss …", "First the safety check: what must stay protected …"));
        else {
        const char *t1 = T("Bisher gefunden:", "Found so far:"), *t2 = a_fmt(fa, "%d", (int)(weich(7, n) + .5)), *t3 = EINTRAEGE(n);   /* 1.4: zählt hoch */
        int x = rx + 28; text(x, by, 0, 28, S_TEXT2, t1); x += textbreite(0, 28, t1) + 16;
        text(x, by + 4, 3, 40, S_TEXT_W, t2); x += textbreite(3, 40, t2); text(x, by, 3, 28, S_TEXT_W, t3); x += textbreite(3, 28, t3) + 24;
        const char *gz = suche_groessen11(); if (gz[0]) text_rechts(rx + rw - 28, by, 0, 26, S_GRAU, kuerzen(0, 26, gz, rx + rw - 28 - x));   /* F-048 */
        }
    }
}
static const char *rt_name(int r); static int rt_gewaehlt(const ktitel *t);   /* kacheln.c */
/* Selbstprüfung 27.12.2026 (K5/K6, .43 "sehr träge"): die Kacheln eines Reiters (kern_reiter_titel = 7x kern_bloecke samt Sortieren) wurden in
 * jedem Bild (Reiterleiste: die zwei anderen Reiter, Weiche: alle drei) und bei jedem Neubau der Liste für TV-App/Browser neu ausgerechnet.
 * Jetzt einmal je Stand der Funde (Nachschauen, Größen gezählt, Sortierung) gemerkt - wie RT (kacheln.c rt_ordnen). Die Haken liest jeder
 * Aufrufer weiter frisch aus den Einträgen (rt_gewaehlt); nur Anzeige. */
static struct { arena *a; ktitel *t; int n, funde_n, fnr, hg, sort; void *funde_e; } RTC[3];
static int rt_titel_gemerkt(int r, int sort, ktitel **aus)
{
    *aus = NULL;
    if (r < 0 || r > 2) return 0;
    if (!(RTC[r].a && RTC[r].funde_n == K->Funde.n && RTC[r].funde_e == (void *)K->Funde.e && RTC[r].fnr == K->FUNDE_NR && RTC[r].hg == A.hg_n && RTC[r].sort == sort)) {
        if (RTC[r].a) arena_frei(RTC[r].a);
        RTC[r].a = arena_neu();
        RTC[r].n = kern_reiter_titel(K, RTC[r].a, r, sort, &RTC[r].t);
        RTC[r].funde_n = K->Funde.n; RTC[r].funde_e = (void *)K->Funde.e; RTC[r].fnr = K->FUNDE_NR; RTC[r].hg = A.hg_n; RTC[r].sort = sort;
    }
    *aus = RTC[r].t; return RTC[r].n;
}
/* NEU 2.0 (Neuentwurf): ein Reiter auf der Weiche - Größe und was drin ist (auch für TV-App und Browser, fern_tv.h fd_nachher) */
static const int WEICHE_SYM[3] = { 1, 6, 5 };
static void weiche_reiter(int r, bool zl, const char **gt, const char **zahl)
{
    ktitel *tt = NULL; int n = rt_titel_gemerkt(r, SORT_GROESSTE, &tt), inst = 0; long long by = 0; bool da = true;   /* Reihenfolge egal: nur gezählt (K5: gemerkt) */
    for (int i = 0; i < n; i++) { if (tt[i].installiert) inst++; if (tt[i].groesse_da) by += tt[i].bytes; else da = false; }
    *gt = !n ? "–" : (da || !zl) ? VERB(fa, da ? "" : T("mind. ", "min. "), kern_groesse_text(fa, by)) : T("zählt …", "counting …");
    *zahl = !n ? T("keine", "none") : r == REITER_WEITERES ? BEREICHE_N(n)
                                   : TITEL_INST(n, inst);
    int gw = 0; for (int i = 0; i < n; i++) gw += rt_gewaehlt(&tt[i]);
    if (gw) *zahl = VERB(fa, *zahl, " · ", a_fmt(fa, T("%d gewählt", "%d selected"), gw));
}
static void start_nachher11(int y, int h)
{
    karte11(R11_X, y, BREITE - 2 * R11_X, h, 20);
    long long ges[8] = { 0 }; int anz[8] = { 0 }; bool alle_da = true, da_k[8] = { 0 }; long long summe = 0;
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int k = ALLE_KAT[ki]; kblock *b = NULL; int nb = kern_bloecke(K, fa, k, SORT_AZ, &b);
        anz[k] = kern_anzahl(K, k); da_k[k] = true;
        for (int i = 0; i < nb; i++) { if (!b[i].groesse_da) alle_da = da_k[k] = false; else ges[k] += b[i].bytes; }
        summe += ges[k];
    }
    bool zl = zaehlen_laeuft();
    int tx = R11_X + 32, ty = y + 28;
    text(tx, ty + 30, 1, 30, S_TEXT_W, T("Das liegt auf deiner PS5", "This is on your PS5"));
    speicher11 sp = speicher11_holen(); const char *orte = NULL;
    for (int o = 0; o < 4; o++) if (sp.da[o]) orte = orte ? VERB(fa, orte, o == 3 ? T(" und ", " and ") : ", ", ort_name11(o, sp.usb_n)) : ort_name11(o, sp.usb_n);
    const char *zusatz = VERB(fa, orte ? orte : "", T(" · nichts wurde verändert", " · nothing was changed"));
    const char *gross = VERB(fa, !alle_da && !zl ? T("mind. ", "min. ") : "", kern_groesse_text(fa, summe));
    {   /* 1.9 (da_Chris86 21.12.2026, Bild: "nichts wurde verändert" lief in "wird noch gezählt" hinein): nur so breit, wie rechts Platz lässt */
        int zx = tx + textbreite(1, 30, T("Das liegt auf deiner PS5", "This is on your PS5")) + 20;
        int zb = BREITE - R11_X - 32 - textbreite(3, 52, gross) - 24 - (!alle_da && zl ? textbreite(0, 24, T("wird noch gezählt …", "still counting …")) + 24 : 0) - zx;
        if (zb > 900) zb = 900; if (zb < 120) zb = 120;
        text_passend(zx, ty + 30, 0, 24, 18, S_GRAU, zusatz, zb);
    }
    text_rechts(BREITE - R11_X - 32, ty + 36, 3, 52, S_TEXT_W, gross);
    if (!alle_da && zl) text_rechts(BREITE - R11_X - 32 - textbreite(3, 52, gross) - 16, ty + 36, 0, 24, S_GRAU, T("wird noch gezählt …", "still counting …"));
    /* NEU 2.0 (Neuentwurf 26.12.2026): die drei Reiter, die nach "Selbst auswählen" kommen - je Kachel Größe und was drin ist */
    int ky = ty + 60 + 16, kh = y + h - 24 - ky, gap = 24, kw = (BREITE - 2 * R11_X - 64 - 2 * gap) / 3;
    for (int r = 0; r < 3; r++) {
        const char *gt, *zahl; weiche_reiter(r, zl, &gt, &zahl);
        bereichskachel11_n(tx + r * (kw + gap), ky, kw, kh, WEICHE_SYM[r], rt_name(r), gt, zahl);
    }
    (void)anz; (void)da_k;
}
static void schirm_start11(void)
{
    hintergrund11();
    bool fertig = GESUCHT && ablauf_verbunden(&A), suche = G.beschaeftigt;
    start_oben11(fertig);
    int y = R11_O + 300 + 24;
    if (!fertig || suche) {
        int h = FUSS11_Y - 24 - y;
        if (suche) start_suche11(y, h); else start_vorher11(y, h);
        fussknopf kn[5]; int n = 0;
        if (suche) { if (A.abbrechbar && !K->abbruch) kn[n++] = (fussknopf){ KN_O, T("Abbrechen", "Cancel"), false }; }   /* 1.1 (Entwurf): nur Abbrechen - ≡ zeigt weiter das Protokoll */
        else {
            suche_seit11 = 0;
            kn[n++] = (fussknopf){ KN_X, T("Nachschauen", "Scan"), false };
            kn[n++] = (fussknopf){ KN_QUADRAT, sp_name((SP_SPRACHE + 1) % SP_ANZAHL), false };
            kn[n++] = (fussknopf){ KN_OPT, T("Optionen", "Options"), false };
            kn[n++] = (fussknopf){ KN_O, T("halten: Beenden", "hold: Quit"), false };
            kn[n++] = (fussknopf){ KN_TOUCH, T("Backup", "Backup"), false };   /* NEU 1.9 */
        }
        fuss11(kn, n, NULL);
    } else {
        int wh = 150, wy = FUSS11_Y - 24 - wh, h = wy - 24 - y;
        start_nachher11(y, h);
        int ww = (BREITE - 2 * R11_X - 24) / 2;
        weg11(R11_X, wy, ww, wh, true, KN_X, T("Selbst auswählen", "Choose yourself"), T("Du hakst an, was weg soll. Nichts ist vorher angehakt.", "You tick what should go. Nothing is ticked beforehand."));
        weg11(R11_X + ww + 24, wy, ww, wh, false, KN_DREIECK, T("Alles bereinigen", "Clean up everything"), T("Löscht alles auf der internen SSD, auch deine Spiele – wie frisch eingerichtet, ohne Reset.", "Deletes everything on the internal SSD, including your games – like freshly set up, without a reset."));
        /* NEU 1.1 (da_Chris86 16.11.2026 17:58): ✕ und △ stehen schon als große Knöpfe darüber - die Leiste bietet, was sonst nur in den
         * Optionen steht: □ Sprache (schaut danach neu nach), R1 Nochmal nachschauen. Den Testmodus bewusst nicht auf eine Taste (ein
         * versehentlicher Druck schaltete den Schutz aus) */
        fussknopf kn[5] = { { KN_QUADRAT, sp_name((SP_SPRACHE + 1) % SP_ANZAHL), false }, { KN_R1, T("Nochmal nachschauen", "Scan again"), false },
                            { KN_O, T("halten: Beenden", "hold: Quit"), false }, { KN_TOUCH, T("Backup", "Backup"), false }, { KN_OPT, T("Optionen", "Options"), false } };
        char a[64]; a[0] = 0; if (fern_an()) fern_adresse(a, sizeof a);
        fuss11(kn, 5, a[0] ? a_kopie(fa, strncmp(a, "http://", 7) ? a : a + 7) : NULL);
    }
    if (optionen_offen) optionen11();
    if (si_offen) sicherung11();   /* NEU 1.9 */
}

/* ------------------------------------------------------------------ Kopf und Fußleiste der Seiten von 1.0.8 im neuen Stil */
static const char *seite11_titel = NULL;   /* setzt die Seite vor kopf_neu (sonst nach dem Schritt) */
static void kopf_neu11(int schritt, const char *satz)
{
    (void)satz;
    const char *t = seite11_titel ? seite11_titel : schritt <= 1 ? T("Nachschauen", "Scan") : schritt == 2 ? T("Was soll weg?", "What should go?") : T("Noch einmal prüfen", "Check once more");
    kopf11(t, schritt);
    seite11_titel = NULL;
}
static void fuss_neu11(const fussknopf *kn, int n) { fuss11(kn, n, NULL); }
/* NEU 1.4 (da_Chris86 25.11.2026: "die Schrift ist hier klar und deutlich" - Vorlage sind die Optionen): eine ruhige Karte für viel Text -
 * das Milchglas dunkler, damit der Lichtstreifen des Hintergrunds nicht durch die Schrift läuft */
static void karte11_ruhig(int x, int y, int w, int h, int r) { karte11(x, y, w, h, r); flaeche d = { false, V1(0x070C16, .55f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, w, h, r, &d); }
/* eine Zeile wie in den Optionen: eigenes Feld, Symbol, fette weiße Überschrift, graue Zeile darunter */
static void zeile11(int x, int y, int w, int h, const float *sym, uint32_t sf, const char *t1, const char *t2)
{
    flaeche f = F_FELD11(); flaeche_zeichnen(x, y, w, h, 14, &f);
    int sx = x + 24; if (sym) symbol(sym, sx, y + h / 2 - 15, 30, sf);
    int tx = sx + (sym ? 30 + 22 : 0), tb = x + w - 24 - tx;
    bool zwei = t2 && t2[0];
    text_passend(tx, zwei ? y + h / 2 - 4 : gl11(y, h, 28), 3, 28, 22, S_TEXT_W, t1, tb);
    if (zwei) text_passend(tx, y + h / 2 + 28, 0, 24, 18, S_TEXT2, t2, tb);
}
/* NEU 1.4 (da_Chris86 25.11.2026: der Ergebnis-Kasten nach "PS5 Cleanup deinstallieren" war fast leer): was schon weg ist, was beim Beenden
 * noch geht und was bleibt - in Zeilen wie in den Optionen */
static void deinst_zeilen11(int x, int y, int w, int h)
{
    int g = 12, rh = (h - 3 * g) / 4; if (rh > 104) rh = 104;
    zeile11(x, y, w, rh, SYM_HAKEN, S_GRUEN, T("Eigene Daten", "Its own data"), T("sind schon entfernt", "are already removed"));
    zeile11(x, y + (rh + g), w, rh, SYM_INFO, S_TEXT2, T("Programm, App und Kachel", "Program, app and tile"), T("gehen weg, sobald du beendest oder neu startest", "go away as soon as you quit or restart"));
    zeile11(x, y + 2 * (rh + g), w, rh, SYM_INFO, S_TEXT2, T("Protokolle auf der Konsole", "Logs on the console"), T("werden mit entfernt – auf einem USB-Laufwerk bleiben sie", "are removed too – on a USB drive they stay"));
    zeile11(x, y + 3 * (rh + g), w, rh, SYM_SCHILD_HAKEN, S_GRUEN, T("Deine Spiele, Spielstände und Daten", "Your games, saves and data"), T("bleiben, wie sie sind", "stay as they are"));
}
/* NEU 1.4: rechts daneben - was die beiden Knöpfe bewirken (statt die Überschrift zu wiederholen) */
static void deinst_info11(int x, int y, int w, int h)
{
    karte11_ruhig(x, y, w, h, 20);
    int cx = x + 24 + 32; ring(cx, y + h / 2, 31, 2, S_TEXT2); symbol(SYM_INFO, cx - 18, y + h / 2 - 18, 36, S_TEXT_W);
    int tx = cx + 32 + 24, tb = x + w - 24 - tx;
    text(tx, y + 52, 3, 28, S_TEXT_W, T("Neu starten oder Beenden?", "Restart or quit?"));
    zeilen z = umbrechen(0, 24, T("Neu starten lädt alles frisch – den Jailbreak danach neu laden. Beenden lässt den Jailbreak geladen.",
                                  "Restart loads everything fresh – load the jailbreak again afterwards. Quit keeps the jailbreak loaded."), tb);
    for (int i = 0; i < z.n && i < 4; i++) text(tx, y + 94 + i * 34, 0, 24, S_TEXT2, z.z[i]);
}
