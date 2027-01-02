/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Bestätigen und Alles bereinigen.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.4): Bestätigen nach Entwurf 2
 * Die letzte Frage vor dem Löschen bei "Nur Auswahl löschen" (Titel "Endgültig löschen?"): oben was gelöscht wird, in Gruppen nach dem, was
 * danach passiert (rot endgültig weg, gelb neu laden oder einrichten, grün es geht nichts verloren), darunter die Hinweise des Kerns, was
 * immer bleibt, und zwei Knöpfe. Die Seite startet auf "Zurück zur Auswahl"; gelöscht wird nur, wenn ✕ auf "Löschen" 1,5 s gehalten wird
 * (Loslassen bricht ab). Die Frage selbst stellt der Kern wie bisher (frage_wahl) - Mitschnitt und Nachbau bleiben gleich. */
#define HALTEN_MS 2000   /* 1.1 (Entwurf "3 – Bestätigen"): 2 Sekunden */
static Uint32 x_seit = 0;   /* ✕ auf "Löschen" gehalten seit (0 = nicht) */
static bool tv_geschluckt[SDL_CONTROLLER_BUTTON_MAX];           /* NEU 1.0.9: Taste am Controller verbraucht (tv_vorrang) - ihr Loslassen auch */
static bool x_vom_pad = false;   /* NEU 1.0.8 (Codex-Prüfung 76): das Halten kam vom Controller (dann wird sein Zustand mitgeprüft) */
/* NEU 1.3 (Hintergrundbetrieb): Tasten der TV-App kommen als Befehl "pad" (gedrückt/losgelassen). Solange sie eine Taste hält, meldet sie
 * sich alle 150 ms ("halt"). Bleibt diese Meldung 400 ms aus (App beendet, Verbindung weg), zählt das als Loslassen - nie als Bestätigung. */
static bool x_vom_fern = false, kreis_vom_fern = false; static Uint32 x_fern_puls = 0, kreis_fern_puls = 0;
#define FERN_PULS_MS 400
static SDL_GameController *pad;  /* (steht weiter unten bei pad_oeffnen) */
static bool bestaetigen_aktiv(void) { return (G.art == D_WAHL || G.art == D_TEXT) && G.bestaetigen; }   /* Codex-Prüfung 76: ohne G.titel (der Arbeitsfaden kann ihn freigeben) */
static bool tippen_aktiv(void) { return G.art == D_TEXT && bestaetigen_aktiv(); }   /* vollständige Bereinigung: LÖSCHEN eintippen */
static bool eingabe_passt(void)   /* genau wie der Kern prüft (ablauf_komplett) */
{ return SP_EN ? (!strcmp(G.eingabe, "DELETE") || !strcmp(G.eingabe, T("LÖSCHEN", "DELETE"))) : (!strcmp(G.eingabe, "LÖSCHEN") || !strcmp(G.eingabe, "LOESCHEN")); }   /* 1.5: auch das übersetzte Wort (ELIMINAR/EXCLUIR) */
static bool halten_start(void)   /* ✕ gedrückt: auf "Löschen" beginnt das Halten (true), sonst zählt es als normaler Tastendruck */
{
    if (!bestaetigen_aktiv() || G.art != D_WAHL || G.dlg_nr != dlg_gesehen || SDL_GetTicks() - dlg_seit < 400) return false;   /* 1.1: ohne → (Entwurf) */
    if (protokoll_offen || optionen_offen) return false;   /* Codex-Prüfung 76: nie unter der Protokoll-Ansicht bestätigen */
    x_seit = SDL_GetTicks(); if (!x_seit) x_seit = 1;
    x_vom_pad = false;   /* wer hält, setzt der Aufrufer danach */
    neu_zeichnen();
    return true;
}
static void halten_ende(void)    /* ✕ losgelassen, bevor der Kreis voll war */
{
    if (!x_seit) return;
    x_seit = 0;
    kurz(T("Losgelassen – es wurde nichts gelöscht.", "Released – nothing was deleted."));
    neu_zeichnen();
}
static void halten_pruefen(void) /* aus der Hauptschleife: Kreis voll -> Ja */
{
    if (!x_seit) return;
    if (!bestaetigen_aktiv() || G.art != D_WAHL || protokoll_offen || optionen_offen) { x_seit = 0; return; }
    if (x_vom_fern && SDL_GetTicks() - x_fern_puls > FERN_PULS_MS) {   /* NEU 1.3: TV-App meldet das Halten nicht mehr */
#ifdef VORSCHAU   /* Gesamttest 124 (1.1.2027): unter Last hielt der Test weiter, ohne dass noch etwas zählte - der Grund steht jetzt in der Ausgabe */
        printf("VORSCHAU Halten beendet: die TV-App meldete sich %u ms nicht (Grenze %d)\n", (unsigned)(SDL_GetTicks() - x_fern_puls), FERN_PULS_MS);
#endif
        halten_ende(); return; }
    if (x_vom_pad) {   /* Codex-Prüfung 76: kommen keine Daten mehr vom Controller (Lesefehler, getrennt), zählt das als Loslassen */
        const char *se = SDL_GetError();
        if (!pad || !SDL_GameControllerGetAttached(pad) || !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A) || (se && strstr(se, "scePadReadState"))) { halten_ende(); return; }
    }
    if (SDL_GetTicks() - x_seit >= HALTEN_MS) { x_seit = 0; antworten(true, false); neu_zeichnen(); return; }
    if (SDL_GetTicks() - bild_zeit >= 33) neu_zeichnen();   /* 1.0.8 (4.7): der Kreis füllt sich mit etwa 30 Bildern pro Sekunde */
}
static void ring_teil(float cx, float cy, float r, float d, float anteil, uint32_t farbe)   /* Teil eines Rings, oben beginnend im Uhrzeigersinn */
{
    if (anteil <= 0.f) return;
    if (anteil > 1.f) anteil = 1.f;
#ifdef GPU
    GZ_CLIP(); gz_bogen(cx, cy, r, d, 0.f, anteil * 6.2831853f, farbe, 1.f); return;
#endif
    float h = d / 2.f, grenze = anteil * 6.2831853f;
    for (int y = (int)floorf(cy - r - h - 1); y <= (int)ceilf(cy + r + h + 1); y++)
        for (int x = (int)floorf(cx - r - h - 1); x <= (int)ceilf(cx + r + h + 1); x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy, w = atan2f(dx, -dy);
            if (w < 0.f) w += 6.2831853f;
            if (w > grenze) continue;
            misch(x, y, farbe, h - fabsf(sqrtf(dx * dx + dy * dy) - r) + .5f);
        }
}
/* NEU 1.4 (da_Chris86 25.11.2026: Start- und Endmeldung der App unnötig): Bogen ab Winkel start (Bogenmaß, 0 = oben, im Uhrzeigersinn),
 * laenge im Bogenmaß - für die ruhige Ladeanzeige (dreht sich mit der Zeit) */
