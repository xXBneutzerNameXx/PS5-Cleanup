/* PS5 Cleanup - Seite "Sichern & Wiederherstellen" (NEU 1.9, Umbau 19.12.2026; vorher nur "Selbst auswählen" beim Zurückholen, D4 18.12.)
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * da_Chris86 18.12.2026 23:31 (ELF auf der .102): "keine Kontrolle, was gesichert und was zurückgeholt wird", "Selbst auswählen" zeigte die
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

/* NEU 2.0 (N6, Neuentwurf 26.12.2026): Kacheln wie beim Bereinigen - Ebene 0 eine Kachel je Titel (Reiter Spiele/Medien/Weiteres), Ebene 1 die
 * Teile einer Kachel (Spiel/App, Spielstände, Trophäen, Bilder & Videos), Ebene 2 die Einträge eines Teils */
#define RW_KN 40
#define RW_STREIFEN 8   /* NEU t2: so viele Vorschaubilder gehen höchstens an den Streifen */
/* NEU 2.0 (h3, Untersuchung nicht_installiert 4d): Zustand nur der Oberfläche - das Konto des Eintrags gibt es auf der Konsole nicht mehr
 * (ablauf_rueck.kein_konto); nicht anhakbar, kommt nicht zurück */
#define RW_KONTO_WEG 9
#define RW_KONTO_KURZ T("Konto nicht auf dieser Konsole – kommt nicht zurück", "Account not on this console – will not be restored")   /* Wortlaut da_Chris86 26.12.2026 22:24 */
#define RW_GESPERRT(zu) ((zu) == RW_KONTO_WEG)
#define RW_GESP_KURZ(zu) RW_KONTO_KURZ
/* NEU 2.0 (.43, GTA IV installiert, Ordner aus der Sicherung fehlt): Hinweis beim Anhaken so eines Teils */
#define RW_ZUSATZ_HINWEIS T("Spiel ist installiert – dieser Ordner kommt zusätzlich dazu", "Game is installed – this folder is added on top")
typedef struct { const char *t, *bild, *gr, *unter; int kat, haken, art, zu; uint32_t uf; const char *aufn; int gesp; } rw_kachel;   /* gesp (NEU 2.0 h3): nicht anhakbar - Schloss statt Haken, der Grund steht in unter */   /* art 0 Kachelbild, 1 Bereichssymbol; aufn: Kennung AUF... der Aufnahme (NEU t2 26.12.2026, Raster 16:9) */
typedef struct {
    int tab;                                                    /* 0 Sichern, 1 Zurückholen */
    bool kacheln; int k_ebene, k_spalten, k_ges, k_top, k_fok;  /* NEU 2.0 (N6): Kachel-Aufbau; k_top = erste gezeigte Kachel (Zeilenanfang), k_fok absolut */
    const rw_kachel *kz; int kn; bool k_auf; const char *k_seite;   /* nur die gezeigten Kacheln ab k_top; k_auf: markierte Kachel öffnet sich mit ✕ */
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
    /* NEU 2.0 (Spez "Liste in der geöffneten Kachel", 26.12.2026): Info-Karte links in Ebene 1/2 - Größe (türkis), Herkunft (Platz, wird später
     * verbunden), Kennung(en) des Titels, Name des markierten Teils, Aufnahme groß; Bilderstreifen unter der Aufnahmen-Zeile (Eintrag st_i) */
    const char *k_gr, *k_herkunft, *k_ken, *k_teil, *k_aufn;
    const char *st_id[RW_STREIFEN]; int st_n, st_i;
    const char *k_auft;                                         /* NEU 2.0 (h3): Info-Karte - Aufteilung je Bereich ("Spielstände 4,0 GB · Trophäen 91 MB") */
    bool k_sym;                                                 /* NEU 2.0 (22:43): Info-Karte ohne Bild - das Bereichssymbol der Kachel statt Buchstaben (Weiteres: Spielstände/Trophäen) */
} rw_sicht;

static const char *rw_zustand_text(int tab, int zu)
{
    if (tab == 0) return zu == SI_GLEICH ? T("schon gesichert", "already backed up") : zu == SI_ANDERS ? T("geändert seit der Sicherung", "changed since the backup")
                       : zu == SI_FEHLT ? T("neu", "new") : zu == -1 ? T("nicht alles lesbar", "not everything readable") : "";
    return zu == SI_FEHLT ? T("fehlt auf der PS5", "missing on the PS5") : zu == SI_ANDERS ? T("anders als in der Sicherung", "differs from the backup")
         : zu == SI_GLEICH ? T("schon da", "already there") : zu == SI_NEUER ? T("auf der PS5 neuer", "newer on the PS5")
         : zu == -1 ? T("nicht alles lesbar", "not everything readable") : zu == RW_KONTO_WEG ? T("Konto nicht auf dieser Konsole", "account not on this console") : "";   /* Prüfung 732 B1; RW_KONTO_WEG NEU 2.0 */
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
            text_passend(nx, ry + 72, 0, 24, 18, r->zu ? rw_zustand_farbe(v->tab, r->zu) : S_GRAU, u, rechts - nx);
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
        if (zb) text_passend(nx + nb + 14, cy + 10, 0, 24, 18, rw_zustand_farbe(v->tab, r->zu), zu, rechts - nx - nb - 14);
    }
}

