/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Hauptlauf der Suche.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* NEU 2.0 (B5/B10, da_Chris86 25.12.2026: Bilder & Videos "wie auf der Konsole einzeln löschbar", je Spiel aufklappbar, Trophäen-Aufnahmen
 * getrennt, richtig dem Konto zugeordnet). Aufbau wie auf der Original-.24 (FW 14.42, Sicherung 24.12.2026):
 *   /user/av_contents/<photo|video>/<App>/<Kennung>/<xyz>/<JJJJMMTT_hhmmss_nnnnnnnn>.<png|jpg|webm|mp4> mit .dat und .meta daneben,
 *   .ext bei einer Aufnahme an einer Trophäe (1.742 von 1.775 - genau die Zeilen von Sonys Liste mit Trophäe), Vorschaubild unter
 *   /user/av_contents/thumbnails/<art>/<App>/<Kennung>/<xyz>/<Datei>.jpeg bzw. .jxr.
 * Datum aus dem Dateinamen (Ortszeit, wie in der Mediengalerie), Länge, Konto und Trophäe aus Sonys Liste (av_content.db, AUFNAHMEN) - ohne
 * die Liste die Trophäe an der .ext. */
static const char *aufn_wert(kern *k, const char *pfad, const char *schl)
{
    const char *w = mt_hole(&k->AUFNAHMEN, pfad);
    size_t l = strlen(schl);
    for (const char *p = w; p && *p; ) {
        const char *e = strchr(p, ';');
        if (!strncmp(p, schl, l) && p[l] == '=') return a_kopie_n(A, p + l + 1, e ? (size_t)(e - p - l - 1) : strlen(p + l + 1));
        if (!e) break;
        p = e + 1;
    }
    return NULL;
}
static const char *aufn_datum(kern *k, const char *name, long long *zeit)
{
    *zeit = 0;
    if (strlen(name) < 15) return NULL;
    for (int i = 0; i < 15; i++) if (i == 8 ? name[i] != '_' : (name[i] < '0' || name[i] > '9')) return NULL;
    long long z = 0; for (int i = 0; i < 15; i++) if (i != 8) z = z * 10 + (name[i] - '0');
    *zeit = z;
    return SP_EN ? a_fmt(A, "%.4s-%.2s-%.2s %.2s:%.2s", name, name + 4, name + 6, name + 9, name + 11)
                 : a_fmt(A, "%.2s.%.2s.%.4s, %.2s:%.2s", name + 6, name + 4, name, name + 9, name + 11);
}
static const char *aufn_laenge(kern *k, long long ms)
{
    long long s = (ms + 500) / 1000;
    return s >= 3600 ? a_fmt(A, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60) : a_fmt(A, "%lld:%02lld", s / 60, s % 60);
}
static unsigned long long aufn_hash(const char *s) { unsigned long long h = 1469598103934665603ULL; for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; } return h; }
const char *kern_aufn_kennung(arena *a, const char *vorschau) { return a_fmt(a, "AUF%012llx", aufn_hash(vorschau) & 0xFFFFFFFFFFFFULL); }
typedef struct { const char *dir, *name; } aufn_datei;
/* Inhalt eines Ordners (eine Ebene tiefer mit) als Liste Ordner/Name; Ordner selbst stehen nicht darin */
static void aufn_dateien(kern *k, const char *ordner, aufn_datei **d, int *n, int *cap)
{
    dliste *l = s_liste(k->S, ordner, false);
    for (int i = 0; l && i < l->n; i++) {
        const datei *e = &l->e[i];
        if (!strcmp(e->name, ".") || !strcmp(e->name, "..") || e->ist_link) continue;
        if (e->ist_ordner) { aufn_dateien(k, VERB(A, ordner, "/", e->name), d, n, cap); continue; }
        if (*n >= *cap) { int nc = *cap ? *cap * 2 : 64; aufn_datei *nd = a_hole(A, sizeof(aufn_datei) * (size_t)nc); if (*n) memcpy(nd, *d, sizeof(aufn_datei) * (size_t)*n); *d = nd; *cap = nc; }
        (*d)[(*n)++] = (aufn_datei){ ordner, e->name };
    }
}
/* liegt in einem Ordner mit Infos zu einer USB-Platte vielleicht ein Kachelbild? Nicht lesbar oder mit Unterordner = im Zweifel ja (Prüfung 784 P3-1: eine Regel für beide Stellen) */
static bool usb_info_bild(kern *k, const char *p)
{
    dliste *d = s_liste(k->S, p, false); if (!d) return true;
    for (int q = 0; q < d->n; q++) if (d->e[q].ist_ordner || h_m(d->e[q].name, "(?i)\\.(png|dds|jpe?g)$")) return true;
    return false;
}
/* E-2912-02: liegt unter p nirgends eine Datei? Nicht lesbar, Verknüpfung oder sehr tief = nein (im Zweifel sichern) */
static bool nur_ordner_darin(kern *k, const char *p, int tiefe)
{
    dliste *d = tiefe < 6 ? s_liste(k->S, p, false) : NULL;
    if (!d) return false;
    for (int i = 0; i < d->n; i++) if (!d->e[i].ist_ordner || d->e[i].ist_link || !nur_ordner_darin(k, VERB(A, p, "/", d->e[i].name), tiefe + 1)) return false;
    return true;
}
static bool aufn_beginnt(const char *s, const char *v) { return !strncmp(s, v, strlen(v)); }
/* jede Aufnahme eines Spiels als eigener Eintrag. 0 = keine angelegt (dann bleibt der Eintrag je Spiel wie bis 1.9) */
static int aufnahmen_einzeln(kern *k, const char *id, const sliste *gp, const char *spiel, sliste *vorschauReste)
{
    static const char W[] = "/user/av_contents/";
    aufn_datei *md = NULL, *td = NULL; int mn = 0, mc = 0, tn = 0, tc = 0;
    for (int i = 0; i < gp->n; i++) {
        const char *p = gp->e[i];
        if (h_m(p, "^/user/av_contents/(photo|video|sdr)/")) aufn_dateien(k, p, &md, &mn, &mc);
        else if (h_m(p, "^/user/av_contents/thumbnails/")) aufn_dateien(k, p, &td, &tn, &tc);
    }
    /* 1. Durchgang: alles bekannt? (Aufnahme oder Begleitdatei) - sonst wie bis 1.9 ein Eintrag je Spiel */
    int auf = 0;
    for (int i = 0; i < mn; i++) {
        const char *pf = VERB(A, md[i].dir, "/", md[i].name);
        bool sdr = aufn_beginnt(pf, "/user/av_contents/sdr/");
        bool med = h_m(md[i].name, "(?i)\\.(jxr|jpe?g|png|mp4|webm|mov)$") && (sdr || zugriff_medium_pfad(pf));
        if (!med && !h_m(md[i].name, "(?i)\\.(meta|dat|ext)$")) return 0;
        if (med && !sdr) auf++;
    }
    if (auf == 0) return 0;
    mtab benutzt = mt_neu(false);
    int angelegt = 0;
    for (int i = 0; i < mn; i++) {
        const char *pf = VERB(A, md[i].dir, "/", md[i].name);
        if (aufn_beginnt(pf, "/user/av_contents/sdr/") || !h_m(md[i].name, "(?i)\\.(jxr|jpe?g|png|mp4|webm|mov)$") || !zugriff_medium_pfad(pf)) continue;
        const char *rel = pf + sizeof W - 1, *punkt = strchr(md[i].name, '.');
        const char *stamm = punkt ? a_kopie_n(A, md[i].name, (size_t)(punkt - md[i].name) + 1) : VERB(A, md[i].name, ".");
        sliste l = {0}; sl_add(A, &l, pf); mt_setze(A, &benutzt, pf, (void *)1);
        bool ext = false;
        for (int j = 0; j < mn; j++) {
            if (j == i || strcmp(md[j].dir, md[i].dir) || !aufn_beginnt(md[j].name, stamm)) continue;
            if (h_m(md[j].name, "(?i)\\.(jxr|jpe?g|png|mp4|webm|mov)$")) continue;   /* Prüfung 748 P3-11: eine andere Aufnahme mit gleichem Stamm ist ein eigener Eintrag */
            sl_add(A, &l, VERB(A, md[j].dir, "/", md[j].name)); mt_setze(A, &benutzt, VERB(A, md[j].dir, "/", md[j].name), (void *)1);
            if (h_m(md[j].name, "(?i)\\.ext$")) ext = true;
        }
        /* SDR-Fassung derselben Aufnahme: sdr/<art>/<App>/<Kennung>/<xyz>/ mit gleichem Namen - bei HDR-Screenshots (.jxr) aber mit eigener
         * Endung (<name>.jpg). Konsole .43 26.12.2026 (GTA VI, 3 HDR-Screenshots): bis hier nur der genau gleiche Name -> die 3 SDR-JPGs standen
         * als "Reste ohne Aufnahme". Zuordnung über den Ordner (gleiches <xyz>) und den Namensstamm; eine andere Aufnahme mit genau diesem
         * Namen im Aufnahme-Ordner behält ihre eigene SDR-Fassung. */
        const char *reld = a_kopie_n(A, rel, (size_t)(strrchr(rel, '/') - rel)), *sdrd = VERB(A, "/user/av_contents/sdr/", reld), *sdrn = NULL;
        for (int pass = 0; pass < 2 && !sdrn; pass++)
            for (int j = 0; j < mn && !sdrn; j++) {
                if (strcmp(md[j].dir, sdrd) || (pass == 0 ? strcmp(md[j].name, md[i].name) != 0 : !aufn_beginnt(md[j].name, stamm))) continue;
                const char *sp = VERB(A, md[j].dir, "/", md[j].name);
                if (mt_hat(&benutzt, sp)) continue;
                bool fremd = false;
                for (int q = 0; q < mn && pass == 1; q++) if (q != i && !strcmp(md[q].dir, md[i].dir) && !strcmp(md[q].name, md[j].name)) fremd = true;
                if (fremd) continue;
                sl_add(A, &l, sp); mt_setze(A, &benutzt, sp, (void *)1); sdrn = md[j].name;
            }
        const char *tdir = VERB(A, "/user/av_contents/thumbnails/", reld), *vorschau = NULL, *vjxr = NULL;   /* vjxr: HDR-Vorschaubild, wenn es kein JPEG gibt */
        for (int j = 0; j < tn; j++) {
            if (strcmp(td[j].dir, tdir) || !aufn_beginnt(td[j].name, VERB(A, md[i].name, "."))) continue;
            const char *tp = VERB(A, td[j].dir, "/", td[j].name);
            sl_add(A, &l, tp); mt_setze(A, &benutzt, tp, (void *)1);
            if (h_m(td[j].name, "(?i)\\.jpe?g$")) vorschau = tp; else if (h_m(td[j].name, "(?i)\\.jxr$")) vjxr = tp;
        }
        {   /* Vorschaubild der SDR-Fassung: thumbnails/sdr/<art>/<App>/<Kennung>/<xyz>/<Name der SDR-Fassung>.jpg (.43: <name>.jpg.jpg, JPEG
             * 1920x1080) - bei HDR-Aufnahmen das einzige JPEG, thumbnails/<art>/... ist dort <name>.jxr.jxr bzw. <name>.webm.jxr */
            const char *tsd = VERB(A, "/user/av_contents/thumbnails/sdr/", reld), *vs = NULL;
            for (int j = 0; j < tn; j++) {
                if (strcmp(td[j].dir, tsd) || !(aufn_beginnt(td[j].name, VERB(A, md[i].name, ".")) || (sdrn && aufn_beginnt(td[j].name, VERB(A, sdrn, "."))))) continue;
                const char *tp = VERB(A, td[j].dir, "/", td[j].name);
                if (mt_hat(&benutzt, tp)) continue;
                sl_add(A, &l, tp); mt_setze(A, &benutzt, tp, (void *)1);
                if (h_m(td[j].name, "(?i)\\.jpe?g$")) vs = tp;
            }
            if (!vorschau) vorschau = vs ? vs : vjxr;   /* NEU 2.0 (da_Chris86 27.12.2026 19:15, F-028): ältere HDR-Aufnahmen haben keine SDR-Fassung - dann Sonys HDR-Vorschaubild (jxr_lesen.c) */
        }
        const char *tw = aufn_wert(k, pf, "t"), *kw = aufn_wert(k, pf, "k"), *dw = aufn_wert(k, pf, "d");
        bool trophae = tw && tw[0] ? tw[0] == '1' : ext, video = aufn_beginnt(rel, "video/");
        long long ms = dw ? atoll(dw) : 0, zeit = 0;
        const char *datum = aufn_datum(k, md[i].name, &zeit);
        const char *art = trophae ? (video ? T("Trophäen-Video vom ", "Trophy video from ") : T("Trophäen-Screenshot vom ", "Trophy screenshot from "))
                                  : (video ? T("Video vom ", "Video from ") : T("Screenshot vom ", "Screenshot from "));
        if (!datum)   /* Name ohne Sonys Zeitstempel (selbst kopiert/umbenannt): kein "vom", der Dateiname in Klammern */
            art = trophae ? (video ? T("Trophäen-Video", "Trophy video") : T("Trophäen-Screenshot", "Trophy screenshot")) : (video ? T("Video", "Video") : T("Screenshot", "Screenshot"));
        const char *detail = datum ? VERB(A, " – ", art, datum, video && ms > 0 ? VERB(A, ", ", aufn_laenge(k, ms)) : "")
                                   : VERB(A, " – ", art, " (", md[i].name, ")", video && ms > 0 ? VERB(A, ", ", aufn_laenge(k, ms)) : "");
        int vb = k->bau.n;
        MERKE(k, &l, 4, VERB(A, T("Aufnahmen von ", "Captures of "), spiel, detail), 0);
        if (!k->MERKE_OK || k->bau.n != vb + 1) continue;
        eintrag *f = k->bau.e[k->bau.n - 1];
        f->AufnSpiel = a_kopie(A, id); f->AufnDetail = detail; f->AufnZeit = zeit; f->AufnTrophae = trophae; f->AufnVideo = video;
        if (kw && h_m(kw, "^[0-9a-f]{8}$")) f->Konto = kw;
        if (vorschau) { f->AufnVorschau = vorschau; f->AufnBild = kern_aufn_kennung(A, vorschau); mt_setze(A, &k->AUFN_BILD, f->AufnBild, (void *)vorschau); }
        angelegt++;
    }
    /* Was zu keiner Aufnahme gehört (Begleitdateien einer nie fertigen Aufnahme, z. B. .ext allein - Rückmeldung #53 -, Vorschaubilder ohne
     * Aufnahme): bis 1.9 ging es mit dem Eintrag des Spiels. Jetzt ein eigener Eintrag im Block des Spiels ("Reste ohne Aufnahme"), damit
     * "alle Aufnahmen des Spiels" weiter nichts zurücklässt. Nie an Sony (keine Aufnahme darin). */
    (void)vorschauReste;
    if (angelegt > 0) {
        sliste rest = {0};
        for (int j = 0; j < mn; j++) { const char *pf = VERB(A, md[j].dir, "/", md[j].name); if (!mt_hat(&benutzt, pf)) sl_add(A, &rest, pf); }
        for (int j = 0; j < tn; j++) { const char *tp = VERB(A, td[j].dir, "/", td[j].name); if (!mt_hat(&benutzt, tp)) sl_add(A, &rest, tp); }
        if (rest.n > 0) {
            const char *detail = VERB(A, T(" – Reste ohne Aufnahme (", " – leftovers without capture ("), zahl(A, rest.n), rest.n != 1 ? T(" Dateien", " files") : T(" Datei", " file"), ")");
            int vb = k->bau.n;
            MERKE(k, &rest, 4, VERB(A, T("Aufnahmen von ", "Captures of "), spiel, detail), 0);
            if (k->MERKE_OK && k->bau.n == vb + 1) { eintrag *f = k->bau.e[k->bau.n - 1]; f->AufnSpiel = a_kopie(A, id); f->AufnDetail = detail; f->AufnRest = true; }
        }
    }
    return angelegt;
}
/* NEU 2.0 (B5/B10): nach der Suche (und nach dem Nachtragen der Namen) - die Aufnahmen eines Spiels bilden einen Block. Kopf ist die neueste
 * eigene Aufnahme (sonst die neueste an einer Trophäe); der Block heißt wie die Zeilen ohne ihr eigenes Stück ("Aufnahmen von <Spiel>").
 * Nur Anzeige - gelöscht wird weiter nur, was angehakt ist. */
static bool aufn_vor(const eintrag *a, const eintrag *b) { if (a->AufnRest != b->AufnRest) return !a->AufnRest; if (a->AufnTrophae != b->AufnTrophae) return !a->AufnTrophae; return a->AufnZeit > b->AufnZeit; }
static void aufnahme_bloecke(kern *k)
{
    mtab kopf = mt_neu(false);
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        f->BlockKopf = NULL;
        if (!f->AufnSpiel || f->Kat != 4) continue;
        eintrag *h = mt_hole(&kopf, f->AufnSpiel);
        if (!h || aufn_vor(f, h)) mt_setze(A, &kopf, f->AufnSpiel, f);
    }
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (!f->AufnSpiel || f->Kat != 4) continue;
        eintrag *h = mt_hole(&kopf, f->AufnSpiel);
        if (h && h != f) { f->BlockKopf = h; continue; }
        const char *t = f->TextBasis ? f->TextBasis : f->Text;
        size_t lt = t ? strlen(t) : 0, ld = f->AufnDetail ? strlen(f->AufnDetail) : 0;
        if (t && ld && lt > ld && !strcmp(t + lt - ld, f->AufnDetail)) f->BlockName = a_kopie_n(A, t, lt - ld);
    }
}
/* NEU 2.0 (B9, .24 25.12.2026): die Spielstände eines Spiels auf mehreren Konten bilden EINEN Block, die Konten sind seine Teile - wie
 * beim Sichern (bis hier stand je Konto ein eigener Block, z. B. "F1 25 – Spielstände – Konto 1" und "... Konto 2"). Kopf ist das
 * niedrigste Konto. Nur Einträge, die bisher selbst Kopf ihres Blocks waren; nur Anzeige - gelöscht wird weiter nur, was angehakt ist. */
static const char *spst_schluessel(kern *k, const eintrag *f)
{
    const char *p = f->PfadeBasis.n ? f->PfadeBasis.e[0] : NULL;
    if (!p || strncmp(p, "/user/home/", 11)) return NULL;
    const char *s = strchr(p + 11, '/'); if (!s) return NULL;          /* "/savedata_prospero/<Kennung>..." */
    const char *e = strchr(s + 1, '/'); if (!e || !e[1]) return NULL;
    const char *id = e + 1, *ie = strchr(id, '/'); int il = ie ? (int)(ie - id) : (int)strlen(id);
    return a_fmt(A, "%.*s|%.*s", (int)(e - s), s, il, id);
}
static void spielstand_bloecke(kern *k)
{
    mtab kopf = mt_neu(false), anz = mt_neu(false);
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (f->Kat != 2 || f->Art != ART_SPIELSTAND || f->KontoNr <= 0 || f->BlockKopf || kern_kopf_von(k, f, 2)) continue;
        const char *s = spst_schluessel(k, f); if (!s) continue;
        mt_setze(A, &anz, s, (void *)((intptr_t)mt_hole(&anz, s) + 1));
        eintrag *h = mt_hole(&kopf, s);
        if (!h || f->KontoNr < h->KontoNr) mt_setze(A, &kopf, s, f);
    }
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (f->Kat != 2 || f->Art != ART_SPIELSTAND || f->KontoNr <= 0 || f->BlockKopf) continue;
        const char *s = spst_schluessel(k, f); if (!s || (intptr_t)mt_hole(&anz, s) < 2) continue;
        eintrag *h = mt_hole(&kopf, s);
        if (h && h != f) f->BlockKopf = h;
    }
}
/* NEU 2.0 (28.12.2026): welcher Teil der langen Schritte 9 und 11 wie lange dauert - ab 200 ms ins Protokoll (Nutzer mit sehr langem Nachschauen, GitHub #12,
 * lassen sich sonst nicht einordnen). name NULL: nur neu ansetzen */
static void teilzeit(kern *k, const char *name)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    const double j = (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6; const size_t l = strlen(k->MESS_TEILE);
    if (name && j - k->MESS_TEIL_AB >= 200.0 && l + 60 < sizeof k->MESS_TEILE) snprintf(k->MESS_TEILE + l, sizeof k->MESS_TEILE - l, "%s%s %.0f", l ? ", " : "", name, j - k->MESS_TEIL_AB);
    k->MESS_TEIL_AB = j;
}
static void npwr_dazu(kern *k, const char *np, const char *id)   /* NEU 2.0 (Prüfung 768 P3-2): NPWR_ALLE */
{
    const char *alt = mt_hat(&k->NPWR_ALLE, np) ? (const char *)mt_hole(&k->NPWR_ALLE, np) : NULL;
    if (alt && strstr(alt, id)) return;
    mt_setze(A, &k->NPWR_ALLE, np, (void *)(alt ? VERB(A, alt, ",", id) : a_kopie(A, id)));
}
/* F-071 (.24 30.12.2026, San Andreas und Vice City: "Spiel, neu installieren, 59,7 MB"): im Ordner eines Spiels liegen nur Kachelbild und sce_sys, keine
 * Spieldatei (app.pkg, eboot.bin) und keine Verknüpfung (mount.lnk). Eingeordnet bleibt es wie bisher (Spiel, gelb) - nur der Text sagt, was da ist */
