/* PS5 Cleanup - Abgleich vor/nach dem Löschen: "sonst nichts verändert"
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * NEU 1.6 (Fundament, da_Chris86 06.12.2026: "Wenn bei einem Nutzer etwas nicht geht, muss PS5 Cleanup als Ursache sicher ausgeschlossen
 * werden können." / "Es muss nachweisbar sein."): Unmittelbar vor dem ersten Löschen und am Ende des Löschlaufs merkt sich PS5 Cleanup
 *   - die Ordner in den Programm- und Spielbereichen (eine Ebene: app, patch, addcont, data, data/homebrew, /system_ex/app - intern,
 *     M.2 und USB-Erweiterung) und
 *   - die Titel in Sonys Titel-Liste (app.db, nur lesen - derselbe Leseweg wie beim Nachschauen).
 * Danach wird verglichen: Was fehlt, muss zu einem gewählten Eintrag dieses Laufs gehören: derselbe Pfad,
 * darunter, ein leerer Ordner darüber, oder die Kennung seiner Kachel (Sonys Deinstallation nimmt app/patch/addcont mit). Alles andere
 * steht als "NICHT gewählt, trotzdem weg" im Protokoll; neu Entstandenes als Hinweis.
 * NUR LESEN - hier wird nichts verändert und nichts entschieden. Die Vergleichsregel steht in kern_abgleich_vergleich (auch für Tests).
 */
#include "kern.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define A (k->a)

static const char *const WURZELN[] = {
    "/user/app", "/user/patch", "/user/addcont", "/user/data", "/user/data/homebrew", "/system_ex/app",
    M2 "/user/app", M2 "/user/patch", M2 "/user/addcont", M2 "/user/data", M2 "/user/data/homebrew",
    USB_ERW "/user/app", USB_ERW "/user/patch", USB_ERW "/user/addcont", USB_ERW "/user/data", USB_ERW "/user/data/homebrew", NULL };
#define ABGLEICH_ZEILEN_MAX 30

static __thread mtab *titel_ziel;
static __thread kern *titel_k;
static void titel_zeile(kern *k, const char *titel, const char *feld, const char *wert)
{
    (void)k; (void)wert;
    if (!titel_ziel || !titel || !feld || strcmp(feld, "APPDB") != 0) return;
    mt_setze(titel_k->a, titel_ziel, a_kopie(titel_k->a, titel), (void *)1);
}

/* NEU 2.1 (D1, 16 Protokolle "Abgleich nur teilweise möglich"): ein Bereich, den es nicht mehr gibt, ist nicht "nicht lesbar" - geht mit dem letzten Homebrew
 * auch der leere Ordner /user/data/homebrew weg, ist alles darin geprüft: weg. Nur wenn der Ordner darüber lesbar ist und ihn nicht mehr nennt; bei einem
 * abgezogenen Laufwerk fehlt auch der Ordner darüber, dann bleibt es bei "nicht prüfbar". Prüfung 797 P3-3: der Einhängepunkt selbst (/mnt/usb0) bleibt
 * beim Abziehen stehen und ist dann leer - ein leerer sagt nichts, außer vorher lag dort nur Gewähltes (AB_NURWAHL, Prüfung 798 P3-2). */
