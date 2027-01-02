/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: PKG sammeln, exFAT/UFS/PFS lesen.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* NEU 1.0.8 (Codex-Prüfung 72): nur für die PC-Tests - wie pkg_zusatz, dazu wie viele Bytes gelesen wurden */
const char *kern_pkg_zusatz_test(kern *k, const char *p, size_t *gelesen) { const char *z = pkg_zusatz(k, p); *gelesen = pkg_zuletzt; return z; }
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12): eine PKG-Datei als eigener Eintrag. Was der Kopf nicht hergibt, kommt aus dem Dateinamen
 * ("L.A. Noire - CUSA09172 - v1.04 - EU - Update.pkg": Spielnummer, Name davor, Update). Ohne Spielnummer bleibt sie unter "Sonstiges". */
/* mit: ein zweiter Pfad im selben Eintrag (1.0.10: ps4mounts Notiz origin.txt neben app.pkg, merke_pkg_ordner) oder NULL */
static void merke_pkg(kern *k, const char *p, const char *anzeige, long long gr, const char *mit)
{
    pkginfo pi;
    const char *z = pkg_zusatz_info(k, p, &pi), *bl = h_blatt(A, p);
    /* NEU 1.0.8 (PS5-Test 07.11.2026, L.A. Noire): Name und Trophäen-Datei aus dem KOPF (nie aus dem Dateinamen) für Spielstände,
     * Trophäen-Listen und Reste des Spiels, die schon "unbekannt" angelegt sind (namen_nachtragen). Ein Zusatzinhalt trägt seinen
     * eigenen Namen, nicht den des Spiels - zählt darum nicht. Der erste Fund gilt. */
    if (pi.id && pi.titel[0] && pi.art != PKG_DLC && pi.art != PKG_KEINE && net_laenge(pi.titel) >= 2 && net_laenge(pi.titel) <= 100) {
        if (!mt_hat(&k->PKG_NAMEN, pi.id)) mt_setze(A, &k->PKG_NAMEN, a_kopie(A, pi.id), (void *)a_kopie(A, pi.titel));
        for (int j = 0; j < pi.trp_n; j++) {
            char hex[sizeof pi.trp[0] * 2 + 1];
            for (size_t i = 0; i < sizeof pi.trp[0]; i++) snprintf(hex + 2 * i, 3, "%02x", pi.trp[j][i]);
            if (!mt_hat(&k->PKG_TRP, hex)) {
                mt_setze(A, &k->PKG_TRP, a_kopie(A, hex), (void *)a_kopie(A, pi.titel));
                if (pi.trp_n > 1) mt_setze(A, &k->PKG_TRP_NR, a_kopie(A, hex), (void *)(intptr_t)(j + 1));   /* "Trophäen-Liste 2" wie bei installierten Spielen */
            }
        }
        /* NEU 1.0.9 (da_Chris86 08.11.2026 01:19): das Bild aus der PKG-Datei für die Kachel-Vorschau, wenn das Spiel nicht installiert ist.
         * Die Spiel- oder App-PKG geht vor einem Update (dessen Bild ist meist dasselbe); ein Zusatzinhalt trägt sein eigenes Bild und zählt
         * nicht (oben ausgeschlossen). Ein Zeilenumbruch im Pfad würde die Angabe "Pfad\nAnfang\nLänge" zerlegen - dann kein Bild. */
        bool vom_upd = mt_hat(&k->BILD_UPD, pi.id) && mt_hole(&k->BILD_UPD, pi.id);
        if (pi.bild_len && !strchr(p, '\n') && (!mt_hat(&k->BILD_ORT, pi.id) || (vom_upd && pi.art != PKG_UPDATE))) {
            mt_setze(A, &k->BILD_ORT, a_kopie(A, pi.id), (void *)a_fmt(A, "%s\n%llu\n%u", p, pi.bild_ab, (unsigned)pi.bild_len));
            mt_setze(A, &k->BILD_UPD, a_kopie(A, pi.id), (void *)(intptr_t)(pi.art == PKG_UPDATE));
        }
    }
    sliste l = L1(A, p);
    if (mit) sl_add(A, &l, mit);
    MERKE(k, &l, 5, VERB(A, anzeige, z), 0);
    if (!k->MERKE_OK || k->bau.n == 0) return;
    eintrag *f = k->bau.e[k->bau.n - 1];
    if (mit && f->PfadeBasis.n == 2 && !strcmp(f->PfadeBasis.e[0], p)) f->PkgNotiz = mit;
    htreffer m = h_mt(A, bl, "(?-i)^(.*?)[\\s_\\-\\[\\(]*(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
    if (!pi.id && m.ok) pi.id = m.gr[2];
    if (!pi.titel[0] && m.ok && !h_m(m.gr[1], "(?-i)^[A-Z]{2}\\d{4}$")) pi.titel = h_trim(A, h_r(A, m.gr[1], "[\\s_\\-\\[\\(]+$", ""));   /* nicht "EP0001" aus EP0001-CUSA... */
    if (pi.art != PKG_DLC && pkg_name_ist_kennwort(NULL, p, pi.titel)) pi.titel = "";   /* NEU 2.0 (.43 26.12.2026): Kennwort der Inhaltskennung ist kein Name */
    if (!pi.art) pi.art = h_m(bl, "(?i)(^|[^a-z])(update|patch)([^a-z]|$)") ? PKG_UPDATE : h_m(bl, "(?i)(^|[^a-z])(dlc|add-?ons?|zusatz\\w*)([^a-z]|$)") ? PKG_DLC : PKG_SPIEL;
    if (!pi.ver[0] && pi.art == PKG_UPDATE) { htreffer v = h_mt(A, bl, "(?i)(?:^|[^a-z0-9])v(\\d+(?:\\.\\d+)+)"); if (v.ok) pi.ver = v.gr[1]; }
    if (pi.art == PKG_DLC) {   /* im Kopf eines Zusatzinhalts steht SEIN Name - der Name des Spiels kommt dann aus dem Dateinamen */
        const char *dn = m.ok && !h_m(m.gr[1], "(?-i)^[A-Z]{2}\\d{4}$") ? h_trim(A, h_r(A, m.gr[1], "[\\s_\\-\\[\\(]+$", "")) : "";
        if (pi.titel[0] && strcmp(pi.titel, dn) != 0) pi.ver = pi.titel;
        pi.titel = dn;
    }
    f->PkgArt = pi.art; f->PkgId = pi.id; f->PkgTitel = pi.titel; f->PkgVer = pi.ver; f->PkgAnzahl = 1; f->PkgBytes = gr;
}
/* NEU 1.0.8 (Befund 12): PKG-Dateien in Ordnern (da_Chris86s USB-Laufwerk: "PS4" mit den PKG-Dateien von Heavy Rain, Red Dead Redemption
 * und L.A. Noire stand als EIN Eintrag unter "Sonstiges"). Sammelt die PKG-Dateien unter p (höchstens PKG_TIEFE Ebenen tief, höchstens
 * PKG_LISTE_MAX gelistete Einträge); rest bekommt alles andere, so grob wie möglich (ein Ordner ohne PKG-Datei als Ganzes).
 * Rückgabe: Anzahl PKG-Dateien, -1 = nicht lesbar oder Grenze erreicht (dann bleibt der Ordner, wie er war). Verknüpfungen nie folgen.
 * Codex-Prüfung 83: Ein Unterordner unter der Tiefengrenze ist ungeprüft - auch er heißt -1 (bis dahin kam er als Ganzes in den Rest,
 * "(ohne PKG-Dateien)" hätte dann doch PKG-Dateien mitgelöscht). Dafür 8 statt 3 Ebenen. Zusätzlich eine Grenze für die ganze Suche
 * (PKG_GESAMT_MAX gelistete Einträge): jede Liste bleibt im Speicher des Kerns, viele große Ordner hätten sonst viel Speicher gekostet.
 * 06.11.2026 abends: Die Listen liegen inzwischen nur noch kurz in eigenem Speicher (Codex-Prüfung 83) - die Grenze der ganzen Suche ist
 * darum 100000 statt 20000. Seit Codex-Prüfung 90 steht jeder Ordner rot da, in dem nicht gesucht werden konnte; bei 20000 wären auf
 * einer vollen Konsole sonst ab einem Punkt alle weiteren Ordner rot geworden (da_Chris86s Frage 21:19 "Sicher, dass alles fertig ist?"). */
/* 1.0.10 (PS5-Test da_Chris86 11.11.2026, Playden: Windows-Ordner tiefer als 8 Ebenen): 64 wie die Löschprüfung und die Suche nach Kopien -
 * erst darunter bleibt ein Ordner ungeprüft (ein Eintrag, rot). */
#define PKG_TIEFE 64
#define PKG_LISTE_MAX 10000
#define PKG_GESAMT_MAX 100000
/* Codex-Prüfung 96: höchstens so viele PKG-Dateien aus Ordnern je Suche - jede wird gelesen (Kopf im Speicher des Kerns) und auf "doppelt"
 * verglichen; mit 100000 gelisteten Einträgen allein wären bis zu 100000 möglich (Speicherbremse). Ein Ordner, dessen PKG-Dateien nicht mehr
 * hineinpassen, bleibt EIN Eintrag, rot (PkgOffen) - Ordner ohne PKG-Datei betrifft das nicht. Für Tests kleiner einstellbar. */
#ifndef PKG_DATEIEN_MAX
#define PKG_DATEIEN_MAX 20000
#endif
static int pkg_sammeln(kern *k, sitzung *ts, arena *t, const char *p, int tiefe, sliste *pk, sliste *gr, sliste *rest, sliste *auf, int *budget)
{
    dliste *volatile dl = NULL;
    VERSUCHE { dl = s_liste(ts, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl || (*budget -= dl->n) < 0) return -1;
    int n = 0; sliste r = {0};
    for (int i = 0; i < dl->n; i++) {
        const datei *e = &dl->e[i];
        const char *cp = VERB(t, p, "/", e->name);
        if (e->ist_link || ist_zwischendatei(e->name)) { sl_add(t, &r, cp); continue; }
        if (!e->ist_ordner) {
            if (h_m(e->name, "(?i)\\.pkg$")) { sl_add(t, pk, cp); sl_add(t, gr, a_fmt(t, "%lld", S_GR0(ts, cp, e))); n++; } else sl_add(t, &r, cp);
            continue;
        }
        if (kern_sicherung_pfad(cp)) { sl_add(t, &r, cp); continue; }   /* NEU 1.9: die Sicherung von PS5 Cleanup nicht aufteilen (merke_pkg_ordner) */
        if (tiefe + 1 > PKG_TIEFE) return -1;          /* Codex-Prüfung 83: ungeprüft - nie als "ohne PKG-Dateien" in den Rest */
        sliste unter = {0};
        int m = pkg_sammeln(k, ts, t, cp, tiefe + 1, pk, gr, &unter, auf, budget);
        if (m < 0) return -1;
        if (m == 0) sl_add(t, &r, cp); else { n += m; sl_add_alle(t, &r, &unter); sl_add(t, auf, cp); }   /* Codex-Prüfung 94: aufgeteilt (innere zuerst) */
    }
    sl_add_alle(t, rest, &r);
    return n;
}
/* Ordner p (Anzeige "anzeige") mit PKG-Dateien: jede PKG-Datei ein eigener Eintrag, der übrige Inhalt EIN Eintrag "(ohne PKG-Dateien)".
 * 1 = aufgeteilt; 0 = keine PKG-Datei darin - dann bleibt der Ordner ein Eintrag wie bisher; -1 = nicht prüfbar (Grenze, zu tief, nicht
 * lesbar) - Codex-Prüfung 90: dann bleibt er auch EIN Eintrag, kann aber PKG-Dateien enthalten (der Aufrufer setzt PkgOffen).
 * Codex-Prüfung 83 (P2): gelistet wird mit eigener Sitzung in eigenem Speicher (wie das Zählen der Größen, kern_groessen_im_hintergrund);
 * in den Speicher des Kerns kommen nur die Pfade, die als Einträge bleiben. */
/* 1.0.10: liegt in ordner die gewöhnliche Datei origin.txt (ps4mounts Notiz; kein Ordner, keine Verknüpfung - Codex-Prüfung 166), und
 * bei allein nichts sonst? Nicht lesbar = nein. */
static bool ps4_notiz(kern *k, const char *ordner, bool allein)
{
    dliste *volatile dl = NULL;
    VERSUCHE { dl = s_liste(k->S, ordner, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl) return false;
    bool da = false;
    for (int i = 0; i < dl->n; i++) {
        const datei *e = &dl->e[i];
        if (!strcmp(e->name, "origin.txt")) { if (e->ist_ordner || e->ist_link) return false; da = true; }
        else if (allein) return false;
    }
    return da;
}
/* Codex-Prüfung 167: auf M.2 und erweitertem Speicher klappt merke_ext_ordner "ps4" schon auf - dann kommt hier der Spielnummer-Ordner an.
 * Darum mit ganzen Pfaden: die Bibliothek selbst oder einer ihrer Spielnummer-Ordner */
#define PS4_BIB "^/mnt/(usb|ext)[0-9]+/[pP][sS]4"
#define PS4_BIBLIOTHEK "(?-i)" PS4_BIB "(/[A-Z]{4}[0-9]{5})?$"
#define PS4_NR_ORDNER "(?-i)" PS4_BIB "/([A-Z]{4}[0-9]{5})$"
#define PS4_NOTIZ "(?-i)" PS4_BIB "/([A-Z]{4}[0-9]{5})/origin\\.txt$"
static int merke_pkg_ordner(kern *k, const char *p, const char *anzeige, int kat, const char *werkzeug)
{
    /* NEU 1.9 (Härtetest .102 19.12.2026: das gesicherte PKG von SpectrumLibrary stand als eigene Zeile unter Sonstiges, die Sicherung als
     * "PS5-Cleanup-Sicherung (ohne PKG-Dateien)"): die Sicherung von PS5 Cleanup bleibt EIN Eintrag - ein darin gesichertes PKG ist kein eigener Fund */
    if (kern_sicherung_pfad(p)) return 0;
    int frei = PKG_GESAMT_MAX - k->PKG_GELISTET;
    if (frei <= 0) return -1;                           /* Grenze der ganzen Suche erreicht: der Ordner bleibt ein Eintrag, ungeprüft */
    int budget = frei < PKG_LISTE_MAX ? frei : PKG_LISTE_MAX, start = budget;
    arena *t = arena_neu();
    sitzung *ts = sitzung_neu(k->S->z, t); ts->abbruch = k->S->abbruch; ts->abbruch_ctx = k->S->abbruch_ctx;
    sliste pk = {0}, pg = {0}, rest = {0}, auf = {0};
    volatile int r = -1;
    VERSUCHE { r = pkg_sammeln(k, ts, t, p, 0, &pk, &pg, &rest, &auf, &budget); }
    FANGE { arena_frei(t); WEITERWERFEN(); } ENDE_VERSUCHE;   /* ausn_text ist ein eigener Puffer - frei geben ist hier sicher */
    k->PKG_GELISTET += start - budget;
    if (r > 0 && k->PKG_GEFUNDEN + r > PKG_DATEIEN_MAX) r = -1;   /* Codex-Prüfung 96: passt nicht mehr - ungeprüft wie bei einer Grenze */
    /* 1.0.10 (Codex-Prüfung 166): ps4mounts Bibliothek ohne PKG-Datei, aber mit einer Notiz ohne PKG - auch dann aufteilen (sonst bleibt
     * nur der ganze Ordner), ohne Notiz wie bisher */
    bool bib = h_m(p, PS4_BIBLIOTHEK);
    if (r == 0 && bib) {
        bool w = false;
        for (int j = 0; j < rest.n && !w; j++) {
            const char *x = rest.e[j];
            if (h_m(x, PS4_NR_ORDNER) && ps4_notiz(k, x, true)) w = true;
            else if (h_m(x, PS4_NOTIZ) && ps4_notiz(k, a_fmt(t, "%.*s", (int)(strlen(x) - strlen("/origin.txt")), x), false)) w = true;
        }
        if (!w) bib = false;
    }
    if (r < 0 || (r == 0 && !bib)) { arena_frei(t); return r < 0 ? -1 : 0; }
    k->PKG_GEFUNDEN += r;
    /* nur die Ergebnisse in den Speicher des Kerns, dann den eigenen Speicher frei geben (auch bevor etwas abbrechen kann) */
    sliste rk = {0}, pkk = {0}; long long *grk = a_hole(A, sizeof(long long) * (size_t)pk.n);
    for (int j = 0; j < rest.n; j++) sl_add(A, &rk, a_kopie(A, rest.e[j]));
    for (int j = 0; j < pk.n; j++) { sl_add(A, &pkk, a_kopie(A, pk.e[j])); grk[j] = atoll(pg.e[j]); }
    /* Codex-Prüfung 94: der aufgeteilte Ordner und seine aufgeteilten Unterordner kommen zu AUFGEKLAPPT (äußere zuerst - der Nachlauf geht
     * von hinten): sind sie nach dem Löschen leer, werden sie mit entfernt (wie bei "alles außer PS5 Cleanup" und Ordnern mit Spielen) */
    sl_add(A, &k->AUFGEKLAPPT, p);
    for (int j = auf.n - 1; j >= 0; j--) sl_add(A, &k->AUFGEKLAPPT, a_kopie(A, auf.e[j]));
    arena_frei(t);
    /* 1.0.10 (PS5-Test da_Chris86 12.11.2026 17:04, Bild von 1.0.9: "ps4 (ohne PKG-Dateien)", 51 Byte, "neu herunterladen"): ps4mounts
     * Bibliothek <Laufwerk>/ps4/<Spielnummer>/app.pkg. Neben die PKG-Datei legt ps4mount origin.txt (ihr ursprünglicher Dateiname, für
     * "Restore games to the original path"). Die Notiz gehört zu ihrer PKG-Datei - im selben Eintrag, geht nur mit ihr. Ohne PKG-Datei
     * daneben ist sie ein Rest: nichts geht verloren. Nur genau dieser Aufbau, sonst bleibt alles wie bisher. */
    const char **notiz = a_hole(A, sizeof(char *) * (size_t)(pkk.n ? pkk.n : 1));
    for (int j = 0; j < pkk.n; j++) notiz[j] = NULL;
    sliste waisen = {0};
    if (bib) {
        sliste rk2 = {0};
        for (int j = 0; j < rk.n; j++) {
            const char *r = rk.e[j];
            if (h_m(r, PS4_NR_ORDNER)) {   /* Ordner ohne PKG-Datei: nur die Notiz darin? */
                /* Codex-Prüfung 168 (P2): nur die Notiz selbst anbieten, nie den Ordner - die Liste blendet Namen mit Steuerzeichen aus, das
                 * Löschen eines Ordners würde sie mitnehmen. Der Ordner kommt zu AUFGEKLAPPT: ist er danach leer, geht er mit. */
                if (ps4_notiz(k, r, true)) { sl_add(A, &waisen, VERB(A, r, "/origin.txt")); sl_add(A, &k->AUFGEKLAPPT, r); }
                else sl_add(A, &rk2, r);
                continue;
            }
            if (!h_m(r, PS4_NOTIZ)) { sl_add(A, &rk2, r); continue; }
            const char *od = a_fmt(A, "%.*s", (int)(strlen(r) - strlen("/origin.txt")), r), *ap = VERB(A, od, "/app.pkg");
            if (!ps4_notiz(k, od, false)) { sl_add(A, &rk2, r); continue; }   /* Codex-Prüfung 166: ein Ordner "origin.txt" ist keine Notiz */
            int tr = -1;
            for (int q = 0; q < pkk.n && tr < 0; q++) if (!strcmp(pkk.e[q], ap)) tr = q;
            if (tr >= 0 && !notiz[tr]) notiz[tr] = r; else sl_add(A, &waisen, r);
        }
        rk = rk2;
    }
    for (int j = 0; j < waisen.n; j++) {
        sliste l1 = L1(A, waisen.e[j]);
        htreffer m = h_mt(A, waisen.e[j], "(?-i)" PS4_BIB "/([A-Z]{4}[0-9]{5})(/|$)");
        const char *id = m.ok ? m.gr[2] : "?";
        MERKE(k, &l1, 5, VERB(A, T("Reste: Notiz von ps4mount ohne PKG-Datei – ", "Leftovers: ps4mount note without PKG file – "), mit_name(k, id)), 0);
    }
    if (rk.n > 0) {
        MERKE(k, &rk, kat, VERB(A, anzeige, T("  (ohne PKG-Dateien)", "  (without PKG files)")), 0);
        /* Codex-Prüfung 83 (P1): der Rest eines Tool-Ordners (/data/garlic mit einer PKG-Datei und backups/) bleibt, was der Ordner war -
         * Name und Art kommen weiter vom Tool-Ordner (wie bei folder-source), sonst wären z. B. Spielstand-Sicherungen nicht mehr rot */
        /* Codex-Prüfung 98 (P1): ein aufgeteilter Unterordner in "alles außer PS5 Cleanup" gehört ebenso zu seinem Tool-Ordner (werkzeug) */
        const char *to = werkzeug ? werkzeug : h_m(p, "^/user/data/(homebrew/)?[^/]+$") ? p : NULL;
        if (k->MERKE_OK && k->bau.n > 0 && to) { eintrag *f = k->bau.e[k->bau.n - 1]; if (!f->ToolOrdner) f->ToolOrdner = to; }
    }
    for (int j = 0; j < pkk.n; j++) merke_pkg(k, pkk.e[j], VERB(A, anzeige, pkk.e[j] + strlen(p)), grk[j], notiz[j]);
    return 1;
}
/* Gruppen gleicher Schlüssel ohne Hashtabelle: Indizes nach Schlüssel sortieren (bei 2000 PKG-Dateien sonst quadratisch) */
static const char **pkg_sort_sch;
static int pkg_sort_vgl(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y, c = strcmp(pkg_sort_sch[a], pkg_sort_sch[b]);
    return c ? c : (a < b ? -1 : a > b);
}
static int *pkg_sortiert(kern *k, const char **sch, int n, int *m)
{
    int *ix = a_hole(A, sizeof(int) * (size_t)(n > 0 ? n : 1)); *m = 0;
    for (int i = 0; i < n; i++) if (sch[i]) ix[(*m)++] = i;
    pkg_sort_sch = sch; qsort(ix, (size_t)*m, sizeof(int), pkg_sort_vgl); pkg_sort_sch = NULL;
    return ix;
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12, da_Chris86: "was machen wir, wenn ein User das alles auf den USB-Stick, auf die Interne
 * oder auf den M.2-Speicher ballert?"): viele PKG-Dateien gleicher Art eines Spiels auf einem Speicher stehen als EINE Zeile da
 * ("Zusatzinhalte (120 PKG-Dateien)"). Gelöscht wird dann jede Datei dieser Zeile. Gesperrtes bleibt einzeln.
 * NEU 2.0 (27.12.2026, da_Chris86 15:29/15:40: "wieso sind die 14 PKG-Dateien alles in einem? Wieso wird es nicht getrennt angezeigt"): bis 40 je
 * Art stehen einzeln da (vorher bis 5) - alle auf einmal hakt die Zeile "Alle an/aus" darüber an (app/teile/kacheln.c ZA_ALLE). */
#ifndef PKG_EINZELN_MAX
#define PKG_EINZELN_MAX 40
#endif
static const char *pkg_art_mehrzahl(int art)
{
    return art == PKG_UPDATE ? T("Updates", "Updates") : art == PKG_DLC ? T("Zusatzinhalte", "Add-ons") : T("Installationsdateien", "Install files");
}
/* Codex-Prüfung 83 (P2): der Speicher selbst, nicht nur seine Art - zwei USB-Laufwerke (/mnt/usb0, /mnt/usb1) sind zwei Speicher */
static const char *pkg_speicher(kern *k, const char *p)
{
    htreffer m = h_mt(A, p, "^(/mnt/[^/]+)/");
    return m.ok ? m.gr[1] : "intern";
}
static void pkg_zusammenfassen(kern *k)
{
    int n = k->bau.n, m;
    if (n == 0) return;
    const char **sch = a_hole(A, sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) {
        eintrag *f = k->bau.e[i]; sch[i] = NULL;
        if (f->PkgArt && f->PkgId && !f->Gesperrt && f->PfadeBasis.n == 1)
            sch[i] = a_fmt(A, "%s|%d|%s|%d", f->PkgId, f->PkgArt, pkg_speicher(k, f->PfadeBasis.e[0]), f->NurEinzeln ? 1 : 0);
    }
    int *ix = pkg_sortiert(k, sch, n, &m);
    eintrag **zu = a_hole(A, sizeof(eintrag *) * (size_t)n);   /* Zeile, in der ein Eintrag aufgeht (NULL = bleibt) */
    bool *neu_z = a_hole(A, sizeof(bool) * (size_t)n);
    for (int i = 0; i < n; i++) { zu[i] = NULL; neu_z[i] = false; }
    for (int a = 0; a < m; ) {
        int b = a; while (b < m && !strcmp(sch[ix[a]], sch[ix[b]])) b++;
        if (b - a > PKG_EINZELN_MAX) {
            eintrag *f = k->bau.e[ix[a]], *z = a_hole(A, sizeof *z);
            *z = *f; z->Pfade = (sliste){0}; z->PfadeBasis = (sliste){0}; z->PkgAnzahl = 0; z->PkgBytes = 0; z->Doppelt = (pliste){0};
            z->PkgGroessen = a_hole(A, sizeof(long long) * (size_t)(b - a));
            for (int j = a; j < b; j++) {
                eintrag *g = k->bau.e[ix[j]];
                z->PkgGroessen[z->PfadeBasis.n] = g->PkgBytes;   /* je eine Datei (PfadeBasis.n == 1, siehe oben) */
                sl_add_alle(A, &z->Pfade, &g->Pfade); sl_add_alle(A, &z->PfadeBasis, &g->PfadeBasis); z->PkgAnzahl++;
                if ((!z->PkgTitel || !z->PkgTitel[0]) && g->PkgTitel && g->PkgTitel[0]) z->PkgTitel = g->PkgTitel;
                zu[ix[j]] = z;
            }
            z->Text = z->TextBasis = VERB(A, kern_ort_vorsatz(z->Ort), z->PkgTitel && z->PkgTitel[0] ? z->PkgTitel : z->PkgId, " (", z->PkgId, ") – ",
                                          pkg_art_mehrzahl(z->PkgArt), a_fmt(A, T(" (%d PKG-Dateien)", " (%d PKG files)"), z->PkgAnzahl));
            neu_z[ix[a]] = true;
        }
        a = b;
    }
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (!zu[i]) pl_add(A, &neu, k->bau.e[i]);
        else if (neu_z[i]) pl_add(A, &neu, zu[i]);
    }
    k->bau = neu;
}
/* NEU 1.0.8 (Befund 12): dieselbe PKG-Datei (gleicher Name, gleiche Größe) auf zwei Speichern - beide Zeilen sagen "doppelt" und wo die
 * andere liegt (kern_doppelt_text). Nur Anzeige. */
static void pkg_doppelt(kern *k)
{
    /* Codex-Prüfung 83 (P3): je DATEI vergleichen, auch die Dateien einer zusammengefassten Zeile (PkgGroessen) - sonst bekam eine einzelne
     * Kopie auf der M.2 keinen Hinweis, wenn ihr Gegenstück in einer Zeile "Zusatzinhalte (8 PKG-Dateien)" steckte */
    /* Codex-Prüfung 85 (P2): eine zusammengefasste Zeile heißt nur "doppelt", wenn JEDE ihrer Dateien auch woanders liegt - sonst wären
     * beim Löschen der Zeile Dateien ohne Kopie weg, obwohl "doppelt" dasteht. Die einzelne Kopie woanders sagt es trotzdem. */
    int ne = k->bau.n, nz = 0;
    /* 1.0.10 (Codex-Prüfung 166): eine PKG-Datei mit ps4mounts Notiz (PkgNotiz, zweiter Pfad) vergleicht nur die PKG-Datei */
    for (int i = 0; i < ne; i++) { eintrag *f = k->bau.e[i]; if (f->PkgArt && (f->PkgGroessen || f->PfadeBasis.n == 1 || f->PkgNotiz)) nz += f->PkgNotiz && !f->PkgGroessen ? 1 : f->PfadeBasis.n; }
    if (nz == 0) return;
    const char **sch = a_hole(A, sizeof(char *) * (size_t)nz);
    eintrag **wer = a_hole(A, sizeof(eintrag *) * (size_t)nz);
    const char **sp = a_hole(A, sizeof(char *) * (size_t)nz);
    int *wi = a_hole(A, sizeof(int) * (size_t)nz), *nd = a_hole(A, sizeof(int) * (size_t)ne);
    bool *dup = a_hole(A, sizeof(bool) * (size_t)nz);
    int n = 0, m;
    for (int i = 0; i < ne; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->PkgArt || !(f->PkgGroessen || f->PfadeBasis.n == 1 || f->PkgNotiz)) continue;
        for (int j = 0; j < (f->PkgNotiz && !f->PkgGroessen ? 1 : f->PfadeBasis.n); j++) {
            long long gr = f->PkgGroessen ? f->PkgGroessen[j] : f->PkgBytes;
            sch[n] = NULL; wer[n] = f; wi[n] = i; sp[n] = pkg_speicher(k, f->PfadeBasis.e[j]);
            if (gr > 0) {
                char *b = a_kopie(A, h_blatt(A, f->PfadeBasis.e[j]));
                for (char *c = b; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
                sch[n] = a_fmt(A, "%s|%lld", b, gr);
            }
            n++;
        }
    }
    int *ix = pkg_sortiert(k, sch, n, &m);
    for (int a = 0; a < m; ) {   /* 1. welche Dateien liegen auch auf einem anderen Speicher? */
        int b = a; while (b < m && !strcmp(sch[ix[a]], sch[ix[b]])) b++;
        for (int i = a; i < b; i++) for (int j = a; j < b; j++)
            if (wer[ix[i]] != wer[ix[j]] && strcmp(sp[ix[i]], sp[ix[j]]) != 0) dup[ix[i]] = true;
        a = b;
    }
    for (int x = 0; x < n; x++) if (dup[x]) nd[wi[x]]++;
    for (int a = 0; a < m; ) {   /* 2. Hinweis - eine zusammengefasste Zeile nur, wenn alle ihre Dateien doppelt sind */
        int b = a; while (b < m && !strcmp(sch[ix[a]], sch[ix[b]])) b++;
        for (int i = a; i < b; i++) for (int j = a; j < b; j++) {
            eintrag *f = wer[ix[i]], *g = wer[ix[j]];
            if (f == g || !strcmp(sp[ix[i]], sp[ix[j]])) continue;
            if (f->PkgGroessen && nd[wi[ix[i]]] < f->PfadeBasis.n) continue;
            bool schon = false; for (int x = 0; x < f->Doppelt.n && !schon; x++) if (f->Doppelt.e[x] == g) schon = true;
            if (!schon) pl_add(A, &f->Doppelt, g);
        }
        a = b;
    }
}
/* NEU 1.0.8 (Arbeitsplan 2.1): Spielname aus einem exFAT-Spiel-Abbild (z. B. PPSA03530.exfat), wenn der Dateiname nur die
 * Spielnummer hat. Gelesen werden nur kleine Stücke an festen Stellen: der Kopf (512 Byte), die nötigen Verzeichnisse (je höchstens
 * 256 KB) und param.json bzw. param.sfo (höchstens 64 KB), nie das ganze Abbild. sce_sys wird im Hauptverzeichnis gesucht, sonst in
 * einem einzigen Unterordner. Jeder Wert aus der Datei wird geprüft; passt etwas nicht (kein exFAT, kaputt, nicht lesbar), gibt es
 * keinen Namen und es bleibt beim Dateinamen wie bisher. UFS2-Abbilder (.ffpkg, .ufs) liest seit 1.0.9 ufs_innen (unten), PFS-Abbilder
 * (.ffpfs, .ffpfsc, .pfs) pfs_innen (unten). */
#define EXF_VERZ_MAX (256 * 1024)
#define EXF_DATEI_MAX (64 * 1024)
typedef struct { kern *k; const char *p; arena *t; unsigned long long fat, heap, cl, groesse; uint32_t anz; size_t gelesen;
                 unsigned long long basis; kern_pfsc *pfsc; } exf;   /* 1.0.9: Abbild im PFS-Abbild - ab Stelle basis oder gepackt (pfsc) */
typedef struct { bool ordner, am_stueck; uint32_t c; unsigned long long laenge; char name[64]; } exf_eintrag;
static unsigned long long exf_le64(const unsigned char *b) { return (unsigned long long)pkg_le32(b) | (unsigned long long)pkg_le32(b + 4) << 32; }
static bool exf_gleich(const char *a, const char *b)   /* ASCII, ohne Groß/Klein */
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y) return false;
    }
    return *a == *b;
}
static bool exf_lies(exf *x, unsigned long long ab, size_t n, unsigned char *ziel)
{
    size_t len = 0;
    if (x->groesse && (ab > x->groesse || n > x->groesse - ab)) return false;
    if (x->pfsc) return kern_pfsc_lies(x->pfsc, ab, n, ziel);   /* 1.0.9: gepackt - gezählt wird, was wirklich gelesen wird (pfs_lies) */
    if (ab > (unsigned long long)INT64_MAX - n || x->basis > (unsigned long long)INT64_MAX - n - ab) return false;
    if (!s_lies_ab(x->k->S, x->p, (long long)(x->basis + ab), n, ziel, &len) || len != n) return false;
    x->gelesen += n;
    return true;
}
/* NEU 1.0.9: wo das Bild liegt, für die Oberfläche (BILD_ORT "Pfad\nAnfang\nLänge"); in einem gepackten Abbild (.ffpfsc) mit der vierten
 * Zeile "pfsc <Anfang> <Länge>" des Behälters - Anfang ist dann die Stelle im entpackten Abbild. "" = kein Bild. In Stücken: bild_ort_teile. */
