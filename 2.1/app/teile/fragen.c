/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Fragen und Fehler als eigene Seite.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.5, K5): Fragen und Fehler als eigene Seite
 * nach Entwurf 2 statt der alten Fenster (z. B. Übersicht der vollständigen Bereinigung, M.2 und erweiterter Speicher behalten/leeren,
 * Jailbreak-Warnung, ShadowMount, PS5 Cleanup selbst entfernen, Fehler). Oben Zeichen und Titel, in der Mitte der Text des Kerns in einer
 * Karte (↑↓ blättert), darunter die Knöpfe: links der sichere (○, hier startet die Seite), rechts der andere (rot) - wie auf der Seite
 * "Bestätigen". Eigene Entscheidung: die Seiten tauschen damit gegenüber dem alten Fenster die Seiten der Knöpfe (← sicher, → anders).
 * Im Text: "!!! … !!!" rot, Aufzählungen mit Punkt, Schlüsselwörter wie "BEHALTEN:" fett - grün, wenn sie zum sicheren Knopf gehören,
 * rot beim anderen. Die Fragen selbst stellt der Kern wie bisher (Mitschnitt und Nachbau unverändert). */
typedef struct { const char *t; int x, f, gr, h; uint32_t farbe; } fz_zeile;
/* NEU 1.9 (Vergleich Fernseher/Browser, Russisch: "остаётся" am Fernseher, "Остаётся" im Browser): den ersten Buchstaben groß schreiben wie
 * toUpperCase im Browser - ASCII, Latin-1, Latin Extended-A (Polnisch, Türkisch ...), Kyrillisch; Länge in Bytes bleibt gleich */
