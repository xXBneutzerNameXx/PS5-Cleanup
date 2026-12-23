/* PS5 Cleanup - Seite "Sichern & Wiederherstellen" (NEU 1.9, Umbau 19.12.2026; vorher nur "Selbst auswählen" beim Zurückholen, D4 18.12.)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later
 *
 * Christian 18.12.2026 23:31 (ELF auf der .102): "keine Kontrolle, was gesichert und was zurückgeholt wird", "Selbst auswählen" zeigte die
 * alte Ladeseite, keine Kachelbilder. Entwurf 16.12.2026: dieselbe Art Liste wie beim Löschen - nach Spielen und Apps, Bereiche mit L1/R1,
 * Haken; nichts Neues zu lernen. Eine Seite, zwei Reiter (Touchpad wechselt):
 *   Sichern      - was gesichert werden kann, angehakt alles außer Jailbreak; rechts, ob es schon gesichert ist
 *   Zurückholen  - was in der Sicherung liegt: grün fehlt/anders (angehakt), grau schon da, gold auf der PS5 neuer (nicht angehakt)
 *
 * NEU 20.12.2026 (da_Chris86 10:59: "sichern und wiederherstellen soll halt genau das gleiche User Interface haben wie bereinigen",
 * 11:01: "so wenig wie möglich Code dazu"): gezeichnet mit den Bausteinen der Löschliste (app.c schirm_liste) - Kopf mit Schriftzug, Reiter
 * mit Bereichssymbol, Liste links (Kopfzeilen mit Bild 76, Teile des markierten Blocks darunter, → hinein, ← hinaus), rechts der Kasten
 * zum markierten Eintrag (kasten_zeichnen, großes Kachelbild), Fußleiste fuss_liste11 mit dem großen Knopf rechts.
 *
 * Gezeichnet wird von EINER Funktion für die ELF (Zustand aus app.c) und die TV-App (Zustand aus dem JSON des Hintergrunds) - beide
 * füllen rw_sicht. Die Browserseite (fern_seite.html zSicherung) baut dasselbe Bild nach.
 */
#ifndef RUECKWAHL_H
#define RUECKWAHL_H

#define RW_KOPF   86   /* Kopf eines Blocks bzw. einzelner Eintrag - wie AL_KOPF der Löschliste (Bild 76) */
#define RW_TEIL   46   /* Teil des markierten Blocks - wie AL_TEIL */
#define RW_SICHT  18   /* höchstens so viele Zeilen gehen an die Zeichnung (es passen je nach Art 7 bis 14) */
#define RW_BER    8
#define RW_KASTEN 4
/* Platz der Liste - wie schirm_liste: Reiter ty = R11_O + 70 (Höhe 46), Karte darunter, Zeilen ab 56 unter ihrer Oberkante */
#define RW_Y0     (R11_O + 50 + 20 + 46 + 20)
#define RW_OH     (FUSS11_Y - 20 - RW_Y0 - 56 - 8)
static int rw_zh(bool teil) { return teil ? RW_TEIL : RW_KOPF; }

typedef struct {
    const char *t;    /* Name (Kopf/Einzelzeile: Spiel/App; Teil: was es ist) */
    const char *bild; /* Kennung fürs Kachelbild (Kopf und Einzelzeile), NULL = Kürzel */
    int kat;          /* Bereich (Farbe des Kürzels) */
    int zu;           /* Zustand SI_* (Kopf: 0); beim Sichern 0 = noch nicht gesichert, SI_GLEICH schon gesichert, SI_ANDERS geändert */
    int haken;        /* 0 leer, 1 teilweise (nur Kopf), 2 angehakt */
    bool kopf;        /* Kopf eines Blocks - seine Teile stehen eingerückt darunter, wenn er markiert ist */
    bool teil;        /* Teil unter einem Kopf (eingerückt) */
    const char *r;    /* Teil: grau neben dem Namen (Zustand · Datum · Dateien) */
    const char *unter;/* NEU 20.12.: Kopf/Einzelzeile - graue zweite Zeile (Zustand, Teile) */
    const char *gr;   /* NEU 20.12.: Größe rechts */
} rw_zeile;