static const char *bild_ort(exf *x, unsigned long long ab, unsigned long long len)
{
    kern *k = x->k;   /* für A */
    if (strchr(x->p, '\n')) return "";
    if (x->pfsc) return a_fmt(A, "%s\n%llu\n%llu\npfsc %llu %llu", x->p, ab, len, x->pfsc->ab, x->pfsc->gr);
    return a_fmt(A, "%s\n%llu\n%llu", x->p, x->basis + ab, len);
}
/* NEU 1.0.9 (#149): ein Bild in n Stücken (t[i] = Anfang und Länge im Abbild, n = 1 bis KERN_BILD_TEILE, zusammen len): bei einem Stück wie
 * bild_ort, sonst dazu die Zeile "teile n a1 l1 ..." (Anfang = das erste Stück). Gelesen wird es dann über kern_bild_lesen. */
static const char *bild_ort_teile(exf *x, unsigned long long (*t)[2], int n, unsigned long long len)
{
    kern *k = x->k;   /* für A */
    if (n < 1 || n > KERN_BILD_TEILE) return "";
    const char *o = bild_ort(x, t[0][0], len);
    if (n == 1 || !o[0]) return o;
    unsigned long long b = x->pfsc ? 0 : x->basis;
    const char *s = a_fmt(A, "%s\nteile %d", o, n);
    for (int i = 0; i < n; i++) s = a_fmt(A, "%s %llu %llu", s, b + t[i][0], t[i][1]);
    return s;
}
/* NEU 1.0.9 (Codex-Prüfung 130): BILD_ORT zerlegen - vorher in app.c spiel_bild, jetzt hier (und im Test geprüft). Zahlen nur aus Ziffern
 * (nicht leer, ohne Vorzeichen und Leerzeichen, ohne Überlauf), Pfad 1 bis 999 Zeichen; danach nur genau "pfsc <Anfang> <Länge>" und/oder
 * (NEU #149) "teile <n> <Anfang> <Länge> ..." (in dieser Reihenfolge, n = 2 bis KERN_BILD_TEILE, das erste Stück bei Anfang, keines leer,
 * zusammen Länge), das Bild dann 8 Byte bis 4 MB. false = nicht genau in dieser Form. */