/* Bereichssymbol auf dunklem Feld (wie rt_symbol beim Bereinigen) */
static void rw_symbol(int x, int y, int s, int kat)
{
    flaeche d = { false, V1(0x0A1018, .55f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, s, s, 12, &d);
    const bild11 *b = &b11_sym_g[kat_index11(kat)];   /* das große Symbol - scharf */
    if (b->px && b->w > 0) { int bw = s * 3 / 4, bh = bw * b->h / b->w; if (bh > s * 3 / 4) { bh = s * 3 / 4; bw = bh * b->w / b->h; } bild11_zeichnen(b, x + (s - bw) / 2, y + (s - bh) / 2, bw, bh, 0); }
}
/* ---- NEU 2.0 (Spez "Liste in der geöffneten Kachel", von da_Chris86 freigegeben 26.12.2026 13:49) ------------------------------------------
 * h3 (26.12.2026 abends, auf den Stand der neuen Löschseite kacheln.c - "wie zu Hause"): Ebene 0 eine Karte über die ganze Breite, 10 Kacheln je
 * Reihe, 3 Reihen je Seite (Bild ganz, Name, Größe, Zustand; gewählt zeigt der Haken oben rechts). Ebene 1: links die Info-Karte (Bild 16:9, Name,
 * "… zusammen", Aufteilung je Bereich, Herkunft, Kennung, markierter Teil mit Stand der Sicherung/Inhalt, unten der Zustandskasten), rechts die Teile
 * als kompakte Zeilen ohne Bildchen (Haken links, Name, Unterzeile in der Farbe des Zustands, Größe rechts) mit Überschrift je Bereich; unter der
 * Aufnahmen-Zeile ein Streifen 16:9-Vorschaubilder. Ebene 2: Aufnahmen als Raster 5 je Zeile (16:9 ganz), sonst dieselben Zeilen je Eintrag.
 * Die Maße stehen hier, sicherung_seite.c rechnet mit denselben (wie viele Einträge passen). */
#define RW_KX     R11_X                        /* Info-Karte links */
#define RW_KW     500
#define RW_LX     (R11_X + RW_KW + 24)         /* Liste rechts */
#define RW_LW     (BREITE - R11_X - RW_LX)
#define RW_PH     (FUSS11_Y - 20 - RW_Y0)
#define RW_SP0    9                            /* Übersicht: Kacheln je Reihe (wie RT_SP11 der Löschseite) */
#define RW_GAP0   14
#define RW_LZ_H   64                           /* kompakte Zeile (wie RTZ_Z11) */
#define RW_LZ_GAP 8
#define RW_UEB_H  34                           /* Überschrift eines Bereichs 30 + 4 (nur Ebene 1) */
#define RW_STR_H  108                          /* Bilderstreifen 100 + Abstand 8 */
#define RW_L_OBEN (RW_Y0 + 64)
#define RW_L_H    (RW_PH - 82)
static int rw_lz_hoehe(bool ueb, bool streifen) { return (ueb ? RW_UEB_H : 0) + RW_LZ_H + RW_LZ_GAP + (streifen ? RW_STR_H : 0); }
typedef struct { int ox, oy, ow, oh, sp, tw, th, gap; } rw_raster;
/* da_Chris86 29.12.2026 16:19 (.44, Fotos): "auch bisschen abgeschnitten, findest du nicht, du hast hier so viel Platz" - passen alle Titel in zwei
 * Reihen, sind die Kacheln so viel höher: Name und Zustand dürfen dann je zwei Zeilen haben. Ab drei Reihen wie bisher (sonst passten nur zwei) */
#define RW_MEHR0(ges) ((ges) <= 2 * RW_SP0 ? 44 : 0)
static rw_raster rw_raster_von(int e, int ges)   /* Ebene 0: Titel 10 je Reihe über die ganze Breite (Kachel = Bild + 66, siehe RW_MEHR0); Ebene 2: Aufnahmen 5 je Zeile 16:9 rechts */
{
    rw_raster r;
    if (e == 0) { r.gap = RW_GAP0; r.ox = R11_X + 24; r.ow = BREITE - 2 * R11_X - 48 - 14; r.sp = RW_SP0; r.tw = (r.ow - (RW_SP0 - 1) * r.gap) / RW_SP0; r.th = RW_MEHR0(ges) ? r.tw + 66 + RW_MEHR0(ges) : 227; r.oy = RW_Y0 + 56; r.oh = RW_PH - 12 - 56; }
    else { r.gap = 16; r.ox = RW_LX + 24; r.ow = RW_LW - 48 - 14; r.sp = 5; r.tw = (r.ow - 4 * r.gap) / 5; r.th = r.tw * 9 / 16; r.oy = RW_Y0 + 60; r.oh = RW_Y0 + RW_PH - 14 - r.oy; }
    return r;
}
static int rw_raster_zeilen(int e, int ges) { rw_raster r = rw_raster_von(e, ges); int z = (r.oh + r.gap) / (r.th + r.gap); return z < 1 ? 1 : z; }
static const eintrag *rw_aufn_e(const char *id)   /* Aufnahme über ihre Kennung AUF... (aufn_bild_breit holt das Vorschaubild) */
{
    if (!id || strncmp(id, "AUF", 3)) return NULL;
    eintrag *e = a_hole(fa, sizeof *e); memset(e, 0, sizeof *e); e->AufnBild = a_kopie(fa, id); return e;
}
static void rw_bildlauf(int x, int y0, int h, int ges, int sicht, int erste)
{
    if (ges <= sicht && erste <= 0) return;
    int tb = h * (sicht < ges ? sicht : ges) / (ges > 0 ? ges : 1); if (tb < 40) tb = 40;
    { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y0, 6, h, 3, &sb); }
    int bew = ges - sicht > 0 ? ges - sicht : 1;
    rund(x, y0 + (h - tb) * (erste < bew ? erste : bew) / bew, 6, tb, 3, S_GRAU2);
}
/* NEU 2.0 (ui_sicher F9, wie 1.9 rw_zeile_zeichnen name_zeichnen): fester Schlüssel für die Laufschrift der markierten Zeile/Kachel - der Text,
 * nicht der Zeiger (die Kacheln liegen je Bild neu im selben Feld; derselbe Platz mit anderem Namen fängt wieder vorn an) */