static void utf8_erster_gross(char *s)
{
    unsigned char *u = (unsigned char *)s;
    if (u[0] >= 'a' && u[0] <= 'z') { u[0] = (unsigned char)(u[0] - 'a' + 'A'); return; }
    if ((u[0] & 0xE0) != 0xC0 || (u[1] & 0xC0) != 0x80) return;
    unsigned cp = ((unsigned)(u[0] & 0x1F) << 6) | (u[1] & 0x3F), g = cp;
    if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) g = cp - 0x20;                                   /* à … þ */
    else if (cp >= 0x100 && cp <= 0x137 && cp != 0x131) g = (cp & 1) ? cp - 1 : cp;              /* ā ą ć č ę ğ ... (ı bleibt) */
    else if (cp >= 0x139 && cp <= 0x148) g = (cp & 1) ? cp : cp - 1;                              /* ĺ ľ ł ń ň */
    else if (cp >= 0x14A && cp <= 0x177) g = (cp & 1) ? cp - 1 : cp;                              /* ŋ ō ő œ ś ş š ū ű ... */
    else if (cp >= 0x179 && cp <= 0x17E) g = (cp & 1) ? cp : cp - 1;                              /* ź ż ž */
    else if (cp >= 0x430 && cp <= 0x44F) g = cp - 0x20;                                           /* а … я */
    else if (cp >= 0x450 && cp <= 0x45F) g = cp - 0x50;                                           /* ѐ … џ (ё) */
    if (g == cp) return;
    u[0] = (unsigned char)(0xC0 | (g >> 6)); u[1] = (unsigned char)(0x80 | (g & 0x3F));
}
/* NEU 1.9 (Sprachdurchlauf 22.12.2026): SIMULATION/TEST-Zeilen gelb - auch in den Übersetzungen (es/pt waren weiß); Wörter wie in sprachen/*.tsv */
static const char *const SIM_WORT[] = { "SIMULATION", "SIMULACIÓN", "SIMULAÇÃO", "SIMULAZIONE", "SYMULACJA", "СИМУЛЯЦИЯ", "SİMÜLASYON", "محاكاة" };
static const char *const TEST_WORT[] = { "TEST:", "TEST :", "PRUEBA:", "TESTE:", "ТЕСТ:", "اختبار:" };
static bool sim_anfang(const char *s)
{
    for (size_t i = 0; i < sizeof SIM_WORT / sizeof *SIM_WORT; i++) if (txt_beginnt(s, SIM_WORT[i])) return true;
    for (size_t i = 0; i < sizeof TEST_WORT / sizeof *TEST_WORT; i++) if (txt_beginnt(s, TEST_WORT[i])) return true;
    return false;
}
static bool sim_drin(const char *s) { for (size_t i = 0; i < sizeof SIM_WORT / sizeof *SIM_WORT; i++) if (strstr(s, SIM_WORT[i])) return true; return false; }
static int frage_zeilen(fz_zeile *out, int max, const char *text, int breite, const char *sicher, const char *gef)
{
    int n = 0;
    const char *gs = a_gross(fa, sicher ? sicher : ""), *gg = a_gross(fa, gef ? gef : "");
    sliste q = r_split(fa, text ? text : "", "\n");
    for (int i = 0; i < q.n && n < max; i++) {
        const char *s = q.e[i];
        int ein = 0; while (s[ein] == ' ') ein++;
        const char *rest = s + ein;
        if (!rest[0]) { if (n > 0 && out[n - 1].h != 18) out[n++] = (fz_zeile){ "", 0, 0, 26, 18, 0 }; continue; }   /* Absatz */
        if (n == 0 && ein == 0) {   /* NEU 1.4 (da_Chris86 25.11.2026: Schrift einheitlich wie in den Optionen): die Frage oben fett und weiß */
            size_t l = strlen(rest);
            if (l > 1 && rest[l - 1] == '?') {
                zeilen zf = umbrechen(3, 30, rest, breite);
                for (int j = 0; j < zf.n && n < max; j++) out[n++] = (fz_zeile){ zf.z[j], 0, 3, 30, 42, S_TEXT_W };
                continue;
            }
        }
        uint32_t farbe = N_TEXT2; int f = 0, x = ein > 0 ? 28 : 0;
        if (strstr(rest, "!!!")) { rest = r_r(fa, r_r(fa, rest, "^!!!\\s*", ""), "\\s*!!!$", ""); farbe = N_ROT; f = 1; }
        else if (sim_anfang(rest)) { farbe = N_GELB; f = 1; }
        bool punkt = false;
        if (txt_beginnt(rest, "- ")) { rest = rest + 2; punkt = true; x = ein > 3 ? 56 : 28; }
        htreffer kw = h_mt(fa, rest, "(?-i)^([A-ZÄÖÜ0-9][A-ZÄÖÜ0-9 +/.-]{2,40}):\\s+(.+)$");
        if (kw.ok && !punkt && farbe == N_TEXT2) {   /* "BEHALTEN: …" - fett, farbig nach dem passenden Knopf */
            const char *w = kw.gr[1];
            uint32_t kf = strstr(gs, w) ? N_GRUEN : strstr(gg, w) ? N_ROT : N_TEXT;
            if (n < max) out[n++] = (fz_zeile){ w, x, 1, 24, 34, kf };
            rest = kw.gr[2];
            { char *g = a_kopie(fa, rest); utf8_erster_gross(g); rest = g; }   /* steht jetzt am Zeilenanfang (1.9: auch ё, à, ł ... wie im Browser) */
        }
        zeilen z = umbrechen(f, 26, rest, breite - x - (punkt ? 30 : 0));
        for (int j = 0; j < z.n && n < max; j++) {
            if (punkt && j == 0 && n < max) out[n] = (fz_zeile){ VERB(fa, "•  ", z.z[j]), x, f, 26, 36, farbe };
            else out[n] = (fz_zeile){ z.z[j], x + (punkt ? 30 : 0), f, 26, 36, farbe };
            n++;
        }
    }
    while (n > 0 && out[n - 1].h == 18) n--;
    return n;
}
static void schirm_frage(void)
{
    hintergrund11();
    /* NEU 1.1 (PS5-Test da_Chris86 17.11.2026): über einer Frage stand "Noch einmal prüfen" (die Überschrift der Bestätigungsseite) - auch
     * bei "PS5 Cleanup jetzt auch entfernen?" nach dem Löschen. Fragen haben eine eigene, neutrale Überschrift. */
    bool si_auf = auftrag_jetzt == AUF_SICHERN || auftrag_jetzt == AUF_ZURUECK || auftrag_jetzt == AUF_SI_WEG;   /* NEU 1.9; Sicherung löschen ohne Lösch-Schritte (Konsolentest 20.12.) */
    if (auftrag_jetzt != AUF_SUCHEN) seite11_titel = auftrag_jetzt == AUF_DEINST ? T("Deinstallieren", "Uninstall") : si_auf ? T("Sichern & Wiederherstellen", "Back up & restore") : T("Rückfrage", "Question");
    kopf_neu(auftrag_jetzt == AUF_DEINST || si_auf ? 0 : auftrag_jetzt == AUF_SUCHEN ? 1 : 3, NULL);   /* 1.4: Deinstallieren ohne Schritte */
    bilder_neu = 0;
    pthread_mutex_lock(&G.m);
    dialogart art = G.art;
    const char *titel = a_kopie(fa, G.titel ? G.titel : ""), *txt = a_kopie(fa, G.text ? G.text : ""), *si = a_kopie(fa, G.sicher ? G.sicher : ""), *ge = a_kopie(fa, G.gef ? G.gef : "");
    pthread_mutex_unlock(&G.m);
    bool einzeln = art == D_FEHLER, info = einzeln && G.info, info_ok = info && G.info_ok;   /* NEU 1.9: Meldung mit nur "OK" (ui_meldung) */
    bool fehler = einzeln && !info;
    if (fehler && !strcmp(titel, "PS5 Cleanup")) {
        const char *v = T("Es ist ein Fehler aufgetreten:\n", "An error occurred:\n");
        titel = T("Es ist ein Fehler aufgetreten", "An error occurred");
        if (txt_beginnt(txt, v)) txt += strlen(v);
    }
    bool warnung = fehler || (info && !info_ok) || strstr(txt, "!!!") || txt_beginnt(txt, T("ACHTUNG", "WARNING"));
    /* 1.1 (Stil des Entwurfs): Symbol im Kreis, Überschrift, Text in einer Glaskarte, Knöpfe als Karten */
    uint32_t sf = fehler ? N_ROT : warnung ? S_GOLD : S_TUERKIS;
    int y0 = R11_O + 50 + 24;
    leuchten(R11_X, y0, 76, 76, 38, 24, sf, .3f); kreis(R11_X + 38, y0 + 38, 38, farbmisch(sf, S_HG, .18f)); ring(R11_X + 38, y0 + 38, 37, 2, sf);
    symbol(warnung ? SYM_WARNUNG : SYM_INFO, R11_X + 38 - 19, y0 + 38 - 19, 38, sf);
    text_passend(R11_X + 76 + 28, y0 + 38 + 18, 3, 48, 32, S_TEXT_W, titel, BREITE - 2 * R11_X - 104);
    /* der Text in einer Karte - ↑↓ blättert */
    int kx = R11_X, ky = y0 + 76 + 28, kw = BREITE - 2 * R11_X, kh = 500, pad = 36;
    fz_zeile *z = a_hole(fa, sizeof(fz_zeile) * 600);
    int n = frage_zeilen(z, 600, txt, kw - 2 * pad - 24, si, ge), ges = 0;
    for (int i = 0; i < n; i++) ges += z[i].h;
    /* NEU 1.4 (da_Chris86 25.11.2026: oben Text, darunter ein halb leerer Kasten): die Karte nur so hoch wie der Text, ruhig wie die Optionen */
    if (ges + 2 * pad < kh) { kh = ges + 2 * pad; if (kh < 200) kh = 200; }
    int sichtbar = kh - 2 * pad + 10;
    karte11_ruhig(kx, ky, kw, kh, 20);
    int max_start = n; { int h = 0; while (max_start > 0 && h + z[max_start - 1].h <= sichtbar) h += z[--max_start].h; }
    if (dlg_scroll > max_start) dlg_scroll = max_start;
    if (dlg_scroll < 0) dlg_scroll = 0;
    clip_y0 = ky + 6; clip_y1 = ky + kh - 6;
    int yy = ky + pad + 22;
    for (int i = dlg_scroll; i < n && yy - 28 < ky + kh; i++) { if (z[i].t[0]) text(kx + pad + z[i].x, yy, z[i].f, z[i].gr, z[i].farbe, z[i].t); yy += z[i].h; }
    clip_y0 = 0; clip_y1 = 1 << 30;
    bool mehr = ges > sichtbar;
    if (mehr) {
        int bh = kh - 48, sh = bh * sichtbar / ges, sy = ky + 24 + (max_start > 0 ? (bh - sh) * dlg_scroll / max_start : 0);
        rund(kx + kw - 20, ky + 24, 6, bh, 3, farbmisch(N_LINIE, N_KARTE, .5f)); rund(kx + kw - 20, sy, 6, sh, 3, N_GRAU2);
        if (dlg_scroll < max_start) { symbol(SYM_RUNTER, kx + kw / 2 - 14, ky + kh - 34, 28, S_GRAU2); }
    }
    /* Knöpfe */
    int byy = ky + kh + 32, bh = 92;
    if (einzeln) knopf_breit((BREITE - 520) / 2, byy, 520, bh, true, true, KN_X, "OK");
    else {
        int bw = (kw - 24) / 2;
        bool fs = dlg_fokus == 0, fg = dlg_fokus == 1;
        knopf_breit(kx, byy, bw, bh, fs, fs, KN_O, si);
        /* der andere Knopf: rötlich (Entwurf: Warnfarbe), im Fokus deutlich */
        int xg = kx + bw + 24;
        if (A.wahl_neutral) knopf_breit(xg, byy, bw, bh, fg, fg, KN_X, ge);   /* NEU 1.9: zwei gleichwertige Wege (Sichern) - wie der erste Knopf */
        else {
            if (fg) { leuchten(xg, byy, bw, bh, 14, 20, N_ROT, .4f); flaeche f = { false, V2(160, 0xC8423E, .75f, 0x6E1E1C, .8f), 0xFF8A85, 1, 1, 2, .2f, 0xFFC4C0 }; flaeche_zeichnen(xg, byy, bw, bh, 14, &f); }
            else { flaeche f = { false, V2(160, 0x5A1E1C, .5f, 0x2A0D0D, .55f), N_ROT, .6f, .6f, 1, 0, 0 }; flaeche_zeichnen(xg, byy, bw, bh, 14, &f); }
            int tg = 28; while (tg > 20 && textbreite(3, tg, ge) > bw - 42 - 56) tg--;   /* Prüfung 790 P3-4: mittig auch in kleinerer Schrift */
            int tw = textbreite(3, tg, ge), gx = xg + (bw - (42 + 16 + tw)) / 2; if (gx < xg + 20) gx = xg + 20;
            knopf11(KN_X, gx, byy + bh / 2, S_TEXT_W); text_passend(gx + 42 + 16, gl11(byy, bh, tg), 3, tg, 20, S_TEXT_W, ge, bw - 42 - 56);
        }
    }
    fussknopf kn[5]; int nk = 0;
    if (einzeln) kn[nk++] = (fussknopf){ KN_X, "OK", false };   /* 1.9: auch bei einer Meldung nur OK */
    else {
        kn[nk++] = (fussknopf){ KN_LINKSRECHTS, T("Knopf wählen", "Choose button"), false };
        kn[nk++] = (fussknopf){ KN_X, T("drücken", "Press"), false };
        kn[nk++] = (fussknopf){ KN_O, si[0] ? kuerzen_still(1, 22, si, 460) : T("Abbrechen", "Cancel"), false };   /* 1.4: statt "sicherer Knopf" der Name des Knopfs */
    }
    if (mehr) kn[nk++] = (fussknopf){ KN_HOCHRUNTER, T("weiterlesen", "Read more"), false };
    kn[nk++] = (fussknopf){ KN_OPT, T("Protokoll", "Log"), true };
    hinweis_ueber = byy - 16;
    fuss_neu(kn, nk);
}