static bool bild_zahl(const char *s, const char *e, unsigned long long *v)
{
    *v = 0;
    if (s >= e) return false;
    for (; s < e; s++) {
        if (*s < '0' || *s > '9' || *v > (~0ULL - (unsigned)(*s - '0')) / 10) return false;   /* bis 18446744073709551615 (Codex-Prüfung 131) */
        *v = *v * 10 + (unsigned)(*s - '0');
    }
    return true;
}
/* die Zahlen einer Zeile von s bis e, durch genau ein Leerzeichen getrennt (nicht davor, nicht dahinter); Anzahl, -1 = nicht so */
static int bild_zahlen(const char *s, const char *e, unsigned long long *v, int max)
{
    int n = 0;
    while (s < e) {
        const char *lz = memchr(s, ' ', (size_t)(e - s)), *z = lz ? lz : e;
        if (n >= max || !bild_zahl(s, z, &v[n])) return -1;
        n++;
        if (!lz) break;
        s = lz + 1;
        if (s == e) return -1;
    }
    return n;
}
bool kern_bild_ort_lesen(const char *o, kern_bild_ort *b)
{
    memset(b, 0, sizeof *b);
    const char *z1 = o ? strchr(o, '\n') : NULL, *z2 = z1 ? strchr(z1 + 1, '\n') : NULL, *z3 = z2 ? strchr(z2 + 1, '\n') : NULL;
    if (!z1 || !z2 || z1 == o || (size_t)(z1 - o) >= sizeof b->pfad) return false;
    if (!bild_zahl(z1 + 1, z2, &b->ab) || !bild_zahl(z2 + 1, z3 ? z3 : z2 + 1 + strlen(z2 + 1), &b->len)) return false;
    memcpy(b->pfad, o, (size_t)(z1 - o)); b->pfad[z1 - o] = 0;
    const char *s = z3 ? z3 + 1 : NULL;
    if (s && !strncmp(s, "b64 ", 4)) {                                /* NEU 1.1: base64-Text (Katalog eines Payload-Verwalters) und seine Prüfsumme */
        if (b->len < 12 || b->len > KERN_B64_MAX || b->len % 4 || strlen(s + 4) != 64) return false;
        for (const char *c = s + 4; *c; c++) if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'f'))) return false;
        memcpy(b->b64sum, s + 4, 65);
        b->b64 = true;
        return true;
    }
    if (s && !strncmp(s, "pfsc ", 5)) {                               /* gepackt: der Behälter in der Datei */
        const char *e = strchr(s, '\n');
        unsigned long long v[2];
        if (bild_zahlen(s + 5, e ? e : s + strlen(s), v, 2) != 2) return false;
        b->cab = v[0]; b->cgr = v[1]; b->gepackt = true;
        s = e ? e + 1 : NULL;
    }
    if (s && !strncmp(s, "teile ", 6) && !strchr(s, '\n')) {         /* NEU #149: in Stücken */
        unsigned long long v[1 + 2 * KERN_BILD_TEILE], summe = 0;
        int z = bild_zahlen(s + 6, s + strlen(s), v, 1 + 2 * KERN_BILD_TEILE);
        if (z < 5 || v[0] < 2 || v[0] > KERN_BILD_TEILE || (unsigned long long)z != 1 + 2 * v[0] || v[1] != b->ab) return false;
        for (int i = 0; i < (int)v[0]; i++) {
            unsigned long long a = v[1 + 2 * i], l = v[2 + 2 * i];
            if (l == 0 || l > b->len - summe || a > ~0ULL - l) return false;
            summe += l; b->teile[i][0] = a; b->teile[i][1] = l;
        }
        if (summe != b->len) return false;
        b->teile_n = (int)v[0];
        s = NULL;
    }
    if (s) return false;                                               /* sonst nichts */
    if ((b->gepackt || b->teile_n) && (b->len < 8 || b->len > 4u * 1024 * 1024)) return false;
    return true;
}
static uint32_t exf_fat(exf *x, uint32_t c)   /* nächster Cluster der Kette; 0 = Ende oder ungültig */
{
    unsigned char b[4];
    if (!exf_lies(x, x->fat + (unsigned long long)c * 4, 4, b)) return 0;
    uint32_t n = pkg_le32(b);
    return n >= 2 && n - 2 < x->anz ? n : 0;
}
/* Daten ab Cluster c lesen (Kette über die FAT oder am Stück), höchstens max Byte, mit 0 am Ende; NULL = ein Stück nicht lesbar */
static unsigned char *exf_daten(exf *x, uint32_t c, unsigned long long laenge, bool am_stueck, size_t max, size_t *n)
{
    *n = 0;
    if (laenge > max) laenge = max;
    unsigned char *b = a_hole(x->t, (size_t)laenge + 1);
    size_t got = 0;
    while (got < laenge) {
        if (c < 2 || c - 2 >= x->anz) return NULL;
        size_t m = laenge - got < x->cl ? (size_t)(laenge - got) : (size_t)x->cl;
        if (!exf_lies(x, x->heap + (unsigned long long)(c - 2) * x->cl, m, b + got)) return NULL;
        got += m;
        if (got < laenge && !(c = am_stueck ? c + 1 : exf_fat(x, c))) break;
    }
    *n = got;
    return b;
}
/* NEU 1.3 (Codex-Prüfung 372, P2): wie exf_daten, aber streng - für die Suche nach dem Programm (exf_programm). Lässt sich ein Stück der
 * Kette nicht lesen, zeigt die FAT ins Leere oder endet die Kette vor der bekannten Länge, ist das Verzeichnis nicht ganz gelesen: NULL
 * (sonst gälte ein Abbild, dessen eboot.bin erst hinter der Lücke steht, als "kein Programm" und andere Apps gewännen Belege). Nur bei
 * unbekannter Länge (Hauptverzeichnis) ist das Ende der Kette (0xFFFFFFFF) das normale Ende. */
