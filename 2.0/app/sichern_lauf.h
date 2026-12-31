/* PS5 Cleanup - Seite "Wird gesichert" / "Wird zurückgeholt" (NEU 1.9, 19.12.2026)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * da_Chris86 19.12.2026 19:45-19:49 (Konsolentest .102): beim Sichern stand die Seite "Löschen läuft" mit "Noch einmal prüfen", den Schritten
 * Prüfen/Auswählen/Löschen, TESTMODUS und Protokollzeilen; eine 17,6 GB-Datei zeigte 15 Minuten "1 %". "Der User soll schon wissen oder
 * sehen, wie schnell die Daten auf die SSD geschrieben werden … wie viele Daten noch zu schreiben sind … wie viel Speicherplatz noch frei".
 * Aufbau wie "Löschen läuft" (links Ring, rechts Ablauf), dazu wie im Kopierfenster von Windows und bei Steam: Geschwindigkeit jetzt und im
 * Schnitt mit Verlauf der letzten Minute, Restzeit ("etwa"), was noch zu kopieren ist, Ziel mit freiem Platz jetzt und danach.
 * Gezeichnet von EINER Funktion für die ELF (Zustand aus app.c) und die TV-App (aus dem JSON des Hintergrunds); die Browserseite
 * (fern_seite.html zSichernLauf) baut dasselbe Bild nach.
 */
#ifndef SICHERN_LAUF_H
#define SICHERN_LAUF_H

#define SL_ZEILEN 7
#define SL_GRAF   60
#define SL_VORAUS 6   /* NEU 2.0 (.43 26.12.2026): Bilder so vieler nächster Einträge holt die TV-App vorab */
typedef struct {
    const char *name, *unter, *bild; int kat;
    int zu;        /* 0 wartet, 1 läuft, 2 fertig, 3 Fehler, 4 "Noch N Einträge", 5 unverändert (übersprungen) */
    float anteil;  /* nur läuft: 0..1 */
} sl_zeile;
typedef struct {
    int art, phase;              /* art 1 sichern, 2 zurückholen; phase 0 prüfen, 1 kopieren */
    bool ab, abbr;               /* wird abgebrochen / Abbrechen möglich */
    float pz;                    /* 0..100 */
    const char *gb, *gb2, *rate, *rate_d, *rest_z, *rest_gb, *ein, *pruef, *kopf_ab, *sek;
    float graf[SL_GRAF]; int gn;
    sl_zeile z[SL_ZEILEN]; int zn;
    const char *voraus[SL_VORAUS]; int vn;   /* NEU 2.0: Bildkennungen der Einträge nach der wartenden Zeile (nur für die TV-App, nicht gezeichnet) */
    const char *ziel, *frei_jetzt, *frei_danach;   /* NULL: keine Ziel-Kästchen (Zurückholen) */
} sl_sicht;