static void ring_bogen(float cx, float cy, float r, float d, float start, float laenge, uint32_t farbe)
{
    const float V = 6.2831853f; float h = d / 2.f;
#ifdef GPU
    (void)h; GZ_CLIP(); gz_bogen(cx, cy, r, d, start, laenge, farbe, 1.f); return;
#endif
    start = fmodf(start, V); if (start < 0.f) start += V;
    for (int y = (int)floorf(cy - r - h - 1); y <= (int)ceilf(cy + r + h + 1); y++)
        for (int x = (int)floorf(cx - r - h - 1); x <= (int)ceilf(cx + r + h + 1); x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy, w = atan2f(dx, -dy);
            if (w < 0.f) w += V;
            float rel = w - start; if (rel < 0.f) rel += V;
            if (rel > laenge) continue;
            misch(x, y, farbe, h - fabsf(sqrtf(dx * dx + dy * dy) - r) + .5f);
        }
}
/* Hinweise aus der Zusammenfassung des Kerns (G.text), ohne das, was die Seite schon zeigt (Anzahl je Bereich, Größe, sichere Kopplung) */
typedef struct { const char *t; uint32_t f; const float *sym; } b_hinweis;
static int bestaetigen_hinweise(b_hinweis *h, int max)
{
    const char *kt = kern_kopplungs_text(K);
    kopplungsart ks = kern_kopplungs_stufe(K);
    pthread_mutex_lock(&G.m); const char *gt = a_kopie(fa, G.text ? G.text : ""); pthread_mutex_unlock(&G.m);   /* Codex-Prüfung 76 */
    sliste z = r_split(fa, gt, "\n");
    int n = 0;
    for (int i = 0; i < z.n && n < max; i++) {
        const char *s = z.e[i];
        if (!s[0]) continue;
        if (txt_beginnt(s, T("Wird ENDGÜLTIG gelöscht: ", "Will be deleted PERMANENTLY: ")) || txt_beginnt(s, "   - ") || txt_beginnt(s, T("Das sind ", "That is "))) continue;
        if (!strcmp(s, kt) && (ks == KOPPLUNG_BESTAETIGT || ks == KOPPLUNG_KEINE)) continue;   /* steht unten bei "Bleibt immer" */
        if (txt_beginnt(s, T("Zum Bestätigen LÖSCHEN eintippen", "Type DELETE to confirm"))) continue;   /* steht unten am Feld */
        while (*s == ' ') s++;
        uint32_t f = N_GRAU; const float *sy = SYM_INFO;
        if (txt_beginnt(s, "!!! ")) { s = r_r(fa, s + 4, " !!!$", ""); f = N_ROT; sy = SYM_WARNUNG; }
        else if (txt_beginnt(s, T("Danach endgültig weg", "Gone for good afterwards")) || txt_beginnt(s, T("Dein Jailbreak", "Your jailbreak"))) { f = N_ROT; sy = SYM_WARNUNG; }
        else if (txt_beginnt(s, T("HINWEIS", "NOTE")) || txt_beginnt(s, T("SIMULATION", "SIMULATION")) || !strcmp(s, kt)) f = N_GELB;
        h[n++] = (b_hinweis){ s, f, sy };
    }
    return n;
}
/* Hinweise eng untereinander; passt es nicht, laufen sie langsam durch (wie der Kasten der Auswahl) */
static Uint32 hw_seit; static int hw_nr = -1;
static int hinweise_zeichnen(int x, int y, int w, const b_hinweis *h, int n, bool zeichnen)
{
    int yy = y;
    for (int i = 0; i < n; i++) {
        zeilen z = umbrechen(0, 24, h[i].t, w - 36);
        if (zeichnen) { symbol(h[i].sym, x, yy + 6, 22, h[i].f); for (int j = 0; j < z.n; j++) text(x + 36, yy + 24 + j * 30, 0, 24, h[i].f, z.z[j]); }
        yy += z.n * 30 + 6;
    }
    return yy - y - (n ? 6 : 0);
}
/* NEU 1.8 (Befund I8, Vergleich Browser/Fernseher: im Ruhezustand stand unten eine halbe Zeile): wie hoch reichen die Hinweise, wenn nur
 * ganze Zeilen in hoehe passen sollen (Zeilen wie hinweise_zeichnen: 30 hoch, zwischen Hinweisen 6) - 0 = keine ganze Zeile */
static int hinweise_ganz(int w, const b_hinweis *h, int n, int hoehe)
{
    int yy = 0, ganz = 0;
    for (int i = 0; i < n; i++) {
        zeilen z = umbrechen(0, 24, h[i].t, w - 36);
        for (int j = 0; j < z.n; j++) { int unten = yy + j * 30 + 30; if (unten > hoehe) return ganz; ganz = unten; }
        yy += z.n * 30 + 6;
    }
    return ganz;
}
static void hinweise_box(int x, int y, int w, int hoehe, const b_hinweis *h, int n)
{
    int inhalt = hinweise_zeichnen(x, 0, w, h, n, false), off = 0;
    if (inhalt > hoehe) {
        { int g = hinweise_ganz(w, h, n, hoehe + 6); if (g > 30) hoehe = g - 6; }   /* NEU 1.8 (I8): unten endet eine ganze Zeile */
        if (hw_nr != G.dlg_nr) { hw_nr = G.dlg_nr; hw_seit = SDL_GetTicks(); }
        off = lauf_versatz(hw_seit, inhalt - hoehe + 8, 28, 3000);   /* 1.0.8 (4.7) */
        clip_y0 = y - 2; clip_y1 = y + hoehe + 6;
    }
    hinweise_zeichnen(x, y - off, w, h, n, true);
    clip_y0 = 0; clip_y1 = 1 << 30;
    if (inhalt > hoehe) {
        /* 1.1: zum Hintergrundbild hin - NEU 1.8 (I8): nur noch 8 Pixel, sonst verblasste die letzte ganze Zeile wie abgeschnitten */
        for (int i = 0; i < 8; i++) { float al = (float)(i + 1) / 8.f * .85f; hg_misch_zeile(x - 4, x + w, y + hoehe + 6 - 8 + i, al); }
        if (off > 0) for (int i = 0; i < 14; i++) { float al = (float)(14 - i) / 14.f; hg_misch_zeile(x - 4, x + w, y - 2 + i, al); }
    }
}
typedef struct { eintrag *f; long long b; bool da, gek; } b_zeile;
static int b_vergleich(const void *x, const void *y) { const b_zeile *a = x, *b = y; return a->b < b->b ? 1 : a->b > b->b ? -1 : 0; }
/* NEU 1.0.8 (4.4, da_Chris86 05.11.2026 21:33: "ne top passt gut mitgedacht"): vollständige Bereinigung - dieselbe Übersicht, unten aber
 * wie bisher LÖSCHEN eintippen (dort geht am meisten weg). Links "Zurück zur Auswahl" (Fokus 1), in der Mitte das Feld (Fokus 0, hier
 * startet die Seite), rechts "Löschen" (Fokus 2). Gelöscht wird nur mit genau dem Wort, das der Kern verlangt (ablauf_komplett). Eigene
 * Entscheidung: anderer Text bricht nicht mehr ab wie in 1.0.7, die Seite sagt stattdessen, was fehlt ("Zurück" bricht ab). */
/* NEU 1.1 (Entwurf "3 – Bestätigen"): Knopf "Zurück zur Auswahl" und die Halte-Karte "Löschen" nebeneinander (rechte Spalte) */
static void zurueck_knopf11(int x, int y, int w, int h, bool fokus)
{
    const char *zt = T("Zurück zur Auswahl", "Back to selection");
    if (fokus) fokus11(x, y, w, h, 18, 2); else { flaeche f = F_NEBEN11(); flaeche_zeichnen(x, y, w, h, 18, &f); }
    knopf11(KN_O, x + 22, y + h / 2, fokus ? S_TEXT_W : S_TEXT2);
    text_passend(x + 22 + 42 + 14, gl11(y, h, 26), 1, 26, 22, fokus ? S_TEXT_W : S_TEXT, zt, w - 22 - 42 - 14 - 18);
}
static void halte_karte11(int x, int y, int w, int h, bool fokus, bool bereit, const char *titel, const char *satz, float anteil)
{
    if (fokus && bereit) fokus11(x, y, w, h, 20, 2);
    else { flaeche f = F_NEBEN11(); flaeche_zeichnen(x, y, w, h, 20, &f); }
    int cx = x + 24 + 34, cy = y + h / 2;
    uint32_t rf = bereit ? (fokus ? S_TUERKIS : S_GRAU2) : S_GRAU3;
    kreis(cx, cy, 33, 0x0F1826);
    ring(cx, cy, 30, 3, bereit ? 0x2A3B57 : 0x1E2836);
    if (anteil > 0.f) ring_teil(cx, cy, 30, 6, anteil, S_TUERKIS);
    else if (bereit && fokus) ring_teil(cx, cy, 30, 3, .3f, rf);
    symbol(SYM_KN_KREUZ, cx - 12, cy - 12, 24, bereit ? S_TEXT_W : S_GRAU2);
    int tx = cx + 34 + 22, tb = x + w - 20 - tx;
    text_passend(tx, cy - 6, 3, 30, 24, bereit ? S_TEXT_W : S_GRAU, titel, tb);
    text_passend(tx, cy + 28, 0, 24, 20, bereit ? S_TEXT2 : S_GRAU2, satz, tb);
}
/* NEU 1.0.8 (4.4, da_Chris86 05.11.2026 21:33: "ne top passt gut mitgedacht"): vollständige Bereinigung - dieselbe Übersicht, unten aber
 * wie bisher LÖSCHEN eintippen (dort geht am meisten weg). "Zurück zur Auswahl" (Fokus 1), das Feld (Fokus 0, hier startet die Seite),
 * "Löschen" (Fokus 2). Gelöscht wird nur mit genau dem Wort, das der Kern verlangt (ablauf_komplett). Anderer Text bricht nicht ab, die
 * Seite sagt stattdessen, was fehlt ("Zurück" bricht ab). 1.1: das Feld steht über den beiden Knöpfen (rechte Spalte). */