typedef struct {
    int tab;                                                    /* 0 Sichern, 1 Zurückholen */
    const char *status; bool status_gold;                       /* neben dem Titel ("zuletzt gesichert ...", "1 Eintrag fehlt ...") */
    bool laden; const char *lade_t; int lade_p;                 /* Fortschritt statt Liste (lade_p < 0: ohne Prozent) */
    const char *leer_t;                                         /* keine Zeilen: dieser Satz statt des festen */
    const char *ber[RW_BER]; int ber_an[RW_BER], ber_k[RW_BER], ber_n[RW_BER]; int bn, bi;   /* Bereiche (Name, Haken, Bereich, Einträge), aktueller */
    const rw_zeile *z; int n;                                   /* nur die sichtbaren Zeilen ab top */
    int f, top, ges, an;                                        /* Fokus (absolut), erste sichtbare Zeile, Zeilen im Bereich, was △ tut */
    const char *knopf;                                          /* Text des △-Knopfs, NULL = "Sichern (an)" */
    const char *quadrat;                                        /* → beim fokussierten Spielstand ("Stand davor"), NULL = keine Taste (21.12.2026: vorher □) */
    const char *info;                                           /* NEU 20.12.: Zeile über der Liste ("12 Einträge · 4,2 GB · größte zuerst") */
    int blk_n, blk_a, blk_b;                                    /* NEU 20.12.: Blöcke im Bereich, sichtbar von a bis b (1-basiert) */
    int teile;                                                  /* NEU 20.12.: ←/→ in der Leiste: 0 keine, 2 "Teile wählen", 3 "Zurück zum Block" */
    /* NEU 20.12.: Kasten rechts zum markierten Eintrag */
    const char *k_bild, *k_titel, *k_unter; int k_kat;
    const char *k_f[RW_KASTEN], *k_t[RW_KASTEN]; int k_n;
    int k_art; const char *k_st;                                /* unten im Kasten: 1 grün, 2 gold, 3 rot, 4 grau */
} rw_sicht;

static const char *rw_zustand_text(int tab, int zu)
{
    if (tab == 0) return zu == SI_GLEICH ? T("schon gesichert", "already backed up") : zu == SI_ANDERS ? T("geändert seit der Sicherung", "changed since the backup")
                       : zu == SI_FEHLT ? T("neu", "new") : zu == -1 ? T("nicht alles lesbar", "not everything readable") : "";
    return zu == SI_FEHLT ? T("fehlt auf der PS5", "missing on the PS5") : zu == SI_ANDERS ? T("anders als in der Sicherung", "differs from the backup")
         : zu == SI_GLEICH ? T("schon da", "already there") : zu == SI_NEUER ? T("auf der PS5 neuer", "newer on the PS5")
         : zu == -1 ? T("nicht alles lesbar", "not everything readable") : "";   /* Prüfung 732 B1 */
}
static uint32_t rw_zustand_farbe(int tab, int zu)
{
    if (tab == 0) return zu == SI_FEHLT ? S_GRUEN : zu == SI_ANDERS ? S_GOLD : zu == -1 ? S_ROT : S_GRAU2;   /* 1.9 (UI 19.12.): neu grün */
    return zu == SI_FEHLT || zu == SI_ANDERS ? S_GRUEN : zu == SI_NEUER ? S_GOLD : zu == -1 ? S_ROT : S_GRAU2;
}
/* Kachelbild über die Kennung - wie in der Löschliste (bild_kachel11 nimmt die KachelId), sonst das Kürzel in der Farbe des Bereichs */
static const eintrag *rw_bild_e(const char *id)
{
    if (!id || !id[0]) return NULL;
    eintrag *e = a_hole(fa, sizeof *e); memset(e, 0, sizeof *e); e->KachelId = a_kopie(fa, id); return e;
}
static void rw_bild(int x, int y, int s, const char *id, int kat, const char *name) { bild_kachel11(x, y, s, s * 11 / 48, rw_bild_e(id), kat, name ? name : "", 1.f); }
/* NEU 1.9 (UI 19.12.2026): Seite "läuft" beim Sichern (1), Zurückholen (2), Vergleichen (3) - ELF und TV-App; NULL = wie beim Löschen */
static const char *si_arbeit_titel(int si) { return si == 1 ? T("Wird gesichert …", "Backing up …") : si == 2 ? T("Wird zurückgeholt …", "Restoring …") : si == 3 ? T("Wird verglichen …", "Comparing …") : NULL; }
static const char *si_arbeit_unten(int si)
{
    return si == 1 ? T("Es wird nur kopiert – auf der PS5 bleibt alles, wie es ist.", "Only copying – everything on the PS5 stays as it is.")
         : si == 2 ? T("Es kommt nur zurück, was du angehakt hast.", "Only what you ticked comes back.")
         : si == 3 ? T("Nur lesen – es wird nichts verändert.", "Read only – nothing is changed.") : NULL;
}
static const char *rw_tab_name(int i) { return i ? T("Zurückholen", "Restore") : T("Sichern", "Back up"); }