static const void *rw_wer(const char *t)
{
    uint32_t hw = 2166136261u; for (const char *q = t ? t : ""; *q; q++) { hw ^= (unsigned char)*q; hw *= 16777619u; }
    return (const void *)(uintptr_t)(hw | 1u);
}
/* ui_sicher F9: markiert läuft ein langer Name durch (erst kleiner bis gmin, dann Laufschrift); nicht markiert wie bisher mit "…" */
static void rw_name(int x, int y, int f, int gr, int gmin, uint32_t c, const char *t, int w, bool fok)
{
    if (!t) t = "";
    if (fok) name_zeichnen(x, y, f, gr, gmin, c, t, w, true, rw_wer(t));
    else text_passend(x, y, f, gr, gmin, c, t, w);
}
/* NEU 2.0 (ui_sicher SS5, wie 1.9 rueckwahl.h haken42(..., v->tab == 1 && r->zu == SI_NEUER && r->haken)): angehakt, obwohl es auf der PS5 neuer
 * ist - der Haken ist gold (Warnfarbe), wie beim Jailbreak */
static bool rw_gold(int tab, const rw_kachel *k) { return k->kat == 7 || (tab == 1 && k->zu == SI_NEUER && k->haken); }
/* NEU 2.0 (ui_sicher SS3, wie die Löschseite rt_kachel_haken und 1.9 haken42): Haken oben rechts auf der Kachel - voll = Kreis mit Haken,
 * teilweise = Ring mit Strich; Jailbreak gold */
