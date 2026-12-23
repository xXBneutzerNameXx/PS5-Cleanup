/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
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
        if (b11_tp_b.px) { int bh = 30, bw = b11_tp_b.w * bh / b11_tp_b.h; bild11_zeichnen(&b11_tp_b, x + 21 - bw / 2, cy - bh * 17 / 44, bw, bh, 0); }   /* Bild (Vorlage da_Chris86/ChatGPT); Christian 16.12.: saß links oben - kleiner, mittig, nach dem Schwerpunkt des Bilds (Zeile 17 von 44) ausgerichtet, damit die breite Oberkante nicht an die runde Pillenecke stößt */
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
/* Versions-Pille unten rechts: grau, oder golden mit "Update x verfügbar" (Christian 15.11.2026 13:29) */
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
#ifdef VERSION_BAU   /* NEU 1.1 (Christian 15.11.2026 23:24): Testfassungen zeigen hier die Bauzeit statt der Versionsnummer - sonst ist sie bei verfügbarem Update nirgends zu sehen */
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
    const char *v = VERB(fa, kennz11(), " · ", VERSION_ANZEIGE); int w = textbreite(0, 24, v) + 36, x = xr - w;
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
/* NEU 1.1 (Christian 15.11.2026: "Jailbreak über YouTube"): der Einstieg in Worten und als Kürzel */
static const char *jb_ueber11(const char *n, const char **kurz)
{
    *kurz = n;
    if (!n) return "";
    if (strstr(n, "YouTube") || strstr(n, "Y2JB")) { *kurz = "Y2JB"; return T("über YouTube", "via YouTube"); }
    if (strstr(n, "Netflix")) { *kurz = "NFNH"; return T("über Netflix", "via Netflix"); }
    if (strstr(n, "Ren'Py") || strstr(n, "yarpe")) { *kurz = "YARPE"; return T("über ein Ren'Py-Spiel", "via a Ren'Py game"); }
    if (strstr(n, "PS2")) { *kurz = "mast1c0re / Luac0re"; return T("über einen PS2-Spielstand", "via a PS2 save"); }
    if (strstr(n, "Lua")) { *kurz = "Lua"; return T("über ein Lua-Spiel", "via a Lua game"); }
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
/* Jailbreak in Worten (Christian 15.11.2026 13:42: der erkannte Weg, z. B. "über YouTube") */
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
static void bereichskachel11(int x, int y, int w, int h, int k, const char *gr, const char *zahl)
{
    bool jb = k == 7;
    flaeche f = { true, V2(180, 0x243140, .55f, 0x18212D, .62f), jb ? 0x4A3B16 : 0xFFFFFF, jb ? 1 : .14f, jb ? 1 : .09f, 1, .08f, 0xFFFFFF };
    leuchten(x, y + 8, w, h, 16, 20, 0x000000, .3f);
    flaeche_zeichnen(x, y, w, h, 16, &f);
    text_passend_mitte(x + 20, y + 22 + 26, 2, 26, 18, jb ? S_GOLD : S_TEXT, kern_kat_name(k), w - 40);   /* 1.7 (Rundgang 6 Sprachen): bis 18, dann erst kürzen; 1.9 (da_Chris86 14.12.2026): mittig wie das Symbol */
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
    text(tx, ty + 30, 3, 32, S_TEXT_W, kuerzen(3, 32, titel, tb));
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
/* NEU 1.1 (da_Chris86 16.11.2026: "Das soll schon der Echtzeit entsprechen"): Prozent beim Nachschauen. Die Sicherheitsprüfung (Schritt 0)
 * meldet ihren Stand je Ordner (kern_selbstschutz.c) - wie lange ein Ordner dauert, weiß sie vorher nicht. Ab dem zweiten Nachschauen
 * kennt PS5 Cleanup die Dauer der letzten Prüfung und rechnet nach der Zeit (höchstens 74 %, bis sie fertig ist). Die Restzeit steht erst da, wenn sie sich ehrlich schätzen lässt. Nur der Fernseher (Hauptfaden) misst; der Browser liest
 * suche_pz11_jetzt. Nur Anzeige. */
static Uint32 pruef_ms_letzt, pruef_lauf, pruef_beginn; static bool pruef_fertig; static int suche_pz11_jetzt; static bool suche_rest11_ok;
static int suche_pz11(void)
{
    int schritt = K->SUCHE_SCHRITT; if (schritt < 0) schritt = 0; if (schritt > KERN_SUCHE_SCHRITTE) schritt = KERN_SUCHE_SCHRITTE;
    if (__atomic_load_n(&ring_ende, __ATOMIC_ACQUIRE)) { suche_pz11_jetzt = 100; return 100; }   /* NEU 1.4: Nachschauen fertig - Ring auf 100 % (app.c ring_auf_100) */
    int pz = kern_suche_prozent(schritt, K->SUCHE_TEIL);
    Uint32 jetzt = SDL_GetTicks();
    if (pruef_lauf != arbeit_seit) { pruef_lauf = arbeit_seit; pruef_beginn = 0; pruef_fertig = false; }
    if (schritt == 0) {
        if (!pruef_beginn || pruef_fertig) { pruef_beginn = jetzt; pruef_fertig = false; }   /* auch: Nachschauen gleich nach dem Löschen */
        if (pruef_ms_letzt > 0) { int pt = (int)(75.0 * (double)(jetzt - pruef_beginn) / pruef_ms_letzt); if (pt > 74) pt = 74; pz = pt; }   /* Messung 16.11.2026: nur nach der Zeit gleichmäßig - die Ordner-Anteile laufen anfangs vor */
        suche_rest11_ok = pruef_ms_letzt > 0;
    } else {
        if (pruef_beginn && !pruef_fertig) { pruef_ms_letzt = jetzt - pruef_beginn; pruef_fertig = true; }
        suche_rest11_ok = true;
    }
    /* NEU 1.9 (21.12.2026): nach der Suche zählt der Hintergrund die Größen, die Übersicht kommt erst danach (app.c arbeit) - 60 bis 99 % */
    if (schritt >= KERN_SUCHE_SCHRITTE && A.hintergrund && A.hg_gesamt > 0) { int h = 60 + 40 * A.hg_n / A.hg_gesamt; if (h > 99) h = 99; if (h > pz) pz = h; }
    suche_pz11_jetzt = pz;
    return pz;
}
static void start_suche11(int y, int h)
{
    /* NEU 1.1 (Entwurf "0 – Nachschauen"): links der Ring mit Prozent und Restzeit, rechts die Laufwerke mit Stand, ein wechselnder
     * Hinweis und "Bisher gefunden". Prozent und Stand kommen aus den Schritten der Suche (K->SUCHE_SCHRITT, nur Anzeige). */
    bool ab = K->abbruch;
    int schritt = K->SUCHE_SCHRITT, ort = K->SUCHE_ORT;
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
        Uint32 ms = SDL_GetTicks() - arbeit_seit; const char *rz = T("wird gezählt …", "estimating …");   /* 1.1: seit diesem Nachschauen (suche_seit11 galt nur für das erste) */
        if (suche_rest11_ok && pz >= 15 && ms > 1500) { long rest = (long)((double)ms * (100 - pz) / pz / 1000.0) + 1; rz = rest >= 60 ? a_fmt(fa, T("noch etwa %ld Min.", "about %ld min left"), (rest + 30) / 60) : a_fmt(fa, T("noch etwa %ld Sek.", "about %ld s left"), rest); }
        text_mitte((int)cx, (int)cy + 62, 0, 24, S_GRAU, rz);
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
        /* Stand je Speicher aus den Schritten: intern bis zum Ende, M.2/erweitert in Schritt 7, USB-Sticks in Schritt 8 */
        int zu;   /* 0 wartet, 1 läuft, 2 fertig */
        float an;
        /* Codex-Prüfung 347 (P3): jedes Laufwerk "läuft" vom Anfang (die Sicherheitsprüfung liest alle) bis zu seinem Schritt; der Balken folgt
         * dem Gesamtstand und läuft nie rückwärts (vorher Schritt 0 mit Gesamtstand, danach "wartet" mit 0) */
        if (o == ORT_INTERN) { zu = schritt >= KERN_SUCHE_SCHRITTE - 1 ? 2 : 1; an = pz / 100.f; }
        else if (o == ORT_USB_LAUFWERK) { zu = schritt > 8 ? 2 : 1; an = zu == 2 ? 1.f : pz / 100.f; }
        else { zu = schritt > 7 ? 2 : 1; an = zu == 2 ? 1.f : pz / 100.f; }
        if (ort == o && zu == 0) zu = 1;
        if (an > 1.f) an = 1.f;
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
        int n = K->bau.n > 0 ? K->bau.n : 0, by = y + h - 36;
        /* NEU 1.1 (16.11.2026): während der Sicherheitsprüfung steht in K->bau noch die Liste vom letzten Nachschauen - keine alte Zahl zeigen */
        if (schritt == 0) text(rx + 28, by, 0, 28, S_TEXT2, T("Zuerst die Sicherheitsprüfung: was geschützt bleiben muss …", "First the safety check: what must stay protected …"));
        else {
        const char *t1 = T("Bisher gefunden:", "Found so far:"), *t2 = a_fmt(fa, "%d", (int)(weich(7, n) + .5)), *t3 = EINTRAEGE(n);   /* 1.4: zählt hoch */
        int x = rx + 28; text(x, by, 0, 28, S_TEXT2, t1); x += textbreite(0, 28, t1) + 16;
        text(x, by + 4, 3, 40, S_TEXT_W, t2); x += textbreite(3, 40, t2); text(x, by, 3, 28, S_TEXT_W, t3);
        }
    }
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
        text(zx, ty + 30, 0, 24, S_GRAU, kuerzen(0, 24, zusatz, zb));
    }
    text_rechts(BREITE - R11_X - 32, ty + 36, 3, 52, S_TEXT_W, gross);
    if (!alle_da && zl) text_rechts(BREITE - R11_X - 32 - textbreite(3, 52, gross) - 16, ty + 36, 0, 24, S_GRAU, T("wird noch gezählt …", "still counting …"));
    int ky = ty + 60 + 16, kh = y + h - 24 - ky, gap = 16, kw = (BREITE - 2 * R11_X - 64 - 6 * gap) / 7;
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int k = ALLE_KAT[ki];
        const char *gt = !anz[k] ? "–" : (da_k[k] || !zl) ? kern_groesse_text(fa, ges[k]) : T("zählt …", "counting …");
        const char *zahl = !anz[k] ? T("keine", "none") : a_fmt(fa, anz[k] == 1 ? T("%d Eintrag", "%d entry") : T("%d Einträge", "%d entries"), anz[k]);
        bereichskachel11(tx + ki * (kw + gap), ky, kw, kh, k, gt, zahl);
    }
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
        weg11(R11_X + ww + 24, wy, ww, wh, false, KN_DREIECK, T("Alles bereinigen", "Clean up everything"), T("Alles auf einmal – wie frisch eingerichtet, ohne Reset. Geschütztes bleibt.", "Everything at once – like freshly set up, without a reset. Protected data stays."));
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