static bool laufwerk_wurzel(const char *p) { return !strncmp(p, "/mnt/", 5) && p[5] && !strchr(p + 5, '/'); }
static bool laufwerk_leer(kern *k, const char *ordner, const dliste *l) { return l->n == 0 && laufwerk_wurzel(ordner) && !mt_hat(&k->AB_NURWAHL, ordner); }
static bool bereich_weg(kern *k, const char *p)
{
    const char *s = strrchr(p, '/'); if (!s || s == p) return false;
    dliste *volatile l = NULL;
    const char *darueber = a_kopie_n(k->S->a, p, (size_t)(s - p));
    VERSUCHE { l = s_liste(k->S, darueber, false); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l || laufwerk_leer(k, darueber, l)) return false;
    for (int j = 0; j < l->n; j++) if (l->e[j].name && !strcmp(l->e[j].name, s + 1)) return false;
    return true;
}
/* Fingerabdruck: Ordner (volle Pfade) und Titel. true = Titel-Liste gelesen (sonst wird sie nicht verglichen) */
static bool fingerabdruck(kern *k, mtab *ordner, mtab *titel, mtab *lesbar, int *wurzeln)
{
    *ordner = mt_neu(false); *titel = mt_neu(true); *lesbar = mt_neu(false); *wurzeln = 0;
    /* NEU 2.0 (B11, .24 25.12.2026: nach gelöschter GT7-Trophäe stand "0 wie gewählt entfernt"): auch Trophäen, Spielstände und
     * Aufnahmen gehören in den Abgleich - je Konto unter /user/home/<Konto> (8 Hex-Zeichen), dazu Sonys gemeinsame Trophäen-Listen */
    sliste wl = {0};
    for (int i = 0; WURZELN[i]; i++) sl_add(A, &wl, WURZELN[i]);
    static const char *const GEMEINSAM[] = { "/user/trophy/conf", "/user/trophy2/nobackup/conf", "/user/np_uds/nobackup/conf",
                                             "/user/av_contents/photo/NPXS40087", "/user/av_contents/video/NPXS40087", NULL };
    for (int i = 0; GEMEINSAM[i]; i++) sl_add(A, &wl, GEMEINSAM[i]);
    {
        arena *alt = k->S->a, *t = arena_neu(); k->S->a = t;
        dliste *volatile hl = NULL;
        VERSUCHE { hl = s_liste(k->S, "/user/home", false); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) { k->S->a = alt; arena_frei(t); WEITERWERFEN(); } hl = NULL; } ENDE_VERSUCHE;
        static const char *const JE_KONTO[] = { "savedata", "savedata_prospero", "trophy2/nobackup/data", NULL };
        for (int j = 0; hl && j < hl->n; j++) {
            const datei *d = &hl->e[j];
            if (!d->name || strlen(d->name) != 8 || strspn(d->name, "0123456789abcdef") != 8) continue;
            for (int q = 0; JE_KONTO[q]; q++) sl_add(A, &wl, VERB(A, "/user/home/", d->name, "/", JE_KONTO[q]));
        }
        k->S->a = alt; arena_frei(t);
    }
    for (int i = 0; i < wl.n; i++) {
        const char *WURZEL = wl.e[i];
        arena *alt = k->S->a, *t = arena_neu(); const char *vorher = k->S->letzter_fehler;
        k->S->a = t;
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, WURZEL, false); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) { k->S->a = alt; arena_frei(t); WEITERWERFEN(); } l = NULL; } ENDE_VERSUCHE;
        if (l) {
            (*wurzeln)++;
            mt_setze(A, lesbar, WURZEL, (void *)1);
            for (int j = 0; j < l->n; j++) {
                const datei *d = &l->e[j];
                if (!d->name || !d->name[0] || d->name[0] == '.' || d->ist_link) continue;
                mt_setze(A, ordner, VERB(A, WURZEL, "/", d->name), (void *)1);
            }
        }
        else if (bereich_weg(k, WURZEL)) mt_setze(A, lesbar, WURZEL, (void *)1);   /* NEU 2.1 (D1) */
        if (k->S->letzter_fehler != vorher) k->S->letzter_fehler = a_kopie(alt, k->S->letzter_fehler ? k->S->letzter_fehler : "");
        k->S->a = alt; arena_frei(t);
    }
    if (!k->appinfo_lesen) return false;
    titel_ziel = titel; titel_k = k;
    volatile bool ok = true;
    k->APPDB_FEHLER = false;   /* Codex 611 (P2): die Plattform meldet, wenn app.db nur teilweise gelesen wurde */
    VERSUCHE { k->appinfo_lesen(k, titel_zeile); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) { titel_ziel = NULL; WEITERWERFEN(); } ok = false; } ENDE_VERSUCHE;
    titel_ziel = NULL;
    return ok && !k->APPDB_FEHLER && titel->n > 0;
}