static unsigned char *exf_daten_ganz(exf *x, uint32_t c, unsigned long long laenge, bool bekannt, bool am_stueck, size_t max, size_t *n)
{
    *n = 0;
    if (laenge > max) { if (bekannt) return NULL; laenge = max; }
    unsigned char *b = a_hole(x->t, (size_t)laenge + 1);
    size_t got = 0;
    while (got < laenge) {
        if (c < 2 || c - 2 >= x->anz) return NULL;
        size_t m = laenge - got < x->cl ? (size_t)(laenge - got) : (size_t)x->cl;
        if (!exf_lies(x, x->heap + (unsigned long long)(c - 2) * x->cl, m, b + got)) return NULL;
        got += m;
        if (got >= laenge) break;
        if (am_stueck) { c++; continue; }
        unsigned char f[4];
        if (!exf_lies(x, x->fat + (unsigned long long)c * 4, 4, f)) return NULL;
        uint32_t nx = pkg_le32(f);
        if (nx == 0xFFFFFFFFu) { if (bekannt) return NULL; break; }   /* Ende der Kette */
        if (nx < 2 || nx - 2 >= x->anz) return NULL;                 /* zeigt ins Leere */
        c = nx;
    }
    b[got] = 0;
    *n = got;
    return b;
}
/* nächsten Datei- oder Ordner-Eintrag ab Stelle i lesen; liefert die Stelle danach, 0 = keiner mehr */
static size_t exf_naechster(const unsigned char *v, size_t n, size_t i, exf_eintrag *e)
{
    while (i + 32 <= n) {
        if (v[i] == 0x00) return 0;                           /* Ende des Verzeichnisses */
        unsigned sek = v[i + 1];
        size_t weiter = i + 32 * ((size_t)sek + 1);
        if (v[i] != 0x85 || sek < 2 || sek > 18 || weiter > n || v[i + 32] != 0xC0) { i += 32; continue; }
        const unsigned char *st = v + i + 32;
        unsigned nl = st[3], z = 0; size_t o = 0; bool ascii = true;
        for (unsigned j = 2; j <= sek && z < nl; j++) {
            const unsigned char *f = v + i + 32 * j;
            if (f[0] != 0xC1) break;
            for (int q = 0; q < 15 && z < nl; q++, z++) {
                unsigned u = f[2 + 2 * q] | (unsigned)f[3 + 2 * q] << 8;
                if (u == 0 || u >= 0x80) ascii = false;
                else if (o < sizeof e->name - 1) e->name[o++] = (char)u;
            }
        }
        e->name[o] = 0;
        if (z != nl || !ascii || o != nl) e->name[0] = 0;     /* unvollständig, nicht ASCII oder zu lang: passt zu keinem gesuchten Namen */
        e->ordner = (v[i + 4] & 0x10) != 0;
        e->am_stueck = (st[1] & 0x02) != 0;
        e->c = pkg_le32(st + 20);
        e->laenge = exf_le64(st + 24);
        return weiter;
    }
    return 0;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): dazu die Kennung aus param.json/param.sfo (*tid) und, wenn icon0.png lesbar liegt (seit #149 auch
 * in Stücken), wo
 * (*bild = "Pfad\nAnfang\nLänge" für die Oberfläche - sie liest das Bild selbst, die Suche nicht) */
