/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Seite Sichern und Wiederherstellen.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== 1.9 (Umbau 19.12.2026): Seite "Sichern & Wiederherstellen"
 * da_Chris86 18.12.2026 23:31 (ELF auf der .102): Die Tafel mit vier Wegen (Jetzt sichern, Fehlendes zurückholen, Selbst auswählen,
 * Jailbreak-Schalter) gab keine Kontrolle, was gesichert und was zurückgeholt wird; "Selbst auswählen" zeigte die alte Ladeseite (Kopf
 * "Noch einmal prüfen / Löschen"), keine Kachelbilder, ✕ auf dem Jailbreak-Schalter "kommt überall", mit offener Tafel ruckelte die App.
 * Jetzt EINE Seite (Touchpad oder Optionen), zwei Reiter (← →), Bedienung wie die Löschliste (rueckwahl.h zeichnet):
 *   Sichern      - alles, was gesichert werden kann (kern_sicherung_sicherbar, auch Jailbreak - der ist nicht vorangehakt), nach Spielen/Apps
 *   Zurückholen  - was in der Sicherung liegt (ablauf_selbst_zurueck - der Arbeitsfaden wartet in ui_rueck, bis △ oder ○)
 * ↑↓ Zeile, ✕ Haken (auf dem Kopf der ganze Block), L1/R1 Bereich, L2/R2 seitenweise, △ Sichern bzw. Zurückholen, ○/Touchpad schließen.
 * Fehlt das Nachschauen bzw. die Liste der Sicherung, startet die Seite es selbst und zeigt den Fortschritt in der Mitte - ohne Bewegung,
 * und gezeichnet wird nur, wenn sich etwas ändert. */
#include "../rueckwahl.h"
#include "../sichern_lauf.h"   /* NEU 1.9 (19.12.2026): Seite "Wird gesichert/zurückgeholt" */
static bool si_offen = false; static int sp_tab = 0;
static bool sp_such_versucht, sp_rueck_versucht;   /* je Öffnen einmal von selbst starten - nicht endlos, wenn es nicht klappt */
static const char *sp_rueck_leer;                  /* Reiter Zurückholen ohne Liste: warum (fester Text) */
static int sp_nach;                                /* 1.9: nach dem Ende des wartenden Zurückholens sichern (AUF_SICHERN + 1) */
static int sp_wieder;                              /* nach Sichern/Zurückholen und der Meldung die Seite wieder öffnen (Reiter + 1) - man sieht den neuen Stand */
static bool sp_auto;                               /* 1.9 (.102 20.12.2026): von selbst geöffnet und der Überblick fehlte noch - kommt er mit "es fehlt etwas", auf "Zurückholen" */
typedef struct { int kat; const char *block, *text, *bild; int zustand; bool *wahl; const char *schl; long long bytes, zeit; int dn; ablauf_rueck *rz; const char *aufn; const char *kid; int knr; bool inst; } gz;   /* kid/knr: Konto vom Kern (Runde 2) */   /* eine Zeile beider Reiter; 1.9 (UI 19.12.): Größe, Zeit des gesicherten Stands, Dateien */
/* Prüfung 698 (P3-2): abgehakte Einträge beim Sichern (Schlüssel) - nach jedem Ablauf wird die Liste neu gebaut, die Haken des Nutzers bleiben */
static char **sw_aus; static int sw_aus_n, sw_aus_cap;
/* NEU 1.9 (da_Chris86 22.12.2026 19:02-19:06): vorangehakt nur, was sicher wertvoll ist - Apps, Spielstände, Trophäen, Bilder & Videos.
 * Unter Spiele (Homebrew, auch Spiele-Nachbauten - technisch nicht von Apps zu unterscheiden) und Sonstiges (Reste, Unklares) nur angeboten,
 * Jailbreak wie bisher nur auf Wunsch. Vom Vorgabewert abweichend gemerkt: "aus" bei vorangehakten, "+" bei angehakten anderen. */
/* 1.9 (da_Chris86 22.12.2026 22:47: "dass nichts automatisch angewählt ist. Das soll der User selber machen"): ersetzt die Vorgabe von 19:02 -
 * beim Öffnen ist nichts angehakt; was der Nutzer anhakt, merkt sich die Seite als "+" (□ hakt einen ganzen Bereich an) */
static bool sw_vorgabe_an(int kat) { (void)kat; return false; }
static int sw_aus_finde(const char *s) { for (int i = 0; s && i < sw_aus_n; i++) if (!strcmp(sw_aus[i], s)) return i; return -1; }
static void sw_aus_setzen(const char *s, bool aus)
{
    int i = sw_aus_finde(s); if (!s) return;
    if (aus && i < 0) {
        if (sw_aus_n >= sw_aus_cap) { int c = sw_aus_cap ? sw_aus_cap * 2 : 64; char **x = realloc(sw_aus, sizeof(char *) * (size_t)c); if (!x) return; sw_aus = x; sw_aus_cap = c; }
        char *d = strdup(s); if (d) sw_aus[sw_aus_n++] = d;
    } else if (!aus && i >= 0) { free(sw_aus[i]); sw_aus[i] = sw_aus[--sw_aus_n]; }
}
/* Prüfung 698 (P3-3): so groß wie nötig - vorher feste 4096 Zeilen, darüber wurde still nicht gesichert bzw. unsichtbar zurückgeholt */
static gz *SWZ; static int SWn = 0, SWcap = 0, sw_fuer = -1; static arena *swa;
static int sw_vs = -1, sw_ort = -1; static bool sw_vs_ok; static long long sw_frei;   /* 1.9 (UI 19.12.): Stand des Vergleichs, mit dem die Zeilen gebaut sind */
static bool gz_platz(gz **f, int *cap, int n) { if (n <= *cap) return true; int c = n + 256; gz *x = realloc(*f, sizeof(gz) * (size_t)c); if (!x) return false; *f = x; *cap = c; return true; }
static struct { volatile bool offen; ablauf_rueck *z; int n; bool fertig, ok; int nr; } RW;
static gz *RWG; static int RWGn = 0, RWGcap = 0, rwg_fuer = -1; static arena *rwa;
typedef struct { int ber[RW_BER], bn, bi, f, top; int fb, ft; } gz_ansicht;   /* 20.12.2026: fb Kopf des markierten Blocks (Index in sp_z), ft markierter Teil (-1 = Kopf) */
static gz_ansicht SPV[2];
typedef struct { int i; bool kopf, teil; } rw_r;
static rw_r *RWZ; static int RWZn, RWZcap;
static const int SP_ORDNUNG[] = { 1, 6, 2, 3, 4, 5, 7 };   /* wie Bereinigen (da_Chris86 20.12.2026 10:37): Spiele, Apps, Spielstände, Trophäen, Bilder & Videos, Sonstiges, Jailbreak */
static int sp_rang(int kat) { for (int i = 0; i < 7; i++) if (SP_ORDNUNG[i] == kat) return i; return 7; }
static gz *sp_z(void) { return sp_tab ? RWG : SWZ; }
static int sp_n(void) { return sp_tab ? (RW.offen ? RWGn : 0) : SWn; }
static gz_ansicht *sp_v(void) { return &SPV[sp_tab]; }
/* über einer Frage (Ziel wählen, USB oder M.2, "Neueres überschreiben?", Meldungen) liegt die Seite nicht - die Frage kommt zuerst */
static bool sp_ueber(void) { return si_offen && (G.art == D_KEINER || G.beantwortet); }
static void rw_ende(bool ok)
{
    pthread_mutex_lock(&G.m); RW.ok = ok; RW.fertig = true; RW.offen = false; pthread_cond_broadcast(&G.c); pthread_mutex_unlock(&G.m);
    if (!ok) sp_rueck_versucht = false;   /* abgebrochen: beim nächsten Mal neu laden */
    neu_zeichnen();
}
static int sk_tab_fuer;   /* Prüfung 748 P2-3: Vorab-Erklärung, festgelegt bei den Kacheln (NEU 2.0 N6) */
static void sk_zuruecksetzen(void);   /* ui_sicher SS9: steht bei den Kacheln */
static void sp_oeffnen(int tab)   /* tab -1: von selbst - fehlt etwas aus der Sicherung auf der PS5 (nach einer Bereinigung), gleich "Zurückholen" */
{
    /* Prüfung 728 (P2): beim Öffnen ist nichts angehakt - auch nicht, was in dieser Sitzung schon einmal angehakt war (sonst hebelt "+" den Schutz
     * nach einer Bereinigung aus) */
    for (int i = 0; i < sw_aus_n; i++) free(sw_aus[i]);
    sw_aus_n = 0;
    {   /* NEU 1.9 (da_Chris86 21.12.2026 18:39, Rückmeldungen 1.8: die Hälfte ohne USB-Laufwerk): ohne USB-Laufwerk und ohne M.2 gibt es kein
         * Ziel - statt einer leeren Seite ein kurzer Hinweis (Fernseher, App, Browser). Gilt für jeden Weg hierher (Touchpad, Optionen, Browser). */
        long long fr = 0, ge = 0, fr2 = 0, ge2 = 0;
        bool ziel = (plattform_speicher(3, &fr, &ge) && ge > 0) || (plattform_speicher(1, &fr2, &ge2) && ge2 > 0);
        if (!ziel) {
            kurz(T("Zum Sichern und Wiederherstellen wird ein USB-Laufwerk oder eine M.2-SSD benötigt.", "Backing up and restoring needs a USB drive or an M.2 SSD."));
            hinweis_dauer(6000);
            return;
        }
    }
    sp_auto = false; siu_veraltet();   /* F-043: seit dem Nachschauen ein Laufwerk an- oder abgesteckt */
    if (tab < 0) { pthread_mutex_lock(&siu_m); tab = siu_bereinigt() ? 1 : 0; sp_auto = !siu_da; pthread_mutex_unlock(&siu_m); }
    protokoll_offen = false; optionen_offen = false; fern_info_offen = false; RM.offen = false;
    si_offen = true; sp_tab = tab; sp_such_versucht = sp_rueck_versucht = false; sp_rueck_leer = NULL; vs_versucht = -1;
    vs_fuer = -1;   /* Prüfung 709 P2-3: bei jedem Öffnen frisch vergleichen - ein Spielstand kann sich seitdem geändert haben */
    sk_tab_fuer = -1;   /* Prüfung 748 P2-3: Kacheln neu aufbauen - geöffnete Kachel/Teil nur über den gemerkten Schlüssel wiederfinden */
    sk_zuruecksetzen();   /* ui_sicher SS9 (1.9 app.c:7244/7300: jedes Öffnen baute die Liste neu, erster Bereich, nichts aufgeklappt): Übersicht, erster Reiter mit Kacheln */
    neu_zeichnen();
}
static void sp_schliessen(void)
{
    pthread_mutex_lock(&G.m); si_offen = false; pthread_mutex_unlock(&G.m);   /* Prüfung 698 (P3-4): vor rw_ende - ui_rueck prüft si_offen unter G.m */
    if (RW.offen) rw_ende(false);
    if (G.beschaeftigt && (auftrag_jetzt == AUF_ZURUECK || auftrag_jetzt == AUF_VORSCHAU) && A.abbrechbar) { K->abbruch = true; ui_log(NULL, TP("Seite Sichern & Wiederherstellen geschlossen – Laden bzw. Vergleichen abgebrochen.", "Back up & restore page closed – loading or comparing cancelled.")); }   /* Laden/Vergleichen: nicht weiter */
    si_offen = false; neu_zeichnen();
}

/* Zeilen sortiert: Bereich, Name des Spiels/der App, Text - so stehen die Teile eines Blocks zusammen, der Kopf ist die erste Zeile */
static int gz_vgl(const void *x, const void *y)
{
    const gz *a = x, *b = y;
    int r = sp_rang(a->kat) - sp_rang(b->kat); if (r) return r;
    r = strcasecmp(a->block ? a->block : "", b->block ? b->block : ""); if (r) return r;
    return strcasecmp(a->text ? a->text : "", b->text ? b->text : "");
}
static bool gz_block(const gz *a, const gz *b) { return a->kat == b->kat && a->block && b->block && a->block[0] && !strcmp(a->block, b->block); }
static const char *sp_zeile(arena *ar, const eintrag *f)   /* wie in der Löschliste, ohne Ort vorne (wie die Sicherung sie merkt) */
{
    const char *t = kern_zeile_anzeige(ar, f);   /* NEU 2.0 (B8): Kontoname statt "Konto N" */
    for (int o = ORT_M2; o <= ORT_USB_LAUFWERK; o++) { const char *v = kern_ort_vorsatz(o); size_t l = v ? strlen(v) : 0; if (l && !strncmp(t, v, l)) return t + l; }
    return t;
}
/* Reiter Sichern: aus der Liste des letzten Nachschauens (Hauptfaden) */
static void sw_bauen(void)
{
    if (swa) arena_frei(swa);
    swa = arena_neu(); SWn = 0; sw_fuer = such_nr;
    /* 1.9 (.102 20.12.2026): fehlt etwas aus der Sicherung auf der PS5 (nach einer Bereinigung), ist "geändert" oft nur frisch angelegt
     * (leere Einstellungen nach dem Neustart) - vorangehakt würde △ den guten Stand in der Sicherung ersetzen. Dann nur auf Wunsch. */
    pthread_mutex_lock(&siu_m); bool sw_fehlt = siu_bereinigt() || (siu_da && SIU.zu_unterbrochen); pthread_mutex_unlock(&siu_m);   /* Prüfung 715 P2-3: auch nach einem unterbrochenen Zurückholen */
    sw_vs = vs_nr; sw_vs_ok = vs_fuer == such_nr && VS.ok; sw_frei = VS.frei; sw_ort = VS.ort;
    if (!gz_platz(&SWZ, &SWcap, K->Funde.n)) return;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i];
        if (!kern_sicherung_sicherbar(K, f, true)) {
            /* NEU 1.9 (Härtetest .102 19.12.2026): eine Spiel-Homebrew nie still weglassen - der Grund steht im Protokoll */
            if ((f->Kat != 1 || f->Art == ART_SM_DATEI) && kern_sicherung_grund()[0] && !strstr(kern_sicherung_grund(), "cache") && !strstr(kern_sicherung_grund(), "Zwischenspeicher"))   /* Prüfung 724 (P3): auch die neuen Gründe (nicht Spiele und Zwischenspeicher - zu viele Zeilen bei jedem Öffnen) */
                kern_melde(K, VERB(swa, T("Sichern: nicht angeboten – ", "Backup: not offered – "), kern_zeile(swa, f), " (", kern_sicherung_grund(), ")"));
            continue;
        }
        const eintrag *k = kern_kopf_von(K, f, f->Kat);
        const char *bk = bild_zeile(f);
        const char *schl = kern_sicherung_schluessel(swa, f);
        f->SiWahl = sw_vorgabe_an(f->Kat) && !f->Jailbreak && sw_aus_finde(schl) < 0;   /* vorangehakt alles außer Jailbreak (Entwurf 16.12.2026) und dem, was der Nutzer abgehakt hat */
        if ((!sw_vorgabe_an(f->Kat) || f->Jailbreak) && sw_aus_finde(VERB(swa, "+", schl)) >= 0) f->SiWahl = true;   /* Jailbreak: vom Nutzer angehakt */
        const char *zt = sp_zeile(swa, f);
        if (f->Kat == 1 && f->Art == ART_SM_DATEI) {   /* NEU 1.9 (22.12.2026): unter Spiele wird nur Homebrew gesichert - ihr Ordner ist ein Programmordner */
            /* Prüfung 723 (P3): erst die Form mit Strich (" – game file": es/pt/fr übersetzen sie anders als "game file") */
            const char *sd = T(" – Spieldatei", " – game file"), *ne = VERB(swa, " – ", T("Programmordner", "program folder")), *x = strstr(zt, sd);
            if (!x) { sd = T("Spieldatei", "game file"); ne = T("Programmordner", "program folder"); x = strstr(zt, sd); }
            if (x) { size_t a0 = (size_t)(x - zt); zt = VERB(swa, a_kopie_n(swa, zt, a0), ne, x + strlen(sd)); }
        }
        SWZ[SWn++] = (gz){ f->Kat, kern_name(swa, k ? k : f), zt, bk ? a_kopie(swa, bk) : NULL, 0, &f->SiWahl, schl };
        if (f->AufnBild) SWZ[SWn - 1].aufn = a_kopie(swa, f->AufnBild);   /* NEU t2 (26.12.2026): Vorschaubild der Aufnahme (Raster, Streifen) */
        if (f->KontoNr > 0 && f->Konto) { SWZ[SWn - 1].kid = a_kopie(swa, f->Konto); SWZ[SWn - 1].knr = f->KontoNr; }   /* Runde 2: Konto vom Kern (auch Aufnahmen, av_content.db) */
        for (int j = 0; sw_vs_ok && j < VS.n; j++) if (!strcmp(VS.e[j].schluessel, schl)) {   /* 1.9 (UI 19.12.): neu/geändert/gesichert, Größe */
            gz *g = &SWZ[SWn - 1]; g->zustand = VS.e[j].zustand; g->bytes = VS.e[j].bytes; g->zeit = VS.e[j].zeit; g->dn = VS.e[j].dateien;
            if (sw_fehlt && g->zustand == SI_ANDERS && f->Kat != 7 && sw_aus_finde(VERB(swa, "+", schl)) < 0) f->SiWahl = false;   /* Prüfung 712 P3-8: selbst angehakt bleibt */
            break;
        }
    }
    qsort(SWZ, (size_t)SWn, sizeof *SWZ, gz_vgl);
    gz_ansicht *v = &SPV[0]; memset(v, 0, sizeof *v); v->fb = v->ft = -1;
    for (int o = 0; o < 7 && v->bn < RW_BER; o++) for (int i = 0; i < SWn; i++) if (SWZ[i].kat == SP_ORDNUNG[o]) { v->ber[v->bn++] = SP_ORDNUNG[o]; break; }
}
/* 1.9 (da_Chris86 19.12.2026): Spielstände haben zwei Stände - Größe/Zeit des gewählten (□ wechselt) */
static void sp_stand_zahlen(gz *g)
{
    g->bytes = 0; g->dn = 0; g->zeit = 0;
    if (!g->rz || !g->rz->e || g->rz->e->sn <= 0) return;
    /* NEU 2.0 (Prüfung 752 "Schon da + Stand davor"; in 1.9 blieb der Zustand des neuesten Stands stehen - "Schon da – bleibt, wie es ist", obwohl
     * der ältere Stand geschrieben wurde): der Zustand gilt für den gewählten Stand (Kern: ablauf_rueck_zustand); gesperrte Zeilen bleiben gesperrt */
    if (!RW_GESPERRT(g->zustand)) g->zustand = ablauf_rueck_zustand(g->rz);
    int k = g->rz->stand > 0 && g->rz->stand < g->rz->e->sn ? g->rz->stand : 0;
    const si_stand *s = &g->rz->e->s[k];
    g->zeit = s->zeit;
    for (int j = 0; j < s->dn; j++) if (!s->d[j].ordner) { g->bytes += s->d[j].groesse; g->dn++; }
}
/* Reiter Zurückholen: die Zeilen, die der Arbeitsfaden hingelegt hat (ui_rueck), mit Bild - im Hauptfaden (Bilder und Liste gehören ihm) */
/* NEU 2.0 (da_Chris86 26.12.2026 22:29, .43: Kachel "pldmgr/pay..." neben "etaHEN_2.5B.bin"): aeltere Sicherungen merkten sich bei Programmen
 * im Ordner eines Payload-Verwalters den rohen Pfad ("pldmgr/payloads/repo/etahen  (heruntergeladen)") als Zeile und als Block. Wie beim
 * Bereinigen (kern_art.c: 1.3 HochName, 2.0 RepoDatei): ist der Eintrag heute da, Name und Block von heute (dieselbe Zuordnung wie auf der
 * Loeschseite); sonst heisst er wie seine EINE Programmdatei in der Sicherung. Nur Anzeige; die naechste Sicherung speichert die Namen
 * ohnehin neu (ablauf_sichern.c, D4). Keine Zuordnung ueber Namen hier. */