static void rw_kachel_haken(int x, int y, int w, int z, bool gold)
{
    uint32_t f = gold ? S_GOLD : S_TUERKIS;
    if (z == 2) { kreis(x + w - 26, y + 26, 16, f); symbol(SYM_HAKEN, x + w - 38, y + 14, 24, 0x0D1119); }
    else if (z == 1) { kreis(x + w - 26, y + 26, 16, 0x0D1119); ring(x + w - 26, y + 26, 15.f, 2.5f, f); rund(x + w - 34, y + 24, 16, 4, 2, f); }
}
/* Schriftgröße (gr bis gmin), in der der Text auf höchstens zwei Zeilen passt, ohne ein Wort zu zerteilen - 0 = geht nicht (dann eine Zeile mit "…") */
static int rw_zwei_zeilen(int f, int gr, int gmin, const char *t, int w)
{
    for (int g = gr; t && g >= gmin; g--) {
        bool ok = true;
        for (const char *p = t; *p && ok; ) { size_t l = strcspn(p, " "); if (l) ok = textbreite(f, g, a_kopie_n(fa, p, l)) <= w; p += l; p += strspn(p, " "); }
        if (ok && umbrechen(f, g, t, w).n <= 2) return g;
    }
    return 0;
}
/* Übersicht: eine Kachel wie rt_kachel der Löschseite - Bild ganz, Name, Größe (türkis), darunter klein der Zustand; gewählt = Haken oben rechts */
static void rw_kachel_zeichnen(const rw_sicht *v, const rw_kachel *k, int x, int y, int w, int h, bool fok)
{
    if (fok) { leuchten(x, y, w, h, 16, 18, S_TUERKIS, .45f); rund(x, y, w, h, 16, S_TUERKIS); flaeche d = { false, V1(0x163052, .96f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 4, y + 4, w - 8, h - 8, 13, &d); }
    else { flaeche f = { true, V1(0x19232E, .85f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 16, &f); }
    bool gross = h > w + 66; int s = gross ? w - 24 : h - 110, bx = x + (w - s) / 2, oben = gross ? 12 : 10, mx = x + w / 2;   /* E-2912-11: Name in zwei Zeilen, alles mittig wie rt_kachel */
    if (k->art == 1) {   /* Weiteres: das Symbol des Bereichs (wie die Löschseite) */
        const bild11 *b = &b11_sym_k[kat_index11(k->kat)];
        if (b->px && b->w > 0) { int bw = s * 3 / 4, bh = bw * b->h / b->w; bild11_zeichnen(b, x + (w - bw) / 2, y + oben + (s - bh) / 2, bw, bh, 0); }
    } else bild_kachel11(bx, y + oben, s, 12, rw_bild_e(k->bild), k->kat, k->t ? k->t : "", 1.f);
    bool gr = k->gr && k->gr[0], u = k->unter && k->unter[0]; uint32_t uf = k->uf ? k->uf : S_GRAU;
    /* RW_MEHR0: bei höchstens zwei Reihen darf auch der Zustand zwei Zeilen haben. Fehlt etwas (keine Größe, kurzer Zustand, kurzer Name), rückt der Text in die Mitte */
    int u2 = u && gross && textbreite(0, 15, k->unter) > w - 20 ? rw_zwei_zeilen(0, 15, 13, k->unter, w - 20) : 0; zeilen un = { NULL, 1 }; if (u2) un = umbrechen(0, u2, k->unter, w - 20);
    int uz = gross ? 21 : 20, frei = (gr ? 0 : 22) + (u ? 0 : uz) + (gross ? 19 * (2 - (u ? un.n : 1)) : 0);
    int yy = kachel_name_zeichnen(mx, y + oben + s + (gross ? 25 : 21) + frei / 2, w - 14, k->t, fok, rw_wer(k->t), 10);
    if (gr) { yy += 22; text_mitte_passend(mx, yy, 2, 19, 15, S_TUERKIS, k->gr, w - 20); }
    if (u) {
        yy += uz;
        if (!u2) text_mitte_passend(mx, yy, 0, 16, 13, uf, k->unter, w - 20);
        else for (int i = 0; i < un.n; i++) text_mitte(mx, yy + i * 19, 0, u2, uf, un.z[i]);
    }
    rw_kachel_haken(x, y, w, k->haken, rw_gold(v->tab, k));   /* ui_sicher SS3: teilweise gewählt mit eigenem Zeichen */
    if (k->kat == 7) { flaeche r2 = { false, V1(0, 0), 0x6B5520, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 16, &r2); }
}
static void rw_aufn_kachel(const rw_sicht *v, const rw_kachel *k, int x, int y, int w, int h, bool fok)   /* Aufnahme im Raster: Vorschaubild 16:9 ganz, Haken oben rechts */
{
    if (fok) leuchten(x - 3, y - 3, w + 6, h + 6, 14, 18, S_TUERKIS, .45f);
    SDL_Surface *b = k->aufn ? aufn_bild_breit(rw_aufn_e(k->aufn), w) : NULL;
    if (b) surf_rund(b, x, y, w, h, 12);
    else { flaeche d = { true, V1(0x19232E, .85f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 12, &d); int s = h * 3 / 4; rw_symbol(x + (w - s) / 2, y + (h - s) / 2, s, k->kat); }
    if (fok) { flaeche f = { false, V1(0, 0), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x - 3, y - 3, w + 6, h + 6, 15, &f); }
    rt_haken(x + w - 36 - 8, y + 8, 36, k->haken, k->gesp, rw_gold(v->tab, k));   /* ui_sicher SS5 */
}
/* kompakte Zeile 64 wie rt_zeile der Löschseite: Haken links (Schloss, wenn nicht anhakbar), Name, Unterzeile in der Farbe des Zustands, Größe rechts */
static void rw_listzeile(const rw_sicht *v, const rw_kachel *k, int x, int y, int w, bool fok)
{
    int h = RW_LZ_H;
    if (fok) { leuchten(x, y, w, h, 14, 16, S_TUERKIS, .40f); flaeche fl = { false, V1(0x2D73D6, .26f), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    else { flaeche fl = { true, V1(0x19232E, .70f), 0x5B9BF0, .16f, .16f, 2, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    int hs = 32, hx = x + 16;
    rt_haken(hx, y + (h - hs) / 2, hs, k->haken, k->gesp, rw_gold(v->tab, k));   /* ui_sicher SS5: auf der PS5 neuer und angehakt - gold */
    int gw = k->gr && k->gr[0] ? textbreite(2, 22, k->gr) : 0;
    if (gw) text_rechts(x + w - 22, y + h / 2 + 8, 2, 22, k->gesp ? S_GRAU : S_TEXT_W, k->gr);
    int tx = hx + hs + 18;
    /* NEU 2.0 (da_Chris86 26.12.2026 22:43, wie die Löschseite): in der Kachel "Spielstände"/"Trophäen" unter Weiteres steht vor dem Namen das
     * kleine Kachelbild des Spiels (art 0; ohne Bild die Buchstaben des Spiels) - sonst ohne Bildchen (das Bild steht links groß) */
    if (k->art == 0 && (k->kat == 2 || k->kat == 3)) { int zs = h - 16; bild_kachel11(tx, y + 8, zs, 10, rw_bild_e(k->bild), k->kat, k->t ? k->t : "", k->gesp ? .55f : 1.f); tx += zs + 16; }   /* wie rt_zeile d.zb (kacheln.c) */
    int tb = x + w - 22 - (gw ? gw + 24 : 0) - tx;
    uint32_t nf = k->gesp ? S_GRAU : S_TEXT_W;
    /* ui_sicher F9 (wie 1.9 rw_zeile_zeichnen): ein langer Name läuft in der markierten Zeile durch, sonst "…" */
    if (k->unter && k->unter[0]) {
        rw_name(tx, y + 28, 1, 22, 18, nf, k->t, tb, fok);
        text_passend_satz(tx, y + 52, 0, 17, 14, k->uf ? k->uf : S_GRAU, k->unter, tb);
    } else rw_name(tx, y + h / 2 + 8, 1, 22, 18, nf, k->t, tb, fok);
}
static void rw_streifen(const rw_sicht *v, int x, int y, int w)   /* Vorschaubilder der Aufnahmen 16:9, 100 hoch, so viele wie ganz passen */
{
    int th = RW_STR_H - RW_LZ_GAP, tw = th * 16 / 9, gap = 12, n = (w + gap) / (tw + gap); if (n > v->st_n) n = v->st_n;
    for (int i = 0; i < n; i++) {
        int xx = x + i * (tw + gap);
        flaeche d = { false, V1(0x0D1119, .92f), 0x5B9BF0, .20f, .20f, 2, 0, 0 }; flaeche_zeichnen(xx, y, tw, th, 12, &d);
        SDL_Surface *b = aufn_bild_breit(rw_aufn_e(v->st_id[i]), tw);
        if (b) surf_rund(b, xx, y, tw, th, 12);
    }
}
static void rw_liste(const rw_sicht *v)   /* Ebene 1 (mit Überschriften je Bereich) bzw. Ebene 2 (Einträge) - rechte Karte */
{
    int x = RW_LX + 24, w = RW_LW - 48 - 14, y = RW_L_OBEN, unten = RW_L_OBEN + RW_L_H, kv = -99;
    for (int i = 0; i < v->kn; i++) {
        const rw_kachel *k = &v->kz[i];
        bool ueb = v->k_ebene == 1 && (i == 0 || k->kat != kv), st = v->k_ebene == 1 && v->st_n > 0 && v->k_top + i == v->st_i;
        if (y + rw_lz_hoehe(ueb, st) - RW_LZ_GAP > unten) break;
        if (ueb) { text_gesperrt(x + 4, y + 22, 1, 17, S_GRAU2, gross11(kern_kat_name(k->kat)), .16f); y += RW_UEB_H; }
        rw_listzeile(v, k, x, y, w, v->k_top + i == v->k_fok); y += RW_LZ_H + RW_LZ_GAP;
        if (st) { rw_streifen(v, x + 4, y, w - 4); y += RW_STR_H; }
        kv = k->kat;
    }
    if (v->k_ges > v->kn || v->k_top > 0) rw_bildlauf(RW_LX + RW_LW - 16, RW_Y0 + 56, RW_PH - 70, v->k_ges, v->kn, v->k_top);
}
static void rw_raster_zeichnen(const rw_sicht *v, int e)
{
    rw_raster r = rw_raster_von(e, v->k_ges);
    for (int i = 0; i < v->kn; i++) {
        int x = r.ox + (i % r.sp) * (r.tw + r.gap), y = r.oy + (i / r.sp) * (r.th + r.gap);
        if (y + r.th > r.oy + r.oh + 2) break;
        if (e == 0) rw_kachel_zeichnen(v, &v->kz[i], x, y, r.tw, r.th, v->k_top + i == v->k_fok);
        else rw_aufn_kachel(v, &v->kz[i], x, y, r.tw, r.th, v->k_top + i == v->k_fok);
    }
    int lx = e == 0 ? R11_X : RW_LX, lw = e == 0 ? BREITE - 2 * R11_X : RW_LW;
    rw_bildlauf(lx + lw - 16, RW_Y0 + 56, RW_PH - 70, (v->k_ges + r.sp - 1) / r.sp, rw_raster_zeilen(e, v->k_ges), v->k_top / r.sp);
}
/* Info-Karte links (Ebene 1/2) wie rt_info_karte der Löschseite: Bild 16:9, Name, "… zusammen", Aufteilung je Bereich, Herkunft, Kennung,
 * markierter Teil mit Stand der Sicherung/Inhalt (nur ganze Absätze), unten der Zustandskasten */
static void rw_infokarte(const rw_sicht *v, int x, int y, int w, int h)
{
    karte11(x, y, w, h, 20);
    if (!v->k_titel) return;
    int tx = x + 28, bw = w - 56, iy = y + 26, ih = bw * 9 / 16, unten = y + h - 26;
    if (v->k_art && v->k_st && v->k_st[0]) {   /* Zustandskasten unten (wie der Statuskasten der Löschseite) */
        passend sp = einpassen(0, 21, 21, 18, v->k_st, bw - 32 - 36, 3); sp.lh = sp.gr + 6;
        int sh = 28 + sp.z.n * sp.lh, sy = unten - sh;
        uint32_t sf = S_TEXT2; const float *sy_ = SYM_HAKEN; uint32_t ic = S_GRUEN;
        if (v->k_art == 1) gruen11(tx, sy, bw, sh, 14);
        else if (v->k_art == 2) { gold11(tx, sy, bw, sh, 14, 1); sy_ = SYM_NEU; ic = S_GOLD; sf = S_GOLD_T; }
        else if (v->k_art == 3) { flaeche f = { false, V2(135, N_ROT, .22f, 0x2A0D0D, .55f), N_ROT, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = SYM_WARNUNG; ic = N_ROT; sf = 0xFFD0CE; }
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = v->k_art == 5 ? SYM_INFO : SYM_SCHLOSS; ic = S_GRAU; }
        symbol(sy_, tx + 14, sy + sh / 2 - 12, 24, ic);
        for (int i = 0; i < sp.z.n; i++) text(tx + 14 + 24 + 12, sy + 14 + sp.gr - 2 + i * sp.lh, 0, sp.gr, sf, sp.z.z[i]);
        unten = sy - 18;
    }
    SDL_Surface *ab = v->k_aufn && v->k_aufn[0] ? aufn_bild_breit(rw_aufn_e(v->k_aufn), bw) : NULL;
    if (ab) { flaeche fd = { false, V1(0x0D1119, .92f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(tx, iy, bw, ih, 18, &fd); surf_rund(ab, tx, iy, bw, bw * 9 / 16, 18); }
    else if (v->k_bild && v->k_bild[0]) { if (v->k_kat != 7) leuchten(tx, iy, bw, ih, 18, 26, S_TUERKIS, .22f); breitbild11(tx, iy, bw, ih, rw_bild_e(v->k_bild), v->k_kat, v->k_titel); }
    else if (v->k_sym) {   /* NEU 2.0 (22:43): wie die Löschseite - ohne Bild des Spiels das Symbol des Bereichs (rw_kachel_zeichnen art 1) */
        flaeche d = { false, V1(0x0D1119, .92f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, iy, bw, ih, 18, &d);
        const bild11 *b = &b11_sym_k[kat_index11(v->k_kat)];
        if (b->px && b->w > 0) { int bh = ih - 60, bw2 = bh * b->w / (b->h > 0 ? b->h : 1); bild11_zeichnen(b, tx + (bw - bw2) / 2, iy + 30, bw2, bh, 0); }
    }
    else {   /* Runde 2: kein Bild des Titels - Buchstaben auf dunklem Grund (nie eine Aufnahme, kein Bereichssymbol) */
        flaeche d = { false, V1(0x0D1119, .92f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, iy, bw, ih, 18, &d);
        int s = ih - 40; bild_kachel11(tx + (bw - s) / 2, iy + 20, s, s * 11 / 48, NULL, v->k_kat, v->k_ebene == 2 && v->k_unter && v->k_unter[0] ? v->k_unter : v->k_titel, 1.f);   /* Ebene 2: k_unter = Titel */
    }
    int yy = iy + ih + 16;
    passend tp = einpassen(3, 30, 30, 22, v->k_titel, bw, 2); tp.lh = tp.gr + 6;
    for (int i = 0; i < tp.z.n; i++) text(tx, yy + tp.gr - 2 + i * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
    yy += tp.z.n * tp.lh + 4;
    bool gr = v->k_gr && v->k_gr[0];
    if (gr) { text_passend(tx, yy + 22, 2, 22, 18, S_TUERKIS, v->k_ebene == 1 ? a_fmt(fa, T("%s zusammen", "%s in total"), v->k_gr) : v->k_gr, bw); yy += 32; }
    if ((!gr || v->k_ebene == 2) && v->k_unter && v->k_unter[0]) { text_passend(tx, yy + 20, 0, 20, 16, S_GRAU, v->k_unter, bw); yy += 30; }   /* Ebene 2: der Titel; TV-App ohne Größe: die bisherige Unterzeile */
    if (v->k_auft && v->k_auft[0]) {   /* "Spielstände 4,0 GB · Trophäen 91 MB" */
        passend ap = einpassen(0, 19, 19, 16, v->k_auft, bw, 2); ap.lh = ap.gr + 7;
        for (int i = 0; i < ap.z.n; i++) text(tx, yy + ap.gr + i * ap.lh, 0, ap.gr, S_GRAU, ap.z.z[i]);
        yy += ap.z.n * ap.lh + 10;
    }
    if (v->k_herkunft && v->k_herkunft[0]) {   /* Herkunft als Schild wie auf der Löschseite */
        const char *hs = kuerzen(1, 20, v->k_herkunft, bw - 28); int hw = textbreite(1, 20, hs) + 28;
        flaeche hf = { false, V1(0x36D4DC, .12f), S_TUERKIS, .8f, .8f, 2, 0, 0 }; flaeche_zeichnen(tx, yy + 2, hw, 34, 10, &hf);
        text(tx + 14, yy + 2 + 24, 1, 20, S_TEXT_W, hs); yy += 42;
    }
    if (v->k_ken && v->k_ken[0]) { text_passend(tx, yy + 20, 0, 19, 16, S_GRAU2, v->k_ken, bw); yy += 30; }
    if (v->k_teil && v->k_teil[0] && unten - yy >= 42 + 34) {
        zeilen q = umbrechen(1, 22, v->k_teil, bw);   /* 30.12.2026: "Forza Horizon 5 · Trophäen-Liste · für a…" - lange Namen gehen über zwei Zeilen */
        if (q.n > 1 && unten - yy >= 42 + 28 + 34) {
            text(tx, yy + 30, 1, 22, S_TEXT_W, q.z[0]); text(tx, yy + 58, 1, 22, S_TEXT_W, q.n > 2 ? kuerzen(1, 22, VERB(fa, q.z[1], " ", q.z[2]), bw) : q.z[1]); yy += 70;
        } else { text_passend(tx, yy + 30, 1, 22, 18, S_TEXT_W, v->k_teil, bw); yy += 42; }
    }
    else yy += 8;
    k_absatz ab2[RW_KASTEN]; int n = v->k_n > RW_KASTEN ? RW_KASTEN : v->k_n;
    for (int i = 0; i < n; i++) ab2[i] = (k_absatz){ v->k_f[i], v->k_t[i] ? v->k_t[i] : "", S_TEXT_W, NULL };
    /* NEU 2.0 (Auftrag 26.12.2026 Punkt 2, wie 1.9 kasten_zeichnen und die Löschseite rt_info_karte): alle Absätze bleiben erreichbar - passen sie
     * nicht, laufen sie langsam durch (3 s stehen, durchlaufen, 3 s stehen); vorher fielen die unteren still weg */
    int inhalt = rt_absaetze(tx, 0, bw, ab2, n, false), platz = unten - yy, off = 0;
    if (inhalt <= 0) return;
    if (platz < 30) {   /* zu wenig Platz selbst für eine Zeile: dann lieber durchlaufen als weglassen - mindestens eine Zeile */
#ifdef VORSCHAU
        fprintf(stderr, "VORSCHAU INFOKARTE eng platz=%d inhalt=%d\n", platz, inhalt);
#endif
        platz = 30; unten = yy + 30;
    }
    if (inhalt > platz && platz > 30 + 8) { yy += 8; platz -= 8; }   /* gt752 (sichern_ar ref_6): Abstand, damit die durchlaufende Zeile nicht an der Überschrift darüber klebt */
    if (inhalt > platz) {
#ifdef VORSCHAU   /* wie die Löschseite (rt_info_karte): der Text läuft durch - ganz als "~"-Zeilen für den Vergleich mit dem Browser (browser_tv.py) */
        if (vt_texte) for (int i = 0; i < n; i++) { if (ab2[i].frage) fprintf(vt_texte, "~%s\n", gross11(ab2[i].frage)); if (ab2[i].text && ab2[i].text[0]) fprintf(vt_texte, "~%s\n", ab2[i].text); }
#endif
        uint32_t hw = 2166136261u; const char *hq[3] = { v->k_titel, v->k_teil, n ? v->k_f[0] : NULL };   /* fester Schlüssel des Textes (Zeiger wechseln je Bild) */
        for (int i = 0; i < 3; i++) for (const char *q = hq[i] ? hq[i] : ""; *q; q++) { hw ^= (unsigned char)*q; hw *= 16777619u; }
        const void *wer = (const void *)(uintptr_t)(hw | 1u);
        if (wer != kasten_wer) { kasten_wer = wer; kasten_seit = SDL_GetTicks(); }
        off = lauf_versatz(kasten_seit, inhalt - platz + 8, 28, 3000);
        clip_y0 = yy - 2; clip_y1 = unten + 4;   /* gt752: Ausschnitt beginnt unter der Überschrift (vorher yy - 4, direkt an ihren Unterlängen) */
    }
    rt_absaetze(tx, yy - off, bw, ab2, n, true);
    clip_y0 = 0; clip_y1 = 1 << 30;
}
static void rw_kacheln_seite(const rw_sicht *v, int y0, int ph)
{
    int e = v->k_ebene; bool aufn = e == 2 && v->kn > 0 && v->kz[0].kat == 4;
    const char *leer = v->leer_t && v->leer_t[0] ? v->leer_t : v->tab == 0 ? T("Hier gibt es nichts zu sichern.", "There is nothing to back up here.") : T("Davon liegt nichts in der Sicherung.", "None of this is in the backup.");
    int lx = e == 0 ? R11_X : RW_LX, lw = e == 0 ? BREITE - 2 * R11_X : RW_LW;
    if (e > 0) rw_infokarte(v, RW_KX, y0, RW_KW, ph);
    karte11(lx, y0, lw, ph, 20);
    /* Kopfzeile: links was es ist, rechts "Seite x von y", in der Übersicht dazwischen klein, was die Seite tut */
    int sw = v->k_seite && v->k_seite[0] ? textbreite(0, 24, v->k_seite) : 0, iw = 0;
    if (sw) text_rechts(lx + lw - 38, y0 + 40, 0, 24, S_GRAU, v->k_seite);
    if (v->info && v->info[0]) { int mx = lw - 48 - (sw ? sw + 28 : 0); iw = textbreite(0, 24, v->info); if (iw > mx) iw = mx; text_passend(lx + 24, y0 + 40, 0, 24, 18, S_GRAU, v->info, mx); }
    if (e == 0) {
        const char *hw = si_arbeit_unten(v->tab + 1); int hx = lx + 24 + iw + 28, hr = lx + lw - 38 - (sw ? sw + 28 : 0);
        if (hw && hr - hx > 200) text_passend_satz(hx, y0 + 39, 0, 20, 16, S_GRAU2, hw, hr - hx);
    }
    if (v->k_ges == 0) { text_passend(lx + 24, y0 + 100, 0, 24, 18, N_GRAU2, leer, lw - 48); return; }
    if (e == 0 || aufn) rw_raster_zeichnen(v, e); else rw_liste(v);
}
#ifdef ANZEIGE
static int az_statusleiste_tv(int xl, int ty, int th); static int az_statusleiste_min_tv(int th, int smax);   /* anzeige.h: dieselbe Leiste aus tv.stl (fern_tv.h fd_statusleiste) */
#endif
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
    int ty = R11_O + 50 + 20, th = 46, xl = R11_X - 16;   /* xl: rechte Kante der Reiter (NEU t2: Statusleiste daneben) */
    if (!v->laden && v->bn > 0) {
        const char *lab[RW_BER]; int gesamt = 0, grund[RW_BER], nw[RW_BER], nmax = 0;
        for (int i = 0; i < v->bn; i++) {
            char z[48];
            if (v->ber_an[i] && v->ber_n[i] && v->ber_an[i] != v->ber_n[i]) snprintf(z, sizeof z, T("%d von %d", "%d of %d"), v->ber_an[i], v->ber_n[i]);
            else snprintf(z, sizeof z, "%d", v->ber_n[i] ? v->ber_n[i] : v->ber_an[i]);
            lab[i] = a_kopie(fa, z);
            gesamt += 6 + 44 + 8 + textbreite(1, 24, v->ber[i] ? v->ber[i] : "") + 8 + textbreite(2, 24, lab[i]) + 12 + 6;
            grund[i] = 6 + 44 + 8 + textbreite(2, 24, lab[i]) + 12 + 6; nw[i] = textbreite(1, 24, v->ber[i] ? v->ber[i] : "") + 8;
        }
        int l1w = kappe11(0, -100, "L1", 0), frei = BREITE - 2 * R11_X - 2 * (l1w + 8) - 20;
#ifdef ANZEIGE
        int s10 = az_statusleiste_min_tv(th, 10), s11 = az_statusleiste_min_tv(th, 11);
#else
        int s10 = statusleiste11_min(th, 10), s11 = statusleiste11_min(th, 11);
#endif
        /* NEU 2.0 (Prüfung 750 Nr. 8): nie unter der Statusleiste - kompakt auch, wenn sie zu wenig Platz lässt (reiter11_stufe) */
        int stufe = reiter11_stufe(v->bn, grund, nw, v->bi, R11_X + l1w + 8, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(s10), reiter11_grenze(s11), &nmax);
        if (stufe > 0) {   /* F-065: wie rt_reiterleiste */
            for (int i = 0; i < v->bn; i++) { lab[i] = reiter11_kurz(lab[i]); grund[i] = 6 + 44 + 8 + textbreite(2, 24, lab[i]) + 12 + 6; }
            stufe = reiter11_stufe(v->bn, grund, nw, v->bi, R11_X + l1w + 8, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(s10), reiter11_grenze(s11), &nmax);
        }
        if (stufe == 0 && gesamt > frei) stufe = 1;   /* wie bisher: viele Bereiche */
#ifdef VORSCHAU
        if (vt_texte) fprintf(vt_texte, "#RT stufe=%d\n", stufe);   /* NEU 2.0 (Prüfung 751 Nr. 5): Reiter-Stufe für den Vergleich mit dem Browser (browser_tv.py) */
#endif
        int bx = R11_X, bcy = ty + th / 2;
        bx += kappe11(bx, bcy, "L1", S_TEXT2) + 8;
        for (int i = 0; i < v->bn; i++) {
            int kk = v->ber_k[i]; bool akt = i == v->bi, jb = kk == 7, name = stufe == 0 || akt;
            const char *bn = v->ber[i] ? v->ber[i] : ""; if (name && akt && stufe == 2) bn = kuerzen(1, 24, bn, nmax);
            int w = 6 + 44 + 8 + (name ? textbreite(1, 24, bn) + 8 : 0) + textbreite(2, 24, lab[i]) + 12;
            if (akt) {
                if (jb) { leuchten(bx, ty, w, th, th / 2, 18, S_GOLD, .45f); rund(bx, ty, w, th, th / 2, S_GOLD); }
                else { leuchten(bx, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(bx, ty, w, th, th / 2, S_BLAU); }
                { flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(bx + 6, bcy - 17, 44, 34, 12, &d); }
            } else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(bx, ty, w, th, th / 2, &f); }
            const bild11 *b = &b11_sym_k[kat_index11(kk)];
            if (b->px && b->w > 0 && b->h > 0) { int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; } bild11_zeichnen(b, bx + 10 + (36 - bw) / 2, bcy - bh / 2, bw, bh, 0); }
            int tx = bx + 6 + 44 + 8; uint32_t nf = akt ? (jb ? 0x241A05 : S_TEXT_W) : (jb ? S_GOLD : S_TEXT);
            if (name) { text(tx, gl11(ty, th, 24), 1, 24, nf, bn); tx += textbreite(1, 24, bn) + 8; }
            text(tx, gl11(ty, th, 24), 2, 24, akt ? nf : S_GRAU, lab[i]);
            bx += w + 6;
        }
        xl = bx + 20 + kappe11(bx + 20, bcy, "R1", S_TEXT2);
    }
#ifdef ANZEIGE
    az_statusleiste_tv(xl, ty, th);
#else
    statusleiste11(xl, ty, th);
#endif
    /* NEU 2.0 (Spez Punkt 1): Konsole, Laufwerke, Kopplung, Jailbreak - wie beim Bereinigen */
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
    } else if (v->kacheln) rw_kacheln_seite(v, y0, ph);   /* NEU 2.0 (Spez "Liste in der geöffneten Kachel") */
    else if (v->ges == 0) {   /* NEU t2: nichts da (keine Sicherung, kein Ziel, Nachschauen fehlte) - eine Karte über die ganze Breite, ohne leere Spalte */
        karte11(R11_X, y0, BREITE - 2 * R11_X, ph, 20);
        text_passend(R11_X + 24, y0 + 56 + 40, 0, 24, 18, N_GRAU2, v->leer_t && v->leer_t[0] ? v->leer_t : v->tab == 0 ? T("In diesem Bereich gibt es nichts zu sichern.", "There is nothing to back up in this area.")
                     : T("In diesem Bereich liegt nichts in der Sicherung.", "There is nothing from this area in the backup."), BREITE - 2 * R11_X - 48);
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
    if (v->kacheln && !v->laden) {   /* NEU 2.0 (N6): wie beim Bereinigen - Kachel öffnen, Haken, ganze Kachel, Reiter */
        /* NEU 2.0 (h3, da_Chris86 26.12.2026 18:50 "alles ein-aus" wie 1.9): Übersicht □ = Alle an/aus (alle Kacheln des Reiters), geöffnete
         * Kachel □ = Ganze Kachel an/aus, geöffneter Teil □ = Alle an/aus (dieser Teil) - □ steht gleich nach ✕ wie △ auf der Löschseite */
        fl_knopf kt[7] = {
            { KN_X, NULL, v->k_ges <= 0 ? NULL : v->k_ebene == 0 ? T("Kachel öffnen", "Open tile") : v->k_auf ? T("Öffnen", "Open") : T("Haken an/aus", "Tick on/off") },
            { KN_QUADRAT, NULL, v->k_ges <= 0 ? NULL : v->k_ebene == 1 ? T("Ganze Kachel an/aus", "Whole tile on/off") : T("Alle an/aus", "All on/off") },
            { -2, NULL, v->quadrat },   /* NEU 2.0 (Punkt 3): auch auf der Zeile eines Teils mit einem Eintrag (sk_taste T_RECHTS Ebene 1) */
            { -1, "L1R1", v->bn < 2 ? NULL : T("Reiter", "Tab") }, { -1, "L2R2", v->k_seite ? T("Seite", "Page") : NULL },
            { KN_O, NULL, v->k_ebene > 0 ? T("Zurück", "Back") : T("Schließen", "Close") }, { 0, NULL, NULL } };
        fuss_liste11(kt, 6, zb, SYM_KN_DREIECK, tun);
        hinweis_ueber = FUSS11_Y - 16; fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2; fuss11(NULL, 0, NULL);
        return;
    }
    fl_knopf tn[7] = {
        { KN_X, NULL, v->laden || v->ges <= 0 ? NULL : T("Haken an/aus", "Tick on/off") },
        { v->teile == 3 ? -3 : v->teile == 2 ? -2 : 0, NULL, v->laden ? NULL : v->teile == 3 ? T("Zurück zum Block", "Back to block") : v->teile == 2 ? T("Teile wählen", "Choose parts") : NULL },
        { -2, NULL, v->laden || v->teile == 2 ? NULL : v->quadrat },
        { -1, "L1R1", v->laden || v->bn < 2 ? NULL : T("Bereich", "Area") }, { -1, "L2R2", v->laden || v->ges <= 0 ? NULL : T("Seite", "Page") },
        { KN_QUADRAT, NULL, v->laden || v->ges <= 0 ? NULL : T("Alle an/aus", "All on/off") },
        { KN_O, NULL, T("Schließen", "Close") } };
    fuss_liste11(tn, 7, v->laden ? NULL : zb, SYM_KN_DREIECK, tun);
    hinweis_ueber = FUSS11_Y - 16;
    fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;
    fuss11(NULL, 0, NULL);   /* nur kurze Meldung und Halten-Balken */
}
#endif