static void bestaetigen_tippen(int rx, int rw, int kyb, int kh)
{
    const char *wort = T("LÖSCHEN", "DELETE");
    bool passt = eingabe_passt(), getippt = G.eingabe[0] != 0;
    if (passt) hinweis_bis = 0;   /* "Erst LÖSCHEN eintippen ..." gilt nicht mehr */
    bool fz = dlg_fokus == 1, ff = dlg_fokus == 0, fl = dlg_fokus == 2;
    int fh = 96, fy = kyb - 16 - fh, zw = 360;
    /* Feld */
    if (ff) fokus11(rx, fy, rw, fh, 18, 2);
    else { flaeche f = F_FELD11(); if (passt) { f.rand = S_GRUEN; f.rand_oben = f.rand_unten = .8f; } else if (getippt) { f.rand = S_GOLD; f.rand_oben = f.rand_unten = .8f; } flaeche_zeichnen(rx, fy, rw, fh, 18, &f); }
    {
        const char *kt = tastatur_offen ? T("Tastatur ist offen …", "Keyboard is open ...") : T("✕ = Tastatur öffnen", "✕ = open keyboard");
        text(rx + 28, fy + 36, 0, 24, ff ? S_TEXT2 : S_GRAU2, kt);
        if (getippt) text_passend(rx + 28, fy + 78, 1, 30, 24, passt ? S_GRUEN : S_GOLD, G.eingabe, rw - 56 - 40);
        else text(rx + 28, fy + 78, 1, 30, S_GRAU, VERB(fa, T("", "Type "), wort, T(" eintippen", "")));
        if (passt) symbol(SYM_HAKEN, rx + rw - 28 - 30, fy + fh / 2 - 15, 30, S_GRUEN);
    }
    zurueck_knopf11(rx, kyb, zw, kh, fz);
    halte_karte11(rx + zw + 16, kyb, rw - zw - 16, kh, fl, passt, T("Löschen", "Delete"),
                  passt ? T("✕ löscht alles hier Gezeigte", "✕ deletes everything shown here") : VERB(fa, T("erst ", "type "), wort, T(" eintippen", " first")), 0.f);
    const char *unten = getippt && !passt ? VERB(fa, T("Das ist nicht ", "That is not "), wort, T(" – bitte genau so eintippen, in Großbuchstaben.", " – please type it exactly like this, in capital letters."))
                      : passt ? T("Bis jetzt wurde nichts gelöscht. ✕ auf „Löschen“ löscht alles Gezeigte endgültig.", "Nothing has been deleted yet. ✕ on 'Delete' deletes everything shown for good.")
                      : VERB(fa, T("Bis jetzt wurde nichts gelöscht. ", "Nothing has been deleted yet. Type "), wort, T(" eintippen, dann „Löschen“.", ", then 'Delete'."));
    text_passend(rx + 4, fy - 14, 0, 24, 20, getippt && !passt ? S_GOLD : S_GRAU, unten, rw - 8);
    fussknopf kn[4] = { { KN_X, ff ? T("Tastatur öffnen", "Open keyboard") : fl ? T("Löschen", "Delete") : T("Zurück zur Auswahl", "Back to selection"), false },
                        { KN_O, T("Zurück zur Auswahl", "Back to selection"), false }, { KN_LINKSRECHTS, T("wechseln", "switch"), false },
                        { KN_TOUCH, T("Backup", "Backup"), false } };   /* NEU 1.9: vorher sichern - die Auswahl bleibt */
    hinweis_ueber = fy - 50;
    fuss_neu(kn, 4);
}
/* NEU 1.1: rechte Spalte - was immer bleibt (grüne Karte) */
static int bleibt_karte11(int x, int y, int w, bool jb_gew, bool jb_da, bool zeichnen)
{
    const char *p[6]; int n = 0;
    p[n++] = T("Laufwerks-Kopplung", "Disc drive pairing"); p[n++] = T("Lizenzen und Konten", "Licenses and accounts");
    p[n++] = T("Systemsoftware", "System software");
    if (jb_da && !jb_gew) { const char *jn = kopf_jb_name(); p[n++] = jn && jn[0] ? VERB(fa, "Jailbreak ", jn) : T("Jailbreak", "Jailbreak"); }
    p[n++] = T("Alles nicht Angehakte", "Everything not ticked");
    int sw = (w - 56 - 20) / 2, zh = 0;
    /* da_Chris86 16.12.2026: jede Spalte stapelt für sich - vorher standen die Punkte paarweise in Zeilen, ein zweizeiliger Punkt rechts
     * ("Jailbreak WebKit im Browser (möglich)") ließ links eine Lücke vor "Alles nicht Angehakte" */
    for (int c = 0; c < 2; c++) {
        int hs = 0;
        for (int i = c; i < n; i += 2) { int m = umbrechen(0, 26, p[i], sw - 38).n; if (m > 2) m = 2; if (m < 1) m = 1; hs += m * 32 + 12; }
        if (hs > zh) zh = hs;
    }
    int h = 24 + 44 + 16 + zh + 12;
    if (!zeichnen) return h;
    gruen11(x, y, w, h, 20);
    { int scx = x + 28 + 22, scy = y + 24 + 22; kreis(scx, scy, 26, farbmisch(S_GRUEN, S_HG, .22f)); ring(scx, scy, 25, 2, S_GRUEN); symbol(SYM_SCHILD_HAKEN, scx - 16, scy - 16, 32, S_GRUEN); }   /* 1.4 (PS5-Test 25.11.2026: Schild zu blass) */
    text(x + 28 + 44 + 16, gl11(y + 24, 44, 32), 3, 32, S_TEXT_W, T("Bleibt unangetastet", "Stays untouched"));
    for (int c = 0; c < 2; c++) {   /* jede Spalte für sich (siehe oben) */
        int yy = y + 24 + 44 + 16, sx = x + 28 + c * (sw + 20);
        for (int i = c; i < n; i += 2) {
            zeilen z = umbrechen(0, 26, p[i], sw - 38); if (z.n > 2) z.n = 2;
            symbol(SYM_HAKEN, sx, yy + (z.n > 1 ? 18 : 3), 26, S_GRUEN);
            for (int j = 0; j < z.n; j++) text(sx + 38, yy + 25 + j * 32, 0, 26, S_TEXT_W, z.z[j]);
            yy += (z.n > 1 ? z.n : 1) * 32 + 12;
        }
    }
    return h;
}
/* NEU 1.1: rechte Spalte - Speicher danach (Balken je Laufwerk: belegt, was frei wird, frei) */
/* PS5-Test 17.11.2026 17:57/17:58: "3,64 TB frei · +1,04 TB" las sich wie "noch 1,04 TB dazu" - jetzt "jetzt → danach frei"; und mit M.2 fehlte
 * die Karte im Browser (zu wenig Platz) - max_h > 0: die Zeilen rücken zusammen (höchstens bis 40 Pixel je Laufwerk), statt die Karte wegzulassen */