static bool rw_roh_name(const char *s) { return s && h_m(s, "^[ ]*(– )?[^/ ]+/payloads/(repo|local)/"); }
static void rw_name_neu(const si_eintrag *e, const eintrag *heute, const char **rb, const char **rt)
{
    if (heute) {
        const eintrag *k = kern_kopf_von(K, heute, heute->Kat), *h = k ? k : heute;
        *rb = h->AufnSpiel && h->BlockName ? h->BlockName : kern_name(rwa, h);
        *rt = sp_zeile(rwa, heute);
        return;
    }
    if (e->sn <= 0) return;
    const si_stand *s = &e->s[0]; const char *pn = NULL; int n = 0;
    for (int j = 0; j < s->dn; j++) if (!s->d[j].ordner && s->d[j].pfad && h_m(s->d[j].pfad, "(?i)[.](elf|bin)$")) { pn = s->d[j].pfad; n++; }
    if (n != 1) return;
    const char *bn = strrchr(pn, '/'); bn = bn ? bn + 1 : pn;
    bool hoch = strstr(e->schluessel, "/payloads/local/") != NULL;
    htreffer hv = h_mt(rwa, e->schluessel, "/user/data/([^/]+)/payloads/");
    const char *wo = !hv.ok ? NULL : !strcmp(hv.gr[1], "pldmgr") ? T("im Payload Manager", "in Payload Manager") : hv.gr[1];
    const char *hz = T("  (heruntergeladen)", "  (downloaded)"); while (*hz == ' ') hz++;
    *rb = a_kopie(rwa, bn);
    *rt = hoch ? VERB(rwa, bn, T(" – von dir hochgeladen", " – uploaded by you"), wo ? VERB(rwa, " (", wo, ")") : "")
               : VERB(rwa, bn, wo ? VERB(rwa, " – ", wo, " ") : " ", hz);
}
static void rwg_bauen(void)
{
    if (rwa) arena_frei(rwa);
    rwa = arena_neu(); RWGn = 0; rwg_fuer = RW.nr;
    int fn = GESUCHT ? K->Funde.n : 0;
    /* F-111 (.44, 01.01.2027: 203 MB beim Zurückholen von 1.200 Einträgen; am PC mit 617 Einträgen 2,8 GB): was nur zum Suchen gebraucht wird, liegt in ta und ist am Ende
     * wieder frei; die Namen der Einträge von heute werden einmal gerechnet statt für jeden Eintrag der Sicherung neu */
    arena *const ta = arena_neu();
    const char **fs = fn ? a_hole(ta, sizeof(char *) * (size_t)fn) : NULL;   /* Schlüssel der Einträge von heute */
    mtab fs_da = mt_neu(false), nt = mt_neu(false); bool nt_da = false;   /* Schlüssel, die es heute gibt; Name -> Kennung des Kopfs */
    for (int j = 0; j < fn; j++) { fs[j] = kern_sicherung_sicherbar(K, K->Funde.e[j], true) ? kern_sicherung_schluessel(ta, K->Funde.e[j]) : NULL; if (fs[j]) mt_setze(ta, &fs_da, fs[j], (void *)1); }
    mtab inst_t = mt_neu(false);   /* NEU 2.0 (.43): Kennungen der heute installierten Titel (Kachel im PS5-Menü) - Zustand über Kennung, nie über Namen */
    for (int j = 0; j < fn; j++) { const eintrag *fj = K->Funde.e[j]; if (fj->KachelId && fj->KachelId[0]) mt_setze(ta, &inst_t, fj->KachelId, (void *)1); }
    if (!gz_platz(&RWG, &RWGcap, RW.n)) { arena_frei(ta); return; }
    for (int i = 0; i < RW.n; i++) {
        si_eintrag *e = RW.z[i].e; const char *bk = NULL, *au = NULL, *ki = NULL; int kn = 0; const eintrag *heute = NULL;
        if (strstr(e->schluessel, "/trophy/data/sce_trop")) continue;   /* NEU 1.9 (19.12.2026): den Gesamtzähler wählt PS5 Cleanup selbst (ablauf_wiederherstellen) */
        for (int j = mt_hat(&fs_da, e->schluessel) ? 0 : fn; j < fn && !bk; j++) if (fs[j] && !strcmp(fs[j], e->schluessel)) {   /* 1. derselbe Eintrag ist heute auf der PS5 */
            const eintrag *f = K->Funde.e[j]; bk = bild_zeile(f);
            heute = f; au = f->AufnBild;   /* NEU t2: die Aufnahme ist heute noch auf der PS5 - ihr Vorschaubild */
            if (f->KontoNr > 0) { ki = f->Konto; kn = f->KontoNr; }   /* Runde 2: und ihr Konto */
        }
        if (!bk && e->kat == 3) {   /* F-050: mehrere Trophäen-Listen desselben Spiels in der Sicherung - jede mit ihrem eigenen Bild */
            const char *np = strstr(e->schluessel, "NPWR"); size_t vl = np ? (size_t)(np - e->schluessel) : 0; bool mehr = false;
            for (int j = 0; j < RW.n && np && e->block && !mehr; j++) {
                const si_eintrag *o = RW.z[j].e;
                mehr = o != e && o->kat == 3 && o->block && !strcmp(o->block, e->block) && !strncmp(o->schluessel, e->schluessel, vl) && !strncmp(o->schluessel + vl, "NPWR", 4) && strncmp(o->schluessel + vl, np, 12);
            }
            if (mehr && strlen(np) >= 12) bk = a_kopie_n(ta, np, 12);
        }
        /* 2. Kennung im Pfad (Spielstand, App, Aufnahmen). 1.9 (da_Chris86 22.12.2026 21:48, .23 und .102: Trophäen, Bilder & Videos ohne
         * Kachelbild): Sonys eigene Kennungen überspringen - bei Aufnahmen steht vorne die Galerie (NPXS40087), bei Trophäen die Liste (NPWR...) */
        if (!bk) { htreffer m = h_mt(ta, e->schluessel, "(?<![A-Z])(?!NP(?:XS|WR)\\d)([A-Z]{4}\\d{5})"); if (m.ok) bk = m.gr[1]; }
        if (!bk && e->block && e->block[0]) {   /* 3. ein Spiel/eine App gleichen Namens ist heute da (Trophäen: das Spiel) - der erste mit Bild zählt */
            for (int j = nt_da ? fn : 0; j < fn; j++) {
                const eintrag *f = K->Funde.e[j]; if (kern_kopf_von(K, f, f->Kat)) continue;
                const fd_stand st = fd_merken(); const char *n = kern_name(fa, f), *kb = mt_hat(&nt, n) ? NULL : bild_kennung(f);
                if (kb) mt_setze(ta, &nt, n, a_kopie(ta, kb));
                fd_zurueck(st);
            }
            nt_da = true; bk = mt_hole(&nt, e->block);
        }
        for (int j = 0; j < RW.n && !bk && e->kat == 3 && e->block && e->block[0]; j++) {   /* 3b. 1.9 (.102 22.12.2026, DRIVECLUB/HEAVY RAIN/L.A. Noire
             * nach "Alles bereinigen"): Spiel und Trophäen-Datei weg - die Kennung aus Spielständen oder Aufnahmen desselben Spiels in der Sicherung
             * ("HEAVY RAIN™, nicht mehr auf der Konsole", "Aufnahmen von HEAVY RAIN™ (CUSA02356, …)"); der Name muss dort ganz stehen ("… V" ≠ "… VI") */
            const si_eintrag *o = RW.z[j].e; if (o == e || (o->kat != 2 && o->kat != 4) || !o->block) continue;
            const char *p = strstr(o->block, e->block); size_t bl = strlen(e->block);
            if (!p || (p > o->block && p[-1] != ' ') || (p[bl] && p[bl] != ',' && p[bl] != ' ' && p[bl] != '(')) continue;
            htreffer m = h_mt(ta, o->schluessel, "(?<![A-Z])(?!NP(?:XS|WR)\\d)([A-Z]{4}\\d{5})"); if (m.ok) bk = m.gr[1];
        }
        if (!bk) {   /* 4. Spiel unter anderem Namen oder nicht mehr da: Kachel zur Trophäen-Kennung (npbind.dat), sonst Bild aus der Trophäen-Datei
                      * (Prüfung 726: Kennung samt _00, wie bild_kennung_in) */
            htreffer m = h_mt(ta, e->schluessel, "(NPWR\\d{5}_\\d{2})");
            if (m.ok) bk = K && mt_hat(&K->NPWR_KACHEL, m.gr[1]) ? (const char *)mt_hole(&K->NPWR_KACHEL, m.gr[1]) : m.gr[1];
        }
        /* NEU 2.0 (B8); Zusatz 752 D: Aufnahmen - Konto wie heute auf der PS5 (f->Konto), sonst aus der Kontoangabe der Sicherung */
        const char *t = !(e->text && e->text[0]) ? e->schluessel : ki && strlen(ki) == 8 && !strstr(e->schluessel, "/user/home/") ? kern_text_konto(rwa, e->text, VERB(rwa, "/user/home/", ki, "/")) : ablauf_text_konto(rwa, e);
        while (*t == ' ') t++;
        if (!strncmp(t, "– ", strlen("– "))) t += strlen("– ");   /* ältere Sicherungen: Protokollzeile mit Einrückung */
        const char *rb = e->block && e->block[0] ? e->block : t;
        if (rw_roh_name(rb) || rw_roh_name(t)) rw_name_neu(e, heute, &rb, &t);   /* NEU 2.0 (.43 22:29) */
        RWG[RWGn++] = (gz){ e->kat, rb, t, bk ? a_kopie(rwa, bk) : NULL, RW.z[i].zustand, &RW.z[i].wahl, e->schluessel };
        RWG[RWGn - 1].rz = &RW.z[i];
        if (RW.z[i].kein_konto) RWG[RWGn - 1].zustand = RW_KONTO_WEG; if (bk && mt_hat(&inst_t, bk)) RWG[RWGn - 1].inst = true;   /* NEU 2.0 (4d): Konto gibt es auf der Konsole nicht mehr - gesperrt mit Grund */
        if (!au && e->kat == 4) au = ablauf_sicherung_aufn(rwa, e);   /* F-056: nicht mehr auf der PS5 - die Vorschau aus der Sicherung */
        if (au) RWG[RWGn - 1].aufn = a_kopie(rwa, au);
        /* F-049 (.44, 29.12.2026 23:54): Aufnahme nur noch in der Sicherung - ihr Konto steht dort; in der Kachel stand "keinem Konto zugeordnet" */
        if (!ki && e->kat == 4 && !RW.z[i].kein_konto) { ki = ablauf_sicherung_konto(rwa, e); kn = 0; }
        if (ki) { RWG[RWGn - 1].kid = a_kopie(rwa, ki); RWG[RWGn - 1].knr = kn; }
        sp_stand_zahlen(&RWG[RWGn - 1]);   /* 1.9 (UI 19.12.): Größe und Zeit des Stands, der zurückkommt */
    }
    arena_frei(ta);
    qsort(RWG, (size_t)RWGn, sizeof *RWG, gz_vgl);
    gz_ansicht *v = &SPV[1]; memset(v, 0, sizeof *v); v->fb = v->ft = -1;
    for (int o = 0; o < 7 && v->bn < RW_BER; o++) for (int i = 0; i < RWGn; i++) if (RWG[i].kat == SP_ORDNUNG[o]) { v->ber[v->bn++] = SP_ORDNUNG[o]; break; }
    for (int b = 0; b < v->bn; b++) { bool an = false; for (int i = 0; i < RWGn && !an; i++) an = RWG[i].kat == v->ber[b] && *RWG[i].wahl; if (an) { v->bi = b; break; } }   /* dort anfangen, wo etwas zurückkommt */
}
/* 20.12.2026 (da_Chris86: wie Bereinigen): sichtbar nach Höhe - Kopf 86, Teil 46, Platz RW_OH */
static void sp_sichtbar(void)
{
    gz_ansicht *v = sp_v();
    if (v->f >= RWZn) v->f = RWZn ? RWZn - 1 : 0;
    if (v->f < 0) v->f = 0;
    if (v->top > v->f) v->top = v->f;
    for (;;) { int h = 0; for (int r = v->top; r <= v->f && r < RWZn; r++) h += rw_zh(RWZ[r].teil); if (h <= RW_OH || v->top >= v->f) break; v->top++; }
    if (v->top < 0) v->top = 0;
}
static int *SPB; static int SPBn, SPBcap;   /* Blöcke des Bereichs in der gezeigten Reihenfolge: Index des Kopfs in sp_z */
static int sp_blk_ende(int i0)   /* Prüfung 748 P2-3: außerhalb der Zeilen ein leerer Bereich - nie über das Ende lesen */
{
    gz *z = sp_z(); int n = sp_n(), e = i0 + 1;
    if (i0 < 0 || i0 >= n) return i0;
    while (e < n && gz_block(&z[e], &z[i0])) e++;
    return e;
}
static int sp_blk_rang(int i0)   /* Zurückholen: was fehlt oder anders ist, zuerst */
{
    if (sp_tab != 1) return 0;
    gz *z = sp_z(); int e = sp_blk_ende(i0);
    for (int j = i0; j < e; j++) if (z[j].zustand == SI_FEHLT || z[j].zustand == SI_ANDERS) return 0;
    return 1;
}
static long long sp_block_bytes(int i0);
static int sp_blk_vgl(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y, r = sp_blk_rang(a) - sp_blk_rang(b); if (r) return r;
    if (sortierung != SORT_AZ) { long long ba = sp_block_bytes(a), bb = sp_block_bytes(b); if (ba != bb) return ba > bb ? -1 : 1; }
    gz *z = sp_z(); r = strcasecmp(z[a].block ? z[a].block : "", z[b].block ? z[b].block : ""); if (r) return r;
    return a - b;
}
/* Zeilen des aktuellen Bereichs: Blöcke (gleicher Name des Spiels/der App) als eine Zeile, nur der markierte zeigt seine Teile */
static void sp_neu(void)
{
    RWZn = 0; SPBn = 0;
    gz *z = sp_z(); int n = sp_n(); gz_ansicht *v = sp_v();
    if (RWZcap < n + 2) { int c = n + 256; rw_r *x = realloc(RWZ, sizeof(rw_r) * (size_t)c); if (!x) { sp_sichtbar(); return; } RWZ = x; RWZcap = c; }
    if (SPBcap < n + 1) { int c = n + 256; int *x = realloc(SPB, sizeof(int) * (size_t)c); if (!x) { sp_sichtbar(); return; } SPB = x; SPBcap = c; }
    if (v->bn > 0 && v->bi < v->bn) {
        int k = v->ber[v->bi];
        for (int i = 0; i < n; ) { if (z[i].kat != k) { i++; continue; } SPB[SPBn++] = i; i = sp_blk_ende(i); }
        qsort(SPB, (size_t)SPBn, sizeof *SPB, sp_blk_vgl);
    }
    bool da = false; for (int b = 0; b < SPBn && !da; b++) da = SPB[b] == v->fb;
    if (!da) { v->fb = SPBn ? SPB[0] : -1; v->ft = -1; }
    v->f = 0;
    for (int b = 0; b < SPBn; b++) {
        int i0 = SPB[b], e = sp_blk_ende(i0);
        if (i0 == v->fb && v->ft < 0) v->f = RWZn;
        RWZ[RWZn++] = (rw_r){ i0, e - i0 > 1, false };
        if (e - i0 > 1 && i0 == v->fb) for (int j = i0; j < e; j++) { if (j == v->ft) v->f = RWZn; RWZ[RWZn++] = (rw_r){ j, false, true }; }
    }
    if (v->ft >= 0 && (v->f >= RWZn || !RWZ[v->f].teil || RWZ[v->f].i != v->ft)) v->ft = -1;
    sp_sichtbar();
}
static int sp_block_haken(int i0) { gz *z = sp_z(); int n = sp_n(), an = 0, ges = 0; for (int j = i0; j < n && (j == i0 || gz_block(&z[j], &z[i0])); j++) { ges++; if (*z[j].wahl) an++; } return an == 0 ? 0 : an == ges ? 2 : 1; }
static int sp_an(int k) { gz *z = sp_z(); int n = sp_n(), c = 0; for (int i = 0; i < n; i++) if (*z[i].wahl && (k < 0 || z[i].kat == k)) c++; return c; }
static const char *sp_text(int r, char *b, size_t bn)
{
    const gz *e = &sp_z()[RWZ[r].i]; const char *t = e->text ? e->text : "";
    if (RWZ[r].kopf) return e->block;
    if (RWZ[r].teil && e->block) { size_t bl = strlen(e->block); if (!strncmp(t, e->block, bl) && !strncmp(t + bl, " – ", strlen(" – ")) && t[bl + strlen(" – ")]) return t + bl + strlen(" – "); }
    if (!RWZ[r].teil && e->block && e->block[0] && strcmp(e->block, t) && !strstr(t, e->block)) { snprintf(b, bn, "%s – %s", e->block, t); return b; }
    return t;
}
/* NEU 1.9 (UI 19.12.2026, da_Chris86: "macht es so Sinn?"): rechts in der Zeile Zustand, Datum des gesicherten Stands und Größe (Teile auch die
 * Zahl der Dateien - zweimal "Spielstände" untereinander war nicht zu unterscheiden); der Knopf zählt, was △ wirklich tut */
static const char *sp_datum(long long t, bool uhr)
{
    time_t z = (time_t)t; struct tm tm; char d[48] = "";
    if (t > 0 && localtime_r(&z, &tm) && tm.tm_year >= 100) strftime(d, sizeof d, uhr ? T("%d.%m., %H:%M", "%d/%m, %H:%M") : T("%d.%m.", "%d/%m"), &tm);
    return a_kopie(fa, d);
}
static long long sp_block_bytes(int i0) { gz *z = sp_z(); int n = sp_n(); long long b = 0; for (int j = i0; j < n && (j == i0 || gz_block(&z[j], &z[i0])); j++) b += z[j].bytes; return b; }
/* was △ wirklich tut - beim Sichern nur Neues und Geändertes (Unverändertes wird nicht kopiert, nicht Lesbares scheitert) */
static int sp_wirksam(long long *bytes)
{
    gz *z = sp_z(); int n = sp_n(), c = 0; long long b = 0;
    for (int i = 0; i < n; i++) {
        if (!*z[i].wahl) continue;
        if (sp_tab == 0 && sw_vs_ok && z[i].zustand != SI_FEHLT && z[i].zustand != SI_ANDERS) continue;
        c++; b += z[i].bytes;
    }
    if (bytes) *bytes = b;
    return c;
}
/* Ladetext der Seite (NULL = Liste zeigen); *p Prozent oder -1 */
static const char *sp_lade_text(int *p)
{
    pthread_mutex_lock(&G.m); int pr = G.unbestimmt ? -1 : (int)(G.prozent + .5); pthread_mutex_unlock(&G.m);
    *p = -1;
    if (sp_tab == 0) {
        if (G.beschaeftigt && auftrag_jetzt == AUF_SUCHEN) { *p = pr; return T("PS5 Cleanup schaut nach, was gesichert werden kann …", "PS5 Cleanup is checking what can be backed up …"); }
        if (G.beschaeftigt && auftrag_jetzt == AUF_VORSCHAU) { *p = pr; return T("PS5 Cleanup vergleicht mit der Sicherung …", "PS5 Cleanup is comparing with the backup …"); }   /* 1.9 (UI 19.12.) */
        if (G.beschaeftigt && !RW.offen) return T("Einen Moment – PS5 Cleanup schaut noch nach …", "One moment – PS5 Cleanup is still checking …");   /* Prüfung 698 (P2) */
        if (GESUCHT && ablauf_verbunden(&A)) return vs_fuer == such_nr || vs_versucht == such_nr ? NULL : T("Einen Moment …", "One moment …");   /* 1.9 (UI 19.12.): gleich kommt der Vergleich */
        if (G.beschaeftigt) return T("Einen Moment – die Sicherung wird geschlossen …", "One moment – closing the backup …");
        return sp_such_versucht ? NULL : T("Einen Moment …", "One moment …");
    }
    if (RW.offen) return NULL;
    if (G.beschaeftigt && auftrag_jetzt == AUF_ZURUECK) { *p = pr; return T("Die Sicherung wird mit der PS5 verglichen …", "Comparing the backup with the PS5 …"); }
    if (G.beschaeftigt) return T("Einen Moment – PS5 Cleanup schaut noch nach …", "One moment – PS5 Cleanup is still checking …");
    return sp_rueck_versucht ? NULL : T("Einen Moment …", "One moment …");
}
/* 20.12.2026 (da_Chris86: wie Bereinigen): Zustand eines Eintrags kurz, mit Datum des Stands */
static const char *sp_zustand_kurz(const gz *e)
{
    if (sp_tab == 0) {
        if (!sw_vs_ok) return "";
        if (e->zustand == -1) return T("nicht alles lesbar", "not everything readable");
        return e->zustand == SI_FEHLT ? T("neu", "new") : e->zustand == SI_ANDERS ? T("geändert", "changed")
             : e->zustand == SI_GLEICH ? a_fmt(fa, T("gesichert am %s", "backed up on %s"), sp_datum(e->zeit, false)) : "";
    }
    const char *z = rw_zustand_text(1, e->zustand);
    if (e->rz && e->rz->erneut) z = T("nicht fertig zurückgeholt", "restore did not finish");
    bool davor = e->rz && e->rz->stand == 1 && e->rz->e && e->rz->e->sn > 1;
    if (e->zeit > 0) z = VERB(fa, z, z[0] ? " · " : "", a_fmt(fa, davor ? T("Stand davor %s", "previous %s") : T("Stand %s", "from %s"), sp_datum(e->zeit, true)));
    return z;
}
/* Zustand eines Blocks: das Wichtigste zuerst (fehlt, anders, neuer bzw. neu, geändert) */
static int sp_blk_zustand(int i0)
{
    gz *z = sp_z(); int e = sp_blk_ende(i0), c[5] = { 0 };
    for (int j = i0; j < e; j++) if (z[j].zustand >= 1 && z[j].zustand <= 4) c[z[j].zustand]++; else if (z[j].zustand == -1) return -1;
    return c[SI_FEHLT] ? SI_FEHLT : c[SI_ANDERS] ? SI_ANDERS : c[SI_NEUER] ? SI_NEUER : c[SI_GLEICH] ? SI_GLEICH : 0;
}
static void sp_zeile_texte(int r, rw_zeile *q)
{
    const gz *e = &sp_z()[RWZ[r].i];
    if (RWZ[r].kopf) {
        int i0 = RWZ[r].i, n = sp_blk_ende(i0) - i0; long long b = sp_block_bytes(i0);
        q->gr = (b > 0 || (b == 0 && sp_blk_zustand(i0) > 0)) && (sp_tab == 1 || sw_vs_ok) ? kern_groesse_text(fa, b) : NULL;   /* 1.9 (22.12.2026): auch "0 Byte" statt leer */
        q->zu = sp_tab == 1 || sw_vs_ok ? sp_blk_zustand(i0) : 0;
        const char *zt = q->zu ? rw_zustand_text(sp_tab, q->zu) : "";
        int zn = 0;   /* NEU 1.9 (da_Chris86 21.12.2026 21:57: "2 Teile fehlt ... Es fehlt ja nur ein Teil"): wie viele Teile diesen Zustand haben */
        if (q->zu) { const gz *zz = sp_z(); int e2 = sp_blk_ende(i0); for (int j = i0; j < e2; j++) if (zz[j].zustand == q->zu) zn++; }
        q->unter = VERB(fa, a_fmt(fa, T("%d Teile", "%d parts"), n), zt[0] ? " · " : "", zt[0] && zn > 0 && zn < n ? a_fmt(fa, "%d ", zn) : "", zt);
        if (sp_tab == 1 && q->zu > 0) {   /* 23.12.2026 (da_Chris86: bei Spielständen und Bildern steht der Stand, bei den Trophäen nicht): haben alle Teile
                                           * denselben Stand, steht er auch im Kopf des Blocks - wie bei einer einzelnen Zeile */
            const gz *zz = sp_z(); int e2 = sp_blk_ende(i0); const char *d0 = NULL; bool gleich = true;
            for (int j = i0; j < e2 && gleich; j++) {
                if (zz[j].zeit <= 0 || (zz[j].rz && zz[j].rz->stand == 1)) { gleich = false; break; }
                const char *d = sp_datum(zz[j].zeit, true);
                if (!d0) d0 = d; else if (strcmp(d0, d)) gleich = false;
            }
            if (gleich && d0 && d0[0]) q->unter = VERB(fa, q->unter, " · ", a_fmt(fa, T("Stand %s", "from %s"), d0));
        }
        return;
    }
    q->gr = e->bytes > 0 || (e->bytes == 0 && e->zustand > 0 && (sp_tab == 1 || sw_vs_ok)) ? kern_groesse_text(fa, e->bytes) : NULL;   /* 1.9 (22.12.2026): "0 Byte" statt leer */
    const char *z = sp_zustand_kurz(e);
    if (RWZ[r].teil) { if (e->dn > 0) z = VERB(fa, z, z[0] ? " · " : "", e->dn == 1 ? T("1 Datei", "1 file") : a_fmt(fa, T("%d Dateien", "%d files"), e->dn)); q->r = z; }
    else q->unter = z;
}
/* NEU 2.0 (Auftrag 26.12.2026 "Ort je Eintrag"): wo ein Eintrag auf der PS5 liegt bzw. wohin er zurückkommt - aus den Pfaden seines Schlüssels
 * (kern_sicherung_schluessel "Bereich:Pfad|Pfad"), dieselbe Regel wie die Löschliste (merken.c: erster Pfad außerhalb der internen SSD) */