static bool unter(const char *p, const char *wurzel)   /* p == wurzel oder darunter */
{
    size_t l = strlen(wurzel);
    return !strncmp(p, wurzel, l) && (p[l] == 0 || p[l] == '/');
}
static const char *letzter_teil(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static bool hat_teil(const char *p, const char *teil)    /* "teil" als ganzer Pfadteil in p (Groß/klein egal) */
{
    size_t l = strlen(teil);
    for (const char *s = p; (s = strcasestr(s, teil)) != NULL; s++)
        if ((s == p || s[-1] == '/') && (s[l] == 0 || s[l] == '/')) return true;
    return false;
}
static bool unter(const char *p, const char *wurzel);
/* Codex 611 (P2): Für Ordner der ersten Ebene, die nur ÜBER einem gewählten Pfad liegen (z. B. /user/data/toolx bei gewähltem
 * /user/data/toolx/cache), merkt sich der Fingerabdruck vorher zusätzlich ihren Inhalt (eine Ebene). Verschwindet so ein Ordner,
 * zählt das nur als erwartet, wenn alles darin selbst gewählt war oder über einem gewählten Pfad lag. */
static void kinder_merken(kern *k, const mtab *ordner, const pliste *gewaehlt, mtab *kinder)
{
    *kinder = mt_neu(false);
    for (int i = 0; i < ordner->n; i++) {
        const char *p = ordner->e[i].k; bool drueber = false;
        for (int g = 0; !drueber && gewaehlt && g < gewaehlt->n; g++) {
            const eintrag *f = gewaehlt->e[g];
            for (int j = 0; j < f->Pfade.n && !drueber; j++) { const char *q = f->Pfade.e[j]; if (q && unter(q, p) && strcmp(q, p)) drueber = true; }
        }
        if (!drueber) continue;
        arena *alt = k->S->a, *t = arena_neu(); const char *vorher = k->S->letzter_fehler;
        k->S->a = t;
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, p, false); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) { k->S->a = alt; arena_frei(t); WEITERWERFEN(); } l = NULL; } ENDE_VERSUCHE;
        for (int j = 0; l && j < l->n; j++)
            if (l->e[j].name && l->e[j].name[0] && strcmp(l->e[j].name, ".") && strcmp(l->e[j].name, ".."))
                mt_setze(A, kinder, VERB(A, p, "/", l->e[j].name), (void *)1);
        if (!l) mt_setze(A, kinder, VERB(A, p, "/?"), (void *)1);   /* Inhalt nicht lesbar - dann nie "erwartet" */
        if (k->S->letzter_fehler != vorher) k->S->letzter_fehler = a_kopie(alt, k->S->letzter_fehler ? k->S->letzter_fehler : "");
        k->S->a = alt; arena_frei(t);
    }
}
/* Gehört ein verschwundener Ordner zu einem gewählten Eintrag? (Auch ein nur teilweise gelöschter Eintrag darf Teile verlieren -
 * Testlauf leersammel: 2 von 3 leeren Einhängeordnern entfernt. Darum zählt die Auswahl, nicht nur das vollständig Gelöschte.) */
static int erwartet_ordner(const pliste *geloescht, const char *p)   /* 0 nein, 1 gewählt (oder darunter/Kachel), 2 nur Ordner darüber */
{
    int r = 0;
    for (int i = 0; geloescht && i < geloescht->n; i++) {
        const eintrag *f = geloescht->e[i];
        const sliste *L[2] = { &f->Pfade, &f->PfadeBasis };
        for (int a = 0; a < 2; a++)
            for (int j = 0; j < L[a]->n; j++) {
                const char *q = L[a]->e[j];
                if (!q || !q[0]) continue;
                if (unter(p, q)) return 1;     /* der Pfad selbst oder darunter */
                if (unter(q, p)) r = 2;        /* ein Ordner darüber */
            }
        if (f->KachelId && f->KachelId[0] && !strcasecmp(letzter_teil(p), f->KachelId)) return 1;   /* Sonys Deinstallation */
    }
    return r;
}
/* Ordner darüber verschwunden: war alles darin gewählt oder selbst über Gewähltem? (Inhalt vorher in kinder) */
static const char *ungewaehltes_darin(const mtab *kinder, const pliste *geloescht, const char *p)
{
    if (!kinder) return NULL;
    for (int i = 0; i < kinder->n; i++) {
        const char *c = kinder->e[i].k;
        if (!unter(c, p) || !strcmp(c, p)) continue;
        if (erwartet_ordner(geloescht, c) == 0) return c;
    }
    return NULL;
}
static bool erwartet_titel(const pliste *geloescht, const char *id)
{
    for (int i = 0; geloescht && i < geloescht->n; i++) {
        const eintrag *f = geloescht->e[i];
        if (f->KachelId && !strcasecmp(f->KachelId, id)) return true;
        for (int j = 0; j < f->Pfade.n; j++) if (f->Pfade.e[j] && hat_teil(f->Pfade.e[j], id)) return true;
    }
    return false;
}