static const char *speicher_frei_text(long long jetzt, long long danach)
{
    const char *a = kern_groesse_text(fa, jetzt), *b = kern_groesse_text(fa, danach);
    return strcmp(a, b) ? VERB(fa, a, " → ", b, T(" frei", " free")) : VERB(fa, b, T(" frei", " free"));
}
static int speicher_danach11(int x, int y, int w, const long long *weg, bool zeichnen, int max_h)
{
    speicher11 sp = speicher11_holen();
    int o_l[4], n = 0;
    for (int o = 0; o < 4; o++) if (sp.da[o] && (o == 0 || weg[o] > 0)) o_l[n++] = o;
    if (!n) return 0;
    int p = 66, h = 70 + n * p;
    if (max_h > 0 && h > max_h) { p = (max_h - 70) / n; if (p < 40) return 0; h = 70 + n * p; }
    if (!zeichnen) return h;
    karte11(x, y, w, h, 20);
    text_gesperrt(x + 24, y + 20 + 24, 1, 24, S_GRAU2, T("SPEICHER DANACH", "STORAGE AFTERWARDS"), .14f);
    {   /* Legende */
        const char *l1 = T("bleibt", "stays"), *l2 = T("wird frei", "freed");
        int lx = x + w - 24 - textbreite(0, 24, l2); text(lx, y + 20 + 24, 0, 24, S_GRAU, l2); rund(lx - 24, y + 20 + 7, 16, 16, 4, S_TUERKIS);
        lx -= 24 + 20 + textbreite(0, 24, l1); text(lx, y + 20 + 24, 0, 24, S_GRAU, l1); rund(lx - 24, y + 20 + 7, 16, 16, 4, S_GRAU3);
    }
    int gn = p >= 52 ? 26 : 22, gr = p >= 52 ? 24 : 20, bh = p * 14 / 66 < 8 ? 8 : p * 14 / 66;
    for (int i = 0; i < n; i++) {
        int o = o_l[i], ry = y + 58 + i * p, ty = ry + 32 * p / 66;
        long long ges = sp.ges[o], jetzt = sp.frei[o] < ges ? sp.frei[o] : ges, frei = sp.frei[o] + weg[o]; if (frei > ges) frei = ges;
        text(x + 24, ty, 1, gn, S_TEXT, ort_name11(o, sp.usb_n));
        const char *rt = speicher_frei_text(jetzt, frei);
        const char *pt = weg[o] > 0 ? VERB(fa, " · +", kern_groesse_text(fa, weg[o])) : "";
        int pw = textbreite(1, gr, pt);
        text_rechts(x + w - 24 - pw, ty, 0, gr, S_TEXT2, rt);
        if (pt[0]) text(x + w - 24 - pw, ty, 1, gr, S_TUERKIS, pt);
        int bx = x + 24, bw = w - 48, by = ry + 44 * p / 66;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx, by, bw, bh, bh / 2, &sb); }
        double belegt = ges > 0 ? (double)(ges - frei) / (double)ges : 0, wf = ges > 0 ? (double)weg[o] / (double)ges : 0;
        int b1 = (int)(belegt * bw + .5), b2 = (int)(wf * bw + .5); if (b2 < 4 && weg[o] > 0) b2 = 4; if (b1 + b2 > bw) b1 = bw - b2;
        if (b1 > 0) rund(bx, by, b1 < bh ? bh : b1, bh, bh / 2, S_GRAU3);
        if (b2 > 0) rund(bx + b1, by, b2, bh, 3, S_TUERKIS);
    }
    return h;
}
/* NEU 1.1 (Entwurf "3 – Bestätigen"): Halte-Karte - Ring mit Fortschritt, "2 Sekunden gedrückt halten" */
static void halte_karte_entwurf(int x, int y, int w, int h, float anteil, bool gold, const char *titel, const char *satz)
{
    uint32_t rf = gold ? S_GOLD : S_BLAU;
    leuchten(x, y, w, h, 24, 32, rf, .4f);
    flaeche f = { true, gold ? V2(160, 0x5A4310, .55f, 0x2A1F08, .6f) : V2(160, 0x2D64B4, .55f, 0x183056, .6f), gold ? S_GOLD : S_BLAU, 1, 1, 2, .25f, gold ? 0xFCD378 : 0xAACDFF };
    flaeche_zeichnen(x, y, w, h, 24, &f);
    if (anteil < 0.f) {   /* NEU 1.4 (da_Chris86 25.11.2026: das ✕ in der dunklen Scheibe passte nicht zum ○ daneben) - nur ein Knopf, kein Halten:
                           * das Zeichen im dünnen Ring wie in der Fußleiste und auf der Karte "Beenden" */
        int kx = x + 24 + 26, ky = y + h / 2;
        ring(kx, ky, 25, 2, 0xF2F6FF); symbol(gold ? SYM_KN_DREIECK : SYM_KN_KREUZ, kx - 12, ky - 12, 24, 0xFFFFFF);
        int tx = x + 24 + 52 + 24, tb = x + w - 24 - tx;
        text_passend(tx, ky - 4, 3, 30, 24, S_TEXT_W, titel, tb);
        text_passend(tx, ky + 32, 0, 24, 20, S_TEXT2, satz, tb);
        return;
    }
    int cx = x + 24 + 34, cy = y + h / 2;
    kreis(cx, cy, 34, 0x1C2635);
    ring_teil(cx, cy, 30.5f, 7, 1.f, 0x2A3443);
    if (anteil > 0.f) ring_teil(cx, cy, 30.5f, 7, anteil, gold ? S_GOLD : S_TUERKIS);
    kreis(cx, cy, 27, gold ? 0x1E1606 : 0x08192A);
    symbol(gold ? SYM_KN_DREIECK : SYM_KN_KREUZ, cx - 15, cy - 15, 30, 0xFFFFFF);
    int tx = cx + 34 + 24, tb = x + w - 24 - tx;
    text_passend(tx, cy - 4, 3, 30, 24, S_TEXT_W, titel, tb);
    text_passend(tx, cy + 32, 0, 24, 20, S_TEXT2, satz, tb);
}
static void schirm_bestaetigen(void)
{
    /* NEU 1.1 (Entwurf "3 – Bestätigen", da_Chris86 15.11.2026 "Die Vorlage ist das neue Design"): links was gelöscht wird, nach Bereichen,
     * rechts was unangetastet bleibt, der Speicher danach und die Halte-Karte. ✕ 2 Sekunden halten löscht, ○ geht zurück zur Auswahl. */
    hintergrund11();
    kopf_neu(3, NULL);
    bilder_neu = 0;
    int nmax = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Wahl) nmax++;
    static const int KO[8] = { 1, 6, 2, 3, 4, 5, 7, 0 };
    b_zeile *gz[8]; int gn[8] = { 0 }; long long weg[4] = { 0, 0, 0, 0 };
    for (int g = 0; g < 8; g++) gz[g] = a_hole(fa, sizeof(b_zeile) * (size_t)(nmax + 1));
    bool jb_gew = false, jb_da = false;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i];
        if (f->Jailbreak) jb_da = true;
        if (!f->Wahl || f->Gesperrt) continue;
        if (f->Jailbreak) jb_gew = true;
        int g = 7; for (int j = 0; j < 8; j++) if (KO[j] == f->Kat) g = j;
        groesse *gr = kern_eintrag_groesse_in(K, fa, f, true);
        gz[g][gn[g]++] = (b_zeile){ f, gr ? gr->Bytes : -1, gr != NULL, gr ? gr->Gekappt : false };
        if (gr) weg_zurechnen(weg, f, gr->Bytes);   /* 1.8: App-Datenspeicher intern (Prüfung 665) */
    }
    for (int g = 0; g < 8; g++) qsort(gz[g], (size_t)gn[g], sizeof(b_zeile), b_vergleich);
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = (BREITE - 2 * R11_X - 24) / 2, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    /* links: Das wird gelöscht */
    karte11(lx, y0, lw, unten - y0, 20);
    {
        const char *gt = A.GROSS.Bytes > 0 ? groesse_von(fa, A.GROSS.Bytes, A.GROSS.Gekappt) : "";
        int gw = gt[0] ? textbreite(3, 52, gt) : 0;
        text_passend(lx + 32, y0 + 32 + 46, 3, 44, 30, S_TEXT_W, tippen_aktiv() ? T("Alles wird gelöscht", "Everything will be deleted") : T("Das wird gelöscht", "This will be deleted"), lw - 64 - gw - 16);
        if (gt[0]) text_rechts(lx + lw - 32, y0 + 32 + 48, 3, 52, S_TEXT_W, gt);
    }
    /* 1.3 FIX (PS5-Test da_Chris86 20.11.2026 21:13: vier Gruppen und sieben Hinweise - es standen nur "und N weitere" da, ohne einen
     * Eintrag mit Bild, und die Gruppe JAILBREAK fehlte ganz). Neue Reihenfolge: zuerst die rechte Spalte ausmessen. Ist zwischen
     * "Speicher danach" und der Halte-Karte Platz, kommen die Hinweise dorthin und links bleibt der ganze Platz für die Gruppen.
     * Sonst stehen sie wie bisher links unten, aber höchstens so hoch, dass alle Gruppen passen (läuft durch, wenn es mehr ist).
     * Passen die Gruppen auch ohne Zeilen nicht, steht jede als eine Zeile mit Anzahl da (Kurzform) - eine Gruppe fällt nie weg.
     * Gleiche Regeln im Browser (fern_seite.html zBest). */
    b_hinweis hw[16]; int nh = bestaetigen_hinweise(hw, 16);
    int ry = y0 + bleibt_karte11(rx, y0, rw, jb_gew, jb_da, false) + 24;
    int kh = 112, kyb = unten - kh;
    int grenze = unten - 112 - (tippen_aktiv() ? 16 + 96 + 44 : 24), sh = speicher_danach11(rx, ry, rw, weg, false, grenze - ry);
    int ry_hw = ry + (sh ? sh + 24 : 0), r_frei = grenze - ry_hw;   /* Platz rechts zwischen "Speicher danach" und Halte-Karte bzw. Feld */
    int r_inh = nh ? hinweise_zeichnen(0, 0, rw - 64, hw, nh, false) : 0;
    bool hw_rechts = nh && r_frei >= 64 + 90;   /* mindestens drei Zeilen sichtbar */
    int hb = lw - 64, hinh = 0;
    int gy0 = y0 + 32 + 66 + 16, gy1 = unten - 32;
    int gi[8], ng = 0; for (int g = 0; g < 8; g++) if (gn[g]) gi[ng++] = g;
    int zh = 62, zg = 12, fest = 0, mindest = 0;
    for (int i = 0; i < ng; i++) { fest += 16 + 28 + 12 + 16; mindest += 16 + 28 + 12 + 34 + 16; }
    if (ng > 1) mindest += (ng - 1) * 16;
    if (nh && !hw_rechts) {
        hinh = hinweise_zeichnen(0, 0, hb - 12, hw, nh, false);
        if (hinh > 220) hinh = 220;
        int luft = gy1 - gy0 - mindest - 20;          /* was nach den Gruppen (ohne Zeilen) für die Hinweise bleibt */
        if (hinh > luft) hinh = luft < 66 ? 66 : luft;  /* höchstens so hoch, dass alle Gruppen passen; zwei Zeilen bleiben immer */
        gy1 -= hinh + 20;
        hinweise_box(lx + 32 + 4, unten - 32 - hinh, hb - 12, hinh, hw, nh);
    }
    /* Gruppen: Kopf + so viele Zeilen, wie passen (reihum); der Rest als "und N weitere" */
    if (ng == 0) text(lx + 32, gy0 + 40, 0, 24, S_GRAU2, T("Nichts ausgewählt.", "Nothing selected."));
    else if (mindest > gy1 - gy0) {   /* Kurzform: je Gruppe eine Zeile mit Anzahl - alle Gruppen bleiben sichtbar */
        int kz = 56, kg = 10, yy = gy0;
        if (ng * kz + (ng - 1) * kg > gy1 - gy0) { kz = (gy1 - gy0 - (ng - 1) * kg) / ng; if (kz < 40) kz = 40; }
        for (int i = 0; i < ng; i++) {
            int g = gi[i];
            flaeche fl = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, kz, 14, &fl);
            text_gesperrt(lx + 32 + 24, gl11(yy, kz, 24), 1, 24, KO[g] == 7 ? S_GOLD : S_GRAU2, gross11(kern_kat_name(KO[g])), .14f);
            text_rechts(lx + lw - 32 - 24, gl11(yy, kz, 24), 0, 24, S_TEXT_W, VERB(fa, a_fmt(fa, "%d", gn[g]), EINTRAEGE(gn[g])));
            yy += kz + kg;
        }
    }
    else {
        int zeig[8] = { 0 }, platz = gy1 - gy0 - (ng - 1) * 16;
        bool mehr = true;
        while (mehr) {   /* reihum je eine Zeile dazu, solange Platz ist */
            mehr = false;
            for (int i = 0; i < ng; i++) {
                int g = gi[i]; if (zeig[g] >= gn[g]) continue;
                int h = fest; for (int j = 0; j < ng; j++) { int gg = gi[j], z = zeig[gg] + (j == i ? 1 : 0); h += z * (zh + zg) - (z ? zg : 0) + (z < gn[gg] ? 34 : 0); }
                if (h <= platz) { zeig[g]++; mehr = true; }
            }
        }
        int yy = gy0;
        for (int i = 0; i < ng; i++) {
            int g = gi[i], z = zeig[g], gh = 16 + 28 + 12 + z * (zh + zg) - (z ? zg : 0) + (z < gn[g] ? 34 : 0) + 16;
            flaeche fl = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, gh, 16, &fl);
            text_gesperrt(lx + 32 + 24, yy + 16 + 22, 1, 24, KO[g] == 7 ? S_GOLD : S_GRAU2, gross11(kern_kat_name(KO[g])), .14f);
            int ry2 = yy + 16 + 28 + 12;
            for (int j = 0; j < z; j++) {
                eintrag *f = gz[g][j].f;
                char nm[160], ws[200]; name_und_teil(fa, f, nm, sizeof nm, ws, sizeof ws);   /* F-074: wie "Wird gelöscht" und Ergebnis */
                const char *gr = gz[g][j].da ? groesse_von(fa, gz[g][j].b, gz[g][j].gek) : "";
                int gw = textbreite(1, 26, gr), tx = lx + 32 + 24 + 48 + 16, tb = lx + lw - 32 - 24 - gw - 16 - tx;
                bild_kachel11(lx + 32 + 24, ry2 + (zh - 48) / 2, 48, 11, f, f->Kat, nm, 1.f);
                text_passend(tx, ry2 + 26, 1, 28, 20, S_TEXT_W, nm, tb);
                const char *u = ws[0] ? VERB(fa, ws, " · ", schild_text(f, f->Kat)) : schild_text(f, f->Kat);
                text_passend(tx, ry2 + 56, 0, 24, 15, kern_ampel(f) == AMPEL_ROT ? 0xFFB4AE : S_GRAU, u, tb);
                text_rechts(lx + lw - 32 - 24, ry2 + zh / 2 + 10, 1, 26, S_TEXT_W, gr);
                ry2 += zh + zg;
            }
            if (z < gn[g]) text(lx + 32 + 24, ry2 + 22 - (z ? zg : 0), 0, 24, S_GRAU, z ? a_fmt(fa, T("und %d weitere", "and %d more"), gn[g] - z) : VERB(fa, a_fmt(fa, "%d", gn[g]), EINTRAEGE(gn[g])));   /* 30.12.2026: passt keine Zeile, steht die Anzahl da - "und 50 weitere" allein war verwirrend */
            yy += gh + 16;
        }
    }
    /* rechts: Bleibt unangetastet, Speicher danach, (1.3) die Hinweise, unten die Halte-Karte bzw. das Feld */
    bleibt_karte11(rx, y0, rw, jb_gew, jb_da, true);
    if (sh) speicher_danach11(rx, ry, rw, weg, true, grenze - ry);
    if (hw_rechts) {
        int hh = r_inh < r_frei - 64 ? r_inh : r_frei - 64;
        karte11(rx, ry_hw, rw, hh + 64, 20);
        hinweise_box(rx + 32, ry_hw + 32, rw - 64, hh, hw, nh);
    }
    if (tippen_aktiv()) { bestaetigen_tippen(rx, rw, kyb, kh); return; }
    float anteil = x_seit ? (float)(SDL_GetTicks() - x_seit) / (float)HALTEN_MS : 0.f;
    halte_karte_entwurf(rx, kyb, rw, kh, anteil, false, T("2 Sekunden gedrückt halten", "Hold for 2 seconds"), T("zum Löschen – loslassen bricht ab", "to delete – releasing cancels"));
    fussknopf kn[3] = { { KN_X, T("Halten: Löschen", "Hold: Delete"), false }, { KN_O, T("Zurück zur Auswahl", "Back to selection"), false },
                        { KN_TOUCH, T("Backup", "Backup"), false } };   /* NEU 1.9: vorher sichern - die Auswahl bleibt */
    hinweis_ueber = kyb - 16;
    fuss_neu(kn, 3);
}