/* eine Zeile - wie al_kopf_zeile / al_teil_zeile der Löschliste */
static void rw_zeile_zeichnen(const rw_sicht *v, const rw_zeile *r, int ox, int ow, int ry, bool fok)
{
    int xr = ox + ow - 16;
    if (!r->teil) {
        int cy = ry + RW_KOPF / 2;
        if (fok) fokus11(ox, ry, ow, RW_KOPF, 14, 2);
        haken42(ox + 16, cy - 21, r->haken, false, v->tab == 1 && r->zu == SI_NEUER && r->haken);
        rw_bild(ox + 74, ry + 5, 76, r->bild, r->kat, r->t);
        int nx = ox + 74 + 76 + 16, rechts = xr;
        if (r->gr && r->gr[0]) { text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, r->gr); int gw = textbreite(1, 26, r->gr); if (gw < 116) gw = 116; rechts = xr - gw - 16; }
        const char *u = r->unter && r->unter[0] ? r->unter : NULL;
        if (u) {
            name_zeichnen(nx, ry + 39, 2, 28, 24, S_TEXT_W, r->t ? r->t : "", rechts - nx, fok, r);
            text(nx, ry + 72, 0, 24, r->zu ? rw_zustand_farbe(v->tab, r->zu) : S_GRAU, kuerzen(0, 24, u, rechts - nx));
        } else name_zeichnen(nx, cy + 10, 2, 28, 24, S_TEXT_W, r->t ? r->t : "", rechts - nx, fok, r);
    } else {
        int cy = ry + RW_TEIL / 2;
        if (fok) fokus11(ox, ry, ow, RW_TEIL, 12, 2);
        haken42(ox + 74, cy - 21, r->haken, false, v->tab == 1 && r->zu == SI_NEUER && r->haken);
        int nx = ox + 74 + 42 + 16, rechts = xr;
        if (r->gr && r->gr[0]) { text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, r->gr); int gw = textbreite(1, 26, r->gr); if (gw < 116) gw = 116; rechts = xr - gw - 16; }
        const char *zu = r->r ? r->r : rw_zustand_text(v->tab, r->zu);
        int zb = zu && zu[0] ? textbreite(0, 24, zu) : 0;
        int nmax = rechts - nx - (zb ? zb + 14 : 0); if (nmax < (rechts - nx) / 2) nmax = (rechts - nx) / 2;
        int nb = name_zeichnen(nx, cy + 10, 2, 26, 22, S_TEXT_W, r->t ? r->t : "", nmax, fok, r);
        if (zb) text(nx + nb + 14, cy + 10, 0, 24, rw_zustand_farbe(v->tab, r->zu), kuerzen(0, 24, zu, rechts - nx - nb - 14));
    }
}