static bool bereich_lesbar(arena *a, const mtab *lesbar, const char *p)
{
    if (!lesbar) return true;
    const char *s = strrchr(p, '/');
    return s && mt_hat(lesbar, a_kopie_n(a, p, (size_t)(s - p)));
}
kern_abgleich_ergebnis kern_abgleich_vergleich(arena *a, const mtab *ov, const mtab *on, const mtab *lesbar_nachher, const mtab *kinder_vorher,
                                               const mtab *tv, const mtab *tn, bool titel_ok, const pliste *geloescht)
{
    kern_abgleich_ergebnis r = {0};
    for (int i = 0; i < ov->n; i++) {
        const char *p = ov->e[i].k;
        if (mt_hat(on, p)) continue;
        if (!bereich_lesbar(a, lesbar_nachher, p)) { r.nicht_pruefbar++; continue; }   /* nachher nicht lesbar - kein Beweis, dass es fehlt */
        int e = erwartet_ordner(geloescht, p);
        const char *u = e == 2 ? ungewaehltes_darin(kinder_vorher, geloescht, p) : NULL;
        if (e == 1 || (e == 2 && !u)) { r.erwartet++; continue; }
        r.unerwartet++;
        if (r.zeilen.n < ABGLEICH_ZEILEN_MAX) sl_add(a, &r.zeilen, u ? VERB(a, "WEG ", p, TP(" (darin war auch Ungewähltes: ", " (it also held unselected: "), letzter_teil(u), ")")
                                                                   : VERB(a, "WEG ", p));
    }
    for (int i = 0; i < on->n; i++) {
        const char *p = on->e[i].k;
        if (mt_hat(ov, p)) continue;
        r.neu++; if (r.neu_zeilen.n < ABGLEICH_ZEILEN_MAX) sl_add(a, &r.neu_zeilen, VERB(a, "NEU ", p));
    }
    if (titel_ok) {
        for (int i = 0; i < tv->n; i++) {
            const char *id = tv->e[i].k;
            if (mt_hat(tn, id)) continue;
            if (erwartet_titel(geloescht, id)) { r.erwartet++; continue; }
            r.unerwartet++; if (r.zeilen.n < ABGLEICH_ZEILEN_MAX) sl_add(a, &r.zeilen, VERB(a, "TITEL ", id));
        }
        for (int i = 0; i < tn->n; i++) {
            const char *id = tn->e[i].k;
            if (mt_hat(tv, id)) continue;
            r.neu++; if (r.neu_zeilen.n < ABGLEICH_ZEILEN_MAX) sl_add(a, &r.neu_zeilen, VERB(a, "TITEL ", id));
        }
    }
    return r;
}

/* NEU 2.1 (D2: zwei Aufnahmen gelöscht, im Protokoll "0 wie gewählt entfernt"): Gewähltes, das tiefer liegt als die verglichenen Ordner (eine Aufnahme im Ordner
 * ihres Spiels, eine einzelne Datei), zählte nie mit. Vorher merken, was davon da ist, nachher jedes einzeln nachsehen. */
static const char *ordner_ueber(kern *k, const mtab *ordner, const char *p, bool *selbst)   /* verglichener Ordner, der p enthält oder p ist; NULL = keiner */
{
    *selbst = mt_hat(ordner, p); if (*selbst) return p;
    for (const char *s = strrchr(p, '/'); s && s > p; ) {
        const char *o = a_kopie_n(A, p, (size_t)(s - p)); if (mt_hat(ordner, o)) return o;
        s--; while (s > p && *s != '/') s--;
    }
    return NULL;
}
/* welche dieser Pfade gibt es gerade? Jeder Ordner wird nur einmal gelesen (tausende Aufnahmen liegen in wenigen Ordnern). unklar (darf NULL sein): Pfade,
 * deren Ordner es gibt, der sich aber nicht lesen lässt */