/* =================================================================== NEU 1.1 (Entwurf "3b – Alles bereinigen"): eine Seite statt der Fragen
 * nacheinander. Links die Laufwerke (interne SSD immer, M.2 und erweiterter Speicher je mit Schalter), rechts was frei wird, was
 * unangetastet bleibt und der Speicher danach; unten LÖSCHEN eintippen (da_Chris86 15.11.2026 14:52: "USER muss LÖSCHEN EINGEBEN").
 * Der Kern fragt wie bisher nacheinander (ablauf_komplett) - die Antworten gibt die Seite: erst "Weiter", dann je Speicher die Schalter,
 * zuletzt das eingetippte Wort (der Kern prüft es selbst noch einmal). Kommt eine andere Frage dazwischen, wird sie normal gezeigt. */
static bool komplett_frage(void)   /* die erste Frage der vollständigen Bereinigung */
{
    if (G.art != D_WAHL || G.bestaetigen) return false;
    pthread_mutex_lock(&G.m); bool ja = G.titel && !strcmp(G.titel, T("Vollständige Bereinigung", "Full cleanup")); pthread_mutex_unlock(&G.m);
    return ja;
}
static struct { int nr, fokus; bool leeren[3], da[3]; bool auto_an, auto_leeren[3], auto_voll; long long auto_gezeigt; char wort[32]; int auto_nr; } KB = { -1 };
static void komplett_vorbereiten(void)
{
    if (KB.nr == G.dlg_nr) return;
    KB.nr = G.dlg_nr; KB.fokus = 0; memset(KB.leeren, 0, sizeof KB.leeren);
    pthread_mutex_lock(&G.m); const char *t = a_kopie(fa, G.text ? G.text : ""); G.eingabe[0] = 0; pthread_mutex_unlock(&G.m);
    KB.da[ORT_M2] = strstr(t, T("Auf der M.2-SSD – gleich kommt die Frage", "On the M.2 SSD – you will be asked next")) != NULL;
    KB.da[ORT_ERW] = strstr(t, T("Auf dem erweiterten Speicher (USB-Festplatte für Spiele) – gleich kommt", "On the extended storage (USB drive for games) – you will be asked")) != NULL;
}
/* Was die vollständige Bereinigung auf diesem Speicher nimmt (Größe, Einträge, davon Spiele).
 * 1.1 BLOCKER-FIX (PS5-Test da_Chris86 16.11.2026 20:49: angezeigt "etwa 40,1 GB · 118 Einträge", M.2 "5 Einträge · 27,1 GB" - gelöscht
 * wurden 140 Einträge mit 1,62 TB, darunter 13 ShadowMount-Spiele auf der M.2). Seit Codex-Prüfung 345 rechnet der Kern selbst
 * (kern_komplett_vorschau): dieselbe Auswahl und dieselben Pfade wie beim Löschen, je Speicher. Die Zeile eines Speichers zeigt, was er mit
 * Schalter AN hergibt (m2/usb an); oben rechts, "Speicher danach" und die Warnung rechnen mit der aktuellen Wahl. Zwischengespeichert
 * (höchstens zweimal je Sekunde neu - die Pfad-Tabelle ist groß). kv_voll = alle Größen gezählt (sonst "mindestens"). */