static int sk_ort_zeile(int r)
{
    const char *s = sp_z()[r].schl, *p = s ? strchr(s, ':') : NULL; int o = ORT_INTERN; char b[1024];
    for (p = p ? p + 1 : s; p && *p && o == ORT_INTERN; ) { size_t l = strcspn(p, "|"); size_t m = l < sizeof b - 1 ? l : sizeof b - 1; memcpy(b, p, m); b[m] = 0; o = kern_pfad_ort(b); p += l; if (*p == '|') p++; }
    return o;
}
static const char *sk_ort_text(const int *rows, int rn)
{
    bool da[4] = { false, false, false, false }; const char *t = "";
    for (int q = 0; q < rn; q++) { int o = sk_ort_zeile(rows[q]); if (o >= 0 && o < 4) da[o] = true; }
    for (int o = 0; o < 4; o++) if (da[o]) t = t[0] ? VERB(fa, t, " + ", ort_lang(o)) : ort_lang(o);
    return t;
}
/* Kasten rechts zum markierten Eintrag - wie al_kasten der Löschliste: großes Bild, Name, Absätze, unten farbig was passiert */
static void sp_kasten_i(rw_sicht *v, int i0, bool kopf, bool teil, const char *was_teil);
static void sp_kasten(rw_sicht *v)
{
    gz_ansicht *a = sp_v();
    if (a->f < 0 || a->f >= RWZn) return;
    int r = a->f;
    sp_kasten_i(v, RWZ[r].i, RWZ[r].kopf, RWZ[r].teil, RWZ[r].kopf ? NULL : sp_text(r, (char *)a_hole(fa, 300), 300));
}
/* NEU 2.0 (N6): Kasten zu Zeile i0 (kopf: ganzer Block; teil: Teil eines Blocks, was_teil = sein Text) */
/* NEU t2 (26.12.2026): dasselbe über eine Liste von Zeilen (rows/rn; NULL = i0 bis Blockende bzw. nur i0) - ein Teil je Konto ist nur ein Teil des Blocks */
static void sp_kasten_l(rw_sicht *v, int i0, const int *rows, int rn, bool kopf, bool teil, const char *was_teil);
static void sp_kasten_i(rw_sicht *v, int i0, bool kopf, bool teil, const char *was_teil) { sp_kasten_l(v, i0, NULL, 0, kopf, teil, was_teil); }
static void sp_kasten_l(rw_sicht *v, int i0, const int *rows, int rn, bool kopf, bool teil, const char *was_teil)
{
    gz *g = sp_z(); const gz *e = &g[i0];
    int ie = kopf ? sp_blk_ende(i0) : i0 + 1;
    int *rl = (int *)rows; if (!rl) { rn = ie - i0; rl = a_hole(fa, sizeof(int) * (size_t)(rn > 0 ? rn : 1)); for (int j = 0; j < rn; j++) rl[j] = i0 + j; }
    v->k_kat = e->kat; v->k_bild = e->bild;
    for (int q = 0; q < rn && !v->k_bild; q++) v->k_bild = g[rl[q]].bild;
    if (!v->k_bild) for (int j = teil ? 0 : sp_n(); j < sp_n() && !v->k_bild; j++) if (gz_block(&g[j], e)) v->k_bild = g[j].bild;   /* Teil: Bild des Blocks */
    long long b = 0, zeit = 0; int dn = 0, an = 0;
    for (int q = 0; q < rn; q++) { int j = rl[q]; b += g[j].bytes; dn += g[j].dn; if (g[j].zeit > zeit) zeit = g[j].zeit; if (*g[j].wahl) an++; }
    v->k_titel = e->block && e->block[0] ? e->block : e->text ? e->text : "";
    const char *was = kopf ? (rn == 1 ? T("1 Teil", "1 part") : a_fmt(fa, T("%d Teile", "%d parts"), rn)) : was_teil ? was_teil : (e->text ? e->text : "");
    v->k_unter = b > 0 && (sp_tab == 1 || sw_vs_ok) ? VERB(fa, was, " · ", kern_groesse_text(fa, b)) : was;
    int zu = e->zustand;
    if (kopf) { int c[5] = { 0 }, kw = 0, kz = RW_KONTO_WEG; bool unl = false; for (int q = 0; q < rn; q++) { int z2 = g[rl[q]].zustand; if (z2 >= 1 && z2 <= 4) c[z2]++; else if (z2 == -1) unl = true; else if (RW_GESPERRT(z2)) { kw++; kz = z2; } }
                zu = unl ? -1 : c[SI_FEHLT] ? SI_FEHLT : c[SI_ANDERS] ? SI_ANDERS : c[SI_NEUER] ? SI_NEUER : c[SI_GLEICH] ? SI_GLEICH : kw ? kz : 0; }
    int n = 0;
    if (sp_tab == 1) {
        v->k_f[n] = T("Stand der Sicherung", "Backup date"); v->k_t[n++] = zeit > 0 ? sp_datum(zeit, true) : "–";
    } else if (sw_vs_ok) {
        v->k_f[n] = T("Zuletzt gesichert", "Last backed up"); v->k_t[n++] = zu == SI_FEHLT || zeit <= 0 ? T("noch nie", "never") : sp_datum(zeit, true);
    }
    if (dn > 0 || b > 0) { v->k_f[n] = T("Inhalt", "Content"); v->k_t[n++] = VERB(fa, dn == 1 ? T("1 Datei", "1 file") : a_fmt(fa, T("%d Dateien", "%d files"), dn), b > 0 ? " · " : "", b > 0 ? kern_groesse_text(fa, b) : ""); }
    if (n < RW_KASTEN) { const char *o = sk_ort_text(rl, rn); if (o[0]) { v->k_f[n] = T("Ort auf der PS5", "Location on the PS5"); v->k_t[n++] = o; } }   /* NEU 2.0: wo es liegt bzw. hinkommt */
    v->k_n = n;
    if (sp_tab == 1) {
        if (zu == SI_FEHLT) { v->k_art = an ? 1 : 5; v->k_st = an ? T("Fehlt auf der PS5 – kommt zurück", "Missing on the PS5 – will be restored") : T("Fehlt auf der PS5 – nicht angehakt", "Missing on the PS5 – not ticked"); }
        else if (zu == SI_ANDERS) { v->k_art = an ? 1 : 5; v->k_st = an ? T("Anders als in der Sicherung – der gesicherte Stand kommt zurück", "Differs from the backup – the backed-up state is restored") : T("Anders als in der Sicherung – nicht angehakt", "Differs from the backup – not ticked"); }
        else if (zu == SI_NEUER) { v->k_art = 2; v->k_st = an ? T("Auf der PS5 neuer – wird mit dem älteren Stand überschrieben", "Newer on the PS5 – will be overwritten with the older state") : T("Auf der PS5 neuer – bleibt, wie es ist", "Newer on the PS5 – stays as it is"); }
        else if (zu == SI_GLEICH) { v->k_art = 5; v->k_st = T("Schon da – bleibt, wie es ist", "Already there – stays as it is"); }
        else if (RW_GESPERRT(zu)) { v->k_art = 4; v->k_st = RW_GESP_KURZ(zu); }   /* NEU 2.0 (4d): Schloss - es geht nichts kaputt, kommt aber nicht zurück */
    } else if (sw_vs_ok) {
        if (zu == -1) { v->k_art = 3; v->k_st = T("Nicht alles lesbar – Details stehen im Protokoll", "Not everything readable – details are in the log"); }
        else if (zu == SI_FEHLT) { v->k_art = an ? 1 : 5; v->k_st = an ? T("Neu – wird gesichert", "New – will be backed up") : T("Neu – nicht angehakt", "New – not ticked"); }
        else if (zu == SI_ANDERS) { v->k_art = an ? 2 : 5; v->k_st = an ? T("Geändert – wird neu gesichert", "Changed – will be backed up again") : T("Geändert – nicht angehakt", "Changed – not ticked"); }
        else if (zu == SI_GLEICH) { v->k_art = 5; v->k_st = T("Schon gesichert – wird nicht noch einmal kopiert", "Already backed up – not copied again"); }
    }
}
static void sp_sicht_fuellen(rw_sicht *v, rw_zeile *z, char (*buf)[300])
{
    memset(v, 0, sizeof *v);
    v->tab = sp_tab;
    bool gold = false; v->status = si_unterzeile(sp_tab, &gold); v->status_gold = gold;
    v->lade_t = sp_lade_text(&v->lade_p); v->laden = v->lade_t != NULL;
    if (sp_tab == 0 && !v->laden && !(GESUCHT && ablauf_verbunden(&A))) v->leer_t = T("Nachschauen hat nicht geklappt – schließ die Seite und schau neu nach.", "Checking did not work – close the page and check again.");
    if (sp_tab == 1 && !v->laden && !RW.offen) v->leer_t = sp_rueck_leer ? sp_rueck_leer : T("Keine Sicherung zum Zurückholen gefunden.", "No backup found to restore from.");
    if (v->laden) return;
    if (sp_tab == 0 && !GESUCHT) { SWn = 0; sw_fuer = -1; }   /* ohne Nachschauen keine Zeilen (die Einträge der letzten Liste gelten nicht mehr) */
    else if ((sp_tab == 0 && (sw_fuer != such_nr || sw_vs != vs_nr)) || (sp_tab == 1 && RW.offen && rwg_fuer != RW.nr)) {   /* Prüfung 698: nur bei freiem Kern, mit Sperre */
        if (!zugriff_wechsel_versuchen()) { neu_zeichnen(); v->laden = true; v->lade_t = T("Einen Moment …", "One moment …"); v->lade_p = -1; return; }
        if (sp_tab == 0) sw_bauen(); else rwg_bauen();
        zugriff_wechsel_frei();
    }
    sp_neu();
    gz_ansicht *a = sp_v();
    v->bn = a->bn; v->bi = a->bi;
    for (int i = 0; i < a->bn; i++) { v->ber[i] = kern_kat_name(a->ber[i]); v->ber_an[i] = sp_an(a->ber[i]); }
    v->f = a->f; v->top = a->top; v->ges = RWZn; v->an = sp_an(-1); v->z = z;
    gz *g = sp_z();
    int hh = 0, ba = 0, bb = 0;
    for (int r = a->top; r < RWZn && v->n < RW_SICHT; r++) {
        if (hh + rw_zh(RWZ[r].teil) > RW_OH) break;
        hh += rw_zh(RWZ[r].teil);
        rw_zeile *q = &z[v->n]; const gz *e = &g[RWZ[r].i];
        memset(q, 0, sizeof *q);
        q->t = sp_text(r, buf[v->n], 300); q->kopf = RWZ[r].kopf; q->teil = RWZ[r].teil; q->kat = e->kat;
        q->bild = e->bild;
        if (q->kopf) for (int j = RWZ[r].i; j < sp_n() && !q->bild && (j == RWZ[r].i || gz_block(&g[j], e)); j++) q->bild = g[j].bild;   /* Kopf: erstes Bild im Block */
        q->zu = q->kopf ? 0 : e->zustand; q->haken = q->kopf ? sp_block_haken(RWZ[r].i) : (*e->wahl ? 2 : 0);
        sp_zeile_texte(r, q);   /* 20.12.2026: Unterzeile, Größe, Text neben dem Teil */
        if (!q->teil) { for (int b = 0; b < SPBn; b++) if (SPB[b] == RWZ[r].i) { if (!ba) ba = b + 1; bb = b + 1; break; } }
        v->n++;
    }
    v->blk_n = SPBn; v->blk_a = ba; v->blk_b = bb;
    for (int b = 0; b < a->bn; b++) {   /* Blöcke je Bereich und wie viele davon angehakt sind (mindestens ein Teil) - die Liste zählt auch Blöcke */
        v->ber_k[b] = a->ber[b]; v->ber_n[b] = v->ber_an[b] = 0;
        for (int i = 0; i < sp_n(); ) { if (g[i].kat != a->ber[b]) { i++; continue; } int e = sp_blk_ende(i); v->ber_n[b]++; for (int j = i; j < e; j++) if (*g[j].wahl) { v->ber_an[b]++; break; } i = e; }
    }
    { long long sb = 0; for (int b = 0; b < SPBn; b++) sb += sp_block_bytes(SPB[b]);
      v->info = VERB(fa, a_fmt(fa, "%d", SPBn), EINTRAEGE(SPBn), sb > 0 ? " · " : "", sb > 0 ? kern_groesse_text(fa, sb) : "", " · ", sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first")); }
    v->teile = a->f >= 0 && a->f < RWZn ? (RWZ[a->f].teil ? 3 : RWZ[a->f].kopf ? 2 : 0) : 0;
    sp_kasten(v);
    /* 1.9 (UI 19.12.2026): der Knopf sagt, wie viel wirklich kopiert wird; oben der freie Platz auf dem Ziel */
    long long kb = 0; int kn = sp_wirksam(&kb);
    v->an = kn ? kn : sp_tab == 0 ? sp_an(-1) : 0;   /* Prüfung 709 P2-2/P2-3: auch "alles aktuell" bleibt drückbar - das Sichern prüft selbst */
    if (sp_tab == 0 && sw_vs_ok) {
        bool offen_ab = false;   /* NEU 1.9 (Prüfung 719 P2-3): Neues oder Geändertes, das nicht angehakt ist - dann ist nicht "alles" aktuell */
        { gz *z = sp_z(); int n = sp_n(); for (int i = 0; i < n && !offen_ab; i++) if ((z[i].zustand == SI_FEHLT || z[i].zustand == SI_ANDERS) && z[i].wahl && !*z[i].wahl) offen_ab = true; }
        v->knopf = kn ? a_fmt(fa, T("Sichern (%d · %s)", "Back up (%d · %s)"), kn, kern_groesse_text(fa, kb))
                 : sp_an(-1) ? (offen_ab ? T("Sichern (alles Angehakte aktuell)", "Back up (all ticked items up to date)") : T("Sichern (alles aktuell)", "Back up (all up to date)")) : NULL;
        const char *fr = a_fmt(fa, T("%s frei", "%s free"), kern_groesse_text(fa, sw_frei));
        if (sw_ort >= 0 && kn && kb + ABLAUF_SI_RESERVE > sw_frei) { v->status = a_fmt(fa, T("Nicht genug Platz: gebraucht %s, frei %s", "Not enough space: needs %s, free %s"), kern_groesse_text(fa, kb + ABLAUF_SI_RESERVE), kern_groesse_text(fa, sw_frei));   /* Prüfung 709 P3-2: wie das Sichern (Reserve) */ v->status_gold = true; }
        else if (sw_ort >= 0 && !v->status_gold) v->status = v->status ? VERB(fa, v->status, " · ", fr) : VERB(fa, sw_ort == ORT_M2 ? T("M.2-SSD", "M.2 SSD") : T("USB-Laufwerk", "USB drive"), ": ", fr);
    } else if (sp_tab == 1 && kn) v->knopf = a_fmt(fa, T("Zurückholen (%d · %s)", "Restore (%d · %s)"), kn, kern_groesse_text(fa, kb));
    if (sp_tab == 1 && a->f >= 0 && a->f < RWZn && !RWZ[a->f].kopf) {   /* 1.9: □ nur bei Einträgen mit zwei Ständen */
        const gz *g = &RWG[RWZ[a->f].i];
        if (g->rz && g->rz->e && g->rz->e->sn > 1) v->quadrat = g->rz->stand ? T("Neuester Stand", "Latest state") : T("Stand davor", "Previous state");
    }
}

/* ================================================================== NEU 2.0 (N6, Neuentwurf 26.12.2026): Kacheln wie beim Bereinigen
 * Reiter Spiele / Medien / Weiteres, eine Kachel je Titel (alle Zeilen mit demselben Spielnamen - Spiel bzw. Programmordner, Spielstände,
 * Trophäen, Bilder & Videos), geöffnet die Teile (Blöcke) der Kachel, ein Teil mit mehreren Einträgen öffnet sich als Raster.
 * Weiteres: eine Kachel je Bereich (Sonstiges, Jailbreak). Haken, Zustände, Größen und das Sichern selbst kommen unverändert aus den Zeilen. */
typedef struct { const char *key, *name, *bild; int reiter, a, n, zu; long long bytes; bool has1, has6; int fehlt_n, teil_n; bool inst, nur_ordner; } sk_t;   /* fehlt_n..nur_ordner NEU 2.0 (.43): Zustand der Kachel aus allen Teilen */
static sk_t *SKT; static int SKTn, SKTcap;
static int *SKI; static int SKIcap;                 /* Zeilen nach Kachel geordnet: SKT[k].a .. a+n */
static int sk_tab_fuer = -1, sk_nr_fuer = -1, sk_n_fuer = -1, sk_vs_fuer = -1;
static int sk_reiter[2], sk_fok[2], sk_offen[2] = { -1, -1 }, sk_teil[2] = { -1, -1 }, sk_tf[2], sk_rf[2], sk_top[2];
static void sk_zuruecksetzen(void)   /* ui_sicher SS9: beim Öffnen der Seite - keine Kachel offen, Reiter wählt sk_sicht (erster mit Kacheln) */
{
    for (int tb = 0; tb < 2; tb++) { sk_reiter[tb] = -1; sk_fok[tb] = sk_tf[tb] = sk_rf[tb] = sk_top[tb] = 0; sk_offen[tb] = sk_teil[tb] = -1; }
}
static int sk_tp_k = -1, sk_tp_tb = -1;   /* NEU 2.0 (Prüfung 752 Nr. 4): für welche Kachel/welchen Reiter SKP zuletzt gebaut ist (-1: ungültig) */
static int *SKV; static int SKVn, SKVcap;           /* gezeigte Kacheln der Ebene: Kachel-, Block-Kopf- bzw. Zeilen-Index */
static bool sk_an = true;                           /* Kachel-Aufbau an (die alte Liste bleibt als Rückfall im Code) */
/* F-059 (.24, 30.12.2026: Kachel "Grand Theft Auto III", Aufnahmen "The Definitive Edition (PPSA03527) – Trophäen-Screenshot vom ..."): im Spielnamen selbst
 * kann " – " stehen. Bei Aufnahmen heißt die Zeile "Aufnahmen von <Spiel> (KENNUNG...) – <was>" - der Name endet erst an der Klammer mit der Kennung */
static const char *sk_ken_klammer(const char *s)
{
    for (const char *p = s ? strstr(s, " (") : NULL; p; p = strstr(p + 2, " (")) {
        int ok = 1; for (int i = 2; i < 6 && ok; i++) ok = p[i] >= 'A' && p[i] <= 'Z';
        for (int i = 6; i < 11 && ok; i++) ok = p[i] >= '0' && p[i] <= '9';
        if (ok && (p[11] < '0' || p[11] > '9') && strncmp(p + 2, "NPXS", 4)) return p;
    }
    return NULL;
}
static const char *sk_ohne_vorsatz(const char *s)
{
    const char *av[3] = { T("Aufnahmen von ", "Captures of "), "Aufnahmen von ", "Captures of " };
    for (int i = 0; i < 3; i++) if (!strncmp(s, av[i], strlen(av[i]))) return s + strlen(av[i]);
    return s;
}
/* voller Spielname einer Zeile, wenn er sicher ist und " – " enthält: aus Aufnahmen (bis zur Kennung) oder aus Spielstand/Trophäen (Block = Name); sonst NULL */
static const char *sk_strichname(arena *ar, const gz *g)
{
    const char *st = " – ", *n = NULL;
    if (g->kat == 4 && g->text) { const char *s = sk_ohne_vorsatz(g->text), *k = sk_ken_klammer(s); if (k && k > s) n = a_kopie_n(ar, s, (size_t)(k - s)); }
    else if ((g->kat == 2 || g->kat == 3) && g->block && g->block[0] && g->text) { size_t l = strlen(g->block); if (!strncmp(g->text, g->block, l) && !strncmp(g->text + l, st, strlen(st))) n = g->block; }
    return n && strstr(n, st) ? n : NULL;
}
static const char *sk_norm(arena *ar, const char *s)   /* Spielname als Schlüssel: ohne "Aufnahmen von", ohne ", nicht mehr auf der Konsole", " (…", " – …" */
{
    if (!s) return "";
    const char *av[3] = { T("Aufnahmen von ", "Captures of "), "Aufnahmen von ", "Captures of " };   /* NEU t2: auch Sicherungen aus einer anderen Sprache */
    for (int i = 0; i < 3; i++) if (!strncmp(s, av[i], strlen(av[i]))) { s += strlen(av[i]); break; }
    char b[256]; snprintf(b, sizeof b, "%s", s);
    const char *cut[3] = { T(", nicht mehr auf der Konsole", ", no longer on the console"), " (", " – " };
    for (int i = 0; i < 3; i++) { char *p = strstr(b, cut[i]); if (p && p > b) *p = 0; }
    size_t l = strlen(b); while (l && b[l - 1] == ' ') b[--l] = 0;
    return a_kopie(ar, b);
}
static const char *sk_kennung(int idx);
static int sk_teil_kat_name_ok(int kat) { return kat == 1 || kat == 2 || kat == 3 || kat == 4 || kat == 6; }
/* NEU 2.0 (Konsolentest .43 26.12.2026: beim Zurückholen stand "Systemmenü" als Kachel unter Spiele): Bilder & Videos ohne Titel - nur Sonys
 * eigene Kennungen im Pfad (Systemmenü NPXS…, Galerie NPXS40087) - gehören wie auf der Löschseite (kern_reiter.c: NPXS = kein Titel) unter
 * Weiteres in die Kachel "Bilder & Videos", nicht als Spiel "Systemmenü" unter Spiele */
static bool sk_ohne_titel(const gz *g) { return g->kat == 4 && g->schl && !h_m(g->schl, "(?<![A-Z])(?!NP(?:XS|WR)\\d)[A-Z]{4}\\d{5}"); }
static arena *ska;                                  /* Namen und Schlüssel der Kacheln - lebt bis zum nächsten Bauen (nicht die Bild-Arena fa) */
static void sk_bauen(void)
{
    gz *z = sp_z(); int n = sp_n();
    SKTn = 0; sk_tp_k = -1;   /* NEU 2.0 (Prüfung 752 Nr. 4): Zeilennummern gelten nicht mehr */
    if (ska) arena_frei(ska);
    ska = arena_neu();
    if (SKTcap < n + 1) { int c = n + 64; sk_t *x = realloc(SKT, sizeof(sk_t) * (size_t)c); if (!x) return; SKT = x; SKTcap = c; }
    if (SKIcap < n + 1) { int c = n + 64; int *x = realloc(SKI, sizeof(int) * (size_t)c); if (!x) return; SKI = x; SKIcap = c; }
    int *zu = a_hole(fa, sizeof(int) * (size_t)(n + 1));
    sliste voll = {0};   /* F-059: Spielnamen, in denen selbst " – " steht */
    for (int i = 0; i < n; i++) {
        const char *v = sk_strichname(ska, &z[i]); bool da = false;
        for (int j = 0; v && j < voll.n && !da; j++) da = !strcasecmp(voll.e[j], v);
        if (v && !da) sl_add(ska, &voll, v);
    }
    const char **nk = a_hole(fa, sizeof(char *) * (size_t)(n + 1));   /* NEU 2.0 (22:43): Spielname jeder Zeile - Kachelbild aus Spielstand/Trophäen */
    for (int i = 0; i < n; i++) {
        /* NEU 2.0 (da_Chris86 26.12.2026 22:43): Spielstände und Trophäen nicht mehr in der Kachel ihres Spiels, sondern je eine Kachel unter
         * Weiteres ("#2", "#3" - wie die Löschseite KAT2/KAT3, kern_reiter.c); der Spielname bleibt als Name der Zeile in der Kachel (sk_p_name) */
        const char *roh = z[i].block && z[i].block[0] ? z[i].block : z[i].text, *vn = NULL;
        for (int j = 0; roh && j < voll.n; j++) {   /* F-059: der längste volle Name, mit dem die Zeile anfängt */
            const char *s = sk_ohne_vorsatz(roh), *e; size_t l = strlen(voll.e[j]);
            if (strncasecmp(s, voll.e[j], l)) continue;
            e = s + l; if (!*e || !strncmp(e, " – ", strlen(" – ")) || !strncmp(e, " (", 2) || !strncmp(e, ", ", 2)) if (!vn || l > strlen(vn)) vn = voll.e[j];
        }
        nk[i] = vn ? vn : sk_norm(ska, roh);
        const char *key = z[i].kat == 2 ? "#2" : z[i].kat == 3 ? "#3" : z[i].kat == 5 ? "#5" : z[i].kat == 7 ? "#7" : sk_ohne_titel(&z[i]) ? "#4" : nk[i];
        int k = -1; for (int j = 0; j < SKTn; j++) if (!strcasecmp(SKT[j].key, key)) { k = j; break; }
        if (k < 0) { k = SKTn++; memset(&SKT[k], 0, sizeof SKT[k]); SKT[k].key = key; SKT[k].name = key[0] == '#' ? rt_gross_erst(kern_kat_name(z[i].kat)) : key; }
        sk_t *s = &SKT[k]; zu[i] = k; s->n++; s->bytes += z[i].bytes;
        if (z[i].kat == 1) s->has1 = true; if (z[i].kat == 6) s->has6 = true;
        if (key[0] == '#') continue;   /* NEU 2.0 (22:43): Weiteres - Bereichssymbol, kein Bild eines Spiels */
        if (z[i].bild && (z[i].kat == 1 || z[i].kat == 6)) s->bild = z[i].bild;   /* Kachelbild: Spiel/App, sonst Spielstand oder Trophäen - nie eine Aufnahme */
        if ((z[i].kat == 1 || z[i].kat == 6) && z[i].block && z[i].block[0]) s->name = nk[i];   /* F-059: wie der Schlüssel (hier ist immer der Block gemeint) */
    }
    /* NEU 2.0 (22:43): Spielstände und Trophäen stehen jetzt unter Weiteres - ihr Bild bleibt das Kachelbild des Spiels, wenn Spiel/App selbst
     * keins hat (feste Regel 26.12.: Spiel/App, sonst Spielstand oder Trophäen-Liste, nie eine Aufnahme). Zuordnung über denselben Schlüssel wie
     * bisher die Kachel (Spielname der Zeile, sk_norm) - nur fürs Bild, keine Zuordnung von Einträgen */
    for (int k = 0; k < SKTn; k++) {
        if (SKT[k].key[0] == '#' || SKT[k].bild) continue;
        for (int i = 0; i < n && !SKT[k].bild; i++) if ((z[i].kat == 2 || z[i].kat == 3) && z[i].bild && !strcasecmp(nk[i], SKT[k].key)) SKT[k].bild = z[i].bild;
        /* NEU 2.0 (da_Chris86 28.12.2026 18:32, .43: GTA III, San Andreas, Red Dead nur mit Buchstaben, obwohl installiert): stehen von einem Spiel nur
         * Aufnahmen in der Liste, das Bild des Spiels nach seiner Kennung im Pfad - weiter nie das Bild einer Aufnahme */
        for (int i = 0; i < n && !SKT[k].bild; i++) if (z[i].kat == 4 && !strcasecmp(nk[i], SKT[k].key)) { const char *kn = sk_kennung(i); if (kn && strncmp(kn, "NPXS", 4)) SKT[k].bild = a_kopie(ska, kn); }
    }
    int a = 0;
    for (int k = 0; k < SKTn; k++) {
        sk_t *s = &SKT[k]; s->a = a; int c = 0, cz[5] = { 0 }, kw = 0, kz = RW_KONTO_WEG; bool unl = false; s->nur_ordner = true; s->fehlt_n = s->teil_n = 0;
        for (int i = 0; i < n; i++) if (zu[i] == k) { SKI[a + c++] = i; if (z[i].zustand >= 1 && z[i].zustand <= 4) cz[z[i].zustand]++; else if (z[i].zustand == -1) unl = true; else if (RW_GESPERRT(z[i].zustand)) { kw++; kz = z[i].zustand; } if (z[i].zustand == SI_FEHLT) { s->fehlt_n++; if (z[i].kat != 1) s->nur_ordner = false; } if (z[i].zustand >= 1 && z[i].zustand <= 4) s->teil_n++; if (z[i].inst) s->inst = true; }
        a += c;
        s->reiter = s->key[0] == '#' ? REITER_WEITERES : s->has6 && !s->has1 ? REITER_MEDIEN : REITER_SPIELE;   /* #4: NEU 2.0 Bilder & Videos ohne Titel */
        s->zu = unl ? -1 : cz[SI_FEHLT] ? SI_FEHLT : cz[SI_ANDERS] ? SI_ANDERS : cz[SI_NEUER] ? SI_NEUER : cz[SI_GLEICH] ? SI_GLEICH : kw ? kz : 0;
    }
    sk_tab_fuer = sp_tab; sk_nr_fuer = sp_tab ? rwg_fuer : sw_fuer; sk_n_fuer = n; sk_vs_fuer = sw_vs;
}
/* NEU 2.0 (22:43): Bereich einer Kachel (Farbe/Symbol) - Weiteres "#<Bereich>", sonst Spiele 1 bzw. Medien 6 */
static int sk_k_kat(const sk_t *s) { return s->reiter == REITER_WEITERES ? (s->key[0] == '#' && s->key[1] >= '1' && s->key[1] <= '7' ? s->key[1] - '0' : 5) : s->reiter == REITER_MEDIEN ? 6 : 1; }
/* NEU 2.0 (22:43): Kachel "Spielstände" bzw. "Trophäen" unter Weiteres - darin eine Zeile je Spiel und Konto (Name und Bild des Spiels) */
static bool sk_sammel(int k) { return k >= 0 && k < SKTn && SKT[k].key[0] == '#' && (SKT[k].key[1] == '2' || SKT[k].key[1] == '3') && !SKT[k].key[2]; }
/* ui_sicher SS3 (wie die Löschseite rt_kachel_zustand): 0 nichts, 1 teilweise, 2 alles gewählt - ohne Gesperrtes, das nie mitgeht */
static bool sk_jb(int k) { return k >= 0 && k < SKTn && !strcmp(SKT[k].key, "#7"); }   /* ui_sicher SS4: Kachel Jailbreak (Weiteres) */
static bool sk_ohne_jb(int tb)   /* □ der Übersicht nimmt Jailbreak nicht mit - nur, wenn im Reiter noch andere Kacheln stehen */
{
    bool jb = false, andere = false;
    for (int k = 0; k < SKTn; k++) if (SKT[k].reiter == sk_reiter[tb]) { if (sk_jb(k)) jb = true; else andere = true; }
    return jb && andere;
}
static int sk_haken_k(int k) { gz *z = sp_z(); int an = 0, ges = 0; for (int i = 0; i < SKT[k].n; i++) { const gz *g = &z[SKI[SKT[k].a + i]]; if (sp_tab == 1 && RW_GESPERRT(g->zustand)) continue; ges++; if (*g->wahl) an++; } return an == 0 ? 0 : an >= ges ? 2 : 1; }
static int sk_k_vgl(const void *x, const void *y)
{
    const sk_t *a = &SKT[*(const int *)x], *b = &SKT[*(const int *)y];
    if (a->reiter == REITER_WEITERES) return strcmp(a->key, b->key);
    if (sp_tab == 1) { int ra = a->zu == SI_FEHLT || a->zu == SI_ANDERS ? 0 : 1, rb = b->zu == SI_FEHLT || b->zu == SI_ANDERS ? 0 : 1; if (ra != rb) return ra - rb; }
    if (sortierung != SORT_AZ && a->bytes != b->bytes) return a->bytes > b->bytes ? -1 : 1;
    return strcasecmp(a->name ? a->name : "", b->name ? b->name : "");
}
static int sk_ebene(void) { return sk_offen[sp_tab] < 0 ? 0 : sk_teil[sp_tab] < 0 ? 1 : 2; }
static int sk_teil_ende(int i0) { return sp_blk_ende(i0); }
/* NEU t2 (da_Chris86 26.12.2026 13:56 "was gehört welchem Nutzer"): Konto eines Eintrags aus seinem Pfad /user/home/<8 Hex>/ (dieselbe Regel wie
 * kern_text_konto). Kontonamen stehen NUR auf dem Bildschirm - nichts davon geht in Sicherung, Protokoll oder kern_melde. */
static bool sk_konto_id(int idx, char id[9])
{
    const gz *g = &sp_z()[idx]; const char *p = g->schl, *h = p ? strstr(p, "/user/home/") : NULL;
    id[0] = 0;
    if (g->kid && (g->knr > 0 || g->kat == 4) && strlen(g->kid) <= 8) { snprintf(id, 9, "%s", g->kid); return true; }   /* Runde 2: Konto vom Kern (z. B. Aufnahmen) */
    if (!h) return false;
    h += strlen("/user/home/"); size_t l = strcspn(h, "/|");   /* PS5: 8 Hex-Zeichen; der Testbaum am PC hat andere Ordnernamen (u1) - das Konto ist es trotzdem */
    if (l < 1 || l > 8 || h[l] != '/') return false;
    memcpy(id, h, l); id[l] = 0;
    return true;
}
static const char *sk_konto_name(int idx)
{
    char id[9]; if (!sk_konto_id(idx, id)) return NULL;
    const char *n = kern_konto_name ? kern_konto_name(id) : NULL;
    if (n && n[0]) return a_kopie(fa, n);
    if (sp_tab == 1 && RW_GESPERRT(sp_z()[idx].zustand)) return NULL;   /* NEU 2.0 (4d): Konto gibt es nicht mehr - keine Nummer erfinden, der Grund steht daneben */
    { const gz *g = &sp_z()[idx]; if (g->knr > 0) return rt_konto_name(id, g->knr); }   /* Runde 2: "Konto N" mit der Nummer des Kerns (wie die Löschseite) */
    { const char *r = rt_konto_von_id(id); if (r) return r; }
    /* ohne Namen: "Konto N" aus der Zeile (kern_zeile schreibt es so), sonst die Kennung des Kontos */
    const char *t = sp_z()[idx].text, *kf = T("Konto %d", "account %d"), *pc = strstr(kf, "%d"); size_t pl = pc ? (size_t)(pc - kf) : 0;
    for (const char *p = t ? strstr(t, " – ") : NULL; p && pl; p = strstr(p + 1, " – ")) {
        const char *q = p + strlen(" – "); size_t l = pl;
        if (strncmp(q, kf, pl) || q[l] < '0' || q[l] > '9') continue;
        while (q[l] >= '0' && q[l] <= '9') l++;
        return a_kopie_n(fa, q, l);
    }
    return a_fmt(fa, T("Konto %s", "account %s"), id);
}
/* wem ein Teil gehört: Kontoname; Spiel/Programmordner und App "für alle Konten"; sonst ohne Konto im Pfad "keinem Konto zugeordnet".
 * Aufnahmen: das Konto steht in Sonys Medienliste - kommt über den Kern in den Eintrag, bis dahin steht nichts da (NULL) */
static const char *sk_konto_text(int idx)
{
    const char *n = sk_konto_name(idx); if (n) return n;
    int k = sp_z()[idx].kat;
    if (sp_tab == 1 && RW_GESPERRT(sp_z()[idx].zustand)) return NULL;   /* NEU 2.0 (4d) */
    if (k == 1 || k == 6 || k == 3 || k == 5 || k == 7) return T("für alle Konten", "for all accounts");   /* 5, 7: Reste und Jailbreak-Apps (Netflix, YouTube) wie auf der Löschseite (30.12.2026, .24) */   /* 3: Trophäen-Liste unter /user/trophy... - eine für alle Konten (der Fortschritt
                                                                                     * je Konto liegt unter /user/home/<Konto>/trophy... und hat oben sein Konto) */
    if (k == 4) return rt_mehr_konten() && K->AUFNAHMEN.n > 0 ? T("keinem Konto zugeordnet", "not assigned to any account") : NULL;   /* Runde 2: wie die Löschseite - Sonys Liste gelesen, Aufnahme ohne Konto */
    return T("keinem Konto zugeordnet", "not assigned to any account");
}
static const char *sk_verb(const char *a, const char *b, const char *c)   /* nicht leere Teile mit " · " */
{
    const char *r = ""; const char *x[3] = { a, b, c };
    for (int i = 0; i < 3; i++) if (x[i] && x[i][0]) r = r[0] ? VERB(fa, r, " · ", x[i]) : x[i];
    return r;
}
/* Kennungen (PPSA01325, CUSA12345, LAPY69432 ...) in einem Text - nicht Sonys eigene (NPXS Galerie, NPWR Trophäen-Liste) */
static int sk_kennungen_in(const char *p, const char **out, int n, int max)
{
    for (const char *a = p; a && *a && n < max; a++) {
        int ok = 1; for (int i = 0; i < 4 && ok; i++) ok = a[i] >= 'A' && a[i] <= 'Z';
        for (int i = 4; i < 9 && ok; i++) ok = a[i] >= '0' && a[i] <= '9';
        if (!ok || (a[9] >= '0' && a[9] <= '9') || (a > p && a[-1] >= 'A' && a[-1] <= 'Z')) continue;
        if (!strncmp(a, "NPXS", 4) || !strncmp(a, "NPWR", 4)) continue;
        bool da = false; for (int i = 0; i < n; i++) if (!strncmp(out[i], a, 9)) da = true;
        if (!da) out[n++] = a_kopie_n(fa, a, 9);
        a += 8;
    }
    return n;
}
static const char *sk_kennungen(const int *rows, int rn)   /* höchstens 3 verschiedene, " · " */
{
    const char *k[3]; int n = 0; gz *z = sp_z();
    for (int i = 0; i < rn && n < 3; i++) n = sk_kennungen_in(z[rows[i]].schl, k, n, 3);
    for (int i = 0; i < rn && n == 0; i++) n = sk_kennungen_in(z[rows[i]].bild, k, n, 3);   /* nur über das Kachelbild bekannt */
    const char *r = ""; for (int i = 0; i < n; i++) r = r[0] ? VERB(fa, r, " · ", k[i]) : k[i];
    return r[0] ? r : NULL;
}
/* Teile der geöffneten Kachel: je Block, bei Einträgen verschiedener Konten je Konto ein Teil (nur Anzeige - angehakt wird jeder Eintrag) */
typedef struct { int i0, a, n; char kid[9]; int rang; long long spiel_b; } sk_p;   /* rang, spiel_b: nur für die Reihenfolge unter Weiteres, vor dem Ordnen gerechnet */
static sk_p *SKP; static int SKPn, SKPcap; static int *SKR; static int SKRcap;
static char sk_teil_kid[2][9];   /* Ebene 2: Konto des geöffneten Teils ("" = Einträge ohne Konto) */
/* Prüfung 748 P2-3: geöffnete Kachel und geöffneter Teil je Reiter über einen festen Schlüssel (Kachel-Schlüssel; Bereich + Blockname bzw.
 * Schlüssel der Kopfzeile) - gemerkt, solange die Zeilen gültig sind, und nach jedem Neuaufbau damit wiedergefunden; sonst eine Ebene zurück */
static char sk_m_offen[2][256], sk_m_blk[2][512], sk_m_schl[2][1024]; static int sk_m_kat[2] = { -1, -1 };
static void sk_merken(int tb)
{
    gz *z = sp_z(); int n = sp_n();
    sk_m_offen[tb][0] = sk_m_blk[tb][0] = sk_m_schl[tb][0] = 0; sk_m_kat[tb] = -1;
    if (tb != sp_tab || sk_tab_fuer != tb || sk_offen[tb] < 0 || sk_offen[tb] >= SKTn) return;
    snprintf(sk_m_offen[tb], sizeof sk_m_offen[tb], "%s", SKT[sk_offen[tb]].key ? SKT[sk_offen[tb]].key : "");
    int i0 = sk_teil[tb]; if (i0 < 0 || i0 >= n) return;
    sk_m_kat[tb] = z[i0].kat;
    snprintf(sk_m_blk[tb], sizeof sk_m_blk[tb], "%s", z[i0].block ? z[i0].block : "");
    snprintf(sk_m_schl[tb], sizeof sk_m_schl[tb], "%s", z[i0].schl ? z[i0].schl : "");
}
static bool sk_konto_id(int idx, char id[9]);
static int sk_teil_finden(int tb, int k)   /* Kopf des gemerkten Teils in Kachel k (mit Einträgen des gemerkten Kontos), sonst -1 */
{
    gz *z = sp_z(); if (k < 0 || k >= SKTn || sk_m_kat[tb] < 0) return -1;
    for (int i = 0; i < SKT[k].n; i++) {
        int r = SKI[SKT[k].a + i];
        if (z[r].kat != sk_m_kat[tb]) continue;
        if (sk_m_blk[tb][0] ? !(z[r].block && !strcmp(z[r].block, sk_m_blk[tb])) : (sk_m_schl[tb][0] == 0 || !z[r].schl || strcmp(z[r].schl, sk_m_schl[tb]))) continue;
        char id[9]; sk_konto_id(r, id); if (strcmp(id, sk_teil_kid[tb])) continue;
        int h = r; while (h > 0 && gz_block(&z[h - 1], &z[r])) h--;
        return h;
    }
    return -1;
}
static int sk_streifen_i = -1;   /* Ebene 1: Teil mit dem Bilderstreifen (erste Aufnahmen-Zeile mit Vorschaubild) */
static int sk_p_rang(const sk_p *p) { int k = sp_z()[p->i0].kat; return k == 1 || k == 6 ? 0 : k; }
/* NEU 2.0 (da_Chris86 26.12.2026 22:29: "eine Kachel, und wenn es 3, 4 Kopien sind, dann sind diese Kopien in der Kachel mit drin"): eine
 * Kopie im Ordner eines Payload-Verwalters (payloads/repo = heruntergeladen, payloads/local = von dir hochgeladen) ist in der Kachel ihres
 * Programms eine eigene Zeile (Teil), Unterzeile = wo sie liegt (Text des Eintrags ohne den Namen davor, wie kern_art.c). Nur Anzeige. */
static const char *sk_eintrag_name(int idx);
static bool sk_verwalter(int r) { const gz *g = &sp_z()[r]; return g->kat == 6 && g->schl && (strstr(g->schl, "/payloads/repo/") || strstr(g->schl, "/payloads/local/")); }
static const char *sk_p_ort(int p) { return SKP[p].kid[0] == '~' ? sk_eintrag_name(SKP[p].i0) : NULL; }
/* NEU 2.0 (22:43): Zeilen der Kachel "Spielstände"/"Trophäen" - wie die Übersicht (größte zuerst bzw. A–Z) nach dem Spiel, dasselbe Spiel nach
 * Konto; Trophäen eines Spiels: die Liste (für alle Konten) vor dem Fortschritt je Konto */
static long long sk_p_bytes(const sk_p *p) { gz *z = sp_z(); long long b = 0; for (int m = 0; m < p->n; m++) b += z[SKR[p->a + m]].bytes; return b; }
static const char *sk_spiel_i(int i0) { const gz *g = &sp_z()[i0]; return g->block && g->block[0] ? g->block : g->text ? g->text : ""; }
static const char *sk_p_spiel(const sk_p *p) { return sk_spiel_i(p->i0); }
static long long sk_spiel_bytes(const sk_p *a)   /* alle Zeilen desselben Spiels zusammen - Liste und Fortschritt eines Spiels bleiben beieinander */
{
    long long b = 0; const char *n = sk_p_spiel(a);
    for (int q = 0; q < SKPn; q++) if (!strcasecmp(sk_p_spiel(&SKP[q]), n)) b += sk_p_bytes(&SKP[q]);
    return b;
}
static int sk_spiel_rang(const sk_p *a)   /* ui_sicher SS8 (wie 1.9 sp_blk_rang): Zurückholen - ein Spiel, von dem etwas fehlt oder anders ist, zuerst */
{
    if (sp_tab != 1) return 0;
    gz *z = sp_z(); const char *n = sk_p_spiel(a);
    for (int q = 0; q < SKPn; q++) if (!strcasecmp(sk_p_spiel(&SKP[q]), n)) for (int m = 0; m < SKP[q].n; m++) { int zu = z[SKR[SKP[q].a + m]].zustand; if (zu == SI_FEHLT || zu == SI_ANDERS) return 0; }
    return 1;
}
static int sk_sammel_vgl(const sk_p *a, const sk_p *b)
{
    int c = strcasecmp(sk_p_spiel(a), sk_p_spiel(b));
    if (c && a->rang != b->rang) return a->rang - b->rang;
    if (c && sortierung != SORT_AZ && a->spiel_b != b->spiel_b) return a->spiel_b > b->spiel_b ? -1 : 1;
    if (c) return c;
    return strcmp(a->kid, b->kid);   /* "" (ohne Konto, z. B. Trophäen-Liste) zuerst */
}
static void sk_sammel_ordnen(void)
{
    /* F-052 (30.12.2026): Rang und Summe je Spiel VOR dem Ordnen - beim Einsortieren fehlt die gerade bewegte Zeile im Feld und eine andere steht doppelt da:
     * die Summen stimmten nicht, Liste und Fortschritt eines Spiels standen auseinander und die größten nicht oben (.44, 29.12.2026 23:45) */
    for (int i = 0; i < SKPn; i++) { SKP[i].rang = sk_spiel_rang(&SKP[i]); SKP[i].spiel_b = sortierung != SORT_AZ ? sk_spiel_bytes(&SKP[i]) : 0; }
    for (int i = 1; i < SKPn; i++) { sk_p t = SKP[i]; int j = i; while (j > 0 && sk_sammel_vgl(&SKP[j - 1], &t) > 0) { SKP[j] = SKP[j - 1]; j--; } SKP[j] = t; }
}
static void sk_teile_bauen(int k)
{
    gz *z = sp_z(); const sk_t *s = &SKT[k]; int n = s->n;
    SKPn = 0;
    if (SKPcap < n + 1) { int c = n + 32; sk_p *x = realloc(SKP, sizeof(sk_p) * (size_t)c); if (!x) return; SKP = x; SKPcap = c; }
    if (SKRcap < n + 1) { int c = n + 32; int *x = realloc(SKR, sizeof(int) * (size_t)c); if (!x) return; SKR = x; SKRcap = c; }
    int *grp = a_hole(fa, sizeof(int) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) {
        int r = SKI[s->a + i], h = r; while (h > 0 && gz_block(&z[h - 1], &z[r])) h--;
        char id[9]; sk_konto_id(r, id);
        if (sk_verwalter(r)) { h = r; id[0] = '~'; id[1] = 0; }   /* NEU 2.0 (22:29): Kopie beim Verwalter = eigene Zeile (sk_p_ort) */
        int g = -1; for (int q = 0; q < SKPn; q++) if (SKP[q].i0 == h && !strcmp(SKP[q].kid, id)) { g = q; break; }
        if (g < 0) { g = SKPn++; SKP[g].i0 = h; SKP[g].n = 0; memcpy(SKP[g].kid, id, 9); }
        SKP[g].n++; grp[i] = g;
    }
    int a = 0; for (int q = 0; q < SKPn; q++) { SKP[q].a = a; a += SKP[q].n; SKP[q].n = 0; }
    for (int i = 0; i < n; i++) { sk_p *p = &SKP[grp[i]]; SKR[p->a + p->n++] = SKI[s->a + i]; }
    if (sk_sammel(k)) { sk_sammel_ordnen(); return; }   /* NEU 2.0 (22:43): Spielstände/Trophäen unter Weiteres - je Spiel und Konto */
    for (int i = 1; i < SKPn; i++) { sk_p t = SKP[i]; int j = i; while (j > 0 && sk_p_rang(&SKP[j - 1]) > sk_p_rang(&t)) { SKP[j] = SKP[j - 1]; j--; } SKP[j] = t; }   /* Spiel/App zuerst, dann nach Bereich */
}
static const char *sk_teil_name(int i0);
/* Runde 2: Name eines Teils - Trophäen ohne Konto sind die Trophäen-Liste (für alle Konten), mit Konto der Fortschritt (wie die Löschseite) */
static const char *sk_gross_erst(const char *t) { return rt_gross_erst(t); }   /* gleiche Regel wie die Löschseite (kacheln.c) */
static bool sk_liste_ohne(int p)   /* E-3012-04: Reiter "Sichern": zu keiner dieser Trophäen-Listen hat ein Konto Fortschritt */
{
    if (sp_tab || SKP[p].kid[0]) return false;
    for (int m = 0; m < SKP[p].n; m++) {
        const char *sc = sp_z()[SKR[SKP[p].a + m]].schl, *np = sc ? strstr(sc, "/NPWR") : NULL; if (!np) return false;
        for (int i = 0; i < sp_n(); i++) { const gz *g = &sp_z()[i]; const char *q = g->kat == 3 && g->schl ? strstr(g->schl, "/NPWR") : NULL; if (q && !strncmp(q, np, 13) && sk_konto_name(i)) return false; }
    }
    return true;
}
static const char *sk_p_zusatz(int p)
{
    const char *sc = sp_z()[SKP[p].i0].schl; if (sc && strstr(sc, "/trophy/data/sce_trop")) return NULL;   /* F-050: der Gesamtzähler ist kein Fortschritt eines Spiels */
    return SKP[p].kid[0] ? sk_gross_erst(T("Trophäen-Fortschritt", "trophy progress")) : sk_liste_ohne(p) ? T("Trophäen-Liste ohne Fortschritt", "Trophy list without progress") : T("Trophäen-Liste", "Trophy list");   /* NEU 2.0 (22:43) */
}
/* F-050: Bild einer Zeile der geöffneten Kachel - mehrere Trophäen-Listen eines Spiels zusammen zeigen das Spiel, einzeln (Ebene 2) jede ihr eigenes Bild */
static const char *sk_p_bild(const sk_p *p)
{
    const char *b = NULL; for (int m = 0; m < p->n && !b; m++) b = sp_z()[SKR[p->a + m]].bild;
    if (b && p->n > 1 && !strncmp(b, "NPWR", 4) && K && mt_hat(&K->NPWR_KACHEL, b)) return (const char *)mt_hole(&K->NPWR_KACHEL, b);
    return b;
}
static const char *sk_p_name(int p)
{
    int i0 = SKP[p].i0, k = sp_z()[i0].kat;
    if (sk_sammel(sk_offen[sp_tab])) return sk_p_spiel(&SKP[p]);   /* NEU 2.0 (22:43): unter Weiteres heißt die Zeile wie ihr Spiel */
    if (k == 3) return SKP[p].kid[0] ? sk_gross_erst(T("Trophäen-Fortschritt", "trophy progress")) : T("Trophäen-Liste", "Trophy list");
    return sk_teil_name(i0);
}
/* Runde 2: Herkunft eines Titels (ShadowMount/Kraken/Playden/fPKG) - rt_herkunft (kacheln.c) über die Titel des Kerns (kern_reiter_titel),
 * gefunden über die Kennung bzw. den Namen; nur, was der Kern belegt (sonst NULL) */
static const char *sk_herkunft(int k, const char *ken)
{
    static arena *ha; static ktitel *ht[2]; static int hn[2], h_nr = -1, h_n = -1; static void *h_e;
    if (!GESUCHT || !K || k < 0 || k >= SKTn || SKT[k].reiter == REITER_WEITERES) return NULL;
    if (h_nr != K->FUNDE_NR || h_n != K->Funde.n || h_e != (void *)K->Funde.e) {
        if (ha) arena_frei(ha);
        ha = arena_neu(); hn[0] = kern_reiter_titel(K, ha, REITER_SPIELE, SORT_AZ, &ht[0]); hn[1] = kern_reiter_titel(K, ha, REITER_MEDIEN, SORT_AZ, &ht[1]);
        h_nr = K->FUNDE_NR; h_n = K->Funde.n; h_e = (void *)K->Funde.e;
    }
    int r = SKT[k].reiter == REITER_MEDIEN ? 1 : 0;
    for (int i = 0; i < hn[r]; i++) { const ktitel *t = &ht[r][i]; if (t->id && ken && strstr(ken, t->id)) return rt_herkunft(t); }
    for (int i = 0; i < hn[r]; i++) { const ktitel *t = &ht[r][i]; if (t->name && SKT[k].name && kern_titel_gleich(t->name, SKT[k].name)) return rt_herkunft(t); }
    return NULL;
}
/* ui_sicher SS1 (1.9 app.c:7724: → "Teile wählen" in jedem Bereich, auch Apps/Programmordner): ein Teil mit mehreren Einträgen öffnet sich -
 * vorher nicht bei Spiel/App (Bereich 1/6), dort ging nur alles oder nichts. Kopien beim Payload-Verwalter bleiben eigene Zeilen (sk_verwalter) */
static bool sk_p_auf(int p) { return SKP[p].n > 1; }
static void sk_wahl(int j, bool an);
static void sk_p_umschalten(int p)   /* ✕ auf einem Teil: alle seine Einträge an bzw. aus */
{
    gz *z = sp_z(); bool alle = true; int frei = 0;
    for (int q = 0; q < SKP[p].n; q++) { int j = SKR[SKP[p].a + q]; if (sp_tab == 1 && RW_GESPERRT(z[j].zustand)) continue; frei++; if (z[j].wahl && !*z[j].wahl) alle = false; }   /* NEU 2.0 (4d): Gesperrtes zählt nicht */
    if (!frei) { int g0 = RW_KONTO_WEG; for (int q = 0; q < SKP[p].n; q++) { int j = SKR[SKP[p].a + q]; if (RW_GESPERRT(z[j].zustand)) { g0 = z[j].zustand; break; } } kurz(RW_GESP_KURZ(g0)); return; }
    for (int q = 0; q < SKP[p].n; q++) { int j = SKR[SKP[p].a + q]; if (!(sp_tab == 1 && RW_GESPERRT(z[j].zustand))) sk_wahl(j, !alle); }
}
/* gezeigte Kacheln der aktuellen Ebene neu ordnen */
static void sk_sicht(void)
{
    gz *z = sp_z(); int n = sp_n(), tb = sp_tab;
    if (sk_tab_fuer != tb || sk_nr_fuer != (tb ? rwg_fuer : sw_fuer) || sk_n_fuer != n || (tb == 0 && sk_vs_fuer != sw_vs)) {
        bool war_offen = sk_offen[tb] >= 0, war_teil = sk_teil[tb] >= 0;   /* Prüfung 748 P2-3: alte Nummern gelten nach dem Neuaufbau nicht mehr */
        sk_bauen();
        sk_offen[tb] = -1;
        if (war_offen && sk_m_offen[tb][0]) for (int k = 0; k < SKTn; k++) if (!strcasecmp(SKT[k].key, sk_m_offen[tb])) sk_offen[tb] = k;
        sk_teil[tb] = war_teil && sk_offen[tb] >= 0 ? sk_teil_finden(tb, sk_offen[tb]) : -1;
        if (sk_teil[tb] < 0) sk_rf[tb] = 0;
        if (sk_offen[tb] < 0) { sk_tf[tb] = 0; sk_top[tb] = 0; }
    }
    if (sk_offen[tb] >= SKTn) sk_offen[tb] = -1;   /* Grenzen - nie über das Ende der Kacheln bzw. Zeilen */
    {   /* ui_sicher SS9 (1.9: die Bereiche gab es nur mit Einträgen, angefangen wurde beim ersten): Reiter ohne Kacheln - der erste mit Kacheln */
        int c[3] = { 0, 0, 0 }; for (int k = 0; k < SKTn; k++) if (SKT[k].reiter >= 0 && SKT[k].reiter < 3) c[SKT[k].reiter]++;
        if (sk_reiter[tb] < 0 || sk_reiter[tb] > 2 || !c[sk_reiter[tb]]) { int r0 = sk_reiter[tb] >= 0 && sk_reiter[tb] <= 2 ? sk_reiter[tb] : 0; sk_reiter[tb] = r0; for (int r = 0; r < 3; r++) if (c[r]) { sk_reiter[tb] = r; break; } if (sk_reiter[tb] != r0) { sk_offen[tb] = sk_teil[tb] = -1; sk_fok[tb] = sk_top[tb] = 0; } }
    }
    if (sk_offen[tb] < 0 || sk_teil[tb] >= n) sk_teil[tb] = -1;
    if (SKVcap < n + SKTn + 2) { int c = n + SKTn + 64; int *x = realloc(SKV, sizeof(int) * (size_t)c); if (!x) return; SKV = x; SKVcap = c; }
    SKVn = 0;
    int e = sk_ebene();
    if (e == 0) {
        for (int k = 0; k < SKTn; k++) if (SKT[k].reiter == sk_reiter[tb]) SKV[SKVn++] = k;
        qsort(SKV, (size_t)SKVn, sizeof *SKV, sk_k_vgl);
    } else if (e == 1) {   /* NEU t2: Teile je Konto (sk_teile_bauen) */
        /* NEU 2.0 (Prüfung 752 Nr. 4): "Stand davor" ändert die Größe, die Kachel Spielstände/Trophäen sortiert beim Neuaufbau nach Größe um - der
         * Fokus folgt dem Teil (Kopfzeile + Konto), nicht der Zeilennummer; nur wenn die Teile zuletzt für dieselbe Kachel gebaut wurden */
        int f_i0 = -1; char f_kid[9] = "";
        if (sk_tp_k == sk_offen[tb] && sk_tp_tb == tb && sk_tf[tb] >= 0 && sk_tf[tb] < SKPn) { f_i0 = SKP[sk_tf[tb]].i0; memcpy(f_kid, SKP[sk_tf[tb]].kid, 9); }
        sk_teile_bauen(sk_offen[tb]); sk_streifen_i = -1; sk_tp_k = sk_offen[tb]; sk_tp_tb = tb;
        for (int q = 0; f_i0 >= 0 && q < SKPn; q++) if (SKP[q].i0 == f_i0 && !strcmp(SKP[q].kid, f_kid)) { sk_tf[tb] = q; break; }
        for (int q = 0; q < SKPn; q++) {
            SKV[SKVn++] = q;
            if (sk_streifen_i < 0 && z[SKP[q].i0].kat == 4) for (int m = 0; m < SKP[q].n; m++) if (z[SKR[SKP[q].a + m]].aufn) { sk_streifen_i = q; break; }
        }
    } else {
        int i0 = sk_teil[tb], ie = sk_teil_ende(i0);
        for (int j = i0; j < ie; j++) { char id[9]; sk_konto_id(j, id); if (!strcmp(id, sk_teil_kid[tb]) && !sk_verwalter(j)) SKV[SKVn++] = j; }   /* nur die Einträge dieses Kontos; ui_sicher SS1: Kopien beim Verwalter haben eine eigene Zeile */
    }
    int *f = e == 0 ? &sk_fok[tb] : e == 1 ? &sk_tf[tb] : &sk_rf[tb];
    if (*f >= SKVn) *f = SKVn ? SKVn - 1 : 0;
    if (*f < 0) *f = 0;
    sk_merken(tb);   /* Prüfung 748 P2-3 */
}
static bool sk_e2_aufn(void) { int i0 = sk_teil[sp_tab]; return sk_ebene() == 2 && i0 >= 0 && i0 < sp_n() && sp_z()[i0].kat == 4; }   /* Aufnahmen: Raster */
static bool sk_liste(void) { int e = sk_ebene(); return e == 1 || (e == 2 && !sk_e2_aufn()); }
static int sk_spalten(void) { return sk_ebene() == 0 ? RW_SP0 : sk_liste() ? 1 : 5; }   /* NEU 2.0 (h3): Übersicht 10 je Reihe wie die Löschseite */
static int *sk_fok_p(void) { int e = sk_ebene(); return e == 0 ? &sk_fok[sp_tab] : e == 1 ? &sk_tf[sp_tab] : &sk_rf[sp_tab]; }
/* NEU t2: wie viele Einträge ab top in die Liste passen (gleiche Rechnung wie rw_liste in rueckwahl.h) bzw. Zeilen im Raster (rw_raster_zeilen) */
static int sk_kat_v(int i) { return sk_ebene() == 1 ? sp_z()[SKP[SKV[i]].i0].kat : sp_z()[SKV[i]].kat; }
static int sk_passt(int top)
{
    bool e1 = sk_ebene() == 1; int h = 0, c = 0;
    for (int i = top; i < SKVn; i++) {
        bool ueb = e1 && (i == top || sk_kat_v(i) != sk_kat_v(i - 1)), st = e1 && i == sk_streifen_i;
        int hh = rw_lz_hoehe(ueb, st);
        if (h + hh - RW_LZ_GAP > RW_L_H) break;
        h += hh; c++;
    }
    return c < 1 ? 1 : c;
}
static int sk_zeilen_sicht(void) { return sk_liste() ? sk_passt(sk_top[sp_tab]) : rw_raster_zeilen(sk_ebene(), SKVn); }
static void sk_wahl(int j, bool an)   /* wie sp_umschalten: setzen und merken, was vom Vorgabewert abweicht */
{
    gz *z = sp_z(); if (!z[j].wahl) return;
    if (an && sp_tab == 1 && RW_GESPERRT(z[j].zustand)) { *z[j].wahl = false; kurz(RW_GESP_KURZ(z[j].zustand)); return; }   /* NEU 2.0 (4d): Konto gibt es nicht mehr - nicht anhakbar */
    *z[j].wahl = an;
    if (an && sp_tab == 1 && z[j].inst && z[j].kat == 1 && z[j].zustand == SI_FEHLT) kurz(RW_ZUSATZ_HINWEIS);   /* NEU 2.0 (.43) */
    if (sp_tab == 0) {
        bool jb = !sw_vorgabe_an(z[j].kat);
        sw_aus_setzen(z[j].schl, !jb && !*z[j].wahl);
        if (z[j].schl) { size_t l = strlen(z[j].schl) + 2; char *t2 = malloc(l); if (t2) { snprintf(t2, l, "+%s", z[j].schl); sw_aus_setzen(t2, *z[j].wahl); free(t2); } }
    }
}
/* □: alle Zeilen einer Liste an bzw. aus - was nur einzeln geht (Neueres auf der PS5, Unlesbares, halbe Stände), bleibt wie bei sp_alle_bereich */
static void sk_alle(const int *rows, int rn)
{
    gz *z = sp_z(); int da = 0; bool alle = true;
    pthread_mutex_lock(&siu_m); bool schutz = sp_tab == 0 && (siu_bereinigt() || (siu_da && SIU.zu_unterbrochen)); pthread_mutex_unlock(&siu_m);
    #define SK_GESCHUETZT(j) ((schutz && z[j].zustand == SI_ANDERS && z[j].kat != 7) || (sp_tab == 1 && (z[j].zustand == SI_NEUER || z[j].zustand == -1 || RW_GESPERRT(z[j].zustand))))
    for (int q = 0; q < rn; q++) { int j = rows[q]; if (z[j].wahl && !SK_GESCHUETZT(j)) { da++; if (!*z[j].wahl) alle = false; } }
    if (!da) {
        bool an = false; for (int q = 0; q < rn; q++) if (z[rows[q]].wahl && *z[rows[q]].wahl) an = true;
        if (!an) {
            bool nur_kw = sp_tab == 1 && rn > 0; int g0 = RW_KONTO_WEG; for (int q = 0; q < rn && nur_kw; q++) if (z[rows[q]].wahl) { if (!RW_GESPERRT(z[rows[q]].zustand)) nur_kw = false; else g0 = z[rows[q]].zustand; }   /* NEU 2.0 (4d) */
            bool neuer = false; for (int q = 0; q < rn && !neuer; q++) neuer = z[rows[q]].wahl && z[rows[q]].zustand == SI_NEUER;   /* ui_sicher SS10 (1.9 app.c:7687-7689): nur, wenn wirklich Neueres im Weg ist */
            if (sp_tab == 1 && (nur_kw || neuer)) kurz(nur_kw ? RW_GESP_KURZ(g0) : T("Was auf der PS5 neuer ist, bitte einzeln anhaken", "Tick what is newer on the PS5 one at a time"));
            return;
        }
        alle = true;
    }
    for (int q = 0; q < rn; q++) { int j = rows[q]; if (!z[j].wahl || (SK_GESCHUETZT(j) && !alle)) continue; sk_wahl(j, !alle); }
    #undef SK_GESCHUETZT
}
static const char *sk_teil_name(int i0)
{
    gz *z = sp_z(); int k = z[i0].kat;
    /* NEU 2.0 (Konsolentest .43 26.12.2026: FileDen und Playden standen beim Zurückholen als "Spiel"): unter Spiele wird nur gesichert, was
     * KEIN Spiel ist - Homebrew-Programmordner und Daten von Programmen, die die PS5 als Spiel führt (kern_sicherung.c spiele_teil_sicherbar,
     * Release 1.9: "als Programmordner"). Darum in beiden Reitern derselbe Name; die Kachel bleibt wie auf der Löschseite unter Spiele. */
    if (k == 1) return T("Programmordner", "program folder");
    if (k == 6) return T("App", "App");
    if (sk_teil_kat_name_ok(k)) return sk_gross_erst(kern_kat_name(k));
    return z[i0].block && z[i0].block[0] ? z[i0].block : z[i0].text;
}
/* NEU 2.0 (26.12.): Name eines Eintrags in der geöffneten Kachel ohne den Titel vorne ("ASTRO PLAYROOM – Spielstände" -> "Spielstände") */
static const char *sk_eintrag_name(int idx)
{
    const gz *g = &sp_z()[idx]; const char *t2 = g->text ? g->text : "", *st = " – ";
    size_t sl = strlen(st);
    if (g->kat == 4) { const char *k = sk_ken_klammer(t2), *w = k ? strstr(k, st) : NULL; if (w && w[sl]) return w + sl; }   /* F-059: hinter der Kennung, nicht hinter dem ersten Strich */
    /* F-049 (.44, 29.12.2026 23:45): bei Aufnahmen heißt der Block wie seine erste Zeile samt "– Trophäen-Video vom …" - übrig blieb von ihr nur das Konto */
    if (g->block && g->block[0] && !(g->kat == 4 && strstr(g->block, st)) && !strncmp(t2, g->block, strlen(g->block)) && !strncmp(t2 + strlen(g->block), st, sl) && t2[strlen(g->block) + sl]) return t2 + strlen(g->block) + sl;
    /* NEU t2: "Aufnahmen von Echtes Spiel (PPSA55555) – Screenshot (…)" -> "Screenshot (…)" - der Titel steht schon darüber (Block bzw. Name der Kachel) */
    const char *ref = g->block && g->block[0] ? g->block : sk_offen[sp_tab] >= 0 && sk_offen[sp_tab] < SKTn ? SKT[sk_offen[sp_tab]].name : NULL;
    size_t bl = ref ? strlen(ref) : 0;
    const char *m = strstr(t2, st), *fb = bl ? strstr(t2, ref) : NULL, *bm = ref ? strstr(ref, st) : NULL;
    if (m && m[sl] && bm && bm - ref == m - t2 && !strncmp(t2, ref, (size_t)(m - t2))) return m + sl;   /* Block = erste Zeile desselben Titels (Aufnahmen) */
    if (m && m[sl] && fb && fb + bl <= m) t2 = m + sl;
    return t2;
}
/* Spielkennung (z. B. PPSA01326, CUSA12345) aus dem Pfad des Eintrags - unterscheidet zwei gleich heißende Einträge (Fassungen aus zwei Regionen) */
/* NEU 2.0 (28.12.2026, .43): bei Aufnahmen steht vorne die Galerie (/photo/NPXS40087/CUSA00003/...) - gemeint ist das Spiel dahinter */
static const char *sk_kennung(int idx)
{
    const char *p = sp_z()[idx].schl, *g = p && sp_z()[idx].kat == 4 ? strstr(p, "/NPXS40087/") : NULL;
    if (g) p = g + 10;
    for (; p && *p; p++) {
        int ok = 1; for (int i = 0; i < 4 && ok; i++) ok = p[i] >= 'A' && p[i] <= 'Z';
        for (int i = 4; i < 9 && ok; i++) ok = p[i] >= '0' && p[i] <= '9';
        if (ok && (p[9] < '0' || p[9] > '9') && (p == sp_z()[idx].schl || p[-1] < 'A' || p[-1] > 'Z')) return a_kopie_n(fa, p, 9);
    }
    return NULL;
}
/* gibt es in der geöffneten Kachel einen zweiten Eintrag mit demselben Namen und anderer Kennung? (F-059: zwei Screenshots derselben Minute hatten beide "CUSA00003" davor) */
static bool sk_name_doppelt(int idx)
{
    const char *n = sk_eintrag_name(idx);
    const char *a = sk_kennung(idx), *b;
    for (int i = 0; a && i < SKVn; i++) if (SKV[i] != idx && !strcmp(sk_eintrag_name(SKV[i]), n) && (!(b = sk_kennung(SKV[i])) || strcmp(a, b))) return true;
    return false;
}
/* NEU 2.0 (h3): Info-Karte - Aufteilung je Bereich wie auf der Löschseite ("Spielstände 4,0 GB · Trophäen 91 MB"); ohne Vergleich die Zahl der Einträge */
static const char *sk_aufteilung(int k)
{
    if (k < 0 || k >= SKTn) return NULL;
    gz *z = sp_z(); const sk_t *s = &SKT[k]; bool gr = sp_tab == 1 || sw_vs_ok; const char *r = "";
    static const int ord[7] = { 1, 6, 2, 4, 3, 5, 7 };   /* wie die Löschseite: Spiel/App, Spielstände, Bilder & Videos, Trophäen, ... */
    for (int oi = 0; oi < 7; oi++) {
        int q = ord[oi], c = 0, j0 = -1; long long b = 0;
        for (int i = 0; i < s->n; i++) { int j = SKI[s->a + i]; if (z[j].kat != q) continue; c++; b += z[j].bytes; if (j0 < 0) j0 = j; }
        if (!c) continue;
        const char *nm = q == 1 || q == 6 ? sk_teil_name(j0) : rt_gross_erst(kern_kat_name(q));
        r = VERB(fa, r, r[0] ? " · " : "", nm, " ", gr ? kern_groesse_text(fa, b) : VERB(fa, a_fmt(fa, "%d", c), EINTRAEGE(c)));
    }
    return r[0] ? r : NULL;
}
/* Dritte Zeile einer Kachel der Übersicht - kurz genug für ihre Breite (133 Pixel bei Schrift 16 bis 13) in jeder Sprache. da_Chris86 29.12.2026
 * 16:19 (.44, Fotos): "auch bisschen abgeschnitten" - "1 anders als in …", "auf der PS5 ne…", "installiert · 11 v…". Der ganze Wortlaut steht in der
 * geöffneten Kachel (rw_zustand_text). NEU 2.0 (.43, GTA IV): ist das Spiel installiert und fehlt nur etwas daraus, sagt die Kachel, was fehlt; bei
 * den Sammelkacheln unter Weiteres (Spielstände, Trophäen ...) gibt es kein "installiert". zn: so viele Einträge haben diesen Zustand */
static const char *sk_kurz(const sk_t *s, int zu, int zn)
{
    const bool teil = zn > 0 && zn < s->n, inst = s->inst && s->reiter != REITER_WEITERES; const int f = s->fehlt_n, y = s->teil_n;
    if (zu == -1) return T("nicht alles lesbar", "partly unreadable");
    if (RW_GESPERRT(zu)) return T("Konto fehlt", "account missing");
    if (sp_tab == 0) {
        if (zu == SI_ANDERS) return teil ? a_fmt(fa, T("%d geändert", "%d changed"), zn) : T("geändert", "changed");
        if (zu == SI_FEHLT && teil) return a_fmt(fa, T("%d neu", "%d new"), zn);
        return rw_zustand_text(0, zu);
    }
    if (zu == SI_ANDERS) return !teil ? T("weicht ab", "differs") : zn == 1 ? T("1 weicht ab", "1 differs") : a_fmt(fa, T("%d weichen ab", "%d differ"), zn);
    if (zu == SI_NEUER) return teil ? a_fmt(fa, T("%d neuer", "%d newer"), zn) : T("PS5 ist neuer", "PS5 is newer");
    if (zu != SI_FEHLT) return rw_zustand_text(1, zu);
    if (inst && s->nur_ordner) return f == 1 ? T("Ordner fehlt", "folder missing") : a_fmt(fa, T("%d Ordner fehlen", "%d folders missing"), f);
    if (y > 1 && (f < y || inst)) return f == 1 ? a_fmt(fa, T("1 von %d fehlt", "1 of %d missing"), y) : a_fmt(fa, T("%d von %d fehlen", "%d of %d missing"), f, y);
    return inst ? T("Teil fehlt", "part missing") : rw_zustand_text(1, SI_FEHLT);
}
static void sk_kachel_daten(int idx, rw_kachel *q)
{
    gz *z = sp_z(); int e = sk_ebene(); memset(q, 0, sizeof *q);
    bool zust = sp_tab == 1 || sw_vs_ok;
    if (e == 0) {
        const sk_t *s = &SKT[idx];
        q->t = s->name; q->bild = s->bild; q->kat = sk_k_kat(s);
        q->art = s->reiter == REITER_WEITERES ? 1 : 0; q->haken = sk_haken_k(idx);
        q->gr = zust && (s->bytes > 0 || (s->zu >= 1 && s->zu <= 4)) ? kern_groesse_text(fa, s->bytes) : NULL;   /* ui_sicher SS12 (1.9 22.12.2026): auch "0 Byte" statt leer */
        int an = 0, zn = 0; for (int i = 0; i < s->n; i++) { const gz *g = &z[SKI[s->a + i]]; if (*g->wahl) an++; if (s->zu && g->zustand == s->zu) zn++; }
        q->zu = zust ? s->zu : 0;
        /* NEU 2.0 (h3, wie die Löschseite): gewählt zeigt der Haken oben rechts - darunter der Zustand (fehlt, neu, schon gesichert ...) */
        q->unter = q->zu ? sk_kurz(s, q->zu, zn) : an ? a_fmt(fa, T("%d von %d gewählt", "%d of %d selected"), an, s->n) : NULL;
        q->uf = q->zu ? rw_zustand_farbe(sp_tab, q->zu) : an ? S_TEXT_W : S_GRAU;
    } else if (e == 1) {   /* NEU t2: ein Teil (Block, ggf. nur die Einträge eines Kontos) als Zeile - Unterzeile: wem, wie viele, Zustand */
        const sk_p *p = &SKP[idx]; int i0 = p->i0, an = 0, c[5] = { 0 }, kw = 0, kz = RW_KONTO_WEG; long long b = 0; bool unl = false;
        for (int m = 0; m < p->n; m++) { int j = SKR[p->a + m]; b += z[j].bytes; if (*z[j].wahl) an++; if (z[j].zustand >= 1 && z[j].zustand <= 4) c[z[j].zustand]++; else if (z[j].zustand == -1) unl = true; else if (RW_GESPERRT(z[j].zustand)) { kw++; kz = z[j].zustand; } }
        q->gesp = sp_tab == 1 && kw > 0 && kw == p->n;   /* NEU 2.0 (4d): nur Einträge eines Kontos, das es nicht mehr gibt - Schloss */
        q->kat = z[i0].kat; q->t = sk_p_name(idx); q->haken = an == 0 ? 0 : an >= p->n - (sp_tab == 1 ? kw : 0) ? 2 : 1;   /* ui_sicher SS3: Gesperrtes zählt nicht mit */
        bool sm = sk_sammel(sk_offen[sp_tab]);   /* NEU 2.0 (22:43): Spielstände/Trophäen unter Weiteres - kleines Kachelbild des Spiels in der Zeile */
        q->art = (q->kat == 1 || q->kat == 6 || sm) ? 0 : 1;
        q->bild = sk_p_bild(p);
        q->gr = zust ? kern_groesse_text(fa, b) : NULL;
        q->zu = zust ? (unl ? -1 : c[SI_FEHLT] ? SI_FEHLT : c[SI_ANDERS] ? SI_ANDERS : c[SI_NEUER] ? SI_NEUER : c[SI_GLEICH] ? SI_GLEICH : kw ? kz : 0) : 0;
        /* NEU 2.0 (Auftrag 26.12. Punkt 3, wie 1.9 sp_zustand_kurz bei einer einzelnen Zeile): ein Teil mit EINEM Eintrag zeigt dessen Stand
         * ("Stand 18.12., 12:00" bzw. "Stand davor ...") - dort wechselt → den Stand, ohne den Teil zu öffnen */
        const char *zt = q->zu ? (p->n == 1 && zust ? sp_zustand_kurz(&z[SKR[p->a]]) : rw_zustand_text(sp_tab, q->zu)) : NULL;
        if (p->n > 1 && zt && q->zu >= 1 && q->zu <= 4 && c[q->zu] > 0 && c[q->zu] < p->n) zt = a_fmt(fa, "%d %s", c[q->zu], zt);   /* ui_sicher SS2 (1.9 app.c:7455-7457): "1 fehlt auf der PS5" */
        if (p->n > 1 && sp_tab == 1 && q->zu > 0 && zt) {   /* ui_sicher SS6 (1.9 app.c:7458-7467): haben alle Einträge denselben Stand, steht er auch hier */
            const char *d0 = NULL; bool gleich = true;
            for (int m = 0; m < p->n && gleich; m++) { const gz *g = &z[SKR[p->a + m]]; if (g->zeit <= 0 || (g->rz && g->rz->stand == 1)) { gleich = false; break; } const char *d = sp_datum(g->zeit, true); if (!d0) d0 = d; else if (strcmp(d0, d)) gleich = false; }
            if (gleich && d0 && d0[0]) zt = VERB(fa, zt, " · ", a_fmt(fa, T("Stand %s", "from %s"), d0));
        }
        if (p->n == 1 && z[SKR[p->a]].dn > 0) { int dn = z[SKR[p->a]].dn; zt = sk_verb(zt, dn == 1 ? T("1 Datei", "1 file") : a_fmt(fa, T("%d Dateien", "%d files"), dn), NULL); }   /* ui_sicher SS7 (1.9 app.c:7472) */
        const char *vor = sm && q->kat == 3 ? sk_p_zusatz(idx) : NULL;   /* Trophäen unter Weiteres: Liste bzw. Fortschritt steht vorn */
        const char *wo = (q->kat == 1 || q->kat == 6) && !sk_p_ort(idx) ? sk_ort_text(&SKR[p->a], p->n) : NULL;   /* wie die Löschseite: wo Spiel/App liegt */
        q->unter = sk_verb(sk_verb(vor, sk_p_ort(idx), wo), sk_konto_text(SKR[p->a]), sk_verb(p->n > 1 ? VERB(fa, a_fmt(fa, "%d", p->n), EINTRAEGE(p->n)) : NULL, zt, NULL));
        q->uf = q->zu ? rw_zustand_farbe(sp_tab, q->zu) : S_GRAU;
    } else {
        const gz *g = &z[idx]; const char *t2 = sk_eintrag_name(idx);
        q->t = t2; q->kat = g->kat; q->art = 1; q->haken = *g->wahl ? 2 : 0; q->aufn = g->aufn;
        if (g->kat == 3 && g->bild && !strncmp(g->bild, "NPWR", 4) && SKVn > 1) { q->art = 0; q->bild = g->bild; }   /* F-050: mehrere Trophäen-Listen - jede Zeile mit ihrem Bild */
        q->gesp = sp_tab == 1 && RW_GESPERRT(g->zustand);   /* NEU 2.0 (4d) */
        q->gr = g->bytes > 0 || (g->bytes == 0 && g->zustand > 0 && zust) ? kern_groesse_text(fa, g->bytes) : NULL;
        q->zu = g->zustand; q->unter = sp_zustand_kurz(g); q->uf = q->zu ? rw_zustand_farbe(sp_tab, q->zu) : S_GRAU;
        if (g->dn > 0) q->unter = sk_verb(q->unter, g->dn == 1 ? T("1 Datei", "1 file") : a_fmt(fa, T("%d Dateien", "%d files"), g->dn), NULL);   /* ui_sicher SS7 (1.9 app.c:7472): Zahl der Dateien an der Zeile */
        if (sk_name_doppelt(idx)) {   /* zwei gleich heißende Einträge: die Spielkennung darunter */
            const char *kn = sk_kennung(idx);
            if (kn) { q->unter = q->unter && q->unter[0] ? VERB(fa, kn, " · ", q->unter) : kn; if (!q->zu) q->uf = S_GRAU; }
        }
    }
}
/* rw_sicht im Kachel-Aufbau füllen (nach sp_sicht_fuellen: Kopf, Status, Knopf und Ladezustand stehen schon) */
static void sk_sicht_fuellen(rw_sicht *v, rw_kachel *kz)
{
    sk_sicht();
    int tb = sp_tab, e = sk_ebene(), sp = sk_spalten(), *f = sk_fok_p(), zs = sk_zeilen_sicht();
    v->kacheln = true; v->k_ebene = e; v->k_spalten = sp; v->k_ges = SKVn; v->k_fok = *f;
    v->kz = kz; v->kn = 0;
    if (sk_liste()) {   /* NEU t2: Zeilenliste - zeilenweise weiter, nur ganze Zeilen */
        int *t = &sk_top[tb]; if (*t > *f) *t = *f; if (*t < 0) *t = 0;
        while (*t < *f && *f - *t >= sk_passt(*t)) (*t)++;
        v->k_top = *t; int c = sk_passt(*t);
        for (int i = v->k_top; i < SKVn && v->kn < c && v->kn < RW_KN; i++) sk_kachel_daten(SKV[i], &kz[v->kn++]);
        int pg = 0, cur = 0; for (int a = 0; a < SKVn; a += sk_passt(a)) { if (*f >= a) cur = pg; pg++; }
        v->k_seite = pg > 1 ? a_fmt(fa, T("Seite %d von %d", "page %d of %d"), cur + 1, pg) : NULL;
    } else {
        int z0 = sk_top[tb] / sp, zf = *f / sp;
        if (zf < z0) z0 = zf; if (zf >= z0 + zs) z0 = zf - zs + 1; if (z0 < 0) z0 = 0;
        sk_top[tb] = z0 * sp; v->k_top = sk_top[tb];
        for (int i = v->k_top; i < SKVn && v->kn < zs * sp && v->kn < RW_KN; i++) sk_kachel_daten(SKV[i], &kz[v->kn++]);
        /* Prüfung 750 (außerhalb des Diffs): zeilenweiser Bildlauf - wie die Löschseite (kacheln.c) rechnen: ist die letzte Reihe sichtbar, die
         * letzte Seite, sonst gerundet (vorher bei 31-50 Kacheln "Seite 1 von 2", obwohl die letzte Reihe schon zu sehen war) */
        rw_raster rr = rw_raster_von(e, SKVn); int zeilen = (SKVn + sp - 1) / sp, rh = rr.th + rr.gap, oh = rr.oh, py = z0 * rh, gesamt = zeilen * rh - rr.gap;
        int seiten = gesamt > oh ? (gesamt + oh - 1) / oh : 1, sn = z0 + zs >= zeilen ? seiten : (py + oh / 2) / oh + 1; if (sn > seiten) seiten = sn;
        v->k_seite = seiten > 1 ? a_fmt(fa, T("Seite %d von %d", "page %d of %d"), sn, seiten) : NULL;
    }
    v->k_auf = e == 1 && SKVn > 0 && sk_p_auf(SKV[*f]);
    v->st_n = 0; v->st_i = -1;
    if (e == 1 && sk_streifen_i >= 0) {   /* Bilderstreifen unter der Aufnahmen-Zeile */
        const sk_p *p = &SKP[sk_streifen_i]; gz *zz = sp_z(); v->st_i = sk_streifen_i;
        for (int m = 0; m < p->n && v->st_n < RW_STREIFEN; m++) { const char *au = zz[SKR[p->a + m]].aufn; if (au) v->st_id[v->st_n++] = au; }
    }
    /* Reiter Spiele / Medien / Weiteres statt der Bereiche */
    v->bn = 0;
    for (int rr = 0; rr < 3; rr++) {
        int c = 0, an = 0; for (int k = 0; k < SKTn; k++) if (SKT[k].reiter == rr) { c++; if (sk_haken_k(k)) an++; }
#ifdef VORSCHAU
        if (getenv("VORSCHAU_REITER_ZAHL")) { int zv = atoi(getenv("VORSCHAU_REITER_ZAHL")); c = zv > 1 ? zv : 456; an = zv > 1 ? zv / 3 : 123; }   /* NEU 2.0 (Prüfung 751 Nr. 3): engster Fall der Reiter - alle drei mit "123 von 456" (Zahl > 1: c = Zahl, für noch engere Fälle) */
#endif
        if (!c && rr != sk_reiter[tb]) continue;
        v->ber[v->bn] = rt_name(rr); v->ber_k[v->bn] = rr == 0 ? 1 : rr == 1 ? 6 : 5; v->ber_n[v->bn] = c; v->ber_an[v->bn] = an;
        if (rr == sk_reiter[tb]) v->bi = v->bn;
        v->bn++;
    }
    /* Zeile über den Kacheln */
    long long sb = 0; int gew = 0; gz *zg = sp_z();
    for (int i = 0; i < SKVn; i++) {
        if (e == 0) { sb += SKT[SKV[i]].bytes; continue; }
        if (e == 1) { const sk_p *p = &SKP[SKV[i]]; bool an = false; for (int m = 0; m < p->n; m++) { sb += zg[SKR[p->a + m]].bytes; if (*zg[SKR[p->a + m]].wahl) an = true; } if (an) gew++; }
        else { sb += zg[SKV[i]].bytes; if (*zg[SKV[i]].wahl) gew++; }
    }
    const char *gr_t = sb > 0 && (tb == 1 || sw_vs_ok) ? kern_groesse_text(fa, sb) : NULL;
    /* NEU t2: Ebene 0 "6 Titel · 406 KB · größte zuerst"; Ebene 1 ohne den Namen (steht links in der Info-Karte) "3 Teile · 1 von 3 gewählt · 406 KB";
     * Ebene 2 "Titel › Bereich · Konto · 4 Einträge · 2 gewählt · 406 KB" */
    if (e == 0) v->info = sk_verb(sk_reiter[tb] == REITER_WEITERES ? BEREICHE_N(SKVn) : TITEL_N(SKVn), gr_t, sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first"));   /* NEU 2.0: Weiteres wie die Löschseite "n Bereiche" */
    else if (e == 1) v->info = sk_verb(SKVn == 1 ? T("1 Teil", "1 part") : a_fmt(fa, T("%d Teile", "%d parts"), SKVn), gew ? a_fmt(fa, T("%d von %d gewählt", "%d of %d selected"), gew, SKVn) : NULL, gr_t);
    else v->info = sk_verb(VERB(fa, SKT[sk_offen[tb]].name, " › ", sk_sammel(sk_offen[tb]) ? sk_spiel_i(sk_teil[tb]) : sk_teil_name(sk_teil[tb])), sk_teil_kid[tb][0] && SKVn ? sk_konto_text(SKV[0]) : NULL,   /* NEU 2.0 (22:43): "Spielstände › Spiel" */
                           sk_verb(VERB(fa, a_fmt(fa, "%d", SKVn), EINTRAEGE(SKVn)), gew ? a_fmt(fa, T("%d gewählt", "%d selected"), gew) : NULL, gr_t));
    v->blk_n = 0; v->n = 0; v->ges = SKVn;
    /* Kasten rechts */
    v->k_titel = NULL; v->k_n = 0; v->k_art = 0; v->k_st = NULL; v->quadrat = NULL;
    if (SKVn > 0) {
        int idx = SKV[*f];
        if (e == 0) {
            const sk_t *s = &SKT[idx]; gz *z = sp_z();
            v->k_titel = s->name; v->k_bild = s->bild; v->k_kat = sk_k_kat(s);
            v->k_unter = VERB(fa, a_fmt(fa, "%d", s->n), EINTRAEGE(s->n), s->bytes > 0 && (tb == 1 || sw_vs_ok) ? VERB(fa, " · ", kern_groesse_text(fa, s->bytes)) : "");
            int done[8] = { 0 };
            for (int i = 0; i < s->n && v->k_n < RW_KASTEN; i++) {   /* je Bereich: Zustand */
                int j = SKI[s->a + i], k = z[j].kat; if (k < 0 || k > 7 || done[k]) continue; done[k] = 1;
                int c = 0, an = 0; long long b = 0; int cz[5] = { 0 };
                for (int q = 0; q < s->n; q++) { int jj = SKI[s->a + q]; if (z[jj].kat != k) continue; c++; b += z[jj].bytes; if (*z[jj].wahl) an++; if (z[jj].zustand >= 1 && z[jj].zustand <= 4) cz[z[jj].zustand]++; }
                int zz = cz[SI_FEHLT] ? SI_FEHLT : cz[SI_ANDERS] ? SI_ANDERS : cz[SI_NEUER] ? SI_NEUER : cz[SI_GLEICH] ? SI_GLEICH : 0;
                const char *zt = (tb == 1 || sw_vs_ok) && zz ? rw_zustand_text(tb, zz) : "";
                if (zt[0] && cz[zz] > 0 && cz[zz] < c) zt = a_fmt(fa, "%d %s", cz[zz], zt);   /* ui_sicher SS2 (1.9 app.c:7455-7457) */
                v->k_f[v->k_n] = (k == 1 || k == 6) ? sk_teil_name(j) : kern_kat_name(k);
                v->k_t[v->k_n++] = VERB(fa, a_fmt(fa, "%d", c), EINTRAEGE(c), b > 0 && (tb == 1 || sw_vs_ok) ? VERB(fa, " · ", kern_groesse_text(fa, b)) : "", zt[0] ? " – " : "", zt, an ? a_fmt(fa, T(" · %d gewählt", " · %d selected"), an) : "");
            }
            /* ui_sicher SS4: □ in der Übersicht nimmt den Jailbreak nicht mit (1.9: eigener Bereich, □ wirkte je Bereich) - das steht dann im Hinweis */
            const char *hw = sk_ohne_jb(tb) ? T("✕ öffnet die Kachel, □ hakt alle Kacheln dieses Reiters an oder ab – außer Jailbreak.", "✕ opens the tile, □ ticks or unticks all tiles of this tab – except Jailbreak.")
                                            : T("✕ öffnet die Kachel, □ hakt alle Kacheln dieses Reiters an oder ab.", "✕ opens the tile, □ ticks or unticks all tiles of this tab.");   /* NEU 2.0 (h3) */
            /* ui_sicher SS11 (1.9 app.c:7499-7510): unten der farbige Satz zum Zustand der Kachel (sp_kasten_l rechnet ihn wie für einen Block); der
             * Bedienhinweis steht dann als letzter Absatz darüber - ohne Zustand (kein Vergleich) bleibt er unten wie bisher */
            { rw_sicht t2; memset(&t2, 0, sizeof t2); sp_kasten_l(&t2, SKI[s->a], &SKI[s->a], s->n, true, false, NULL); v->k_art = t2.k_art; v->k_st = t2.k_st; }
            if (v->k_art && v->k_st) { if (v->k_n < RW_KASTEN) { v->k_f[v->k_n] = NULL; v->k_t[v->k_n++] = hw; } }
            else { v->k_art = 5; v->k_st = hw; }
        } else if (e == 1) {   /* NEU t2: Info-Karte - Titel der Kachel, Größe, Kennung(en); darunter der markierte Teil (Name · wem) mit seinem Kasten */
            const sk_t *s = &SKT[sk_offen[tb]]; const sk_p *p = &SKP[idx]; gz *z = sp_z();
            sp_kasten_l(v, p->i0, &SKR[p->a], p->n, true, false, NULL);
            if (tb == 1 && p->n == 1) { const gz *g1 = &z[SKR[p->a]]; if (g1->rz && g1->rz->e && g1->rz->e->sn > 1) v->quadrat = g1->rz->stand ? T("Neuester Stand", "Latest state") : T("Stand davor", "Previous state"); }   /* NEU 2.0 (Punkt 3, wie 1.9) */
            v->k_titel = s->name; v->k_bild = s->bild;   /* Runde 2 (feste Regel): Bild des Titels (Spiel/App, sonst Spielstand/Trophäen-Liste), nie eine Aufnahme; NULL = Buchstaben */
            v->k_kat = sk_k_kat(s);
            v->k_gr = s->bytes > 0 && (tb == 1 || sw_vs_ok) ? kern_groesse_text(fa, s->bytes) : NULL;
            v->k_ken = sk_kennungen(&SKI[s->a], s->n);
            v->k_teil = sk_verb(sk_p_name(idx), sk_p_ort(idx), sk_konto_text(SKR[p->a]));
            v->k_herkunft = sk_herkunft(sk_offen[tb], v->k_ken);   /* Runde 2: Herkunft wie auf der Löschseite */
            v->k_auft = sk_aufteilung(sk_offen[tb]);   /* NEU 2.0 (h3): wie die Löschseite */
            if (sk_sammel(sk_offen[tb])) {   /* NEU 2.0 (22:43, wie ui19 auf der Löschseite): Bild der markierten Zeile (Spiel), sonst das Bereichssymbol; keine Titel-Kennung */
                const char *pb = sk_p_bild(p);
                if (pb && bild_fehlt(pb)) pb = NULL;   /* wie rt_info_bild (ui19): nur ein Bild, das es wirklich gibt */
                v->k_bild = pb; v->k_sym = !pb; v->k_ken = NULL;
                v->k_teil = sk_verb(sk_p_name(idx), z[p->i0].kat == 3 ? sk_p_zusatz(idx) : NULL, sk_konto_text(SKR[p->a]));
            }
        } else {
            sp_kasten_i(v, idx, false, true, NULL);
            const gz *g = &sp_z()[idx];
            { const char *kn = sk_name_doppelt(idx) ? sk_kennung(idx) : NULL; v->k_unter = kn ? VERB(fa, sk_eintrag_name(idx), " · ", kn) : sk_eintrag_name(idx); }   /* ohne den Titel davor, der steht schon darüber */
            /* NEU t2: Info-Karte - der markierte Eintrag als Titel, Größe, Kennung (Pflicht), Aufnahme groß */
            v->k_titel = sk_eintrag_name(idx); v->k_unter = sk_sammel(sk_offen[tb]) ? sk_spiel_i(idx) : SKT[sk_offen[tb]].name;   /* NEU 2.0 (22:43): unter Weiteres das Spiel */
            v->k_gr = g->bytes > 0 || (g->zustand > 0 && (tb == 1 || sw_vs_ok)) ? kern_groesse_text(fa, g->bytes) : NULL;
            v->k_ken = sk_kennungen(&idx, 1); v->k_aufn = g->aufn; v->k_herkunft = NULL;
            v->k_bild = SKT[sk_offen[tb]].bild;   /* Runde 2: ohne Aufnahme das Bild des Titels - nie das Bild eines Eintrags (das kann eine Aufnahme sein) */
            if (sk_sammel(sk_offen[tb])) { v->k_bild = g->bild && !bild_fehlt(g->bild) ? g->bild : NULL; v->k_sym = !v->k_bild; }   /* NEU 2.0 (22:43): Spielstand/Trophäen - Bild ihres Spiels (Kennung, nie eine Aufnahme) */
            if (tb == 1 && g->rz && g->rz->e && g->rz->e->sn > 1) v->quadrat = g->rz->stand ? T("Neuester Stand", "Latest state") : T("Stand davor", "Previous state");
        }
    }
}
/* Tasten im Kachel-Aufbau; false = nicht hier (△, Touchpad, ○ auf Ebene 0, Options laufen wie bisher) */
static bool sk_taste(int t)
{
    sk_sicht();
    int tb = sp_tab, e = sk_ebene(), sp = sk_spalten(), *f = sk_fok_p(), n = SKVn, zs = sk_zeilen_sicht();
    switch (t) {
    case T_LINKS: if (*f % sp > 0) (*f)--; return true;
    case T_RECHTS:
        if (e == 2 && tb == 1 && n > 0) {   /* Spielstand: Stand davor / neuester (wie bisher →) */
            gz *g = &sp_z()[SKV[*f]];
            if (g->rz && g->rz->e && g->rz->e->sn > 1) { g->rz->stand = g->rz->stand ? 0 : 1; sp_stand_zahlen(g); return true; }
        }
        /* NEU 2.0 (Auftrag 26.12. Punkt 3): ein Teil mit EINEM Eintrag öffnet sich nicht (✕ hakt ihn an) - in 1.9 war das eine einzelne Zeile, auf
         * der → den Stand wechselte (app.c 1.9: T_RECHTS bei !RWZ.kopf). Jetzt genauso auf der Zeile des Teils */
        if (e == 1 && tb == 1 && n > 0 && SKP[SKV[*f]].n == 1) {
            gz *g = &sp_z()[SKR[SKP[SKV[*f]].a]];
            if (g->rz && g->rz->e && g->rz->e->sn > 1) { g->rz->stand = g->rz->stand ? 0 : 1; sp_stand_zahlen(g); return true; }
        }
        if (*f % sp < sp - 1 && *f + 1 < n) (*f)++; return true;
    case T_HOCH: if (*f - sp >= 0) *f -= sp; return true;
    case T_RUNTER: if (*f + sp < n) *f += sp; else if (*f / sp < (n - 1) / sp) *f = n - 1; return true;
    case T_L2: *f -= zs * sp; if (*f < 0) *f = 0; return true;
    case T_R2: *f += zs * sp; if (*f > n - 1) *f = n > 0 ? n - 1 : 0; return true;
    case T_L1: case T_R1: {
        int rr = sk_reiter[tb];
        for (int s2 = 0; s2 < 3; s2++) { rr += t == T_R1 ? 1 : -1; if (rr < 0 || rr > 2) return true; int c = 0; for (int k = 0; k < SKTn; k++) if (SKT[k].reiter == rr) c++; if (c) break; }
        sk_reiter[tb] = rr; sk_fok[tb] = 0; sk_offen[tb] = -1; sk_teil[tb] = -1; sk_top[tb] = 0; return true;
    }
    case T_X:
        if (n <= 0) return true;
        if (e == 0) { sk_offen[tb] = SKV[*f]; sk_tf[tb] = 0; sk_teil[tb] = -1; sk_top[tb] = 0; sk_tp_k = -1; }   /* Prüfung 752 Nr. 4: frisch geöffnet - oben anfangen */
        else if (e == 1) { int p = SKV[*f]; if (sk_p_auf(p)) { sk_teil[tb] = SKP[p].i0; memcpy(sk_teil_kid[tb], SKP[p].kid, 9); sk_rf[tb] = 0; sk_top[tb] = 0; } else sk_p_umschalten(p); }
        else { int j = SKV[*f]; sk_wahl(j, !*sp_z()[j].wahl); }
        sk_merken(tb);   /* Prüfung 748 P2-3 */
        return true;
    case T_QUADRAT:
        if (n <= 0) return true;
        if (e == 2) sk_alle(SKV, SKVn);
        else if (e == 1) { int k = sk_offen[tb]; sk_alle(&SKI[SKT[k].a], SKT[k].n); }   /* geöffnete Kachel: Ganze Kachel an/aus */
        else {   /* NEU 2.0 (h3, da_Chris86 26.12.2026 18:50, wie 1.9 "pro Reiter alles auswählen" 21.12.2026 16:10): Übersicht - alle Kacheln des Reiters */
            int *rows = a_hole(fa, sizeof(int) * (size_t)(sp_n() + 1)), rn = 0; bool ohne = sk_ohne_jb(tb);
            /* ui_sicher SS4 (Entscheidung Hauptsitzung 27.12.2026): in 1.9 war Jailbreak ein eigener Bereich und □ wirkte je Bereich - hier nimmt □ die
             * Kachel Jailbreak nicht mit (einzeln bzw. in der geöffneten Kachel weiter anhakbar); steht sie allein im Reiter, ist sie "der Bereich" */
            for (int q = 0; q < SKVn; q++) { const sk_t *s = &SKT[SKV[q]]; if (ohne && sk_jb(SKV[q])) continue; for (int i = 0; i < s->n; i++) rows[rn++] = SKI[s->a + i]; }
            sk_alle(rows, rn);
        }
        return true;
    case T_KREIS:
        if (e == 2) { sk_teil[tb] = -1; sk_top[tb] = 0; return true; }
        if (e == 1) { sk_offen[tb] = -1; sk_top[tb] = 0; return true; }
        return false;
    default: return false;
    }
}
static void sicherung11(void)
{
    rw_sicht v; rw_zeile z[RW_SICHT]; static char b[RW_SICHT][300]; rw_kachel kz[RW_KN];
    sp_sicht_fuellen(&v, z, b);
    if (sk_an && !v.laden && !v.leer_t) sk_sicht_fuellen(&v, kz);   /* NEU 2.0 (N6): Kacheln */
    bilder_neu = 0;   /* NEU t2: wie schirm_liste - je Bild höchstens 2 neue Bilder; ohne das blieben nach den ersten zwei alle Bilder leer */
    rueckwahl_zeichnen(&v);
}
/* NEU 1.9 (da_Chris86 19.12.2026 19:49): Seite "Wird gesichert/zurückgeholt" - Stand aus dem Kern (ablauf_si_fort_lesen), Geschwindigkeit hier
 * gemessen: je Sekunde ein Messpunkt (Bytes fertig), jetzt = letzte 3 s, Schnitt = seit Beginn des Kopierens, Restzeit aus den letzten 10 s */
static struct { Uint32 t[SL_GRAF + 1]; long long b[SL_GRAF + 1]; int n; long long start; int art; Uint32 t0; long long b0; } SLM;
static ablauf_si_zeile *slz; static int slz_cap;
static bool sl_da(void)
{
    if (!G.beschaeftigt || (auftrag_jetzt != AUF_SICHERN && auftrag_jetzt != AUF_ZURUECK)) return false;
    ablauf_si_fort f; return ablauf_si_fort_lesen(&f, NULL, 0, 0, NULL);
}
static const char *sl_rest(long long s)
{
    if (s < 60) return T("weniger als 1 Min.", "less than 1 min");
    long long m = (s + 30) / 60;
    return m < 60 ? a_fmt(fa, T("etwa %lld Min.", "about %lld min"), m) : a_fmt(fa, T("etwa %lld Std. %lld Min.", "about %lld h %lld min"), m / 60, m % 60);
}
/* 1.9 (.102 19.12.2026 21:15: "1.012 KB/s"): immer MB/s, ganze Zahl - unter 1 MB/s "< 1 MB/s" */
static const char *sl_rate(double bps) { double m = bps / 1048576.0; return bps <= 0 ? "–" : m < 1 ? "< 1 MB/s" : a_fmt(fa, "%.0f MB/s", m); }
/* da_Chris86 21.12.2026 16:12: Zahl der Dateien kurz - unter 1000 genau, darüber mit K (1,2K), ab 100K ganze K, ab 1 Mio. M */
static const char *sl_dz(long long n)
{
    if (n < 1000) return a_fmt(fa, "%lld", n);
    if (n < 100000) { long long z = (n + 50) / 100; return a_fmt(fa, T("%lld,%lldK", "%lld.%lldK"), z / 10, z % 10); }
    if (n < 1000000) return a_fmt(fa, "%lldK", (n + 500) / 1000);
    long long z = (n + 50000) / 100000; return a_fmt(fa, T("%lld,%lldM", "%lld.%lldM"), z / 10, z % 10);
}
static const char *sl_dateien(long long n) { return n <= 0 ? "" : n == 1 ? T(" · 1 Datei", " · 1 file") : a_fmt(fa, T(" · %s Dateien", " · %s files"), sl_dz(n)); }
/* NEU 2.0 (Konsole .43 26.12.2026: "<App> – Einstellungen" und Datenordner wie "playden" standen in der Ablaufliste nur mit Buchstaben, auch
 * in 1.9 - ihr Schlüssel hat keine Titelkennung): Bild jeder Zeile wie in den Übersichten, einmal je Lauf gemerkt. Sichern: der Eintrag selbst,
 * Bild seines Kopfs (wie sw_bauen). Zurückholen: wie rwg_bauen Schritt 1 - derselbe Eintrag ist heute auf der PS5 (gleicher Schlüssel), sonst
 * Schritt 2 - die Kennung im Schlüssel. Nie über den Namen. Fehlt der Eintrag heute, gibt es keinen Beleg - dann bleibt das Kürzel. */
static arena *sla; static const char **sl_bk; static int sl_bkn = -1; static long long sl_bk_start = -1;
static const char *sl_kopfbild(const eintrag *f) { return bild_zeile(f); }
static void sl_bilder_merken(long long start, int zn)
{
    if (sl_bk_start == start && sl_bkn == zn) return;
    if (sla) arena_frei(sla);
    sla = arena_neu(); sl_bk_start = start; sl_bkn = zn;
    sl_bk = a_hole(sla, sizeof(char *) * (size_t)(zn > 0 ? zn : 1));
    int fn = GESUCHT && K ? K->Funde.n : 0; arena *ta = NULL; const char **fs = NULL;
    for (int k = 0; k < zn; k++) {
        const ablauf_si_zeile *q = &slz[k]; const char *bk = NULL;
        if (q->f) bk = sl_kopfbild(q->f);
        else {
            if (q->schl && fn) {
                if (!ta) {   /* Schlüssel der Einträge von heute - wie rwg_bauen */
                    ta = arena_neu(); fs = a_hole(ta, sizeof(char *) * (size_t)fn);
                    /* NEU 2.0 (Prüfung 752 Nr. 6): hier im Oberflächen-Faden nur Schlüssel vergleichen - kern_sicherung_sicherbar fragt die Konsole
                     * (BEF_STAT_FRAGE) und kann während des Zurückholens auf dessen Befehl warten (zugriff_datei.c wechseln); ein gleicher
                     * Schlüssel ist derselbe Eintrag (Bereich + Pfade), es geht nur ums Bild */
                    for (int j = 0; j < fn; j++) fs[j] = kern_sicherung_schluessel(ta, K->Funde.e[j]);
                }
                for (int j = 0; j < fn && !bk; j++) if (fs[j] && !strcmp(fs[j], q->schl)) bk = sl_kopfbild(K->Funde.e[j]);
            }
            if (!bk && q->kennung[0]) bk = q->kennung;
        }
        sl_bk[k] = bk ? a_kopie(sla, bk) : NULL;
    }
    if (ta) arena_frei(ta);
}
static void sl_fuellen(sl_sicht *v)
{
    memset(v, 0, sizeof *v);
    ablauf_si_fort f; int zn = 0;
    ablauf_si_fort_lesen(&f, NULL, 0, 0, NULL);
    if (f.n > slz_cap) { int c = f.n + 64; ablauf_si_zeile *x = realloc(slz, sizeof *x * (size_t)c); if (x) { slz = x; slz_cap = c; } }
    ablauf_si_fort_lesen(&f, slz, 0, slz_cap, &zn);
    v->art = f.art ? f.art : auftrag_jetzt == AUF_ZURUECK ? 2 : 1; v->phase = f.phase; v->ab = K->abbruch; v->abbr = A.abbrechbar;
    { int s = arbeit_seit ? (int)((SDL_GetTicks() - arbeit_seit) / 1000) : 0; v->sek = s >= 3600 ? a_fmt(fa, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : a_fmt(fa, "%d:%02d", s / 60, s % 60); }
    Uint32 jetzt = SDL_GetTicks();
    if (SLM.start != f.start_ms || SLM.art != v->art) { memset(&SLM, 0, sizeof SLM); SLM.start = f.start_ms; SLM.art = v->art; }
    if (f.phase == 1 && (SLM.n == 0 || jetzt - SLM.t[SLM.n - 1] >= 1000)) {
        if (SLM.n == 0) { SLM.t0 = jetzt; SLM.b0 = f.fertig; }
        if (SLM.n == SL_GRAF + 1) { memmove(SLM.t, SLM.t + 1, sizeof SLM.t[0] * SL_GRAF); memmove(SLM.b, SLM.b + 1, sizeof SLM.b[0] * SL_GRAF); SLM.n--; }
        SLM.t[SLM.n] = jetzt; SLM.b[SLM.n] = f.fertig; SLM.n++;
    }
    double rate = 0, schnitt = 0, rate10 = 0;
    if (SLM.n >= 2) {
        int a = SLM.n - 4 < 0 ? 0 : SLM.n - 4, b10 = SLM.n - 11 < 0 ? 0 : SLM.n - 11, e = SLM.n - 1;
        if (SLM.t[e] > SLM.t[a]) rate = (double)(SLM.b[e] - SLM.b[a]) * 1000.0 / (SLM.t[e] - SLM.t[a]);
        if (SLM.t[e] > SLM.t[b10]) rate10 = (double)(SLM.b[e] - SLM.b[b10]) * 1000.0 / (SLM.t[e] - SLM.t[b10]);
        if (SLM.t[e] > SLM.t0) schnitt = (double)(SLM.b[e] - SLM.b0) * 1000.0 / (SLM.t[e] - SLM.t0);
        double mx = 1; for (int i = 1; i < SLM.n; i++) { double r = SLM.t[i] > SLM.t[i - 1] ? (double)(SLM.b[i] - SLM.b[i - 1]) * 1000.0 / (SLM.t[i] - SLM.t[i - 1]) : 0; if (r > mx) mx = r; }
        for (int i = 1; i < SLM.n && v->gn < SL_GRAF; i++) { double r = SLM.t[i] > SLM.t[i - 1] ? (double)(SLM.b[i] - SLM.b[i - 1]) * 1000.0 / (SLM.t[i] - SLM.t[i - 1]) : 0; v->graf[v->gn++] = (float)(r / mx); }
    }
    long long rest = f.ges - f.fertig; if (rest < 0) rest = 0;
    v->pz = f.phase == 0 ? (f.n ? 100.f * f.i / f.n : 0) : f.ges > 0 ? (float)(100.0 * f.fertig / f.ges) : f.n ? 100.f * f.fertig_n / f.n : 0;
    v->gb = kern_groesse_text(fa, f.fertig); v->gb2 = a_fmt(fa, T("von %s", "of %s"), kern_groesse_text(fa, f.ges));   /* zwei Zeilen - passt in den Ring */
    v->rate = sl_rate(rate); v->rate_d = schnitt > 0 ? a_fmt(fa, T("Ø %s", "avg %s"), sl_rate(schnitt)) : NULL;
    double r_eta = rate10 > 0 ? rate10 : schnitt;
    v->rest_z = r_eta > 0 && SLM.n >= 4 ? sl_rest((long long)(rest / r_eta)) : T("wird berechnet …", "calculating …");
    v->rest_gb = kern_groesse_text(fa, rest);
    v->ein = a_fmt(fa, T("%d von %d fertig", "%d of %d done"), f.fertig_n, f.n);
    if (f.phase == 0) { pthread_mutex_lock(&G.m); v->pruef = a_kopie(fa, G.stand); pthread_mutex_unlock(&G.m); }
    v->kopf_ab = f.art == 2 ? a_fmt(fa, f.n == 1 ? T("ABLAUF · 1 EINTRAG", "PROGRESS · 1 ENTRY") : T("ABLAUF · %d EINTRÄGE", "PROGRESS · %d ENTRIES"), f.n)
                            : a_fmt(fa, f.n == 1 ? T("ABLAUF · 1 EINTRAG NEU ODER GEÄNDERT", "PROGRESS · 1 ENTRY NEW OR CHANGED") : T("ABLAUF · %d EINTRÄGE NEU ODER GEÄNDERT", "PROGRESS · %d ENTRIES NEW OR CHANGED"), f.n);
    /* Zeilen: die letzten zwei fertigen, der laufende, der nächste, "Noch N", unverändert */
    int cur = f.i < 0 ? 0 : f.i; if (cur >= zn) cur = zn - 1;
    int von = cur - 2 < 0 ? 0 : cur - 2;
    sl_bilder_merken(f.start_ms, zn);
    for (int k = von; k < zn && v->zn < SL_ZEILEN - 3 && k <= cur + 1; k++) {   /* 21.12.2026: größere Zeilen - eine weniger */
        const ablauf_si_zeile *q = &slz[k]; sl_zeile *r = &v->z[v->zn++];
        r->name = a_kopie(fa, q->name); r->zu = q->zustand;
        r->bild = sl_bk && k < sl_bkn ? sl_bk[k] : NULL; r->kat = q->f ? q->f->Kat : 5;   /* NEU 2.0 (.43): Bild wie in der Übersicht (sl_bilder_merken) */
        /* 21.12.2026: dazu die Dateien - beim laufenden Sichern "x von y Dateien", beim Zurückholen (zählt nicht je Datei) nur die Zahl */
        if (q->zustand == 1) r->unter = a_fmt(fa, T("%s von %s%s", "%s of %s%s"), kern_groesse_text(fa, f.e_fertig), kern_groesse_text(fa, f.e_ges),
                                             f.e_df >= 0 && f.e_dn > 0 ? a_fmt(fa, T(" · %s von %s Dateien", " · %s of %s files"), sl_dz(f.e_df), sl_dz(f.e_dn)) : sl_dateien(f.e_dn));
        else r->unter = a_fmt(fa, "%s%s", kern_groesse_text(fa, q->bytes), sl_dateien(q->dateien));
        r->anteil = q->zustand == 1 && f.e_ges > 0 ? (float)((double)f.e_fertig / f.e_ges) : 0;
    }
    /* NEU 2.0 (Konsole .43 26.12.2026, TV-App: die wartende Zeile zeigte Buchstaben, bis sie lief - 1.9 hatte die Bilder aus der Übersicht im
     * Dauerspeicher): die Bilder der nächsten wartenden Einträge mitgeben - die TV-App holt sie vorab (anzeige.h az_schirm_sichern) */
    for (int k = cur + 2; k < zn && v->vn < SL_VORAUS; k++) if (slz[k].zustand == 0 && sl_bk && k < sl_bkn && sl_bk[k]) v->voraus[v->vn++] = sl_bk[k];
    int wn = 0; long long wb = 0; for (int k = cur + 2; k < zn; k++) if (slz[k].zustand == 0) { wn++; wb += slz[k].bytes; }
    if (wn > 0 && v->zn < SL_ZEILEN) { sl_zeile *r = &v->z[v->zn++]; r->zu = 4; r->name = wn == 1 ? T("Noch 1 Eintrag", "1 more entry") : a_fmt(fa, T("Noch %d Einträge", "%d more entries"), wn);
                                       r->unter = a_fmt(fa, T("kommen danach · %s", "come next · %s"), kern_groesse_text(fa, wb)); }
    if (f.art == 1 && f.gleich > 0 && v->zn < SL_ZEILEN) { sl_zeile *r = &v->z[v->zn++]; r->zu = 5;
        r->name = f.gleich == 1 ? T("1 Eintrag unverändert", "1 entry unchanged") : a_fmt(fa, T("%d Einträge unverändert", "%d entries unchanged"), f.gleich);
        r->unter = T("schon gesichert – werden nicht noch einmal kopiert", "already backed up – not copied again"); }
    if (f.art == 1) {
        v->ziel = f.ort == ORT_M2 ? T("M.2-SSD", "M.2 SSD") : T("USB-Laufwerk", "USB drive");
        long long danach = f.frei - f.ges; if (danach < 0) danach = 0;
        v->frei_jetzt = f.frei > 0 ? kern_groesse_text(fa, f.frei) : NULL; v->frei_danach = f.frei > 0 ? kern_groesse_text(fa, danach) : NULL;
    }
}
static void schirm_sichern_lauf(void) { sl_sicht v; sl_fuellen(&v); sichern_lauf_zeichnen(&v); }
static void sp_umschalten(int r)
{
    if (r < 0 || r >= RWZn) return;
    gz *z = sp_z(); int n = sp_n();
    int i0 = RWZ[r].i, i1 = i0 + 1;
    if (RWZ[r].kopf) { bool alle = sp_block_haken(i0) == 2; for (int j = i0; j < n && (j == i0 || gz_block(&z[j], &z[i0])); j++) { *z[j].wahl = !alle; i1 = j + 1; } }
    else *z[i0].wahl = !*z[i0].wahl;
    for (int j = i0; j < i1; j++) if (RW_GESPERRT(z[j].zustand) && *z[j].wahl) { *z[j].wahl = false; kurz(RW_GESP_KURZ(z[j].zustand)); } else if (*z[j].wahl && sp_tab == 1 && z[j].inst && z[j].kat == 1 && z[j].zustand == SI_FEHLT) kurz(RW_ZUSATZ_HINWEIS);   /* NEU 2.0 (4d) */
    if (sp_tab == 0) for (int j = i0; j < i1; j++) {   /* Prüfung 698 (P3-2): merken, was vom Vorgabewert abweicht */
        bool jb = !sw_vorgabe_an(z[j].kat);
        sw_aus_setzen(z[j].schl, !jb && !*z[j].wahl);
        if (z[j].schl) { size_t l = strlen(z[j].schl) + 2; char *t = malloc(l); if (t) { snprintf(t, l, "+%s", z[j].schl); sw_aus_setzen(t, *z[j].wahl); free(t); } }   /* Prüfung 712 P3-8: "+" = vom Nutzer angehakt (Jailbreak, "geändert") */
    }
}
/* da_Chris86 21.12.2026 16:10 ("pro Reiter alles auswählen"): alle Einträge des Reiters an - sind schon alle an, alle aus (wie △ beim Bereinigen) */
static void sp_alle_bereich(void)
{
    gz_ansicht *v = sp_v(); if (v->bi < 0 || v->bi >= v->bn) return;
    gz *z = sp_z(); int n = sp_n(), kat = v->ber[v->bi], da = 0; bool alle = true;
    /* Prüfung 715 P2-3: fehlt nach einer Bereinigung etwas oder wurde ein Zurückholen nicht fertig, ist "geändert" oft nur ein halber oder frisch
     * angelegter Stand - "Alle an" hakt ihn dann nicht mit an (sonst ersetzt △ den guten Stand in der Sicherung); einzeln anhaken geht weiter */
    pthread_mutex_lock(&siu_m); bool schutz = sp_tab == 0 && (siu_bereinigt() || (siu_da && SIU.zu_unterbrochen)); pthread_mutex_unlock(&siu_m);
    #define SP_GESCHUETZT(j) ((schutz && z[j].zustand == SI_ANDERS && z[j].kat != 7) || (sp_tab == 1 && (z[j].zustand == SI_NEUER || z[j].zustand == -1 || RW_GESPERRT(z[j].zustand))))   /* Prüfung 728: Neueres nur einzeln; 732 B1: Unlesbares auch */
    for (int j = 0; j < n; j++) if (z[j].kat == kat && z[j].wahl && !SP_GESCHUETZT(j)) { da++; if (!*z[j].wahl) alle = false; }
    if (!da) {   /* Prüfung 716 P3-6: nur Geschütztes im Bereich - "Alle aus" nimmt einzeln Angehaktes trotzdem ab */
        bool an = false; for (int j = 0; j < n; j++) if (z[j].kat == kat && z[j].wahl && *z[j].wahl) an = true;
        if (!an) {   /* Prüfung 729 P3-5: nur "auf der PS5 neuer" im Bereich - sagen, warum nichts passiert */
            if (sp_tab == 1) for (int j = 0; j < n; j++) if (z[j].kat == kat && z[j].wahl && z[j].zustand == SI_NEUER) { kurz(T("Was auf der PS5 neuer ist, bitte einzeln anhaken", "Tick what is newer on the PS5 one at a time")); break; }
            return;
        }
        alle = true;
    }
    for (int j = 0; j < n; j++) {
        if (z[j].kat != kat || !z[j].wahl || (SP_GESCHUETZT(j) && !alle)) continue;
        *z[j].wahl = !alle;
        if (sp_tab == 0) {   /* wie sp_umschalten: merken, was vom Vorgabewert abweicht */
            bool jb = !sw_vorgabe_an(z[j].kat);
            sw_aus_setzen(z[j].schl, !jb && !*z[j].wahl);
            if (z[j].schl) { size_t l = strlen(z[j].schl) + 2; char *t = malloc(l); if (t) { snprintf(t, l, "+%s", z[j].schl); sw_aus_setzen(t, *z[j].wahl); free(t); } }
        }
    }
    #undef SP_GESCHUETZT
}
static void sp_bereich(int bi) { gz_ansicht *v = sp_v(); if (bi < 0 || bi >= v->bn || bi == v->bi) return; v->bi = bi; v->f = v->top = 0; v->fb = v->ft = -1; sp_neu(); }
static void sp_tab_setzen(int tab) { sp_auto = false; if (tab == sp_tab || tab < 0 || tab > 1) return; sp_tab = tab; if (tab == 1 && !RW.offen && !G.beschaeftigt) sp_rueck_versucht = false; neu_zeichnen(); }
static void taste_sicherung11(int t)
{
    int lp = 0; bool laedt = sp_lade_text(&lp) != NULL;
    sp_auto = false;   /* der Nutzer bedient die Seite - nicht mehr von selbst umschalten */
    if (t == T_KREIS && sk_an && si_offen && (sk_offen[sp_tab] >= 0)) { if (sk_teil[sp_tab] >= 0) sk_teil[sp_tab] = -1; else sk_offen[sp_tab] = -1; sk_top[sp_tab] = 0; return; }   /* NEU 2.0 (N6): erst zurück */
    if (t == T_KREIS || t == T_OPTIONS) { sp_schliessen(); return; }
    if (t == T_TOUCH) { sp_tab_setzen(1 - sp_tab); return; }   /* 20.12.2026: ← → gehören den Teilen (wie Bereinigen) */
    if (laedt || (sp_tab == 1 && !RW.offen)) return;
    if ((sp_tab == 0 && (sw_fuer != such_nr || sw_vs != vs_nr)) || (sp_tab == 1 && rwg_fuer != RW.nr)) return;   /* Liste noch nicht gebaut (kommt mit dem nächsten Bild) */
    if (sk_an && t != T_DREIECK && sk_taste(t)) return;   /* NEU 2.0 (N6): Kacheln - △ (Sichern/Zurückholen) bleibt unten */
    sp_neu();
    gz_ansicht *v = sp_v();
    int bpos = 0; for (int b = 0; b < SPBn; b++) if (SPB[b] == v->fb) bpos = b;
    if (v->ft >= 0 && (t == T_HOCH || t == T_RUNTER)) {   /* im Block: zwischen den Teilen */
        int e = sp_blk_ende(v->fb);
        if (t == T_HOCH && v->ft > v->fb) v->ft--; else if (t == T_RUNTER && v->ft < e - 1) v->ft++;
    }
    else if (t == T_HOCH && bpos > 0) { v->fb = SPB[bpos - 1]; v->ft = -1; }
    else if (t == T_RUNTER && bpos < SPBn - 1) { v->fb = SPB[bpos + 1]; v->ft = -1; }
    else if ((t == T_L2 || t == T_R2) && SPBn) { int b = bpos + (t == T_L2 ? -7 : 7); if (b < 0) b = 0; if (b > SPBn - 1) b = SPBn - 1; v->fb = SPB[b]; v->ft = -1; }
    else if (t == T_RECHTS && v->ft < 0 && v->fb >= 0 && sp_blk_ende(v->fb) - v->fb > 1) v->ft = v->fb;   /* Teile wählen */
    else if (t == T_LINKS && v->ft >= 0) v->ft = -1;                                                     /* zurück zum Block */
    else if (t == T_L1) sp_bereich(v->bi - 1);
    else if (t == T_R1) sp_bereich(v->bi + 1);
    else if (t == T_X) sp_umschalten(v->f);
    else if (t == T_QUADRAT) sp_alle_bereich();   /* da_Chris86 21.12.2026: alle im Reiter an/aus (wie △ beim Bereinigen) */
    else if (t == T_RECHTS && sp_tab == 1 && v->f >= 0 && v->f < RWZn && !RWZ[v->f].kopf) {   /* 1.9: Spielstand - Stand davor / neuester (21.12.2026: → statt □) */
        gz *g = &RWG[RWZ[v->f].i];
        if (g->rz && g->rz->e && g->rz->e->sn > 1) { g->rz->stand = g->rz->stand ? 0 : 1; sp_stand_zahlen(g); }
    }
    else if (t == T_DREIECK && (sp_wirksam(NULL) > 0 || (sp_tab == 0 && sp_an(-1) > 0))) {   /* Prüfung 709 P2-2/P2-3 */   /* 1.9 (UI 19.12.): wie der Knopf (alles aktuell: grau) */   /* ohne Haken: △ ist grau, nichts passiert */
        if (sp_tab == 1 && testmodus) {   /* NEU 1.9 (Prüfung 721, 22.12.2026): Zurückholen ersetzt Daten auf der PS5 - im Testmodus wird nur angeschaut */
#ifdef NUR_LESEN
            kurz(T("Diese Testversion schaut immer nur nach.", "This test version only ever looks."));   /* Prüfung 722 P3-4 */
#else
            if (fw_ungeprueft()) kurz(fw_hinweis());   /* Prüfung 733 P3-3 */
            else kurz(T("Testmodus ist an: Zurückholen verändert die PS5. Zum Zurückholen mit der Options-Taste ausschalten.",
                   "Test mode is on: restoring changes the PS5. To restore, switch it off with the Options button."));
#endif
            hinweis_dauer(6000); return;
        }
        sp_wieder = sp_tab + 1;
        if (sp_tab == 1) { si_offen = false; rw_ende(true); return; }   /* der wartende Arbeitsfaden holt zurück (fragt vorher bei Neuerem) */
        si_offen = false;
        if (RW.offen) { rw_ende(false); sp_nach = AUF_SICHERN + 1; }    /* erst das wartende Zurückholen beenden, dann sichern */
        else starte(AUF_SICHERN);
        return;
    }
    sp_neu();   /* 20.12.2026: die Markierung kann den Block gewechselt haben - dessen Teile aufklappen */
}
/* ablauf_ui.rueck_wahl - läuft im Arbeitsfaden und wartet, bis △ oder ○ gedrückt ist (oder die Seite schließt) */
static bool ui_rueck(void *c, void *zeilen, int n)
{
    (void)c;
    pthread_mutex_lock(&G.m);
    if (!si_offen) { pthread_mutex_unlock(&G.m); return false; }   /* die Seite wurde beim Laden geschlossen - nichts zurückholen */
    /* 1.9 (da_Chris86 22.12.2026 22:47): nichts vorangehakt - auch nicht Fehlendes oder Vorgemerktes (das bleibt als "nicht fertig zurückgeholt"
     * sichtbar); Mitkommendes (Trophäen-Liste, Gesamtzähler) wählt der Ablauf beim Zurückholen selbst */
    for (int i = 0; i < n; i++) ((ablauf_rueck *)zeilen)[i].wahl = false;
    RW.z = zeilen; RW.n = n; RW.fertig = RW.ok = false; RW.nr++;
    RW.offen = true; neu_zeichnen();
    while (!RW.fertig) pthread_cond_wait(&G.c, &G.m);
    bool ok = RW.ok; RW.offen = false;
    if (ok) rw_zurueck_ok = true;
    pthread_mutex_unlock(&G.m);
    neu_zeichnen();
    return ok;
}
/* Hauptschleife: was die Seite von selbst startet */
static void sp_tick(void)
{
    /* 1.9 (.102 19.12.2026 21:27: 170 MB im Leerlauf): Liste zum Zurückholen zu und nichts läuft - Zeilen weg, Speicher des Auftrags frei */
    if (!G.beschaeftigt && !RW.offen && (RWGn || rwg_fuer != -1)) { RWGn = 0; rwg_fuer = -1; }
    if (!G.beschaeftigt && sla) { arena_frei(sla); sla = NULL; sl_bk = NULL; sl_bkn = -1; sl_bk_start = -1; }   /* NEU 2.0: Bilder der Ablaufliste (sl_bilder_merken) */
    if (!G.beschaeftigt && !RW.offen) ablauf_rueck_frei();
    if (sp_nach && !G.beschaeftigt && G.art == D_KEINER) { int a = sp_nach - 1; sp_nach = 0; if (GESUCHT && ablauf_verbunden(&A)) starte((auftrag)a); return; }
    /* 1.9 (da_Chris86 20.12.2026 10:48): danach NICHT die Seite wieder öffnen (das stieß Nachschauen und Vergleich neu an) - nach dem Sichern
     * die Startseite mit kurzem Hinweis, nach dem Zurückholen hat die Frage "Jetzt neu starten / Später" entschieden */
    if (sp_wieder && !si_offen && !G.beschaeftigt && G.art == D_KEINER) {
        int t = sp_wieder - 1; sp_wieder = 0;
        if (t == 0 && A.sicher_still) kurz(T("Sicherung fertig.", "Backup finished."));
        A.sicher_still = false;
        bool nw = A.neustart_wunsch; A.neustart_wunsch = false;
        /* NEU 2.0: danach die Rückmeldung (wie nach dem Löschen) - bei "Jetzt neu starten" startet die PS5 nach Senden oder ○ neu */
        if (eigenbau()) { if (nw) nach_aktion = 2; return; }   /* E-3012-02: keine Rückmeldung, "Sicherung fertig." bleibt stehen */
        rm_oeffnen(nw ? 3 : 0, 0); RM.nach = t == 0 ? 3 : 4;
        return;
    }
    if (!si_offen) return;
    {   /* F-043: Laufwerk bei offener Seite an- oder abgesteckt - neu vergleichen bzw. die Sicherung neu laden (einmal je Sekunde nachgesehen) */
        static uint32_t zuletzt; uint32_t j = SDL_GetTicks();
        if (!G.beschaeftigt && G.art == D_KEINER && j - zuletzt >= 1000) { zuletzt = j; if (siu_veraltet()) { vs_fuer = vs_versucht = -1; sp_rueck_versucht = false; sp_rueck_leer = NULL; neu_zeichnen(); } }
    }
    if (sp_auto) {   /* 1.9 (.102 20.12.2026): direkt nach dem Start öffnete die Seite auf "Sichern", weil der Überblick noch fehlte */
        pthread_mutex_lock(&siu_m); bool d = siu_da, f = siu_bereinigt(); pthread_mutex_unlock(&siu_m);
        if (d) { sp_auto = false; if (f && sp_tab == 0) { sp_tab_setzen(1); return; } }
    }
    /* Sichern braucht das Nachschauen bzw. den Vergleich - das wartende Zurückholen gibt die Arbeit frei (Prüfung 709 P2-1: auch für den Vergleich,
     * sonst blieb der Reiter "Sichern" auf "Einen Moment …" stehen, wenn die Seite auf "Zurückholen" aufging) */
    if (sp_tab == 0 && RW.offen && (!GESUCHT || (vs_fuer != such_nr && vs_versucht != such_nr))) { rw_ende(false); return; }
    if (G.beschaeftigt || G.art != D_KEINER) return;
    if (sp_tab == 0 && !(GESUCHT && ablauf_verbunden(&A)) && !sp_such_versucht) { sp_such_versucht = true; sp_eigen = true; starte(AUF_SUCHEN); return; }
    if (sp_tab == 0 && GESUCHT && ablauf_verbunden(&A) && vs_fuer != such_nr && vs_versucht != such_nr) { vs_versucht = such_nr; starte(AUF_VORSCHAU); return; }   /* 1.9 (UI 19.12.) */
    if (sp_tab == 1 && !RW.offen && !sp_rueck_versucht) {
        sp_rueck_versucht = true; sp_rueck_leer = NULL;
        pthread_mutex_lock(&siu_m); ablauf_ueberblick u = SIU; bool da = siu_da; pthread_mutex_unlock(&siu_m);
        if (da && u.ziele == 0) { sp_rueck_leer = T("Kein USB-Laufwerk und keine M.2-SSD gefunden – dort liegt die Sicherung.", "No USB drive and no M.2 SSD found – that is where the backup is."); neu_zeichnen(); return; }
        if (da && u.zeit == 0 && u.neuer_version) { sp_rueck_leer = T("Diese Sicherung stammt von einer neueren Version von PS5 Cleanup – bitte PS5 Cleanup aktualisieren. Es wurde nichts verändert.", "This backup was made by a newer version of PS5 Cleanup – please update PS5 Cleanup. Nothing was changed."); neu_zeichnen(); return; }   /* Prüfung 729 P2-2 */
        if (da && u.zeit == 0 && u.unlesbar) { sp_rueck_leer = T("Sicherung nicht lesbar", "Backup not readable"); neu_zeichnen(); return; }
        if (da && u.zeit == 0) { sp_rueck_leer = T("Noch keine Sicherung – sichere zuerst im Reiter „Sichern“.", "No backup yet – back up first on the “Back up” tab."); neu_zeichnen(); return; }
        starte(AUF_ZURUECK);
    }
}
static void taste_optionen11(int t)
{
    if (UPD.offen) { taste_upd11(t); return; }
    int ids[12], n = opt_ids11(ids);
    if (t == T_HOCH && opt_fokus > 0) opt_fokus--;
    else if (t == T_RUNTER && opt_fokus < n - 1) opt_fokus++;
    else if (t == T_KREIS || t == T_OPTIONS) optionen_offen = false;
    else if (t == T_DREIECK) { char un[32]; upd_holen(un, sizeof un); if (un[0]) { UPD.offen = true; UPD.fokus = 0; UPD.stand = 0; } }
    else if (t == T_QUADRAT && ids[opt_fokus < n ? opt_fokus : 0] == OP_PROT) { optionen_offen = false; protokoll_offen = true; prot_scroll = 1 << 20; }
    else if (t == T_X) switch (ids[opt_fokus < n ? opt_fokus : 0]) {
        case OP_SPRACHE: sprache_wechseln(); break;   /* NEU 1.1: auch nach dem Nachschauen (schaut neu nach) */
        case OP_TEST: testmodus_aus_menue(); break;
        case OP_NOCHMAL: optionen_offen = false; starte(AUF_SUCHEN); break;
        case OP_SORT: sortierung = sortierung == SORT_AZ ? SORT_GROESSTE : SORT_AZ; al_py = 0; AL.k = -1; break;
        case OP_ORDNER: ordner_zeigen = !ordner_zeigen; break;
        case OP_BROWSER: fern_info_zeigen(); break;
        case OP_SICHERUNG: sp_oeffnen(-1); break;   /* NEU 1.9 */
#ifndef NUR_LESEN
        case OP_SI_WEG: optionen_offen = false; if (testmodus) { kurz(testmodus_hinweis()); hinweis_dauer(6000); } else starte(AUF_SI_WEG); break;   /* NEU 1.9 */
#endif
        case OP_PROT: protokoll_auf_stick(prot_meldung, sizeof prot_meldung); kurz(prot_meldung); hinweis_dauer(6000); break;
        case OP_DEINST:
            if (fw_ungeprueft()) { optionen_offen = false; kurz(fw_hinweis()); hinweis_dauer(8000); break; }   /* Prüfung 733 P2-1 / 734 P3-4: ungeprüfte Firmware - auch nicht selbst entfernen, Liste bleibt offen */
            optionen_offen = false; AUSWAHL_OFFEN = false;   /* NEU 1.4: fragt zuerst (ablauf_deinstallieren) */
            if (GESUCHT && ablauf_verbunden(&A)) starte(AUF_DEINST);
            else { deinst_kette = 1; deinst_kette_seit = SDL_GetTicks(); starte(AUF_SUCHEN); }   /* erst nachschauen, dann von selbst die Rückfrage */
            break;   /* NEU 1.4: fragt zuerst (ablauf_deinstallieren) */
        default: optionen_offen = false; rm_oeffnen(0, 0); break;
    }
}
static void taste_dialog(int t)
{
    dialogart art = G.art;
    if (G.dlg_nr != dlg_gesehen || SDL_GetTicks() - dlg_seit < 400) return;   /* Frage gerade erst erschienen */
    if (G.beantwortet) return;   /* Prüfung 754 (P3-1): auch keine Tastatur und kein Hinweis mehr zu einer beantworteten Frage */
    if (art == D_FERTIG) {   /* NEU 1.0.6 */
        /* da_Chris86 02.11.2026: ✕ = Neu starten, ○ = Beenden */
        if (G.beantwortet) return;   /* Codex-Prüfung 208: schon beantwortet - die erste Wahl gilt */
        /* NEU 1.1 (Entwurf 5/5b/6): erst die Rückmeldung, dann Neu starten / Beenden (rm_aktion_ausfuehren) */
        if (RM.offen) { taste_rueckmeldung(t); return; }
        if (auftrag_jetzt == AUF_DEINST && (t == T_KREIS || (t == T_X && !fertig_fehler()))) {   /* NEU 1.4: nach dem Deinstallieren keine Rückmeldung - gleich beenden bzw. neu starten */
            memset(&RM, 0, sizeof RM); RM.aktion = t == T_X ? 2 : 1; rm_aktion_ausfuehren(); return;
        }
        if (fertig_fehler()) {
            if (t == T_X) nochmal_versuchen();
            else if (t == T_DREIECK) rm_oeffnen(0, 1);
            else if (t == T_KREIS) rm_oeffnen(1, 1);
        } else {
            if (t == T_X) rm_oeffnen(2, 0);
            else if (t == T_KREIS) rm_oeffnen(1, 0);
        }
        return;
    }
    if (komplett_frage()) { taste_komplett11(t); return; }   /* NEU 1.1 (Entwurf 3b) */
    if (art == D_FEHLER) { if (t == T_HOCH) dlg_scroll -= 3; else if (t == T_RUNTER) dlg_scroll += 3; else if (t == T_X || t == T_KREIS) antworten(false, false); return; }
    if (tippen_aktiv()) {   /* NEU 1.0.8 (4.4): vollständige Bereinigung - links Zurück (1), Mitte Feld (0), rechts Löschen (2) */
        if (t == T_LINKS) dlg_fokus = dlg_fokus == 2 ? 0 : 1;
        else if (t == T_RECHTS) dlg_fokus = dlg_fokus == 1 ? 0 : 2;
        else if (t == T_KREIS) antworten(false, false);
        else if (t == T_X) {
            if (dlg_fokus == 0) tastatur_auf();
            else if (dlg_fokus == 1) antworten(false, false);
            else if (eingabe_passt()) antworten(false, true);
            else { kurz(G.eingabe[0] ? T("Bitte genau LÖSCHEN eintippen, in Großbuchstaben.", "Please type DELETE exactly, in capital letters.")
                                      : T("Erst LÖSCHEN eintippen: ✕ auf dem Feld öffnet die Tastatur.", "Type DELETE first: ✕ on the field opens the keyboard.")); hinweis_dauer(5000); }
        }
        return;
    }
    if (bestaetigen_aktiv()) {   /* NEU 1.0.8 (4.4): links "Zurück zur Auswahl", rechts "Löschen" (✕ halten - siehe halten_start) */
        /* 1.1 (Entwurf "3 – Bestätigen"): nur die Halte-Karte - ✕ halten löscht, ○ zurück zur Auswahl; ein kurzes ✕ erklärt das Halten */
        if (t == T_KREIS) antworten(false, false);
        else if (t == T_X) { kurz(T("Zum Löschen ✕ gedrückt halten, bis der Kreis voll ist.", "To delete, hold ✕ until the circle is full.")); hinweis_dauer(4000); }
        return;
    }
    if (t == T_HOCH && (art == D_WAHL || dlg_fokus == 0)) { dlg_scroll -= 3; return; }
    if (t == T_RUNTER && art == D_WAHL) { dlg_scroll += 3; return; }
    if (art == D_WAHL) {
        if (t == T_LINKS) dlg_fokus = 0; else if (t == T_RECHTS) dlg_fokus = 1;   /* 1.0.8 (K5): links der sichere Knopf (wie auf der Seite "Bestätigen") */
        else if (t == T_KREIS) antworten(false, false);
        else if (t == T_X) antworten(dlg_fokus == 1, false);
        return;
    }
    /* Texteingabe */
    if (t == T_RUNTER && dlg_fokus == 0) dlg_fokus = 2;
    else if (t == T_RUNTER) dlg_scroll += 3;
    else if (t == T_HOCH) dlg_fokus = 0;
    else if (t == T_LINKS && dlg_fokus == 2) dlg_fokus = 1;
    else if (t == T_RECHTS && dlg_fokus == 1) dlg_fokus = 2;
    else if (t == T_KREIS) antworten(false, false);
    else if (t == T_X) {
        if (dlg_fokus == 0) tastatur_auf();
        else antworten(false, dlg_fokus == 2);
    }
}
static void taste_liste(int t)
{
    sicht_neu();
    int k = sicht[fokus_bereich];
    /* NEU 2.0 (N4): Kacheln; eine geöffnete Kachel bedient sich wie bisher die Liste */
    rt_ordnen();
    if (rt_offen < 0 && !sp_ueber() && !(t == T_TOUCH && !G.beschaeftigt)) { taste_kacheln(t); return; }
    if (rt_offen >= 0) { al_ordnen_titel(); k = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1; } else al_ordnen(k);
    if (sp_ueber()) { taste_sicherung11(t); return; }   /* NEU 1.9 */
    if (t == T_TOUCH && !G.beschaeftigt) { sp_oeffnen(-1); return; }   /* NEU 1.9: Touchpad = Sichern & Wiederherstellen */
    if (optionen_offen) { taste_optionen11(t); return; }   /* NEU 1.1: Tafel "Optionen" (Entwurf) */
    if (rt_offen >= 0 && rt_teile_taste(t)) return;   /* NEU 2.0 (N7): Teile als Kacheln */
    /* NEU 1.1 (Entwurf "2 – Auswählen", da_Chris86 15.11.2026): Bereiche sind Reiter oben - L1/R1 (auch ←/→) wechseln den Bereich,
     * L2/R2 blättern seitenweise, △ setzt bzw. nimmt alle Haken des Bereichs, ○ geht zurück zur Übersicht. "Alles bereinigen" steht
     * jetzt auf der Übersicht (△ dort). */
    fokus_zone = 1;
    switch (t) {
    case T_HOCH: al_schritt(-1); break;
    case T_RUNTER: al_schritt(1); break;
    case T_RECHTS: if (AL.n > 0 && al_mehr(al_b) && al_t < 0) al_t = 0; break;   /* Entwurf: → Teile zeigen */
    case T_LINKS: if (al_t >= 0) al_t = -1; break;
    case T_L1: case T_R1:
        if (rt_offen >= 0) { rt_reiter_wechsel(t == T_R1 ? 1 : -1); break; }   /* NEU 2.0 (N4): Reiter wechseln, Kachel schließen */
        {
        int nb = fokus_bereich + (t == T_R1 ? 1 : -1);
        if (nb >= 0 && nb < sicht_n && nb != fokus_bereich) { fokus_bereich = nb; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; }
        break;
        }
    case T_L2: case T_R2:   /* seitenweise: sechs Blöcke weiter (bis 1.0.10 auf L1/R1) */
        if (AL.n > 0) { al_b += t == T_R2 ? 6 : -6; if (al_b < 0) al_b = 0; if (al_b > AL.n - 1) al_b = AL.n - 1; al_t = -1; }
        break;
    case T_KREIS:
        if (rt_offen >= 0) { rt_fokus = rt_offen; rt_offen = -1; AL.k = -1; hinweis_bis = 0; break; }   /* NEU 2.0 (N4): zurück zu den Kacheln */
        AUSWAHL_OFFEN = false; optionen_offen = false; hinweis_bis = 0; break;   /* zurück zur Übersicht: Hinweise der Liste (z. B. Jailbreak-Warnung) gehören nicht dorthin */
    case T_DREIECK:
        if (rt_offen >= 0 && rt_offen < RT.n) { rt_alles(&RT.t[rt_offen]); break; }   /* NEU 2.0 (N4): alles der Kachel an/aus */
        {   /* alle an/aus im Bereich - wie bisher ✕ auf dem Bereich links */
        int n = bereich_anzahl(k);
        if (n > 0 && ablauf_bereich_nur_einzeln(&A, k) && ablauf_bereich_zustand(&A, k) == 0)
            kurz(T("Hier nur einzeln wählbar: die Einträge mit ✕ einzeln anhaken.", "Individually only here: tick the entries one by one with ✕."));
        else if (n > 0) ablauf_bereich_setzen(&A, k, ablauf_bereich_zustand(&A, k) != 2);
        break;
        }
    case T_X:
        if (AL.n > 0) {
            if (al_t >= 0 && al_mehr(al_b)) eintrag_umschalten(AL.bl[al_b].teile.e[al_t]);
            else al_block_setzen(al_b);
        }
        break;
#ifdef NUR_LESEN
    case T_QUADRAT: kurz(T("In dieser Testversion gesperrt – es wird nur nachgeschaut.", "Locked in this test version – only looking.")); break;
#else
    case T_QUADRAT:
        if (testmodus) { kurz(testmodus_hinweis()); hinweis_dauer(6000); break; }   /* NEU 1.0.8 (3.6) */
        if (gewaehlt_anzahl() > 0) { dlg_fokus = 0; dlg_scroll = 0; starte(AUF_AUSWAHL); } else kurz(T("Erst etwas auswählen (✕).", "Select something first (✕)."));
        break;
#endif
    case T_OPTIONS: optionen_offen = true; opt_fokus = 0; break;
    default: break;
    }
}
/* NEU 1.9 (da_Chris86 16.12.2026: "der User muss zu jeder Möglichkeit Sicherung und Wiederherstellen anwählen können"): das Touchpad
 * öffnet die Tafel "Sichern & Wiederherstellen" auf jeder Seite. Steht eine Frage vor dem Löschen offen (Bestätigung, LÖSCHEN eintippen,
 * Warnungen), wird sie wie mit ○ abgebrochen - die Auswahl bleibt - und die Tafel geht auf, sobald der Ablauf zurück ist (si_danach).
 * Während Nachschauen oder Löschen laufen und auf der Seite nach dem Löschen geht es nicht (Sichern und Löschen gleichzeitig wäre
 * gefährlich; nach dem Löschen wartet PS5 Cleanup auf Neu starten/Beenden) - dann nur ein kurzer Hinweis. */
static bool si_danach; static int si_danach_nr;
static bool touch_si(void)
{
    if (si_offen) return false;                                         /* die Tafel selbst schließt mit dem Touchpad */
    if (auftrag_jetzt == AUF_SICHERN || auftrag_jetzt == AUF_ZURUECK) { if (G.beschaeftigt) return true; }   /* eigener Ablauf: nichts beantworten */
    /* Prüfung 683 (P3-6): liegt das Protokoll über einer Frage, schließt das Touchpad erst das Protokoll - die verdeckte Frage bleibt */
    if (protokoll_offen && G.art != D_KEINER) { protokoll_offen = false; return true; }
    /* Prüfung 683 (P2-2, P3-6): abgebrochen wird nur, was vor dem Löschen steht - die Frage zu "Alles bereinigen", die Eintipp-Seite und die
     * Bestätigung (○ beendet dort den Ablauf, nichts wird gelöscht). Andere Fragen mitten im Ablauf (M.2, Jailbreak, "PS5 Cleanup auch
     * entfernen?") beantwortet das Touchpad nicht - dort nur der kurze Hinweis, wie während des Nachschauens oder Löschens. */
    bool vorher = komplett_frage() || tippen_aktiv() || bestaetigen_aktiv();
    if (G.art != D_KEINER && !vorher && G.art != D_FEHLER && G.art != D_FERTIG && !G.beantwortet) {   /* Prüfung 684 (B): D_FERTIG hat seinen eigenen Hinweis */
        kurz(T("Backup geht, sobald das hier fertig ist.", "Backup is available once this has finished.")); hinweis_dauer(4000); return true;
    }
    if (G.art == D_FERTIG || (G.art == D_KEINER && G.beschaeftigt)) {
        kurz(G.art == D_FERTIG ? T("Backup geht wieder, wenn PS5 Cleanup neu gestartet ist.", "Backup is available again once PS5 Cleanup has restarted.")
                               : T("Backup geht, sobald das hier fertig ist.", "Backup is available once this has finished."));
        hinweis_dauer(4000); return true;
    }
    if (G.art != D_KEINER) {                                            /* Frage, Bestätigung, Meldung: wie ○ - nichts wird gelöscht */
        if (G.beantwortet) return true;
        if (vorher || G.art == D_FEHLER) {
            x_seit = 0;   /* Prüfung 683 (P3-7): ein gleichzeitig gehaltenes ✕ darf das "Nein" nicht mehr überschreiben */
            si_danach = true; si_danach_nr = G.dlg_nr; antworten(false, false);
        }
        return true;
    }
    protokoll_offen = false; optionen_offen = false; fern_info_offen = false; RM.offen = false;
    sp_oeffnen(-1);
    return true;
}
static void taste(int t)
{
    if (x_ruhe_bis) {   /* NEU 1.0.8: siehe testmodus_aus_menue */
        if (t == T_X && (Sint32)(SDL_GetTicks() - x_ruhe_bis) < 0) return;
        x_ruhe_bis = 0;   /* Codex-Prüfung 102 (P3): jede andere Taste hebt die Sperre auf (z. B. □ öffnet gleich danach die Bestätigungsfrage) */
    }
    {   /* NEU 1.3: gedrückte Taste kurz aufleuchten lassen */
        int k = -1; leucht_lr = -1;
        switch (t) {
        case T_X: k = KN_X; break; case T_KREIS: k = KN_O; break; case T_DREIECK: k = KN_DREIECK; break; case T_QUADRAT: k = KN_QUADRAT; break;
        case T_OPTIONS: k = KN_OPT; break; case T_HOCH: case T_RUNTER: k = KN_HOCHRUNTER; break; case T_LINKS: case T_RECHTS: k = KN_LINKSRECHTS; break;
        case T_L1: k = KN_L1R1; leucht_lr = 0; break; case T_R1: k = KN_R1; leucht_lr = 1; break; case T_TOUCH: k = KN_TOUCH; break;
        default: break;
        }
        if (k >= 0) { leucht_k = (knopfart)k; leucht_bis = SDL_GetTicks() + 250; if (!leucht_bis) leucht_bis = 1; }
        /* PS5-Test 18.11.2026 18:12: ✕/△ auf den Wege-Kacheln wechseln sofort die Seite - das Aufleuchten war nie zu sehen. Bei den
         * Aktionstasten erst ein Bild mit der leuchtenden Taste, kurz stehen lassen, dann die Aktion (Steuerkreuz ohne Pause)
         * NEU 2.0 (27.12.2026): nicht im Hintergrundteil - sein Bild sieht niemand, die TV-App lässt die Taste selbst aufleuchten (az_pad); die
         * Pause hielt dort nur jedes ✕ ○ △ □ von TV-App und Browser um 110 ms auf */
        if (!OHNE_BILD && k >= 0 && (t == T_X || t == T_KREIS || t == T_DREIECK || t == T_QUADRAT) && !leucht_ohne_pause && fenster) {
            zeichnen(); fenster_zeigen(); bild_zeit = SDL_GetTicks(); SDL_Delay(110);
        }
    }
    if (!mess_taste_ab) mess_taste_ab = mess_ms();   /* NEU 1.3: Zeit bis zum nächsten Bild */
    neu_zeichnen();
#ifdef MITSCHNITT
    ms_taste();                                    /* NEU 1.0.8 (2.7): nach dem Tastendruck ein Bild */
#endif
    if (sp_ueber()) { taste_sicherung11(t); return; }   /* 1.9 (Umbau 19.12.): die Seite "Sichern & Wiederherstellen" liegt über allem außer Fragen */
    if (t == T_TOUCH && touch_si()) return;   /* NEU 1.9: Backup von jeder Seite */
    if (protokoll_offen) {
        if (t == T_KREIS || t == T_OPTIONS) protokoll_offen = false;
        else if (t == T_HOCH) prot_scroll -= 3; else if (t == T_RUNTER) prot_scroll += 3;
        else if (t == T_L1 || t == T_L2) prot_scroll -= 30; else if (t == T_R1 || t == T_R2) prot_scroll += 30;
        else if (t == T_QUADRAT) protokoll_auf_stick(prot_meldung, sizeof prot_meldung);   /* NEU 1.0.7: Ergebnis steht in der Ansicht */
        return;
    }
    if (G.art != D_KEINER) {
        if (t == T_OPTIONS) { protokoll_offen = true; prot_scroll = 1 << 20; return; }   /* NEU 1.0.7: Protokoll auch hier */
        taste_dialog(t); return;
    }
    if (G.beschaeftigt) {
        if (t == T_KREIS && A.abbrechbar) { K->abbruch = true; ui_stand(NULL, T("Breche ab …", "Cancelling ..."), ABLAUF_BALKEN_GLEICH); ui_log(NULL, TP("Abbrechen gewählt (Taste ○).", "Cancel chosen (○ button).")); }
        else if (t == T_KREIS && A.loescht && A.anhaltbar && !anhalten_gewuenscht) kurz(T("Zum Anhalten ○ eine Sekunde gedrückt halten.", "To stop, hold ○ for one second."));   /* NEU 1.0.8 (4.5) */
        return;   /* 1.9 (20.12.2026): während der Arbeit kein Protokoll (Options-Taste) */
    }
    if (RM.offen && G.art == D_KEINER) { taste_rueckmeldung(t); return; }   /* NEU 1.1: Rückmeldung aus den Optionen */
    bool fertig = GESUCHT && ablauf_verbunden(&A);
    if (fertig && AUSWAHL_OFFEN) { taste_liste(t); return; }
    if (sp_ueber()) { taste_sicherung11(t); return; }   /* NEU 1.9 */
    if (t == T_TOUCH && !G.beschaeftigt) { sp_oeffnen(-1); return; }   /* NEU 1.9: Touchpad = Sichern & Wiederherstellen */
    if (optionen_offen) { taste_optionen11(t); return; }   /* NEU 1.1: Tafel "Optionen" (Entwurf) */
    /* Start / Übersicht */
    if (t == T_X) { if (fertig) { AUSWAHL_OFFEN = true; fokus_zone = 1; fokus_bereich = 0; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; optionen_offen = false; } else starte(AUF_SUCHEN); }
    else if (t == T_DREIECK && fertig) {   /* NEU 1.1 (da_Chris86 15.11.2026): △ = Alles bereinigen; "Nochmal nachschauen" steht in den Optionen */
#ifdef NUR_LESEN
        kurz(T("In dieser Testversion gesperrt – es wird nur nachgeschaut.", "Locked in this test version – only looking."));
#else
        if (testmodus) { kurz(testmodus_hinweis()); hinweis_dauer(6000); }
        else if (K->Funde.n > 0) { dlg_fokus = 0; dlg_scroll = 0; starte(AUF_KOMPLETT); }
        else kurz(T("Es wurde nichts gefunden.", "Nothing was found."));
#endif
    }
    else if (t == T_QUADRAT) sprache_wechseln();   /* NEU 1.1 (17:58): auch nach dem Nachschauen - dann wird neu nachgeschaut */
    else if (t == T_R1 && fertig) { optionen_offen = false; starte(AUF_SUCHEN); }   /* NEU 1.1 (17:58): R1 = Nochmal nachschauen (Fußleiste) */
    else if (t == T_OPTIONS) { optionen_offen = true; opt_fokus = 0; }   /* NEU 1.0.8 (3.6): Menü mit Testmodus und Protokoll */
}
static void kreis_gehalten(void)
{
    /* ○ eine Sekunde halten = Beenden - nicht während einer Arbeit oder einer Frage */
    if (G.art == D_FERTIG) { taste_dialog(T_KREIS); return; }   /* Prüfung p8, Befund 10: am Ende wie ○ = Beenden */
    if (A.loescht && A.anhaltbar && G.art == D_KEINER) {   /* NEU 1.0.8 (4.5, Arbeitsplan 3.4): ○ halten beim Löschen = nach diesem Eintrag anhalten */
        if (!anhalten_gewuenscht && ablauf_loeschen_anhalten(&A)) { anhalten_gewuenscht = true; kurz(T("Wird nach diesem Eintrag angehalten.", "Stopping after this entry.")); ui_log(NULL, TP("Anhalten gewählt – hält nach dem laufenden Eintrag an.", "Stop chosen – stops after the current entry.")); }
        return;
    }
    if (G.beschaeftigt || A.loescht) { kurz(T("Bitte warten, bis die laufende Arbeit fertig ist.", "Please wait until the current task has finished.")); return; }
    if (G.art != D_KEINER) return;
    laeuft = false;
}