static void vorhandene(kern *k, const mtab *pfade, mtab *da, mtab *unklar)
{
    mtab eltern = mt_neu(false); *da = mt_neu(false); if (unklar) *unklar = mt_neu(false);
    for (int i = 0; i < pfade->n; i++) {
        const char *p = pfade->e[i].k, *s = strrchr(p, '/'); if (!s || s == p) continue;
        const char *o = a_kopie_n(A, p, (size_t)(s - p)); void *w = mt_hat(&eltern, o) ? mt_hole(&eltern, o) : NULL;
        if (!w) {
            arena *alt = k->S->a, *t = arena_neu(); const char *vorher = k->S->letzter_fehler; k->S->a = t;
            dliste *volatile l = NULL; volatile bool weg = false;
            VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) { k->S->a = alt; arena_frei(t); WEITERWERFEN(); } l = NULL; } ENDE_VERSUCHE;
            for (int j = 0; l && j < l->n; j++) if (l->e[j].name) { const char *v = VERB(t, o, "/", l->e[j].name); if (mt_hat(pfade, v)) mt_setze(A, da, a_kopie(A, v), (void *)1); }
            for (const char *q = o; !l && !weg; ) {   /* Ordner nicht lesbar oder weg? Weg ist er, wenn der nächste lesbare darüber ihn nicht mehr nennt */
                if (bereich_weg(k, q)) weg = true;
                else { const char *r = strrchr(q, '/'); if (!r || r - q < 6) break; q = a_kopie_n(t, q, (size_t)(r - q));
                       dliste *volatile m = NULL; VERSUCHE { m = s_liste(k->S, q, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) { k->S->a = alt; arena_frei(t); WEITERWERFEN(); } m = NULL; } ENDE_VERSUCHE;
                       if (m) break; }   /* der darüber ist lesbar und nennt ihn noch: wirklich nicht lesbar */
            }
            k->S->letzter_fehler = vorher; w = (l && !laufwerk_leer(k, o, l)) || weg ? (void *)1 : (void *)2; mt_setze(A, &eltern, o, w);
            k->S->a = alt; arena_frei(t);
        }
        if (w == (void *)2 && unklar) mt_setze(A, unklar, p, (void *)1);
    }
}
static void einzelne_merken(kern *k, const pliste *gewaehlt)
{
    mtab kand = mt_neu(false), da; k->AB_EINZELN = mt_neu(false); k->AB_NURWAHL = mt_neu(false);
    for (int i = 0; gewaehlt && i < gewaehlt->n; i++) {
        const eintrag *f = gewaehlt->e[i];
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j]; bool selbst;
            if (!p || p[0] != '/' || mt_hat(&kand, p)) continue;
            const char *o = ordner_ueber(k, &k->AB_ORDNER, p, &selbst);
            if (!selbst) mt_setze(A, &kand, p, (void *)(o ? o : ""));
        }
    }
    vorhandene(k, &kand, &da, NULL);
    for (int i = 0; i < da.n; i++) mt_setze(A, &k->AB_EINZELN, da.e[i].k, mt_hole(&kand, da.e[i].k));
    mtab gesehen = mt_neu(false);
    for (int i = 0; i < da.n; i++) {   /* Laufwerke, auf denen nur Gewähltes liegt */
        const char *p = da.e[i].k, *s = strrchr(p, '/'), *o = a_kopie_n(A, p, (size_t)(s - p));
        if (!laufwerk_wurzel(o) || mt_hat(&gesehen, o)) continue;
        mt_setze(A, &gesehen, o, (void *)1);
        dliste *volatile l = NULL; const char *vorher = k->S->letzter_fehler;
        VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        k->S->letzter_fehler = vorher;
        bool nur = l != NULL; for (int j = 0; nur && j < l->n; j++) if (l->e[j].name && !mt_hat(&kand, VERB(A, o, "/", l->e[j].name))) nur = false;
        if (nur) mt_setze(A, &k->AB_NURWAHL, o, (void *)1);
    }
}
static int einzelne_weg(kern *k, const mtab *ordner_nachher)   /* so viele sind weg und stecken nicht schon in einem mitgezählten Ordner */
{
    int n = 0; mtab da, unklar; vorhandene(k, &k->AB_EINZELN, &da, &unklar);
    for (int i = 0; i < k->AB_EINZELN.n; i++) {
        const char *o = k->AB_EINZELN.e[i].v, *p = k->AB_EINZELN.e[i].k;
        if (o && o[0] && !mt_hat(ordner_nachher, o)) continue;
        if (!mt_hat(&da, p) && !mt_hat(&unklar, p)) n++;
    }
    return n;
}
void kern_abgleich_vorher(kern *k, const pliste *gewaehlt)
{
    k->AB_OK = false;
    mtab lesbar;
    k->AB_TITEL_OK = fingerabdruck(k, &k->AB_ORDNER, &k->AB_TITEL, &lesbar, &k->AB_WURZELN);
    kinder_merken(k, &k->AB_ORDNER, gewaehlt, &k->AB_KINDER);   /* Codex 611 (P2) */
    einzelne_merken(k, gewaehlt);   /* NEU 2.1 (D2) */
    k->AB_OK = true;
}