/* Fragen (FrageWahl / FrageText / FertigFenster / Meldung) */
static void schirm_dialog(void)
{
    abdunkeln();
    pthread_mutex_lock(&G.m);
    dialogart art = G.art;
    int w = 1500, x = (BREITE - w) / 2, y = 60, h = HOEHE - 120;
    karte(x, y, w, h, art == D_WAHL || art == D_TEXT ? F_BLAU : F_RAND, F_KARTE);
    text(x + 40, y + 60, 1, 30, F_TEXT, G.titel);
    rechteck(x + 2, y + 84, w - 4, 2, F_RAND);
    /* Text mit Bildlauf. Bei der Texteingabe steht die Aufforderung (letzter Absatz, z.B.
     * "Zum Bestätigen LÖSCHEN eintippen ...") immer sichtbar direkt über dem Feld. */
    const char *haupt = G.text, *aufforderung = NULL;
    if (art == D_TEXT) { const char *l = NULL, *q = G.text; while ((q = strstr(q, "\n\n"))) { l = q; q += 2; } if (l) { haupt = a_kopie_n(fa, G.text, (size_t)(l - G.text)); aufforderung = l + 2; } }
    zeilen za = umbrechen(1, 24, aufforderung ? aufforderung : "", w - 80);
    int ty = y + 130, th = h - 260 - (art == D_TEXT ? 100 + (aufforderung ? za.n * 31 + 10 : 0) : 0);
    zeilen z = umbrechen(0, 24, haupt, w - 80);
    int zh = 31, max = th / zh;
    if (dlg_scroll > z.n - max) dlg_scroll = z.n - max;
    if (dlg_scroll < 0) dlg_scroll = 0;
    for (int i = dlg_scroll; i < z.n && i < dlg_scroll + max; i++) {
        const char *s = z.z[i];
        uint32_t fb = (strstr(s, "!!!") || sim_drin(s)) ? (sim_drin(s) ? F_GELB : F_ROT_TEXT) : F_TEXT;   /* 1.0.6: Warnungen rot (da_Chris86 28.10.2026) */
        text(x + 40, ty + (i - dlg_scroll) * zh, 0, 24, fb, s);
    }
    if (z.n > max) {
        int bh = th * max / z.n, by = ty - 24 + (th - bh) * dlg_scroll / (z.n - max);
        rechteck(x + w - 16, by, 6, bh, F_GRAU);
        const char *wl = T("↑↓ weiterlesen", "↑↓ read more");
        text(x + w - 40 - textbreite(0, 19, wl), y + 60, 0, 19, F_GRAU, wl);
    }
    int ky = y + h - 100;
    if (art == D_WAHL) {
        int bs = textbreite(1, 24, G.sicher) + 80, bg = textbreite(1, 24, G.gef) + 80;
        int xs = x + w - 40 - bs, xg = xs - 24 - bg;
        karte(xg, ky, bg, 70, dlg_fokus == 1 ? 0xFFFFFF : F_ROT_RAND, F_ROT);
        text(xg + 40, ky + 45, 1, 24, 0xFFFFFF, G.gef);
        karte(xs, ky, bs, 70, dlg_fokus == 0 ? 0xFFFFFF : F_BLAU_HELL, F_BLAU);
        text(xs + 40, ky + 45, 1, 24, 0xFFFFFF, G.sicher);
        text(x + 40, ky + 45, 0, 19, F_GRAU, T("←→ Knopf wählen  ·  ✕ drücken  ·  ○ = sicherer Knopf  ·  Options: Protokoll", "←→ choose button  ·  ✕ press  ·  ○ = safe button  ·  Options: log"));
    } else if (art == D_TEXT) {
        int fy = ky - 100;
        for (int i = 0; i < za.n; i++) text(x + 40, fy - 20 - (za.n - 1 - i) * 31, 1, 24, F_GELB, za.z[i]);
        karte(x + 40, fy, w - 80, 70, dlg_fokus == 0 ? 0xFFFFFF : F_RAND, F_HG);
        text(x + 64, fy + 46, 1, 30, G.eingabe[0] ? F_GELB : F_GRAU, G.eingabe[0] ? G.eingabe : (tastatur_offen ? T("Tastatur ist offen …", "Keyboard is open ...") : T("✕ = Tastatur öffnen und eintippen", "✕ = open keyboard and type")));
        const char *ab = T("Abbrechen", "Cancel");
        int ba = textbreite(1, 24, ab) + 80, bo = textbreite(1, 24, "OK") + 100;
        int xo = x + w - 40 - bo, xa = xo - 24 - ba;
        karte(xa, ky, ba, 70, dlg_fokus == 1 ? 0xFFFFFF : F_RAND, F_KARTE2); text(xa + 40, ky + 45, 1, 24, 0xFFFFFF, ab);
        karte(xo, ky, bo, 70, dlg_fokus == 2 ? 0xFFFFFF : F_BLAU_HELL, F_BLAU); text(xo + 50, ky + 45, 1, 24, 0xFFFFFF, "OK");
        text(x + 40, ky + 45, 0, 19, F_GRAU, T("↑↓ Feld / Knöpfe  ·  ←→ Knopf  ·  ○ = Abbrechen", "↑↓ field / buttons  ·  ←→ button  ·  ○ = Cancel"));
    } else {
        karte(x + w - 240, ky, 200, 70, 0xFFFFFF, F_BLAU); text(x + w - 240 + 80, ky + 45, 1, 24, 0xFFFFFF, "✕ OK");
    }
    pthread_mutex_unlock(&G.m);
}