static const char *exf_innen(exf *x, const char **tid, const char **bild)
{
    kern *k = x->k;   /* für A */
    *tid = ""; *bild = "";
    unsigned char kopf[512];
    if (!exf_lies(x, 0, sizeof kopf, kopf) || memcmp(kopf + 3, "EXFAT   ", 8) != 0 || kopf[510] != 0x55 || kopf[511] != 0xAA) return "";
    unsigned bps = kopf[108], spc = kopf[109];
    if (bps < 9 || bps > 12 || spc > 25 - bps) return "";
    unsigned long long sek = 1ULL << bps;
    x->cl = 1ULL << (bps + spc);
    x->fat = pkg_le32(kopf + 80) * sek;
    x->heap = pkg_le32(kopf + 88) * sek;
    x->anz = pkg_le32(kopf + 92);
    uint32_t wurzel = pkg_le32(kopf + 96);
    if (x->fat < 24 * sek || x->heap <= x->fat || x->anz == 0 || x->anz > 0xFFFFFFF5u || wurzel < 2 || wurzel - 2 >= x->anz) return "";
    size_t n; exf_eintrag e = {0}, sys = {0}, einzig = {0}; int ordner = 0; bool sys_da = false;
    unsigned char *v = exf_daten(x, wurzel, EXF_VERZ_MAX, false, EXF_VERZ_MAX, &n);
    if (!v) return "";
    for (size_t i = 0; (i = exf_naechster(v, n, i, &e)) != 0; ) {
        if (!e.ordner) continue;
        ordner++; einzig = e;
        if (exf_gleich(e.name, "sce_sys")) { sys = e; sys_da = true; }
    }
    if (!sys_da && ordner == 1) {                             /* Spiel in einem einzigen Unterordner, z. B. PPSA03530-app/sce_sys */
        unsigned char *u = exf_daten(x, einzig.c, einzig.laenge, einzig.am_stueck, EXF_VERZ_MAX, &n);
        if (!u) return "";
        for (size_t i = 0; (i = exf_naechster(u, n, i, &e)) != 0; ) if (e.ordner && exf_gleich(e.name, "sce_sys")) { sys = e; sys_da = true; break; }
    }
    if (!sys_da) return "";
    unsigned char *s = exf_daten(x, sys.c, sys.laenge, sys.am_stueck, EXF_VERZ_MAX, &n);
    if (!s) return "";
    exf_eintrag pj = {0}, ps = {0}, ic = {0}; bool pj_da = false, ps_da = false, ic_da = false;
    for (size_t i = 0; (i = exf_naechster(s, n, i, &e)) != 0; ) {
        if (e.ordner) continue;
        if (exf_gleich(e.name, "param.json")) { pj = e; pj_da = true; }
        else if (exf_gleich(e.name, "param.sfo")) { ps = e; ps_da = true; }
        else if (exf_gleich(e.name, "icon0.png")) { ic = e; ic_da = true; }
    }
    const char *titel = "";
    if (pj_da && pj.laenge > 0 && pj.laenge <= EXF_DATEI_MAX) {
        unsigned char *j = exf_daten(x, pj.c, pj.laenge, pj.am_stueck, EXF_DATEI_MAX, &n);
        if (j && n == pj.laenge && !memchr(j, 0, n)) {
            titel = kern_json_titel(A, (const char *)j);
            htreffer m = h_mt(x->t, (const char *)j, "(?-i)\"titleId\"\\s*:\\s*\"([A-Z]{4}\\d{5})\"");
            if (titel[0] && m.ok) *tid = a_kopie(A, m.gr[1]);
        }
    }
    if (!titel[0] && ps_da && ps.laenge >= 20 && ps.laenge <= EXF_DATEI_MAX) {   /* PS4-Spiel im Abbild: Titel wie kern_sfo_titel */
        unsigned char *f = exf_daten(x, ps.c, ps.laenge, ps.am_stueck, EXF_DATEI_MAX, &n);
        char t[128], ti[16];
        if (f && n == ps.laenge && pkg_sfo_titel(f, n, t, sizeof t)) {
            titel = a_kopie(A, t);
            if (pkg_sfo_feld(f, n, "TITLE_ID", ti, sizeof ti) && r_m(ti, "^[A-Z]{4}\\d{5}$")) *tid = a_kopie(A, ti);
        }
    }
    /* icon0.png am Stück (ohne FAT-Kette oder Cluster für Cluster hintereinander) oder - NEU 1.0.9 (#149) - in Stücken entlang der FAT-Kette
     * (höchstens 1024 Cluster, KERN_BILD_TEILE Stücke); lesen tut es die Oberfläche */
    if (titel[0] && ic_da && ic.laenge >= 8 && ic.laenge <= 4u * 1024 * 1024 && ic.c >= 2 && ic.c - 2 < x->anz) {
        unsigned long long cls = (ic.laenge + x->cl - 1) / x->cl;
        bool stueck = cls <= (unsigned long long)(x->anz - (ic.c - 2));
        if (stueck && !ic.am_stueck && cls > 1) {         /* die FAT-Einträge der Cluster liegen hintereinander: ein Stück lesen (höchstens 32 KB) */
            size_t fl = (size_t)(cls - 1) * 4;
            unsigned char *fb = a_hole(x->t, fl);
            if (!exf_lies(x, x->fat + (unsigned long long)ic.c * 4, fl, fb)) stueck = false;
            for (unsigned long long i = 0; stueck && i + 1 < cls; i++) stueck = pkg_le32(fb + 4 * i) == ic.c + i + 1;
        }
        unsigned long long ab = x->heap + (unsigned long long)(ic.c - 2) * x->cl;
        if (stueck && (!x->groesse || (ab <= x->groesse && ic.laenge <= x->groesse - ab)))
            *bild = bild_ort(x, ab, ic.laenge);
        else if (!stueck && !ic.am_stueck && cls <= 1024) {   /* NEU 1.0.9 (#149): der FAT-Kette folgen, Stücke merken */
            unsigned long long t[KERN_BILD_TEILE][2], rest = ic.laenge; int n = 0; uint32_t c = ic.c; bool ok = true;
            for (unsigned long long i = 0; ok && i < cls; i++) {
                unsigned long long a = x->heap + (unsigned long long)(c - 2) * x->cl, l = rest < x->cl ? rest : x->cl;
                for (int j = 0; j < n; j++) if (a < t[j][0] + t[j][1] && t[j][0] < a + l) ok = false;   /* Codex-Prüfungen 134, 135: kein Cluster zweimal (Kreis), nichts überschneidet sich */
                if (!ok || (x->groesse && (a > x->groesse || l > x->groesse - a))) ok = false;
                else if (n > 0 && t[n - 1][0] + t[n - 1][1] == a) t[n - 1][1] += l;
                else if (n < KERN_BILD_TEILE) { t[n][0] = a; t[n][1] = l; n++; }
                else ok = false;
                rest -= l;
                if (ok && i + 1 < cls && !(c = exf_fat(x, c))) ok = false;
            }
            unsigned char sig[8];
            if (ok && n >= 2 && exf_lies(x, t[0][0], sizeof sig, sig) && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8)) *bild = bild_ort_teile(x, t, n, ic.laenge);
        }
    }
    return titel;
}
/* NEU 1.0.9 (08.11.2026, da_Chris86 01:19 "außer Exfat auch noch andere Dateiformate", Nachprüfung 07:45: ShadowMountPlus empfiehlt
 * .ffpkg): Name, Kennung und Bild auch aus UFS2-Abbildern - .ffpkg, .ufs (kstuff-lite) und UFS2Tool-.img. Aufbau nach FreeBSD
 * sys/ufs/ffs/fs.h, sys/ufs/ufs/dinode.h und dir.h: Superblock bei 64 KB (Kennung 0x19540119 an Stelle 1372, Werte little-endian),
 * Inodes zu 256 Byte, Verzeichnisse in Stücken zu 512 Byte (ein Eintrag überspannt nie ein Stück). ShadowMountPlus legt .ffpkg mit
 * newfs -O 2 -b 65536 -f 65536 an (mkufs2.sh), sce_sys liegt im Hauptverzeichnis. Gelesen werden nur der Superblock, wenige Inodes,
 * die nötigen Verzeichnisse (je höchstens 256 KB) und param.json bzw. param.sfo (höchstens 64 KB), nie das ganze Abbild. Jeder Wert
 * aus der Datei wird geprüft (Größen, Grenzen, Inode- und Blocknummern innerhalb des Dateisystems); passt etwas nicht, gibt es keinen
 * Namen und es bleibt beim Dateinamen. icon0.png nur, wenn es mit der PNG-Kennung beginnt - am Stück oder (#149) in Stücken; dann liest
 * die Oberfläche das Bild selbst (BILD_ORT), die Suche nicht. */
#define UFS2_SB_AB   65536ULL
#define UFS2_KENNUNG 0x19540119u
#define UFS2_WURZEL  2ULL
#define UFS_NICHT    (~0ULL)   /* Blocknummer nicht lesbar oder außerhalb */
typedef struct { unsigned long long fsize, bsize, frag, inopb, ipg, fpg, iblkno, ncg, frags; } ufs_sb;
typedef struct { unsigned art; unsigned long long laenge, db[12], ib0; } ufs_inode;   /* art: 4 Ordner, 8 Datei, 0 sonst */
typedef struct { unsigned long long ino; unsigned typ; char name[64]; } ufs_eintrag;
static bool ufs_zweierpotenz(unsigned long long v) { return v && !(v & (v - 1)); }
static bool ufs_sb_lesen(exf *x, ufs_sb *s)
{
    unsigned char b[1376];
    if (!exf_lies(x, UFS2_SB_AB, sizeof b, b) || pkg_le32(b + 1372) != UFS2_KENNUNG) return false;
    s->iblkno = pkg_le32(b + 16); s->ncg = pkg_le32(b + 44); s->bsize = pkg_le32(b + 48); s->fsize = pkg_le32(b + 52);
    s->frag = pkg_le32(b + 56); s->inopb = pkg_le32(b + 120); s->ipg = pkg_le32(b + 184); s->fpg = pkg_le32(b + 188);
    s->frags = exf_le64(b + 1080);   /* fs_size: Fragmente im Dateisystem */
    if (!ufs_zweierpotenz(s->fsize) || s->fsize < 512 || !ufs_zweierpotenz(s->bsize) || s->bsize < 4096 || s->bsize > 65536
        || s->fsize > s->bsize || s->frag != s->bsize / s->fsize || s->frag > 8 || s->inopb != s->bsize / 256) return false;
    if (s->ipg == 0 || s->ipg % s->inopb || s->ncg == 0 || s->fpg == 0 || s->fpg % s->frag || s->iblkno >= s->fpg) return false;
    return s->frags > 0 && s->frags <= (1ULL << 40) && s->frags <= s->ncg * s->fpg;
}
static bool ufs_inode_lesen(exf *x, const ufs_sb *s, unsigned long long ino, ufs_inode *i)
{
    if (ino < UFS2_WURZEL || ino / s->ipg >= s->ncg) return false;
    unsigned long long cg = ino / s->ipg, rest = ino % s->ipg;
    unsigned long long fsba = s->fpg * cg + s->iblkno + (rest / s->inopb) * s->frag;   /* ino_to_fsba (UFS2: cgstart = cgbase) */
    if (fsba >= s->frags || s->frags - fsba < s->frag) return false;
    unsigned char b[256];
    if (!exf_lies(x, fsba * s->fsize + (ino % s->inopb) * 256, sizeof b, b)) return false;
    unsigned mode = (unsigned)b[0] | (unsigned)b[1] << 8;
    i->art = (mode & 0170000) == 0040000 ? 4 : (mode & 0170000) == 0100000 ? 8 : 0;
    i->laenge = exf_le64(b + 16);
    for (int j = 0; j < 12; j++) i->db[j] = exf_le64(b + 112 + 8 * j);
    i->ib0 = exf_le64(b + 208);
    return i->art != 0;
}
/* Fragment-Nummer von Block lbn der Datei (0 = Loch, UFS_NICHT = nicht lesbar) - nur die direkten Blöcke und die erste Stufe (ib[0]) */
static unsigned long long ufs_block(exf *x, const ufs_sb *s, const ufs_inode *i, unsigned long long lbn, unsigned char **ind)
{
    unsigned long long a, n = s->bsize / 8;
    if (lbn < 12) a = i->db[lbn];
    else if (lbn - 12 >= n) return UFS_NICHT;
    else {
        if (i->ib0 == 0) return 0;
        if (!*ind) {
            if (i->ib0 >= s->frags || s->frags - i->ib0 < s->frag) return UFS_NICHT;
            unsigned char *b = a_hole(x->t, (size_t)s->bsize);
            if (!exf_lies(x, i->ib0 * s->fsize, (size_t)s->bsize, b)) return UFS_NICHT;
            *ind = b;
        }
        a = exf_le64(*ind + 8 * (lbn - 12));
    }
    return a != 0 && a >= s->frags ? UFS_NICHT : a;
}
/* höchstens max Byte der Datei, mit 0 am Ende; NULL = ein Stück nicht lesbar */
static unsigned char *ufs_daten(exf *x, const ufs_sb *s, const ufs_inode *i, size_t max, size_t *n)
{
    *n = 0;
    unsigned long long laenge = i->laenge < max ? i->laenge : max;
    unsigned char *b = a_hole(x->t, (size_t)laenge + 1), *ind = NULL;
    size_t got = 0;
    for (unsigned long long lbn = 0; got < laenge; lbn++) {
        size_t m = laenge - got < s->bsize ? (size_t)(laenge - got) : (size_t)s->bsize;
        unsigned long long a = ufs_block(x, s, i, lbn, &ind);
        if (a == UFS_NICHT) return NULL;
        if (a == 0) memset(b + got, 0, m);                     /* Loch: liest sich als Nullen */
        else if ((m + s->fsize - 1) / s->fsize > s->frags - a || !exf_lies(x, a * s->fsize, m, b + got)) return NULL;
        got += m;
    }
    b[got] = 0; *n = got;
    return b;
}
/* nächsten Eintrag ab Stelle i lesen; liefert die Stelle danach, 0 = keiner mehr. Kaputter Eintrag: Rest seines 512-Byte-Stücks überspringen */
static size_t ufs_naechster(const unsigned char *v, size_t n, size_t i, ufs_eintrag *e)
{
    while (i + 8 <= n) {
        size_t ende = (i / 512 + 1) * 512;
        if (ende > n) ende = n;
        unsigned long long ino = pkg_le32(v + i);
        size_t rl = (size_t)v[i + 4] | (size_t)v[i + 5] << 8, nl = v[i + 7];
        if (rl < 12 || rl % 4 || rl > ende - i || 8 + nl > rl) { i = ende; continue; }
        size_t weiter = i + rl;
        if (ino == 0 || nl == 0 || nl >= sizeof e->name || memchr(v + i + 8, 0, nl)) { i = weiter; continue; }
        memcpy(e->name, v + i + 8, nl); e->name[nl] = 0;
        e->ino = ino; e->typ = v[i + 6];
        return weiter;
    }
    return 0;
}
static bool ufs_ordner(exf *x, const ufs_sb *s, const ufs_eintrag *e, ufs_inode *d)   /* d_type 4 = Ordner, 0 = unbekannt: im Inode nachsehen */
{
    return (e->typ == 4 || e->typ == 0) && ufs_inode_lesen(x, s, e->ino, d) && d->art == 4;
}
static const char *ufs_innen(exf *x, const char **tid, const char **bild)
{
    kern *k = x->k;   /* für A */
    *tid = ""; *bild = "";
    ufs_sb s; ufs_inode w = {0}, d = {0}, sys = {0}, einzig = {0}; ufs_eintrag e = {0};
    if (!ufs_sb_lesen(x, &s) || !ufs_inode_lesen(x, &s, UFS2_WURZEL, &w) || w.art != 4) return "";
    size_t n;
    unsigned char *v = ufs_daten(x, &s, &w, EXF_VERZ_MAX, &n);
    if (!v) return "";
    int ordner = 0; bool sys_da = false;
    for (size_t i = 0; (i = ufs_naechster(v, n, i, &e)) != 0; ) {
        if (!strcmp(e.name, ".") || !strcmp(e.name, "..") || !strcmp(e.name, ".snap") || !strcmp(e.name, "lost+found")) continue;
        if (!ufs_ordner(x, &s, &e, &d)) continue;
        ordner++; einzig = d;
        if (exf_gleich(e.name, "sce_sys")) { sys = d; sys_da = true; }
    }
    if (!sys_da && ordner == 1) {                             /* Spiel in einem einzigen Unterordner, z. B. PPSA03530-app/sce_sys */
        unsigned char *u = ufs_daten(x, &s, &einzig, EXF_VERZ_MAX, &n);
        if (!u) return "";
        for (size_t i = 0; (i = ufs_naechster(u, n, i, &e)) != 0; )
            if (exf_gleich(e.name, "sce_sys") && ufs_ordner(x, &s, &e, &d)) { sys = d; sys_da = true; break; }
    }
    if (!sys_da) return "";
    unsigned char *sv = ufs_daten(x, &s, &sys, EXF_VERZ_MAX, &n);
    if (!sv) return "";
    ufs_inode pj = {0}, ps = {0}, ic = {0}; bool pj_da = false, ps_da = false, ic_da = false;
    for (size_t i = 0; (i = ufs_naechster(sv, n, i, &e)) != 0; ) {
        int was = exf_gleich(e.name, "param.json") ? 1 : exf_gleich(e.name, "param.sfo") ? 2 : exf_gleich(e.name, "icon0.png") ? 3 : 0;
        if (!was || (e.typ != 8 && e.typ != 0) || !ufs_inode_lesen(x, &s, e.ino, &d) || d.art != 8) continue;
        if (was == 1) { pj = d; pj_da = true; } else if (was == 2) { ps = d; ps_da = true; } else { ic = d; ic_da = true; }
    }
    const char *titel = "";                                   /* Name und Kennung wie exf_innen */
    if (pj_da && pj.laenge > 0 && pj.laenge <= EXF_DATEI_MAX) {
        unsigned char *j = ufs_daten(x, &s, &pj, EXF_DATEI_MAX, &n);
        if (j && n == pj.laenge && !memchr(j, 0, n)) {
            titel = kern_json_titel(A, (const char *)j);
            htreffer m = h_mt(x->t, (const char *)j, "(?-i)\"titleId\"\\s*:\\s*\"([A-Z]{4}\\d{5})\"");
            if (titel[0] && m.ok) *tid = a_kopie(A, m.gr[1]);
        }
    }
    if (!titel[0] && ps_da && ps.laenge >= 20 && ps.laenge <= EXF_DATEI_MAX) {   /* PS4-Spiel im Abbild: Titel wie kern_sfo_titel */
        unsigned char *f = ufs_daten(x, &s, &ps, EXF_DATEI_MAX, &n);
        char t[128], ti[16];
        if (f && n == ps.laenge && pkg_sfo_titel(f, n, t, sizeof t)) {
            titel = a_kopie(A, t);
            if (pkg_sfo_feld(f, n, "TITLE_ID", ti, sizeof ti) && r_m(ti, "^[A-Z]{4}\\d{5}$")) *tid = a_kopie(A, ti);
        }
    }
    /* icon0.png, wenn es ein PNG ist und keine Löcher hat - am Stück oder (NEU 1.0.9, #149) in Stücken: Block für Block, direkt
     * hintereinander liegende Blöcke sind ein Stück (höchstens KERN_BILD_TEILE Stücke) */
    if (titel[0] && ic_da && ic.laenge >= 8 && ic.laenge <= 4u * 1024 * 1024 && !strchr(x->p, '\n')) {
        unsigned long long bl = (ic.laenge + s.bsize - 1) / s.bsize, t[KERN_BILD_TEILE][2], rest = ic.laenge;
        unsigned char *ind = NULL; bool ok = true; int n = 0;
        for (unsigned long long lbn = 0; ok && lbn < bl; lbn++) {
            unsigned long long a = ufs_block(x, &s, &ic, lbn, &ind), l = rest < s.bsize ? rest : s.bsize;
            if (a == 0 || a == UFS_NICHT || (l + s.fsize - 1) / s.fsize > s.frags - a) { ok = false; break; }
            unsigned long long ab = a * s.fsize;
            for (int j = 0; j < n; j++) if (ab < t[j][0] + t[j][1] && t[j][0] < ab + l) ok = false;   /* Codex-Prüfungen 134, 135: kein Block zweimal, keine Überschneidung */
            if (!ok || (x->groesse && (ab > x->groesse || l > x->groesse - ab))) ok = false;
            else if (n > 0 && t[n - 1][0] + t[n - 1][1] == ab) t[n - 1][1] += l;
            else if (n < KERN_BILD_TEILE) { t[n][0] = ab; t[n][1] = l; n++; }
            else ok = false;
            rest -= l;
        }
        unsigned char sig[8];
        if (ok && n >= 1 && exf_lies(x, t[0][0], sizeof sig, sig) && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8))
            *bild = bild_ort_teile(x, t, n, ic.laenge);
    }
    return titel;
}
/* NEU 1.0.9 (08.11.2026, #144 - da_Chris86: "außer Exfat auch noch andere Dateiformate"; .ffpfs und .ffpfsc von ShadowMountPlus): Name,
 * Kennung und Bild auch aus PFS-Abbildern. Aufbau nach quer3q/ps5-dump-forge (crates/ps5-dump-forge-pfs, GPL-3.0, nur gelesen; Hinweis
 * da_Chris86 09:42) und an echten Dateien nachgeprüft (Orbit Store als .ffpfs und .ffpfsc, Pegasus DL+ als .ffpfsc): Kopf mit Kennung
 * 20130315 an Stelle 8, Art (0x1C), Blockgröße (0x20), Zahl der Inodes (0x30), der Blöcke (0x38) und der Inode-Blöcke (0x40); Inodes zu
 * 0xA8 Byte ab Block 1; Inode 0 ist die Über-Wurzel, darin "uroot" (das eigentliche Hauptverzeichnis). Verzeichniseinträge: Inode, Art
 * (2 Datei, 3 Ordner), Namenslänge, Eintragslänge (Vielfaches von 8), Name; 16 Null-Byte beenden die Liste. Gelesen wird nur das
 * übliche Abbild: ohne Signatur, 32-Bit-Inodes, unverschlüsselt, jede Datei am Stück (so legen es die Werkzeuge an) - sonst kein Name.
 * .ffpfsc: in uroot liegt genau eine Datei - gepackt (PFSC, kern_entpacken.c) oder nicht - und darin das eigentliche Abbild (exFAT, sonst
 * UFS2); gelesen werden nur die nötigen 64-KB-Blöcke, nie das ganze Abbild. Jeder Wert aus der Datei wird geprüft. */