void kern_abgleich_nachher(kern *k, const pliste *gewaehlt, bool verbindung_verloren)
{
    if (!k->AB_OK) return;
    k->AB_OK = false;
    if (verbindung_verloren) {   /* nach einem Abriss ist ein Nachher-Bild kein Beweis */
        kern_melde(k, TP("Abgleich vorher/nachher: nicht möglich – die Verbindung zur Konsole ist abgerissen.",
                         "Check before/after: not possible – the connection to the console was lost."));
        return;
    }
    mtab on, tn, lesbar; int w;
    bool tok = fingerabdruck(k, &on, &tn, &lesbar, &w) && k->AB_TITEL_OK;
    kern_abgleich_ergebnis r = kern_abgleich_vergleich(A, &k->AB_ORDNER, &on, &lesbar, &k->AB_KINDER, &k->AB_TITEL, &tn, tok, gewaehlt);
    k->AB_UNERWARTET = r.unerwartet;
    r.erwartet += einzelne_weg(k, &on);   /* NEU 2.1 (D2) */
    const char *was = tok ? a_fmt(A, TP("%d Ordner in %d Bereichen und %d Titel in Sonys Titel-Liste", "%d folders in %d areas and %d titles in Sony's title list"),
                                  k->AB_ORDNER.n, k->AB_WURZELN, k->AB_TITEL.n)
                          : a_fmt(A, TP("%d Ordner in %d Bereichen (Sonys Titel-Liste nicht lesbar – nicht verglichen)", "%d folders in %d areas (Sony's title list not readable – not compared)"),
                                  k->AB_ORDNER.n, k->AB_WURZELN);
    if (r.unerwartet == 0 && r.nicht_pruefbar == 0)
        kern_melde(k, a_fmt(A, TP("Abgleich vorher/nachher: %s geprüft – %d wie gewählt entfernt, sonst nichts verändert.",
                                  "Check before/after: %s checked – %d removed as selected, nothing else changed."), was, r.erwartet));
    else if (r.unerwartet == 0)   /* Codex 611 (P2): nur teilweise prüfbar - keine volle Bestätigung */
        kern_melde(k, a_fmt(A, TP("Abgleich vorher/nachher nur teilweise möglich: %s geprüft – %d wie gewählt entfernt, in den lesbaren Bereichen nichts Ungewähltes verändert, %d Ordner nachher nicht lesbar (kein Vergleich).",
                                  "Check before/after only partly possible: %s checked – %d removed as selected, nothing unselected changed in the readable areas, %d folders not readable afterwards (no comparison)."),
                            was, r.erwartet, r.nicht_pruefbar));
    else {
        kern_melde(k, a_fmt(A, TP("ACHTUNG Abgleich vorher/nachher: %s geprüft – %d wie gewählt entfernt, %d NICHT gewählt und trotzdem weg:",
                                  "WARNING check before/after: %s checked – %d removed as selected, %d NOT selected but gone anyway:"), was, r.erwartet, r.unerwartet));
        for (int i = 0; i < r.zeilen.n; i++) kern_melde(k, VERB(A, "   ", r.zeilen.e[i]));
    }
    if (r.nicht_pruefbar > 0 && r.unerwartet > 0)
        kern_melde(k, a_fmt(A, TP("Abgleich: %d Ordner ließen sich nachher nicht lesen – für sie gibt es keinen Vergleich.",
                                  "Check: %d folders could not be read afterwards – no comparison for them."), r.nicht_pruefbar));
    if (r.neu > 0) {
        kern_melde(k, a_fmt(A, TP("Abgleich: %d neu entstanden während des Löschlaufs (Hinweis – meist legt ein anderes Programm oder Sony etwas an):",
                                  "Check: %d newly created during the deletion run (note – usually another program or Sony creates something):"), r.neu));
        for (int i = 0; i < r.neu_zeilen.n; i++) kern_melde(k, VERB(A, "   ", r.neu_zeilen.e[i]));
    }
}