static const char *sl_titel(int art) { return art == 2 ? T("Wird zurückgeholt", "Restoring") : T("Wird gesichert", "Backing up"); }
static void sl_wert(int x, int y, const char *k, const char *v, int w)
{
    text(x, y, 0, 22, S_GRAU, k);
    text_passend(x, y + 40, 3, 34, 24, S_TEXT_W, v && v[0] ? v : "–", w);
}
static void sichern_lauf_zeichnen(const sl_sicht *v)
{
    hintergrund11();
    seite11_titel = sl_titel(v->art);
    kopf_neu11(0, NULL);   /* ohne Prüfen/Auswählen/Löschen und ohne TESTMODUS - hier wird nichts gelöscht */
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = 720, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    /* links: Ring, Zahlen, Verlauf, Hinweis */
    karte11(lx, y0, lw, unten - y0, 20);
    {
        int cx = lx + lw / 2, cy = y0 + 32 + 150, pz = (int)(v->pz + .5f); if (pz < 0) pz = 0; if (pz > 100) pz = 100;
        leuchten(cx - 150, cy - 150, 300, 300, 150, 50, S_TUERKIS, .22f);
        kreis(cx, cy, 150, 0x2A3644);
        ring_teil(cx, cy, 139.f, 22, (v->pz < 0 ? 0 : v->pz > 100 ? 100 : v->pz) / 100.f, v->ab ? S_GOLD : S_TUERKIS);
        kreis(cx, cy, 128, 0x161E28);
        text_mitte(cx, cy + 22, 3, 76, S_TEXT_W, a_fmt(fa, "%d %%", pz));
        if (v->phase == 0) text_passend_mitte(cx - 115, cy + 66, 0, 24, 18, S_GRAU, T("wird geprüft …", "checking …"), 230);
        else { text_passend_mitte(cx - 115, cy + 62, 1, 24, 18, S_TEXT2, v->gb ? v->gb : "", 230); text_passend_mitte(cx - 115, cy + 92, 0, 21, 16, S_GRAU, v->gb2 ? v->gb2 : "", 230); }
        int sy = cy + 150 + 44, cw = (lw - 80) / 2;
        if (v->phase == 0) text_passend(lx + 40, sy + 10, 0, 24, 18, S_TEXT2, v->pruef ? v->pruef : "", lw - 80);
        else {
            sl_wert(lx + 40, sy, T("Geschwindigkeit", "Speed"), v->rate_d && v->rate_d[0] ? a_fmt(fa, "%s  ·  %s", v->rate ? v->rate : "–", v->rate_d) : v->rate, cw - 10);
            sl_wert(lx + 40 + cw, sy, T("Restzeit", "Time left"), v->rest_z, cw - 10);
            sl_wert(lx + 40, sy + 92, T("Noch zu kopieren", "Still to copy"), v->rest_gb, cw - 10);
            sl_wert(lx + 40 + cw, sy + 92, T("Einträge", "Entries"), v->ein, cw - 10);
            /* Verlauf der Schreibgeschwindigkeit (letzte Minute) */
            int gx = lx + 40, gy = sy + 184, gw = lw - 80, gh = 80;
            { flaeche f = F_FELD11(); flaeche_zeichnen(gx, gy, gw, gh, 12, &f); }
            text(gx + 14, gy + 26, 0, 18, S_GRAU2, T("Geschwindigkeit – letzte Minute", "Speed – last minute"));
            float bw = (float)(gw - 28) / SL_GRAF;
            for (int i = 0; i < v->gn && i < SL_GRAF; i++) {
                int h = (int)(v->graf[i] * (gh - 40)); if (h < 2) h = 2;
                rund(gx + 14 + (int)((SL_GRAF - v->gn + i) * bw), gy + gh - 8 - h, (int)bw > 2 ? (int)bw - 2 : 1, h, 1, S_TUERKIS);
            }
        }
        const char *t = v->ab ? T("Wird angehalten …", "Stopping …")
                      : v->art == 2 ? T("Bitte die PS5 nicht ausschalten.", "Please do not switch off the PS5.")
                                    : T("Bitte die PS5 nicht ausschalten. Abbrechen geht jederzeit – eine schon vorhandene Sicherung bleibt dabei unverändert.",
                                        "Please do not switch off the PS5. You can cancel at any time – an existing backup stays unchanged.");
        zeilen zl = umbrechen(0, 22, t, lw - 64 - 18 - 30 - 16 - 18);
        int zn = zl.n < 1 ? 1 : zl.n > 3 ? 3 : zl.n, hh = 20 + zn * 28 + 14, hy = unten - 32 - hh;   /* bis drei Zeilen - der Hinweis passt ganz hinein */
        gold11(lx + 32, hy, lw - 64, hh, 14, 1);
        symbol(SYM_WARNUNG, lx + 32 + 18, hy + hh / 2 - 15, 30, S_GOLD);
        for (int i = 0; i < zn; i++) text(lx + 32 + 18 + 30 + 16, hy + 20 + 22 + i * 28, 0, 22, S_GOLD_T, zl.z[i]);
    }
    /* rechts: Ablauf */
    karte11(rx, y0, rw, unten - y0, 20);
    text_gesperrt(rx + 32, y0 + 32 + 22, 1, 22, S_GRAU2, v->kopf_ab ? v->kopf_ab : T("ABLAUF", "PROGRESS"), .12f);
    int zy = y0 + 32 + 22 + 22, zx = rx + 32, zw = rw - 64;
    if (v->phase == 0) text_passend(zx, zy + 50, 0, 24, 18, S_TEXT2, T("Es wird geprüft, was neu oder geändert ist …", "Checking what is new or changed …"), zw);
    for (int i = 0; i < v->zn && v->phase == 1; i++) {
        const sl_zeile *r = &v->z[i];
        int zh = r->zu == 1 ? 126 : 98, cy = zy + 49;   /* da_Chris86 21.12.2026: größere Kacheln */
        if (r->zu == 1) fokus11(zx, zy, zw, zh, 16, 2);
        else if (r->zu == 5) { flaeche f = { false, V1(0xFFFFFF, .02f), 0x2A3A58, 1, 1, 1, 0, 0 }; flaeche_zeichnen(zx, zy, zw, zh, 16, &f); }
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(zx, zy, zw, zh, 16, &f); }
        int bx = zx + 18, bs = 72;
        if (r->zu == 4) ring(bx + bs / 2, cy, 32, 3, 0x3B4A63);
        else if (r->zu == 5) { rund(bx, cy - bs / 2, bs, bs, 13, 0x243248); text_mitte(bx + bs / 2, cy + 11, 3, 30, S_GRAU, "="); }
        else {
            rw_bild(bx, cy - bs / 2, bs, r->bild, r->kat, r->name);
            if (r->zu == 2 || r->zu == 3) { int ex = bx + bs - 4, ey = cy + bs / 2 - 4; kreis(ex, ey, 15, 0x0E1622); kreis(ex, ey, 12, r->zu == 2 ? S_GRUEN : S_ROT);
                                            symbol(r->zu == 2 ? SYM_HAKEN : SYM_WARNUNG, ex - 8, ey - 8, 16, 0x06261C); }
        }
        const char *st = r->zu == 0 ? T("wartet", "waiting") : r->zu == 1 ? (v->art == 2 ? T("wird zurückgeholt", "restoring") : T("wird kopiert", "copying"))
                       : r->zu == 2 ? (v->art == 2 ? T("zurückgeholt", "restored") : T("gesichert", "backed up")) : r->zu == 3 ? T("Fehler", "error")
                       : r->zu == 4 ? T("wartet", "waiting") : T("übersprungen", "skipped");
        uint32_t sf = r->zu == 1 ? S_TUERKIS : r->zu == 2 ? S_GRUEN : r->zu == 3 ? S_ROT : S_GRAU;
        text_rechts(zx + zw - 20, cy + 9, 1, 22, sf, st);
        int tx = bx + bs + 20, tb = zx + zw - 20 - textbreite(1, 22, st) - 20 - tx;
        text_passend(tx, cy - 6, 1, 28, 20, r->zu == 4 || r->zu == 5 ? S_TEXT2 : S_TEXT_W, r->name ? r->name : "", tb);
        if (r->unter && r->unter[0]) text_passend(tx, cy + 28, 0, 22, 17, S_GRAU, r->unter, tb);
        if (r->zu == 1) {
            int balk = zx + zw - 20 - tx; float a = r->anteil < 0 ? 0 : r->anteil > 1 ? 1 : r->anteil;
            rund(tx, cy + 48, balk, 10, 5, 0x243248);
            if (a > 0) rund(tx, cy + 48, (int)(balk * a) < 10 ? 10 : (int)(balk * a), 10, 5, S_TUERKIS);
        }
        zy += zh + 10;
    }
    if (v->ziel) {   /* Ziel und Platz */
        int kw = (zw - 32) / 3, ky = unten - 32 - 86;
        const char *k[3] = { T("Ziel", "Target"), T("Jetzt frei", "Free now"), T("Danach frei", "Free afterwards") };
        const char *w[3] = { v->ziel, v->frei_jetzt, v->frei_danach };
        for (int i = 0; i < 3; i++) {
            int x = zx + i * (kw + 16);
            flaeche f = F_FELD11(); flaeche_zeichnen(x, ky, kw, 86, 14, &f);
            text(x + 18, ky + 30, 0, 20, S_GRAU, k[i]);
            text_passend(x + 18, ky + 66, 3, 26, 20, S_TEXT_W, w[i] ? w[i] : "–", kw - 36);
        }
    }
    /* Fuß: Abbrechen */
    fussknopf kn[2]; int nk = 0;
    if (v->abbr && !v->ab) kn[nk++] = (fussknopf){ KN_O, T("Abbrechen", "Cancel"), false };
    fuss11(kn, nk, NULL);
    { int sx = BREITE - R11_X; text_rechts(sx, R11_O + 22 + 8, 1, 34, S_TEXT_W, v->sek ? v->sek : ""); text_rechts(sx, R11_O + 22 - 30, 0, 20, S_GRAU2, T("Läuft seit", "Running for")); }
}
#endif