#define PFS_KENNUNG 20130315ULL
#define PFS_INODE   0xA8u
typedef struct { unsigned long long bs, inodes, bloecke, iblocks; } pfs_kopf;
typedef struct { unsigned mode, flags; unsigned long long gr, gr_echt, ab; } pfs_inode;   /* gr: gespeichert, gr_echt: entpackt, ab: Daten */
typedef struct { unsigned long long ino; int typ; char name[64]; bool kaputt; } pfs_eintrag;   /* name "": zu lang oder mit 0 - zählt trotzdem
                                                   * mit; kaputt: die Liste endete an einem kaputten Eintrag (Codex-Prüfung 131) */
#define PFS_ORDNER(m) (((m) & 0xF000u) == 0x4000u)   /* Codex-Prüfung 130: die ganze Art vergleichen, nicht ein Bit (0xA000 Verknüpfung, */
#define PFS_DATEI(m)  (((m) & 0xF000u) == 0x8000u)   /* 0xC000 ...); in den echten Abbildern 0x416d und 0x816d */
static bool pfs_kopf_lesen(exf *x, pfs_kopf *h)
{
    unsigned char b[0x48];
    if (!exf_lies(x, 0, sizeof b, b)) return false;
    unsigned long long ver = exf_le64(b), kennung = exf_le64(b + 8);
    unsigned mode = (unsigned)b[0x1C] | (unsigned)b[0x1D] << 8;
    h->bs = pkg_le32(b + 0x20); h->inodes = exf_le64(b + 0x30); h->bloecke = exf_le64(b + 0x38); h->iblocks = exf_le64(b + 0x40);
    if (kennung != PFS_KENNUNG || ver < 1 || ver > 2 || (mode & 0x7)) return false;   /* 0x1 signiert, 0x2 64-Bit-Inodes, 0x4 verschlüsselt */
    if (h->bs < 4096 || h->bs > (1u << 20) || (h->bs & (h->bs - 1))) return false;
    if (h->bloecke < 3 || h->bloecke > (1ULL << 40) / h->bs || h->iblocks < 1 || h->iblocks >= h->bloecke - 1) return false;
    if (x->groesse && h->bloecke * h->bs > x->groesse) return false;
    if (h->inodes < 3 || h->inodes > h->iblocks * (h->bs / PFS_INODE)) return false;
    return true;
}
static bool pfs_inode_lesen(exf *x, const pfs_kopf *h, unsigned long long n, pfs_inode *i)
{
    unsigned long long pro = h->bs / PFS_INODE;
    unsigned char b[PFS_INODE];
    if (n >= h->inodes || !exf_lies(x, h->bs * (1 + n / pro) + (n % pro) * PFS_INODE, sizeof b, b)) return false;
    i->mode = (unsigned)b[0] | (unsigned)b[1] << 8;
    i->flags = pkg_le32(b + 4);
    i->gr = exf_le64(b + 8); i->gr_echt = exf_le64(b + 0x10);
    unsigned long long bl = pkg_le32(b + 0x60);
    long long db0 = (int32_t)pkg_le32(b + 0x64);
    /* nur am Stück: db[1..11] alle -1 - bei höchstens einem Block auch alle 0 (so die Über-Wurzel in den echten Abbildern) */
    int32_t r1 = (int32_t)pkg_le32(b + 0x68);
    if ((r1 != -1 && (r1 != 0 || bl > 1))) return false;
    for (int j = 2; j < 12; j++) if ((int32_t)pkg_le32(b + 0x64 + 4 * j) != r1) return false;
    /* ohne Indirekt-Blöcke: alle 0 oder - NEU 1.0.9 (PS5-Test 09.11.2026 17:06, Spider-Man 2 als .ffpfsc ohne Bild, per FTP nachgesehen) -
     * alle -1; beides heißt "keiner" (der Bau-Simulator hat 0, Spider-Man 2 -1) */
    uint32_t i0 = pkg_le32(b + 0x94);
    if (i0 != 0 && i0 != 0xFFFFFFFFu) return false;
    for (int j = 1; j < 5; j++) if (pkg_le32(b + 0x94 + 4 * j) != i0) return false;
    if (db0 < 0 || (unsigned long long)db0 > h->bloecke || bl > h->bloecke - (unsigned long long)db0 || i->gr > bl * h->bs) return false;
    if (i->gr > 0 && (unsigned long long)db0 <= h->iblocks) return false;                       /* Daten nie im Kopf oder bei den Inodes */
    i->ab = (unsigned long long)db0 * h->bs;
    return true;
}
/* Einträge eines Ordners der Reihe nach, ohne "." und ".."; 0 = Ende (auch bei einem kaputten Eintrag - dann gilt der Rest nicht und
 * e->kaputt ist gesetzt; Codex-Prüfung 131: so ist ein kaputter Eintrag vom richtigen Ende der Liste zu unterscheiden; 132: auch ein
 * angefangener Eintrag ganz am Ende - richtig endet eine Liste mit 16 Null-Byte oder genau am Ende, höchstens mit Nullen dahinter).
 * Codex-Prüfung 130: jeder andere Eintrag kommt zurück - auch einer mit langem Namen oder fremder Art (dann name ""), damit "genau eine
 * Datei" in pfs_innen richtig zählt; gesucht wird nur nach kurzen Namen. */