static kern_kv kv_alle[4], kv_wahl[4]; static bool kv_voll = true; static Uint32 kv_zeit; static bool kv_m2 = false, kv_usb = false, kv_da = false;
static void komplett_vorschau_holen(void)
{
    bool m2 = KB.leeren[ORT_M2], usb = KB.leeren[ORT_ERW];
    if (kv_da && m2 == kv_m2 && usb == kv_usb && SDL_GetTicks() - kv_zeit < 500) return;
    bool v1 = kern_komplett_vorschau(K, true, true, kv_alle);
    bool v2 = kern_komplett_vorschau(K, m2, usb, kv_wahl);
    kv_voll = v1 && v2; kv_m2 = m2; kv_usb = usb; kv_da = true; kv_zeit = SDL_GetTicks();
}
static long long komplett_bytes(int ort, int *anz, int *spiele)   /* eine Speicher-Zeile: was er mit Schalter AN hergibt */
{
    komplett_vorschau_holen();
    if (anz) *anz = kv_alle[ort].eintraege;
    if (spiele) *spiele = kv_alle[ort].spiele;
    return kv_alle[ort].bytes;
}
static long long komplett_bytes_wahl(int ort, int *anz, int *spiele)   /* mit der aktuellen Wahl */
{
    komplett_vorschau_holen();
    if (anz) *anz = kv_wahl[ort].eintraege;
    if (spiele) *spiele = kv_wahl[ort].spiele;
    return kv_wahl[ort].bytes;
}
/* Zeile unter dem Speicher: "13 Spiele · 18 Einträge · 1,5 TB" (NEU 1.1: die Spiele zuerst - darum geht es) */
static const char *komplett_unter(int ort, int an_n, int sp, long long b)
{
    const char *g = kern_groesse_text(fa, b);
    /* NEU 1.7 (PS5-Test da_Chris86 09.12.2026 00:29: "Interne SSD · 6 Spiele", die Warnung sagt 2 - die 4 übrigen waren Kacheln von Spielen
     * auf dem USB-Stick; "das muss schon einheitlich stimmen bei internen und M2"): je Speicher dieselbe Regel wie in der Warnung - "Spiele"
     * sind die, deren Spieldaten mitgehen, "Kacheln" die übrigen (ShadowMount-Kachel, deren Spieldatei bleibt oder fehlt). Gezählt wie die
     * Zeile selbst: die interne SSD mit der aktuellen Wahl, die anderen Speicher mit Schalter AN (komplett_bytes / komplett_bytes_wahl). */
    const kern_kv *v = ort == ORT_INTERN ? &kv_wahl[ort] : &kv_alle[ort];
    int kach = v->spiele - v->spieldaten; if (kach < 0 || kach > sp) kach = 0;
    int echt = sp - kach;
    const char *s = "";
    if (echt > 0) s = VERB(fa, a_fmt(fa, "%d", echt), echt == 1 ? T(" Spiel", " game") : T(" Spiele", " games"));
    if (kach > 0) s = VERB(fa, s, s[0] ? ", " : "", a_fmt(fa, "%d", kach), kach == 1 ? T(" Kachel", " tile") : T(" Kacheln", " tiles"));
    if (ort == ORT_INTERN) return s[0] ? VERB(fa, T("immer dabei · ", "always included · "), s, " · ", g) : VERB(fa, T("immer dabei · ", "always included · "), g);
    return s[0] ? VERB(fa, s, ", ", a_fmt(fa, "%d", an_n), EINTRAEGE(an_n), " · ", g) : VERB(fa, a_fmt(fa, "%d", an_n), EINTRAEGE(an_n), " · ", g);
}
/* Warnung unten links: wird ein weiterer Speicher mit Spielen geleert, steht es ausdrücklich da (NEU 1.1, siehe komplett_bytes)
 * 1.6 (PS5-Test da_Chris86 07.12.2026 19:41, Prüfung 633): die interne SSD mitzuzählen wurde wieder zurückgenommen - dort zählen auch
 * ShadowMount-Kacheln als Spiel, deren Spieldateien bei ausgeschalteter M.2 bleiben ("19 Spiele" statt 2 Spiele + 17 Kacheln). Die Zahl
 * der internen Spiele steht in ihrer Zeile links. Richtig wäre eine eigene Zählung "Spieldaten gehen mit" - vorgemerkt für 1.7. */