static char prot_meldung[300];   /* NEU 1.0.7: Ergebnis von □ (auf den USB-Stick) */
static void schirm_protokoll(void)
{
    abdunkeln();
    karte(60, 40, BREITE - 120, HOEHE - 80, F_BLAU, F_KARTE);
    text(100, 100, 1, 30, F_TEXT, T("Protokoll", "Log"));
    {   /* NEU 1.0.7: wo das Protokoll liegt */
        pthread_mutex_lock(&G.m);
        const char *wo = prot_stick_f ? VERB(fa, T("Gespeichert auf dem USB-Laufwerk: ", "Saved on the USB drive: "), prot_stick_pfad)
                       : prot_f ? VERB(fa, T("Gespeichert auf der PS5: ", "Saved on the PS5: "), prot_intern_pfad, T("  ·  □ = zusätzlich auf das USB-Laufwerk", "  ·  □ = also save to the USB drive"))
#ifdef KERN_LOESCHEN
                       : T("Nur hier in der Ansicht  ·  □ = auf das USB-Laufwerk speichern", "Only in this view  ·  □ = save to the USB drive");
#else
                       : T("Nur hier in der Ansicht – die Testfassung speichert nichts", "Only in this view – the test version saves nothing");   /* Prüfung p8, Befund 4 */
#endif
        pthread_mutex_unlock(&G.m);
        text(330, 100, 0, 20, prot_meldung[0] ? F_GELB : F_GRAU, prot_meldung[0] ? prot_meldung : wo);
    }
    pthread_mutex_lock(&G.m);
    sliste l = {0}; for (int i = 0; i < G.log_n; i++) sl_add(fa, &l, a_kopie(fa, G.log[i]));
    pthread_mutex_unlock(&G.m);
    /* NEU 1.0.7 (da_Chris86 03.11.2026): rechts die freiwillige Rückmeldung (QR-Code) - das Protokoll rückt dafür zusammen */
    const int qr_w = 540;
    int lb = rueckmeldung_kasten(BREITE - 100 - qr_w, 140, qr_w, HOEHE - 140 - 110) > 0 ? BREITE - 220 - qr_w - 30 : BREITE - 220;
    zeilen z = umbrechen(0, 20, sl_join(fa, &l, "\n"), lb);
    int max = (HOEHE - 260) / 25;
    if (prot_scroll > z.n - max) prot_scroll = z.n - max;
    if (prot_scroll < 0) prot_scroll = 0;
    for (int i = prot_scroll; i < z.n && i < prot_scroll + max; i++) text(100, 150 + (i - prot_scroll) * 25, 0, 20, F_TEXT, z.z[i]);
#ifdef KERN_LOESCHEN
    text(100, HOEHE - 70, 0, 20, F_GRAU, T("↑↓ blättern  ·  L1/R1 seitenweise  ·  □ auf USB-Laufwerk speichern  ·  ○ oder Options: schließen", "↑↓ scroll  ·  L1/R1 page  ·  □ save to USB drive  ·  ○ or Options: close"));
#else
    text(100, HOEHE - 70, 0, 20, F_GRAU, T("↑↓ blättern  ·  L1/R1 seitenweise  ·  ○ oder Options: schließen", "↑↓ scroll  ·  L1/R1 page  ·  ○ or Options: close"));
#endif
}