static size_t pfs_naechster(const unsigned char *v, size_t n, size_t i, pfs_eintrag *e)
{
    e->kaputt = false;
    while (i + 16 <= n) {
        uint32_t ino = pkg_le32(v + i);
        int32_t typ = (int32_t)pkg_le32(v + i + 4), nl = (int32_t)pkg_le32(v + i + 8), el = (int32_t)pkg_le32(v + i + 12);
        if (!ino && !typ && !nl && !el) return 0;
        if (el < 16 || (el & 7) || (size_t)el > n - i || nl < 1 || nl > el - 16) { e->kaputt = true; return 0; }
        size_t nx = i + (size_t)el;
        if (typ == 4 || typ == 5) { i = nx; continue; }                       /* "." und ".." */
        e->ino = ino; e->typ = typ; e->name[0] = 0;
        if (nl < (int32_t)sizeof e->name && !memchr(v + i + 16, 0, (size_t)nl)) { memcpy(e->name, v + i + 16, (size_t)nl); e->name[nl] = 0; }
        return nx;
    }
    for (; i < n; i++) if (v[i]) { e->kaputt = true; break; }
    return 0;
}
static unsigned char *pfs_daten(exf *x, const pfs_inode *i, size_t max, size_t *n)   /* ungepackte Daten mit 0 am Ende; NULL = nicht so lesbar */
{
    if ((i->flags & 1) || i->gr == 0 || i->gr > max) return NULL;
    unsigned char *d = a_hole(x->t, (size_t)i->gr + 1);
    if (!exf_lies(x, i->ab, (size_t)i->gr, d)) return NULL;
    d[i->gr] = 0; *n = (size_t)i->gr;
    return d;
}
static bool pfs_suchen(exf *x, const pfs_kopf *h, const pfs_inode *ordner, const char *name, int typ, pfs_inode *aus)
{
    size_t n; pfs_eintrag e, f = {0}; bool da = false;
    if (!PFS_ORDNER(ordner->mode)) return false;
    unsigned char *v = pfs_daten(x, ordner, EXF_VERZ_MAX, &n);
    if (!v) return false;
    for (size_t i = 0; (i = pfs_naechster(v, n, i, &e)) != 0; )
        if (!da && e.typ == typ && exf_gleich(e.name, name)) { f = e; da = true; }
    /* Codex-Prüfung 132: nur aus einer ganz lesbaren Liste (endet sie an einem kaputten Eintrag, wird ihr nicht getraut) */
    return da && !e.kaputt && pfs_inode_lesen(x, h, f.ino, aus) && (typ == 3 ? PFS_ORDNER(aus->mode) : PFS_DATEI(aus->mode));
}
static bool pfs_lies(void *c, unsigned long long ab, size_t n, unsigned char *ziel)   /* für kern_pfsc: die Datei selbst, Stelle ab Dateianfang */
{
    exf *x = c; size_t len = 0;
    if (ab > (unsigned long long)INT64_MAX - n || (x->groesse && (ab > x->groesse || n > x->groesse - ab))) return false;
    if (!s_lies_ab(x->k->S, x->p, (long long)ab, n, ziel, &len) || len != n) return false;
    x->gelesen += n;
    return true;
}
static const char *pfs_innen(exf *x, const char **tid, const char **bild)
{
    kern *k = x->k;   /* für A */
    *tid = ""; *bild = "";
    pfs_kopf h; pfs_inode sw, ur, d;
    if (x->pfsc || x->basis || !pfs_kopf_lesen(x, &h) || !pfs_inode_lesen(x, &h, 0, &sw) || !pfs_suchen(x, &h, &sw, "uroot", 3, &ur)) return "";
    /* uroot einmal lesen (Ordner sind meist einen ganzen Block groß): sce_sys - oder genau eine Datei (.ffpfsc); jeder Eintrag außer "." und
     * ".." zählt mit, auch einer mit langem Namen oder fremder Art (Codex-Prüfung 130) */
    size_t n; pfs_eintrag e, ein = {0}, se = {0}; int dateien = 0, andere = 0; bool sys_da = false;
    unsigned char *uv = pfs_daten(x, &ur, EXF_VERZ_MAX, &n);
    if (!uv) return "";
    for (size_t i = 0; (i = pfs_naechster(uv, n, i, &e)) != 0; ) {
        if (e.typ == 3 && !sys_da && exf_gleich(e.name, "sce_sys")) { se = e; sys_da = true; }
        if (e.typ == 2) { dateien++; ein = e; } else andere++;
    }
    if (e.kaputt) return "";                                   /* Codex-Prüfungen 131, 132: einer kaputten Liste wird nicht getraut */
    if (sys_da) {
        pfs_inode sys, pj, ps, ic; bool pj_da = false, ps_da = false, ic_da = false;
        if (!pfs_inode_lesen(x, &h, se.ino, &sys) || !PFS_ORDNER(sys.mode)) return "";
        unsigned char *sv = pfs_daten(x, &sys, EXF_VERZ_MAX, &n);
        for (size_t i = 0; sv && (i = pfs_naechster(sv, n, i, &e)) != 0; ) {   /* sce_sys auch nur einmal lesen */
            if (e.typ != 2) continue;
            if (!pj_da && exf_gleich(e.name, "param.json")) pj_da = pfs_inode_lesen(x, &h, e.ino, &pj) && PFS_DATEI(pj.mode);
            else if (!ps_da && exf_gleich(e.name, "param.sfo")) ps_da = pfs_inode_lesen(x, &h, e.ino, &ps) && PFS_DATEI(ps.mode);
            else if (!ic_da && exf_gleich(e.name, "icon0.png")) ic_da = pfs_inode_lesen(x, &h, e.ino, &ic) && PFS_DATEI(ic.mode);
        }
        if (e.kaputt) return "";                               /* sce_sys ebenso (Codex-Prüfung 132) */
        const char *titel = "";                                /* Name und Kennung wie exf_innen */
        unsigned char *j = pj_da ? pfs_daten(x, &pj, EXF_DATEI_MAX, &n) : NULL;
        if (j && !memchr(j, 0, n)) {
            titel = kern_json_titel(A, (const char *)j);
            htreffer m = h_mt(x->t, (const char *)j, "(?-i)\"titleId\"\\s*:\\s*\"([A-Z]{4}\\d{5})\"");
            if (titel[0] && m.ok) *tid = a_kopie(A, m.gr[1]);
        }
        unsigned char *f = !titel[0] && ps_da && ps.gr >= 20 ? pfs_daten(x, &ps, EXF_DATEI_MAX, &n) : NULL;
        char t[128], ti[16];
        if (f && pkg_sfo_titel(f, n, t, sizeof t)) {   /* PS4-Spiel im Abbild */
            titel = a_kopie(A, t);
            if (pkg_sfo_feld(f, n, "TITLE_ID", ti, sizeof ti) && r_m(ti, "^[A-Z]{4}\\d{5}$")) *tid = a_kopie(A, ti);
        }
        unsigned char sig[8];                                  /* Bild: ungepackt, am Stück, mit PNG-Kennung - dann liest es die Oberfläche */
        if (titel[0] && ic_da && !(ic.flags & 1) && ic.gr >= 8 && ic.gr <= 4u * 1024 * 1024 && exf_lies(x, ic.ab, sizeof sig, sig) && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8))
            *bild = bild_ort(x, ic.ab, ic.gr);
        return titel;
    }
    /* .ffpfsc (und ein ungepacktes Abbild im Abbild): in uroot genau eine Datei, sonst nichts (die Liste ist ganz lesbar, siehe oben) */
    if (dateien != 1 || andere != 0 || !pfs_inode_lesen(x, &h, ein.ino, &d) || !PFS_DATEI(d.mode) || d.gr == 0) return "";
    exf y = *x;
    y.fat = y.heap = y.cl = 0; y.anz = 0; y.gelesen = 0;
    kern_pfsc *pc = a_hole(x->t, sizeof *pc);
    if (d.flags & 1) {
        if (!kern_pfsc_auf(pc, x->t, pfs_lies, x, d.ab, d.gr) || pc->laenge != d.gr_echt) return "";
        y.pfsc = pc; y.groesse = pc->laenge;
    } else { y.basis = d.ab; y.groesse = d.gr; }
    const char *r = exf_innen(&y, tid, bild);
    if (!r[0]) r = ufs_innen(&y, tid, bild);
    x->gelesen += y.gelesen;                                   /* gepackt: zählt pfs_lies selbst (y.gelesen bleibt 0) */
    return r;
}
static size_t exf_zuletzt;   /* nur für die PC-Tests: so viele Bytes las der letzte Aufruf */
static const char *abbild_titel_mit(kern *k, const char *p, long long groesse, const char **tid, const char **bild)
{
    arena *volatile t = arena_neu();
    exf x = { k, p, t, 0, 0, 0, groesse > 0 ? (unsigned long long)groesse : 0, 0, 0 };
    const char *volatile r = "";
    const char *ti = "", *bi = "";
    exf_zuletzt = 0;
    VERSUCHE {
        r = exf_innen(&x, &ti, &bi);
        if (!r[0]) r = ufs_innen(&x, &ti, &bi);   /* 1.0.9: sonst UFS2 */
        if (!r[0]) r = pfs_innen(&x, &ti, &bi);   /* 1.0.9 (#144): sonst PFS */
        exf_zuletzt = x.gelesen;
    }
    FANGE { arena_frei(t); t = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = ""; ti = ""; bi = ""; } ENDE_VERSUCHE;
    if (t) arena_frei(t);
    *tid = r[0] ? ti : ""; *bild = r[0] ? bi : "";
    return r;
}
static const char *abbild_titel(kern *k, const char *p, long long groesse) { const char *ti, *bi; return abbild_titel_mit(k, p, groesse, &ti, &bi); }
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): Name, Kennung und Bild eines entpackten Spiels (Ordner mit sce_sys/param.json bzw. param.sfo) -
 * wie bei installierten Spielen (app_titel_lesen), aber höchstens 256 KB (param.json) bzw. 64 KB (param.sfo) - der Ordner kann alles
 * Mögliche enthalten. Nur lesen, mit eigenem Speicher, der danach frei wird; ein Lesefehler heißt: kein Name. */