/* NEU 1.7 (Prüfung 633 P3-2): eigene Zählung "Spieldaten gehen mit" (kern_kv.spieldaten) - damit zählt auch die interne SSD wieder mit,
 * ohne ShadowMount-Kacheln, deren Spieldatei bleibt. Ohne Größe: die stand für alles Löschbare, nicht für die Spiele (die Größen stehen links). */
static const char *komplett_warnung(void)
{
    komplett_vorschau_holen();
    const char *w = ""; int teile = 0;
    for (int o = ORT_INTERN; o <= ORT_ERW; o++) {
        if (o != ORT_INTERN && (!KB.da[o] || !KB.leeren[o])) continue;
        int s = kv_wahl[o].spieldaten;
        if (s <= 0) continue;
        /* PS5-Test 08.12.2026: "2 Spiele auf Interne SSD" war schlechtes Deutsch - jetzt "Interne SSD: 2 Spiele" (passt in jeder Sprache) */
        const char *t = VERB(fa, ort_name11(o, 0), ": ", a_fmt(fa, "%d", s), s == 1 ? T(" Spiel", " game") : T(" Spiele", " games"));
        w = teile ? VERB(fa, w, ", ", t) : t; teile++;
    }
    if (teile) w = VERB(fa, T("Auch die Spieldaten werden gelöscht – ", "Game data is deleted too – "), w, ". ");
    return VERB(fa, w, T("Das lässt sich nicht rückgängig machen. Danach startet die PS5 neu.", "This cannot be undone. The PS5 restarts afterwards."));
}
static void schalter11(int x, int cy, bool an, bool fokus)
{
    int w = 72, h = 40, y = cy - h / 2;
    if (an) { leuchten(x, y, w, h, 20, 12, S_TUERKIS, .35f); rund(x, y, w, h, 20, S_TUERKIS); kreis(x + w - 20, cy, 15, 0xFFFFFF); }
    else { flaeche f = { false, V1(0xFFFFFF, .10f), fokus ? S_BLAU_H : 0xFFFFFF, fokus ? 1 : .12f, fokus ? 1 : .12f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 20, &f); kreis(x + 20, cy, 15, 0xE8EDF5); }
}
static void schirm_komplett11(void)
{
    komplett_vorbereiten();
    hintergrund11();
    seite11_titel = T("Alles bereinigen", "Clean up everything");
    kopf_neu(3, NULL);
    bilder_neu = 0;
    speicher11 sp = speicher11_holen();
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = (BREITE - 2 * R11_X - 24) / 2, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    /* links: Wo soll bereinigt werden? */
    karte11(lx, y0, lw, unten - y0, 20);
    text_passend(lx + 32, y0 + 32 + 40, 3, 44, 30, S_TEXT_W, T("Wo soll bereinigt werden?", "Where should it clean up?"), lw - 64);
    {
        zeilen z = umbrechen(0, 26, T("Alles Löschbare auf den gewählten Laufwerken – auch Spiele, Spielstände, Trophäen, Bilder und Videos.",
                                      "Everything deletable on the chosen drives – including games, saves, trophies, pictures and videos."), lw - 64);
        for (int i = 0; i < z.n && i < 3; i++) text(lx + 32, y0 + 32 + 40 + 44 + i * 38, 0, 26, S_TEXT2, z.z[i]);
    }
    int orte[3] = { ORT_INTERN, ORT_M2, ORT_ERW }, n = 0, ry = y0 + 32 + 40 + 44 + 2 * 38 + 24, rh = 110;
    long long frei_ges = 0; int anz_ges = 0; const char *wo = T("Interne SSD", "Internal SSD");
    for (int i = 0; i < 3; i++) {
        int o = orte[i]; if (o != ORT_INTERN && !KB.da[o]) continue;
        /* 1.3 FIX (PS5-Test da_Chris86 20.11.2026: "Interne SSD · 11 Spiele · 19,4 GB", frei aber "etwa 9,0 GB" bei M.2 aus): die interne SSD ist
         * immer dabei - ihre Zeile rechnet mit der aktuellen Wahl wie "Das wird frei" (vorher wie mit allen Schaltern AN, also mit den
         * internen Teilen der M.2-Spiele). M.2/erweiterter Speicher zeigen weiter, was sie mit Schalter AN hergeben. */
        int an_n = 0, sp_n = 0; long long b = o == ORT_INTERN ? komplett_bytes_wahl(o, &an_n, &sp_n) : komplett_bytes(o, &an_n, &sp_n);
        bool an = o == ORT_INTERN || KB.leeren[o], fok = KB.fokus == n;
        if (an) { int wn = 0; frei_ges += komplett_bytes_wahl(o, &wn, NULL); anz_ges += wn; if (o != ORT_INTERN) wo = VERB(fa, wo, T(" und ", " and "), ort_name11(o, sp.usb_n)); }
        if (fok && o != ORT_INTERN) fokus11(lx + 32, ry, lw - 64, rh, 16, 2);
        else { flaeche f = F_FELD11(); flaeche_zeichnen(lx + 32, ry, lw - 64, rh, 16, &f); }
        text(lx + 32 + 24, ry + 46, 1, 30, S_TEXT_W, ort_name11(o, sp.usb_n));
        const char *u = komplett_unter(o, an_n, sp_n, b);
        text_passend(lx + 32 + 24, ry + 84, 0, 26, 20, S_GRAU, u, lw - 64 - 48 - 100);
        if (o == ORT_INTERN) symbol(SYM_SCHLOSS, lx + lw - 32 - 24 - 28, ry + rh / 2 - 14, 28, S_GRAU);
        else schalter11(lx + lw - 32 - 24 - 72, ry + rh / 2, KB.leeren[o], fok);
        ry += rh + 16; n++;
    }
    {   /* Warnung unten links */
        const char *wt = komplett_warnung();
        passend p = einpassen(0, 26, 26, 20, wt, lw - 64 - 32 - 60, 3); p.lh = p.gr + 10;
        int wh = 32 + p.z.n * p.lh, wy = unten - 32 - wh;
        gold11(lx + 32, wy, lw - 64, wh, 14, 1);
        symbol(SYM_WARNUNG, lx + 32 + 20, wy + wh / 2 - 15, 30, S_GOLD);
        for (int i = 0; i < p.z.n; i++) text(lx + 32 + 20 + 30 + 16, wy + 16 + p.gr - 2 + i * p.lh, 0, p.gr, S_GOLD_T, p.z.z[i]);
    }
    /* rechts: Das wird frei */
    int y = y0;
    {
        int h = 200; karte11(rx, y, rw, h, 20);
        text_gesperrt(rx + 32, y + 32 + 22, 1, 24, S_GRAU2, T("DAS WIRD FREI", "THIS WILL BE FREED"), .14f);
        text_passend(rx + 32, y + 32 + 22 + 80, 3, 72, 48, S_TEXT_W, VERB(fa, kv_voll ? T("etwa ", "about ") : T("mindestens ", "at least "), kern_groesse_text(fa, frei_ges)), rw - 64);   /* 1.1: noch nicht alles gezählt */
        text_passend(rx + 32, y + h - 28, 0, 26, 22, S_TEXT2, VERB(fa, wo, " · ", a_fmt(fa, "%d", anz_ges), EINTRAEGE(anz_ges)), rw - 64);
        y += h + 24;
    }
    {   /* Bleibt unangetastet (als Satz) */
        const char *jn = kopf_jb_name();
        const char *bt = VERB(fa, T("Laufwerks-Kopplung, Lizenzen und Konten, Systemsoftware", "Disc drive pairing, licenses and accounts, system software"),
                              jn ? VERB(fa, T(", Jailbreak ", ", jailbreak "), jn) : "", T(", der Bereich Jailbreak und alles auf dem USB-Laufwerk.", ", the jailbreak area and everything on the USB drive."));
        zeilen z = umbrechen(0, 26, bt, rw - 56); if (z.n > 3) z.n = 3;
        int h = 24 + 44 + 12 + z.n * 38 + 20;
        gruen11(rx, y, rw, h, 20);
        { int scx = rx + 28 + 22, scy = y + 24 + 22; kreis(scx, scy, 26, farbmisch(S_GRUEN, S_HG, .22f)); ring(scx, scy, 25, 2, S_GRUEN); symbol(SYM_SCHILD_HAKEN, scx - 16, scy - 16, 32, S_GRUEN); }   /* 1.4 (PS5-Test 25.11.2026: Schild zu blass) */
        text(rx + 28 + 44 + 16, gl11(y + 24, 44, 32), 3, 32, S_TEXT_W, T("Bleibt unangetastet", "Stays untouched"));
        for (int i = 0; i < z.n; i++) text(rx + 28, y + 24 + 44 + 12 + 27 + i * 38, 0, 26, S_TEXT_W, z.z[i]);
        y += h + 24;
    }
    {   /* Speicher danach */
        long long weg[4] = { 0, 0, 0, 0 };
        for (int o = ORT_INTERN; o <= ORT_ERW; o++) if (o == ORT_INTERN || KB.da[o]) weg[o] = komplett_bytes_wahl(o, NULL, NULL);   /* 1.1: mit der Wahl (auch App-Daten intern) */
        int mh = unten - 112 - 24 - y, sh = speicher_danach11(rx, y, rw, weg, false, mh);
        if (sh) speicher_danach11(rx, y, rw, weg, true, mh);
    }
    /* unten rechts: LÖSCHEN eintippen (gold) */
    {
        bool passt = eingabe_passt(), getippt = G.eingabe[0] != 0;
        int kh = 112, ky = unten - kh;
        const char *t1 = passt ? T("Bereit: △ drücken zum Bereinigen", "Ready: press △ to clean up") : getippt ? VERB(fa, T("Das ist nicht ", "That is not "), T("LÖSCHEN", "DELETE")) : T("LÖSCHEN eintippen", "Type DELETE");
        const char *t2 = passt ? T("eingetippt: ", "typed: ") : T("△ öffnet die Tastatur – erst dann wird bereinigt", "△ opens the keyboard – only then does it clean up");
        if (passt) t2 = VERB(fa, t2, G.eingabe);
        if (tastatur_offen) t2 = T("Tastatur ist offen …", "Keyboard is open …");
        halte_karte_entwurf(rx, ky, rw, kh, passt ? 1.f : 0.f, true, t1, t2);
    }
    fussknopf kn[3] = { { KN_X, T("Laufwerk an/aus", "Drive on/off"), false }, { KN_DREIECK, eingabe_passt() ? T("Bereinigen", "Clean up") : T("LÖSCHEN eintippen", "Type DELETE"), false },
                        { KN_O, T("Zurück", "Back"), false } };
    hinweis_ueber = unten - 112 - 16;
    fuss_neu(kn, 3);
}
/* aus der Hauptschleife, wenn eine neue Frage da ist: die Antworten der Seite "Alles bereinigen" geben */
/* Codex-Prüfung 347 (P2): endet die Automatik, muss die Frage sofort gezeichnet werden - sonst bliebe die Arbeitsseite stehen, während der
 * Kern auf eine unsichtbare Bestätigung wartet (die regelmäßige Aktualisierung greift bei einer Frage nicht) */