/* NEU 1.0.7 (da_Chris86 02.11.2026 15:44-15:56): keine Datenbank-Sicherung und kein USB-Stick als Bedingung mehr ("Wir speichern
 * auf dem USB-Stick nur das Protokoll. Fertig."). Direkt vor dem ersten Löschen beginnt nur das Protokoll als Datei: mit USB-Stick
 * dort, sonst im Ordner /data/PS5-Cleanup-Logs (da_Chris86 16:57: jeder Lauf eine eigene Datei mit Datum, bleibt nach der
 * Selbstentfernung). Klappt beides nicht,
 * wird trotzdem gelöscht - das Protokoll steht dann in der Ansicht (Options). Läuft im Arbeitsfaden. Test/Simulation schreiben nichts. */
static bool protokoll_beginnen(void *c);
#ifdef KERN_LOESCHEN
/* NEU 1.0.10 (da_Chris86 14.11.2026 08:25, pbc-engine2.elf legte /data/pbc-backup-center nach jedem Löschen neu an): vor dem Löschen die
 * nachgeladenen Programme im Hintergrund beenden - jedes steht mit Namen im Protokoll. */
/* NEU 1.8 (Arbeitsplan Punkt 2): ein gewähltes Spiel / eine gewählte App, die gerade läuft, schließen - sonst "Device busy" beim Löschen.
 * PS5-Test 13.12.2026: der Kern ruft es schon vor ps4mount (vor_anhalten) - einmal je Löschlauf */