#define ORDNER_JSON_MAX (256 * 1024)
#define ORDNER_SFO_MAX (64 * 1024)
static const unsigned char *datei_bis(kern *k, arena *t, const char *p, size_t max, size_t *n)   /* NULL = fehlt, nicht lesbar, leer oder größer */
{
    unsigned char *b = a_hole(t, max + 2); size_t len = 0;
    if (!s_lies_ab(k->S, p, 0, max + 1, b, &len) || len == 0 || len > max) return NULL;
    b[len] = 0; *n = len;
    return b;
}
static const char *ordner_innen(kern *k, arena *t, const char *p, const char **tid)
{
    size_t n = 0; const char *titel = "", *ti = "";
    const unsigned char *j = datei_bis(k, t, VERB(t, p, "/sce_sys/param.json"), ORDNER_JSON_MAX, &n);
    if (j && !memchr(j, 0, n)) {
        const char *s = h_ohne_bom((const char *)j);
        if (h_m(s, "titleName")) {
            titel = kern_json_titel(t, s);
            htreffer m = h_mt(t, s, "(?-i)\"titleId\"\\s*:\\s*\"([A-Z]{4}\\d{5})\"");
            if (titel[0] && m.ok) ti = m.gr[1];
        }
    }
    if (!titel[0]) {                                           /* PS4-Spiel als Ordner: param.sfo */
        const unsigned char *f = datei_bis(k, t, VERB(t, p, "/sce_sys/param.sfo"), ORDNER_SFO_MAX, &n);
        if (f) {
            mtab h = kern_sfo_lesen(t, f, n);
            titel = kern_sfo_titel(t, &h);
            const char *s = kern_sfo_wert(t, &h, "TITLE_ID");
            if (titel[0] && r_m(s, "^[A-Z]{4}\\d{5}$")) ti = s;
        }
    }
    if (!titel[0]) return "";
    *tid = a_kopie(A, ti);
    return a_kopie(A, titel);
}
static const char *ordner_titel(kern *k, const char *p, const char **tid, const char **bild)
{
    *tid = ""; *bild = "";
    arena *volatile t = arena_neu();
    const char *volatile r = "", *volatile ti = "";
    VERSUCHE { const char *x = ""; r = ordner_innen(k, t, p, &x); ti = x; }
    FANGE { arena_frei(t); t = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = ""; ti = ""; } ENDE_VERSUCHE;
    if (t) arena_frei(t);
    if (!r[0]) return "";
    *tid = ti;
    volatile bool da = false;
    VERSUCHE { da = ti[0] && s_existiert(k->S, VERB(A, p, "/sce_sys/icon0.png")); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
    if (da) *bild = VERB(A, p, "/sce_sys/icon0.png\n0\n0");
    return r;
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31, da_Chris86: "bei den PS4-Spielen sind die Bilder und die Beschriftung da, bei den PS5-Spielen
 * nicht"): Anzeige-Zusatz "  [Spiel: <Name>]" für eine Spieldatei oder einen Spiel-Ordner ohne Kachel. Der Name kommt aus dem Spiel selbst
 * (Abbild: sce_sys im exFAT oder, seit 1.0.9, im UFS2; Ordner: sce_sys/param.json bzw. param.sfo), sonst aus den Belegen zur Spielnummer im Namen (Aufnahmen, frühere
 * Protokolle, Spielstände - rest_name, wie bei Resten). Bis hier wurde nur ein Abbild gelesen, dessen Dateiname nichts als die Spielnummer
 * hatte. Die Kennung, zu der der Name gehört, steht immer im Zusatz ("[Spiel: Marvel's Spider-Man 2 (PPSA03016)]") - daran findet die
 * Oberfläche das Bild, auch wenn im Dateinamen keine oder eine andere Nummer steht (Codex-Prüfung 111); Zeile und Name zeigen sie nicht
 * (kern_art.c spiel_von). Wo icon0.png liegt, merkt sich BILD_ORT (lesen tut es nur die Oberfläche). "" = kein Name. */
static const char *spiel_zusatz(kern *k, const char *p, const char *name, long long groesse, bool ordner)
{
    const char *t = "", *tid = "", *bild = "";
    if (ordner) t = ordner_titel(k, p, &tid, &bild);
    else t = abbild_titel_mit(k, p, groesse, &tid, &bild);
    const char *kid = tid;                                   /* Kennung, zu der Name und Bild gehören */
    if (!t[0]) {
        htreffer m = h_mt(A, name, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
        if (m.ok) { t = rest_name(k, m.gr[1]); kid = m.gr[1]; }
    }
    if (strlen(t) > 100) { char b[101]; memcpy(b, t, 100); b[100] = 0; t = pkg_text(A, b); } else t = pkg_text(A, t);
    t = h_trim(A, r_r(A, t, "\\s{2,}", " "));   /* Codex-Prüfung 113: im Namen nie "  [" - so beginnt der nächste Zusatz */
    while (*t == ' ') t++;
    if (!t[0]) return "";
    if (tid[0] && bild[0] && !mt_hat(&k->BILD_ORT, tid)) mt_setze(A, &k->BILD_ORT, a_kopie(A, tid), (void *)a_kopie(A, bild));
    return VERB(A, T("  [Spiel: ", "  [game: "), t, kid[0] ? VERB(A, " (", kid, ")") : "", "]");
}
/* NEU 1.7 (Prüfung 642, Fehler seit 1.5): "  [Spiel: " wird in der eingestellten Sprache erzeugt ("[juego: ", "[jeu : " ...); die Muster,
 * die die Markierung wiederfinden, kannten nur Spiel|game. Liefert (?:Spiel|game|<Wort der Sprache>) ? - davor "\[", danach ": ". */
const char *kern_spiel_marke_rx(arena *a)
{
    /* Prüfung 643: das Wort aller Sprachen (sp_alle), nicht nur der eingestellten */
    const char *f[SP_ALLE_MAX]; int n = sp_alle("  [Spiel: ", "  [game: ", f);
    const char *r = "(?:";
    for (int i = 0, k = 0; i < n; i++) {
        const char *s = strchr(f[i], '['); if (!s) continue;
        s++;
        const char *e = strchr(s, ':'); if (!e) continue;
        while (e > s && e[-1] == ' ') e--;
        char w[96]; size_t o = 0;
        for (const char *p = s; p < e && o + 3 < sizeof w; p++) { if (strchr("\\^$.|?*+()[]{}", *p)) w[o++] = '\\'; w[o++] = *p; }
        w[o] = 0;
        if (!w[0]) continue;
        r = VERB(a, r, k++ ? "|" : "", a_kopie(a, w));
    }
    return VERB(a, r, ") ?");
}
/* NEU 1.0.8: nur für die PC-Tests - Name aus dem Abbild (ohne Prüfung des Dateinamens) und wie viele Bytes gelesen wurden */
const char *kern_abbild_titel_test(kern *k, const char *p, size_t *gelesen) { const char *t = abbild_titel(k, p, 0); *gelesen = exf_zuletzt; return t; }
/* NEU 1.0.9 (Codex-Prüfung 125: die selbst gebauten Testabbilder prüfen den Leser nur gegen sich selbst): nur für die PC-Tests - eine
 * Datei im UFS2-Abbild über ihren Pfad lesen (höchstens 64 KB). Damit wird der Leser an einem fremden, echten UFS2 geprüft
 * (test/kern/daten/ufs2_dfvfs.raw.gz, mit FreeBSD newfs angelegt). Verknüpfungen und Ordner werden nicht als Datei gelesen. NULL = nicht da. */
const unsigned char *kern_ufs_datei_test(kern *k, const char *p, const char *innen, size_t *n)
{
    *n = 0;
    arena *volatile t = arena_neu();
    const unsigned char *volatile r = NULL;
    volatile size_t rn = 0;
    VERSUCHE {
        exf x = { k, p, t, 0, 0, 0, 0, 0, 0 };
        ufs_sb s; ufs_inode d = {0}; ufs_eintrag e = {0};
        bool ok = ufs_sb_lesen(&x, &s) && ufs_inode_lesen(&x, &s, UFS2_WURZEL, &d);
        sliste teile = r_split(t, innen, "/");
        for (int j = 0; ok && j < teile.n; j++) {
            if (!teile.e[j][0]) continue;
            size_t vn; unsigned char *v = d.art == 4 ? ufs_daten(&x, &s, &d, EXF_VERZ_MAX, &vn) : NULL;
            bool gef = false;
            for (size_t i = 0; v && (i = ufs_naechster(v, vn, i, &e)) != 0; ) if (!strcmp(e.name, teile.e[j])) { gef = ufs_inode_lesen(&x, &s, e.ino, &d); break; }
            ok = gef;
        }
        size_t m = 0; unsigned char *b = ok && d.art == 8 ? ufs_daten(&x, &s, &d, 64 * 1024, &m) : NULL;
        if (b && m == d.laenge) { unsigned char *c = a_hole(A, m + 1); memcpy(c, b, m + 1); r = c; rn = m; }
    }
    FANGE { arena_frei(t); t = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = NULL; rn = 0; } ENDE_VERSUCHE;
    if (t) arena_frei(t);
    *n = rn;
    return r;
}
/* NEU 1.0.9 (#144): nur für die PC-Tests - eine Datei im PFS-Abbild über ihren Pfad unter uroot lesen (höchstens 64 KB, nur ungepackt). Damit
 * wird der Leser an echten Abbildern geprüft (am PC, nicht im Projekt: da_Chris86s Testdateien). NULL = nicht da. */
const unsigned char *kern_pfs_datei_test(kern *k, const char *p, const char *innen, size_t *n)
{
    *n = 0;
    arena *volatile t = arena_neu();
    const unsigned char *volatile r = NULL;
    volatile size_t rn = 0;
    VERSUCHE {
        exf x = { k, p, t, 0, 0, 0, 0, 0, 0, 0, NULL };
        pfs_kopf h; pfs_inode sw, d;
        bool ok = pfs_kopf_lesen(&x, &h) && pfs_inode_lesen(&x, &h, 0, &sw) && pfs_suchen(&x, &h, &sw, "uroot", 3, &d);
        sliste teile = r_split(t, innen, "/");
        for (int j = 0; ok && j < teile.n; j++) {
            if (!teile.e[j][0]) continue;
            pfs_inode z;
            ok = pfs_suchen(&x, &h, &d, teile.e[j], j + 1 < teile.n ? 3 : 2, &z);
            if (ok) d = z;
        }
        size_t m = 0; unsigned char *b = ok && PFS_DATEI(d.mode) ? pfs_daten(&x, &d, 64 * 1024, &m) : NULL;
        if (b) { unsigned char *c = a_hole(A, m + 1); memcpy(c, b, m + 1); r = c; rn = m; }
    }
    FANGE { arena_frei(t); t = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = NULL; rn = 0; } ENDE_VERSUCHE;
    if (t) arena_frei(t);
    *n = rn;
    return r;
}
/* NEU 1.0.9 (#145, Recherche doku/recherche_prosperostore_2026-11-08.md; da_Chris86 08.11.2026 08:12: "schau mal wie viele apps es anbietet.
 * die alle sauber zu löschen dann wieder"): ProsperoStore (darkxex/ProsperoStore @44ae9f6, src/install/transaction.cpp, nur gelesen) legt je
 * installierter App einen Beleg /data/prosperostore/receipts/<Kennung>.json an ("titleId", "location") und je Laufwerk Arbeitsordner
 * <Laufwerk>/prosperostore/{previous,backup,trash,staging}/<Kennung> (staging auch <Kennung>.zip): previous ist die vorige Fassung samt allem,
 * was darin lag (bis zum nächsten Update), backup dasselbe während eines Updates, trash und staging sind Reste einer Arbeit. Deinstalliert
 * ProsperoStore eine App, bleibt previous liegen. Diese Teile gehören der App mit dieser Kennung, nicht ProsperoStore: jeder ist ein eigener
 * Eintrag (StoreTeil), steht bei der Kachel mit dieser Kennung (kachel_bloecke) und ohne sie für sich - mit dem Namen der App, wenn er sich
 * lesen lässt. Der Rest des Ordners bleibt EIN Eintrag bei ProsperoStore - nur ein Unterordner mit PKG-Dateien wird wie überall aufgeteilt
 * (PKG-Dateien bei ihrem Spiel, sein Rest eine eigene Zeile, auch bei ProsperoStore). Der App-Ordner selbst (homebrew/<Kennung>) steht schon über
 * seine Kennung bei der Kachel. Ein Beleg zählt nur, wenn er sich lesen lässt und genau seine Kennung nennt. Steht in journal.json eine
 * angefangene Arbeit, bleiben die Teile dieser Kennung im Rest (ProsperoStore macht sie beim nächsten Start selbst fertig); lässt sich
 * journal.json nicht lesen, wird nichts herausgelöst (wie bis 1.0.8). PKG-Dateien in den Teilen und im Rest stehen wie überall bei ihrem
 * Spiel (Befund 12). Nur lesen. */
#define STORE_JSON_MAX 16384
typedef struct { const char *pfad, *id, *an; int art; bool ordner; } store_teil;
/* "titleId" einer kleinen JSON-Datei von ProsperoStore (Beleg, journal.json): "" = keine gültige Kennung, NULL = nicht lesbar */
static const char *store_kennung(kern *k, const char *p)
{
    const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
    VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, p, STORE_JSON_MAX + 1, &dd, &nn); d = dd; n = nn; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
    if (!ok || !d) return NULL;
    if (n == 0 || n > STORE_JSON_MAX || memchr((const void *)d, 0, n)) return "";
    cJSON *o = cJSON_ParseWithOpts(a_kopie_n(A, (const char *)d, n), NULL, true);
    if (!o) return "";
    const cJSON *i = cJSON_IsObject(o) ? cJSON_GetObjectItemCaseSensitive(o, "titleId") : NULL;
    const char *r = (cJSON_IsString(i) && i->valuestring && r_m(i->valuestring, "^[A-Z]{4}[0-9]{5}$")) ? a_kopie(A, i->valuestring) : "";
    cJSON_Delete(o);
    return r;
}
/* Kennung der angefangenen Arbeit laut /data/prosperostore/journal.json: "" = keine, NULL = unklar (nicht lesbar oder ungültig) */
static const char *store_offen(kern *k)
{
    const char *j = "/user/data/prosperostore/journal.json";
    volatile int da = -1;
    VERSUCHE { da = s_existiert(k->S, j) ? 1 : 0; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = -1; } ENDE_VERSUCHE;
    if (da <= 0) return da == 0 ? "" : NULL;
    const char *id = store_kennung(k, j);
    return id && id[0] ? id : NULL;
}
/* Zusatz "  [App: <Name> (<Kennung>)]" - der Name aus der aufgehobenen Fassung selbst (sce_sys), sonst wie bei Resten; "" = keiner */
static const char *store_zusatz(kern *k, const char *p, const char *id, bool ordner)
{
    const char *tid = "", *bild = "", *t = ordner ? ordner_titel(k, p, &tid, &bild) : "";
    if (!t[0] || strcmp(tid, id) != 0) { t = rest_name(k, id); bild = ""; }
    if (strlen(t) > 100) { char b[101]; memcpy(b, t, 100); b[100] = 0; t = pkg_text(A, b); } else t = pkg_text(A, t);
    t = h_trim(A, r_r(A, t, "\\s{2,}", " "));   /* im Namen nie "  [" (Codex-Prüfung 113) */
    if (!t[0]) return "";
    if (bild[0] && !mt_hat(&k->BILD_ORT, id)) mt_setze(A, &k->BILD_ORT, a_kopie(A, id), (void *)a_kopie(A, bild));
    return VERB(A, T("  [App: ", "  [app: "), t, " (", id, ")]");
}