static void komplett_auto_aus(void) { KB.auto_an = false; neu_zeichnen(); }
static void komplett_auto(void)
{
    if (!KB.auto_an || G.beantwortet || G.art == D_KEINER) return;
    /* Codex-Prüfung 339 (P1): automatisch beantwortet wird nur die Frage, die DIREKT auf die zuletzt beantwortete folgt (Nummer + 1) - kommt
     * irgendetwas dazwischen, ist die Kette zu Ende und alles Weitere wird normal gezeigt. Die Zustimmung ist das eingetippte LÖSCHEN auf der
     * Seite "Alles bereinigen" (da_Chris86 15.11.2026: "USER muss LÖSCHEN EINGEBEN"); der Kern prüft das Wort selbst noch einmal. */
    pthread_mutex_lock(&G.m); int dnr = G.dlg_nr; pthread_mutex_unlock(&G.m);
    if (dnr == KB.auto_nr) return;
    if (dnr != KB.auto_nr + 1) { komplett_auto_aus(); return; }
    KB.auto_nr = dnr;
    if (G.art == D_WAHL && !G.bestaetigen) {
        pthread_mutex_lock(&G.m); const char *ti = a_kopie(fa, G.titel ? G.titel : ""); pthread_mutex_unlock(&G.m);
        if (!strcmp(ti, T("M.2-SSD", "M.2 SSD"))) { antworten(KB.auto_leeren[ORT_M2], false); return; }
        if (!strcmp(ti, T("Erweiterter Speicher (USB-Festplatte)", "Extended storage (USB drive)"))) { antworten(KB.auto_leeren[ORT_ERW], false); return; }
        komplett_auto_aus();   /* eine andere Frage: normal zeigen */
        return;
    }
    if (G.art == D_TEXT && G.bestaetigen) {
        /* 1.1 (Codex-Prüfung 345 P1): waren beim Eintippen noch nicht alle Größen gezählt, stand auf der Seite nur "mindestens ..." - dann die
         * Abschlussfrage des Kerns (mit der gezählten Größe) zeigen statt sie selbst zu beantworten */
        if (!KB.auto_voll) { komplett_auto_aus(); return; }
        /* Codex-Prüfung 346 (P1): Gegenprobe mit dem, was der Kern jetzt wirklich gewählt und gezählt hat (z. B. App-Daten, die nach dem
         * Nachschauen entstanden sind) - ist es mehr als auf der Seite stand (Rundung: 1 % + 16 MB), wird die Frage normal gezeigt */
        { long long ist = 0; bool voll = kern_gewaehlt_bytes(K, &ist);
          if (!voll || ist > KB.auto_gezeigt + KB.auto_gezeigt / 100 + 16LL * 1024 * 1024) {
              ui_log(NULL, TP("Alles bereinigen: es wird mehr gelöscht als angezeigt – bitte die Frage lesen.", "Clean up everything: more will be deleted than shown – please read the question."));
              komplett_auto_aus(); return; } }
        pthread_mutex_lock(&G.m); snprintf(G.eingabe, sizeof G.eingabe, "%s", KB.wort); pthread_mutex_unlock(&G.m);
        komplett_auto_aus();
        antworten(false, true);
        return;
    }
    if (G.art != D_KEINER) komplett_auto_aus();
}

/* NEU 1.1: Testversion "nur lesen" - Statuszeile und Protokoll sagen das statt "SIMULATION" */
static void sim_hinweis_setzen(void)
{
#ifdef NUR_LESEN
    A.sim_hinweis = T("TEST: NUR LESEN – es wird nichts verändert.", "TEST: READ ONLY – nothing is changed.");
#endif
}