static bool titel_schon = false;   /* vor_anhalten hat es in diesem Lauf schon getan */
/* NEU 2.0 (GTA VI, 28.12.2026): das Schließen kann rund 50 s dauern - so lange steht da, worauf gewartet wird */
static volatile bool titel_wartet;   /* laeuft.c arbeit_still: so lange die Arbeitsseite zeigen, auch beim Zurückholen */
static char tw_id[12], tw_name[240];   /* Prüfung 769 P3-6: Name einmal je Spiel holen, nicht jede Sekunde */
static void titel_warte_zeigen(const char *id, int sek)
{
    char t[400];
    if (strcmp(tw_id, id)) { arena *ta = arena_neu(); snprintf(tw_name, sizeof tw_name, "%s", kern_titel_name(K, ta, id)); snprintf(tw_id, sizeof tw_id, "%s", id); arena_frei(ta); }
    snprintf(t, sizeof t, T("Schließe %s … %d s – manche Spiele brauchen bis zu einer Minute", "Closing %s ... %d s – some games take up to a minute"), tw_name, sek);
    titel_wartet = true;
    ui_stand(NULL, t, ABLAUF_UNBESTIMMT);
}
static int titel_schliessen_x(const char *nur)   /* nur = NULL: alle gewählten Einträge, sonst genau diese Kennungen (Zurückholen); Rückgabe: wie viele zu sind */
{
    {
        /* NEU 2.0 (28.12.2026): auch die Spiele gewählter Spielstände und Trophäen (kern_titel_sammeln); die Liste ist nicht mehr auf rund 100
         * Kennungen begrenzt - bei mehr gewählten Kacheln blieb ein offenes Spiel dahinter ungeschlossen */
        char tb[600]; arena *ta = arena_neu(); sliste ids = {0};
        if (nur) ids = r_split(ta, nur, ",");
        else for (int i = 0; i < K->Funde.n; i++) { const eintrag *f = K->Funde.e[i]; if (f->Wahl) kern_titel_sammeln(K, ta, f, &ids); }
        tw_id[0] = 0;
        int tn = ids.n ? plattform_titel_beenden(sl_join(ta, &ids, ","), titel_warte_zeigen, tb, sizeof tb) : 0;
        titel_wartet = false;
        if (tn == -1) ui_log(NULL, TP("Ob ein gewähltes Spiel gerade läuft, ließ sich nicht feststellen – laufende werden nicht beendet.",
                                      "Whether a selected game is running could not be determined – running ones are not closed."));
        for (char *z = tn >= 0 ? tb : (char *)""; *z; ) {
            char *e = strchr(z, '\n'); if (e) *e = 0;
            char id[12] = ""; int st = -1, sek = 0; unsigned code = 0;
            if (sscanf(z, "%11s %d 0x%x %d", id, &st, &code, &sek) >= 3) {
                const char *nm = kern_titel_name(K, ta, id);
                char t[400];
                if (st == 0 && sek >= 5) snprintf(t, sizeof t, TP("War noch offen und wurde vorher geschlossen: %s (%s) – dauerte %d s", "Was still open and was closed first: %s (%s) – took %d s"), nm, id, sek);
                else if (st == 0) snprintf(t, sizeof t, TP("War noch offen und wurde vorher geschlossen: %s (%s)", "Was still open and was closed first: %s (%s)"), nm, id);
                else if (st == 2) snprintf(t, sizeof t, TP("Ließ sich nicht schließen, läuft noch: %s (%s) – bitte das Spiel selbst schließen", "Could not be closed, still running: %s (%s) – please close the game yourself"), nm, id);
                else snprintf(t, sizeof t, TP("Ließ sich nicht beenden: %s (%s, Code 0x%08X) – falls das Löschen scheitert, das Spiel selbst schließen", "Could not be closed: %s (%s, code 0x%08X) – if deleting fails, close the game yourself"), nm, id, code);
                ui_log(NULL, t);
            }
            if (!e) break;
            z = e + 1;
        }
        arena_frei(ta);
        return tn > 0 ? tn : 0;
    }
}
static void titel_schliessen(void) { titel_schliessen_x(NULL); }
static int titel_zu_liste(const char *liste) { return liste && liste[0] ? titel_schliessen_x(liste) : 0; }   /* NEU 2.0 (28.12.2026): Zurückholen (K->titel_zu) */
static void titel_vorher(void) { if (titel_schon) return; titel_schliessen(); titel_schon = true; }   /* NEU 2.0 (#3200): der Kern ruft es vor ShadowMount UND vor ps4mount */
static void programm_warte_zeigen(const char *name, int sek)   /* NEU 2.1 (F-132) */
{
    char t[400]; snprintf(t, sizeof t, T("Warte, bis %s beendet ist … %d s", "Waiting until %s has closed ... %d s"), name, sek);
    ui_stand(NULL, t, ABLAUF_UNBESTIMMT);
}
static int programme_schliessen(void)
{
    static char b[8192];
    if (!spiele_sichtbar_abwarten()) { verdeckt_melden(0); return NACH_ANHALTEN_ENDE; }   /* NEU 2.1 (F-126): PS4Mount nie mitten im Eintragen beenden - die Spiele blieben sonst bis zum Neustart ausgeblendet */
    char auch[160]; snprintf(auch, sizeof auch, "%s", kern_laufende_gewaehlt(K));
    plattform_schliessen_auch(auch);
    if (!titel_schon) titel_schliessen();
    titel_schon = false;
    int n = plattform_fremde_schliessen(b, sizeof b, programm_warte_zeigen);
    if (n == -2) return 0;                                  /* hier nicht vorhanden (PC) */
    ui_log(NULL, TP("Schließe Programme im Hintergrund (sonst legen sie ihre Ordner sofort wieder an) ...", "Closing background programs (otherwise they recreate their folders right away) ..."));
    /* NEU 1.1 (Claude 15.11.2026, da_Chris86 07:09 "nach dem Löschen wird ohnehin der Neustart empfohlen"): ein Teil des Jailbreaks ist zum
     * Löschen gewählt und wird darum mit beendet */
    /* 1.3 (da_Chris86 22.11.2026: "der Jailbreak wird ja nicht beendet, es ist nur ein Tool für den Jailbreak"): das Werkzeug beim Namen nennen */
    if (kern_jailbreak_in(auch)) {
        char jb[96] = ""; size_t jl = 0;
        for (const char *z = auch; *z; ) {
            const char *e = strchr(z, ','); size_t l = e ? (size_t)(e - z) : strlen(z);
            char t[32]; snprintf(t, sizeof t, "%.*s,", (int)(l < 24 ? l : 24), z);
            if (l && kern_jailbreak_in(t) && jl + l + 3 < sizeof jb) jl += (size_t)snprintf(jb + jl, sizeof jb - jl, "%s%.*s", jl ? ", " : "", (int)l, z);
            if (!e) break;
            z = e + 1;
        }
        char h[300];
        snprintf(h, sizeof h, T("  Hinweis: Ein Jailbreak-Werkzeug ist zum Löschen gewählt (%s) und wird beendet – was es bereitstellt, fehlt bis zum nächsten Neustart.",
                                "  Note: a jailbreak tool is selected for deletion (%s) and is closed – what it provides is missing until the next restart."), jb);
        ui_log(NULL, h);
    }
    if (n == -1) { ui_log(NULL, TP("  Laufende Programme nicht feststellbar – es wurde keines geschlossen.", "  Running programs could not be determined – none was closed.")); return 0; }
    if (!b[0]) { ui_log(NULL, TP("  Es läuft kein nachgeladenes Programm.", "  No loaded program is running.")); kern_geist_hinterlassen(true); return 0; }
    bool sauber = true;   /* NEU 1.0.10 (14.11.2026 14:28): jedes aufgeführte Programm wirklich beendet - dann gehört eine übrige Einbindung keinem mehr */
    for (char *z = b; *z; ) {
        char *e = strchr(z, '\n'); if (e) *e = 0;
        int zu = -1, fe = 0, ab = 0; char t[600];   /* Prüfung 719: 200 schnitt Russisch/Arabisch ab */
        if (sscanf(z, "%d %d %n", &zu, &fe, &ab) >= 2 && ab > 0) {
            const char *nm = z + ab;
            if (zu != 0) sauber = false;
            if (zu == 0) snprintf(t, sizeof t, T("  geschlossen   %s", "  closed   %s"), nm);
            else if (zu == 1) snprintf(t, sizeof t, T("  nicht geschlossen   %s (Fehler %d)", "  not closed   %s (error %d)"), nm, fe);
            else if (zu == 2) snprintf(t, sizeof t, T("  läuft noch   %s – nach einem Neustart der PS5 ist es beendet", "  still running   %s – it ends when the PS5 restarts"), nm);
            else if (zu == 4) snprintf(t, sizeof t, "%s", T("  weitere Programme nicht geprüft (die Liste ist zu lang)", "  further programs not checked (the list is too long)"));
            else if (zu == 5) snprintf(t, sizeof t, T("  nicht beendet   %s (ohne eigenen Namen – PS4Mount läuft noch oder PS5 Cleanup erkennt seinen eigenen Hintergrundteil nicht sicher)", "  not closed   %s (no name of its own – PS4Mount is still running or PS5 Cleanup cannot identify its own background part)"), nm);
            else snprintf(t, sizeof t, T("  nicht angefasst   %s (ohne eigenen Namen – startet vielleicht gerade erst)", "  not touched   %s (no name of its own – may just be starting)"), nm);
            ui_log(NULL, t);
        }
        if (!e) break;
        z = e + 1;
    }
    kern_geist_hinterlassen(sauber);
    return n;
}
#endif
static bool vor_dem_loeschen(void *c)
{
    fundliste_beim_loeschen = true;    /* Codex-Prüfung 596: die Liste steht fest, die Fundliste darf ins Protokoll */
    bool ok = protokoll_beginnen(c);
    if (ok && !spiele_sichtbar_abwarten()) { verdeckt_melden(0); ok = false; }   /* NEU 2.1 (F-126, Prüfung 814 P2-2): zwischen Start und Abschlussfrage kann viel Zeit liegen */
    if (ok) fundliste_merken();        /* NEU 2.1 (F-124): für die Rückmeldung auf der Ergebnisseite */
    fundliste_beim_loeschen = false;
    neustart_pflicht = ok && !K->simulation && K->KOMPLETT_LAUF;
#ifdef KERN_LOESCHEN
    /* da_Chris86 14.11.2026 11:00: nicht mehr hier, sondern im Löschlauf nach dem Anhalten von ShadowMount und ps4mount (kern_loeschen.c) */
    K->nach_anhalten = (ok && !K->simulation && plattform_fremde_schliessen(NULL, 0, NULL) != -2) ? programme_schliessen : NULL;
    titel_schon = false;
    K->vor_anhalten = K->nach_anhalten ? titel_vorher : NULL;   /* NEU 1.8 (PS5-Test 13.12.2026) */
#endif
    return ok;
}
#ifdef KERN_LOESCHEN
/* NEU 1.6 (Codex 611, P1): ist die offene Protokoll-Datei noch da und beschreibbar? (unter G.m) - schreibt eine Trennzeile und prüft,
 * ob sie wirklich auf dem Datenträger ankommt (fflush + fsync), und dass unter dem Pfad noch genau diese Datei liegt */