static bool sm_nur_kachel(const sliste *in)
{
    bool sys = false;
    for (int i = 0; i < in->n; i++) { if (!strcmp(in->e[i], "sce_sys")) sys = true; else if (strcmp(in->e[i], "icon0.png")) return false; }
    return sys;
}
static void suche_funde_innen(kern *k)
{
    k->MESS_TEILE[0] = 0; k->MESS_BELEG_GELESEN = k->MESS_BELEG_BEKANNT = 0;
    k->S->abbruch = abbruch_kern; k->S->abbruch_ctx = k;
    k->FUNDE_GUELTIG = false;                 /* erst gültig, wenn die Suche ganz durch ist */
    k->SUCHE_SCHRITT = 1; k->SUCHE_ORT = ORT_INTERN;   /* NEU 1.1: Fortschritt (nur Anzeige) */
    k->bau = (pliste){0};                     /* die neue Liste wird erst am Ende sichtbar */
    k->PKG_GELISTET = 0; k->PKG_GEFUNDEN = 0;   /* NEU 1.0.8 (Codex-Prüfungen 83, 96): Grenzen der PKG-Suche in Ordnern gelten je Suche */
    /* NEU 1.0.8 (PS5-Test 07.11.2026): Namen, die erst nach dem Anlegen belegt werden (namen_nachtragen) - je Suche neu */
    k->PKG_NAMEN = mt_neu(true); k->PKG_TRP = mt_neu(true); k->NAMEN_OFFEN = mt_neu(true); k->NPWR_OFFEN = mt_neu(true); k->NPWR_PKG = mt_neu(true);
    k->PKG_TRP_NR = mt_neu(true);   /* NEU 1.0.8 */
    k->NPWR_UCP = mt_neu(true); k->BILD_ORT = mt_neu(true);   /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31) */
    k->BILD_UPD = mt_neu(true);   /* NEU 1.0.9 */
    k->BILD_PROG = mt_neu(true); k->ELF_BILD_VON = mt_neu(false); k->ELF_KAT_SUM = mt_neu(false); k->ELF_KAT_NAME = mt_neu(false);   /* Schlüssel schon klein (Codex-Prüfung 336) */ k->ELF_KAT_STAND = 0;   /* NEU 1.1 */
    if (!k->SCHUTZ.aktiv) kern_privat_neu(k);   /* NEU 1.0.9: ohne Selbstschutz beginnt die Suche hier (sonst kern_selbstschutz_ermitteln) */
    k->LEER_DANACH = mt_neu(true);
    kern_groessen_zuruecksetzen(k);
    /* NEU 1.1 (S3): konnte der Selbstschutz nicht sicher ermittelt werden, wird gar nichts angeboten */
    if (k->SCHUTZ.aktiv && k->SCHUTZ.fehler) wirf(AUSN_FEHLER, k->SCHUTZ.fehler);
    /* Diese Listen entscheiden, was als "nicht mehr installiert" gilt - darum
     * streng: scheitert eine, bricht die Suche ab, statt Falsches anzubieten. */
    k->SHARES = s_namen(k->S, "/user/system/share", true);
    sliste homes = s_namen(k->S, "/user/home", true);
    sliste appmeta = s_namen(k->S, "/user/appmeta", true);
    sliste apps = s_namen(k->S, "/user/app", true);
    /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026): Kraken Mount legt eine leere DATEI /user/app/KRKN00001 an - sie stand als "unbekannter Name – Spiel"
     * da. Angeboten werden in den Sony-Spielordnern nur Ordner mit Spielnummer (siehe unten) - eine Datei dort ist kein Spiel und bleibt unangetastet. */
    mtab app_dateien = mt_neu(true);
    {   dliste *al = s_liste(k->S, "/user/app", true);
        for (int i = 0; al && i < al->n; i++) if (!al->e[i].ist_ordner && !al->e[i].ist_link) mt_setze(A, &app_dateien, a_kopie(A, al->e[i].name), (void *)1); }
    sliste patches = s_namen(k->S, "/user/patch", true);
    sliste addconts = s_namen(k->S, "/user/addcont", true);
    sliste dlcInfos = s_namen(k->S, "/user/appmeta/addcont", true);
    dliste *m2Liste = s_liste(k->S, M2, true);
    k->m2Da = m2Liste != NULL;
    k->M2_OHNE_USER = false;
    if (k->m2Da) { bool user = false; for (int i = 0; i < m2Liste->n; i++) if (strcmp(m2Liste->e[i].name, "user") == 0) user = true; k->M2_OHNE_USER = !user; }
    /* NEU 1.1 (Sicherheitsprüfung Punkt 7, Entscheidung 26.10.2026): Ist die M.2 nicht (richtig) erkannt, ist unklar, ob ihre
     * Spiele noch da sind. Dann werden Kacheln, Lizenzen und andere Reste, die zu solchen Spielen gehören könnten, gesperrt. */
    /* NEU 27.10.2026 (Durchlauf 1, nur lesend auf da_Chris86s PS5): Die eingebaute M.2 erscheint als Gerät /dev/ssd1 (ssd1.user ist auf
     * /mnt/ext1 eingehängt). Fehlt das Gerät, ist keine M.2 eingebaut - dann ist nichts unklar. Ist /dev nicht lesbar: unbekannt = unklar. */
    {
        volatile int g = -1;
        VERSUCHE { dliste *dev = s_liste(k->S, "/dev", false); if (dev) { g = 0; for (int i = 0; i < dev->n; i++) if (strcmp(dev->e[i].name, "ssd1") == 0) g = 1; } }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); g = -1; } ENDE_VERSUCHE;
        k->M2_GERAET = g;
    }
    k->M2_UNKLAR = k->SCHUTZ.aktiv && (!k->m2Da || k->M2_OHNE_USER) && k->M2_GERAET != 0;
    /* NEU 1.1 (Codex-Prüfung 26.10.2026): M.2 nur teilweise sichtbar (user/ da, aber keine Spieleliste user/app)
     * gilt ebenfalls als unklar - sonst würden Reste ihrer Spiele als verwaist angeboten. */
    if (k->SCHUTZ.aktiv && k->m2Da && !k->M2_OHNE_USER && s_liste(k->S, M2 "/user/app", true) == NULL) k->M2_UNKLAR = true;
    k->USB_SPEICHER = false;
    {
        volatile bool usb = false;
        VERSUCHE { usb = s_liste(k->S, USB_ERW "/user", false) != NULL; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
        k->USB_SPEICHER = usb;
    }
    /* NEU 1.1 (U17): Spiele auf der USB-Erweiterung gelten als installiert (1.0.5 kannte sie nicht und bot
     * ihre Kacheln, Lizenzen und Einstellungen als Reste an). Streng gelesen: Fehler = Abbruch. */
    sliste usbApps = {0}, usbPatches = {0}, usbAddconts = {0};
    if (k->USB_SPEICHER) {   /* 27.10.2026: auch ohne Selbstschutz, gleich wie Windows 1.0.6; NEU 1.0.6: USB wie M.2 (Updates, Zusatzinhalte) */
        usbApps = s_namen(k->S, USB_ERW "/user/app", true);
        usbPatches = s_namen(k->S, USB_ERW "/user/patch", false); usbAddconts = s_namen(k->S, USB_ERW "/user/addcont", false);
    }
    sliste m2Apps = {0}, m2Patches = {0}, m2Addconts = {0};
    if (k->m2Da) { m2Apps = s_namen(k->S, M2 "/user/app", true); m2Patches = s_namen(k->S, M2 "/user/patch", true); m2Addconts = s_namen(k->S, M2 "/user/addcont", true); }
    mtab benutzt = mt_neu(true);
    sliste sysmeta = s_namen(k->S, SYS_META, true);
    /* Namen aller Kacheln zuerst lesen - dabei wird Astro unter jeder
     * Länderkennung erkannt, bevor irgendetwas anderes gelistet wird. */
    k->NAMEN_CACHE = mt_neu(true); k->TITEL_CACHE = mt_neu(true);
    k->GALERIE_NAMEN = mt_neu(true); k->NPWR_GALERIE = mt_neu(true);
    sliste alle = {0};
    const sliste *quellen[4] = { &apps, &m2Apps, &appmeta, &sysmeta };
    for (int q = 0; q < 4; q++) for (int i = 0; i < quellen[q]->n; i++) if (!sl_enthaelt(&alle, quellen[q]->e[i])) sl_add(A, &alle, quellen[q]->e[i]);
    for (int i = 0; i < alle.n; i++) {
        const char *id = alle.e[i];
        if (!h_m(id, "^[A-Z]{4}\\d{5}$") || h_like(id, "NPXS*")) continue;
    }
    {   /* NEU 1.0.7 (PS5-Test 02.11.2026): Zuordnungen und kaputte Zusatzinhalt-Angaben aus Metadaten der installierten Spiele und Apps */
        const sliste *inst[3] = { &apps, &m2Apps, &usbApps };
        verknuepfungen_ermitteln(k, inst, 3);
    }
    /* NEU 2.1 (F-081, #3640, #3643 und 125 ältere Meldungen): ein leerer /user/app/<Kennung>, den Sony nicht als installiert führt, ist kein Spiel - gleich
     * hier aussortieren. Bis 2.0 galt er wieder als Spiel ("neu installieren nötig", am Ende "Kachel aus Sonys Datenbank ausgetragen"), sobald daneben noch
     * Freigabe-Einstellungen, App-Daten, ein Update oder Zusatzinhalt-Infos lagen. Jetzt steht jeder dieser Reste für sich, Sonys Bibliothek bleibt, wie sie ist */
    /* F-120 (#4215, 2.1.2027): dasselbe auf der M.2 und dem erweiterten USB-Speicher. Ein Titel zählt nur dann als Rest, wenn seine Spielordner an allen drei
     * Orten leer sind - liegt irgendwo noch etwas darin, bleibt er ein Spiel */
    sliste leereOrte[3] = { {0} };   /* intern, M.2, USB-Speicher */
    {
        sliste *orte[3] = { &apps, &m2Apps, &usbApps }, ids = {0}; const char *wz[3] = { "", M2, USB_ERW }; dliste *dl[3] = { NULL };
        for (int o = 0; o < 3; o++) for (int i = 0; i < orte[o]->n; i++) {
            const char *x = orte[o]->e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*") || mt_hat(&app_dateien, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || h_hat(&ids, x) || !sony_fuehrt_nicht(k, x)) continue;
            bool leer = true;
            for (int q = 0; q < 3 && leer; q++) if (h_hat(orte[q], x)) {
                if (!dl[q]) dl[q] = s_liste(k->S, VERB(A, wz[q], "/user/app"), true);
                leer = false; for (int j = 0; dl[q] && j < dl[q]->n; j++) if (!strcmp(dl[q]->e[j].name, x)) leer = dl[q]->e[j].ist_ordner && !dl[q]->e[j].ist_link;   /* eine Datei ist kein leerer Ordner */
                if (leer) leer = ordner_leer(k, VERB(A, wz[q], "/user/app/", x));
            }
            if (leer) sl_add(A, &ids, x);
        }
        for (int o = 0; o < 3 && ids.n; o++) {
            sliste echte = {0};
            for (int i = 0; i < orte[o]->n; i++) sl_add(A, h_hat(&ids, orte[o]->e[i]) ? &leereOrte[o] : &echte, orte[o]->e[i]);
            *orte[o] = echte;
        }
        if (ids.n) nicht_installiert(k, &ids);
    }
    /* Zuordnung Trophäen-Kennung (NPWR...) -> Spielname über die Kachel-Infos */
    k->NPWR_NAMEN = mt_neu(true); k->NPWR_VOLL = false;
    k->NPWR_KACHEL = mt_neu(true); k->NPWR_ALLE = mt_neu(true);
    k->NPWR_NR = mt_neu(true);
    for (int i = 0; i < sysmeta.n; i++) {
        const char *id = sysmeta.e[i];
        if (!h_m(id, "^[A-Z]{4}\\d{5}$")) continue;
        /* NEU 1.0.7 (PS5-Test 01.11.2026: die Trophäen von Red Dead Redemption 2 und L.A. Noire galten als "Spiel nicht mehr auf der
         * Konsole"): bei PS4-Spielen liegt npbind.dat direkt im Kachel-Info-Ordner (/system_data/priv/appmeta/CUSA08519/npbind.dat) */
        const char *subs[3] = { "trophy2/", "trophy/", "" };
        for (int s = 0; s < (3); s++) {
            const char *nb = s_text(k->S, VERB(A, SYS_META "/", id, "/", subs[s], "npbind.dat"));
            sliste ms = r_alle(A, nb, "NPWR\\d{5}_\\d{2}");
            if (ms.n == 0) continue;
            if (!mt_hat(&k->NAMEN_CACHE, id)) { mt_setze(A, &k->NAMEN_CACHE, id, (void *)app_titel(k, id)); }
            for (int j = 0; j < ms.n; j++) if (!mt_hat(&k->NPWR_NAMEN, ms.e[j])) mt_setze(A, &k->NPWR_NAMEN, ms.e[j], mt_hole(&k->NAMEN_CACHE, id));
            for (int j = 0; j < ms.n; j++) if (!mt_hat(&k->NPWR_KACHEL, ms.e[j])) mt_setze(A, &k->NPWR_KACHEL, ms.e[j], (void *)a_kopie(A, id));
            for (int j = 0; j < ms.n; j++) npwr_dazu(k, ms.e[j], id);
            /* NEU 1.0.7 (PS5-Test 02.11.2026: DRIVECLUB brachte zwei Listen mit - die zweite ist "DRIVECLUB BIKES"): hat ein Spiel mehrere
             * Trophäen-Listen, bekommen sie Nummern in der Reihenfolge, in der das Spiel sie nennt (npbind.dat) */
            {
                sliste u = {0}; for (int j = 0; j < ms.n; j++) if (!h_hat(&u, ms.e[j])) sl_add(A, &u, ms.e[j]);
                if (u.n > 1) for (int j = 0; j < u.n; j++) if (!mt_hat(&k->NPWR_NR, u.e[j])) mt_setze(A, &k->NPWR_NR, u.e[j], (void *)(intptr_t)(j + 1));
            }
            break;
        }
    }
    /* 1.9 (Konsolentest .102 21.12.2026, da_Chris86: DRIVECLUB auf dem erweiterten Speicher): die Trophäen eines Spiels dort standen als
     * "Spiel nicht mehr da, kann weg". Seine npbind.dat steckt im app.pkg auf dem Laufwerk, unter SYS_META liegt (nach "Alles bereinigen")
     * nichts. Zuordnen wie bei losen PKG-Dateien (namen_nachtragen): PS4 - Kopf der TROPHY.TRP (96 Byte) gleich einer Trophäen-Datei im
     * app.pkg; PS5 - Name der Liste (TROPHY.UCP) gleich dem Titel. Nur lesen, nur die Köpfe. */
    if (usbApps.n > 0) {
        sliste c4 = s_namen(k->S, "/user/trophy/conf", false), c5 = s_namen(k->S, "/user/trophy2/nobackup/conf", false);
        for (int i = 0; i < usbApps.n; i++) {
            const char *id = usbApps.e[i];
            if (!h_m(id, "^[A-Z]{4}\\d{5}$")) continue;
            const char *t = app_titel(k, id);
            if (t && (!t[0] || !strcmp(t, id))) t = NULL;   /* ohne param.sfo auf der SSD kennt app_titel es nicht - dann der Name aus der PKG */
            for (int q = 0; q < 2; q++) {   /* die Trophäen-Datei kann aus dem Spiel oder aus dem Update kommen (DRIVECLUB: Update 1.28) */
            pkginfo pi; pkg_zusatz_info(k, q == 0 ? VERB(A, USB_ERW "/user/app/", id, "/app.pkg") : VERB(A, USB_ERW "/user/patch/", id, "/patch.pkg"), &pi);
            if (!t && pi.titel && pi.titel[0]) t = a_kopie(A, pi.titel);
            for (int c = 0; c < c4.n && pi.trp_n > 0 && t; c++) {
                const char *np = c4.e[c];
                if (!h_m(np, "^NPWR\\d{5}_\\d{2}$") || mt_hat(&k->NPWR_NAMEN, np)) continue;
                unsigned char kb[96]; size_t len = 0; volatile bool ok = false;
                VERSUCHE { ok = s_lies_ab(k->S, VERB(A, "/user/trophy/conf/", np, "/TROPHY.TRP"), 0, sizeof kb, kb, &len) && len == sizeof kb; }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
                if (!ok) continue;
                for (int j = 0; j < pi.trp_n; j++) if (!memcmp(kb, pi.trp[j], sizeof kb)) {
                    mt_setze(A, &k->NPWR_NAMEN, a_kopie(A, np), (void *)t);
                    if (!mt_hat(&k->NPWR_KACHEL, np)) mt_setze(A, &k->NPWR_KACHEL, a_kopie(A, np), (void *)a_kopie(A, id));
                    if (pi.trp_n > 1 && !mt_hat(&k->NPWR_NR, np)) mt_setze(A, &k->NPWR_NR, a_kopie(A, np), (void *)(intptr_t)(j + 1));
                    kern_melde(k, VERB(A, TP("Trophäen-Liste ", "Trophy list "), np, TP(" gehört zu ", " belongs to "), t, " (", id, TP(", erweiterter Speicher)", ", extended storage)")));
                    break;
                }
            }
            }
            for (int c = 0; c < c5.n && t; c++) {
                const char *np = c5.e[c];
                if (!h_m(np, "^NPWR\\d{5}_\\d{2}$") || mt_hat(&k->NPWR_NAMEN, np)) continue;
                const char *u = ucp_titel(k, np);
                if (!u[0] || !titel_gleich(u, t)) continue;
                mt_setze(A, &k->NPWR_NAMEN, a_kopie(A, np), (void *)t);
                if (!mt_hat(&k->NPWR_KACHEL, np)) mt_setze(A, &k->NPWR_KACHEL, a_kopie(A, np), (void *)a_kopie(A, id));
                kern_melde(k, VERB(A, TP("Trophäen-Liste ", "Trophy list "), np, TP(" gehört über den Namen zu ", " belongs by name to "), t, " (", id, TP(", erweiterter Speicher)", ", extended storage)")));
            }
        }
    }
    k->NPWR_VOLL = true;
    k->KOMPRIMIERUNG = (sliste){0};
    k->AUFGEKLAPPT = (sliste){0};

    /* ---- ShadowMount ------------------------------------------------ */
    k->SpielQuellen = (sliste){0};
    k->JB_QUELLEN = (sliste){0};
    k->QuelleInfo = mt_neu(false);
    k->ORDNER_CACHE = mt_neu(true);
    k->LINK_CACHE = mt_neu(false);   /* NEU 1.1 (Codex-Prüfung 299): die Suche prüft Spieldateien auf Verknüpfungen - je Suche frisch ("Nochmal nachschauen") */

    k->SUCHE_SCHRITT = 2; k->SUCHE_ORT = ORT_INTERN;   /* NEU 1.1: Fortschritt (nur Anzeige) */
    /* NEU 2.0 (Arbeitsplan Punkt 9 f, Original-.24 FW 14.42): 10 leere /user/app/<Kennung> (teils mit leerem /user/patch/<Kennung>)
     * standen als "Spiel – neu installieren nötig – 0 Byte". Sony lässt sie beim Deinstallieren stehen: keine Kachel in Sonys Titel-Liste, keine
     * Kachel-Infos. Es geht nichts verloren - darum unter Reste, nur leere Ordner (NurLeer: die Löschung nimmt nur, was dann noch leer ist).
     * Lizenzen (/user/home/<Konto>/license, /user/license) liegen woanders und bleiben. Liegt in Update oder Zusatzinhalt noch etwas, steht das für sich. */
    for (int i = 0; i < leereOrte[0].n; i++) merke_leeren_spielordner(k, "", leereOrte[0].e[i], &patches, &addconts, &dlcInfos, &benutzt);
    /* ---- 1 Spiele & Apps (und Tool-Kacheln -> 6) -------------------- */
    /* NEU 1.0.6 (Codex-Prüfung 31, Anlass push_resource): angeboten werden in den Sony-Spielordnern (app, patch, addcont,
     * appmeta/addcont, appmeta/external/addcont - intern, M.2, USB) nur Ordner mit Spielnummer; alles andere bleibt unangetastet */
    for (int i = 0; i < apps.n; i++) {
        const char *x = apps.e[i];
        if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
        if (mt_hat(&app_dateien, x)) continue;   /* NEU 1.3: eine Datei, kein Spiel-Ordner (siehe app_dateien) */
        const char *t = app_titel(k, x);
        const char *roh = k->APP_ROH;
        if (t[0] == 0) t = titel_sonst(k, x);
        sliste p = L1(A, VERB(A, "/user/app/", x));
        bool zwilling = h_hat(&m2Apps, x);
        /* NEU 1.1 (Codex-Prüfung 26.10.2026): auch eine Kopie auf der USB-Erweiterung oder eine gerade nicht erkannte
         * M.2 zählt als möglicher Zwilling - gemeinsame Kachel-Infos bleiben dann stehen. */
        if (h_hat(&usbApps, x)) zwilling = true;   /* nur eine SICHTBARE Kopie (da_Chris86 27.10.2026 21:39) */
        if (h_hat(&appmeta, x)) { mt_setze(A, &benutzt, VERB(A, "/user/appmeta/", x), (void *)1); if (!zwilling) sl_add(A, &p, VERB(A, "/user/appmeta/", x)); }
        if (!zwilling) p = mit_kachel(k, &p, x, &sysmeta);
        /* NEU 1.6 (#899, FW 13.60 - "über den Regeln der PS5"): verweigert die PS5 das Lesen EINES Kachel-Ordners, bricht das nicht mehr
         * das ganze Nachschauen ab. Die Kachel steht gesperrt in der Liste (was darin ist, weiß niemand - nichts davon wird gelöscht). */
        sliste inhalt = {0}; volatile bool inhalt_ok = true;
        VERSUCHE { inhalt = s_namen(k->S, VERB(A, "/user/app/", x), true); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); inhalt_ok = false; } ENDE_VERSUCHE;
        if (!inhalt_ok) {
            /* sein Update und seine Zusatzinhalte gelten als benutzt - sie erscheinen nicht als "ohne Spiel" (bleiben unangetastet) */
            mt_setze(A, &benutzt, VERB(A, "/user/patch/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/addcont/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/appmeta/addcont/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/appmeta/external/addcont/", x), (void *)1);
            /* Codex 612 (P1): auch die auf M.2 und USB-Erweiterung (sonst dort "ohne Spiel" und löschbar, während das Spiel gesperrt bleibt) */
            {   const char *ew[2] = { M2, USB_ERW };
                for (int w = 0; w < 2; w++) {
                    mt_setze(A, &benutzt, VERB(A, ew[w], "/user/patch/", x), (void *)1);
                    mt_setze(A, &benutzt, VERB(A, ew[w], "/user/addcont/", x), (void *)1);
                } }
            MERKE(k, &p, 1, VERB(A, t, " (", x, ")"), .gesperrt = true, .kachel = true,
                  .sperrtext = T("  [GESPERRT: Kachel-Ordner gerade nicht lesbar]", "  [LOCKED: tile folder not readable right now]"),
                  .sperrgrund = T("Gesperrt – die PS5 lässt den Kachel-Ordner gerade nicht lesen. Nochmal nachschauen; bleibt es so, die PS5 neu starten.",
                                  "Locked – the PS5 does not let the tile folder be read right now. Scan again; if it stays like this, restart the PS5."));
            continue;
        }
        if (h_m(roh, "\"deeplinkUri\"\\s*:\\s*\"https?://(127\\.0\\.0\\.1|localhost)")) {
            const char *ad = zwilling ? NULL : kern_app_daten(k, x);   /* NEU 1.1: App-Daten gehen mit der Kachel */
            if (ad) sl_add(A, &p, ad);
            MERKE(k, &p, 6, VERB(A, T("Tool-Kachel: ", "Tool tile: "), t, " (", x, ")"), .kachel = true);
            if (!zwilling) kachel_merken(k, x, VERB(A, "/user/app/", x));
        }
        else if (h_hat(&inhalt, "mount.lnk") || h_hat(&inhalt, "mount_img.lnk")) {
            if (!zwilling) sm_spielteile(k, &p, x, &benutzt, &patches, &addconts, &dlcInfos, &m2Patches, &m2Addconts, &usbPatches, &usbAddconts);   /* NEU 1.5 (Muxi) */
            int sm_vn = k->bau.n;   /* NEU 1.7: der Eintrag der Kachel (für sm_aussenteile) */
            /* NEU 27.10.2026 (da_Chris86 19:50 und 21:39): "Nur Kachel" entfernt die Kachel samt Kachel-Infos - auch wenn M.2 oder USB fehlen
             * oder nicht erkannt werden. Gesperrt wird nur eine Spieldatei, deren Zuordnung nicht sicher ist (vermutet/mehrfach/fremd). */
            const char *q = sm_quelle(k, x);
            const char *ort = quelle_ort(k, q);
            volatile bool da = false, q_gesperrt = false;
            /* NEU 1.0.10: ist schon der gemerkte Ort gesperrt, kann niemand sagen, ob das Spiel dort liegt - kein Abbruch der Suche,
             * keine "tote Kachel" (siehe sm_neue_orte) */
            if (ort[0]) {
                VERSUCHE { da = s_existiert(k->S, q); }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; q_gesperrt = true; } ENDE_VERSUCHE;
            }
            /* NEU 27.10.2026 (Codex-Prüfung 14): trägt die Datei am gemerkten Ort eine ANDERE Kennung im Namen, ist es nicht dieses Spiel */
            bool fremd = false;                        /* dann: unklar - Datei sperren, Kachel nur Kachel */
            if (da) { int sl = txt_letzter(q, '/'); htreffer m = h_mt(A, q + (sl >= 0 ? sl + 1 : 0), "([A-Z]{4}\\d{5})"); if (m.ok && !txt_gleich_ci(m.gr[1], x)) { da = false; fremd = true; } }
            const char *kand = NULL; sliste kands = {0}, gesperrt = {0};
            if (ort[0] && !da) {                       /* NEU 27.10.2026: verschobene Spieldatei suchen - nur als Hinweis */
                sliste andere = {0};
                if (fremd) sl_add(A, &kands, q);
                sm_neue_orte(k, q, x, &andere, &gesperrt);
                if (q_gesperrt) { int sl = txt_letzter(q, '/'); const char *qo = sl > 0 ? a_kopie_n(A, q, (size_t)sl) : q; if (!h_hat(&gesperrt, qo)) sl_add(A, &gesperrt, qo); }
                sl_add_alle(A, &kands, &andere);
                if (kands.n > 0) kand = kands.e[0];
            }
            if (ort[0] && da) {
                bool g = wird_komprimiert(k, q, x);
                qinfo *alt = mt_hole(&k->QuelleInfo, q);
                bool schon = sl_enthaelt(&k->SpielQuellen, q);   /* NEU 1.1: zeigt schon eine andere Kachel hierher (auch nur vermutet) -> mehrdeutig */
                if (!schon) sl_add(A, &k->SpielQuellen, q);
                qinfo *qi = a_hole(A, sizeof *qi); qi->Links = p; qi->Name = VERB(A, t, " (", x, ")"); qi->Gesperrt = g;
                qi->Jb = kern_jb_einstieg(x) || (alt && alt->Jb);
                qi->JbName = kern_jb_einstieg(x) ? qi->Name : (alt ? alt->JbName : NULL);
                if (kern_jb_einstieg(x) && !sl_enthaelt(&k->JB_QUELLEN, q)) sl_add(A, &k->JB_QUELLEN, q);
                if (schon) { if (alt) alt->Mehrfach = true; qi->Mehrfach = true; }
                mt_setze(A, &k->QuelleInfo, q, qi);
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount-Spiel", " - ShadowMount game"), strcmp(ort, "intern") == 0 ? T(" auf der internen SSD", " on the internal SSD") : ""),
                      .quelle = q, .gesperrt = g, .kachel = true);
            }
            /* da_Chris86 27.10.2026 19:38: Die Kachel (interne SSD) bleibt immer löschbar - "nur Kachel", nie die Spieldatei.
             * Gesperrt wird nur, was eine nicht erreichbare oder nicht sicher zugeordnete SPIELDATEI betrifft. */
            else if (ort[0] && kand) {                /* NEU 27.10.2026: vermutlich verschoben - Kachel: nur Kachel; vermutete Datei: gesperrt */
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spiel vermutlich verschoben nach ", " - ShadowMount: game probably moved to "), kand,
                                     T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
                for (int c = 0; c < kands.n; c++) {      /* alle Kandidaten sperren (Codex-Prüfung 14) */
                    qinfo *alt = mt_hole(&k->QuelleInfo, kands.e[c]);
                    if (kern_jb_einstieg(x) && !sl_enthaelt(&k->JB_QUELLEN, kands.e[c])) sl_add(A, &k->JB_QUELLEN, kands.e[c]);
                    if (alt) { alt->Mehrfach = true; if (kern_jb_einstieg(x)) { alt->Jb = true; alt->JbName = VERB(A, t, " (", x, ")"); } continue; }   /* schon echte Quelle einer anderen Kachel -> mehrdeutig, gesperrt */
                    sl_add(A, &k->SpielQuellen, kands.e[c]);
                    qinfo *qi = a_hole(A, sizeof *qi); qi->Name = VERB(A, t, " (", x, ")"); qi->Gesperrt = true; qi->Vermutet = true; qi->Jb = kern_jb_einstieg(x); qi->JbName = qi->Jb ? qi->Name : NULL;
                    mt_setze(A, &k->QuelleInfo, kands.e[c], qi);
                }
            }
            else if (ort[0]) {
                /* NEU 1.0.6: USB-Speicher/USB-Stick gerade nicht angesteckt -> nicht "tote Kachel", sondern Datenträger fehlt (wie bis 1.0.5 für /mnt/usb) */
                const char *wurzel = NULL;
                if (strcmp(ort, "M.2") != 0) { htreffer w = h_mt(A, q, "^(/mnt/[^/]+)/"); if (w.ok) wurzel = w.gr[1]; }
                if (wurzel && !s_existiert(k->S, wurzel))
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: ", " - ShadowMount: "), T("Datenträger mit dem Spiel nicht gefunden (", "drive with the game not found ("), q, ")", T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
                else if (gesperrt.n > 0)   /* NEU 1.0.10: nicht überall nachsehbar - nicht "tot"; die Kachel bleibt löschbar (nur Kachel), die Datei unberührt */
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spieldatei nicht gefunden, aber nicht jeder Ordner ließ sich ansehen (gesperrt: ", " - ShadowMount: game file not found, but not every folder could be checked (locked: "),
                                         sl_join(A, &gesperrt, ", "), T(") – es liegt vielleicht dort, nur die Kachel wird gelöscht", ") – it may be there, only the tile is deleted")), .kachel = true);
                else if (strcmp(ort, "M.2") == 0 && k->M2_UNKLAR)   /* M.2 nicht erkannt: Spiel nicht erreichbar - die Kachel bleibt löschbar (nur Kachel) */
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: M.2 nicht erkannt, Spiel gerade nicht erreichbar", " - ShadowMount: M.2 not detected, game not reachable right now")), .kachel = true);
                else
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spiel nicht mehr da, tote Kachel", " - ShadowMount: game gone, dead tile")), .kachel = true, .smTipp = true);
            }
            else {
                const char *wo = q[0] == 0 ? T("Speicherort unbekannt", "location unknown") : VERB(A, T("Spiel liegt auf ", "game is at "), q);
                /* NEU 27.10.2026 (Codex-Prüfung 11): Spiel auf einem Wechseldatenträger, der gerade fehlt -> Text sagt das; die Kachel bleibt löschbar (nur Kachel) */
                volatile bool q_fehlt = false;   /* NEU 1.0.10: ein gesperrter Ordner bricht die Suche nicht ab (siehe sm_neue_orte) */
                if (q[0] == '/' && h_like(q, "/mnt/*")) {
                    VERSUCHE { q_fehlt = !s_existiert(k->S, q); }
                    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); q_fehlt = false; } ENDE_VERSUCHE;
                }
                if (q_fehlt)
                    wo = VERB(A, T("Datenträger mit dem Spiel nicht gefunden (", "drive with the game not found ("), q, ")");
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: ", " - ShadowMount: "), wo, T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
            }
            if (!zwilling) kachel_merken(k, x, VERB(A, "/user/app/", x));   /* NEU 1.0.6: ShadowMount-Kachel (jeder Fall oben merkt genau einen Eintrag) */
            if (!zwilling && k->bau.n == sm_vn + 1) sm_aussenteile(k, x, t, k->bau.e[sm_vn], &m2Patches, &m2Addconts, &usbPatches, &usbAddconts);   /* NEU 1.7 (Punkt 4) */
        }
        else {
            int vn = k->bau.n;
            merke_spielteile(k, &p, 1, t, x, "/user", h_hat(&patches, x), h_hat(&addconts, x), &dlcInfos, &benutzt, zwilling);
            if (k->bau.n > vn && !zwilling && !h_hat(&patches, x) && !strstr(roh, "deeplinkUri") && sm_nur_kachel(&inhalt) && !h_hat(&addconts, x) && !kern_appdb_installation_laeuft(k, x)) {
                eintrag *sf = k->bau.e[vn]; bool daten = false;   /* Prüfung 790 P2: mit App-Daten oder Zusatzinhalten geht mehr mit als die Kachel - dann der gewöhnliche Satz */
                for (int q = 0; q < sf->PfadeBasis.n; q++) if (!strncmp(sf->PfadeBasis.e[q], "/user/download/", 15) || strstr(sf->PfadeBasis.e[q], "/user/download/")) daten = true;
                if (!daten && sf->PfadeBasis.n && !strcmp(sf->PfadeBasis.e[0], VERB(A, "/user/app/", x))) sf->NurKachel = true;
            }
        }
    }

    /* NEU 2.0 (Arbeitsplan Punkt 9 c, da_Chris86 25.12.2026: "der Jailbreak, den der User benutzt, der soll schon eindeutig erkannt werden"):
     * die Kachel "ElNino Autoloader" trägt dieselbe Kennung WKAL00001 wie der WebKit Autoloader von itsPLK - erkannt am Namen der Kachel.
     * Ohne Kachel wird kein Name geraten: auf 14.xx gibt es mehrere Jailbreaks (GBAtemp-Übersicht 25.12.2026: Kraken 14.00-14.10,
     * ElNino 14.00-14.23, CLANKER 14.40-14.42) - dann bleibt es bei "WebKit-Jailbreak (Browser)". */
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->KachelId && h_m(f->KachelId, "^(" JB_WEBKIT ")$") && ((f->Text && h_m(f->Text, "(?i)el\\s*nino")) || !strcmp(f->KachelId, "HOST00014"))) { f->JbName = "ElNino"; k->JB_ELNINO = true; }   /* NEU 2.0 (B14): HOST00014 ist ElNino */
    }
    /* NEU 2.0 (Test .24 25.12.2026 "Alles bereinigen"): Kachelbilder (appmeta/push_resource/<Kennung>) eines Spiels, von dem es
     * auf keinem Speicher mehr Spiel oder Kachel-Infos gibt - blieben bisher liegen. Ein Eintrag je Spiel, unter Sonstiges. */
    {
        sliste pr = da_ruhig(k, "/user/appmeta/push_resource") ? s_namen(k->S, "/user/appmeta/push_resource", false) : (sliste){0};
        for (int i = 0; i < pr.n; i++) {
            const char *x = pr.e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*") || h_like(x, "PSCL*") || h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;   /* Abgleich 1.9 (K2, Entscheidung Hauptsitzung 27.12.2026): nie Systemprogramme (NPXS), nie PS5 Cleanup selbst (PSCL) */
            if (da_ruhig(k, VERB(A, "/user/appmeta/", x)) || kern_appdb_installation_laeuft(k, x)) continue;
            sliste l = L1(A, VERB(A, "/user/appmeta/push_resource/", x));
            const char *t = app_titel(k, x);
            if (!t[0]) t = kern_bibliothek_name(k, x);
            if (!t[0]) t = kern_titel_liste(A, x);
            /* F-031 (Original-Konsole 14.42, 27.12.2026): ASTRO's PLAYROOM und Share Factory sind vorinstalliert - nur die Kachel, nie geladen. Ihr Bild liegt
             * genau hier; solange Sony den Titel führt (app.db), ist es nicht "Spiel nicht mehr auf der Konsole". Angeboten wird es trotzdem (da_Chris86
             * 27.12.2026 23:33: "es wird alles zum Löschen angeboten, was die Konsole findet", E-2712-24) - gelb, mit dem, was dann fehlt, und im Block
             * seiner Kachel (MitApp 1: geht mit ihr mit, einzeln wählbar). Liste nicht (ganz) lesbar: dann steht da, dass es offen ist */
            bool im_menue = mt_hat(&k->APPDB, x);
            if (im_menue || k->APPDB.n == 0 || k->APPDB_FEHLER) {
                const char *w = im_menue ? mt_hole(&k->APPDB, x) : NULL, *n = w ? strstr(w, ";n=") : NULL;
                if (n && net_laenge(n + 3) >= 1 && net_laenge(n + 3) <= 100 && !h_steuerzeichen(n + 3)) t = n + 3;
                int vn = k->bau.n;
                MERKE(k, &l, 5, VERB(A, T("Kachelbilder: ", "Tile images: "), x, " (", t[0] ? t : T("unbekannter Name", "unknown name"), ")"), 0,
                      .achtung = im_menue ? T("Die Kachel steht noch im Menü. Ohne PSN lädt die PS5 die Bilder womöglich nicht neu, die Kachel bliebe dann ohne Bild.",
                                              "The tile is still in the menu. Without PSN the PS5 may not download the images again – the tile would then have no image.")
                                          : T("Ob die Kachel noch im Menü steht, ließ sich nicht feststellen. Falls ja, bliebe sie womöglich ohne Bild.",
                                              "It could not be determined whether the tile is still in the menu. If it is, it may be left without an image."));
                if (k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1;
                continue;
            }
            if (!t[0]) t = rest_name(k, x);
            MERKE(k, &l, 5, VERB(A, T("Kachelbilder von ", "Tile images of "), t[0] ? t : x, " (", x, ")", T(" – Spiel nicht mehr auf der Konsole", " – game no longer on the console")), 0);
        }
    }
    k->SUCHE_SCHRITT = 3;
    /* ---- 2 Spielstände -------------------------------------------- */
    for (int i = 0; i < homes.n; i++) {
        const char *sds[2] = { "savedata", "savedata_prospero" };
        for (int s = 0; s < 2; s++) {
            sliste xs = s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/", sds[s]), false);
            for (int j = 0; j < xs.n; j++) {
                const char *x = xs.e[j];
                if (h_like(x, "sce_*") || h_like(x, "NPXS*")) continue;
                sliste l = L1(A, VERB(A, "/user/home/", homes.e[i], "/", sds[s], "/", x));
                /* NEU 1.0.7 (Recherche 31.10.2026, recherche_sony_ordner_B: MacheteSVG, PS5-Suite, Save-Mounter): Zu jedem Spielstand
                 * gehören Bild und Beschreibung in <savedata>_meta(/user)/<Kennung>. Sie gehen mit dem Spielstand, nie allein - bis 1.0.6
                 * blieben sie als Rest liegen. Nur was es wirklich gibt. */
                if (h_m(x, "^[A-Z]{4}\\d{5}$")) {
                    const char *m[2] = { VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_meta/user/", x), VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_meta/", x) };
                    for (int q = 0; q < 2; q++) if (s_existiert(k->S, m[q])) sl_add(A, &l, m[q]);
                    /* NEU 2.0 (Test .24 25.12.2026, "Alles bereinigen"): Sonys Notizen zum Cloud-Abgleich dieses Spielstands
                     * (<savedata>_for_cloud/sync/<Kennung>.dat, auto_sync/<Kennung>_local.dat) gehen mit ihm - bisher blieben sie liegen */
                    const char *c[2] = { VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_for_cloud/sync/", x, ".dat"),
                                         VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_for_cloud/auto_sync/", x, "_local.dat") };
                    for (int q = 0; q < 2; q++) if (da_ruhig(k, c[q])) sl_add(A, &l, c[q]);
                }
                MERKE(k, &l, 2, VERB(A, T("Spielstand ", "Saved data "), mit_name_spst(k, x)), 0);
            }
            /* NEU 2.0 (Test .24 25.12.2026): Notizen zum Cloud-Abgleich von Spielständen, die es nicht mehr gibt - ein Eintrag je Konto */
            sliste rest = {0}, ids = {0}; mtab je = mt_neu(true);   /* je: Notizen eines Titels, von dem noch etwas da ist (E-2912-07) */
            const char *un[2] = { "sync", "auto_sync" };
            for (int u = 0; u < 2; u++) {
                const char *o = VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_for_cloud/", un[u]);
                if (!da_ruhig(k, o)) continue;   /* nicht jede Konsole hat ihn (Nachbau 1.2: sonst bricht die Suche ab) */
                sliste ns = s_namen(k->S, o, false);
                for (int j = 0; j < ns.n; j++) {
                    const char *d = ns.e[j];
                    if (!h_m(d, "^[A-Z]{4}\\d{5}(_local)?\\.dat$")) continue;
                    if (da_ruhig(k, VERB(A, "/user/home/", homes.e[i], "/", sds[s], "/", a_kopie_n(A, d, 9)))) continue;
                    const char *x = a_kopie_n(A, d, 9); sliste *n = mt_hole(&je, x);
                    if (!n && titel_spur(k, x, h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x))) { n = a_hole(A, sizeof *n); mt_setze(A, &je, x, n); sl_add(A, &ids, x); }
                    sl_add(A, n ? n : &rest, VERB(A, o, "/", d));
                }
            }
            for (int j = 0; j < ids.n; j++) merke_titel_rest(k, mt_hole(&je, ids.e[j]), T("Notiz zum Cloud-Abgleich", "Cloud sync note"), ids.e[j], titel_spur(k, ids.e[j], h_hat(&apps, ids.e[j]) || h_hat(&m2Apps, ids.e[j]) || h_hat(&usbApps, ids.e[j])), NULL);
            if (rest.n > 0) MERKE(k, &rest, 5, VERB(A, T("Notizen zum Cloud-Abgleich ohne Spielstand (", "Cloud sync notes without saved data ("), zahl(A, rest.n), ")"), 0);
        }
    }

    k->SUCHE_SCHRITT = 4;
    /* ---- 4 Bilder & Videos ----------------------------------------- */
    sliste galerieReihe = {0};
    mtab gPfade = mt_neu(true), gBilder = mt_neu(true), gVideos = mt_neu(true);
    const char *arten[2] = { "photo", "video" };
    for (int a1 = 0; a1 < 2; a1++) {
        sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/", arten[a1]), false);
        for (int i = 0; i < appsg.n; i++) {
            sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/", arten[a1], "/", appsg.e[i]), false);
            for (int j = 0; j < ids.n; j++) {
                const char *id = ids.e[j];
                if (!mt_hat(&gPfade, id)) {
                    sl_add(A, &galerieReihe, id);
                    sliste *np = a_hole(A, sizeof *np); mt_setze(A, &gPfade, id, np);
                    mt_setze(A, &gBilder, id, (void *)(intptr_t)0); mt_setze(A, &gVideos, id, (void *)(intptr_t)0);
                }
                const char *pf = VERB(A, "/user/av_contents/", arten[a1], "/", appsg.e[i], "/", id);
                sl_add(A, (sliste *)mt_hole(&gPfade, id), pf);
                int n = zaehle_medien(k, pf);
                mtab *ziel = a1 == 0 ? &gBilder : &gVideos;
                mt_setze(A, ziel, id, (void *)(intptr_t)((intptr_t)mt_hole(ziel, id) + n));
            }
        }
    }
    sliste vorschauReste = {0};
    {
        /* Konsole .43 26.12.2026: thumbnails/sdr/<photo|video>/<App>/<Kennung> = Vorschaubilder der SDR-Fassungen (eine Ebene tiefer). Bis hier
         * wurde "photo" darunter als App gelesen -> der ganze Ordner thumbnails/sdr/photo/<App> stand als "Vorschaubilder ohne Aufnahme", auch
         * mit den Vorschaubildern vorhandener Aufnahmen. Jetzt gehört thumbnails/sdr/<art>/<App>/<Kennung> wie die anderen zur Kennung. */
        sliste arts0 = s_namen(k->S, "/user/av_contents/thumbnails", false), arts = {0};
        for (int a0 = 0; a0 < arts0.n; a0++) {
            if (!h_gleich(arts0.e[a0], "sdr")) { sl_add(A, &arts, arts0.e[a0]); continue; }
            sliste sa = s_namen(k->S, "/user/av_contents/thumbnails/sdr", false);
            for (int q = 0; q < sa.n; q++) {
                if (h_m(sa.e[q], "^(photo|video)$")) { sl_add(A, &arts, VERB(A, "sdr/", sa.e[q])); continue; }
                sliste sx = s_namen(k->S, VERB(A, "/user/av_contents/thumbnails/sdr/", sa.e[q]), false);   /* anderes als photo/video: wie bis hier */
                for (int j = 0; j < sx.n; j++) sl_add(A, &vorschauReste, VERB(A, "/user/av_contents/thumbnails/sdr/", sa.e[q], "/", sx.e[j]));
            }
        }
        for (int a1 = 0; a1 < arts.n; a1++) {
            sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/thumbnails/", arts.e[a1]), false);
            for (int i = 0; i < appsg.n; i++) {
                sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/thumbnails/", arts.e[a1], "/", appsg.e[i]), false);
                for (int j = 0; j < ids.n; j++) {
                    const char *pf = VERB(A, "/user/av_contents/thumbnails/", arts.e[a1], "/", appsg.e[i], "/", ids.e[j]);
                    if (mt_hat(&gPfade, ids.e[j])) sl_add(A, (sliste *)mt_hole(&gPfade, ids.e[j]), pf); else sl_add(A, &vorschauReste, pf);
                }
            }
        }
    }
    /* NEU 1.0.7 (PS5-Test 02.11.2026): /user/av_contents/sdr/<photo|video>/<App>/<Spiel> ist eine zweite Fassung der Aufnahmen - auf
     * da_Chris86s PS5 dieselben Ordner, zur selben Minute angelegt wie die Red-Dead-Aufnahmen (vermutlich die PS5-eigene SDR-Fassung von
     * HDR-Screenshots). Sie gehört zu "Aufnahmen von <Spiel>" und geht mit ihnen; gezählt werden die Originale (keine Doppelzählung).
     * Bis hier stand der ganze Ordner als "Weitere Galerie-Daten: sdr/photo - Inhalt unklar, lieber stehen lassen". */
    mtab sdrDrin = mt_neu(true);
    {
        sliste arts = s_namen(k->S, "/user/av_contents/sdr", false);
        for (int a1 = 0; a1 < arts.n; a1++) {
            if (!h_m(arts.e[a1], "^(photo|video)$")) continue;
            bool foto = h_gleich(arts.e[a1], "photo");
            sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", arts.e[a1]), false);
            for (int i = 0; i < appsg.n; i++) {
                sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", arts.e[a1], "/", appsg.e[i]), false);
                for (int j = 0; j < ids.n; j++) {
                    const char *id = ids.e[j];
                    if (!r_m(id, "^[A-Z]{4}\\d{5}$")) continue;
                    const char *pf = VERB(A, "/user/av_contents/sdr/", arts.e[a1], "/", appsg.e[i], "/", id);
                    /* Codex-Prüfung 40 (3/4): nur zusammen mit echten Original-Aufnahmen - die löscht Sony, die zweite Fassung geht danach mit.
                     * Gibt es zu dieser Kennung keine Original-Aufnahme, bleibt sie wie bisher "Weitere Galerie-Daten" (Inhalt unklar) - ohne
                     * Original wäre nicht belegt, dass das Löschen der Datei allein keine Leiche in der Mediengalerie hinterlässt. */
                    (void)foto;
                    if (!mt_hat(&gPfade, id) || (intptr_t)mt_hole(&gBilder, id) + (intptr_t)mt_hole(&gVideos, id) <= 0) continue;
                    /* Codex-Prüfung 41 (3): JEDE Aufnahme der zweiten Fassung (Unterordner, z. B. 16a) braucht ihr Original im selben
                     * Unterordner unter photo|video/<App>/<Spiel> - sonst bleibt die ganze zweite Fassung "Weitere Galerie-Daten" */
                    {
                        sliste su = s_namen(k->S, pf, false), ou = s_namen(k->S, VERB(A, "/user/av_contents/", arts.e[a1], "/", appsg.e[i], "/", id), false);
                        bool alle = su.n > 0;
                        for (int q = 0; q < su.n && alle; q++) if (!h_hat(&ou, su.e[q])) alle = false;
                        if (!alle) continue;
                    }
                    sl_add(A, (sliste *)mt_hole(&gPfade, id), pf);
                    mt_setze(A, &sdrDrin, pf, (void *)1);
                }
            }
        }
    }
    for (int i = 0; i < galerieReihe.n; i++) {
        const char *id = galerieReihe.e[i];
        sliste teile = {0};
        long b = (long)(intptr_t)mt_hole(&gBilder, id), v = (long)(intptr_t)mt_hole(&gVideos, id);
        /* 2.0 (#2859, russische Oberfläche "8 снимок экранаs"): Mehrzahl als eigener Text, nicht "s" an die Übersetzung gehängt */
        if (b > 0) sl_add(A, &teile, VERB(A, zahl(A, b), b != 1 ? T(" Screenshots", " screenshots") : T(" Screenshot", " screenshot")));
        if (v > 0) sl_add(A, &teile, VERB(A, zahl(A, v), v != 1 ? T(" Videos", " videos") : T(" Video", " video"))   /* 1.1: englisch klein mitten im Satz */);
        const char *was = teile.n > 0 ? sl_join(A, &teile, ", ") : T("leerer Ordner", "empty folder");
        sliste *gp = mt_hole(&gPfade, id);
        const char *gname = galerie_name(k, id, gp);
        if (b + v > 0 && aufnahmen_einzeln(k, id, gp, gname, &vorschauReste) > 0) continue;   /* NEU 2.0 (B5/B10): jede Aufnahme einzeln */
        MERKE(k, gp, 4, VERB(A, T("Aufnahmen von ", "Captures of "), gname, ": ", was), 0);
        if (k->MERKE_OK && teile.n == 0 && gp) { bool leer = gp->n > 0; for (int q = 0; q < gp->n && leer; q++) leer = nur_ordner_darin(k, gp->e[q], 0); ((eintrag *)k->bau.e[k->bau.n - 1])->OhneDatei = leer; }
    }
    if (vorschauReste.n > 0) MERKE(k, &vorschauReste, 4, VERB(A, T("Vorschaubilder ohne Aufnahme (", "Thumbnails without capture ("), zahl(A, vorschauReste.n), T(") – Reste", ") – leftovers")), 0);
    sliste leere = {0};
    {
        sliste ids = s_namen(k->S, "/user/av_contents/content_tmp", false);
        for (int i = 0; i < ids.n; i++) {
            const char *pf = VERB(A, "/user/av_contents/content_tmp/", ids.e[i]);
            int n = s_namen(k->S, pf, false).n;
            /* NEU 1.1 (U12): Sammel-Eintrag - ein geschützter leerer Ordner (Homebrew Launcher) fällt nur
             * selbst heraus, die übrigen Reste bleiben wählbar (sonst verschwände der ganze Eintrag) */
            if (n == 0 && kern_laufende_aufnahme(pf)) continue;      /* NEU 1.1 (U16): laufende Aufnahme der PS5 - nie anbieten */
            /* NEU 1.0.9 (da_Chris86 08.11.2026 10:10, Bild aus 1.0.8: "Leere Aufnahme-Zwischenordner (2)" mit content_tmp/PPSA01650 und
             * content_tmp/PSCL00002 unter dem Bild von Y2JB; an der PS5 nachgesehen): diesen Ordner legt die PS5 beim Start einer App selbst
             * an - beide waren an diesem Morgen beim Start von Y2JB (YouTube-App) bzw. PS5 Cleanup neu da. Leer und die App noch da
             * (installiert oder mit Kachel) = kein Rest, wie bei PlayGo und den ShadowMount-Ordnern; geht die App, nimmt das Löschen ihn
             * mit (kern_loeschen.c zwischenordner_weg). Der von PS5 Cleanup geht nur mit der Selbstentfernung (kern_loeschen.c 2b), der
             * von Systemprogrammen (NPXS) nie. */
            if (h_m(ids.e[i], "^PSCL0000[12]$")) continue;   /* Codex-Prüfung 127: der eigene auch nicht leer (kern_schutz.c sperrt ihn) */
            if (n == 0 && (h_like(ids.e[i], "NPXS*") || h_hat(&apps, ids.e[i]) || h_hat(&m2Apps, ids.e[i])
                                                   || h_hat(&usbApps, ids.e[i]) || h_hat(&appmeta, ids.e[i]) || h_hat(&sysmeta, ids.e[i]))) continue;
            if (n == 0 && k->SCHUTZ.aktiv) {          /* NEU 1.1 (S3): "leer" nur, wenn das Lesen wirklich klappt */
                volatile bool ok = false;
                VERSUCHE { dliste *pl = s_liste(k->S, pf, true); ok = pl == NULL || pl->n == 0; }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
                if (!ok) continue;
            }
            if (n == 0) { if (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, pf)) sl_add(A, &leere, pf); }
            else { sliste l = L1(A, pf); MERKE(k, &l, 4, VERB(A, T("Unfertige Aufnahme von ", "Unfinished capture of "), galerie_name(k, ids.e[i], NULL), " (", zahl(A, n), n != 1 ? T(" Dateien", " files") : T(" Datei", " file"), ")"), 0); }
        }
    }
    if (leere.n > 0) MERKE(k, &leere, 4, VERB(A, T("Leere Aufnahme-Zwischenordner (", "Empty capture temp folders ("), zahl(A, leere.n), T(") – Reste", ") – leftovers")), 0);
    /* NEU 1.0.10 (PS5-Test 13.11.2026 22:18, /user/temp/share/FAKE77031 und PPSA99000 nach der vollständigen Bereinigung): auch diesen Ordner
     * legt die PS5 je App selbst an (belegt an PSCL00002, kern_loeschen.c 2b). Leer und die App nicht mehr da = Rest; nie der eigene, nie der
     * eines Systemprogramms. Geht die App in diesem Lauf, nimmt das Löschen ihn mit (zwischenordner_weg). */
    /* NEU 1.3 (da_Chris86 22.11.2026 09:10, "wir gehen den sicheren Weg und bieten ihn unter Sonstiges an"): eine LEERE Datei direkt im
     * Kachel-Ordner /user/app mit einer Spielnummer als Namen. Sony legt dort nur Ordner an - eine leere Datei ist ein Rest, es geht nichts
     * verloren. Auf seiner PS5: KRKN00001 (PS5-Test 22.11.2026 09:07: Cooling Center legt sie beim Start an, bevor es Kraken Mount startet;
     * Kraken Mount findet sie vor und legt dann keine eigene Kachel an). Die Nummer nennen mehrere Programme (Kraken Mount, TITAN CORE,
     * Cooling Center) - darum ohne Programmnamen unter "Sonstiges", nicht geraten. Bis hier blieb sie unangetastet (Entscheidung 21.11.2026:
     * sie stand fälschlich als "unbekannter Name – Spiel" da, siehe app_dateien). Nie Sony (NPXS), nie PS5 Cleanup selbst, nie eine Datei
     * mit Inhalt (die bleibt unangetastet - was sie ist, weiß nur ihr Tool). */
    {
        sliste ad = {0};
        dliste *al = s_liste(k->S, "/user/app", true);
        for (int i = 0; al && i < al->n; i++) {
            const datei *d = &al->e[i];
            if (d->ist_ordner || d->ist_link || S_GR(k->S, VERB(A, "/user/app/", d->name), d) != 0) continue;
            if (!h_m(d->name, "^[A-Z]{4}\\d{5}$") || h_like(d->name, "NPXS*") || h_m(d->name, "^PSCL0000[12]$")) continue;
            const char *pf = VERB(A, "/user/app/", d->name);
            if (k->SCHUTZ.aktiv && !kern_selbstschutz_anbieten(k, pf)) continue;
            sl_add(A, &ad, pf);
        }
        if (ad.n == 1) MERKE(k, &ad, 5, VERB(A, T("Reste: leere Datei im Kachel-Ordner (", "Leftovers: empty file in the tile folder ("), ad.e[0] + 10, ")"), 0);
        else if (ad.n > 1) MERKE(k, &ad, 5, VERB(A, T("Reste: leere Dateien im Kachel-Ordner (", "Leftovers: empty files in the tile folder ("), zahl(A, ad.n), ")"), 0);
    }
    /* NEU 1.9 (Testkonsole .102 19.12.2026 nach "Alles bereinigen": /user/homebrew/var/cache/fontconfig blieb liegen): Homebrew-Programme
     * mit dem Präfix /user/homebrew legen dort Zwischenspeicher an (Schriften-Liste von fontconfig). Er gehört keinem einzelnen Programm und
     * kommt von selbst wieder - ein Eintrag unter Sonstiges. Nur var/cache, nie der Rest von /user/homebrew. */
    if (s_existiert(k->S, "/user/homebrew/var/cache")) {
        volatile bool voll = false;
        VERSUCHE { dliste *hc = s_liste(k->S, "/user/homebrew/var/cache", true); voll = hc && hc->n > 0; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); voll = false; } ENDE_VERSUCHE;
        if (voll && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, "/user/homebrew/var/cache"))) {
            sliste hl = L1(A, "/user/homebrew/var/cache");
            MERKE(k, &hl, 5, T("Zwischenspeicher von Homebrew-Programmen (/user/homebrew/var/cache)", "cache of homebrew programs (/user/homebrew/var/cache)"), 0);
        }
    }
    /* NEU 1.9 (Testkonsole .102 19.12.2026): Symbole der nexHEN-Toolbox im Systembereich (kern_schutz.c kern_nexhen_symbol). Die Namen h1..h5.png
     * sind allgemein - sie zählen nur, wenn das nexHEN-Logo im selben Ordner liegt. Ist nexHEN noch in Gebrauch, legt es sie beim Start neu an. */
    /* NEU 1.9: der ganze /system_ex-Teil (nexHEN-Symbole + Datums-Spur) ist nur Auskunft/Beiwerk. Lässt die PS5 /system_ex gerade nicht
     * lesen (550), darf das NIE die ganze Suche abbrechen (S3) - anders als bei echten Datenbereichen. Darum tolerant: jeder Lesefehler hier
     * wird verschluckt, nur der Nutzer-Abbruch und die Speicherbremse (beide AUSN_ABBRUCH) werfen weiter. */
    VERSUCHE {
        static const char *const NX_LOGO = "/system_ex/vsh_asset/nexHENic.png";
        static const char *const NX_START = "/system_ex/rnps/apps/NPXS40008/assets/src/modules/categoriesList/assets/texture/nexhen_sicon.png";
        sliste nl = {0};
        /* zweites Schloss: nur mit echtem Datum - Sonys Dateien dort tragen den 01.01.1980 (sys_zeit) */
        if (s_existiert(k->S, NX_LOGO) && sys_zeit(k, NX_LOGO) == 1) {
            for (int i = 1; i <= 5; i++) { const char *q = VERB(A, "/system_ex/vsh_asset/h", zahl(A, i), ".png"); if (s_existiert(k->S, q) && sys_zeit(k, q) == 1) sl_add(A, &nl, q); }
            sl_add(A, &nl, NX_LOGO);
        }
        if (s_existiert(k->S, NX_START) && sys_zeit(k, NX_START) == 1) sl_add(A, &nl, NX_START);
        if (nl.n > 0 && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, nl.e[0])))
            /* 1.9 (da_Chris86 22.12.2026, .23: "nexHEN wieder doppelt - bei Apps und bei Sonstiges"): unter Apps wie nexHENs Einstellungen (/data/nexHEN) */
            MERKE(k, &nl, 6, T("nexHEN – Symbole der Toolbox im Systembereich (/system_ex)", "nexHEN – toolbox icons in the system area (/system_ex)"), 0);
        if (s_existiert(k->S, "/system_ex")) sys_datiert_suchen(k, "/system_ex", 0);   /* nur Auskunft fürs Protokoll */
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
    {
        sliste ts = s_namen(k->S, "/user/temp/share", false), tl = {0};
        for (int i = 0; i < ts.n; i++) {
            const char *x = ts.e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_m(x, "^(PSCL0000[12]|NPXS\\d{5})$")) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x)) continue;
            const char *pf = VERB(A, "/user/temp/share/", x);
            volatile bool ok = false;
            VERSUCHE { dliste *pl = s_liste(k->S, pf, true); ok = pl != NULL && pl->n == 0; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (ok && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, pf))) sl_add(A, &tl, pf);
        }
        if (tl.n > 0) {   /* Codex-Prüfung 213: wie die leeren Einhängeordner - "Reste: " (grün, ART_REST) und nur leer (nur RMD, nie mit Inhalt) */
            MERKE(k, &tl, 5, VERB(A, T("Reste: leere Zwischenordner gelöschter Apps (", "Leftovers: empty temp folders of removed apps ("), zahl(A, tl.n), ")"), 0);
            if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
        }
    }
    {
        sliste ss = s_namen(k->S, "/user/av_contents", false);
        sliste fest = {0}; sl_add(A, &fest, "photo"); sl_add(A, &fest, "video"); sl_add(A, &fest, "thumbnails"); sl_add(A, &fest, "content_tmp");
        for (int i = 0; i < ss.n; i++) {
            const char *s = ss.e[i];
            if (h_hat(&fest, s)) continue;
            if (h_gleich(s, "sdr")) {   /* NEU 1.0.7: was nicht zu "Aufnahmen von …" gehört, einzeln wie bisher */
                sliste xs = s_namen(k->S, "/user/av_contents/sdr", false);
                for (int j = 0; j < xs.n; j++) {
                    if (!h_m(xs.e[j], "^(photo|video)$")) { sliste l = L1(A, VERB(A, "/user/av_contents/sdr/", xs.e[j])); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), "sdr/", xs.e[j]), 0); continue; }
                    sliste ag = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", xs.e[j]), false);
                    for (int g = 0; g < ag.n; g++) {
                        sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", xs.e[j], "/", ag.e[g]), false);
                        for (int q = 0; q < ids.n; q++) {
                            const char *pf = VERB(A, "/user/av_contents/sdr/", xs.e[j], "/", ag.e[g], "/", ids.e[q]);
                            if (mt_hat(&sdrDrin, pf)) continue;
                            sliste l = L1(A, pf); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), "sdr/", xs.e[j], "/", ag.e[g], "/", mit_name(k, ids.e[q])), 0);
                        }
                    }
                }
                continue;
            }
            sliste xs = s_namen(k->S, VERB(A, "/user/av_contents/", s), false);
            for (int j = 0; j < xs.n; j++) { sliste l = L1(A, VERB(A, "/user/av_contents/", s, "/", xs.e[j])); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), s, "/", mit_name(k, xs.e[j])), 0); }
        }
    }

    k->SUCHE_SCHRITT = 5;
    /* ---- 3 Trophäen ------------------------------------------------ */
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, Testkonsole .102): der Gesamtzähler sce_trop führt die PS4-Spiele des Kontos (verschlüsselt).
     * Fortschritt, Gesamtzähler und Listen der PS4-Spiele müssen zusammenpassen - einzeln gelöscht zeigt die PS5 "Laden nicht möglich", und
     * ein PS4-Spiel kann beim Start hängen. Darum gehen sie je Konto nur zusammen (kern_ps4tr_mitnehmen). Hier: wer hat Fortschritt für
     * welches PS4-Spiel - Listen-Nummer -> Konten. */
    mtab ps4tr = mt_neu(true);
    mtab ps5tr = mt_neu(true);   /* NEU 1.9 (.102 20.12.2026): Listen-Nummern, für die ein Konto Fortschritt eines PS5-Spiels hat */
    /* NEU 1.9 (16.12.2026, Test auf der .102): PS5 Cleanup kann ein PS4-Spiel selbst aus der Spiele-Liste im Gesamtzähler austragen (SITE PS4TR,
     * app/plattform_ps5.c) - dann geht der Fortschritt eines Spiels einzeln. Seit 16.12.2026 auch mit erspielten Trophäen (Test Driveclub
     * auf der .102): die Zugriffsschicht zieht sie in der Liste und in trpsummary.dat ab. Nur zusammen bleibt es, wenn die Zusammenfassung
     * (trpsummary.dat) einen unbekannten Aufbau hat.
     * NEU 2.1 (F-116; da_Chris86 1.1.2027 16:03: "ob wir diesen Trophäen-Gesamtzähler überhaupt zum Löschen anbieten sollten"): in diesen Konten (ps4einz)
     * steht der Gesamtzähler nicht mehr in der Liste. Er gehört der PS5 und ist kein Rest - Cleanup hält ihn bei jedem Löschen und Zurückholen passend zu
     * den Trophäen (SITE PS4TR-ABGLEICH). Nur wo Cleanup das nicht kann (ungeprüfte Firmware, am PC), bleibt es bei "alles zusammen". */
    mtab ps4einz = mt_neu(true);
    {
        volatile bool einz = false;
        VERSUCHE { einz = !k->PS4TR_GESPERRT && s_befehl(k->S, BEF_PS4TR_FRAGE, NULL).code == 200; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); einz = false; } ENDE_VERSUCHE;
        k->PS4TR_EINZELN = einz;
        for (int i = 0; einz && i < homes.n; i++) {
            volatile int leer = -1; const char *zs = VERB(A, "/user/home/", homes.e[i], "/trophy/data/sce_trop/trpsummary.dat");
            VERSUCHE {
                const unsigned char *dd = NULL; size_t nn = 0;
                if (s_kopf(k->S, zs, 4096, &dd, &nn)) leer = nn ? kern_trpsummary_leer(dd, nn) : 1;
                else if (!s_existiert(k->S, zs)) leer = 1;   /* F-116: gibt es sie nicht oder ist sie leer, schreibt Cleanup sie beim Ändern der Liste neu */
            } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); leer = -1; } ENDE_VERSUCHE;
            if (leer >= 0) mt_setze(A, &ps4einz, homes.e[i], (void *)1);
        }
    }
    for (int i = 0; i < homes.n; i++) {
        sliste xs = s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/trophy/data"), false);
        for (int j = 0; j < xs.n; j++) {
            if (!h_m(xs.e[j], "^NPWR")) continue;
            const char *xb = npwr_basis(k, xs.e[j]);
            if (mt_hat(&ps4einz, homes.e[i]) && !h_m(xs.e[j], "^NPWR\\d{5}_\\d{2}$")) continue;   /* F-116: eine Kopie "<Liste>_BK" steht nicht in Sonys Liste - sie braucht nichts und hält nichts fest */
            if (!mt_hat(&ps4tr, xb)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &ps4tr, xb, n); }
            sliste *ko = mt_hole(&ps4tr, xb);
            bool schon = false; for (int q = 0; q < ko->n; q++) if (!strcmp(ko->e[q], homes.e[i])) schon = true;
            if (!schon) sl_add(A, ko, a_kopie(A, homes.e[i]));
        }
    }
    for (int i = 0; i < homes.n; i++) {
        const char *u = homes.e[i];
        sliste xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy/data"), false);
        int ps4sp = 0;   /* NEU 1.9: PS4-Spiele mit Fortschritt in diesem Konto (eine Kopie "<Liste>_BK" zählt mit ihrer Liste) */
        { mtab ges = mt_neu(true); for (int j = 0; j < xs.n; j++) if (h_m(xs.e[j], "^NPWR") && !mt_hat(&ges, npwr_basis(k, xs.e[j]))) { mt_setze(A, &ges, npwr_basis(k, xs.e[j]), (void *)1); ps4sp++; } }
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            const char *t;
            bool zaehler = h_gleich(x, "sce_trop"), ps4 = h_m(x, "^NPWR"); const bool einz = mt_hat(&ps4einz, u);
            if (zaehler && einz) continue;   /* F-116 */
            if (zaehler) t = T("Trophäen-Gesamtzähler (Level, Bronze/Silber/Gold und die Liste deiner PS4-Spiele)", "Trophy totals (level, bronze/silver/gold and the list of your PS4 games)");
            else if (ps4) { const char *xb = npwr_basis(k, x);   /* NEU 1.0.8: Kopie "<Liste>_BK" */
                t = VERB(A, T("Trophäen-Fortschritt: ", "Trophy progress: "), trophaen_name(k, xb), T(" (PS4-Spiel)", " (PS4 game)"), trophaen_weg(k, xb), npwr_kopie(k, x, xb)); }
            else t = VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy/data/", x);
            sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy/data/", x));
            if (ps4 && h_m(x, "^NPWR\\d{5}_\\d{2}$")) { const char *st = VERB(A, "/user/home/", u, "/np_uds/nobackup/stats/", x); if (da_ruhig(k, st)) sl_add(A, &l, st); }   /* NEU 2.0 (B15) */
            MERKE(k, &l, 3, t, 0);
            if (k->MERKE_OK && (zaehler || ps4) && !(einz && !h_m(x, "^NPWR\\d{5}_\\d{2}$"))) {   /* NEU 1.9: gehört zu den PS4-Trophäen dieses Kontos; F-116: eine Kopie "_BK" geht für sich (bis 2.0 zog sie alle PS4-Trophäen des Kontos mit) */
                eintrag *f = k->bau.e[k->bau.n - 1];
                f->Ps4TrKonto = a_kopie(A, u);
                if (zaehler) f->Ps4TrSpiele = ps4sp;
                else if (einz) f->Ps4TrSpiel = a_kopie(A, x);   /* NEU 1.9: einzeln */
            }
            const char *xn = npwr_basis(k, x);
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, xn)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, xn);
        }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy"), false);
        for (int j = 0; j < xs.n; j++)
            if (!h_gleich(xs.e[j], "data")) { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy/", xs.e[j])); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy/", xs.e[j]), 0); }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2/nobackup/data"), false);
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            const char *xb = npwr_basis(k, x);   /* NEU 1.0.8: Kopie "<Liste>_BK" */
            const char *t = h_m(x, "^NPWR") ? VERB(A, T("Trophäen-Fortschritt: ", "Trophy progress: "), trophaen_name(k, xb), trophaen_weg(k, xb), npwr_kopie(k, x, xb))
                                             : VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/nobackup/data/", x);
            sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/nobackup/data/", x));
            /* NEU 2.0 (B15, Test .24 25.12.2026 "Alles bereinigen"): Sonys Statistik zu dieser Trophäen-Liste
             * (np_uds/nobackup/stats/<Liste>) geht mit dem Fortschritt - bisher blieb sie liegen */
            if (h_m(x, "^NPWR\\d{5}_\\d{2}$")) { const char *st = VERB(A, "/user/home/", u, "/np_uds/nobackup/stats/", x); if (da_ruhig(k, st)) sl_add(A, &l, st); }
            MERKE(k, &l, 3, t, 0);
            if (h_m(x, "^NPWR") && !mt_hat(&ps5tr, xb)) mt_setze(A, &ps5tr, xb, (void *)1);
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, xb)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, xb);
        }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2"), false);
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            if (h_gleich(x, "nobackup")) {
                sliste ys = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2/nobackup"), false);
                for (int y = 0; y < ys.n; y++)
                    if (!h_gleich(ys.e[y], "data")) { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/nobackup/", ys.e[y])); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/nobackup/", ys.e[y]), 0); }
            }
            else { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/", x)); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/", x), 0); }
        }
        /* NEU 2.0 (O2, Test .24 25.12.2026): Sonys Statistik zu einer Trophäen-Liste, deren Fortschritt es in diesem Konto nicht mehr gibt
         * (np_uds/nobackup/stats/<Liste>) - sonst bliebe sie für immer liegen. Ein Eintrag je Konto, unter Sonstiges. */
        {
            const char *so = VERB(A, "/user/home/", u, "/np_uds/nobackup/stats");
            sliste ss = da_ruhig(k, so) ? s_namen(k->S, so, false) : (sliste){0};
            sliste rest = {0};
            for (int j = 0; j < ss.n; j++) {
                const char *x = ss.e[j];
                if (!h_m(x, "^NPWR[0-9]{5}_[0-9]{2}$")) continue;
                if (mt_hat(&k->NPWR_KACHEL, x)) continue;   /* F-064 (.23 30.12.2026): das Spiel ist noch da und könnte seine Zähler brauchen - kein Rest */
                if (da_ruhig(k, VERB(A, "/user/home/", u, "/trophy2/nobackup/data/", x)) || da_ruhig(k, VERB(A, "/user/home/", u, "/trophy/data/", x))) continue;
                sl_add(A, &rest, VERB(A, so, "/", x));
            }
            if (rest.n > 0) MERKE(k, &rest, 5, VERB(A, T("Trophäen-Statistik ohne Fortschritt (", "Trophy statistics without progress ("), zahl(A, rest.n), ")"), 0);
        }
    }
    mtab pakete = mt_neu(true);
    {
        const char *os[3] = { "/user/trophy2/nobackup/conf", "/user/trophy/conf", "/user/np_uds/nobackup/conf" };
        for (int o = 0; o < 3; o++) {
            sliste xs = s_namen(k->S, os[o], false);
            for (int j = 0; j < xs.n; j++) {
                const char *x = xs.e[j];
                if (!h_m(x, "^NPWR\\d{5}_\\d{2}$")) continue;
                if (!mt_hat(&pakete, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &pakete, x, n); }
                sl_add(A, (sliste *)mt_hole(&pakete, x), VERB(A, os[o], "/", x));
            }
        }
    }
    {
        sliste schl = {0}; for (int i = 0; i < pakete.n; i++) sl_add(A, &schl, pakete.e[i].k);
        if (schl.n > 1) qsort(schl.e, (size_t)schl.n, sizeof(char *), vergleich_ci_kultur);
        for (int i = 0; i < schl.n; i++) {
            const char *kk = schl.e[i];
            sliste *pk = mt_hole(&pakete, kk);
            if (mt_hat(&k->NPWR_NAMEN, kk)) {
                MERKE(k, pk, 3, VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel noch da, nur mit dem Spiel löschen (Namen/Bilder, nicht dein Fortschritt)", " - game still installed, delete only with the game (names/images, not your progress)")), .quelle = "", .gesperrt = false);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->Paket = true;
            }
            else { MERKE(k, pk, 3, VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel nicht mehr da, kann weg (Namen/Bilder, nicht dein Fortschritt)", " - game removed, can go (names/images, not your progress)")), 0); }
            if (k->MERKE_OK && (mt_hat(&ps5tr, kk) || mt_hat(&ps4tr, kk))) ((eintrag *)k->bau.e[k->bau.n - 1])->TrFortschritt = true;
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, kk)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, kk);   /* NEU 1.0.7 (02.11.2026) */
            /* NEU 1.9 (.102 20.12.2026): Fortschritt von PS5-Spielen ohne ihre Liste -> "Laden nicht möglich" für ALLE Trophäen, mit der Liste
             * lädt es sofort wieder. Die Liste geht nur mit dem ganzen Fortschritt dafür (kern_auswahl ps4tr_mit); Listen installierter Spiele
             * (Paket) seit 20.12. abends ebenso; "Alles bereinigen" nimmt sie wie bisher nur, wenn kein Spiel bleibt (kern_komplett_pakete). */
            if (k->MERKE_OK && mt_hat(&ps5tr, kk) && h_hat(pk, VERB(A, "/user/trophy2/nobackup/conf/", kk))) {
                eintrag *f = k->bau.e[k->bau.n - 1];
                if (!f->Gesperrt) {   /* 1.9 (20.12.2026 abends): auch die Liste eines installierten Spiels (Paket) - allein weg, zeigt die PS5 ebenso gar keine Trophäen mehr */
                    f->Ps5TrListe = a_kopie(A, kk); f->Gesperrt = true;
                    if (f->Paket) f->Text = f->TextBasis = VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel noch da, geht nur mit deinem Fortschritt (Namen/Bilder)", " - game still installed, goes only with your progress (names/images)"));
                    else f->Text = f->TextBasis = VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel nicht mehr da, geht nur mit deinem Fortschritt (Namen/Bilder)", " - game removed, goes only with your progress (names/images)"));
                    f->SperrGrund = T("Gehört zu deinem Trophäen-Fortschritt – geht mit, wenn du den Fortschritt dieses Spiels löschst. Allein gelöscht kann die PS5 gar keine Trophäen mehr anzeigen.",
                                      "Belongs to your trophy progress – goes with it when you delete this game's progress. Deleted on its own, the PS5 can no longer show any trophies.");
                }
            }
            /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, Test T4): die Liste eines PS4-Spiels, für das ein Konto Fortschritt hat, allein gelöscht -
             * die Trophäen-Übersicht lädt nicht mehr, bis das Spiel wieder gestartet wird (ohne das Spiel nie mehr). Gesperrt; sie geht mit, wenn
             * die PS4-Trophäen aller Konten mit Fortschritt dafür ganz weggehen (kern_ps4tr_mitnehmen). */
            if (k->MERKE_OK && mt_hat(&ps4tr, kk) && h_hat(pk, VERB(A, "/user/trophy/conf/", kk))) {
                eintrag *f = k->bau.e[k->bau.n - 1];
                const sliste *wer = mt_hole(&ps4tr, kk);
                f->Ps4TrListe = true; f->Gesperrt = true;
                f->Ps4TrKonten = sl_kopie(A, wer);
                bool alle_einz = true; for (int q = 0; q < wer->n; q++) if (!mt_hat(&ps4einz, wer->e[q])) alle_einz = false;
                if (alle_einz)   /* NEU 1.9 (16.12.2026): Fortschritt geht einzeln - die Liste geht mit ihm */
                    f->SperrGrund = wer->n == 1 ? T("Gehört zu den PS4-Trophäen dieses Spiels – geht mit, wenn du den Trophäen-Fortschritt des Spiels löschst. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                                   "Belongs to this game's PS4 trophies – goes with it when you delete the game's trophy progress. Deleted on its own, the PS5 can no longer show the trophies.")
                                               : T("Mehrere Konten haben Fortschritt für dieses PS4-Spiel – die Liste geht mit, wenn der Fortschritt aller dieser Konten für das Spiel weggeht. Allein gelöscht kann die PS5 ihre Trophäen nicht mehr anzeigen.",
                                                   "Several accounts have progress for this PS4 game – the list goes when the progress of all these accounts for the game goes. Deleted on its own, the PS5 can no longer show their trophies.");
                else f->SperrGrund = wer->n == 1 ? T("Gehört zu deinen PS4-Trophäen – geht nur zusammen mit dem Fortschritt aller PS4-Spiele und dem Trophäen-Gesamtzähler dieses Kontos. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                           "Belongs to your PS4 trophies – goes only together with the progress of all PS4 games and the trophy totals of this account. Deleted on its own, the PS5 can no longer show the trophies.")
                                       : T("Mehrere Konten haben Fortschritt für dieses PS4-Spiel – die Liste geht nur mit, wenn die PS4-Trophäen aller dieser Konten weggehen. Allein gelöscht kann die PS5 ihre Trophäen nicht mehr anzeigen.",
                                           "Several accounts have progress for this PS4 game – the list goes only when the PS4 trophies of all these accounts go. Deleted on its own, the PS5 can no longer show their trophies.");
                /* NEU 1.9 (Konsolentest 16.12.2026, Driveclub): die Liste eines noch installierten Spiels geht beim Löschen des Fortschritts NICHT
                 * mit (ps4tr_mit: Paket-Listen nur in der vollständigen Bereinigung, wenn kein Spiel bleibt) - die PS5 braucht sie für das Spiel.
                 * Der Hinweis oben ("geht mit ...") stimmte dafür nicht. */
                if (f->Paket)
                    f->SperrGrund = T("Gehört zu den PS4-Trophäen dieses Spiels und bleibt, solange das Spiel installiert ist – die PS5 braucht sie dafür. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                      "Belongs to this game's PS4 trophies and stays while the game is installed – the PS5 needs it for the game. Deleted on its own, the PS5 can no longer show the trophies.");
            }
        }
    }

    k->SUCHE_SCHRITT = 6;
    /* ---- 5 Downloads, Zusatzinhalte & Reste ------------------------- */
    {
        /* NEU 1.0.6/1.1 (27.10.2026): /user/download/<ID>/download0.dat ist der dauerhafte App-Datenspeicher (/download0)
         * einer App (UFS2-Abbild, Größe aus downloadDataSize) - kein Download-Rest. Er wird NIE allein wegen seines
         * Speicherorts angeboten: nur wenn zu der Kennung keine Installation und keine Registrierung mehr zu finden ist
         * (interne SSD, M.2, USB-Erweiterung, /system_ex, Kachel-Infos, externe Kachel-Infos). Die Daten einer installierten
         * App gehen mit der App (merke_spielteile). Ist die M.2 nicht (richtig) erkannt: gesperrt.
         * Jailbreak-Einstiege (YouTube/Y2JB, Netflix): nur einzeln, die vollständige Bereinigung fragt (Anforderungen 27.10.2026).
         * Gleich wie Windows 1.0.6 (Quellcode/Suche.cs) - unabhängig vom Selbstschutz. */
        const sliste dlUsb = usbApps;   /* 2.1 (Prüfung 812): dieselbe Liste wie überall - bis dahin neu gelesen, samt den leeren Ordnern deinstallierter Spiele (F-120) */
        /* NEU 1.6 (Rückmeldung #234, 1.3 FW 13.60: "Ordner /system_ex/app konnte nicht vollständig gelesen werden" - das ganze Nachschauen
         * brach dreimal ab): ist /system_ex/app nicht lesbar, gilt jede Kennung als "dort vielleicht noch eingehängt" - ihre Daten werden
         * dann nicht als Reste angeboten (vorsichtig), aber das Nachschauen läuft weiter. */
        sliste dlSysEx = {0}; volatile bool sysex_unklar = false;
        VERSUCHE { dlSysEx = s_namen(k->S, "/system_ex/app", true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sysex_unklar = true; } ENDE_VERSUCHE;
        sliste dlExtern = s_namen(k->S, SYS_META "/external", true);
        sliste xs = s_namen(k->S, "/user/download", false);
        for (int i = 0; i < xs.n; i++) {
            const char *x = xs.e[i];
            if (h_like(x, "NPXS*")) continue;
            if (!h_m(x, "^[A-Z]{4}\\d{5}$")) continue;   /* NEU 1.0.6: nur Ordner mit Spielnummer (wie Kachel-Reste) */
            if (sysex_unklar || h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&dlUsb, x) || h_hat(&dlSysEx, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || h_hat(&dlExtern, x)) continue;   /* App noch da - ihre Daten werden gebraucht */
            sliste l = L1(A, VERB(A, "/user/download/", x));
            /* NEU 1.0.7 (PS5-Test 02.11.2026, GTA V): ein installiertes Spiel nennt diese Kennung als dasselbe Spiel (Zusatzinhalt-
             * Kennung) - seine Daten können gebraucht werden, wie bei der App selbst: nicht als Rest anbieten (Codex-Prüfung 42 (1)) */
            if (verk_belegt(k, x)) continue;
            /* NEU 2.1 (Nebenbefund .23 31.12.2026): gleich nach dem Zurückholen liegt der Programmordner wieder da, nur die Kachel legt ShadowMount+ erst nach dem
             * Neustart an - "nicht mehr auf der Konsole" stimmt dann nicht */
            const char *xn = mit_name(k, x);
            if (spiel_ordner(k, VERB(A, "/user/data/homebrew/", x))) xn = ersetze_alle(k, xn, T(", nicht mehr auf der Konsole", ", no longer on the console"), "");
            const char *dt = kern_jb_einstieg(x) ? VERB(A, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: "), xn)
                                                 : VERB(A, T("App-Daten ohne installierte App: ", "App data without installed app: "), xn);
            /* da_Chris86 27.10.2026 21:39: keine pauschale Sperre bei fehlender/nicht lesbarer M.2 oder USB-Erweiterung */
            MERKE(k, &l, 5, dt, 0);
        }
        /* NEU 1.0.10 (da_Chris86 12.11.2026, Durchsicht seiner ganzen PS5 per FTP): auch außerhalb der festen Zonen legen Sony und Tools Daten je
         * App ab - immer unter der Kennung der App: der Web-Zwischenspeicher einer App (/system_data/httpcache/nobackup/<Kennung>, Sony) und die
         * Verwaltung von ps4mount (/system_data/ps4mount/{app,patch,stage}/<Kennung>: Verknüpfung auf die PKG, Ladezustand, Kachelbilder). Ein
         * Eintrag je Kennung. Ist die App da, steht er unter ihrer Kachel (kachel_bloecke, besitzer_teil = Kennung) und geht mit ihr; sonst ist
         * er ein Rest (bei da_Chris86: 7 Zwischenspeicher gelöschter Apps, ps4mount-Rest von CUSA02356). Nie NPXS. */
        {
            /* NEU 1.9 (Testkonsole .102 19.12.2026 nach "Alles bereinigen": /system_data/krakenmount/app/<Kennung> blieb liegen): Kraken Mount
             * führt seine PS4-Spiele dort wie ps4mount (app.json, app.pkg-Verweis, app.pbm, app.xml) */
            static const char *const ORTE[] = { "/system_data/httpcache/nobackup", "/system_data/ps4mount/app", "/system_data/ps4mount/patch", "/system_data/ps4mount/stage",
                                                "/system_data/ps4mount/addcont", "/system_data/krakenmount/app" };
            mtab je = mt_neu(true); sliste ids = {0};
            for (int o = 0; o < 6; o++) {
                sliste ys = s_namen(k->S, ORTE[o], false);
                for (int j = 0; j < ys.n; j++) {
                    const char *x = ys.e[j];
                    if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
                    if (!mt_hat(&je, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, x, n); sl_add(A, &ids, x); }
                    sl_add(A, (sliste *)mt_hole(&je, x), VERB(A, ORTE[o], "/", x));
                }
            }
            /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 15:59, DRIVECLUB über den PS4Mount des Cooling Centers gelöscht: /user/data/ps4mount/CUSA00003.src
             * blieb liegen; "es soll alles weg, was mit irgendeinem Spiel oder App zu tun hat"): ps4mount führt je Spiel auch Dateien in seinem
             * Datenordner (Quellcode gasb07/ps4mount src/main.c, STATE_DIR): <Kennung>.src/.dlcoff/.upd und je Zusatzinhalt
             * <Inhalts-ID>.accopy/.acpg/.acpend/.removed; dazu /system_data/ps4mount/addcont/<Kennung> (HOLD_DIR). Sie gehören zu den ps4mount-Daten
             * dieser Kennung und gehen mit dem Spiel; ohne Spiel sind sie ein Rest. Nur echte Dateien mit genau diesem Namensaufbau. */
            {
                dliste *volatile pd = NULL;
                VERSUCHE { pd = s_liste(k->S, "/user/data/ps4mount", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); pd = NULL; } ENDE_VERSUCHE;
                for (int j = 0; pd && j < pd->n; j++) {
                    if (pd->e[j].ist_ordner || pd->e[j].ist_link) continue;
                    htreffer m = h_mt(A, pd->e[j].name, "(?-i)^(?:([A-Z]{4}\\d{5})\\.(?:src|dlcoff|upd)|[A-Z]{2}\\d{4}-([A-Z]{4}\\d{5})_\\d{2}-[A-Z0-9]{16}\\.(?:accopy|acpg|acpend|removed))$");
                    if (!m.ok) continue;
                    const char *x = m.gr[1] && m.gr[1][0] ? m.gr[1] : m.gr[2];
                    if (!x || !x[0] || h_like(x, "NPXS*")) continue;
                    if (!mt_hat(&je, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, x, n); sl_add(A, &ids, x); }
                    sl_add(A, (sliste *)mt_hole(&je, x), VERB(A, "/user/data/ps4mount/", pd->e[j].name));
                }
            }
            for (int j = 0; j < ids.n; j++) {
                const char *x = ids.e[j];
                sliste *l = mt_hole(&je, x), web = {0}, pm = {0}, km = {0};
                /* da_Chris86 12.11.2026 06:48 (Liste auf der PS5): Zwischenspeicher und ps4mount-Daten getrennt - der Zwischenspeicher kommt von
                 * selbst wieder ("nichts geht verloren", kern_art.c), die ps4mount-Daten einer installierten App nicht */
                for (int q = 0; q < l->n; q++) sl_add(A, strstr(l->e[q], "/httpcache/") ? &web : strstr(l->e[q], "/krakenmount/") ? &km : &pm, l->e[q]);
                bool da = sysex_unklar || h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&dlUsb, x) || h_hat(&dlSysEx, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x)
                       || h_hat(&dlExtern, x) || verk_belegt(k, x)
                       || !strcmp(x, "PSCL00002");   /* NEU 1.9 (19.12.2026): die Oberfläche von PS5 Cleanup selbst - läuft gerade, ist also da */
                const char *wo = da ? ": " : T(" einer nicht mehr installierten App: ", " of an app that is no longer installed: ");
                if (web.n) { int vn = k->bau.n; MERKE(k, &web, 5, VERB(A, T("Web-Zwischenspeicher", "web cache"), wo, mit_name(k, x)), 0); if (da && k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1; }
                /* NEU 1.3 (da_Chris86 22.11.2026 09:49/09:51: "das vom PS4 Mount ist doch eindeutig - das kann ruhig da rein, wo es zugeordnet war"):
                 * ps4mount-Daten einer nicht mehr installierten App stehen unter Apps bei "ps4mount" (wie die Reste anderer Programme), nicht
                 * unter Sonstiges; die einer installierten App gehen weiter mit ihrem Spiel (MitApp) */
                if (pm.n && da) { int vn = k->bau.n; MERKE(k, &pm, 5, VERB(A, T("ps4mount-Daten", "ps4mount data"), wo, mit_name(k, x)), 0); if (k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 2; }
                else if (pm.n) MERKE(k, &pm, 6, VERB(A, T("ps4mount – Daten einer nicht mehr installierten App: ", "ps4mount – data of an app that is no longer installed: "), mit_name(k, x)), 0);
                if (km.n && da) { int vn = k->bau.n; MERKE(k, &km, 5, VERB(A, T("Kraken-Mount-Daten", "Kraken Mount data"), wo, mit_name(k, x)), 0); if (k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 2; }
                else if (km.n) MERKE(k, &km, 6, VERB(A, T("Kraken Mount – Daten einer nicht mehr installierten App: ", "Kraken Mount – data of an app that is no longer installed: "), mit_name(k, x)), 0);
            }
        }
        /* NEU 1.0.10 (PS5-Test da_Chris86 13.11.2026 22:16, "/system_data - da sind noch Reste"): ist ps4mount nicht mehr da (keine Kachel
         * PMNT00001, kein /user/data/ps4mount), bleibt sein leeres Gerüst /system_data/ps4mount/{app,patch,stage} zurück. Nur wenn dort
         * nichts anderes liegt und alle drei leer sind: ein Eintrag, gelöscht nur leer (nur RMD), erst die Unterordner, dann der Ordner. */
        /* Codex-Prüfung 214: "nicht mehr da" wie bei den ps4mount-Daten je App - auch keine Kachel bei Sony, keine Infos, kein Download */
        static const char PM[] = "PMNT00001";
        if (!sysex_unklar && !h_hat(&apps, PM) && !h_hat(&m2Apps, PM) && !h_hat(&dlUsb, PM) && !h_hat(&dlSysEx, PM) && !h_hat(&appmeta, PM)
            && !h_hat(&sysmeta, PM) && !h_hat(&dlExtern, PM) && !verk_belegt(k, PM) && !s_existiert(k->S, "/user/data/ps4mount")) {
            dliste *g = s_liste(k->S, "/system_data/ps4mount", false);
            sliste l = {0}; bool nur = g != NULL;
            for (int i = 0; nur && i < g->n; i++) {
                const char *p = VERB(A, "/system_data/ps4mount/", g->e[i].name);
                if (!g->e[i].ist_ordner || g->e[i].ist_link || !h_m(g->e[i].name, "^(app|patch|stage|addcont)$")) { nur = false; break; }
                dliste *in = s_liste(k->S, p, false);
                if (!in || in->n > 0) { nur = false; break; }
                sl_add(A, &l, p);
            }
            if (nur) {
                sl_add(A, &l, "/system_data/ps4mount");
                /* GEÄNDERT 1.3 (da_Chris86 22.11.2026 09:49/09:51): eindeutig von ps4mount - unter Apps bei "ps4mount", nicht unter Sonstiges */
                MERKE(k, &l, 6, VERB(A, T("ps4mount – leere Ordner (", "ps4mount – empty folders ("), zahl(A, l.n), ")"), 0);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
            }
        }
        /* NEU 1.0.10 (da_Chris86 11.11.2026, TabShifter): Sicherungen von Sonys App-Datenbank, die ein Tool neben das Original legt
         * (/system_data/priv/mms/app.db.tabshifter.bak) - Sony liest sie nie, sie gehören dem Tool im Namen (besitzer_teil = Name) und stehen
         * unter seiner Kachel; ist es nicht (mehr) da, sind sie ein Rest. Nur genau "app.db.<Name>.bak"/"appinfo.db.<Name>.bak" - Sonys eigene
         * Dateien (app.db, app.bckdb, addcont_backup.db ...) und ein namenloses "app.db.bak" (Herkunft unklar) nie. */
        {
            sliste ys = s_namen(k->S, "/system_data/priv/mms", false);
            mtab je = mt_neu(true); sliste namen = {0};
            for (int j = 0; j < ys.n; j++) {
                htreffer m = h_mt(A, ys.e[j], "^(?:app|appinfo)\\.db\\.([A-Za-z0-9_-]+)\\.bak$");
                if (!m.ok || h_gleich(m.gr[1], "bak")) continue;
                const char *nk = m.gr[1];   /* mt_neu(true): Groß/klein egal */
                if (!mt_hat(&je, nk)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, nk, n); sl_add(A, &namen, m.gr[1]); }
                sl_add(A, (sliste *)mt_hole(&je, nk), VERB(A, "/system_data/priv/mms/", ys.e[j]));
            }
            for (int j = 0; j < namen.n; j++)
                MERKE(k, (sliste *)mt_hole(&je, namen.e[j]), 5, VERB(A, T("Sicherung von Sonys App-Datenbank, angelegt von ", "Backup of Sony's app database, made by "), namen.e[j]), 0);
        }
    }
    for (int i = 0; i < patches.n; i++) { const char *x = patches.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/patch/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/patch/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Update ohne Spiel: ", "Update without game: "), mit_name(k, x)), 0); } }
    for (int i = 0; i < addconts.n; i++) { const char *x = addconts.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/addcont/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt: ", "Add-on: "), mit_name(k, x)), 0); } }
    {
        sliste xs = s_namen(k->S, "/user/appmeta/external/addcont", false);
        for (int i = 0; i < xs.n; i++) if (!mt_hat(&benutzt, VERB(A, "/user/appmeta/external/addcont/", xs.e[i])) && !h_like(xs.e[i], "NPXS*") && h_m(xs.e[i], "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/appmeta/external/addcont/", xs.e[i]));   /* benutzt: NEU 1.5 (Muxi) */ if (!verk_belegt(k, xs.e[i])) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt-Infos: ", "Add-on info: "), mit_name(k, xs.e[i])), 0); }
        xs = s_namen(k->S, "/user", false);
        for (int i = 0; i < xs.n; i++) if (h_like(xs.e[i], "_zu_loeschen_*")) { sliste l = L1(A, VERB(A, "/user/", xs.e[i])); MERKE(k, &l, 5, VERB(A, T("Rest einer früheren Aufräumaktion: ", "Leftover from an earlier cleanup: "), "/user/", xs.e[i]), 0); }
    }
    k->SUCHE_SCHRITT = 7; k->SUCHE_ORT = ORT_M2;
    /* ---- M.2 und USB-Speicher (bis 1.0.5: eigener Bereich 7 "Inhalt der M.2-SSD") ------------------------------
     * NEU 1.0.6 (da_Chris86 28.10.2026): Spiele -> Bereich 1, Updates/Zusatzinhalte ohne Spiel und übrige Dateien -> Bereich 5,
     * ELF-Dateien -> Bereich 6, jeweils mit Ort vorne. Der USB-Speicher (erweiterter Speicher) wird genauso behandelt wie die M.2. */
    {
        dliste *usbListe = NULL;
        if (k->USB_SPEICHER) usbListe = s_liste(k->S, USB_ERW, true);
        const char *wurzel[2] = { M2, USB_ERW };
        bool da[2] = { k->m2Da, k->USB_SPEICHER && usbListe != NULL };
        dliste *liste[2] = { m2Liste, usbListe };
        sliste *eApps[2] = { &m2Apps, &usbApps }, *ePatches[2] = { &m2Patches, &usbPatches }, *eAddconts[2] = { &m2Addconts, &usbAddconts };
        for (int w = 0; w < 2; w++) {
            if (!da[w]) continue;
            const char *b = wurzel[w], *bu = VERB(A, b, "/user");
            for (int i = 0; i < liste[w]->n; i++)
                if (h_like(liste[w]->e[i].name, "_zu_loeschen_*")) { sliste l = L1(A, VERB(A, b, "/", liste[w]->e[i].name)); MERKE(k, &l, 5, VERB(A, T("Rest einer früheren Aufräumaktion: ", "Leftover from an earlier cleanup: "), b, "/", liste[w]->e[i].name), 0); }
            for (int i = 0; i < leereOrte[w + 1].n; i++) merke_leeren_spielordner(k, b, leereOrte[w + 1].e[i], ePatches[w], eAddconts[w], &dlcInfos, &benutzt);   /* 2.1 (F-120) */
            for (int i = 0; i < eApps[w]->n; i++) {
                const char *x = eApps[w]->e[i];
                if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
                const char *t = app_titel(k, x);
                if (t[0] == 0) t = titel_sonst(k, x);
                sliste p = L1(A, VERB(A, bu, "/app/", x));
                /* eine weitere SICHTBARE Kopie (intern, M.2, USB) braucht dieselbe Kachel - dann bleiben die Kachel-Infos */
                bool zwilling = h_hat(&apps, x) || h_hat(eApps[1 - w], x);
                if (!zwilling) {
                    if (h_hat(&appmeta, x)) { sl_add(A, &p, VERB(A, "/user/appmeta/", x)); mt_setze(A, &benutzt, VERB(A, "/user/appmeta/", x), (void *)1); }
                    p = mit_kachel(k, &p, x, &sysmeta);
                }
                merke_spielteile(k, &p, 1, t, x, bu, h_hat(ePatches[w], x), h_hat(eAddconts[w], x), &dlcInfos, &benutzt, zwilling);
            }
            for (int i = 0; i < ePatches[w]->n; i++) { const char *x = ePatches[w]->e[i]; if (!mt_hat(&benutzt, VERB(A, bu, "/patch/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, bu, "/patch/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Update ohne Spiel: ", "Update without game: "), mit_name(k, x)), 0); } }
            for (int i = 0; i < eAddconts[w]->n; i++) { const char *x = eAddconts[w]->e[i]; if (!mt_hat(&benutzt, VERB(A, bu, "/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, bu, "/addcont/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalte ohne Spiel: ", "Add-ons without game: "), mit_name(k, x)), 0); } }
            for (int i = 0; i < liste[w]->n; i++) {
                const char *x = liste[w]->e[i].name;
                if (h_gleich(x, "lost+found") || h_gleich(x, "system_data") || h_gleich(x, "user") || h_like(x, "_zu_loeschen_*")) continue;
                /* NEU 1.9 (.102 20.12.2026, SanDisk als erweiterter Speicher formatiert): media_event_listener/stamps legt die PS5 selbst
                 * neben user und system_data an - Sonys Datei, wie diese nie angeboten */
                if (h_gleich(x, "media_event_listener")) continue;
                merke_ext_ordner(k, b, &liste[w]->e[i]);
            }
        }
    }
    k->SUCHE_SCHRITT = 8; k->SUCHE_ORT = ORT_USB_LAUFWERK;
    /* ---- normale USB-Sticks (NEU 1.0.6, da_Chris86 28.10.2026): anzeigen, nur einzeln löschbar ---------------------
     * Nur die oberste Ebene (Ordner als Ganzes); Ordner mit ShadowMount-Spielen oder PS5 Cleanup werden aufgeklappt.
     * Nie in der vollständigen Bereinigung und nie über "ganzen Bereich wählen". */
    k->STICK_DA = false;
    for (int u = 0; u < 8; u++) {
        const char *b = a_fmt(A, "/mnt/usb%d", u);
        dliste *l = NULL;
        VERSUCHE { l = s_liste(k->S, b, false); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        if (!l) continue;
        /* 1.4 (da_Chris86 25.11.2026: Rückmeldung "USB-Laufwerk ja" ohne Stick): die PS5 hat /mnt/usb0 bis usb7 immer - leer, auch ohne
         * Stick. Ein Stick zählt nur, wenn darin etwas liegt (auch nur ein Verwaltungsordner von Windows/macOS) */
        if (l->n > 0) k->STICK_DA = true;
        /* Verwaltungsordner von Windows/macOS auf dem Stick nicht anbieten (FOUND.000 schon - usb_kopie_markieren) */
        int nn = 0; datei *ee = a_hole(A, sizeof(datei) * (size_t)(l->n > 0 ? l->n : 1));
        for (int i = 0; i < l->n; i++) if (!h_m(l->e[i].name, "(?i)^(System Volume Information|\\$RECYCLE\\.BIN|\\.Trashes|\\.Spotlight-V100|\\.fseventsd)$")) ee[nn++] = l->e[i];
        /* NEU 1.0.6 (Codex-Prüfung 27): ein Lesefehler auf dem Stick bricht nicht die ganze Suche ab - dieser Stick
         * wird dann gar nicht angezeigt (nichts davon angeboten), die übrige Suche läuft weiter. */
        k->MERKE_STICK = true;
        int vorher = k->bau.n;
        volatile bool kaputt = false;
        VERSUCHE { for (int i = 0; i < nn; i++) { int vor = k->bau.n; merke_ordner(k, b, &ee[i], 1, ext_kat(ee[i].name), ""); usb_kopie_markieren(k, b, &ee[i], vor); } }
        FANGE { k->MERKE_STICK = false; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); kaputt = true; } ENDE_VERSUCHE;
        k->MERKE_STICK = false;
        if (kaputt) k->bau.n = vorher;
    }
    for (int i = 0; i < appmeta.n; i++) {
        const char *x = appmeta.e[i];
        if (h_gleich(x, "external") || h_gleich(x, "addcont") || h_like(x, "NPXS*")) continue;
        /* NEU 1.0.6 (Protokoll eines Nutzers 28.10.2026, FW 13.60): nur Ordner mit Spielnummer (z. B. CUSA06014) - Sony-Ordner
         * wie "push_resource" sind kein Spiel (1.0.5 bot sie an, der Sicherheitsstopp verhinderte das Löschen) */
        if (!h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
        if (h_hat(&apps, x) || mt_hat(&benutzt, VERB(A, "/user/appmeta/", x)) || h_hat(&usbApps, x)) continue;
        if (kern_appdb_installation_laeuft(k, x)) continue;   /* NEU 2.0 (Test .102 24.12.2026, GTA VI): Kachel einer laufenden Installation */
        const char *t = app_titel(k, x);
        const char *roh = k->APP_ROH;
        if (t[0] == 0) t = T("entferntes Spiel", "removed game");
        sliste l = L1(A, VERB(A, "/user/appmeta/", x));
        sliste mk = mit_kachel(k, &l, x, &sysmeta);
        /* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86: "bei Spectrum Library wird gar nichts zum Löschen angeboten"): eine Kachel ohne
         * App-Ordner, deren Beschreibung auf ein Programm auf der Konsole verlinkt (deeplinkUri http://127.0.0.1 bzw. localhost - wie
         * die Tool-Kacheln oben), ist kein Rest, sondern die Kachel eines Tools: Sony führt sie in app.db (da_Chris86s PS5: SLIB00001
         * "Spectrum Library", /user/appmeta/SLIB00001), das Programm (ELF) legt sie bei jedem Start wieder an. Sie steht darum als
         * "Spectrum Library – Kachel" unter Apps, Einstellungen und ELF darunter. Gelöscht wird wie bisher (über Sony austragen). */
        if (h_m(roh, "\"deeplinkUri\"\\s*:\\s*\"https?://(127\\.0\\.0\\.1|localhost)"))
            MERKE(k, &mk, 6, VERB(A, T("Tool-Kachel: ", "Tool tile: "), t, " (", x, ")"), .kachel = true);
        else
        MERKE(k, &mk, 5, VERB(A, T("Reste: ", "Leftovers: "), t, " (", x, ")"), 0);
        /* NEU 1.0.6 (PS5-Test da_Chris86 29.10.2026 19:07, Spectrum Library SLIB00001): Kachel-Bilder ohne App-Ordner gehören
         * fast immer zu einer Kachel, die noch im Menü steht (z. B. Homebrew, das sein Programm woanders ablegt). Sony kann sie
         * ohne App-Ordner nicht austragen - darum wie "Leere Kachel": TEILWEISE melden und am Ende "Datenbank neu aufbauen" mit Namen */
        kachel_merken(k, x, NULL);
    }
    {
        sliste shareIds = {0};
        sliste xs = s_namen(k->S, "/user/system/share", false);
        for (int i = 0; i < xs.n; i++) {
            const char *x = xs.e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
            if (titel_spur(k, x, false)) { sliste l1 = L1(A, VERB(A, "/user/system/share/", x)); merke_titel_rest(k, &l1, T("Share-Einstellungen", "Sharing settings"), x, 1, NULL); continue; }   /* E-2912-07 */
            sl_add(A, &shareIds, x);
        }
        if (shareIds.n > 0) {
            sliste l = {0}; for (int i = 0; i < shareIds.n; i++) sl_add(A, &l, VERB(A, "/user/system/share/", shareIds.e[i]));
            MERKE(k, &l, 5, VERB(A, T("Share-Einstellungen alter Spiele (", "Share settings of old games ("), zahl(A, shareIds.n), ")"), 0);
        }
    }
    {
        /* NEU 2.0 (da_Chris86 25.12.2026, Originalkonsole .24, "man muss halt gucken, wie man das sauber trennt"): der Store-Bildercache wird je Spiel
         * zugeordnet. catalog_downloader/appmeta/<Kennung> gehört dem Spiel mit dieser Kennung, conceptmeta/<conceptId> dem Spiel mit dieser conceptId -
         * die steht in /user/appmeta/<Kennung>/param.json (bis 1.9 wurde in /user/app/<Kennung>/sce_sys/param.json gesucht, die gibt es bei PS5-Spielen
         * nicht - daher "davon passen 0"). Ist das Spiel installiert, steht der Ordner als "Store-Bilder" im Block des Spiels und geht nur mit ihm (MitApp 2
         * wie die ps4mount-Daten eines installierten Spiels: einzeln gelöscht bliebe die Kachel ohne PSN womöglich ohne Bild). Alles andere (Spiel nicht
         * installiert, conceptId unbekannt) bleibt wie bisher ein Eintrag "Store-Bildercache (n)" unter Sonstiges mit Hinweis. Nur lesen. */
        sliste cm = s_namen(k->S, "/user/catalog_downloader/conceptmeta", false), am = s_namen(k->S, "/user/catalog_downloader/appmeta", false);
        if (cm.n + am.n > 0) {
            /* Prüfung 741 (P2-1): eine conceptId kann mehreren Kennungen gehören (Schwester-Kennungen eines Spiels) - sie geht nur an ein Spiel,
             * wenn genau eine dieser Kennungen einen eindeutigen Kopf hat (store_kopf_eindeutig); sonst bleibt sie im Sammeleintrag mit Hinweis */
            if (cm.n > 0) {
                mtab kz = mt_neu(true);
                sliste ams = s_namen(k->S, "/user/appmeta", false);
                for (int i = 0; i < ams.n; i++) {
                    const char *x = ams.e[i];
                    if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
                    htreffer m = h_mt(A, s_text(k->S, VERB(A, "/user/appmeta/", x, "/param.json")), "\"conceptId\"\\s*:\\s*\"?(\\d+)");
                    if (!m.ok) continue;
                    sliste *l = mt_hole(&kz, m.gr[1]);
                    if (!l) { l = a_hole(A, sizeof *l); *l = (sliste){0}; mt_setze(A, &kz, a_kopie(A, m.gr[1]), l); }
                    if (!h_hat(l, x)) sl_add(A, l, a_kopie(A, x));
                }
                for (int i = 0; i < kz.n; i++) {
                    const sliste *l = kz.e[i].v; const char *w = NULL; int n = 0;
                    for (int j = 0; j < l->n; j++) if (store_kopf_eindeutig(k, l->e[j])) { w = l->e[j]; n++; }
                    if (n == 1) mt_setze(A, &k->STORE_KONZEPT, kz.e[i].k, (void *)w);
                }
            }
            mtab je = mt_neu(true); sliste ids = {0}, rest = {0};
            for (int u = 0; u < 2; u++) {
                const sliste *xs = u ? &am : &cm;
                for (int i = 0; i < xs->n; i++) {
                    const char *n = xs->e[i];
                    const char *p = VERB(A, "/user/catalog_downloader/", u ? "appmeta/" : "conceptmeta/", n);
                    const char *x = u ? ((h_m(n, "^[A-Z]{4}\\d{5}$") && !h_like(n, "NPXS*")) ? n : NULL) : (const char *)mt_hole(&k->STORE_KONZEPT, n);
                    /* Prüfung 741 (P2-2, P3-1): nur mit genau einem nicht gesperrten Kopf - sonst stünde "Store-Bilder" lose und allein löschbar da
                     * (Kachel-Ordner nicht lesbar, Zwilling mit zwei Köpfen, leerer Spielordner ohne Kachel) */
                    if (!x || !store_kopf_eindeutig(k, x)) { sl_add(A, &rest, p); continue; }
                    if (!mt_hat(&je, x)) { sliste *l = a_hole(A, sizeof *l); mt_setze(A, &je, x, l); sl_add(A, &ids, x); }
                    sl_add(A, (sliste *)mt_hole(&je, x), p);
                }
            }
            const char *treffer = "";
            for (int j = 0; j < ids.n; j++) {
                const char *x = ids.e[j];
                int vn = k->bau.n;
                MERKE(k, (sliste *)mt_hole(&je, x), 5, VERB(A, T("Store-Bilder: ", "Store images: "), mit_name(k, x)), 0);
                /* Abgleich 1.9 (E5): "Selbst auswählen" - nur mit dem Spiel (MitApp 2); "Alles bereinigen" - wie 1.9 (ganzer Store-Bildercache, Regel
                 * 20.12.2026: intern geht alles weg) auch, wenn das Spiel auf M.2/erweitertem Speicher bleibt (AussenSpiel, wie die Kachel-Infos) */
                if (k->bau.n == vn + 1) { ((eintrag *)k->bau.e[vn])->MitApp = 2; ((eintrag *)k->bau.e[vn])->AussenSpiel = true; }
                if (j < 30) treffer = VERB(A, treffer, j ? ", " : "", x);
            }
            if (rest.n > 0)
                MERKE(k, &rest, 5, VERB(A, T("Store-Bildercache (", "Store image cache ("), zahl(A, rest.n), ")"), 0,   /* 1.9 (20.12.2026): "lädt die PS5 neu" gestrichen - stimmt ohne PSN nicht (Achtung) */
                      .achtung = T("Darin können auch Kachelbilder installierter Spiele liegen. Ohne PSN lädt die PS5 sie womöglich nicht neu, die Kachel bliebe dann ohne Bild.",
                                   "This may also contain tile images of installed games. Without PSN the PS5 may not download them again – the tile would then have no image."));
            kern_melde(k, VERB(A, a_fmt(A, TP("Store-Bildercache: %d Ordner, davon %d bei installierten Spielen", "Store image cache: %d folders, %d of them with installed games"),
                                        cm.n + am.n, cm.n + am.n - rest.n), ids.n ? ": " : "", treffer, ids.n > 30 ? " …" : ""));
        }
    }
    {
        sliste tmp = {0};
        const char *os[5] = { "/user/bgft/trash", "/user/savedata/temp", "/user/temp/gls/screenshot", "/user/temp/video_recording", "/user/temp/common_temp/telemetry" };
        for (int o = 0; o < 5; o++) { sliste xs = s_namen(k->S, os[o], false); for (int i = 0; i < xs.n; i++) sl_add(A, &tmp, VERB(A, os[o], "/", xs.e[i])); }
        if (tmp.n > 0) MERKE(k, &tmp, 5, VERB(A, T("Temporäre Dateien (", "Temporary files ("), zahl(A, tmp.n), ")"), 0);
    }
    {
        sliste fehler = {0};
        sliste xs = s_namen(k->S, "/system_data/priv/error/history", false);
        for (int i = 0; i < xs.n; i++) if (h_like(xs.e[i], "*.json")) sl_add(A, &fehler, VERB(A, "/system_data/priv/error/history/", xs.e[i]));
        if (fehler.n > 0) MERKE(k, &fehler, 5, VERB(A, T("Fehlerberichte (", "Error reports ("), zahl(A, fehler.n), ")"), 0);
    }
    {
        sliste ext = {0};
        sliste xs = s_namen(k->S, SYS_META "/external", false);
        /* 1.9 (.102 21.12.2026, DRIVECLUB): die Kachelbilder eines Spiels auf dem erweiterten Speicher liegen in /user/appmeta/external/<id>
         * (icon0, pic0 …) - bisher nirgends angezeigt, darum blieben sie auch bei "Alles bereinigen". Nur wenn das Laufwerk da ist - sonst
         * lässt sich nicht sagen, ob das Spiel noch darauf liegt */
        sliste ux = k->USB_SPEICHER ? s_namen(k->S, "/user/appmeta/external", false) : (sliste){0};
        for (int i = 0; i < ux.n; i++) if (h_m(ux.e[i], "^[A-Z]{4}\\d{5}$") && !h_hat(&xs, ux.e[i])) sl_add(A, &xs, ux.e[i]);
        for (int i = 0; i < xs.n; i++) {
            if (!h_m(xs.e[i], "^[A-Z]{4}\\d{5}$") || h_like(xs.e[i], "NPXS*")) continue;
            /* NEU 1.9 (.102 20.12.2026, DRIVECLUB auf den erweiterten Speicher verschoben; da_Chris86 21:23-22:35): liegt das Spiel noch auf
             * dem erweiterten Speicher, gehören Sonys Angaben dazu (param.sfo, npbind.dat, nptitle.dat) in seinen Block - "Selbst auswählen":
             * nur mit dem Spiel; "Alles bereinigen": intern geht alles weg, auch diese (AussenSpiel, kern_auswahl.c) */
            const char *sx = VERB(A, SYS_META "/external/", xs.e[i]), *ue = VERB(A, "/user/appmeta/external/", xs.e[i]);
            bool hat_sx = s_existiert(k->S, sx), hat_ue = h_hat(&ux, xs.e[i]);
            if (h_hat(&usbApps, xs.e[i])) {
                sliste l1 = {0}; if (hat_sx) sl_add(A, &l1, sx); if (hat_ue) sl_add(A, &l1, ue);
                int vn = k->bau.n;
                MERKE(k, &l1, 5, VERB(A, T("Kachel-Infos der PS5", "PS5 tile info"), ": ", mit_name(k, xs.e[i])), 0);
                if (k->bau.n == vn + 1) { ((eintrag *)k->bau.e[vn])->MitApp = 2; ((eintrag *)k->bau.e[vn])->AussenSpiel = true; }
                continue;
            }
            if (mt_hat(&benutzt, sx)) continue;   /* steht schon beim leeren Spielordner */
            int spur = titel_spur(k, xs.e[i], h_hat(&apps, xs.e[i]) || h_hat(&m2Apps, xs.e[i]));
            if (spur) {   /* E-2912-07 (.44: Gran Turismo 7, lag früher auf einer USB-Platte) */
                sliste l1 = {0}; if (hat_sx) sl_add(A, &l1, sx); if (hat_ue) sl_add(A, &l1, ue);
                bool bild = hat_ue && usb_info_bild(k, ue);
                if (l1.n) merke_titel_rest(k, &l1, T("Infos von einer USB-Platte", "Info from a USB drive"), xs.e[i], spur, !bild ? NULL : T("Darin können auch Kachelbilder von Spielen auf deiner USB-Platte liegen. Ohne PSN legt die PS5 sie womöglich nicht neu an, die Kachel bliebe dann ohne Bild.",
                                          "This may also contain tile images of games on your USB drive. Without PSN the PS5 may not create them again – the tile would then have no image."));
                continue;
            }
            if (hat_sx) sl_add(A, &ext, sx);
            if (hat_ue) sl_add(A, &ext, ue);   /* Spiel nicht mehr auf dem angeschlossenen Laufwerk: Bilder als Rest */
        }
        /* .44 29.12.2026 (da_Chris86s Foto 16:12): zwei solche Ordner mit 0 Byte warnten "Kachelbilder fehlen womöglich" - gewarnt wird nur, wenn
         * wirklich ein Bild darin liegt (nicht lesbar = im Zweifel warnen) */
        bool ext_bild = false;
        for (int i = 0; i < ext.n && !ext_bild; i++) ext_bild = usb_info_bild(k, ext.e[i]);
        if (ext.n > 0) MERKE(k, &ext, 5, VERB(A, T("Infos zu Spielen auf USB-Platten (", "Info on games on USB drives ("), zahl(A, ext.n), ")"), 0,   /* 1.9 (20.12.2026): "legt die PS5 neu an" gestrichen - stimmt ohne PSN nicht (Achtung) */
                             .achtung = !ext_bild ? NULL : T("Darin können auch Kachelbilder von Spielen auf deiner USB-Platte liegen. Ohne PSN legt die PS5 sie womöglich nicht neu an, die Kachel bliebe dann ohne Bild.",
                                          "This may also contain tile images of games on your USB drive. Without PSN the PS5 may not create them again – the tile would then have no image."));
    }
    for (int i = 0; i < sysmeta.n; i++) {
        const char *x = sysmeta.e[i];
        if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
        if (h_hat(&apps, x) || h_hat(&appmeta, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
        const char *t = app_titel(k, x);
        if (t[0] == 0) t = titel_sonst(k, x);
        sliste l = L1(A, VERB(A, SYS_META "/", x));
        MERKE(k, &l, 5, VERB(A, T("Leere Kachel (Schloss): ", "Empty tile (lock icon): "), t, " (", x, ")"), .kachel = true);
        kachel_merken(k, x, NULL);   /* Codex-Prüfung 32: Kachel ohne App-Ordner - bleibt im Menü, wird als TEILWEISE gemeldet */
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, TabShifter TBSH00001: Kachel im Menü, PS5 Cleanup bot nichts an): Kachel ohne jede Datei -
     * Sony führt den Titel, app.db sagt "installiert, interne SSD", aber es gibt weder App-Ordner noch Kachel-Bilder noch Kachel-Infos (die
     * Schleifen davor finden nur Kacheln, von denen ein Ordner übrig ist). Homebrew, das sich ohne Sonys Installation direkt in Sonys Liste
     * eingetragen hat, bleibt so zurück, wenn seine Dateien weg sind. Angeboten wird sie nur mit Belegen (kachel_ohne_dateien) - dass sie
     * nicht startet oder kein Bild hat, reicht allein nicht. Entfernt wird zuerst über Sonys Deinstallation; lehnt Sony ab, gezielt aus Sonys
     * Datenbank (kern_loeschen.c kachel_db_weg - nur ohne Sony-Paket, nur ihre Zeilen, alles oder nichts). Nie ein Neuaufbau. */
    for (int i = 0; i < k->APPDB_KACHEL.n; i++) {
        const char *x = k->APPDB_KACHEL.e[i].k;
        if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
        if (h_hat(&apps, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
        if (!kachel_ohne_dateien(k, x)) continue;
        const char *w = mt_hole(&k->APPDB, x), *n = w ? strstr(w, ";n=") : NULL;
        const char *t = n && net_laenge(n + 3) >= 1 && net_laenge(n + 3) <= 100 && !h_steuerzeichen(n + 3) ? n + 3 : app_titel(k, x);
        if (!t || !t[0]) t = titel_sonst(k, x);
        /* E-2712-24 (27.12.2026): liegt ihr Bild in Sonys push_resource, ist es keine verwaiste Kachel, sondern eine von Sony, deren Programm nie
         * geladen wurde (Share Factory auf 13.60 und 14.42) - angeboten wie bisher, aber nicht mehr mit "nichts geht verloren" */
        bool sony = da_ruhig(k, VERB(A, "/user/appmeta/push_resource/", x));
        /* 23:43: unter Apps (6) wie jede Kachel eines Programms, nicht unter Sonstiges - dort ist sie Kopf ihres Blocks (ist_block_kopf) */
        eintrag *f = merke_ohne_datei(k, 6, VERB(A, T("Kachel ohne Dateien: ", "Tile without files: "), t, " (", x, ")",
                                                 sony ? T(" – Sonys Kachel, nicht heruntergeladen", " – Sony's tile, not downloaded")
                                                      : T(" – nur noch Sonys Eintrag, keine Dateien", " – only Sony's entry is left, no files")));
        f->Kachel = true; f->KachelId = x; f->KachelOrdner = NULL; f->SonyKachel = sony;
    }
    for (int i = 0; i < dlcInfos.n; i++) { const char *x = dlcInfos.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/appmeta/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) {   /* NPXS: Sony (Anforderungen 27.10.2026) */ sliste l = L1(A, VERB(A, "/user/appmeta/addcont/", x)); if (!verk_belegt(k, x)) { int vn = k->bau.n; MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt-Infos: ", "Add-on info: "), mit_name(k, x)), 0);
        /* NEU 1.5 (#587, da_Chris86 02.12.2026: "Warum lag es dann unter Sonstiges, wenn es doch eindeutig zu einem Spiel dazugehört?"): die
         * Zusatzinhalt-Infos eines installierten Spiels stehen in SEINEM Block (wie sein Web-Zwischenspeicher) - einzeln wählbar, gehen mit dem Spiel mit */
        if ((h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) && k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1; } } }

    k->SUCHE_SCHRITT = 9; k->SUCHE_ORT = ORT_INTERN;
    teilzeit(k, NULL);
    /* ---- 6 Jailbreak-Tools & Homebrew-Daten ------------------------- */
    {
        dliste *dl = s_liste(k->S, "/user/data", true);
        merke_ordner(k, "/user/data", dl ? dl->e : NULL, dl ? dl->n : 0, 6, "");
    }
    /* NEU 1.7 (da_Chris86 08.12.2026, Weg B "nutzerfreundlich"): nach einer Auswahl bleiben die älteren Protokolle auf der Konsole liegen
     * (man soll auf sie zurückgreifen können) - darum stehen sie einzeln in der Liste, wie die auf dem USB-Laufwerk, und gehen nur, wenn man
     * sie wählt. Das laufende Protokoll steht nie da (kern_altes_protokoll), "Alles bereinigen" nimmt sie wie bisher mit. */
    {
        sliste ap = kern_alte_protokolle_pfade(k);
        for (int i = 0; i < ap.n; i++) { sliste l = L1(A, ap.e[i]); MERKE(k, &l, 6, h_r(A, ap.e[i], "^(/user/data|/mnt/ext1)/", ""), .protokoll = true); }
    }
    ps4mount_ausgliedern(k); /* NEU 1.3 (Codex-Prüfung 525 (1)): Dateien je Spiel gehören dem Spiel, nicht dem Ordner */
    teilzeit(k, TP("ps4mount_ausgliedern", "ps4mount entries"));
    ablage_ausgliedern(k);   /* NEU 1.0.10 (da_Chris86 12.11.2026): selbst Hochgeladenes beim Payload Manager gehört dem Programm */
    teilzeit(k, TP("ablage_ausgliedern", "storage folders"));
    repo_ausgliedern(k);     /* NEU 1.0.10 (da_Chris86 13.11.2026): Heruntergeladenes eines Payload-Verwalters beim selben Programm */
    teilzeit(k, TP("repo_ausgliedern", "repository files"));
    {
        sliste fakeLiz = {0};
        /* NEU 1.0.6 (Codex-Prüfung 31): nur Dateien, keine Ordner */
        dliste *ll = s_liste(k->S, "/user/license", true);
        for (int i = 0; ll && i < ll->n; i++) if (!ll->e[i].ist_ordner && h_m(ll->e[i].name, "^fake.+\\.(rif|idx)$")) sl_add(A, &fakeLiz, ll->e[i].name);
        sliste gruppen = {0};
        for (int i = 0; i < fakeLiz.n; i++) { const char *g = h_r(A, fakeLiz.e[i], "\\.(rif|idx)$", ""); if (!h_hat(&gruppen, g)) sl_add(A, &gruppen, g); }
        for (int gi = 0; gi < gruppen.n; gi++) {
            const char *g = gruppen.e[gi];
            sliste pf = {0};
            for (int i = 0; i < fakeLiz.n; i++) if (h_gleich(fakeLiz.e[i], VERB(A, g, ".rif")) || h_gleich(fakeLiz.e[i], VERB(A, g, ".idx"))) sl_add(A, &pf, VERB(A, "/user/license/", fakeLiz.e[i]));
            htreffer tm = h_mt(A, g, "([A-Z]{4}\\d{5})");
            bool weiter = false;
            if (tm.ok) {
                const char *tid = tm.gr[1];
                pliste spiele = {0};
                for (int i = 0; i < k->bau.n; i++) { eintrag *f = k->bau.e[i]; if (ist_teil(f, "Spiel") && h_like(f->Gruppe, VERB(A, "*|", tid))) pl_add(A, &spiele, f); }
                /* NEU 1.1 (Codex-Prüfung 26.10.2026): Die Lizenz geht nur mit, wenn es keine weitere Kopie des Spiels gibt
                 * (intern, M.2, USB-Erweiterung) - und bei nicht erkannter M.2 nicht mit einem internen Spiel. */
                bool extern_kopie = false;
                if (spiele.n == 1) {   /* 27.10.2026: auch ohne Selbstschutz, gleich wie Windows 1.0.6 */
                    int kopien = (h_hat(&apps, tid) ? 1 : 0) + (h_hat(&m2Apps, tid) ? 1 : 0) + (h_hat(&usbApps, tid) ? 1 : 0);
                    extern_kopie = kopien > 1;   /* nur eine SICHTBARE Kopie (da_Chris86 27.10.2026 21:39) */
                }
                if (spiele.n == 1 && extern_kopie) weiter = true;   /* Lizenz bleibt - eine andere Kopie braucht sie evtl. */
                else if (spiele.n == 1) {
                    eintrag *f = spiele.e[0];
                    sliste neu = sl_kopie(A, &f->Pfade); sl_add_alle(A, &neu, &pf);
                    f->Pfade = neu; f->PfadeBasis = sl_kopie(A, &f->Pfade);
                    weiter = true;
                }
                else if (spiele.n == 0 && h_hat(&apps, tid) && !h_hat(&m2Apps, tid) && !h_hat(&usbApps, tid)) {
                    /* NEU 1.9 (Konsolentest .102 21.12.2026, "Alles bereinigen": die Fake-Lizenz von GTA IV PPSA94004 blieb liegen): Spiel ohne
                     * Teil "Spiel" (ShadowMount/PKG) - die Lizenz geht mit seiner Spieldatei, wenn diese auf der internen SSD liegt; sonst bleibt
                     * sie wie bisher (Spiel bleibt auf USB-Laufwerk/M.2/erweitertem Speicher) */
                    /* Prüfung 719 P2-2: die Zeile "Spieldatei" gibt es hier noch nicht (sm_spieldatei_zeilen) - gesucht wird die ShadowMount-Kachel
                     * dieser Kennung mit ihrer Spieldatei (Quelle); die Lizenz geht mit, wenn die Spieldatei mitgeht (quelle_davor, kern_auswahl.c) */
                    eintrag *sd = NULL; int nsd = 0;
                    for (int i = 0; i < k->bau.n; i++) { eintrag *f = k->bau.e[i];
                        if (f->Quelle && f->Quelle[0] == '/' && !f->SmDatei && f->KachelId && txt_gleich_ci(f->KachelId, tid)) { sd = f; nsd++; } }
                    if (nsd == 1 && kern_pfad_ort(sd->Quelle) == ORT_INTERN) sl_add_alle(A, &sd->QuelleMit, &pf);
                    weiter = true;
                }
                else if (spiele.n > 1 || h_hat(&apps, tid) || h_hat(&m2Apps, tid) || h_hat(&usbApps, tid)) weiter = true;
            }
            /* NEU 1.0.7 (Codex-Prüfung 42 (1)): Lizenz einer Kennung, die ein installiertes Spiel als dasselbe Spiel nennt - kann gebraucht werden */
            if (!weiter && tm.ok && verk_belegt(k, tm.gr[1])) weiter = true;
            if (weiter) continue;
            const char *n = h_r(A, g, "^fake", "");
            if (tm.ok) { int art = 3; const char *nm = name_belegt(k, tm.gr[1], &art); if (!nm[0]) { offen_merken(k, tm.gr[1]); nm = kern_titel_liste(A, tm.gr[1]); /* E-3012-04 (.24: "CUSA08519 - Spiel/App unbekannt", daneben "Red Dead Redemption 2"): wie alle anderen Reste auch die Namensliste */ } n = VERB(A, n, " - ", nm[0] ? nm : T("Spiel/App unbekannt", "game/app unknown")); }
            MERKE(k, &pf, 5, VERB(A, T("Fake-Lizenz: ", "Fake license: "), n,   /* 1.0.7: Rest eines gelöschten Spiels -> Sonstiges */ T(" (Spiel nicht mehr installiert)", " (game no longer installed)")), 0);
        }
    }
    /* NEU 1.0.7 (Recherche 31.10.2026: ps4mount README/build.h, ps5upload cleanup_rules.h Kategorie F; selbst gelesen: d0.pdb nennt
     * Spiel, Version und Quelle der Installation): /user/playgo/{app,patch,addcont}/<Content-ID> sind die Installationsdaten (PlayGo)
     * eines Spiels. Angeboten werden sie NUR, wenn das Spiel nirgends mehr installiert ist (intern, M.2, USB) - wie ps5upload; ist
     * eine Liste nicht lesbar, bricht die Suche ohnehin ab. /system_data/playgo bleibt unangetastet (fasst kein Tool an). */
    {
        const char *arten[3] = { "app", "patch", "addcont" };
        sliste ids = {0};
        mtab grp = mt_neu(true);
        for (int a1 = 0; a1 < 3; a1++) {
            sliste cs = s_namen(k->S, VERB(A, "/user/playgo/", arten[a1]), false);
            for (int j = 0; j < cs.n; j++) {
                htreffer m = h_mt(A, cs.e[j], "^[A-Z]{2}\\d{4}-([A-Z]{4}\\d{5})_\\d{2}-[A-Z0-9]{16}$");
                if (!m.ok || h_like(m.gr[1], "NPXS*")) continue;
                const char *tid = m.gr[1];
                if (h_hat(&apps, tid) || h_hat(&m2Apps, tid) || h_hat(&usbApps, tid)) continue;     /* Spiel noch da */
                if (verk_belegt(k, tid)) continue;   /* NEU 1.0.7: dasselbe Spiel unter anderer Kennung ist installiert (Codex-Prüfung 42 (1)) */
                if (kern_appdb_installation_laeuft(k, tid)) continue;   /* NEU 2.0 (Test .102 24.12.2026, GTA VI): Installation läuft - das sind ihre Daten */
                if (!mt_hat(&grp, tid)) { sl_add(A, &ids, tid); sliste *np = a_hole(A, sizeof *np); mt_setze(A, &grp, tid, np); }
                sl_add(A, (sliste *)mt_hole(&grp, tid), VERB(A, "/user/playgo/", arten[a1], "/", cs.e[j]));
            }
        }
        for (int i = 0; i < ids.n; i++) {
            sliste *pf = mt_hole(&grp, ids.e[i]);
            MERKE(k, pf, 5, VERB(A, T("Reste: Installationsdaten (PlayGo) von ", "Leftovers: install data (PlayGo) of "), mit_name_kurz(k, ids.e[i]),
                                 T(" (Spiel nicht mehr installiert)", " (game no longer installed)")), 0);
        }
    }
    /* NEU 1.0.7 (da_Chris86 31.10.2026 17:00, Ausnahme zu "/system_ex nie anfassen"; belegt: ShadowMountPlus legt /system_ex/app/<Kennung>
     * als Einhängeordner an und löscht ihn nie, auf da_Chris86s PS5 41 Stück): leere Einhängeordner ohne Spiel. Nur ganz leere Ordner
     * (eingehängte sind nie leer), nur ohne /user/app/<Kennung> (intern, M.2, USB), nie Sony/PS5 Cleanup/Launcher/Playden-Spiele
     * (kern_schutz.c). Ein Eintrag für alle, gelöscht nur mit rmdir. */
    {
        dliste *sx = s_liste(k->S, "/system_ex/app", false);
        sliste leer = {0};
        for (int i = 0; sx && i < sx->n; i++) {
            const char *x = sx->e[i].name;
            const char *p = VERB(A, "/system_ex/app/", x);
            if (!sx->e[i].ist_ordner || sx->e[i].ist_link || !kern_erlaubt(k, p)) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;          /* Spiel/App noch da */
            dliste *in = s_liste(k->S, p, false);
            if (!in) continue;                                                                /* nicht lesbar */
            if (in->n > 0) {
                /* NEU 1.1 (da_Chris86 15.11.2026 09:01): Startordner einer App, deren Kachel weg ist (z. B. LNCH00005 von Launcher5) -
                 * ohne Installation und Registrierung irgendwo, nie ein Jailbreak-Einstieg (kern_art.c kern_app_startordner) */
                /* Codex-Prüfung 326 (1): führt Sony die Kennung noch (app.db), ist es kein Rest - die Kachel braucht ihren Startordner.
                 * Codex-Prüfung 327: nur mit gelesener Titel-Liste - sie ist auf jeder PS5 voll (Sonys System-Apps); leer heißt
                 * "nicht gelesen", dann ist nicht belegt, dass Sony die Kennung nicht mehr führt */
                if (k->APPDB.n == 0 || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || mt_hat(&k->APPDB, x) || kern_jb_einstieg(x) || kern_app_startordner(k, p, x) != 1) continue;
                const char *t = kern_json_titel(A, s_text(k->S, VERB(A, p, "/sce_sys/param.json")));
                sliste l = L1(A, p);
                MERKE(k, &l, 5, VERB(A, T("Reste: Startordner von ", "Leftovers: start folder of "), t[0] ? t : x, " (", x, T(") – ohne Kachel", ") – without tile")), 0);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->StartRest = true;
                continue;
            }
            sl_add(A, &leer, p);
        }
        if (leer.n > 0) {
            MERKE(k, &leer, 5, VERB(A, T("Reste: leere Einhängeordner von ShadowMount (", "Leftovers: empty ShadowMount mount folders ("), zahl(A, leer.n), ")"), 0);
            if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
        }
    }
    for (int i = 0; i < homes.n; i++)
        if (s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/webkit/shell/local"), false).n > 0) {
            sliste l = L1(A, VERB(A, "/user/home/", homes.e[i], "/webkit/shell/local"));
            const char *bt = T("Browserspeicher (Jailbreak-Seiten, evtl. mit offline gespeichertem Jailbreak)", "Browser storage (jailbreak pages, may contain an offline-saved jailbreak page)");
            MERKE(k, &l, 6, bt, 0);
            /* da_Chris86 29.10.2026: kann einen offline gespeicherten WebKit-Jailbreak enthalten - Jailbreak-Einstieg (nur einzeln,
             * die vollständige Bereinigung fragt; bis 29.10.2026 wie 1.0.5 auch in der vollständigen Bereinigung) */
            eintrag *b = (k->MERKE_OK && k->bau.n > 0) ? k->bau.e[k->bau.n - 1] : NULL;
            if (b && k->JB_ELNINO) b->JbName = "ElNino";   /* NEU 2.0 (Punkt 9 c): mit ElNino-Kachel ist es ElNinos Browserspeicher */
            if (b && !b->Gesperrt) {
                b->Jailbreak = true; b->NurEinzeln = true; b->Kat = 7;   /* 1.0.7: Bereich Jailbreak */
                b->Text = b->TextBasis = VERB(A, b->Text, kern_nur_einzeln_text());
            }
        }
    /* NEU 1.0.6 (da_Chris86 29.10.2026 19:12): Blu-ray-Jailbreak-Disc im Laufwerk - nur lesen. Eine Jailbreak-Disc hat neben
     * BDMV eigene .jar/.elf-Dateien im obersten Ordner (BD-JB-Autoloader: poops.jar, autoloader.jar, ps5-unified-autoloader.elf) */
    {
        volatile bool bd = false;
        VERSUCHE {
            sliste d = s_namen(k->S, "/mnt/disc", false); bool bdmv = false, eig = false;
            for (int i = 0; i < d.n; i++) { if (h_gleich(d.e[i], "BDMV")) bdmv = true; else if (h_m(d.e[i], "(?i)\\.(jar|elf)$")) eig = true; }
            bd = bdmv && eig;
        } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); bd = false; } ENDE_VERSUCHE;
        k->BD_DISC = bd;
    }

    spiele_herausloesen(k);   /* NEU 1.6 (07.12.2026) - Codex 624 (P2): vor der Jailbreak-Markierung, damit ein herausgelöstes Jailbreak-Spiel markiert wird */
    teilzeit(k, TP("spiele_herausloesen", "games in folders"));
    /* NEU 1.0.6/1.1: Jailbreak-Einstiege (App, Update, Zusatzinhalt, Kachel-Infos, App-Daten) - Anforderungen 27.10.2026:
     * einzeln löschbar (nicht über "ganzen Bereich wählen"), die vollständige Bereinigung fragt, ob sie bleiben. */
    /* da_Chris86 28.10.2026 13:41: Spiel-Abbilder sind als eigene Spiele löschbar (die Sperrliste SperrQuellen blieb seitdem leer - NEU 1.1 entfernt) */
    /* NEU 27.10.2026 (Codex-Prüfung 11): zeigen mehrere Kacheln auf dieselbe Spieldatei, geht bei "Spiel + Kachel" nur die Kachel */
    /* NEU 1.1 (15.11.2026, Probe der Vergleichstests ohne den Vergleichsmodus 1.0.6, Fall "symlink"): liegt die Spieldatei hinter einer
     * Verknüpfung, endete "Spiel + Kachel" beim Löschen mit SICHERHEITSSTOPP (hinter Verknüpfungen löscht PS5 Cleanup nie) - die Spieldatei
     * stand trotzdem als wählbare Zeile da. Jetzt wie bei mehreren Kacheln: nur die Kachel. Lässt sich der Weg nicht prüfen, ebenso. */
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->Quelle || !f->Quelle[0]) continue;
        qinfo *qi = mt_hole(&k->QuelleInfo, f->Quelle);
        bool mehrfach = qi && qi->Mehrfach, hinter = false;
        if (!mehrfach && f->Quelle[0] == '/') {
            volatile bool frei = false;
            VERSUCHE { frei = kern_ohne_verknuepfung(k, f->Quelle); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;
            hinter = !frei;
        }
        if (!mehrfach && !hinter) continue;
        f->Quelle = "";
        /* NEU 1.0.6 (Codex-Prüfung 27): ohne Spieldatei zählt der Ort der übrigen Pfade (meist intern) - nicht der Ort des Abbilds */
        int alt = f->Ort, neu = ORT_INTERN;
        for (int j = 0; j < f->Pfade.n && neu == ORT_INTERN; j++) neu = kern_pfad_ort(f->Pfade.e[j]);
        if (neu != alt) {
            const char *v = kern_ort_vorsatz(alt);
            const char *rest = txt_beginnt(f->Text, v) ? f->Text + strlen(v) : f->Text;
            f->Text = VERB(A, kern_ort_vorsatz(neu), rest);
            f->Ort = neu;
            if (alt == ORT_USB_LAUFWERK && neu != ORT_USB_LAUFWERK) f->NurEinzeln = false;
        }
        f->Text = f->TextBasis = VERB(A, f->Text, mehrfach ? T(" - die Spieldatei gehört zu mehreren Kacheln, nur die Kachel wird gelöscht", " - the game file belongs to several tiles, only the tile is deleted")
                                                       : T(" - die Spieldatei liegt hinter einer Verknüpfung, nur die Kachel wird gelöscht", " - the game file is behind a symlink, only the tile is deleted"));
    }
    pliste jbNeu = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Gesperrt) continue;
        bool jb = false;
        for (int j = 0; j < f->Pfade.n && !jb; j++) if (jb_pfad(f->Pfade.e[j])) jb = true;
        /* Codex-Prüfung 203 (3): Abbild eines Einstiegs ohne Kennung im Dateinamen (z. B. "backup.exfat") - die aus dem Abbild gelesene
         * Kennung (spiel_zusatz: "[Spiel: Name (CUSA16074)]") zählt genauso */
        if (!jb && f->Pfade.n == 1 && ist_abbild(f->Pfade.e[0]) && f->Text
            && h_m(f->Text, VERB(A, "\\[", kern_spiel_marke_rx(A), ": .*\\((" JB_IDS ")\\)\\]"))) jb = true;   /* Prüfung 643: auch übersetzt (es/pt seit 1.5) */
        if (!jb) continue;
        /* Sammeleinträge (mehrere Titel): nur die Pfade des Einstiegs herausnehmen, der Rest bleibt wählbar */
        sliste rest = {0}, ids = {0}, jbp = {0}, jbids = {0};
        for (int j = 0; j < f->Pfade.n; j++) {
            if (!jb_pfad(f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
            else { sl_add(A, &jbp, f->Pfade.e[j]); htreffer tj = h_mt(A, f->Pfade.e[j], "([A-Z]{4}\\d{5})"); if (tj.ok && !sl_enthaelt(&jbids, tj.gr[1])) sl_add(A, &jbids, tj.gr[1]); }
            htreffer t = h_mt(A, f->Pfade.e[j], "([A-Z]{4}\\d{5})");
            const char *id = t.ok ? t.gr[1] : "";
            if (!sl_enthaelt(&ids, id)) sl_add(A, &ids, id);
        }
        if (rest.n > 0 && ids.n > 1) {
            f->Pfade = rest; f->PfadeBasis = sl_kopie(A, &rest);
            /* Anforderungen 27.10.2026 (Codex-Prüfung 9): der herausgenommene Teil bleibt sichtbar - als eigener Jailbreak-Eintrag */
            eintrag *n = a_hole(A, sizeof *n);
            n->Pfade = jbp; n->PfadeBasis = sl_kopie(A, &jbp); n->Kat = 7; n->Quelle = ""; n->Kachel = f->Kachel;
            n->Jailbreak = true; n->NurEinzeln = true; n->Ort = f->Ort;
            n->Text = n->TextBasis = VERB(A, T("Jailbreak-Einstieg ", "Jailbreak entry "), sl_join(A, &jbids, ", "), " (", h_r(A, f->TextBasis, "\\s*\\(.*$", ""), ")", kern_nur_einzeln_text());
            pl_add(A, &jbNeu, n);
            continue;
        }
        f->Jailbreak = true; f->NurEinzeln = true;
        /* da_Chris86 28.10.2026 22:55: Jailbreak-Einstiege stehen unter "Jailbreak & Homebrew". da_Chris86 29.10.2026: ein ShadowMount-Spiel
         * (mit Spieldatei) bleibt unter "Spiele" - dort ist das Löschen von Spieldatei und Kachel geregelt; geschützt und gewarnt wird es trotzdem */
        /* NEU 1.0.7 (da_Chris86 31.10.2026 "nutzerfreundlich - wo der Nutzer ihn sucht"): alle Einstiege unter "Jailbreak", auch ein
         * Jailbreak-Spiel als Spiel-Abbild (bis 1.0.6 unter "Spiele"). Spieldatei/Kachel-Regeln hängen an Quelle, nicht am Bereich. */
        f->Kat = 7;
        f->Text = f->TextBasis = VERB(A, f->Text, kern_nur_einzeln_text());
    }
    for (int i = 0; i < jbNeu.n; i++) pl_add(A, &k->bau, jbNeu.e[i]);
    playden_spiele(k);     /* NEU 1.0.10 (da_Chris86 12.11.2026): Spieldateien und Spielstände der Playden-Spiele bei ihrer Kachel */
    teilzeit(k, TP("playden_spiele", "Playden games"));
    kraken_spiele(k);      /* NEU 1.3 (Wächter 18.11.2026): Kraken Mount - Zwischenspeicher bei seiner Kachel, Spieldatei gehört zum Spiel */
    teilzeit(k, TP("kraken_spiele", "Kraken Mount games"));
    kennung_unterordner(k);   /* NEU 1.3 (PS5-Test 19.11.2026): /data/<Baukasten>/<Kennung> gehört der Kachel mit dieser Kennung */
    teilzeit(k, TP("kennung_unterordner", "subfolders by title ID"));
    namen_nachtragen(k);   /* NEU 1.0.8 (PS5-Test 07.11.2026): Namen aus PKG-Dateien für "unbekannt" angelegte Einträge */
    teilzeit(k, TP("namen_nachtragen", "adding names"));
    { struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);   /* NEU 1.5 (#812): Dauer ins Protokoll */
      rezept_payloads(k);
      clock_gettime(CLOCK_MONOTONIC, &t1); k->MESS_REZ_MS = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6; k->MESS_REZ_VOLL = k->MESS_REZ_VOLL ? k->MESS_REZ_VOLL : REZ_UNVOLL ? 2 : 0; snprintf(k->MESS_REZ_GRUND, sizeof k->MESS_REZ_GRUND, "%s", REZ_GRUND); k->MESS_REZ_GRUENDE = REZ_GRUENDE; }   /* NEU 1.8: 3 = Lesezeit um (#1391) */   /* NEU 1.0.10 (da_Chris86 11.11.2026): Rezept der Programme ohne Kachel - vor der Einordnung in Bereiche */
    backports_aus_suchorten(k);   /* NEU 1.6 (Prüfung 627): Backports in /data/etaHEN/games und eigenen Suchordnern */
    teilzeit(k, TP("Programme lesen und Backports", "reading programs and backports"));
    prog_daten_zusammen(k);       /* NEU 1.6: Dateien eines Payloads ohne Kachel als ein Eintrag */
    teilzeit(k, TP("prog_daten_zusammen", "program data"));
    bereiche_107(k);
    teilzeit(k, TP("bereiche_107", "sections"));
    alte_sicherungen_zusammen(k);
    teilzeit(k, TP("alte_sicherungen_zusammen", "old backups"));
    sm_spieldatei_zeilen(k);
    teilzeit(k, TP("sm_spieldatei_zeilen", "ShadowMount game files"));
    playden_starter_markieren(k);   /* NEU 1.0.10 */
    teilzeit(k, TP("playden_starter_markieren", "Playden launchers"));
    { pkg_zusammenfassen(k); pkg_doppelt(k); }   /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12) */
    teilzeit(k, TP("pkg_zusammenfassen", "grouping PKG files"));
    kraken_markieren(k);   /* NEU 1.3: Spieldatei/Spielordner eines Kraken-Spiels */
    teilzeit(k, TP("kraken_markieren", "marking Kraken Mount"));
    backports_sperren(k);  /* NEU 1.6 (Codex 616) */
    teilzeit(k, TP("backports_sperren", "backports"));
    downloads_benennen(k); /* NEU 1.6 */
    teilzeit(k, TP("downloads_benennen", "naming downloads"));
    k->SUCHE_SCHRITT = 11; k->SUCHE_ORT = -1;
    teilzeit(k, NULL);
    /* fest nach Bereich ordnen, darin nach Ort (intern, M.2, USB, USB-Stick - NEU 1.0.6); sonst bleibt die Fundreihenfolge */
    pliste sortiert = {0};
    for (int ki = 0; ki < KAT_ANZ; ki++) for (int o = ORT_INTERN; o <= ORT_USB_LAUFWERK; o++) for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat == ALLE_KAT[ki] && f->Ort == o) pl_add(A, &sortiert, f);
    }
    kachel_bloecke(k, &sortiert);   /* NEU 1.0.7 (02.11.2026): ein Block pro Kachel - ersetzt tool_daten_ordnen */
    teilzeit(k, TP("kachel_bloecke", "tile blocks"));
    ohne_eingeblendete_ordner(k, &sortiert);
    teilzeit(k, TP("ohne_eingeblendete_ordner", "mounted folders"));
    tools_ohne_kachel(k, &sortiert);   /* NEU 1.0.8 (Arbeitsplan 2.3) */
    teilzeit(k, TP("tools_ohne_kachel", "tools without tile"));
    pkg_ohne_spiel(k, &sortiert);      /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12) */
    teilzeit(k, TP("pkg_ohne_spiel", "PKG files without game"));
    payload_gruppen(k, &sortiert);     /* NEU 1.0.8 (PS5-Test 06.11.2026, da_Chris86 17:47) */
    teilzeit(k, TP("payload_gruppen", "payload groups"));
    pkg_zum_programm(k, &sortiert);    /* NEU 1.4 (PS5-Test 29.11.2026, Spectrum Library) */
    teilzeit(k, TP("pkg_zum_programm", "PKG files by program"));
    reste_ohne_kachel(k, &sortiert);   /* NEU 1.4 (PS5-Test 29.11.2026 18:16, AMPR Studio und ps4mount) */
    teilzeit(k, TP("reste_ohne_kachel", "leftovers without tile"));
    payload_dateien(k, &sortiert);     /* NEU 1.0.10 (da_Chris86 12.11.2026 06:48) */
    teilzeit(k, TP("payload_dateien", "payload files"));
    repo_kopien_ordnen(k, &sortiert);  /* NEU 1.0.10 (da_Chris86 13.11.2026) */
    teilzeit(k, TP("repo_kopien_ordnen", "repository copies"));
    erkannt_anzeigen(k, &sortiert);    /* NEU 1.0.10 (da_Chris86 14.11.2026 01:21): nur Anzeige - immer der LETZTE Schritt */
    teilzeit(k, TP("erkannt_anzeigen", "recognized entries"));
    kennung_erkannt(k, &sortiert);     /* 1.3 (20.11.2026 17:47): Kennungs-Unterordner nur erkannt, eigener Haken */
    teilzeit(k, TP("kennung_erkannt", "recognized title IDs"));
    kennung_ohne_kachel(k, &sortiert); /* 1.3 (21.11.2026): Ordner mit Daten einer App ohne Kachel - Name der App in der Zeile */
    teilzeit(k, TP("kennung_ohne_kachel", "title IDs without tile"));
    letzter_durchgang(k, &sortiert);   /* NEU 1.3 (da_Chris86 21.11.2026 21:28): zweite Chance für alles, was noch allein steht - nur Anzeige */
    teilzeit(k, TP("letzter_durchgang", "last pass"));
    nexhen_block(k, &sortiert);        /* NEU 1.9 (22.12.2026): nexHEN-Einstellungen + Symbole ein Block - nur Anzeige */
    teilzeit(k, TP("nexhen_block", "NexHen"));
    besitzer_schluss(k, &sortiert);    /* NEU 1.8 (da_Chris86 12.12.2026 21:26): Besitzer über die Programme, auch gemeinsame Daten mehrerer Apps - nur Anzeige */   /* NEU 1.3 (da_Chris86 21.11.2026 21:28): zweite Chance für alles, was noch allein steht - nur Anzeige */
    teilzeit(k, TP("besitzer_schluss", "owners"));
    bild_programme(k, &sortiert);      /* NEU 1.3 (21.11.2026 16:00): Daten-Ordner ohne eigenes Bild zeigen das Bild ihres Programms - nur Anzeige */
    teilzeit(k, TP("bild_programme", "program pictures"));
    kennung_schluss(k, &sortiert);     /* NEU 1.3 (21.11.2026 11:29): Schlussprüfung - Daten einer App stehen in ihrem Block oder sind gesperrt */
    teilzeit(k, TP("kennung_schluss", "title IDs, final"));
    datenordner_aufteilen(k, &sortiert);   /* NEU 1.9 (da_Chris86 14.12.2026): Datenordner mit Sammelordner (games, saves ...) in seine Dinge zerlegen - nur aufteilen */
    teilzeit(k, TP("datenordner_aufteilen", "splitting data folders"));
    db_kopien_zeigen(k, &sortiert);        /* NEU 2.0 (E-3012-03): Kopien von Sonys App-Datenbank im Unterordner eines Programms stehen für sich */
    teilzeit(k, TP("db_kopien_zeigen", "database copies"));
    /* Selbstprüfung 27.12.2026 (K1): prev_zum_programm (.prev in die Zeile ihrer Programmdatei) zurückgenommen - Abweichung von 1.9 ohne
     * Freigabe von da_Chris86; ".elf.prev" steht wie in 1.9 für sich */
    k->Funde = sortiert;
    /* NEU 1.0.7 (PS5-Test 02.11.2026, Red Dead Redemption 2): kaputte Zusatzinhalt-Angaben deutlich an der Kachel des Spiels */
    if (k->SID_KAPUTT.n > 0)
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            const char *id = kopf_kennung(f);
            if (id && (f->KachelId || ist_teil(f, "Spiel")) && mt_hat(&k->SID_KAPUTT, id)) f->SidKaputt = (int)(intptr_t)mt_hole(&k->SID_KAPUTT, id);
        }
    kern_arten_setzen(k);   /* NEU 1.0.7: Art, Ampel, Rot */
    teilzeit(k, TP("kern_arten_setzen", "kinds of entries"));
    doppelte_spiele(k);   /* NEU 1.0.8 (Arbeitsplan 2.4): braucht die Art (Spieldatei ohne Kachel) */
    teilzeit(k, TP("doppelte_spiele", "duplicate games"));
    {   /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): installierte PS4-Spiele - nur lesen */
        k->PS4_UNKLAR = false;
        VERSUCHE { kern_ps4_erfassen(k); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); k->PS4 = (pliste){0}; k->PS4_UNKLAR = true;
                kern_melde(k, VERB(A, T("PS4-Spiele ließen sich nicht vollständig erfassen (", "PS4 games could not be listed completely ("), ausn_text,
                              T(") – alles, was zu einem PS4-Spiel gehören könnte, bleibt geschützt.", ") – everything that might belong to a PS4 game stays protected."))); } ENDE_VERSUCHE;
    }
    kern_privat_markieren(k);   /* NEU 1.0.9 (da_Chris86 08.11.2026): Einträge mit privaten Daten von Programmen - Zeile, Kasten, Protokoll */
    teilzeit(k, TP("kern_privat_markieren", "private folders"));
    usb_app_teile(k);           /* NEU 1.4: Teile einer App auf dem USB-Stick ohne Sammlung darin (Block-Haken) */
    teilzeit(k, TP("usb_app_teile", "app parts on USB"));
    k->SUCHE_SCHRITT = KERN_SUCHE_SCHRITTE; k->SUCHE_ORT = -1;   /* NEU 1.1 */
}

/* NEU 1.4 (da_Chris86 28.11.2026, Codex-Prüfung 567): ein Teil einer App auf dem USB-Stick geht nur dann mit dem Block-Haken der App mit
 * (ablauf.c usb_app_teil), wenn er keine Sammlung des Nutzers enthält - kein Spiel, keine Spieldatei, kein Abbild, keine PKG/ISO-, Programm-
 * oder Archivdatei, auch nicht in Unterordnern. Geprüft wird nur, was sicher geht: Ordner, ganz lesbar, ohne Verknüpfungen, höchstens 16
 * Ebenen und 3000 Einträge, kein ausgelassener Name - sonst bleibt der Teil "nur einzeln" wie bisher. Nur lesen. */
#define USB_SAMMLUNG "(?i)\\.(pkg|iso|elf|bin|self|sprx|lua|jar|zip|rar|7z|tar|gz|tgz|tbz|tbz2|txz|tlz|bz2|xz|lzma|zst|lz4|cab|arj|lzh|r\\d\\d|\\d{3}|" ABBILD_ENDUNGEN ")$"   /* Codex-Prüfung 568 (2), 569: auch .tar.gz, .tbz2, .txz & Co., Teilarchive - im eigenen Ordner einer App sonst wie intern */
static bool usb_ordner_sauber(kern *k, const char *p, int tiefe, int *n)
{
    if (tiefe > 16 || *n > 3000) return false;
    dliste *volatile l = NULL;
    const int ausgelassen = k->S->ausgelassen;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l || k->S->ausgelassen != ausgelassen) return false;   /* Codex-Prüfung 568 (3): Name mit Steuerzeichen ausgelassen = nicht ganz geprüft */
    for (int i = 0; i < l->n; i++) {
        const datei *e = &l->e[i];
        if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        if (++*n > 3000 || e->ist_link || h_m(e->name, USB_SAMMLUNG)) return false;
        if (e->ist_ordner && !usb_ordner_sauber(k, VERB(A, p, "/", e->name), tiefe + 1, n)) return false;
    }
    return true;
}
/* Codex-Prüfung 568 (1): ohne eigenen Speicher (die Ordnerlisten merkt sich die Sitzung) - die Grenze von 3000 Einträgen hält ihn klein */
static bool usb_teil_sauber(kern *k, const char *p)
{
    if (h_m(p, USB_SAMMLUNG)) return false;
    int n = 0;
    return usb_ordner_sauber(k, p, 0, &n);
}
static void usb_app_teile(kern *k)
{
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        f->UsbAppTeil = false;
        if (f->Ort != ORT_USB_LAUFWERK || !f->NurEinzeln || !f->ToolKachel || f->Jailbreak || f->Kat == 1 || f->PkgArt || f->SmDatei || f->Paket || f->Rot || f->PfadeBasis.n == 0) continue;
        bool ok = true;
        for (int j = 0; j < f->PfadeBasis.n && ok; j++) ok = usb_teil_sauber(k, f->PfadeBasis.e[j]);
        f->UsbAppTeil = ok;
    }
}

/* NEU 1.2 (RAM bei wiederholtem Nachschauen): alles, was die Suche neu anlegt, leeren - bevor der Speicher früherer Suchen frei wird,
 * darf keine dieser Tabellen mehr darauf zeigen. Die Suche legt jede davon ohnehin neu an (suche_funde_innen, kern_appdb.c). */
/* F-042 (.44 29.12.2026 16:22:42, Speicherzugriffsfehler beim Nachschauen; am PC mit AddressSanitizer nachgestellt): die Tabellen, die sich die
 * Suche zwischen ihren Schritten merkt, liegen im Speicher der Suche. Wurde sie abgebrochen, nachdem sie gefüllt waren (Rezept fertig, REZ_AN),
 * gibt die nächste Suche diesen Speicher frei - und fragte beim ersten Ordner unter /data trotzdem die alte Tabelle (rezept_eintrag). Darum
 * beginnt jede Suche ganz ohne sie. Neue Merker dieser Art gehören hierher (test/kern/lauf_abbruch_asan.sh sucht danach). */
static void such_merker_leeren(kern *k)
{
    kern_rezept_aus();                                                                                                      /* rezepte_tools.c */
    PL_PFAD = (sliste){0}; PL_ID = (sliste){0}; PL_TITEL = (sliste){0}; PL_SPST = (sliste){0}; PL_LISTE_OK = false;            /* ablagen.c */
    PL_BIB = mt_neu(false); PL_BIB_GELESEN = false;
    KR_PFAD = (sliste){0}; KR_ID = (sliste){0}; KR_WER = (sliste){0};
    KO_PFAD = (sliste){0}; KO_ID = (sliste){0}; KO_OHNE_ORDNER = (sliste){0}; KO_OHNE_ID = (sliste){0};
    kopf_jb = NULL; kopf_payload = false; BF_WER = NULL; BF_NAME = BF_ID = BF_PFAD = NULL;                                   /* belege.c */
    BE_F = BE_H = NULL; BE_HAT = NULL; BE_N = 0; SELBST = mt_neu(true);
    SID_BEISPIEL = mt_neu(true); VERK_RUFE = (pliste){0}; REST_SPST = mt_neu(true); pkg_sort_sch = NULL;                                                                        /* metadaten.c, pkg_dateisysteme.c */
    k->APP_ROH = ""; k->APP_ART = 0; k->AUFNAHMEN = mt_neu(false); k->AUFN_BILD = mt_neu(false);
}
static void such_daten_leeren(kern *k)
{
    such_merker_leeren(k); k->NPWR_VOLL = false;
    k->bau = (pliste){0}; k->SHARES = (sliste){0}; k->KOMPRIMIERUNG = (sliste){0}; k->AUFGEKLAPPT = (sliste){0}; k->SID_WARNUNG = (sliste){0};
    k->SpielQuellen = (sliste){0}; k->JB_QUELLEN = (sliste){0}; k->APPDB_ZEILEN = (sliste){0};
    /* k->PS4 bleibt: die Suche liest es schon vor dem neuen Erfassen (kern_suche.c pl_fehlt_sicher, kern_appdb.c); es liegt immer im
     * Speicher des Kerns (vor dem Löschen erfasst) oder in dem der gültigen Liste (am Ende der Suche erfasst) - beide bleiben */
    k->PL_SPIELE = (sliste){0}; k->PL_SCHLUESSEL = (sliste){0}; k->PL_ORDNER = (sliste){0}; k->PL_DATEN = (sliste){0};
    k->LINK_CACHE = mt_neu(false); k->LEER_DANACH = mt_neu(true); k->TITEL_CACHE = mt_neu(true); k->NAMEN_CACHE = mt_neu(true);
    k->NPWR_NAMEN = mt_neu(true); k->NPWR_KACHEL = mt_neu(true); k->NPWR_ALLE = mt_neu(true); k->NPWR_NR = mt_neu(true); k->NPWR_GALERIE = mt_neu(true); k->GALERIE_NAMEN = mt_neu(true);
    k->VERKNUEPFT = mt_neu(true); k->VERK_ANDERS = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true); k->INSTALLIERT = mt_neu(true); k->SPIEL_DA = mt_neu(true);
    k->SID_KAPUTT = mt_neu(true); k->SID_GEZAEHLT = mt_neu(true); k->REST_NAMEN = mt_neu(true); k->PROT_NAMEN = mt_neu(true); k->PROT_NPWR = mt_neu(true);
    k->SPST_TITEL = mt_neu(true); k->PKG_NAMEN = mt_neu(true); k->PKG_TRP = mt_neu(true); k->NAMEN_OFFEN = mt_neu(true); k->NPWR_OFFEN = mt_neu(true);
    k->NPWR_PKG = mt_neu(true); k->PKG_TRP_NR = mt_neu(true); k->NPWR_UCP = mt_neu(true); k->BILD_ORT = mt_neu(true); k->BILD_UPD = mt_neu(true);
    k->BILD_PROG = mt_neu(true); k->ELF_BILD_VON = mt_neu(false); k->ELF_KAT_SUM = mt_neu(false); k->ELF_KAT_NAME = mt_neu(false); k->ELF_KAT_STAND = 0;
    k->QuelleInfo = mt_neu(false); k->ORDNER_CACHE = mt_neu(true); k->APPDB = mt_neu(true); k->BIBLIOTHEK = mt_neu(true); k->APPDB_KACHEL = mt_neu(true); k->STORE_KONZEPT = mt_neu(true); k->JB_ELNINO = false;
    kern_groessen_zuruecksetzen(k);   /* Pfad -> Größe (Schlüssel zeigen auf Pfade der Einträge) */
}
/* NEU 1.2 (RAM bei wiederholtem Nachschauen, PS5-Protokoll 16.11.2026: 21 -> 42 -> 63 -> 84 -> 105 MB bei jeweils 196 Einträgen): jede Suche
 * in eigenem Speicher. Bis 1.1 kam alles in den Speicher des Kerns und blieb bis zum Beenden liegen, obwohl jede Suche alles neu anlegt.
 * Frei wird hier der Speicher früherer Suchen - nie der der Suche, aus der die gültige Liste (Funde) stammt: mit ihr arbeiten die
 * Oberfläche, ein laufender Löschlauf (Nachschauen nach dem Löschen) und diese Suche selbst. Außerhalb der Suche (Löschen, Oberfläche,
 * Protokoll) bleibt alles im Speicher des Kerns wie bisher. */
/* NEU 2.0 (Arbeitsplan Punkt 9 d, Original-.24 FW 14.42: 3 Konten -> 3x "Trophäen-Gesamtzähler", 2x "F1 25 – Spielstände" ohne Unterschied):
 * hat die Konsole mehrere Konten, bekommt jeder Eintrag, der ganz in EINEM Konto liegt (/user/home/<Konto>/...), dessen Nummer (sortiert
 * nach der Kennung, bleibt also gleich). Nur Kennungen wie auf der PS5 (8 Hex-Zeichen). Nur Anzeige - nichts an der Auswahl ändert sich. */
static void konten_nummern(kern *k)
{
    sliste homes = s_namen(k->S, "/user/home", false), ids = {0};
    for (int i = 0; i < homes.n; i++) if (h_m(homes.e[i], "^[0-9a-f]{8}$")) sl_add(A, &ids, homes.e[i]);
    for (int i = 1; i < ids.n; i++) for (int j = i; j > 0 && strcmp(ids.e[j - 1], ids.e[j]) > 0; j--) { const char *t = ids.e[j]; ids.e[j] = ids.e[j - 1]; ids.e[j - 1] = t; }
    kern_id_konten(ids.e, ids.n);   /* E-2912-09: im Protokoll steht "Konto 1" statt der Nummer - dieselbe Zählung wie hier */
    if (ids.n < 2) return;
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (f->AufnSpiel && f->Konto) {   /* NEU 2.0 (B5/B10): Konto einer Aufnahme aus Sonys Liste */
            for (int x = 0; x < ids.n; x++) if (!strcmp(ids.e[x], f->Konto)) { f->KontoNr = x + 1; break; }
            continue;
        }
        const char *id = NULL; bool gleich = f->PfadeBasis.n > 0;
        for (int j = 0; j < f->PfadeBasis.n && gleich; j++) {
            htreffer m = h_mt(A, f->PfadeBasis.e[j], "^/user/home/([0-9a-f]{8})/");
            if (!m.ok || (id && strcmp(id, m.gr[1]))) gleich = false; else id = m.gr[1];
        }
        if (!gleich || !id) continue;
        for (int x = 0; x < ids.n; x++) if (!strcmp(ids.e[x], id)) { f->KontoNr = x + 1; f->Konto = ids.e[x]; break; }
    }
}
/* E-2912-08 (da_Chris86 29.12.2026 20:11: "Damit der User weiß, okay, die Sicherung gehört dem und dem"): der Ordner der Sicherung steht nicht mehr als
 * eine Zeile da, sondern je Konsole und Konto - mit den Dateien, die wirklich dazugehören, also mit echter Größe. Alles bleibt gesperrt wie bisher
 * (kern_sicherung_pfad). Ist eine Inhaltsliste nicht lesbar oder sehr lang, bleibt der Ordner dieser Konsole eine Zeile. */
#define SICH_PFADE_MAX 3000
/* E-2912-09: Aufnahmen aus einer Sicherung vor dem 26.12.2026 nennen kein Konto. Liegen alle ihre Bilder und Videos noch auf dieser PS5 und nennt Sonys
 * Liste für alle dasselbe Konto, ist es dieses - sonst NULL. Nur Anzeige: beim Zurückholen gilt weiter die Regel dort (aufn_alt_konto_weg) */
static const char *aufnahmen_konto(const mtab *da, const si_eintrag *e)
{
    const char *ko = NULL;
    for (int j = 0; j < e->s[0].dn; j++) {
        const si_datei *d = &e->s[0].d[j]; const char *p = d->pfad;
        if (d->ordner || !p || strstr(p, "/_") || (strncmp(p, "/user/av_contents/photo/", 24) && strncmp(p, "/user/av_contents/video/", 24)) || !h_m(p, "(?i)\\.(jpe?g|png|jxr|mp4|webm)$")) continue;
        const char *x = mt_hole(da, p); if (!x || (ko && strcmp(ko, x))) return NULL;
        ko = x;
    }
    return ko;
}
static void sich_konsole(kern *k, const eintrag *f, const char *o, const char *name, bool eigene, int nr, pliste *neu)
{
    enum { SG_APPS = 0, SG_AUFN, SG_KONTO, SG_MAX = 34 };   /* erst die Apps (und was zu keinem Konto gehört), dann Aufnahmen ohne Kontoangabe, dann die Konten */
    typedef struct { const char *konto, *name, *id; sliste p, was; int n; long long zeit; } sgr;
    sgr g[SG_MAX]; int gn = SG_KONTO; memset(g, 0, sizeof g);
    arena *t = arena_neu(); volatile bool gelesen = false; const char *volatile geraet = "";
    VERSUCHE {
        const unsigned char *d = NULL; size_t n = 0; si_inhalt in; const char *grund = NULL; memset(&in, 0, sizeof in);
        antwort r = k->S->z->lies(k->S->z, t, VERB(t, o, "/inhalt.json"), &d, &n);
        sliste st = s_namen(k->S, VERB(t, o, "/staende"), false);
        if (r.code == 226 && d && n > 0 && n < (size_t)64 << 20 && st.n <= SICH_PFADE_MAX && kern_sicherung_lesen_n(t, (const char *)d, n, &in, &grund)) {
            mtab da = mt_neu(true), ab = mt_neu(true);   /* ab: Ablage in der Inhaltsliste (staende/X.tar) -> ihre Dateien (X.tar.001, .002 ... - ablauf_sichern.c) */
            for (int i = 0; i < st.n; i++) {
                const char *nm = st.e[i], *tar = strstr(nm, ".tar"), *a; size_t nl = strlen(nm); sliste *q;
                if (nl > 5 && !strcmp(nm + nl - 5, ".ps5c")) continue;   /* unfertig: gehört zu keinem Stand */
                a = VERB(t, "staende/", tar ? a_kopie_n(t, nm, (size_t)(tar - nm) + 4) : nm);
                if (!(q = mt_hole(&ab, a))) { q = a_hole(t, sizeof *q); mt_setze(t, &ab, a, q); }
                sl_add(t, q, nm);
            }
            /* E-2912-09: Trophäen-Listen zählen bei dem Konto, das die Trophäen dazu hat (np: Listen-Nummer bzw. Spiel -> Konto, "*" = mehrere) */
            mtab np = mt_neu(true), aufn = mt_neu(true); bool aufn_da = false;
            for (int i = 0; i < in.n; i++) {
                const si_eintrag *e = &in.e[i]; const char *ko = kern_sicherung_konto(t, e), *x;
                if (!ko && e->kat == 4 && eigene) aufn_da = true;
                if (!ko || e->kat != 3) continue;
                for (const char *p = strstr(e->schluessel, "/NPWR"); p; p = strstr(p + 1, "/NPWR")) { const char *w = a_kopie_n(t, p + 1, strcspn(p + 1, "/|")); x = mt_hole(&np, w); mt_setze(t, &np, w, (void *)(x && strcmp(x, ko) ? "*" : ko)); }
                if (e->block && e->block[0] && strstr(e->schluessel, "/NPWR")) { const char *w = VERB(t, "S:", e->block); x = mt_hole(&np, w); mt_setze(t, &np, w, (void *)(x && strcmp(x, ko) ? "*" : ko)); }
            }
            if (aufn_da) for (int i = 0; i < k->Funde.n; i++) { const eintrag *x = k->Funde.e[i]; if (x->AufnSpiel && x->Konto) for (int j = 0; j < x->PfadeBasis.n; j++) mt_setze(t, &aufn, x->PfadeBasis.e[j], (void *)x->Konto); }
            for (int i = 0; i < in.n; i++) {
                const si_eintrag *e = &in.e[i]; const char *ko = kern_sicherung_konto(t, e), *zus = ""; int q = SG_APPS;
                if (!ko && e->kat == 3) {
                    const char *p = strstr(e->schluessel, "/NPWR"), *x = p ? mt_hole(&np, a_kopie_n(t, p + 1, strcspn(p + 1, "/|"))) : NULL;
                    if (p && !x && e->block) x = mt_hole(&np, VERB(t, "S:", e->block));   /* zweite Liste desselben Spiels ohne eigenen Fortschritt */
                    if (x && strcmp(x, "*")) ko = x; else zus = T(" (Trophäen-Liste)", " (trophy list)");
                }
                if (!ko && e->kat == 4 && e->sn > 0 && !(ko = aufnahmen_konto(&aufn, e))) q = SG_AUFN;
                if (ko) {
                    for (q = SG_KONTO; q < gn && strcmp(g[q].konto, ko); q++) { }
                    if (q == gn) { if (gn < SG_MAX) g[gn++].konto = a_kopie(A, ko); else q = SG_APPS; }
                }
                g[q].n++;
                if (e->block && e->block[0] && g[q].was.n < 9) {
                    const char *bl = e->block, *weg[] = { ", nicht mehr auf der Konsole", ", no longer on the console", T(", nicht mehr auf der Konsole", ", no longer on the console") };   /* Stand beim Sichern - hier ohne Belang */
                    for (int j = 0; j < 3; j++) { const char *w = strstr(bl, weg[j]); if (w && !w[strlen(weg[j])]) { bl = a_kopie_n(t, bl, (size_t)(w - bl)); break; } }
                    bl = VERB(t, bl, zus); if (!h_hat(&g[q].was, bl)) sl_add(A, &g[q].was, a_kopie(A, bl));
                }
                for (int s = 0; s < e->sn; s++) {
                    if (e->s[s].zeit > g[q].zeit) g[q].zeit = e->s[s].zeit;
                    const sliste *dt = e->s[s].ablage && e->s[s].ablage[0] ? mt_hole(&ab, e->s[s].ablage) : NULL;
                    for (int j = 0; dt && j < dt->n; j++) {
                        if (mt_hat(&da, dt->e[j])) continue;
                        mt_setze(t, &da, dt->e[j], (void *)1); sl_add(A, &g[q].p, VERB(A, o, "/staende/", dt->e[j]));
                    }
                }
            }
            {   /* was in keiner Inhaltsliste steht (Bilder, Liste, Reste eines Laufs), gehört zu keinem Konto */
                sliste xs = s_namen(k->S, o, false);
                for (int i = 0; i < xs.n; i++) if (!st.n || strcmp(xs.e[i], "staende")) sl_add(A, &g[SG_APPS].p, VERB(A, o, "/", xs.e[i]));
                for (int i = 0; i < st.n; i++) if (!mt_hat(&da, st.e[i])) sl_add(A, &g[SG_APPS].p, VERB(A, o, "/staende/", st.e[i]));
            }
            for (int q = SG_KONTO; q < gn; q++) {   /* Name und Account-ID: aus der Sicherung, bei dieser PS5 der heutige Wert */
                const si_konto *kd = kern_sicherung_konto_daten(&in, g[q].konto); const char *na = kd ? kd->name : NULL, *id = kd ? kd->id : NULL, *x;
                if (eigene && kern_konto_name && (x = kern_konto_name(g[q].konto)) && x[0]) na = x;
                if (eigene && kern_konto_kennung && (x = kern_konto_kennung(t, g[q].konto))) id = x;
                g[q].name = na ? a_kopie(A, na) : NULL; g[q].id = id ? a_kopie(A, id) : NULL;
            }
            {   const char *ty = in.modell ? kern_modell_typ(t, in.modell) : "", *re = ty && ty[0] ? kern_modell_reihe(ty, kern_modell_digital(t, in.modell)) : "", *fw = in.firmware && h_m(in.firmware, "^\\d{1,2}\\.\\d{2}$") ? in.firmware : "";
                geraet = VERB(A, re ? re : "", re && re[0] && fw[0] ? " · " : "", fw); }
            gelesen = true;
        }
    } FANGE { if (ausn_art == AUSN_ABBRUCH) { arena_frei(t); WEITERWERFEN(); } gelesen = false; } ENDE_VERSUCHE;
    arena_frei(t);
    if (!gelesen) { memset(g, 0, sizeof g); gn = SG_KONTO; g[SG_APPS].p = L1(A, o); }
    for (int i = SG_KONTO + 1; i < gn; i++) for (int j = i; j > SG_KONTO && strcmp(g[j - 1].konto, g[j].konto) > 0; j--) { sgr x = g[j]; g[j] = g[j - 1]; g[j - 1] = x; }
    for (int i = 0, teil = 0; i < gn; i++) {   /* Konten zuerst, dann die Apps, dann Aufnahmen ohne Kontoangabe */
        int x = i < gn - SG_KONTO ? i + SG_KONTO : i - (gn - SG_KONTO); const sgr *q = &g[x]; if (!q->p.n) continue;
        eintrag *e = a_hole(A, sizeof *e); *e = *f;
        sich_teil *s = a_hole(A, sizeof *s); s->ordner = a_kopie(A, name); s->wo = a_kopie(A, o); s->eigene = eigene; s->art = !gelesen ? SICH_GANZ : x == SG_APPS ? SICH_APPS : x == SG_AUFN ? SICH_AUFN : SICH_KONTO;
        s->konto = q->konto; s->name = q->name; s->id = q->id; s->geraet = geraet; s->n = q->n; s->zeit = q->zeit; s->folge = neu->n > 0;
        s->inhalt = ""; for (int j = 0; j < q->was.n; j++) s->inhalt = j == 8 ? VERB(A, s->inhalt, " …") : VERB(A, s->inhalt, j ? ", " : "", q->was.e[j]);
        e->Sich = s; e->Pfade = q->p; e->PfadeBasis = sl_kopie(A, &q->p);
        const char *w = strstr(f->TextBasis, "PS5-Cleanup-Sicherung"), *zu = a_fmt(A, T(" (Konsole %d, Teil %d)", " (console %d, part %d)"), nr, ++teil);   /* Protokoll: ohne Namen und Kennung */
        if (w) { const char *z = w += strlen("PS5-Cleanup-Sicherung"); if (*z == '/' && !strncmp(z + 1, name, strlen(name))) z += 1 + strlen(name); e->Text = e->TextBasis = VERB(A, a_kopie_n(A, f->TextBasis, (size_t)(w - f->TextBasis)), zu, z); }
        pl_add(A, neu, e);
    }
}
static void sicherung_teile(kern *k)
{
    static const char SO[] = "/PS5-Cleanup-Sicherung"; int nr_m = 0;   /* nr_m: Konsolen auf M.2/erweitertem Speicher (dort klappt merke_ext_ordner den Ordner auf) */
    for (int i = 0; i < k->Funde.n; i++) {
        const eintrag *f = k->Funde.e[i]; const char *w = f->PfadeBasis.n == 1 ? f->PfadeBasis.e[0] : NULL, *en = w ? strrchr(w, '/') : NULL;
        if (!en || !f->Gesperrt || f->Sich || !kern_sicherung_pfad(w) || !f->TextBasis) continue;
        size_t vor = (size_t)(en - w); bool ganz = !strcmp(en, SO), eine = !ganz && vor >= strlen(SO) && !strncmp(en - strlen(SO), SO, strlen(SO)) && h_m(en + 1, "^PS5(?:-[0-9A-Za-z]{1,32})?$");
        if (!ganz && !eine) continue;
        const char *eig = kern_konsole_kennung ? kern_konsole_kennung(A) : NULL; if (!eig || !eig[0]) eig = "PS5";
        pliste neu = {0}; int nr = 0; sliste os = {0}, rest = {0};
        if (eine) sich_konsole(k, f, w, a_kopie(A, en + 1), !strcmp(en + 1, eig), ++nr_m, &neu); else os = s_namen(k->S, w, false);
        for (int j = 0; j < os.n; j++) if (h_m(os.e[j], "^PS5(?:-[0-9A-Za-z]{1,32})?$")) sich_konsole(k, f, VERB(A, w, "/", os.e[j]), os.e[j], !strcmp(os.e[j], eig), ++nr, &neu); else sl_add(A, &rest, VERB(A, w, "/", os.e[j]));
        if (!neu.n) continue;
        if (rest.n) { eintrag *e = neu.e[neu.n - 1]; for (int j = 0; j < rest.n; j++) { sl_add(A, &e->Pfade, rest.e[j]); sl_add(A, &e->PfadeBasis, rest.e[j]); } }
        pliste l = {0};
        for (int j = 0; j < i; j++) pl_add(A, &l, k->Funde.e[j]);
        for (int j = 0; j < neu.n; j++) pl_add(A, &l, neu.e[j]);
        for (int j = i + 1; j < k->Funde.n; j++) pl_add(A, &l, k->Funde.e[j]);
        k->Funde = l; i += neu.n - 1;
    }
}
/* NEU 2.0 (O3, Test .24 25.12.2026 "Alles bereinigen"): die Merkdatei .kstuff_noautomount, mit der ShadowMount kstuff vom Einhängen abhält,
 * geht mit den Einstellungen von ShadowMount (/user/data/shadowmount) - nur in deren Löschliste (Pfade), nicht in PfadeBasis: so bleiben
 * Anzeige, Gruppierung unter der Kachel und Sicherung unverändert (zwei frühere Wege verworfen: eigener Pfad im Eintrag zerstörte die
 * Gruppierung, Löschen außerhalb eines Eintrags verstößt gegen "nur Gewähltes"). Allein angeboten wird sie nie (einhaengeordner). */
static void sm_merkdatei_anhaengen(kern *k)
{
    static const char mk[] = "/user/data/.kstuff_noautomount";
    if (!da_ruhig(k, mk)) return;
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (f->Gesperrt || f->PfadeBasis.n < 1 || strcmp(f->PfadeBasis.e[0], "/user/data/shadowmount") != 0) continue;
        if (!h_hat(&f->Pfade, mk)) sl_add(A, &f->Pfade, mk);
        return;
    }
}
/* NEU 2.0 (Durchsicht 29.12.2026, Prüfung 768 P3-2): der Reiter "Zurückholen" geht auch gleich nach dem Start, ohne Nachschauen. Dann war die Zuordnung
 * Trophäen-Liste -> Spiel leer: ein offenes Spiel, dessen Trophäen zurückkommen, wurde nicht bemerkt, und die zweite Liste eines installierten Spiels
 * blieb in der Sicherung. Dieselben npbind.dat wie in suche_funde_innen, nur lesen. Spiele auf dem erweiterten Speicher ohne npbind.dat (dort liest das Nachschauen
 * die PKG) fehlen auf diesem Weg. false = etwas war nicht lesbar (Prüfung 769 P3-4: ein Spiel hält die übrigen nicht auf) */
bool kern_npwr_ohne_suche(kern *k)
{
    if (k->NPWR_VOLL && k->NPWR_KACHEL.n) return true;   /* Prüfung 776 P2-1: nach einem Abbruch mitten in der Zuordnung ist sie nur halb - neu lesen */
    k->NPWR_ALLE = mt_neu(true);
    volatile bool alles = true; sliste l = {0};
    VERSUCHE { l = s_namen(k->S, SYS_META, true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); alles = false; } ENDE_VERSUCHE;
    for (volatile int i = 0; i < l.n; i++) {
        const char *id = l.e[i]; static const char *const subs[3] = { "trophy2/", "trophy/", "" };
        if (!h_m(id, "^[A-Z]{4}\\d{5}$") || h_like(id, "NPXS*")) continue;
        VERSUCHE {
            bool da = false;
            for (int s = 0; s < 3 && !da; s++) {
                sliste ms = r_alle(A, s_text(k->S, VERB(A, SYS_META "/", id, "/", subs[s], "npbind.dat")), "NPWR\\d{5}_\\d{2}");
                for (int j = 0; j < ms.n; j++) npwr_dazu(k, ms.e[j], id);
                da = ms.n > 0;
            }
            /* keine Liste gefunden: gibt es keine npbind.dat (App ohne Trophäen, auch eine leere) oder ließ sie oder ihr Ordner sich nicht lesen?
             * (Prüfung 771 P3-3, 772 P3-2/P3-3) */
            for (int s = 0; s < 3 && !da && alles; s++) {
                const char *o = s == 2 ? VERB(A, SYS_META "/", id) : a_kopie_n(A, VERB(A, SYS_META "/", id, "/", subs[s]), strlen(SYS_META) + 1 + strlen(id) + strlen(subs[s]));
                sliste n = s_namen(k->S, o, true); const unsigned char *d; size_t dn;   /* fehlt der Ordner, ist die Liste leer; nicht lesbar wirft */
                if (h_hat(&n, "npbind.dat") && !s_bytes(k->S, VERB(A, o, "/npbind.dat"), &d, &dn)) alles = false;
            }
        } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); alles = false; } ENDE_VERSUCHE;
    }
    return alles;
}
/* Name zu einer Kennung aus Sonys Angaben - ohne die Tabellen der Suche zu füllen; wirft nie (wird auch mitten beim Schließen eines Spiels gerufen) */
const char *kern_name_zu_kennung(kern *k, arena *a, const char *id)
{
    const char *volatile n = ""; const char *const roh = k->APP_ROH; const int art = k->APP_ART;
    VERSUCHE { const char *t = app_titel_lesen(k, id); n = t ? a_kopie(a, t) : ""; } FANGE { n = ""; } ENDE_VERSUCHE;
    k->APP_ROH = roh; k->APP_ART = art;
    return n;
}
bool kern_alte_suchen_frei(kern *k)   /* kern.h (F-109) */
{
    if (!__atomic_load_n(&k->FUNDE_GUELTIG, __ATOMIC_ACQUIRE) || !k->FUNDE_A) return false;
    int m = 0, n = k->SUCH_N;
    for (int i = 0; i < n; i++) { if (k->SUCH_A[i] == k->FUNDE_A) k->SUCH_A[m++] = k->SUCH_A[i]; else arena_frei(k->SUCH_A[i]); }
    k->SUCH_N = m;
    return m < n;
}
void kern_suche_funde(kern *k)
{
    arena *const basis = k->a, *const s_alt = k->S->a;
    const char *const lf = k->S->letzter_fehler;
    void *const fe = k->Funde.e;
    __atomic_store_n(&k->FUNDE_GUELTIG, false, __ATOMIC_RELEASE);   /* Prüfung 786: als Erstes, noch bevor der Speicher alter Suchen frei wird */
    such_daten_leeren(k);
    int m = 0;
    for (int i = 0; i < k->SUCH_N; i++) { if (k->SUCH_A[i] == k->FUNDE_A) k->SUCH_A[m++] = k->SUCH_A[i]; else arena_frei(k->SUCH_A[i]); }
    k->SUCH_N = m;
    arena *const neu = arena_neu();
    k->SUCH_A[k->SUCH_N++] = neu;
    k->a = neu; k->S->a = neu;
    zugriff_groessen_spaeter(true);   /* NEU 2.1 (G1) */
    s_merken(k->S, true);   /* NEU 1.2 (Leistung): jede Ordnerliste während dieser Suche nur einmal lesen (Speicher der Suche) */
    basis_wo_setzen("Nachschauen", "scan", NULL);   /* NEU 1.8 */
    VERSUCHE { suche_funde_innen(k); konten_nummern(k); sicherung_teile(k); sm_merkdatei_anhaengen(k); aufnahme_bloecke(k); spielstand_bloecke(k); }   /* O3 */   /* NEU 2.0 (Punkt 9 d) */
    FANGE {
        s_merken(k->S, false); zugriff_groessen_spaeter(false);
        k->a = basis; k->S->a = s_alt;
        if (k->S->letzter_fehler != lf) k->S->letzter_fehler = a_kopie(basis, k->S->letzter_fehler ? k->S->letzter_fehler : "");
        if (k->Funde.e != fe) k->FUNDE_A = neu;   /* die Liste stammt schon aus dieser Suche */
        k->FUNDE_NR++;
        WEITERWERFEN();
    } ENDE_VERSUCHE;
    s_merken(k->S, false); zugriff_groessen_spaeter(false);
    k->a = basis; k->S->a = s_alt;
    if (k->S->letzter_fehler != lf) k->S->letzter_fehler = a_kopie(basis, k->S->letzter_fehler ? k->S->letzter_fehler : "");
    k->FUNDE_A = neu; k->FUNDE_NR++;
    /* F-057 (30.12.2026): erst hier, wenn wirklich alles durch ist. Bis dahin stand es am Ende von suche_funde_innen - die Schritte danach (Sicherungen, Aufnahmen,
     * Spielstände) tauschen die Liste noch einmal aus, während die Oberfläche sie für "Wusstest du?" schon las */
    k->funde_verbindung_nr = k->verbindung_nr;  /* FUNDE_IP = S.Ftp.Ip + ":" + S.Ftp.Port (Suche.cs:765) - fehlte bis 25.10.2026, siehe ABWEICHUNGEN A10 */
    __atomic_store_n(&k->FUNDE_GUELTIG, true, __ATOMIC_RELEASE);
}