static void rueckwahl_zeichnen(const rw_sicht *v)
{
    hintergrund11();
    /* Kopf: Schriftzug | Sichern & Wiederherstellen  Zustand ... Reiter Sichern/Zurückholen (Touchpad) */
    int cy = R11_O + 22, x = R11_X;
    x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
    int rw0 = textbreite(1, 26, rw_tab_name(0)) + 56, rw1 = textbreite(1, 26, rw_tab_name(1)) + 56, rx = BREITE - R11_X - rw1 - 12 - rw0;
    {
        const char *ti = T("Sichern & Wiederherstellen", "Back up & restore");
        int xr = rx - 42 - 24;
        text_passend(x, gl11(cy - 22, 44, 30), 1, 30, 22, S_TEXT, ti, xr - x); x += textbreite(1, 30, ti) + 24;
        if (v->status && v->status[0] && x < xr - 80) {   /* 23.12.2026 (da_Chris86, Bild aus dem Browser: "… nicht fertig – b…"): passt er auch in 18 nicht, zwei Zeilen statt abgeschnitten */
            uint32_t fa = v->status_gold ? S_GOLD : S_GRAU; int g = 22;
            while (g > 18 && textbreite(0, g, v->status) > xr - x) g -= 2;
            if (textbreite(0, g, v->status) <= xr - x) text(x, gl11(cy - 22, 44, g), 0, g, fa, v->status);
            else {   /* Prüfung 731 P3-2 (Russisch: breitere Reiter): erst 2 Zeilen in 18, dann in 16, zuletzt 3 Zeilen in 14 */
                static const int GR[3] = { 18, 16, 14 }, LH[3] = { 22, 20, 16 }, MX[3] = { 2, 2, 3 };
                int s = 0; while (s < 2 && umbrechen(0, GR[s], v->status, xr - x).n > MX[s]) s++;
                int n = umbrechen(0, GR[s], v->status, xr - x).n; if (n > MX[s]) n = MX[s]; if (n < 1) n = 1;
                absatz_max(x, gl11(cy - n * LH[s] / 2, LH[s], GR[s]), 0, GR[s], fa, v->status, xr - x, LH[s], MX[s]);
            }
        }
        knopf11(KN_TOUCH, rx - 42 - 12, cy, S_TEXT2);
    }
    for (int i = 0; i < 2; i++) {
        int bw = i ? rw1 : rw0;
        if (i == v->tab) { leuchten(rx, cy - 25, bw, 50, 25, 16, S_BLAU, .4f); rund(rx, cy - 25, bw, 50, 25, S_BLAU); }
        else { flaeche f = { false, V1(0xFFFFFF, .05f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(rx, cy - 25, bw, 50, 25, &f); }
        text_mitte(rx + bw / 2, gl11(cy - 25, 50, 26), 1, 26, i == v->tab ? 0xFFFFFF : S_TEXT2, rw_tab_name(i));
        rx += bw + 12;
    }
    /* Reiter der Bereiche - wie schirm_liste (Symbol, Name, Zahl) */
    int ty = R11_O + 50 + 20, th = 46;
    if (!v->laden && v->bn > 0) {
        const char *lab[RW_BER]; int gesamt = 0;
        for (int i = 0; i < v->bn; i++) {
            char z[48];
            if (v->ber_an[i] && v->ber_n[i] && v->ber_an[i] != v->ber_n[i]) snprintf(z, sizeof z, T("%d von %d", "%d of %d"), v->ber_an[i], v->ber_n[i]);
            else snprintf(z, sizeof z, "%d", v->ber_n[i] ? v->ber_n[i] : v->ber_an[i]);
            lab[i] = a_kopie(fa, z);
            gesamt += 6 + 44 + 8 + textbreite(1, 24, v->ber[i] ? v->ber[i] : "") + 8 + textbreite(2, 24, lab[i]) + 12 + 6;
        }
        int l1w = kappe11(0, -100, "L1", 0), frei = BREITE - 2 * R11_X - 2 * (l1w + 8) - 20;
        bool kompakt = gesamt > frei;
        int bx = R11_X, bcy = ty + th / 2;
        bx += kappe11(bx, bcy, "L1", S_TEXT2) + 8;
        for (int i = 0; i < v->bn; i++) {
            int kk = v->ber_k[i]; bool akt = i == v->bi, jb = kk == 7, name = !kompakt || akt;
            int w = 6 + 44 + 8 + (name ? textbreite(1, 24, v->ber[i] ? v->ber[i] : "") + 8 : 0) + textbreite(2, 24, lab[i]) + 12;
            if (akt) {
                if (jb) { leuchten(bx, ty, w, th, th / 2, 18, S_GOLD, .45f); rund(bx, ty, w, th, th / 2, S_GOLD); }
                else { leuchten(bx, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(bx, ty, w, th, th / 2, S_BLAU); }
                { flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx + 6, bcy - 17, 44, 34, 12, &d); }
            } else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(bx, ty, w, th, th / 2, &f); }
            const bild11 *b = &b11_sym_k[kat_index11(kk)];
            if (b->px && b->w > 0 && b->h > 0) { int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; } bild11_zeichnen(b, bx + 10 + (36 - bw) / 2, bcy - bh / 2, bw, bh, 0); }
            int tx = bx + 6 + 44 + 8; uint32_t nf = akt ? (jb ? 0x241A05 : S_TEXT_W) : (jb ? S_GOLD : S_TEXT);
            if (name) { text(tx, gl11(ty, th, 24), 1, 24, nf, v->ber[i] ? v->ber[i] : ""); tx += textbreite(1, 24, v->ber[i] ? v->ber[i] : "") + 8; }
            text(tx, gl11(ty, th, 24), 2, 24, akt ? nf : S_GRAU, lab[i]);
            bx += w + 6;
        }
        kappe11(bx + 20, bcy, "R1", S_TEXT2);
    }
    int y0 = RW_Y0, ph = FUSS11_Y - 20 - y0, kw = 520, kx = BREITE - R11_X - kw, lx = R11_X, lw = kx - 24 - lx;
    if (v->laden) {   /* Nachschauen bzw. Sicherung laden - in der Liste, ohne Bewegung */
        karte11(R11_X, y0, BREITE - 2 * R11_X, ph, 20);
        int my = y0 + ph / 2;
        text_mitte(BREITE / 2, my, 3, 30, S_TEXT_W, v->lade_t && v->lade_t[0] ? v->lade_t : T("Einen Moment …", "One moment …"));
        if (v->lade_p >= 0) {
            int p = v->lade_p > 100 ? 100 : v->lade_p, bw = (BREITE - 2 * R11_X) / 3, bx = (BREITE - bw) / 2, by = my + 36;
            rund(bx, by, bw, 10, 5, 0x2A3550);
            if (p > 0) rund(bx, by, bw * p / 100 < 10 ? 10 : bw * p / 100, 10, 5, S_BLAU);
            char pt[16]; snprintf(pt, sizeof pt, "%d %%", p);
            text_mitte(BREITE / 2, by + 50, 0, 22, S_TEXT2, pt);
        }
    } else {
        karte11(lx, y0, lw, ph, 20);
        int ox = lx + 16, ow = lw - 16 - 30, oy = y0 + 56;
        if (v->info && v->info[0]) text_passend(lx + 24, y0 + 40, 0, 24, 20, S_GRAU, v->info, lw - 48 - 260);
        if (v->blk_n > 0) {
            const char *bz = v->blk_a <= 1 && v->blk_b >= v->blk_n ? (v->blk_n == 1 ? T("1 Zeile", "1 row") : a_fmt(fa, T("%d Zeilen", "%d rows"), v->blk_n))
                                                                     : a_fmt(fa, T("Zeile %d–%d von %d", "rows %d–%d of %d"), v->blk_a, v->blk_b, v->blk_n);
            text_rechts(lx + lw - 38, y0 + 40, 0, 24, S_GRAU, bz);
        }
        if (v->ges == 0) text_passend(ox, oy + 40, 0, 24, 18, N_GRAU2, v->leer_t && v->leer_t[0] ? v->leer_t
                                       : v->tab == 0 ? T("In diesem Bereich gibt es nichts zu sichern.", "There is nothing to back up in this area.")
                                                     : T("In diesem Bereich liegt nichts in der Sicherung.", "There is nothing from this area in the backup."), ow);
        int yy = oy;
        for (int i = 0; i < v->n; i++) {
            const rw_zeile *r = &v->z[i]; int h = rw_zh(r->teil);
            if (yy + h > oy + RW_OH) break;
            rw_zeile_zeichnen(v, r, ox, ow, yy, v->top + i == v->f);
            yy += h;
        }
        if (v->ges > v->n || v->top > 0) {   /* Bildlaufleiste - wie schirm_liste */
            int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, tb = v->ges ? sh0 * (v->n > 0 ? v->n : 1) / v->ges : sh0; if (tb < 40) tb = 40;
            { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
            int bew = v->ges - v->n > 0 ? v->ges - v->n : 1;
            rund(sx, sy0 + (sh0 - tb) * (v->top < bew ? v->top : bew) / bew, 6, tb, 3, S_GRAU2);
        }
        /* rechts: Kasten zum markierten Eintrag */
        if (v->k_titel) {
            k_absatz ab[RW_KASTEN]; int n = v->k_n > RW_KASTEN ? RW_KASTEN : v->k_n;
            for (int i = 0; i < n; i++) ab[i] = (k_absatz){ v->k_f[i], v->k_t[i] ? v->k_t[i] : "", S_TEXT_W, NULL };
            kasten_status_art = v->k_art; kasten_status = v->k_st;
            kasten_zeichnen(kx, y0, kw, ph, rw_bild_e(v->k_bild), v->k_kat, v->k_titel, v->k_unter ? v->k_unter : "", ab, n, v->k_titel);
        } else karte11(kx, y0, kw, ph, 20);
    }
    /* Fuß - wie schirm_liste */
    bool tun = v->an > 0 && !v->laden;
    char zb[240];
    if (v->knopf) snprintf(zb, sizeof zb, "%s", v->knopf);
    else snprintf(zb, sizeof zb, v->tab == 0 ? T("Sichern (%d)", "Back up (%d)") : T("Zurückholen (%d)", "Restore (%d)"), v->an);
    /* da_Chris86 21.12.2026 16:10/16:11: □ hakt alles im Reiter an bzw. ab (wie △ beim Bereinigen); das Touchpad steht schon oben bei den
     * Reitern - unten nicht doppelt; der Wechsel "Stand davor / neuester Stand" eines Spielstands liegt jetzt auf → */
    fl_knopf tn[7] = {
        { KN_X, NULL, v->laden ? NULL : T("Haken an/aus", "Tick on/off") },
        { v->teile == 3 ? -3 : v->teile == 2 ? -2 : 0, NULL, v->laden ? NULL : v->teile == 3 ? T("Zurück zum Block", "Back to block") : v->teile == 2 ? T("Teile wählen", "Choose parts") : NULL },
        { -2, NULL, v->laden || v->teile == 2 ? NULL : v->quadrat },
        { -1, "L1R1", v->laden || v->bn < 2 ? NULL : T("Bereich", "Area") }, { -1, "L2R2", v->laden ? NULL : T("Seite", "Page") },
        { KN_QUADRAT, NULL, v->laden || v->ges <= 0 ? NULL : T("Alle an/aus", "All on/off") },
        { KN_O, NULL, T("Schließen", "Close") } };
    fuss_liste11(tn, 7, v->laden ? NULL : zb, SYM_KN_DREIECK, tun);
    hinweis_ueber = FUSS11_Y - 16;
    fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;
    fuss11(NULL, 0, NULL);   /* nur kurze Meldung und Halten-Balken */
}
#endif