static bool prot_noch_gut(FILE *f, const char *pfad)
{
    struct stat a, b;
    if (!f || !pfad || !pfad[0]) return false;
    int grund = ESTALE;   /* die offene Verbindung zeigt nicht mehr auf die Datei unter dem Pfad */
    if (!fstat(fileno(f), &a) && !lstat(pfad, &b) && S_ISREG(b.st_mode) && a.st_dev == b.st_dev && a.st_ino == b.st_ino) {
        errno = 0;
        prot_datei_zeile(f, time(NULL), "----");
        if (fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0) return true;
        grund = errno ? errno : EIO;
    }
    /* NEU 1.9 (Ruhemodus, prot_wieder.h): nach dem Aufwachen hängt der Stick neu - dieselbe Datei einmal neu öffnen und dort weiterschreiben,
     * statt eine neue anzulegen. Nur eine vorhandene normale Datei, nie einem Verweis folgen; fehlt sie (anderer Stick), wie bisher neu suchen. */
    if (prot_wieder_oeffnen(f, pfad) != 0) return false;
    if (fprintf(f, "\r\n%s%s)\r\n", PROT_VERMERK, strerror(grund)) < 0) return false;   /* Prüfung 674 P3-3: eigene Zeile */
    prot_datei_zeile(f, time(NULL), "----");
    return fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
}
#endif
static bool protokoll_beginnen(void *c)
{
    (void)c;
#ifndef KERN_LOESCHEN
    ui_log(NULL, plattform_stick_ordner() ? TP("SIMULATION: Hier begänne das Protokoll auf dem USB-Laufwerk.", "SIMULATION: the log would start on the USB drive here.")
                                          : TP("SIMULATION: Kein USB-Laufwerk – das Protokoll käme in den Ordner /data/PS5-Cleanup-Logs.", "SIMULATION: no USB drive – the log would go to the folder /data/PS5-Cleanup-Logs."));
    return true;
#else
    char wo[220];
    pthread_mutex_lock(&G.m);
    /* NEU 1.7 (Hänger 08.12.2026): reagiert das Laufwerk mit dem Protokoll nicht, wird nicht gelöscht (ohne gespeichertes Protokoll kein
     * Löschen) - aber die Oberfläche bleibt bedienbar und sagt, warum */
    bool io = prot_f || prot_stick_f;
    if (io && !pz_sperren()) {
        pthread_mutex_unlock(&G.m);
        ui_log(NULL, VERB(K->a, pz_haengt_text(), TP("es wird nichts gelöscht. Prüfe das USB-Laufwerk oder ziehe es ab und versuche es nochmal.", "nothing is deleted. Check the USB drive or unplug it and try again.")));
        return false;
    }
    /* NEU 1.6 (Codex 611, P1): eine schon offene Protokoll-Datei muss noch beschreibbar sein (z. B. USB-Stick inzwischen abgezogen) -
     * sonst wird sie geschlossen und neu gesucht (Stick, intern, M.2). Ohne gespeichertes Protokoll kein Löschen. */
    if (prot_stick_f && !prot_noch_gut(prot_stick_f, prot_stick_pfad)) { fclose(prot_stick_f); prot_stick_f = NULL; }
    if (prot_f && !prot_noch_gut(prot_f, prot_intern_pfad)) { fclose(prot_f); prot_f = NULL; }
    bool offen = prot_f || prot_stick_f, st_ = prot_stick_f != NULL; snprintf(wo, sizeof wo, "%s", st_ ? prot_stick_pfad : prot_intern_pfad);
    if (io) pz_frei();
    pthread_mutex_unlock(&G.m);
    if (offen) {                                 /* schon offen (zweites Löschen oder vorher □ in der Ansicht): weiter in dieselbe Datei */
        /* Codex 616 (P2): die Datei entsteht seit 1.6 schon beim Start, vor dem Nachschauen - die Fundliste (was gefunden, was angehakt ist)
         * kommt darum vor jedem Löschen hinzu. Codex 617 (P2): nur wenn sie nachweislich gespeichert ist (Speicher voll, Stick weg) - sonst
         * wird diese Datei geschlossen und wie beim ersten Mal neu gesucht; ohne gespeichertes Protokoll kein Löschen. */
        arena *fa2 = arena_neu(); sliste *fl = fundliste(fa2);
        pthread_mutex_lock(&G.m);
        if (!pz_sperren()) {                     /* NEU 1.7: Laufwerk hängt - nicht löschen, Oberfläche bleibt frei */
            pthread_mutex_unlock(&G.m); arena_frei(fa2);
            ui_log(NULL, VERB(K->a, pz_haengt_text(), TP("es wird nichts gelöscht. Prüfe das USB-Laufwerk oder ziehe es ab und versuche es nochmal.", "nothing is deleted. Check the USB drive or unplug it and try again.")));
            return false;
        }
        FILE **ff[2] = { &prot_stick_f, &prot_f };
        for (int q = 0; q < 2; q++) {
            FILE *f = *ff[q]; if (!f) continue;
            bool gut = true;
            if (fl && fl->n) {
                gut = fprintf(f, "\r\n") >= 0;
                for (int i = 0; gut && i < fl->n; i++) gut = fprintf(f, "%s\r\n", fl->e[i]) >= 0;
                gut = gut && fprintf(f, "\r\n") >= 0;
            }
            gut = gut && fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
            if (!gut) { fclose(f); *ff[q] = NULL; }
        }
        offen = prot_f || prot_stick_f; st_ = prot_stick_f != NULL; snprintf(wo, sizeof wo, "%s", st_ ? prot_stick_pfad : prot_intern_pfad);
        pz_frei();
        pthread_mutex_unlock(&G.m);
        arena_frei(fa2);
    }
    if (offen) {
        A.protokoll_datei = VERB(K->a, st_ ? T("auf dem USB-Laufwerk: ", "on the USB drive: ") : !strncmp(wo, "/mnt/ext1/", 10) ? T("auf der M.2: ", "on the M.2: ") : T("auf der PS5: ", "on the PS5: "), wo);   /* Prüfung p8, Befund 6 */
        return true;
    }
    char m[300] = "";
    bool stick = plattform_stick_ordner() != NULL;
    if (stick && protokoll_auf_stick(m, sizeof m)) {
        ui_log(NULL, m);
        A.protokoll_datei = VERB(K->a, T("auf dem USB-Laufwerk: ", "on the USB drive: "), prot_stick_pfad);
        return true;
    }
    if (stick && m[0]) ui_log(NULL, m);          /* Prüfung p8, Befund 5: warum der Stick nicht ging */
    /* da_Chris86 02.11.2026 16:57/17:23: kein Stick, Stick voll oder nicht beschreibbar -> interne Platte (/data/PS5-Cleanup-Logs);
     * ist die voll oder nicht beschreibbar -> M.2 (/mnt/ext1/PS5-Cleanup-Logs). Jeder Lauf eine eigene Datei (Name wie auf dem
     * Stick). Neu anlegen oder gar nicht (O_EXCL), nie einem Verweis folgen (O_NOFOLLOW), immer hinten anhängen (O_APPEND, Codex). */
    for (int nr = 0; nr < 2; nr++) {
        zugriff_wechsel_sperren();   /* NEU 1.0.9: nie mitten in einem Besitzer-Wechsel anlegen (1.0.10: auch den Ordner nicht) */
        const char *po = plattform_protokoll_ordner(nr);
        if (!po) { zugriff_wechsel_frei(); continue; }
        char pi[200]; time_t j = time(NULL); struct tm tm; localtime_r(&j, &tm);
        snprintf(pi, sizeof pi, "%s/ps5cleanup_log_%04d-%02d-%02d_%02d%02d%02d.txt", po, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        int fd = open(pi, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
        { int e = errno; zugriff_wechsel_frei(); errno = e; }
        FILE *f = fd >= 0 ? fdopen(fd, "a") : NULL;
        if (!f) { int fe = errno; if (fd >= 0) close(fd); ui_log(NULL, VERB(K->a, TP("Protokoll-Datei nicht anlegbar: ", "Log file could not be created: "), pi, " (", strerror(fe), ")")); continue; }
        { arena *fa2 = arena_neu(); sliste *fl = fundliste(fa2);   /* NEU 1.5: vor G.m */
          pthread_mutex_lock(&G.m); prot_datei_kopf(f, fl);
          /* Codex 618 (P2): wie auf dem Stick - nur nachweislich gespeichert zählt; sonst nächster Ort (M.2) bzw. kein Löschen */
          bool gut = fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
          /* NEU 1.7: zuweisen nur unter prot_io_m (der Schreibfaden liest prot_f); hier ist keine Datei offen, der Puffer ist leer */
          if (gut && pz_sperren()) { prot_f = f; snprintf(prot_intern_pfad, sizeof prot_intern_pfad, "%s", pi); pz_frei(); }
          else if (gut) gut = false;
          pthread_mutex_unlock(&G.m);
          arena_frei(fa2);
          if (!gut) { int fe = errno; fclose(f); ui_log(NULL, VERB(K->a, TP("Protokoll-Datei nicht speicherbar: ", "Log file could not be saved: "), pi, " (", strerror(fe), ")")); continue; } }
        if (K) K->PROTOKOLL_JETZT = prot_intern_pfad;   /* NEU 03.11.2026: dieses Protokoll bleibt bei der vollständigen Bereinigung */
        plattform_protokoll_stick_setzen(pi);   /* der Hintergrundteil hängt bei der Selbstentfernung seine Zeilen an */
        A.protokoll_datei = VERB(K->a, nr == 0 ? T("auf der PS5: ", "on the PS5: ") : T("auf der M.2: ", "on the M.2: "), pi);
        ui_log(NULL, VERB(K->a, nr == 1 ? TP("Interne Platte voll oder nicht beschreibbar – das Protokoll wird auf der M.2 gespeichert: ", "Internal storage full or not writable – the log is saved on the M.2: ")
                              : stick ? TP("USB-Laufwerk voll oder nicht beschreibbar – das Protokoll wird auf der PS5 gespeichert: ", "USB drive full or not writable – the log is saved on the PS5: ")
                                      : TP("Kein USB-Laufwerk – das Protokoll wird auf der PS5 gespeichert: ", "No USB drive – the log is saved on the PS5: "), pi));
        return true;
    }
    /* NEU 1.6 (da_Chris86 06.12.2026 10:40: "Wenn wir keine Log erstellen können, löscht Cleanup auch nicht. Es muss nachweisbar sein."):
     * ohne gespeichertes Protokoll kein Löschen - ablauf.c loesche_jetzt meldet dann "Es wurde NICHTS gelöscht." */
    ui_log(NULL, TP("Das Protokoll ließ sich nirgends als Datei speichern (USB-Laufwerk, interne Platte, M.2). Ohne gespeichertes Protokoll löscht PS5 Cleanup nicht – bitte einen USB-Stick mit freiem Platz einstecken oder Platz schaffen und nochmal löschen.",
                   "The log could not be saved as a file anywhere (USB drive, internal storage, M.2). Without a saved log PS5 Cleanup does not delete – please plug in a USB stick with free space or free up space and delete again."));
    return false;
#endif
}
/* NEU 1.0.7 (da_Chris86 31.10.2026 19:28 / 02.11.2026): kurz vor der Selbstentfernung - wo das Protokoll bleibt (Stick oder /data).
 * Es wurde schon vor dem ersten Löschen begonnen; der Hintergrundteil hängt seine Schlusszeilen an. Läuft im Arbeitsfaden. */
static void vor_selbstweg_app(void *c)
{
    (void)c;
    if (K->simulation) {
        ui_log(NULL, plattform_stick_ordner() ? TP("SIMULATION: Das Protokoll bliebe auf dem USB-Laufwerk.", "SIMULATION: the log would stay on the USB drive.")
                                              : TP("SIMULATION: Das Protokoll bliebe im Ordner /data/PS5-Cleanup-Logs.", "SIMULATION: the log would stay in the folder /data/PS5-Cleanup-Logs."));
        return;
    }
    pthread_mutex_lock(&G.m);
    const char *wo = prot_stick_f ? VERB(K->a, prot_stick_pfad) : prot_f ? VERB(K->a, prot_intern_pfad) : NULL;
    pthread_mutex_unlock(&G.m);
    ui_log(NULL, wo ? VERB(K->a, TP("Das Protokoll bleibt erhalten: ", "The log is kept: "), wo)
                    : TP("Das Protokoll ließ sich nicht als Datei speichern – es steht nur in der Ansicht.", "The log could not be saved as a file – it is only in the log view."));
}

