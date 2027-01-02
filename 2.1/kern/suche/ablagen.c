/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Store, Ausgliedern, Playden, Kraken.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* p = .../prosperostore (intern, M.2, USB), anzeige = Name in der Zeile. false = nichts herausgelöst (dann wie bisher) */
static bool merke_store(kern *k, const char *p, int kat, const char *anzeige)
{
    if (kern_selbstschutz_enthaelt(k, p)) return false;
    const char *pz = VERB(A, p, "/");
    for (int j = 0; j < k->SpielQuellen.n; j++) if (txt_beginnt(k->SpielQuellen.e[j], pz)) return false;   /* ein Spiel darin: wie bisher */
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) return false;
    const char *offen = store_offen(k);
    if (!offen) return false;                                           /* angefangene Arbeit unklar: nichts herauslösen */
    bool intern = !strcmp(p, "/user/data/prosperostore");               /* Belege gibt es nur hier */
    static const char *const UNTER[5] = { "previous", "backup", "trash", "staging", "receipts" };
    /* 1. was herausgelöst wird - noch nichts gemerkt */
    pliste tl = {0}, rest_d = {0}; sliste rest = {0}, auf = {0};
    for (int i = 0; i < l->n; i++) {
        const datei *e = &l->e[i];
        const char *q = VERB(A, p, "/", e->name);
        int u = -1;
        for (int j = 0; j < 5; j++) if (!strcmp(e->name, UNTER[j])) u = j;
        dliste *volatile ul = NULL;
        if (u >= 0 && !e->ist_link && e->ist_ordner && (u < 4 || intern)) {
            VERSUCHE { ul = s_liste(k->S, q, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ul = NULL; } ENDE_VERSUCHE;
        }
        int vor = tl.n; sliste ur = {0}; pliste ur_d = {0};
        for (int j = 0; ul && j < ul->n; j++) {
            const datei *g = &ul->e[j];
            const char *gp = VERB(A, q, "/", g->name), *id = NULL;
            int art = 0;
            if (g->ist_link) {}
            else if (u < 4 && g->ist_ordner && r_m(g->name, "^[A-Z]{4}[0-9]{5}$")) { id = g->name; art = u < 2 ? STORE_FASSUNG : STORE_REST; }
            else if (u == 3 && !g->ist_ordner && r_m(g->name, "^[A-Z]{4}[0-9]{5}\\.zip$")) { id = a_kopie_n(A, g->name, 9); art = STORE_REST; }
            else if (u == 4 && !g->ist_ordner && r_m(g->name, "^[A-Z]{4}[0-9]{5}\\.json$")) {
                const char *b = a_kopie_n(A, g->name, 9), *jk = store_kennung(k, gp);
                if (jk && !strcmp(jk, b)) { id = b; art = STORE_BELEG; }
            }
            if (!id || !strcmp(id, offen)) { sl_add(A, &ur, gp); pl_add(A, &ur_d, (void *)g); continue; }
            store_teil *t = a_hole(A, sizeof *t);
            t->pfad = gp; t->id = id; t->art = art; t->ordner = g->ist_ordner; t->an = VERB(A, anzeige, "/", e->name, "/", g->name);
            pl_add(A, &tl, t);
        }
        if (tl.n == vor) { sl_add(A, &rest, q); pl_add(A, &rest_d, (void *)e); continue; }   /* nichts herausgelöst: als Ganzes im Rest */
        sl_add(A, &auf, q);
        for (int j = 0; j < ur.n; j++) { sl_add(A, &rest, ur.e[j]); pl_add(A, &rest_d, ur_d.e[j]); }
    }
    if (tl.n == 0) return false;
    /* 2. merken: aufgeteilte Ordner (äußere vor inneren, leer nach dem Löschen mit weg), die Teile, der Rest */
    sl_add(A, &k->AUFGEKLAPPT, p); sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    for (int i = 0; i < tl.n; i++) {
        store_teil *t = tl.e[i];
        const char *zs = store_zusatz(k, t->pfad, t->id, t->ordner && t->art == STORE_FASSUNG);
        int vb = k->bau.n, r = t->ordner ? merke_pkg_ordner(k, t->pfad, t->an, kat, NULL) : 0;   /* Befund 12: PKG-Dateien darin bei ihrem Spiel */
        if (r <= 0) {
            sliste e1 = L1(A, t->pfad);
            MERKE(k, &e1, kat, t->an, 0);
            if (r < 0 && k->MERKE_OK && k->bau.n > vb) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
        }
        for (int b = vb; b < k->bau.n; b++) {
            eintrag *f = k->bau.e[b];
            if (f->PkgArt) continue;
            f->StoreTeil = (unsigned char)t->art; f->Text = VERB(A, f->Text, zs); f->TextBasis = VERB(A, f->TextBasis, zs);
        }
    }
    sliste rest2 = {0}; bool pk_offen = false;
    const char *wz = intern ? p : NULL;                                 /* wie die Sammelzeile neben PS5 Cleanup (Codex-Prüfung 98) */
    for (int j = 0; j < rest.n; j++) {
        const char *q = rest.e[j]; const datei *d = rest_d.e[j];
        if (!d->ist_link && !ist_zwischendatei(d->name)) {
            const char *an = VERB(A, anzeige, q + strlen(p));
            if (!d->ist_ordner && h_m(d->name, "(?i)\\.pkg$")) { merke_pkg(k, q, an, S_GR0(k->S, q, d), NULL); continue; }
            if (d->ist_ordner) { int r = merke_pkg_ordner(k, q, an, kat, wz); if (r > 0) continue; if (r < 0) pk_offen = true; }
        }
        sl_add(A, &rest2, q);
    }
    if (rest2.n > 0) {
        MERKE(k, &rest2, kat, VERB(A, anzeige, T("  (ohne die Teile einzelner Apps)", "  (without the parts of single apps)")), 0);
        if (k->MERKE_OK && k->bau.n > 0) { eintrag *f = k->bau.e[k->bau.n - 1]; if (pk_offen) f->PkgOffen = true; if (wz && !f->ToolOrdner) f->ToolOrdner = wz; }
    }
    return true;
}
/* NEU 1.0.10: Ist q ein echter Ordner (keine Verknüpfung)? Nur dann darf er aufgeteilt werden - sonst stünden Pfade hinter der
 * Verknüpfung in der Liste statt ihrer selbst (Codex-Prüfung 159 (2)). */
static bool echter_ordner(kern *k, const char *q)
{
    int sl = txt_letzter(q, '/');
    if (sl <= 0) return false;
    const char *el = a_kopie_n(A, q, (size_t)sl), *nm = q + sl + 1;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, el, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int j = 0; l && j < l->n; j++) if (!strcmp(l->e[j].name, nm)) return l->e[j].ist_ordner && !l->e[j].ist_link;
    return false;
}
/* NEU 1.0.10: den Pfad ziel aus einer Pfadliste herauslösen - ein Ordner darüber wird durch seinen Inhalt ersetzt (außer ziel), bis ziel
 * selbst dasteht. auf bekommt die so aufgeteilten Ordner, äußere zuerst (leer nach dem Löschen mit weg, wie AUFGEKLAPPT). Ließ sich ein
 * Ordner unterwegs nicht lesen, ist er eine Verknüpfung oder steht ziel gar nicht drin: false, die Liste bleibt unverändert. */
static bool pfad_ausgliedern(kern *k, sliste *pf, const char *ziel, sliste *auf, int tiefe)
{
    if (tiefe > 16) return false;
    /* F-111: steht ziel hier gar nicht drin (weder selbst noch ein Ordner darüber), gleich nein - vorher wurde die Liste jedes Eintrags für jedes Programm neu aufgebaut */
    bool kann = false;
    for (int i = 0; i < pf->n && !kann; i++) { size_t lq = strlen(pf->e[i]); kann = !strncmp(ziel, pf->e[i], lq) && (!ziel[lq] || ziel[lq] == '/'); }
    if (!kann) return false;
    sliste neu = {0}, a2 = {0}; bool getan = false;
    for (int i = 0; i < pf->n; i++) {
        const char *q = pf->e[i]; size_t lq = strlen(q);
        if (!strcmp(q, ziel)) { getan = true; continue; }
        if (!getan && !strncmp(ziel, q, lq) && ziel[lq] == '/' && echter_ordner(k, q)) {
            dliste *volatile l = NULL;
            VERSUCHE { l = s_liste(k->S, q, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
            sliste kinder = {0}, ua = {0};
            for (int j = 0; l && j < l->n; j++) if (strcmp(l->e[j].name, ".") && strcmp(l->e[j].name, "..")) sl_add(A, &kinder, VERB(A, q, "/", l->e[j].name));
            if (l && pfad_ausgliedern(k, &kinder, ziel, &ua, tiefe + 1)) { sl_add(A, &a2, q); sl_add_alle(A, &a2, &ua); sl_add_alle(A, &neu, &kinder); getan = true; continue; }
        }
        sl_add(A, &neu, q);
    }
    if (getan) { *pf = neu; sl_add_alle(A, auf, &a2); }
    return getan;
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 05:59: "TabShifter.elf ist kein offizieller von payloadmgr unterstützter Download"): was man selbst in
 * den Ordner eines Payload-Verwalters hochlädt (/user/data/<Verwalter>/payloads/local/<Name>, beim Payload Manager "origin": "web_upload"),
 * gehört nicht dem Verwalter, er bewahrt es nur auf. Es wird aus den Einträgen des Verwalters herausgelöst und ist ein eigener Eintrag: unter
 * der Kachel mit diesem Namen (kachel_bloecke, besitzer_teil = Name), sonst für sich. Herausgelöst wird, was in einem Eintrag der Ordner
 * selbst, ein Ordner darüber (dann aufgeteilt) oder etwas darin ist (schon aufgeteilt, z. B. neben einer Kopie von PS5 Cleanup - Codex-Prüfung
 * 159 (3)). Eine Kopie von PS5 Cleanup bleibt geschützt (gesperrte Einträge werden nicht angefasst) und wird wie überall erst zum Schluss
 * entfernt. Bleibt von einem Eintrag nichts übrig, entfällt er (Codex-Prüfung 159 (1)). Für jeden Verwalter mit diesem Aufbau, keine Liste. */
/* Den Ordner cp aus den Einträgen lösen, in denen er (als Ganzes, in einem Ordner darüber oder mit Teilen darin) steckt, und als EIGENEN
 * Eintrag "text" anlegen - im Bereich des ersten Eintrags, aus dem er kam. false = nirgends enthalten oder steht schon für sich (nichts
 * geändert). Gesperrtes, Kacheln und Spieldateien bleiben, wie sie sind; aufgeteilt werden nur echte Ordner (pfad_ausgliedern). */
static bool herausloesen_kat(kern *k, const char *cp, const char *text, int kat_neu);
static bool herausloesen(kern *k, const char *cp, const char *text) { return herausloesen_kat(k, cp, text, -1); }
/* NEU 1.0.10 (da_Chris86 12.11.2026 15:25): kat_neu >= 0 - der herausgelöste Teil kommt in diesen Bereich (Spielstände aus Playden) */
static bool herausloesen_kat_a(kern *k, arena *ab, const char *cp, const char *text, int kat_neu)
{
    const char *cz = VERB(A, cp, "/");
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->PfadeBasis.n != 1 || strcmp(f->PfadeBasis.e[0], cp)) continue;
        /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 11:17, grober Fehler): steht cp schon für sich, ist das meist der REST eines Ordners, aus dem
         * vorher etwas anderes herausgelöst wurde (/data/ps5-react mit genau PPSA99471 und PPSA11453: nach Jobee'sLair blieb nur der Ordner von
         * BlackBox übrig - er stand als "ps5-react" mit "neu herunterladen" unter Apps statt als "BlackBox – Daten" bei BlackBox). Bis 1.3 hieß
         * das "schon erledigt" und blieb so. Jetzt bekommt er dieselbe Behandlung wie beim Herauslösen - nur ein schlichter Rest unter Apps
         * oder Sonstiges, nie Gesperrtes, Kacheln, Spieldateien, PKG-Dateien oder etwas aus einem anderen Bereich (wie "separat" unten). */
        if (f->Gesperrt || f->Kachel || f->KachelId || f->Quelle[0] || f->PkgArt || (f->Kat != 5 && f->Kat != 6)) return false;
        int kat = f->Kat; bool offen = f->PkgOffen;
        sliste neu = {0}; sl_add(A, &neu, cp);
        int vorher = k->bau.n;
        MERKE(k, &neu, kat_neu >= 0 ? kat_neu : kat, text, 0);
        if (!k->MERKE_OK || k->bau.n != vorher + 1) return false;      /* der alte Eintrag bleibt dann, wie er war */
        if (offen) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
        int bn = 0;   /* F-111: an Ort und Stelle - vorher je herausgelöstem Ordner eine neue Liste aller Einträge */
        for (int j = 0; j < k->bau.n; j++) if (j != i) k->bau.e[bn++] = k->bau.e[j];
        k->bau.n = bn;
        return true;
    }
    /* Codex-Prüfung 175: erst planen, dann ändern. Was darin schon für sich steht (Gesperrtes, eine PKG-Datei, ein Spiel-Abbild - jeder
     * Eintrag aus einem anderen Bereich, dessen Pfade ALLE in cp liegen), bleibt ein eigener Eintrag mit eigener Auswahl und Warnung und kommt NICHT in den neuen
     * Eintrag: steht cp dort als Ganzes, wird es aufgeteilt (pfad_ausgliedern), bis diese Pfade draußen sind. Geht das nicht (Verknüpfung),
     * bleibt alles, wie es ist. War ein Quell-Eintrag nicht ganz nach PKG-Dateien durchsuchbar (PkgOffen), gilt das auch für den neuen. */
    int n = k->bau.n;
    sliste *neu_pf = a_hole(ab, sizeof(sliste) * (size_t)(n > 0 ? n : 1));
    bool *quelle = a_hole(ab, sizeof(bool) * (size_t)(n > 0 ? n : 1));
    sliste raus = {0}, auf = {0}, separat = {0}; int kat = -1; bool ganz = false, offen = false;
    for (int i = 0; i < n; i++) {
        eintrag *f = k->bau.e[i]; quelle[i] = false; neu_pf[i] = (sliste){0};
        bool alle_innen = f->PfadeBasis.n > 0;
        for (int j = 0; j < f->PfadeBasis.n; j++) if (!txt_beginnt(f->PfadeBasis.e[j], cz)) alle_innen = false;
        /* für sich stehend: Gesperrtes, Kacheln, ShadowMount-Kacheln; darin liegend eine PKG-Datei oder etwas aus einem anderen Bereich
         * (Spiel-Abbild, Spielstände, Trophäen, Medien). Ein Rest unter Apps/Sonstiges darin (z. B. "ohne PKG-Dateien") wird mitgenommen. */
        if (f->Gesperrt || f->Kachel || f->Quelle[0] || (alle_innen && (f->PkgArt || (f->Kat != 5 && f->Kat != 6)))) {
            for (int j = 0; j < f->PfadeBasis.n; j++) if (txt_beginnt(f->PfadeBasis.e[j], cz)) sl_add(A, &separat, f->PfadeBasis.e[j]);
            continue;
        }
        bool kann = false;   /* F-111: nichts davon liegt in cp oder darüber - keine Listen dafür */
        for (int j = 0; j < f->PfadeBasis.n && !kann; j++) { const char *q = f->PfadeBasis.e[j]; size_t lq = strlen(q); kann = txt_beginnt(q, cz) || (!strncmp(cp, q, lq) && (!cp[lq] || cp[lq] == '/')); }
        if (!kann) continue;
        sliste pf = {0}, innen = {0};
        for (int j = 0; j < f->PfadeBasis.n; j++) { if (txt_beginnt(f->PfadeBasis.e[j], cz)) sl_add(A, &innen, f->PfadeBasis.e[j]); else sl_add(A, &pf, f->PfadeBasis.e[j]); }
        bool aus = !ganz && pfad_ausgliedern(k, &pf, cp, &auf, 0);
        if (!aus && innen.n == 0) continue;
        if (aus) ganz = true;
        sl_add_alle(A, &raus, &innen);
        if (kat < 0) kat = f->Kat;
        if (f->PkgOffen) offen = true;
        quelle[i] = true; neu_pf[i] = pf;
    }
    if (kat < 0) return false;
    sliste neu = {0};
    if (ganz) sl_add(A, &neu, cp);
    sl_add_alle(A, &neu, &raus);
    for (int s = 0; s < separat.n; s++) {   /* für sich Stehendes aus dem neuen Eintrag heraushalten */
        const char *q = separat.e[s]; bool drin = false;
        for (int j = 0; j < neu.n && !drin; j++) if (!strcmp(neu.e[j], q) || txt_beginnt(q, VERB(A, neu.e[j], "/"))) drin = true;
        if (drin && !pfad_ausgliedern(k, &neu, q, &auf, 0)) return false;   /* ließ sich nicht aufteilen: nichts ändern */
    }
    if (neu.n == 0) return false;
    int bn = 0;   /* F-111: an Ort und Stelle */
    for (int i = 0; i < n; i++) {
        eintrag *f = k->bau.e[i];
        if (!quelle[i]) { k->bau.e[bn++] = f; continue; }
        f->PfadeBasis = neu_pf[i]; f->Pfade = sl_kopie(A, &neu_pf[i]);
        if (neu_pf[i].n > 0) k->bau.e[bn++] = f;   /* sonst entfällt der Eintrag */
    }
    k->bau.n = bn;
    sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    MERKE(k, &neu, kat_neu >= 0 ? kat_neu : kat, text, 0);
    if (k->MERKE_OK && offen && k->bau.n > 0) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
    return k->MERKE_OK;
}
static bool herausloesen_kat(kern *k, const char *cp, const char *text, int kat_neu)
{
    const abfall m = abfall_an(); const bool ja = herausloesen_kat_a(k, m.a, cp, text, kat_neu); abfall_aus(m, A, NULL); return ja;   /* F-111 */
}
static void ablage_ausgliedern(kern *k)
{
    sliste dirs = s_namen(k->S, "/user/data", false);
    for (int d = 0; d < dirs.n; d++) {
        if (h_gleich(dirs.e[d], "homebrew")) continue;
        const char *lo = VERB(A, "/user/data/", dirs.e[d], "/payloads/local");
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, lo, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        for (int c = 0; l && c < l->n; c++) {
            const char *nm = l->e[c].name;
            if (!strcmp(nm, ".") || !strcmp(nm, "..") || nm[0] == '.') continue;
            if (!herausloesen(k, VERB(A, lo, "/", nm), VERB(A, dirs.e[d], "/payloads/local/", nm, T("  (von dir hochgeladen)", "  (uploaded by you)"))) || k->bau.n == 0) continue;
            /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 16:00: "pldmgr/payloads/local/wk_store" stand als Pfad mit zwei Buchstaben da): liegt in dem
             * hochgeladenen Ordner genau EINE Programmdatei, heißt die Zeile wie sie und zeigt ihr Bild (wie jede andere Programmdatei). Der
             * Text (Protokoll) behält den Pfad. */
            eintrag *hf = k->bau.e[k->bau.n - 1];
            const char *hp = VERB(A, lo, "/", nm);
            if (hf->PfadeBasis.n != 1 || strcmp(hf->PfadeBasis.e[0], hp) != 0) continue;
            if (!l->e[c].ist_ordner) { if (h_m(nm, "(?i)\\.(elf|bin)$")) { hf->HochName = a_kopie(A, nm); hf->BildDatei = hp; elf_bild_merken(k, hp, S_GR0(k->S, hp, &l->e[c])); } continue; }
            dliste *volatile hl = NULL;
            VERSUCHE { hl = s_liste(k->S, hp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); hl = NULL; } ENDE_VERSUCHE;
            const datei *prog = NULL; int np = 0;
            for (int q = 0; hl && q < hl->n; q++) if (!hl->e[q].ist_ordner && !hl->e[q].ist_link && h_m(hl->e[q].name, "(?i)\\.(elf|bin)$")) { prog = &hl->e[q]; np++; }
            if (np != 1) continue;
            hf->HochName = a_kopie(A, prog->name); hf->BildDatei = VERB(A, hp, "/", prog->name);
            elf_bild_merken(k, hf->BildDatei, S_GR0(k->S, hf->BildDatei, prog));
        }
    }
}
/* NEU 1.3 (Codex-Prüfung 525 (1)): die Dateien, die ps4mount je Spiel in seinem Datenordner führt (<Kennung>.src ...), gehören seit 1.3 zum
 * Eintrag des Spiels. Der Eintrag für den Ordner /user/data/ps4mount selbst (Einstellungen, Protokoll) darf sie darum nicht mehr enthalten -
 * sonst gingen sie mit dem Ordner weg, obwohl das Spiel nicht gewählt ist. Der Ordner wird in seinen Inhalt aufgeteilt, ohne diese Dateien;
 * bleibt nichts übrig, entfällt der Eintrag. Lässt er sich nicht aufteilen (Verknüpfung), bleibt alles, wie es war. */
static void ps4mount_ausgliedern(kern *k)
{
    const char *po = "/user/data/ps4mount";
    sliste ziele = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        for (int j = 0; j < f->PfadeBasis.n; j++) if (h_m(f->PfadeBasis.e[j], "^/user/data/ps4mount/[^/]+$")) sl_add(A, &ziele, f->PfadeBasis.e[j]);
    }
    if (!ziele.n) return;
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->PfadeBasis.n != 1 || strcmp(f->PfadeBasis.e[0], po) || f->Gesperrt || f->Kachel) continue;
        sliste pf = {0}, auf = {0}; sl_add(A, &pf, po);
        bool ok = true;
        for (int z = 0; z < ziele.n && ok; z++) if (!pfad_ausgliedern(k, &pf, ziele.e[z], &auf, 0)) ok = false;
        if (!ok) return;
        f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf);
        if (!f->ToolOrdner) f->ToolOrdner = po;   /* Name, Art und Block wie der Ordner selbst (wie beim Rest ohne PKG-Dateien) */
        sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
        if (pf.n == 0) {
            pliste bleibt = {0};
            for (int j = 0; j < k->bau.n; j++) if (j != i) pl_add(A, &bleibt, k->bau.e[j]);
            k->bau = bleibt;
        }
        return;
    }
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 06:44-06:59, PS5-Test: Fallout New Vegas und 3DMark aus Playden): Spiele, die Playden installiert hat
 * (Kacheln FAKE78xxx), laufen nur mit Playden - seine Windows-Umgebung liegt in /data/playden/kits, die des Spiels in /data/playden/games
 * (Quellcode leolobato/playden-ps5: docs/building.md, runtime/game_settings.h). Darum stehen sie im Block von Playden (kachel_bloecke):
 * Playden angehakt = alles weg; einzeln geht weiter. Welche Spieldateien und welcher Ordner mit Spielständen zu welcher Kachel gehören,
 * steht NUR in Playdens Liste /data/playden/runtime-state/installs.json ("installs": title_id, install_path, data_root - runtime/game_install.cpp
 * WriteRecord) - nie geraten. Die beiden Ordner werden aus den Einträgen von Playden gelöst (playden-games, playden, playden/games auf der
 * M.2) und gehören über besitzer_teil der Kachel des Spiels. Nur Pfade genau dort, wo Playden Spiele ablegt (eine Ebene unter dem
 * Spiele-Ordner); anderes in der Liste wird nicht beachtet. Ist die Liste nicht lesbar: alles wie bisher (Spieldateien bei Playden). */
#define PL_LISTE_MAX (4u << 20)
static sliste PL_PFAD, PL_ID;   /* je Suche (besitzer_teil): Ordner eines Playden-Spiels und seine Kennung FAKE78xxx, gleicher Index */
static sliste PL_TITEL;        /* je Suche: alle Kennungen FAKE78xxx in Playdens Liste (playden_starter_markieren) */
/* NEU 1.9 (da_Chris86 22.12.2026 19:10, .102: "Playmuth - ShadowMount-Kachel" stand im Block von Playden): FAKE78xxx ist nur der Bereich,
 * aus dem Playden Kennungen vergibt - andere Apps nehmen ihn auch (Playmuth: FAKE78002, contentId AZIMUTHPS5). Zu Playden gehört eine Kachel nur
 * mit Beleg: sie steht in Playdens Liste, oder ihr Ordner trägt Playdens Marken (.playden-title-owner bzw. native-title-build.json). */
static bool pl_kachel_beleg(kern *k, const char *id)
{
    if (h_hat(&PL_TITEL, id)) return true;
    volatile bool ja = false;
    VERSUCHE { ja = s_existiert(k->S, VERB(A, "/user/data/homebrew/", id, "/.playden-title-owner")) || s_existiert(k->S, VERB(A, "/user/data/homebrew/", id, "/native-title-build.json")); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = false; } ENDE_VERSUCHE;
    return ja;
}
static const char *pl_pfad(kern *k, const char *p, bool daten)
{
    (void)k;
    if (!p || strstr(p, "/../") || strstr(p, "/./")) return NULL;
    const char *q = !strncmp(p, "/data/", 6) ? VERB(A, "/user/data/", p + 6) : a_kopie(A, p);   /* Kopie: der Text gehört cJSON */
    if (daten) return h_m(q, "^/user/data/playden/games/[^/]+$") && !h_m(q, "/\\.{1,2}$") ? q : NULL;
    if (h_m(q, "^/user/data/playden-games/[^/]+$") || h_m(q, "^/mnt/(?:ext|usb)\\d+/playden/games/[^/]+$") || h_m(q, "^/mnt/(?:ext|usb)\\d+/playden-games/[^/]+$"))
        return h_m(q, "/\\.{1,2}$") ? NULL : q;
    /* NEU 2.1 (F-131, Test an der PS5 .24 am 2.1.2027): importierte Spiele, die Playden aus dem Importordner spielt ("Play from the drop folder" bzw. vom USB-Laufwerk oder der M.2) */
    if (h_m(q, "^/user/data/playden-import/[^/]+$") || h_m(q, "^/mnt/(?:ext|usb)\\d+/playden/import/[^/]+$")) return h_m(q, "/\\.{1,2}$") ? NULL : q;
    return NULL;
}
/* NEU 1.0.10: fehlt p nachweislich? Der Ordner darüber ließ sich lesen und p steht nicht darin (ein Lesefehler ist kein Beweis) */
static bool pl_fehlt_sicher(kern *k, const char *p)
{
    int sl = txt_letzter(p, '/');
    if (sl <= 0) return false;
    const char *el = a_kopie_n(A, p, (size_t)sl), *nm = p + sl + 1;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, el, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) return false;
    for (int j = 0; j < l->n; j++) if (h_gleich(l->e[j].name, nm)) return false;
    return true;
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 20:06): ist die Kachel x nachweislich ohne Dateien? Sonys Liste sagt "installiert, interne SSD, Sony führt
 * sie" (kern_appdb.c 'k'), und es fehlt nachweislich (Ordner darüber gelesen, Name nicht darin): App-Ordner, Kachel-Bilder, Kachel-Infos,
 * Update, Einhängeordner eines Tools (ShadowMount, ps4mount ...), ps4mounts Notiz zu ihr; auf M.2 bzw. erweitertem Speicher auch nicht
 * (sind sie angeschlossen, wird nachgesehen - sonst sagt app.db schon "nicht dort"). Kein PS4-Spiel aus ps4mounts Liste. */
static bool kachel_ohne_dateien(kern *k, const char *x)
{
    /* /user/app muss sich lesen lassen; die anderen Sony-Ordner dürfen ganz fehlen (dann gibt es dort sicher nichts) */
    const char *o[] = { "/user/app", "/user/appmeta", SYS_META, "/user/patch", "/system_ex/app", "/system_data/ps4mount/app", NULL };
    for (int i = 0; o[i]; i++) {
        if (pl_fehlt_sicher(k, VERB(A, o[i], "/", x))) continue;
        volatile bool da = true;
        VERSUCHE { da = i == 0 || s_existiert(k->S, o[i]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = true; } ENDE_VERSUCHE;
        if (da) return false;
    }
    for (int j = 0; j < k->PS4.n; j++) if (h_gleich(((const ps4_spiel *)k->PS4.e[j])->id, x)) return false;
    volatile bool p4 = true, m2 = true, ext = true, fehler = false;
    VERSUCHE { p4 = s_existiert(k->S, "/user/data/ps4mount"); m2 = s_existiert(k->S, M2 "/user/app"); ext = s_existiert(k->S, USB_ERW "/user/app"); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehler = true; } ENDE_VERSUCHE;
    if (fehler) return false;
    if (p4 && !pl_fehlt_sicher(k, VERB(A, "/user/data/ps4mount/", x, ".src"))) return false;
    if (m2 && !pl_fehlt_sicher(k, VERB(A, M2 "/user/app/", x))) return false;
    if (ext && !pl_fehlt_sicher(k, VERB(A, USB_ERW "/user/app/", x))) return false;
    return true;
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 20:06): Eintrag ohne Datei - was übrig ist, steht nur noch in einer Liste (Playdens Listen bzw. Sonys
 * Titel-Liste). Gelöscht wird keine Datei, nur der Eintrag auf dem dafür vorgesehenen sicheren Weg (kern_loeschen.c). */
static eintrag *merke_ohne_datei(kern *k, int kat, const char *text)
{
    eintrag *f = a_hole(A, sizeof *f);
    f->Kat = kat; f->Text = text; f->TextBasis = text; f->Quelle = ""; f->Ort = ORT_INTERN; f->HatGroesse = true;
    pl_add(A, &k->bau, f);
    k->MERKE_OK = true;
    return f;
}
static sliste PL_SPST;          /* je Suche: Ordner mit Spielständen aus Playden, die schon im Bereich Spielstände stehen */
static bool PL_LISTE_OK;       /* je Suche: Playdens Installationsliste war lesbar (Codex-Prüfung 165) */
static bool pl_ordner_da(kern *k, const char *p)
{
    volatile bool da = false;
    VERSUCHE { da = s_existiert(k->S, p) && echter_ordner(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
    return da;
}
/* NEU 1.1 (da_Chris86 16.11.2026 16:39 "sollte im Fall von 3DMark auch universal sein", 17:00 "korrekt mit Bild und konkreter Bezeichnung
 * und nicht als FAKE..."): Namen der Steam-Spiele aus Playdens Bibliothek /data/playden/user/library-<Konto>.cache (Quellcode library/cache.cpp:
 * "PDLIB", Fassung 1-7, Prüfsumme CRC-32 am Ende; je Spiel App-Nummer bzw. ab Fassung 5 Laden + Wert, Titel, Bild, Text, Entwickler, Merker).
 * Nur lesen; eine Datei, die nicht ganz stimmt, zählt gar nicht (wie bei Playden). Je Suche einmal gelesen. */
static mtab PL_BIB; static bool PL_BIB_GELESEN;
static uint32_t pl_crc(const unsigned char *d, size_t n)
{
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; i++) { c ^= d[i]; for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u))); }
    return ~c;
}
typedef struct { const unsigned char *d; size_t o, lim; bool ok; } pl_leser;
static uint64_t pl_zahl(pl_leser *r, unsigned n)
{
    if (!r->ok || r->o > r->lim || n > r->lim - r->o) { r->ok = false; return 0; }
    uint64_t v = 0; for (unsigned i = 0; i < n; i++) v |= (uint64_t)r->d[r->o++] << (i * 8);
    return v;
}
static const char *pl_text(pl_leser *r, size_t max, size_t *len)
{
    uint64_t n = pl_zahl(r, 4);
    if (!r->ok || n > max || n > r->lim - r->o) { r->ok = false; return NULL; }
    const char *t = (const char *)r->d + r->o; r->o += (size_t)n; *len = (size_t)n;
    return t;
}
static void pl_bib_datei(kern *k, const unsigned char *d, size_t n)
{
    if (n < 16 || memcmp(d, "PDLIB", 5) != 0 || d[5] != 0 || d[6] < 1 || d[6] > 7 || d[7] != 0) return;
    if (pl_crc(d, n - 4) != (uint32_t)(d[n - 4] | d[n - 3] << 8 | d[n - 2] << 16 | (uint32_t)d[n - 1] << 24)) return;
    unsigned sv = d[6]; size_t l = 0;
    pl_leser r = { d, 8, n - 4, true };
    pl_text(&r, 20, &l); pl_zahl(&r, 8);
    if (sv >= 3 && pl_zahl(&r, 1) > 1) return;
    uint64_t anz = pl_zahl(&r, 4);
    if (!r.ok || anz > 100000) return;
    sliste ids = {0}, titel = {0};
    for (uint64_t i = 0; i < anz && r.ok; i++) {
        const char *id = NULL;
        if (sv >= 5) {
            uint64_t laden = pl_zahl(&r, 1); size_t vl = 0; const char *v = pl_text(&r, 48, &vl);
            if (r.ok && laden == 1 && vl >= 1 && vl <= 10) { id = a_kopie_n(A, v, vl); if (!h_m(id, "^[1-9][0-9]{0,9}$")) id = NULL; }
        } else { uint64_t a = pl_zahl(&r, 4); if (r.ok && a) id = a_fmt(A, "%llu", (unsigned long long)a); }
        size_t tl = 0; const char *t = pl_text(&r, 4096, &tl);
        pl_text(&r, 8192, &l); pl_text(&r, 65536, &l); pl_text(&r, 4096, &l);
        if (sv >= 2) {
            uint64_t m = pl_zahl(&r, 1);
            if (m > (sv >= 7 ? 31u : sv >= 6 ? 15u : sv >= 4 ? 7u : 3u)) r.ok = false;
            for (unsigned b = 1; b <= 4; b <<= 1) if (m & b) pl_zahl(&r, 8);
        }
        if (!r.ok || !id || tl == 0) continue;
        const char *tt = a_kopie_n(A, t, tl);
        if (memchr(t, 0, tl) || net_laenge(tt) > 100 || h_steuerzeichen(tt)) continue;
        sl_add(A, &ids, id); sl_add(A, &titel, tt);
    }
    if (!r.ok || r.o != r.lim) return;
    for (int i = 0; i < ids.n; i++) if (!mt_hat(&PL_BIB, ids.e[i])) mt_setze(A, &PL_BIB, ids.e[i], (void *)titel.e[i]);
}
/* Name des Steam-Spiels mit der App-Nummer app (Playdens Schlüssel) oder NULL */
static const char *pl_bib_name(kern *k, const char *app)
{
    if (!PL_BIB_GELESEN) {
        PL_BIB_GELESEN = true; PL_BIB = mt_neu(false);
        const char *o = "/user/data/playden/user";
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        for (int i = 0; l && i < l->n; i++) {
            if (l->e[i].ist_ordner || l->e[i].ist_link || !h_m(l->e[i].name, "(?-i)^library-[1-9][0-9]{0,19}\\.cache$")) continue;
            const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
            VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, VERB(A, o, "/", l->e[i].name), PL_LISTE_MAX + 1, &dd, &nn); d = dd; n = nn; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (ok && d && n <= PL_LISTE_MAX) pl_bib_datei(k, (const unsigned char *)d, n);
        }
    }
    return app && app[0] ? mt_hole(&PL_BIB, app) : NULL;
}
/* NEU 1.1 (da_Chris86 16.11.2026 16:39): ein Spiel, das Playden installiert hat, aber ohne Kachel (z. B. 3DMark - Playden legt nicht für jedes
 * Spiel eine an): steht in Playdens Spieleliste /data/playden-games/.playden-games ("<App-Nummer> internal <Bytes>", install_service.cpp
 * kRegistry), sein Ordner /data/playden-games/<App-Nummer> hat Playdens Installationsnachweis (.playden-install.json, app_id = dieselbe
 * Nummer) und Playdens Bibliothek kennt den Namen - dann wird der Ordner aus "playden-games" gelöst und heißt wie das Spiel. Er bleibt im Block
 * von Playden (wie bisher), nur mit Namen. Fehlt eins davon: alles wie bisher. */
static void playden_ohne_kachel(kern *k)
{
    const char *o = "/user/data/playden-games";
    const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
    VERSUCHE { if (s_existiert(k->S, VERB(A, o, "/.playden-games"))) { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, VERB(A, o, "/.playden-games"), PL_LISTE_MAX + 1, &dd, &nn); d = dd; n = nn; } }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
    if (!ok || !d || n == 0 || n > PL_LISTE_MAX || memchr((const void *)d, 0, n)) return;
    const char *txt = a_kopie_n(A, (const char *)d, n);
    for (const char *z = txt; z && *z; ) {
        const char *e = strchr(z, '\n'); size_t zl = e ? (size_t)(e - z) : strlen(z);
        htreffer m = h_mt(A, a_kopie_n(A, z, zl), "(?-i)^([1-9][0-9]{0,9})\\tinternal(?:\\t|\\r?$)");
        z = e ? e + 1 : NULL;
        if (!m.ok) continue;
        const char *app = m.gr[1], *p = VERB(A, o, "/", app);
        if (h_hat(&PL_PFAD, p) || !pl_ordner_da(k, p)) continue;
        const char *name = pl_bib_name(k, app);
        if (!name) continue;
        const unsigned char *volatile rd = NULL; volatile size_t rn = 0; volatile bool rok = false;
        VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; rok = s_kopf(k->S, VERB(A, p, "/.playden-install.json"), 65537, &dd, &nn); rd = dd; rn = nn; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); rok = false; } ENDE_VERSUCHE;
        if (!rok || !rd || rn == 0 || rn > 65536 || memchr((const void *)rd, 0, rn)) continue;
        cJSON *j = cJSON_ParseWithOpts(a_kopie_n(A, (const char *)rd, rn), NULL, true);
        const cJSON *ai = j && cJSON_IsObject(j) ? cJSON_GetObjectItemCaseSensitive(j, "app_id") : NULL;
        bool gleich = cJSON_IsNumber(ai) && ai->valuedouble >= 1 && ai->valuedouble <= 4294967295.0 && !strcmp(a_fmt(A, "%.0f", ai->valuedouble), app);
        cJSON_Delete(j);
        if (!gleich) continue;
        herausloesen(k, p, VERB(A, name, T(" – Spieldateien (Playden, ohne Kachel)", " – game files (Playden, no tile)")));
    }
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 15:25, PS5-Test 3DMark 15:08): Spielstände von Spielen, die schon deinstalliert sind - Playden hebt sie als
 * /data/playden/games/<Spiel>.kept auf (runtime_host.cpp KeepBottle, Name in playden-kept.json), seine Sicherungen als <Spiel>.saves. Sie stehen
 * im Bereich Spielstände ("nicht mehr installiert"). Nur lesen; der Name aus playden-kept.json, sonst "Steam-Spiel <Nummer>". */
static void playden_aufgehoben(kern *k)
{
    const char *o = "/user/data/playden/games";
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int i = 0; l && i < l->n; i++) {
        const char *nm = l->e[i].name;
        if (!l->e[i].ist_ordner || l->e[i].ist_link) continue;
        htreffer m = h_mt(A, nm, "(?-i)^(steam-([0-9]{1,10})|local-[0-9a-f-]{8,40})(?:\\.(kept|saves))?$");   /* Codex-Prüfung 163 (9): auch ohne Endung */
        if (!m.ok) continue;
        const char *p = VERB(A, o, "/", nm);
        if (h_hat(&PL_SPST, p)) continue;
        const char *name = NULL;
        const char *endung = m.gr[3] ? m.gr[3] : "";
        /* Codex-Prüfung 165: ohne lesbare Liste weiß niemand, ob das Spiel noch installiert ist (und gerade läuft) - dann nur, was Playden
         * sicher aufgehoben hat (.kept); ein Ordner ohne Endung bzw. eine Sicherung (.saves) bleibt dann bei Playden */
        if (!PL_LISTE_OK && strcmp(endung, "kept") != 0) continue;
        if (!strcmp(endung, "kept")) {
            const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
            VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, VERB(A, p, "/playden-kept.json"), 4096, &dd, &nn); d = dd; n = nn; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (ok && d && n > 0 && n < 4096 && !memchr((const void *)d, 0, n)) {
                cJSON *j = cJSON_ParseWithOpts(a_kopie_n(A, (const char *)d, n), NULL, true);
                const cJSON *nj = j && cJSON_IsObject(j) ? cJSON_GetObjectItemCaseSensitive(j, "name") : NULL;
                if (cJSON_IsString(nj) && nj->valuestring && net_laenge(nj->valuestring) >= 1 && net_laenge(nj->valuestring) <= 100 && !h_steuerzeichen(nj->valuestring))
                    name = a_kopie(A, nj->valuestring);
                cJSON_Delete(j);
            }
        }
        if (!name && m.gr[2] && m.gr[2][0]) name = pl_bib_name(k, m.gr[2]);   /* NEU 1.1: Name aus Playdens Bibliothek */
        if (!name) name = m.gr[2] && m.gr[2][0] ? VERB(A, T("Steam-Spiel ", "Steam game "), m.gr[2]) : T("PC-Spiel", "PC game");
        const char *t = !strcmp(endung, "saves") ? T(" – Sicherung der Spielstände (Playden)", " – backup of the saves (Playden)")
                                                 : T(" – Spielstände und Einstellungen (Playden, Spiel nicht mehr installiert)", " – saves and settings (Playden, game no longer installed)");
        if (herausloesen_kat(k, p, VERB(A, name, t), 2)) { ((eintrag *)k->bau.e[k->bau.n - 1])->PlSpst = ""; sl_add(A, &PL_SPST, p); }
    }
}
static void playden_spiele_innen(kern *k);
/* Codex-Prüfung 164 (4): die aufgehobenen Spielstände auch, wenn Playdens Liste fehlt oder nicht lesbar ist */
/* NEU 1.0.10 (PS5-Test da_Chris86 12.11.2026 19:50): ob sich Playdens Listen auf dem Weg des Austragens lesen lassen, steht schon nach dem
 * Nachschauen im Protokoll (nur lesen, nur wenn Playden da ist und Spiele hat; Fassungen ohne Löschen kennen den Befehl nicht - dann still) */
static void playden_probe(kern *k)
{
    if (k->PL_SPIELE.n == 0 || k->simulation) return;
    antwort r = {0};
    VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_PROBE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 502; } ENDE_VERSUCHE;
    if ((r.code == 200 || r.code == 550) && r.text && strlen(r.text) > 4)
        kern_melde(k, VERB(A, T("Playden zum Austragen: ", "Playden for unregistering: "), r.text + 4));
}
static void playden_spiele(kern *k) { PL_BIB_GELESEN = false; playden_spiele_innen(k); playden_ohne_kachel(k); playden_aufgehoben(k); playden_probe(k); }   /* 1.1: playden_ohne_kachel */

/* NEU 1.3 (Wächter-Fund 18.11.2026; Quelle: quer3q/kraken-mount v0.3.0, DESIGN.md "Cache", src/cache.rs, src/main.rs auto_remove):
 * Kraken Mount startet Spiele ohne Installation direkt aus einer PKG-Datei oder einem Spielordner in seinen Suchordnern (dieselben wie
 * ShadowMountPlus) und legt je Spiel einen Zwischenspeicher /data/krakenmount/caches/<Kennung> an. Dessen Stempel .done nennt die
 * Spieldatei ("source", "kind" pkg/folder). Daraus - nur was Kraken Mount selbst so aufgeschrieben hat, nie geraten:
 *  - die Spieldatei bzw. der Spielordner ist das Spiel, kein Rest einer Installation (KrakenId, kraken_markieren) und gehört über
 *    besitzer_teil zur Kachel mit dieser Kennung;
 *  - der Zwischenspeicher steht im Eintrag der Kachel und geht nur mit ihr: gelöscht wird er nach Sonys Deinstallation, die vorher die
 *    Einbindung /system_ex/app/<Kennung> löst (Kraken: "The dir itself is never deleted: /system_ex/app/<TID> is a nullfs of it");
 *  - gibt es weder Kachel noch Einbindung, ist er ein Rest (Kraken Mount legt ihn neu an, wenn das Spiel wieder auftaucht);
 *  - sonst (Kachel nicht eindeutig) bleibt er, wo er war: in den Daten von Kraken Mount.
 * NEU 1.3 (Rückmeldung #70, Freigabe da_Chris86 20.11.2026 17:47): derselbe Aufbau ist allgemein erkannt, nicht nur unter krakenmount -
 * TITAN CORE (devchmod/TITAN-CORE src/cache.rs: CACHES "/data/titan-core/caches", DONE ".done" mit "kind" pkg/folder und "source")
 * bündelt Kraken Mount und schreibt genau diesen Stempel. Ein Ordner /user/data/<Programm>/caches gilt als Kraken-Aufbau, wenn darin
 * mindestens ein Zwischenspeicher <Kennung> einen gültigen Stempel hat. Der Zwischenspeicher steht weiter im Eintrag der Kachel (die Kachel
 * läuft per nullfs aus ihm - allein gelöscht startet das Spiel nicht mehr, TITAN CORE: "launch fails with 0x80940033"), die Zeile der
 * Kachel nennt ihn aber sichtbar ("– mit Zwischenspeicher von TITAN CORE"). */
static sliste KR_PFAD, KR_ID, KR_WER;   /* je Suche (besitzer_teil): Spieldatei/Spielordner eines Kraken-Spiels, seine Kennung, das Programm */
static const char *kr_wer(const char *ordner)   /* Anzeigename des Programms zum Datenordner */
{
    if (h_gleich(ordner, "krakenmount")) return "Kraken Mount";
    if (h_gleich(ordner, "titan-core")) return "TITAN CORE";
    return ordner;
}
/* NEU 2.1 (F-127, .44 2.1.2027): zu jedem ganz normal installierten Spiel legt Kraken Mount auch so einen Ordner an (Stempel "kind": "installed", ein paar Hundert Byte).
 * Das Spiel braucht ihn nicht, es ist eine Notiz von Kraken Mount (*inst) */
static const char *kr_quelle(kern *k, const char *cp, bool *inst)
{
    *inst = false;
    const char *volatile txt = NULL;
    VERSUCHE { txt = s_existiert(k->S, VERB(A, cp, "/.done")) ? s_text(k->S, VERB(A, cp, "/.done")) : NULL; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); txt = NULL; } ENDE_VERSUCHE;
    if (!txt || !txt[0] || strlen(txt) > 65536) return NULL;
    cJSON *j = cJSON_Parse(txt);
    cJSON *s = j ? cJSON_GetObjectItemCaseSensitive(j, "source") : NULL, *kd = j ? cJSON_GetObjectItemCaseSensitive(j, "kind") : NULL;
    const char *q = NULL;
    *inst = cJSON_IsString(s) && s->valuestring && s->valuestring[0] == '/' && cJSON_IsString(kd) && kd->valuestring && !strcmp(kd->valuestring, "installed");
    if (cJSON_IsString(s) && s->valuestring && s->valuestring[0] == '/' && cJSON_IsString(kd) && kd->valuestring
        && (!strcmp(kd->valuestring, "pkg") || !strcmp(kd->valuestring, "folder"))) {
        q = !strncmp(s->valuestring, "/data/", 6) ? VERB(A, "/user", s->valuestring) : a_kopie(A, s->valuestring);   /* Kopie: der Text gehört cJSON */
        size_t l = strlen(q); while (l > 1 && q[l - 1] == '/') l--;
        q = a_kopie_n(A, q, l);
        if (h_steuerzeichen(q) || h_m(q, "//|(^|/)\\.\\.?(/|$)")) q = NULL;
    }
    if (j) cJSON_Delete(j);
    return q;
}
static bool kr_eingebunden(kern *k, const char *x)   /* liegt in /system_ex/app/<Kennung> etwas (Einbindung) - oder nicht feststellbar? */
{
    dliste *volatile l = NULL; volatile bool fehler = false;
    VERSUCHE { l = s_existiert(k->S, VERB(A, "/system_ex/app/", x)) ? s_liste(k->S, VERB(A, "/system_ex/app/", x), false) : NULL; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehler = true; } ENDE_VERSUCHE;
    return fehler || (l && l->n > 0);
}
static void kraken_cache_ordner(kern *k, const char *wurzel, const char *wer, const char *daten);
static void kraken_spiele(kern *k)
{
    KR_PFAD = (sliste){0}; KR_ID = (sliste){0}; KR_WER = (sliste){0};
    dliste *volatile top = NULL;
    VERSUCHE { top = s_liste(k->S, "/user/data", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); top = NULL; } ENDE_VERSUCHE;
    for (int i = 0; top && i < top->n; i++) {
        const char *x = top->e[i].name;
        if (!top->e[i].ist_ordner || top->e[i].ist_link || !strcmp(x, ".") || !strcmp(x, "..") || h_gleich(x, "homebrew") || h_m(x, "(?-i)^[A-Z]{4}\\d{5}")) continue;
        const char *d = VERB(A, "/user/data/", x), *w = VERB(A, d, "/caches");
        volatile bool da = false;
        VERSUCHE { da = s_existiert(k->S, w); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
        if (da) kraken_cache_ordner(k, w, kr_wer(x), d);
    }
}
/* ein Ordner <daten>/caches: nur wenn mindestens ein Zwischenspeicher darin den Kraken-Stempel hat (sonst ist es kein Kraken-Aufbau) */
static void kraken_cache_ordner(kern *k, const char *wurzel, const char *wer, const char *daten)
{
    bool geteilt = false;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, wurzel, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) return;
    const char **q = a_hole(A, sizeof(char *) * (size_t)(l->n > 0 ? l->n : 1)); bool *inst = a_hole(A, sizeof(bool) * (size_t)(l->n > 0 ? l->n : 1));
    bool kraken = false;
    for (int i = 0; i < l->n; i++) {
        q[i] = NULL; inst[i] = false;
        const char *x = l->e[i].name;
        if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_m(x, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
        q[i] = kr_quelle(k, VERB(A, wurzel, "/", x), &inst[i]);
        if (q[i] || inst[i]) kraken = true;
    }
    if (!kraken) return;   /* kein einziger gültiger Stempel: fremder Ordner "caches", nichts ändern */
    for (int i = 0; i < l->n; i++) {
        const char *x = l->e[i].name;
        if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_m(x, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
        const char *cp = VERB(A, wurzel, "/", x);
        if (q[i]) { sl_add(A, &KR_PFAD, q[i]); sl_add(A, &KR_ID, x); sl_add(A, &KR_WER, wer); }
        /* die Kachel dieses Spiels: genau ein Spiel-Eintrag mit dieser Kennung im internen App-Ordner, kein ShadowMount, nicht gesperrt */
        eintrag *kf = NULL, *ki = NULL; int nk = 0;
        for (int b = 0; b < k->bau.n; b++) {
            eintrag *g = k->bau.e[b];
            if (!g->KachelId || strcmp(g->KachelId, x) != 0 || (g->Teil && strcmp(g->Teil, "Spiel") != 0)) continue;   /* Update/Zusatzinhalt gehören zum Spiel */
            nk++;
            if (!g->Gesperrt && !(g->Quelle && g->Quelle[0]) && g->Teil && !strcmp(g->Teil, "Spiel")) ki = g;
            if (!g->Gesperrt && !(g->Quelle && g->Quelle[0]) && g->Teil && !strcmp(g->Teil, "Spiel") && g->KachelOrdner && !strcmp(g->KachelOrdner, VERB(A, "/user/app/", x))) kf = g;
        }
        /* NEU 2.1 (F-127): die Notiz bleibt bei ihrem Programm - sonst blieb sie beim Löschen von Kraken Mount am Spiel hängen und ging nur noch mit ihm weg. Mit
         * dem Spiel geht sie weiter mit (kern_loeschen.c kraken_notizen_mit) */
        if (inst[i] && nk == 1 && ki) { sl_add(A, &ki->KrakenNotiz, cp); continue; }
        if (nk != (kf ? 1 : 0)) continue;   /* mehrere oder eine andere Art Kachel: bleibt bei seinem Programm */
        if (!kf) {
            volatile bool app = true;
            VERSUCHE { app = s_existiert(k->S, VERB(A, "/user/app/", x)); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); app = true; } ENDE_VERSUCHE;
            if (app || kr_eingebunden(k, x)) continue;
            const char *ti = app_titel(k, x);
            if (herausloesen_kat(k, cp, VERB(A, T("Reste: Zwischenspeicher von ", "Leftovers: cache of "), wer, T(" für ", " for "), ti[0] ? VERB(A, ti, " (", x, ")") : x,
                                         T(" - Spiel nicht mehr da", " - game no longer there")), 5)) geteilt = true;
            continue;
        }
        int vor = k->bau.n;
        if (!herausloesen(k, cp, "kraken")) continue;
        geteilt = true;
        if (k->bau.n < 1 || k->bau.n > vor + 1) continue;
        eintrag *neu = k->bau.e[k->bau.n - 1];
        bool nur_cache = neu->PfadeBasis.n > 0;
        for (int j = 0; j < neu->PfadeBasis.n; j++) if (strcmp(neu->PfadeBasis.e[j], cp) != 0 && !txt_beginnt(neu->PfadeBasis.e[j], VERB(A, cp, "/"))) nur_cache = false;
        if (!nur_cache) continue;   /* (kann nicht vorkommen) dann bleibt der neue Eintrag für sich */
        for (int j = 0; j < neu->PfadeBasis.n; j++) { sl_add(A, &kf->PfadeBasis, neu->PfadeBasis.e[j]); sl_add(A, &kf->Pfade, neu->PfadeBasis.e[j]); }
        k->bau.n--;   /* der Zwischenspeicher steht jetzt im Eintrag der Kachel - und sichtbar in ihrer Zeile */
        const char *zus = VERB(A, T(" – mit Zwischenspeicher von ", " – with cache of "), wer);
        kf->TextBasis = VERB(A, kf->TextBasis, zus); kf->Text = VERB(A, kf->Text, zus);
    }
    /* was vom Datenordner übrig ist, steht weiter für den Ordner selbst ("<Programm> – Einstellungen") */
    if (geteilt) {
        const char *rx = VERB(A, "(?-i)^", h_escape(A, wurzel), "/[A-Z]{4}\\d{5}$"), *dz = VERB(A, daten, "/");
        for (int b = 0; b < k->bau.n; b++) {
            eintrag *g = k->bau.e[b]; bool alle = g->PfadeBasis.n > 0;
            if (g->ToolOrdner || g->Kachel || g->Gesperrt || (g->PfadeBasis.n == 1 && h_m(g->PfadeBasis.e[0], rx))) continue;   /* der Rest-Eintrag eines Zwischenspeichers */
            for (int j = 0; j < g->PfadeBasis.n && alle; j++) if (!txt_beginnt(g->PfadeBasis.e[j], dz)) alle = false;
            if (alle) g->ToolOrdner = daten;
        }
    }
}
/* NEU 1.3: die Spieldatei bzw. der Spielordner eines Kraken-Spiels (ein Eintrag, genau dieser Pfad) - nach dem Zusammenfassen der PKG-Dateien */
static void kraken_markieren(kern *k)
{
    for (int i = 0; i < KR_PFAD.n; i++)
        for (int b = 0; b < k->bau.n; b++) {
            eintrag *g = k->bau.e[b];
            if (g->Kachel || g->Gesperrt || g->SmDatei || (g->Quelle && g->Quelle[0]) || g->PfadeBasis.n != 1 || strcmp(g->PfadeBasis.e[0], KR_PFAD.e[i]) != 0) continue;
            g->KrakenId = KR_ID.e[i]; g->KrakenWer = KR_WER.e[i];
            const char *t = app_titel(k, KR_ID.e[i]);
            g->KrakenName = t && t[0] ? t : NULL;
        }
}
/* NEU 1.3 (PS5-Test da_Chris86 19.11.2026: /data/ps5-react/PPSA99471 mit logs/jobeeslair.log stand als "ps5-react – Einstellungen" unter Apps,
 * obwohl der Unterordner genau wie die Kachel von Jobee'sLair heißt): manche Apps legen ihre Daten im Ordner ihres Baukastens unter ihrer
 * Kennung ab (ps5-react: /data/ps5-react/<Kennung>). Für jeden Ordner /user/data/<X> (kein bekanntes Tool - die haben eigene Regeln -, keine
 * Kennung selbst, nicht homebrew): jeder echte Unterordner, der GENAU wie die Kennung einer Kachel heißt (genau eine Kachel, nicht gesperrt),
 * wird herausgelöst und gehört dieser Kachel (besitzer_teil). Was sonst im Ordner liegt, bleibt der Ordner selbst; bleibt nichts, entfällt er
 * (leer nach dem Löschen mit weg, AUFGEKLAPPT). Eine Kennung ohne Kachel: nichts geändert (nicht raten). Nur lesen, Verknüpfungen nie. */
static bool tool_bekannt(kern *k, const char *ordner);   /* weiter unten */
static bool rez_gemeinsam(const char *n);                /* NEU 1.8 (R2): weiter unten */
static sliste KO_PFAD, KO_ID;   /* je Suche (besitzer_teil): herausgelöster Unterordner und seine Kennung, gleicher Index */
/* NEU 1.3 (da_Chris86 21.11.2026: ps5-react stand nach dem Löschen der Kachel von Jobee'sLair nur als "ps5-react" da): Ordner, in dem
 * GENAU EINE Kennung ohne Kachel liegt - nur zur Anzeige (Name der App dahinter), zugeordnet wird weiter nichts (nicht raten) */
static sliste KO_OHNE_ORDNER, KO_OHNE_ID;
static void kennung_unterordner(kern *k)
{
    KO_PFAD = (sliste){0}; KO_ID = (sliste){0}; KO_OHNE_ORDNER = (sliste){0}; KO_OHNE_ID = (sliste){0};
    if (getenv("TEST_OHNE_KENNUNG_UNTERORDNER")) return;   /* nur Test (lauf_zuordnung.sh Lauf 9): prüft, dass die Schlussprüfung (kennung_schluss) greift */
    dliste *volatile top = NULL;
    VERSUCHE { top = s_liste(k->S, "/user/data", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); top = NULL; } ENDE_VERSUCHE;
    for (int i = 0; top && i < top->n; i++) {
        const char *x = top->e[i].name;
        if (!top->e[i].ist_ordner || top->e[i].ist_link || !strcmp(x, ".") || !strcmp(x, "..") || h_gleich(x, "homebrew") || h_m(x, "(?-i)^[A-Z]{4}\\d{5}")) continue;
        if (tool_bekannt(k, x) || kern_bekannte_app(x, NULL, NULL)) continue;
        const char *o = VERB(A, "/user/data/", x);
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        int ohne_n = 0; const char *ohne_id = NULL;   /* PS5-Test 21.11.2026 13:51: auch mehrere (ps5-react mit Jobee'sLair UND BlackBox) */
        for (int j = 0; l && j < l->n; j++) {
            const char *id = l->e[j].name;
            if (!l->e[j].ist_ordner || l->e[j].ist_link || !h_m(id, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
            eintrag *kf = NULL; int nk = 0;
            for (int b = 0; b < k->bau.n; b++) {
                eintrag *g = k->bau.e[b];
                if (g->KachelId && !strcmp(g->KachelId, id) && !g->SmDatei && (!g->Teil || !strcmp(g->Teil, "Spiel"))) { nk++; kf = g; }
            }
            if (nk == 0) { ohne_n++; ohne_id = ohne_id ? VERB(A, ohne_id, ",", id) : a_kopie(A, id); }   /* NEU 1.3: Kennung ohne Kachel - nur für die Anzeige gemerkt */
            if (nk != 1 || kf->Gesperrt) continue;
            const char *cp = VERB(A, o, "/", id), *t = app_titel(k, id);
            if (herausloesen(k, cp, VERB(A, t && t[0] ? t : id, T(" – Daten", " – data")))) { sl_add(A, &KO_PFAD, cp); sl_add(A, &KO_ID, id); }
        }
        if (ohne_n >= 1 && ohne_n <= 4) { sl_add(A, &KO_OHNE_ORDNER, o); sl_add(A, &KO_OHNE_ID, ohne_id); }
    }
}
static void playden_spiele_innen(kern *k)
{
    PL_PFAD = (sliste){0}; PL_ID = (sliste){0}; PL_TITEL = (sliste){0}; PL_SPST = (sliste){0}; PL_LISTE_OK = false;
    k->PL_SPIELE = (sliste){0}; k->PL_SCHLUESSEL = (sliste){0}; k->PL_ORDNER = (sliste){0}; k->PL_DATEN = (sliste){0}; k->PL_BEHALTEN = 0; k->NOCHMAL_BEHALTEN = 0; k->PS5TR_PAKET_BLEIBT = false;   /* Prüfung 714 P3-1 */
    const char *j = "/user/data/playden/runtime-state/installs.json";
    const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
    VERSUCHE { if (s_existiert(k->S, j)) { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, j, PL_LISTE_MAX + 1, &dd, &nn); d = dd; n = nn; } }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
    if (!ok || !d || n == 0 || n > PL_LISTE_MAX || memchr((const void *)d, 0, n)) return;
    cJSON *o = cJSON_ParseWithOpts(a_kopie_n(A, (const char *)d, n), NULL, true);
    if (!o) return;
    const cJSON *in = cJSON_IsObject(o) ? cJSON_GetObjectItemCaseSensitive(o, "installs") : NULL;
    PL_LISTE_OK = cJSON_IsArray(in);
    /* erst alles lesen: ein Ordner, den die Liste mehr als einem Spiel zuordnet, bleibt bei Playden (Codex-Prüfung 160 (1) - sonst nähme
     * das Löschen eines Spiels die Daten des anderen mit); nur Spiele, deren Kachel da ist (Codex-Prüfung 160 (4) - sonst stünden ihre
     * Ordner weder bei Playden noch bei einem Spiel) */
    sliste ids = {0}, pf = {0}, art = {0};   /* je Ordner: Kennung, Pfad, "s" Spieldateien / "d" Spielstände */
    sliste sid = {0}, ssl = {0};              /* NEU 1.0.10 (12.11.2026 15:12): je Spiel Kennung und Playdens Schlüssel (Steam-App-Nummer) */
    sliste sip = {0}, sru = {0}, sdr = {0};   /* NEU 1.0.10 (20:06): je Spiel Installationsordner ("" = keiner), "1" = Playden arbeitet nicht daran, Spielstände */
    const cJSON *e, *liste = cJSON_IsArray(in) ? in : NULL;
    cJSON_ArrayForEach(e, liste) {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(e, "title_id"), *ip = cJSON_GetObjectItemCaseSensitive(e, "install_path"),
                    *dr = cJSON_GetObjectItemCaseSensitive(e, "data_root");
        if (!cJSON_IsString(t) || !t->valuestring || !r_m(t->valuestring, "^FAKE78[0-9]{3}$")) continue;
        const char *id = a_kopie(A, t->valuestring);
        if (!h_hat(&PL_TITEL, id)) sl_add(A, &PL_TITEL, id);
        {   /* Playdens Schlüssel in seiner Spieleliste (.playden-games): bei Steam-Spielen die App-Nummer, sonst "<Laden>-<Nummer>" */
            const char *sch = zugriff_playden_schluessel(A, e); if (!sch) sch = "";   /* NEU 2.1 (F-131): auch GOG, Epic, EA und importierte */
            const char *pi0 = cJSON_IsString(ip) ? pl_pfad(k, ip->valuestring, false) : NULL, *pd0 = cJSON_IsString(dr) ? pl_pfad(k, dr->valuestring, true) : NULL;
            const cJSON *zs = cJSON_GetObjectItemCaseSensitive(e, "state"), *jr = cJSON_GetObjectItemCaseSensitive(e, "journal");
            const char *z = cJSON_IsString(zs) && zs->valuestring ? zs->valuestring : "";
            bool ruhig = cJSON_IsNull(jr) && (!strcmp(z, "ready") || !strcmp(z, "failed") || !strcmp(z, "unavailable") || !strcmp(z, "downloaded"));   /* wie zugriff_datei.c */
            int vor = -1; for (int q = 0; q < sid.n; q++) if (!strcmp(sid.e[q], id)) vor = q;
            if (vor < 0) { sl_add(A, &sid, id); sl_add(A, &ssl, sch); sl_add(A, &sip, pi0 ? pi0 : ""); sl_add(A, &sru, ruhig ? "1" : ""); sl_add(A, &sdr, pd0 ? pd0 : ""); }
            else ssl.e[vor] = "";   /* dieselbe Kennung zweimal in der Liste: nie austragen */
        }
        const char *pi = cJSON_IsString(ip) ? pl_pfad(k, ip->valuestring, false) : NULL, *pd = cJSON_IsString(dr) ? pl_pfad(k, dr->valuestring, true) : NULL;
        if (pi) { sl_add(A, &ids, id); sl_add(A, &pf, pi); sl_add(A, &art, "s"); }
        if (pd) { sl_add(A, &ids, id); sl_add(A, &pf, pd); sl_add(A, &art, "d"); }
    }
    cJSON_Delete(o);
    for (int i = 0; i < pf.n; i++) {
        bool zwei = false;
        for (int j = 0; j < pf.n && !zwei; j++) if (j != i && !strcmp(pf.e[j], pf.e[i]) && strcmp(ids.e[j], ids.e[i]) != 0) zwei = true;
        if (zwei || h_hat(&PL_PFAD, pf.e[i])) continue;
        const char *id = ids.e[i];
        volatile bool da = false;
        VERSUCHE { da = s_existiert(k->S, VERB(A, "/user/app/", id)); }   /* Codex-Prüfung 161 (2): nur mit App-Ordner - nur appmeta wird kein Kopf */
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
        if (!da || !echter_ordner(k, pf.e[i])) continue;
        int na = 3; const char *nb = name_belegt(k, id, &na), *name = (na <= 2 && nb && nb[0]) ? nb : NULL;
        if (!name) { const char *sch = NULL; for (int q = 0; q < sid.n; q++) if (!strcmp(sid.e[q], id)) sch = ssl.e[q]; name = pl_bib_name(k, sch); }   /* NEU 1.1 */
        if (!name) name = id;
        if (art.e[i][0] == 's') {
            sl_add(A, &PL_PFAD, pf.e[i]); sl_add(A, &PL_ID, id);
            if (herausloesen(k, pf.e[i], VERB(A, name, T(" – Spieldateien (Playden)", " – game files (Playden)")))) {
                eintrag *pe = k->bau.e[k->bau.n - 1]; pe->PlSpiel = id;
                for (int q = 0; q < sid.n; q++) if (!strcmp(sid.e[q], id) && !strncmp(ssl.e[q], "local-", 6)) pe->PlImport = true;   /* NEU 2.1 (F-135) */
            }
            if (!h_hat(&k->PL_SPIELE, id)) {
                const char *sch = ""; for (int q = 0; q < sid.n; q++) if (!strcmp(sid.e[q], id)) sch = ssl.e[q];
                const char *dd = ""; for (int q = 0; q < sid.n; q++) if (!strcmp(sid.e[q], id)) dd = sdr.e[q];
                sl_add(A, &k->PL_SPIELE, id); sl_add(A, &k->PL_SCHLUESSEL, sch); sl_add(A, &k->PL_ORDNER, pf.e[i]); sl_add(A, &k->PL_DATEN, dd);
            }
            continue;
        }
        /* NEU 1.0.10 (da_Chris86 12.11.2026 15:25: "sollten die playden savegames nicht auch unter savegames angezeigt werden wie bei ps4 oder ps5
         * spielen"): die Spielstände (Playdens "bottle" mit der Windows-Umgebung des Spiels) stehen im Bereich Spielstände, nicht im Block - sie
         * bleiben, wenn nur das Spiel gelöscht wird (wie Playdens eigenes "Uninstall", das sie als <Ordner>.kept aufhebt) */
        sl_add(A, &PL_SPST, pf.e[i]);
        if (herausloesen_kat(k, pf.e[i], VERB(A, name, T(" – Spielstände und Einstellungen (Playden)", " – saves and settings (Playden)")), 2))
            ((eintrag *)k->bau.e[k->bau.n - 1])->PlSpst = id;
        const char *sv = VERB(A, pf.e[i], ".saves");   /* Playdens Sicherung der Spielstände dieses Spiels (runtime_host.cpp SaveBackupRoot) */
        if (pl_ordner_da(k, sv) && herausloesen_kat(k, sv, VERB(A, name, T(" – Sicherung der Spielstände (Playden)", " – backup of the saves (Playden)")), 2)) {
            ((eintrag *)k->bau.e[k->bau.n - 1])->PlSpst = id; sl_add(A, &PL_SPST, sv);
        }
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, PS5-Test 19:49: Fallout war samt Kachel gelöscht, Playden zeigte es weiter an): ein Spiel, das
     * nur noch in Playdens Listen steht - seine Kachel (/user/app/<Kennung>) und sein Installationsordner fehlen nachweislich (der Ordner darüber
     * ließ sich lesen und der Name steht nicht darin, der Speicher ist also da). Angeboten wird nur das Austragen aus Playdens Listen, wie
     * Playdens eigenes "Uninstall" (kern_loeschen.c playden_austragen) - keine Datei. Nicht, wenn Playden gerade daran arbeitet, die Kennung
     * doppelt vorkommt oder der Laden unbekannt ist (das kann nur Playden selbst). Für jedes Spiel gleich, ohne Namenslisten. */
    for (int q = 0; q < sid.n; q++) {
        const char *id = sid.e[q];
        if (h_hat(&k->PL_SPIELE, id) || !ssl.e[q][0] || !sru.e[q][0] || !sip.e[q][0]) continue;
        if (!pl_fehlt_sicher(k, VERB(A, "/user/app/", id)) || !pl_fehlt_sicher(k, sip.e[q])) continue;
        int na = 3; const char *nb = name_belegt(k, id, &na);
        const char *name = (na <= 2 && nb && nb[0]) ? nb : strchr(ssl.e[q], '-') ? ssl.e[q] : VERB(A, T("Steam-Spiel ", "Steam game "), ssl.e[q]);
        eintrag *f = merke_ohne_datei(k, 6, VERB(A, T("Nur noch in Playdens Liste: ", "Only left in Playden's list: "), name, " (", id, ")",
                                                 T(" – Spiel und Kachel sind schon weg, Playden zeigt es noch an", " – game and tile are already gone, Playden still shows it")));
        f->PlNurListe = id;
        sl_add(A, &k->PL_SPIELE, id); sl_add(A, &k->PL_SCHLUESSEL, ssl.e[q]); sl_add(A, &k->PL_ORDNER, sip.e[q]); sl_add(A, &k->PL_DATEN, sdr.e[q]);
    }
}
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026 22:24, "die backports müssen sitzen je nach spiel"): /data/homebrew/backports stand als EIN Eintrag
 * "homebrew/backports" unter Sonstiges ("neu herunterladen"). Darin liegt je Spiel ein Ordner mit seiner Kennung - bei GTA VI (PPSA38500) eine
 * eigene eboot.bin samt fakelib, mit der das Spiel auf dieser Firmware startet. Allein gelöscht startet das Spiel womöglich nicht mehr.
 * Darum: je Backport ein eigener Eintrag "Backport: <Kennung> (<Name>)" im Block seines Spiels (besitzer_teil); alles andere darin bleibt
 * EIN Eintrag. Gibt es keinen Backport-Ordner: wie bisher (false).
 * 07.12.2026 (da_Chris86: "t" ist sein eigener Parkplatz, damit ShadowMount die Sachen nicht anfasst): Backport ist genau, was ShadowMount+
 * als Backport anwendet (Quellcode drakmor/ShadowMountPlus, src/sm_scan.c resolve_backport_path_for_scan_root und backport_name_matches_title):
 * ein Ordner DIREKT in <Suchordner>/backports, dessen Name mit der Kennung beginnt ("PPSA12345" oder "PPSA12345 Spielname"). Ordner tiefer
 * (z. B. t/PPSA12345) wendet ShadowMount nie an - sie sind kein Backport und stehen im Rest. */
/* NEU 1.6 (Blindprüfung 622): ShadowMount+ wendet Backports aus <jedem Suchordner>/backports an (sm_scan.c resolve_backport_path_for_title,
 * Suchordner aus include/sm_paths.h wie SM_ORTE): <Laufwerk>/homebrew, <Laufwerk>/etaHEN/games und die Wurzel von USB-Laufwerk und M.2.
 * Eigene Suchordner aus der config.ini von ShadowMount sind hier nicht dabei. */
/* Prüfung 626: Ordnernamen ohne Rücksicht auf Groß-/Kleinschreibung (wie der Haken in merke_ordner, h_m/h_gleich) - sonst wurde z. B.
 * /mnt/ext1/Backports/<Kennung> als Backport angelegt, aber nicht gesperrt */
#define BP_ORT "(?i:(?:/user/data/(?:homebrew|etaHEN/games)|/mnt/(?:usb|ext)\\d+(?:/homebrew|/etaHEN/games)?)/backports)"
static int merke_backports_ebene(kern *k, const char *o, int kat, sliste *rest)
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) return -1;
    int n = 0;
    for (int i = 0; i < l->n; i++) {
        const datei *d = &l->e[i];
        if (!strcmp(d->name, ".") || !strcmp(d->name, "..")) continue;
        const char *q = VERB(A, o, "/", d->name);
        if (d->ist_ordner && !d->ist_link && h_m(d->name, "(?i)^[A-Z]{4}\\d{5}(?!\\d)")) {   /* Prüfung 627: Kennung auch klein (exFAT) */
            /* Codex 616 (P1): nicht mehr "geht mit dem Spiel" (MitApp) - bei einem ShadowMount-Spiel geht die Kachel, das Spiel bleibt und
             * bräuchte den Backport weiter. Ist das Spiel da, bleibt der Backport gesperrt (backports_sperren); ohne Spiel ist er ein Rest. */
            sliste pf = L1(A, q);
            const char *id = a_gross(A, a_kopie_n(A, d->name, 9));
            MERKE(k, &pf, kat, strlen(d->name) > 9 ? VERB(A, "Backport: ", mit_name(k, id), " – ", d->name) : VERB(A, "Backport: ", mit_name(k, id)), 0);
            n++;
        }
        else sl_add(A, rest, q);
    }
    return n;
}
/* Codex 616 (P1/P2): jeder Eintrag, der genau ein Backport-Ordner ist (<Suchordner>/backports/<Kennung...>) - auch über den gewöhnlichen
 * Weg entstanden (eine ShadowMount-Spielquelle im Ordner backports) -, ist gesperrt, solange das Spiel dazu installiert ist: ohne ihn startet
 * es womöglich nicht mehr. Er steht im Block des Spiels (besitzer_teil). Ist das Spiel weg, ist er ein gewöhnlicher Rest. */
/* NEU 1.6 (Blindprüfung 617, Prüfung 626): Kennungen der Spiele, die ShadowMount+ wieder einbindet - Spiel-Abbilder und entpackte Spiele
 * DIREKT in einem seiner Suchordner (Suchtiefe 1 wie dort, sm_orte_alle). Eine abgelegte Kopie anderswo zählt nicht. Kennung aus dem
 * Namen, sonst aus dem Spiel selbst (sce_sys). Nur lesen; ein nicht lesbarer Ordner wird übersprungen. */
/* Prüfung 627 (P3): <eigener Suchordner aus der config.ini>/backports/<Kennung...> - ShadowMount+ nimmt Backports aus JEDEM Suchordner
 * (sm_scan.c resolve_backport_path: <Suchordner>/backports/<Kennung>). gr[1] = Kennung, sonst ok = false. */
static htreffer bp_eigener_ort(kern *k, const sliste *orte, const char *p)
{
    htreffer leer = {0};
    for (int o = 0; o < orte->n; o++) {
        const size_t lo = strlen(orte->e[o]), n = lo + strlen("/backports/");   /* F-111: ohne Zwischentext je Ort und Eintrag */
        if (strncasecmp(p, orte->e[o], lo) || strncasecmp(p + lo, "/backports/", n - lo)) continue;
        htreffer m = h_mt(A, p + n, "(?i)^([A-Z]{4}\\d{5})(?!\\d)[^/]*(?:/.*)?$");
        if (m.ok) return m;
    }
    return leer;
}
/* Prüfung 627 (P2/P3): Backport-Ordner, die nicht schon beim Nachschauen ihr eigener Eintrag wurden - im internen /data/etaHEN/games
 * (der Ordner etaHEN wird nicht aufgeklappt, sonst verlöre er seine Einstufung) und in eigenen Suchordnern aus der config.ini. Jeder wird
 * aus dem Eintrag, in dem er steckt, herausgelöst (herausloesen_kat) und danach wie alle Backports gesperrt, solange sein Spiel da ist
 * (backports_sperren). Der Rest behält Name und Art seines Tool-Ordners (ToolOrdner). Nur lesen. */
static void backports_aus_suchorten(kern *k)
{
    sliste orte = sm_orte_alle(k);
    for (int o = 0; o < orte.n; o++) {
        if (h_m(orte.e[o], "(?i)/backports$")) continue;
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, orte.e[o], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        for (int i = 0; l && i < l->n; i++) {
            if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_gleich(l->e[i].name, "backports")) continue;
            const char *bp = VERB(A, orte.e[o], "/", l->e[i].name);
            dliste *volatile u = NULL;
            VERSUCHE { u = s_liste(k->S, bp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); u = NULL; } ENDE_VERSUCHE;
            for (int j = 0; u && j < u->n; j++) {
                const datei *d = &u->e[j];
                if (!d->ist_ordner || d->ist_link || !h_m(d->name, "(?i)^[A-Z]{4}\\d{5}(?!\\d)")) continue;
                const char *q = VERB(A, bp, "/", d->name), *qz = VERB(A, q, "/");
                eintrag *c = NULL; const char *cp = NULL; bool eigen = false;
                for (int e = 0; e < k->bau.n && !eigen; e++) {
                    eintrag *f = k->bau.e[e];
                    for (int x = 0; x < f->PfadeBasis.n; x++) {
                        const char *fp = f->PfadeBasis.e[x];
                        if (!strcmp(fp, q) || txt_beginnt(fp, qz)) { if (f->PfadeBasis.n == 1 && !strcmp(fp, q)) eigen = true; continue; }
                        if (txt_beginnt(q, VERB(A, fp, "/")) && !c) { c = f; cp = fp; }
                    }
                }
                if (eigen || !c || c->Gesperrt) continue;   /* steht schon für sich / nicht in der Liste / ohnehin gesperrt */
                const char *id = a_gross(A, a_kopie_n(A, d->name, 9));
                const char *tool = h_m(cp, "^/user/data/(homebrew/)?[^/]+$") ? cp : NULL;
                const char *txt = strlen(d->name) > 9 ? VERB(A, "Backport: ", mit_name(k, id), " – ", d->name) : VERB(A, "Backport: ", mit_name(k, id));
                if (!herausloesen_kat(k, q, txt, c->Kat)) continue;
                for (int e = 0; e < k->bau.n; e++) if (k->bau.e[e] == c && tool && !c->ToolOrdner) c->ToolOrdner = tool;
            }
        }
    }
}
static void spiele_in_suchorten(kern *k)
{
    sliste orte = sm_orte_alle(k);
    for (int o = 0; o < orte.n; o++) {
        if (h_m(orte.e[o], "/backports$")) continue;
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, orte.e[o], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        for (int i = 0; l && i < l->n; i++) {
            const datei *d = &l->e[i];
            if (d->ist_link || !strcmp(d->name, ".") || !strcmp(d->name, "..")) continue;
            const char *q = VERB(A, orte.e[o], "/", d->name);
            bool abbild = !d->ist_ordner && h_m(d->name, "(?i)\\.(" ABBILD_ENDUNGEN ")$");
            if (!abbild && !(d->ist_ordner && !h_gleich(d->name, "backports") && spiel_ordner(k, q))) continue;
            const char *id = "";
            htreffer m = h_mt(A, d->name, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
            if (m.ok) id = m.gr[1];
            else { const char *tid = "", *bild = ""; volatile bool ok = true;
                   VERSUCHE { if (abbild) abbild_titel_mit(k, q, S_GR0(k->S, q, d), &tid, &bild); else ordner_titel(k, q, &tid, &bild); }
                   FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
                   if (ok && tid && tid[0]) id = tid; }
            if (id[0]) {   /* NEU 1.8 (Prüfung 654 B2): die Pfade dazu - ein Backport geht nur mit, wenn alle mitgehen */
                sliste *pl = mt_hole(&k->SPIEL_DA, id);
                if (!pl) { pl = a_hole(A, sizeof *pl); mt_setze(A, &k->SPIEL_DA, a_kopie(A, id), pl); }
                sl_add(A, pl, q);
            }
        }
    }
}
static void backports_sperren(kern *k)
{
    spiele_in_suchorten(k);
    sliste orte = sm_orte_alle(k);
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Gesperrt || f->PfadeBasis.n < 1) continue;
        /* Codex 623 (P2): auch was IN einem Backport-Ordner einzeln steht (der Ordner wurde aufgeklappt, z. B. weil eine Spielquelle darin liegt);
         * Codex 624 (P2): auch ein Eintrag mit mehreren Pfaden, von denen einer darin liegt (z. B. ein Rest "ohne PKG-Dateien") */
        htreffer m = {0};
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            htreffer mj = h_mt(A, f->PfadeBasis.e[j], "(?i)^" BP_ORT "/([A-Z]{4}\\d{5})(?!\\d)[^/]*(?:/.*)?$");
            if (!mj.ok) mj = bp_eigener_ort(k, &orte, f->PfadeBasis.e[j]);   /* Prüfung 627: eigene Suchordner aus der config.ini */
            if (mj.ok) mj.gr[1] = a_gross(A, mj.gr[1]);
            if (mj.ok && (mt_hat(&k->INSTALLIERT, mj.gr[1]) || verk_belegt(k, mj.gr[1]) || mt_hat(&k->SPIEL_DA, mj.gr[1]))) { m = mj; break; }
        }
        if (!m.ok) continue;
        /* Codex 617 (P1): installiert heißt: die Kachel ist da (INSTALLIERT) oder ein installiertes Spiel nennt diese Kennung - nicht, ob
         * sich ein Name finden lässt (ohne Namen blieb der Backport sonst wählbar; ein verbliebener Name sperrte einen echten Rest).
         * Blindprüfung 617: auch wenn nur die Spieldatei noch da ist (Kachel gelöscht) - ShadowMount richtet die Kachel daraus wieder ein */
        bool inst = mt_hat(&k->INSTALLIERT, m.gr[1]) || verk_belegt(k, m.gr[1]);
        if (!inst && !mt_hat(&k->SPIEL_DA, m.gr[1])) continue;
        int art = 3; const char *nm = name_belegt(k, m.gr[1], &art);
        if (art > 2) nm = "";
        f->Gesperrt = true;
        /* NEU 1.8: geht mit, wenn sein Spiel gelöscht wird (kern_bp_freigeben) - Prüfung 654 B3: nur ein Eintrag, dessen Pfade ALLE Backports
         * dieser Kennung sind (nie der Rest-Eintrag des Ordners backports mit Parkordnern und Backports anderer Spiele) */
        bool nur_bp = true;
        for (int j = 0; j < f->PfadeBasis.n && nur_bp; j++) {
            htreffer mj = h_mt(A, f->PfadeBasis.e[j], "(?i)^" BP_ORT "/([A-Z]{4}\\d{5})(?!\\d)[^/]*(?:/.*)?$");
            if (!mj.ok) mj = bp_eigener_ort(k, &orte, f->PfadeBasis.e[j]);
            if (!mj.ok || !txt_gleich_ci(mj.gr[1], m.gr[1])) nur_bp = false;
        }
        if (nur_bp) f->BackportId = a_kopie(A, m.gr[1]);
        f->SperrGrund = VERB(A, T("Backport von ", "Backport of "), nm && nm[0] ? nm : m.gr[1],
                            inst ? T(" – damit startet das Spiel auf dieser Firmware. Er bleibt, solange das Spiel bleibt, und geht mit, wenn du das Spiel löschst.",
                                     " – it lets the game start on this firmware. It stays as long as the game stays, and goes with it when you delete the game.")
                                 : T(" – damit startet das Spiel auf dieser Firmware. Die Spieldatei liegt noch in einem Suchordner von ShadowMount, das die Kachel daraus wieder einrichtet – darum bleibt er. Er geht mit, wenn du die Spieldatei löschst.",
                                     " – it lets the game start on this firmware. The game file is still in a ShadowMount scan folder, and ShadowMount sets the tile up again from it – so it stays. It goes with it when you delete the game file."));
    }
}
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026: "Der Downloads-Ordner unter User Data muss doch auch irgendwo herkommen"): <Laufwerk>/downloads
 * mit den Unterordnern homebrew, sets, extracted, images oder archives legen die Stores Overdrive und Jobee'sLair an (öffentlicher Quellcode:
 * app/state/download-queue.js, homebrew.js, files/scan.js - heruntergeladene Spiele, entpackte Dateien, Homebrew-Installationen und deren
 * aufgehobene Reste). Gemeinsame Ablage beider Stores, darum keine feste Zuordnung - nur der Hinweis, woher der Ordner kommt. */
/* NEU 1.6 (PS5-Test da_Chris86 07.12.2026: "warum liegt T unter Sonstiges, wenn doch die Spiele eindeutig zugewiesen werden können"; "das soll
 * allgemein gelten"): auf der M.2 lagen seine Spiele direkt in T und wurden erkannt, auf dem USB-Stick eine Ebene tiefer (T/homebrew: GTA San
 * Andreas als Ordner, GTA III .ffpkg, Vice City .exfat, Red Dead Redemption .ffpfs) - sie standen unerkannt in "T (ohne PKG-Dateien)" unter
 * Sonstiges. Jetzt: in jedem Eintrag auf USB-Stick, M.2 oder USB-Platte (Ordner unter Apps/Sonstiges, nicht gesperrt, keine Kachel) werden
 * Spiel-Abbilder und entpackte Spiele bis ENTH_TIEFE Ebenen tief gesucht und herausgelöst (herausloesen_kat): jedes steht als Spiel für sich,
 * der Rest bleibt der Eintrag, der er war (Name, Zuordnung zu seiner App). Nicht durchsucht: ProsperoStore (ältere App-Fassungen),
 * backports (Backports), sce_sys/sce_module. Nur lesen. */
typedef struct { sliste pf, nm; } spiel_fund;
static void spiele_sammeln(kern *k, const char *p, int tiefe, int *budget, spiel_fund *sf)
{
    if (*budget <= 0) return;   /* Codex 624 (P2): Grenze vor jedem weiteren Lesen */
    dliste *volatile u = NULL;
    VERSUCHE { u = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); u = NULL; } ENDE_VERSUCHE;
    if (!u) return;
    *budget -= u->n;
    for (int i = 0; i < u->n; i++) {   /* Codex 625 (P2): schon Gelesenes immer auswerten - die Grenze verhindert nur weiteres Lesen (oben) */
        const datei *d = &u->e[i];
        if (d->ist_link || ist_zwischendatei(d->name) || !strcmp(d->name, ".") || !strcmp(d->name, "..")) continue;
        const char *q = VERB(A, p, "/", d->name);
        if (!d->ist_ordner && h_m(d->name, "(?i)\\.(" ABBILD_ENDUNGEN ")$")) {
            const char *zw = zweite_spieldatei(k, q, d->name);
            sl_add(A, &sf->pf, q); sl_add(A, &sf->nm, VERB(A, spiel_zusatz(k, q, d->name, S_GR0(k->S, q, d), false), zw ? zw : T("  [ohne Kachel]", "  [no tile]")));
        }
        else if (!d->ist_ordner && h_m(d->name, "(?i)\\.iso$") && h_m(d->name, "(?i)(^|[^a-z])[a-z]{4}[-_]?\\d{5}")) {   /* Codex 624 (P2): ISO mit Spielnummer */
            bool ps3 = h_m(d->name, "(?i)(^|[^a-z])(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?\\d{5}(?!\\d)");
            sl_add(A, &sf->pf, q); sl_add(A, &sf->nm, ps3 ? T("  [PS3-Spiel, ISO]", "  [PS3 game, ISO]") : T("  [ISO]", "  [ISO]"));
        }
        else if (d->ist_ordner && h_m(d->name, "(^|[^A-Z0-9])[A-Z]{4}\\d{5}([^0-9]|$)") && spiel_ordner(k, q)) {
            sl_add(A, &sf->pf, q); sl_add(A, &sf->nm, VERB(A, spiel_zusatz(k, q, d->name, 0, true), T("  [Spiel-Ordner ohne Kachel]", "  [game folder, no tile]")));
        }
        else if (d->ist_ordner && tiefe > 1 && !h_m(d->name, "(?i)^(sce_sys|sce_module|prosperostore|backports)$")) spiele_sammeln(k, q, tiefe - 1, budget, sf);
    }
}
static void spiele_herausloesen(kern *k)
{
    sliste ordner = {0}, eltern = {0}, direkt = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Gesperrt || f->Kachel || f->KachelId || f->Quelle[0] || f->PkgArt || (f->Kat != 5 && f->Kat != 6)) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *q = f->PfadeBasis.e[j];
            if (!h_m(q, "^/mnt/(usb|ext)\\d+/") || h_m(q, "(?i)/(prosperostore|backports)(/|$)") || h_m(q, "(?i)\\.(pkg|elf|bin)$")) continue;
            bool spiel = h_m(q, "(?i)\\.(" ABBILD_ENDUNGEN "|iso)$") || spiel_ordner(k, q);
            /* Blindprüfung 624: ein Spiel, das selbst ein Pfad einer Sammelzeile ist (z. B. "X (alles außer PS5 Cleanup)"), steht nicht für sich -
             * es wird herausgelöst wie ein tieferes (sein Ordner wird dafür nur eine Ebene tief gelesen) */
            if (spiel) {
                if (f->PfadeBasis.n > 1) { const char *el = r_r(A, q, "/[^/]+$", ""); sl_add(A, &direkt, q); if (!sl_enthaelt(&eltern, el)) sl_add(A, &eltern, el); }
                continue;   /* steht der Pfad allein im Eintrag, ist er schon ein Spiel für sich */
            }
            sl_add(A, &ordner, q);
        }
    }
    for (int i = 0; i < eltern.n; i++) {
        spiel_fund sf = { {0}, {0} }; int budget = ENTH_BUDGET;
        spiele_sammeln(k, eltern.e[i], 1, &budget, &sf);
        htreffer m = h_mt(A, eltern.e[i], "^/mnt/(?:usb|ext)\\d+/(.*)$");
        const char *vor = m.ok ? m.gr[1] : eltern.e[i];
        for (int j = 0; j < sf.pf.n; j++) {
            if (!sl_enthaelt(&direkt, sf.pf.e[j])) continue;
            const char *rel = sf.pf.e[j] + strlen(eltern.e[i]) - strlen(vor);
            herausloesen_kat(k, sf.pf.e[j], VERB(A, rel, sf.nm.e[j]), 1);
        }
    }
    for (int i = 0; i < ordner.n; i++) {
        spiel_fund sf = { {0}, {0} }; int budget = ENTH_BUDGET;
        spiele_sammeln(k, ordner.e[i], ENTH_TIEFE, &budget, &sf);
        htreffer m = h_mt(A, ordner.e[i], "^/mnt/(?:usb|ext)\\d+/(.*)$");
        const char *vor = m.ok ? m.gr[1] : ordner.e[i];
        for (int j = 0; j < sf.pf.n; j++) {
            const char *rel = sf.pf.e[j] + strlen(ordner.e[i]) - strlen(vor);
            herausloesen_kat(k, sf.pf.e[j], VERB(A, rel, sf.nm.e[j]), 1);
        }
    }
}
static void downloads_benennen(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->PfadeBasis.n != 1 || !h_m(f->PfadeBasis.e[0], "^(/user/data|/mnt/(ext|usb)\\d+)/downloads$")) continue;
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, f->PfadeBasis.e[0], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        bool store = false;
        for (int j = 0; l && j < l->n && !store; j++) if (l->e[j].ist_ordner && !l->e[j].ist_link && h_m(l->e[j].name, "(?i)^(homebrew|sets|extracted|images|archives)$")) store = true;
        if (!store) continue;
        const char *z = T("  – Download-Ordner der Stores Overdrive / Jobee'sLair", "  – download folder of the Overdrive / Jobee'sLair stores");
        if (f->Text) f->Text = VERB(A, f->Text, z);
        if (f->TextBasis) f->TextBasis = VERB(A, f->TextBasis, z);
    }
}
/* 07.12.2026: liegt in <Laufwerk>/homebrew ein Ordner backports mit mindestens einem Backport (Name beginnt mit der Kennung)? Dann wird
 * homebrew auf Stick und M.2 aufgeklappt wie intern - sonst stünde der Backport unerkannt in der Zeile "homebrew". Nur lesen. */
static bool hat_backports(kern *k, const char *hb)
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, VERB(A, hb, "/backports"), false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int i = 0; l && i < l->n; i++) if (l->e[i].ist_ordner && !l->e[i].ist_link && h_m(l->e[i].name, "(?i)^[A-Z]{4}\\d{5}(?!\\d)")) return true;
    return false;
}
static bool merke_backports(kern *k, const char *p, int kat, const char *name)
{
    sliste rest = {0};
    int vn = k->bau.n;
    int n = merke_backports_ebene(k, p, kat, &rest);
    if (n < 0) {   /* Prüfung 627: backports nicht lesbar - was darin liegt, ist unbekannt (Backports laufender Spiele?): gesperrt wie überall */
        k->bau.n = vn;
        sliste l = L1(A, p);
        MERKE(k, &l, kat, name, .gesperrt = true, .sperrtext = T("  [GESPERRT: Ordner gerade nicht lesbar]", "  [LOCKED: folder not readable right now]"),
              .sperrgrund = T("Gesperrt – die PS5 lässt diesen Ordner gerade nicht lesen. Was darin liegt, ist unbekannt – darum bleibt er unverändert. Nochmal nachschauen; bleibt es so, die PS5 neu starten.",
                              "Locked – the PS5 does not let this folder be read right now. What is inside is unknown – so it stays unchanged. Scan again; if it stays like this, restart the PS5."));
        sl_add(A, &k->AUFGEKLAPPT, p);
        return true;
    }
    if (n == 0) { k->bau.n = vn; return false; }
    /* PS5-Test da_Chris86 07.12.2026: der Rest stand unter Apps mit "neu herunterladen" - darin liegt, was der Nutzer selbst dort abgelegt hat
     * (sein Parkordner t), also Sonstiges mit "Inhalt unklar" (kern_art.c) */
    if (rest.n) MERKE(k, &rest, 5, VERB(A, name, T("  (ohne die Backports der Spiele)", "  (without the games' backports)")), 0);
    sl_add(A, &k->AUFGEKLAPPT, p);
    return true;
}
/* Prüfung 626: liegt in einem entpackten Spiel (Ordnername nm mit Kennung) direkt ein Spiel-Abbild, eine ISO oder ein Spielordner mit
 * einer ANDEREN Kennung im Namen? Dann ist es ein zweites Spiel - der Ordner wird aufgeklappt wie bisher. Ohne Kennung im Namen gehört es
 * zum Spiel. Nur lesen. */
static bool fremdes_spiel_drin(kern *k, const char *p, const char *nm)
{
    htreffer eig = h_mt(A, nm, "(?-i)(?:^|[^A-Z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int i = 0; l && i < l->n; i++) {
        const datei *d = &l->e[i];
        if (d->ist_link || !strcmp(d->name, ".") || !strcmp(d->name, "..")) continue;
        if (!(d->ist_ordner || h_m(d->name, "(?i)\\.(" ABBILD_ENDUNGEN "|iso)$"))) continue;
        htreffer m = h_mt(A, d->name, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
        if (m.ok && (!eig.ok || strcmp(m.gr[1], eig.gr[1]))) return true;
    }
    return false;
}
static void merke_ordner(kern *k, const char *basis, const datei *eintraege, int anz, int kat, const char *vorsatz)
{
    for (int i = 0; i < anz; i++) {
        const datei *e = &eintraege[i];
        const char *x = e->name; bool link = e->ist_link;
        const char *p = VERB(A, basis, "/", x);
        int pr = 0;   /* Codex-Prüfung 90: Ergebnis von merke_pkg_ordner (-1 = PKG-Dateien darin nicht prüfbar) */
        if (ist_zwischendatei(x)) { sl_add(A, &k->KOMPRIMIERUNG, p); continue; }
        if (sl_enthaelt(&k->SpielQuellen, p)) {
            qinfo *qi = mt_hole(&k->QuelleInfo, p);
            sliste pf = L1(A, p); sl_add_alle(A, &pf, &qi->Links);
            /* da_Chris86 28.10.2026 13:41: Ein Spiel-Abbild ist ein Spiel - auf der internen SSD genauso wie auf M.2/USB. Ist die
             * Zuordnung zu einer Kachel nicht eindeutig (vermutlich verschoben, mehrere Kacheln, andere Kennung im Namen), wird es
             * als eigenes Spiel angeboten (nur die Datei); die Kachel(n) sind eigene Einträge und nehmen die Datei nie mit. */
            if (qi->Vermutet || qi->Mehrfach) {
                sliste nur = L1(A, p);
                MERKE(k, &nur, 1, VERB(A, vorsatz, x, T("  [Spiel-Abbild: ", "  [game image: "), qi->Name,
                                         qi->Mehrfach ? T(" - mehrere Kacheln nutzen diese Datei: Wird sie gelöscht, startet KEINES dieser Spiele mehr; die Kacheln sind eigene Einträge]", " - several tiles use this file: if it is deleted, NONE of those games start any more; the tiles are separate entries]")
                                                      : T(" - die Kachel ist ein eigener Eintrag]", " - the tile is a separate entry]")), 0);
                /* Codex-Prüfung 37: gehört (auch) zu einer Kachel eines Jailbreak-Einstiegs - geschützt wie der Einstieg */
                eintrag *b = (qi->Jb && k->MERKE_OK && k->bau.n > 0) ? k->bau.e[k->bau.n - 1] : NULL;
                if (b && !b->Gesperrt) { b->Jailbreak = true; b->NurEinzeln = true;
                    b->Text = b->TextBasis = qi->JbName ? VERB(A, b->Text, T("  [Jailbreak-Einstieg ", "  [jailbreak entry "), qi->JbName, T(" - nur einzeln]", " - individually only]")) : VERB(A, b->Text, kern_nur_einzeln_text()); }
                continue;
            }
            /* NEU 1.0.6: Spiel-Abbild mit eindeutiger Kachel - steht EINMAL als Spiel in Bereich 1 (Eintrag der Kachel mit
             * "nur Kachel" oder "Spiel + Kachel"), nicht noch einmal hier (bis 1.0.5: zusätzlich in Bereich 6/7) */
            (void)pf;
            continue;
        }
        const char *pz = VERB(A, p, "/");
        bool drin = false;
        for (int j = 0; j < k->SpielQuellen.n; j++) if (txt_beginnt(k->SpielQuellen.e[j], pz)) drin = true;
        if (!drin && !link && e->ist_ordner && h_gleich(x, "backports") && h_m(p, "^" BP_ORT "$") && merke_backports(k, p, kat, VERB(A, vorsatz, x))) continue;   /* NEU 1.6; 07.12.: wie ShadowMount+ in jedem Suchordner */
        /* NEU 1.0.9 (#145): Ordner von ProsperoStore (intern, USB-Laufwerk) - die Teile einzelner Apps stehen bei ihrer App (merke_store) */
        if (!drin && !link && e->ist_ordner && h_gleich(x, "prosperostore") && h_m(basis, "^(/user/data|/mnt/(ext|usb)\\d+)$")
            && merke_store(k, p, kat, VERB(A, vorsatz, x))) continue;
        /* NEU 1.0.6 (PS5-Test 28.10.2026, da_Chris86: "doof, wenn so viele pldmgr-Einträge"): liegt NUR PS5 Cleanup in einem
         * Ordner (kein ShadowMount-Spiel), wird er nicht Datei für Datei aufgeklappt, sondern als EIN Eintrag "alles außer
         * PS5 Cleanup" angeboten; PS5 Cleanup selbst steht gesperrt daneben. Ausnahme: Ordner "homebrew" - dort bleibt jede
         * App ein eigener Eintrag. */
        /* 07.12.2026 (da_Chris86: "das soll allgemein gelten"): liegt darunter auch ein Spiel, wird der Ordner aufgeklappt (unten) statt
         * als Sammelzeile - sonst stünde das Spiel unerkannt darin */
        if (!drin && !link && e->ist_ordner && kern_selbstschutz_enthaelt(k, p) && !h_gleich(x, "homebrew")) {
            sliste frei = {0}, eig = {0}; pliste frei_d = {0};
            sammle_ohne_schutz(k, p, &frei, &frei_d, &eig);
            bool echt_eigen = false;   /* 1.0.6 Fix: nur private, nicht lesbare Ordner geschützt (Playden) -> ohne Zusatz */
            /* NEU 1.0.7 (PS5-Test 02.11.2026, prosperoeden): "(alles außer PS5 Cleanup)" nur, wenn wirklich PS5 Cleanup darin liegt - einzelne
             * Dateien, die sich nicht lesen ließen und darum geschützt sind, machen den Ordner nicht zu "unserem". Sie bleiben still stehen
             * und werden nicht einzeln aufgelistet (wie private Ordner, da_Chris86 30.10.2026: "keinen Hinweis"). */
            for (int j = 0; j < eig.n; j++) if (kern_selbst_eigen(k, eig.e[j])) echt_eigen = true;
            /* Codex-Prüfung 93: auch neben PS5 Cleanup steht jede PKG-Datei bei ihrem Spiel, ein Ordner mit PKG-Dateien wird aufgeteilt
             * (wie überall); ließ sich ein Ordner nicht prüfen, kann die Sammelzeile PKG-Dateien enthalten (PkgOffen: rot, nur einzeln) */
            sliste frei2 = {0}; bool offen = false;
            const char *wz = h_m(p, "^/user/data/(homebrew/)?[^/]+$") ? p : NULL;   /* Codex-Prüfung 98 (P1): Tool-Ordner dieser Sammelzeile */
            for (int j = 0; j < frei.n; j++) {
                const char *q = frei.e[j]; const datei *d = frei_d.e[j];
                if (!d->ist_link && !ist_zwischendatei(d->name)) {
                    const char *an = VERB(A, vorsatz, x, q + strlen(p));
                    if (!d->ist_ordner && h_m(d->name, "(?i)\\.pkg$")) { merke_pkg(k, q, an, S_GR0(k->S, q, d), NULL); continue; }
                    if (d->ist_ordner) { int r = merke_pkg_ordner(k, q, an, kat, wz); if (r > 0) continue; if (r < 0) offen = true; }
                }
                sl_add(A, &frei2, q);
            }
            if (frei2.n > 0) {
                MERKE(k, &frei2, kat, echt_eigen ? VERB(A, vorsatz, x, T("  (alles außer PS5 Cleanup)", "  (everything except PS5 Cleanup)")) : VERB(A, vorsatz, x), 0);
                if (offen && k->MERKE_OK && k->bau.n > 0) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
                /* Codex-Prüfung 98 (P1): die Sammelzeile eines Tool-Ordners bleibt Daten dieses Ordners (wie der Rest "(ohne PKG-Dateien)",
                 * Codex-Prüfung 83) - Name und Art kommen vom Tool-Ordner, sonst wären z. B. Spielstand-Sicherungen "neu herunterladen" */
                if (wz && k->MERKE_OK && k->bau.n > 0) { eintrag *f = k->bau.e[k->bau.n - 1]; if (!f->ToolOrdner) f->ToolOrdner = wz; }
            }
            for (int j = 0; j < eig.n; j++) {
                if (!k->SCHUTZ.unsicher && !kern_selbst_eigen(k, eig.e[j])) continue;
                sliste l = L1(A, eig.e[j]); MERKE(k, &l, kat, VERB(A, vorsatz, x, eig.e[j] + strlen(p)), 0);
            }
            continue;
        }
        /* NEU 1.1, Selbstschutz: liegt PS5 Cleanup in diesem Ordner, wird er aufgeklappt wie bei ShadowMount-Spielen */
        if (kern_selbstschutz_enthaelt(k, p)) drin = true;
        /* Codex 622 (P2): ein Backport-Ordner wird nie aufgeklappt - er bleibt EIN Eintrag (backports_sperren sperrt ihn, solange sein Spiel da ist) */
        /* Blindprüfung 622: ein entpacktes Spiel (Kennung im Namen, sce_sys/param) wird nicht aufgeklappt, nur weil darin eine Image-Datei liegt -
         * es ist selbst ein Spiel (unten), sonst stünden eboot.bin und sce_sys einzeln als wählbare Reste da */
        /* NEU 1.6: /data/ps5-lsfg von VIVR enthält module.img (ein Modul, kein Spiel-Abbild, thenayr/vivr vivr_migrate.inc) - der Ordner ist
         * kein Spiel-Ordner (stand sonst als "Spiel ohne Kachel" unter Spiele). Neuere VIVR-Fassungen lassen ihn leer als Markierung stehen
         * (Prüfung 629) - dann ist er ohnehin kein Spiel. Prüfung 628: nur dieser Ordner, sonst bliebe eine echte
         * Spieldatei in einem anderen Programmordner unerkannt */
        if (!drin && !link && e->ist_ordner && kat != 1 && !h_m(p, "(?i)^" BP_ORT "/[A-Z]{4}\\d{5}") && !(!strcmp(basis, "/user/data") && h_gleich(x, "ps5-lsfg")) && enthaelt_spiel(k, p)
            && !(h_m(x, "(^|[^A-Z0-9])[A-Z]{4}\\d{5}([^0-9]|$)") && spiel_ordner(k, p) && !fremdes_spiel_drin(k, p, x))) drin = true;   /* NEU 1.0.6 (30.10.2026): Spiel im Ordner; 07.12.2026: auch tiefer */
        if (!drin && !link && e->ist_ordner && ((h_gleich(x, "homebrew") && h_m(basis, "^/mnt/(usb|ext)\\d+$")) || (h_gleich(x, "games") && h_m(basis, "^/mnt/(usb|ext)\\d+/etaHEN$")))
            && hat_backports(k, p)) drin = true;
        /* USB-Stick: dessen oberste Ordner werden nicht von selbst aufgeklappt (auf M.2 schon) - etaHEN, wenn in etaHEN/games/backports Backports liegen */
        if (!drin && !link && e->ist_ordner && h_gleich(x, "etaHEN") && h_m(basis, "^/mnt/(usb|ext)\\d+$") && hat_backports(k, VERB(A, p, "/games"))) drin = true;   /* 07.12.2026: Backports auf Stick/M.2 (homebrew, etaHEN/games) */
        /* NEU 1.0.7 (02.11.2026, ein Block pro Kachel): /user/data/homebrew wird immer aufgeklappt - jeder Programmordner darin
         * (homebrew/<Kennung>) steht unter seiner Kachel; bis hier war der ganze Ordner EIN Eintrag "homebrew" */
        if (!drin && !link && e->ist_ordner && !strcmp(basis, "/user/data") && h_gleich(x, "homebrew")) {
            dliste *hb = s_liste(k->S, p, false);   /* Codex-Prüfung 40 (7): ein LEERER homebrew-Ordner bleibt ein Eintrag (wie bisher) */
            if (hb && hb->n > 0) drin = true;
        }
        if (drin && !link) {
            /* Codex 612 (P2): verweigert die PS5 das Lesen dieses Ordners, bricht das nicht mehr das ganze Nachschauen ab - er bleibt gesperrt */
            dliste *volatile unter = NULL; volatile bool lesbar = true;
            VERSUCHE { unter = s_liste(k->S, p, true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); lesbar = false; } ENDE_VERSUCHE;
            if (!lesbar) {
                sliste l = L1(A, p);
                MERKE(k, &l, kat, VERB(A, vorsatz, x), .gesperrt = true, .sperrtext = T("  [GESPERRT: Ordner gerade nicht lesbar]", "  [LOCKED: folder not readable right now]"),
                      .sperrgrund = T("Gesperrt – die PS5 lässt diesen Ordner gerade nicht lesen. Was darin liegt, ist unbekannt – darum bleibt er unverändert. Nochmal nachschauen; bleibt es so, die PS5 neu starten.",
                                      "Locked – the PS5 does not let this folder be read right now. What is inside is unknown – so it stays unchanged. Scan again; if it stays like this, restart the PS5."));
                continue;
            }
            sl_add(A, &k->AUFGEKLAPPT, p);
            int vor = k->bau.n;
            merke_ordner(k, p, unter ? unter->e : NULL, unter ? unter->n : 0, kat, VERB(A, vorsatz, x, "/"));
            /* NEU 1.6 (PS5-Test 07.12.2026, Testdateien): liegt ein Spiel-Abbild in einem bekannten Programmordner in /user/data (z. B.
             * /data/azahar, /data/ps5dm), wird der Ordner aufgeklappt - die Reste daneben gehören weiter zu diesem Programm: Art und Schutz
             * wie der Ordner (bei Emulatoren rot und nur einzeln, nie über Block-Haken oder "ganzen Bereich"; "Alles bereinigen" nimmt Rotes
             * wie jeden roten Eintrag mit - Entscheidung 22.11.2026), dazu "gehört zu <Programm>". Vorher standen sie als nackte Pfade da
             * ("ps5dm/ps5dm.txt – neu herunterladen"), azahar/sdmc (Spielstände) war normal wählbar.
             * Prüfung 630: eigenes Feld RestVon (nicht ToolOrdner - der Name bleibt der eigene Pfad, sonst hießen mehrere Reste gleich), und
             * nur für schlichte Reste: ein Pfad, Text = der Pfad selbst (keine Verknüpfung, kein gesperrter Ordner, nicht PS5 Cleanup, keine
             * Sammelzeile), keine Programm- oder Paketdatei (.elf/.pkg). */
            if (!strcmp(basis, "/user/data") && kern_bekannte_app(x, NULL, NULL))
                for (int i = vor; i < k->bau.n; i++) {
                    eintrag *f = k->bau.e[i];
                    if (f->Kat == 1 || f->ToolOrdner || f->SammelName || f->RestVon || f->PfadeBasis.n != 1) continue;
                    const char *q = f->PfadeBasis.e[0];
                    if (strncmp(q, "/user/data/", 11) || strcmp(f->Text, q + 11) || h_m(q, "(?i)\\.(elf|pkg)$")) continue;   /* Prüfung 631: .bin bleibt Rest (z. B. BIOS eines Emulators) */
                    size_t pl = strlen(p); if (strncmp(q, p, pl) || q[pl] != '/') continue;
                    f->RestVon = p;
                }
        }
        else if (link) { sliste l = L1(A, p); MERKE(k, &l, kat, VERB(A, vorsatz, x, T("  (Verknüpfung, nur sie wird gelöscht)", "  (symlink, only the link is deleted)")), 0); }
        /* NEU 1.0.6 (PS5-Test da_Chris86 29.10.2026 19:44): entpacktes Spiel (Ordner mit Spielnummer im Namen und sce_sys/param.json
         * oder param.sfo darin, z. B. "F1® 25 - PPSA24662 - v1.26.0 - US") ist ein Spiel wie ein Spiel-Abbild - Bereich 1 */
        else if (e->ist_ordner && kat != 1 && h_m(x, "(^|[^A-Z0-9])[A-Z]{4}\\d{5}([^0-9]|$)")
                 && spiel_ordner(k, p)) {
            const char *nm = spiel_zusatz(k, p, x, 0, true);   /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31): Name und Bild aus dem Spiel */
            sliste l = L1(A, p); MERKE(k, &l, 1, VERB(A, vorsatz, x, nm, T("  [Spiel-Ordner ohne Kachel]", "  [game folder, no tile]")), 0);
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.(" ABBILD_ENDUNGEN ")$")) {   /* 28.10.2026: Spiel-Abbild ohne Kachel - ein Spiel (Bereich 1) */
            const char *zw = zweite_spieldatei(k, p, x);
            const char *nm = spiel_zusatz(k, p, x, S_GR0(k->S, p, e), false);   /* NEU 1.0.8 (Arbeitsplan 2.1, PS5-Test 07.11.2026 16:31): Spielname aus dem Abbild */
            sliste l = L1(A, p); MERKE(k, &l, 1, VERB(A, vorsatz, x, nm, zw ? zw : T("  [ohne Kachel]", "  [no tile]")), 0);
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.iso$") && h_m(x, "(?i)(^|[^a-z])[a-z]{4}[-_]?\\d{5}")) {
            /* NEU 1.0.6 (PS5-Test 28.10.2026): ISO mit Spielnummer im Namen (z. B. PS3 BLES01969, PS2 SLES-12345) = Spiel-Abbild;
             * ohne Spielnummer (z. B. Linux-ISO) bleibt sie ein normaler Eintrag */
            /* NEU 1.0.10 (da_Chris86 14.11.2026 07:58, zwei PS3-ISOs zwischen den PS5- und PS4-Spielen): trägt der Name eine PS3-Kennung
             * (BLES/BLUS/BCES/NPEB ...), heißt der Block wie das Spiel - ohne Kennung, Klammern und Endung - und das Schild sagt "PS3-Spiel" */
            bool ps3 = h_m(x, "(?i)(^|[^a-z])(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?\\d{5}(?!\\d)");
            sliste l = L1(A, p); MERKE(k, &l, 1, VERB(A, vorsatz, x, ps3 ? T("  [PS3-Spiel, ISO]", "  [PS3 game, ISO]") : T("  [ISO]", "  [ISO]")), 0);
            if (ps3 && k->MERKE_OK && k->bau.n > 0) {
                const char *nm = h_r(A, x, "(?i)\\.iso$", "");
                nm = h_r(A, nm, "(?i)[\\[\\(]?(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?\\d{5}[\\]\\)]?", " ");
                nm = h_r(A, h_r(A, nm, "\\s{2,}", " "), "^[\\s_-]+|[\\s_-]+$", "");
                /* NEU 1.0.10 (da_Chris86 14.11.2026 07:58, PS3-Spiele als ISO ohne Bild): steht der Name im Abbild, gilt er (statt des Dateinamens); das Bild merkt sich BILD_ORT
                 * unter der Kennung aus dem Dateinamen (so sucht es die Oberfläche: app.c bild_kennung) */
                char it[160]; unsigned long long ba = 0; uint32_t bn = 0;
                if (iso_ps3(k, p, it, sizeof it, &ba, &bn)) {
                    const char *ti = h_trim(A, h_r(A, pkg_text(A, it), "[\\x00-\\x1f]+", " "));
                    if (strlen(ti) >= 2 && strlen(ti) <= 120) nm = ti;
                    htreffer mk = h_mt(A, x, "(?i)(?:^|[^a-z])(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?(\\d{5})(?!\\d)");
                    if (mk.ok && bn && !strchr(p, '\n')) {
                        char *kid = (char *)VERB(A, mk.gr[1], mk.gr[2]);
                        for (char *c = kid; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
                        if (!mt_hat(&k->BILD_ORT, kid)) mt_setze(A, &k->BILD_ORT, kid, (void *)a_fmt(A, "%s\n%llu\n%u", p, ba, (unsigned)bn));
                    }
                }
                if (strlen(nm) >= 2) ((eintrag *)k->bau.e[k->bau.n - 1])->BlockName = nm;
            }
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.elf$")) {   /* NEU 1.0.6: ELF-Dateien aller Speicher -> Jailbreak & Homebrew */
            sliste l = L1(A, p); MERKE(k, &l, 6, VERB(A, vorsatz, x), 0);
            elf_bild_merken(k, p, S_GR0(k->S, p, e));
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.pkg$")) {   /* NEU 1.0.8 (Arbeitsplan 2.2): Spielname aus dem PKG */
            merke_pkg(k, p, VERB(A, vorsatz, x), S_GR0(k->S, p, e), NULL);   /* NEU 1.0.8 (Befund 12): mit Spielnummer und Art, zuerst unter "Sonstiges" */
        }
        else if (e->ist_ordner && (pr = merke_pkg_ordner(k, p, VERB(A, vorsatz, x), kat, NULL)) > 0) {}   /* NEU 1.0.8 (Befund 12) */
        else {
            sliste l = L1(A, p); MERKE(k, &l, kat, VERB(A, vorsatz, x), 0);
            /* Codex-Prüfung 90: PKG-Dateien darin nicht prüfbar - der Ordner kann welche enthalten, also wie eine PKG-Datei nur einzeln */
            if (pr < 0 && k->MERKE_OK && k->bau.n > 0) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
        }
    }
}

/* NEU 1.0.4: Ordner direkt auf der M.2 werden aufgeklappt - jedes Spiel,
 * jeder Unterordner und jede Datei darin ist ein eigener Eintrag. Der
 * Ordner selbst bleibt immer stehen (nur ein leerer wird angeboten).
 * NEU 1.0.6: genauso auf dem USB-Speicher (da_Chris86 28.10.2026: "USB wie M.2"); die Einträge landen in
 * Bereich 5 (Reste), Spiel-Abbilder in Bereich 1, ELF-Dateien in Bereich 6 - jeweils mit Ort vorne. */
/* NEU 1.0.6 (Codex-Prüfung 27): Homebrew-Ordner (homebrew, etaHEN, payloads) auf M.2, USB-Speicher und USB-Stick
 * gehören zu "Jailbreak & Homebrew" (Bereich 6), alles andere zu den Resten (Bereich 5) */
static int ext_kat(const char *name) { return h_m(name, "(?i)^(homebrew|etahen|payloads?)$") ? 6 : 5; }
/* NEU 1.0.8 (PS5-Test 07.11.2026 22:53, da_Chris86s USB-Laufwerk: der Ordner "PS5" mit seinen Screenshots stand als "neu herunterladen"
 * unter "Sonstiges"): den Ordner "PS5" bzw. "PS4" legt die Konsole selbst an, wenn man etwas auf ein USB-Laufwerk kopiert - CREATE (PS5)
 * bzw. SHARE (PS4): Screenshots und Videos aus der Mediengalerie, SAVEDATA: Spielstände (psdevwiki.com/ps4/Save_Data: PS4/SAVEDATA/
 * <user Id>/<title Id>), EXPORT: Datensicherung der Konsole. Das sind eigene Daten (rot, "endgültig weg"). Erkannt nur an einem dieser
 * Unterordner - ein eigener Ordner "PS4" mit PKG-Dateien (wie bei da_Chris86) ist keiner. Gilt für das, was die Suche daraus unter
 * "Sonstiges" anbietet (den Ordner als Ganzes oder, aufgeklappt, seine Sony-Unterordner); PKG-Dateien, Spiele und ELF-Dateien behalten
 * ihre Art. Nur lesen, nur die oberste Ebene des Ordners. */
static int usb_kopie_teil(const char *rest)   /* rest = Weg hinter dem Ordner, z. B. "/CREATE/Screenshots" */
{
    if (h_m(rest, "(?i)^/(CREATE|SHARE)(/|$)")) return USB_KOPIE_AUFNAHMEN;
    if (h_m(rest, "(?i)^/SAVEDATA(/|$)")) return USB_KOPIE_SPIELSTAENDE;
    if (h_m(rest, "(?i)^/EXPORT(/|$)")) return USB_KOPIE_SICHERUNG;
    return 0;
}
static void usb_kopie_markieren(kern *k, const char *b, const datei *e, int vor)
{
    /* NEU 1.5 (Bild von Muxi 03.12.2026: FOUND.000 mit 12,9 GB stand als "neu herunterladen" unter Sonstiges): FOUND.000, FOUND.001 ...
     * legt die Windows-Laufwerksprüfung (chkdsk) an - darin gerettete Bruchstücke von Dateien (FILE0000.CHK). Mit der Konsole hat das
     * nichts zu tun; angeboten wird der Ordner trotzdem (er kann viel Platz belegen), rot und nur einzeln wie die anderen eigenen Daten. */
    if (k->bau.n > vor && e->ist_ordner && !e->ist_link && h_m(e->name, "(?i)^FOUND\\.\\d{3}$")) {
        const char *p = VERB(A, b, "/", e->name); size_t lp = strlen(p);
        for (int j = vor; j < k->bau.n; j++) {
            eintrag *f = k->bau.e[j];
            if (f->Kat != 5 || f->PkgArt || f->Gesperrt) continue;
            bool drin = false;
            for (int q = 0; q < f->PfadeBasis.n; q++) { const char *x = f->PfadeBasis.e[q]; if (!strncmp(x, p, lp) && (!x[lp] || x[lp] == '/')) drin = true; }
            if (drin) f->UsbKopie = USB_KOPIE_WINDOWS;
        }
        return;
    }
    if (k->bau.n <= vor || !e->ist_ordner || e->ist_link || !h_m(e->name, "(?i)^PS[45]$")) return;
    const char *p = VERB(A, b, "/", e->name);
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    int alle = 0;
    for (int i = 0; l && i < l->n; i++)
        if (l->e[i].ist_ordner && !l->e[i].ist_link) alle |= usb_kopie_teil(VERB(A, "/", l->e[i].name));
    if (!alle) return;
    size_t lp = strlen(p);
    for (int j = vor; j < k->bau.n; j++) {
        eintrag *f = k->bau.e[j];
        if (f->Kat != 5 || f->PkgArt || f->Gesperrt) continue;
        int was = 0;
        for (int q = 0; q < f->PfadeBasis.n; q++) {
            const char *x = f->PfadeBasis.e[q];
            if (strncmp(x, p, lp) || (x[lp] && x[lp] != '/')) continue;
            was |= x[lp] ? usb_kopie_teil(x + lp) : alle;
        }
        if (was) f->UsbKopie = (unsigned char)was;
    }
}
static void merke_ext_ordner(kern *k, const char *basis, const datei *e)
{
    const char *p = VERB(A, basis, "/", e->name);
    int kat = ext_kat(e->name);
    if (!e->ist_ordner || e->ist_link || ist_zwischendatei(e->name) || sl_enthaelt(&k->SpielQuellen, p)) { merke_ordner(k, basis, e, 1, kat, ""); return; }
    /* NEU 1.0.9 (#145): Arbeitsordner von ProsperoStore auf M.2 und USB-Speicher - die Teile einzelner Apps stehen bei ihrer App, der Rest ist
     * EIN Eintrag (merke_store); ließ sich nichts herauslösen, wie bisher aufgeklappt */
    if (h_gleich(e->name, "prosperostore") && merke_store(k, p, kat, e->name)) return;
    /* NEU 1.6 (Blindprüfung 622): die Wurzel von USB-Laufwerk und M.2 ist ein Suchordner von ShadowMount+ - backports darin wie in homebrew */
    /* Prüfung 626 (Fable): wie in merke_ordner nur, wenn darin keine Spieldatei einer Kachel (ShadowMount-Spielquelle) liegt - sonst aufklappen
     * wie bisher, damit die Spieldatei ihr eigener Eintrag bleibt */
    if (h_gleich(e->name, "backports")) {
        const char *pz = VERB(A, p, "/"); bool qd = false;
        for (int j = 0; j < k->SpielQuellen.n && !qd; j++) if (txt_beginnt(k->SpielQuellen.e[j], pz)) qd = true;
        if (!qd && merke_backports(k, p, kat, e->name)) return;
    }
    /* NEU 1.6 ("über den Regeln der PS5"): verweigert die PS5 das Lesen dieses Ordners, bricht das nicht mehr das ganze Nachschauen ab -
     * er steht gesperrt in der Liste (was darin liegt, weiß niemand; es kann ein Spiel sein) */
    dliste *volatile unter = NULL; volatile bool lesbar = true;
    VERSUCHE { unter = s_liste(k->S, p, true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); lesbar = false; } ENDE_VERSUCHE;
    if (!lesbar) {
        sliste l = L1(A, p);
        MERKE(k, &l, kat, e->name, .gesperrt = true, .sperrtext = T("  [GESPERRT: Ordner gerade nicht lesbar]", "  [LOCKED: folder not readable right now]"),
              .sperrgrund = T("Gesperrt – die PS5 lässt diesen Ordner gerade nicht lesen. Was darin liegt, ist unbekannt – darum bleibt er unverändert. Nochmal nachschauen; bleibt es so, die PS5 neu starten.",
                              "Locked – the PS5 does not let this folder be read right now. What is inside is unknown – so it stays unchanged. Scan again; if it stays like this, restart the PS5."));
        return;
    }
    /* nicht lesbar: wie bisher als Ganzes anbieten (nie als "leer" ausgeben) */
    if (unter == NULL) { merke_ordner(k, basis, e, 1, kat, ""); return; }
    if (unter->n == 0) {
        sliste l = L1(A, p);
        MERKE(k, &l, kat, VERB(A, e->name, T("  (leerer Ordner)", "  (empty folder)")), 0);
        if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
        return;
    }
    merke_ordner(k, p, unter->e, unter->n, kat, VERB(A, e->name, "/"));
}

/* NEU 1.0.5: Hinweis, wenn Spiele auf einem Speicher liegen könnten, den das
 * Programm gerade nicht als "installiert" sieht. Nur Text - die Suche bleibt gleich. */
const char *kern_speicher_hinweis(kern *k)
{
    const char *t = "";
    /* da_Chris86 27.10.2026 21:39: fehlende/nicht erkannte M.2 sperrt nichts - nur der Hinweis wie 1.0.5 */
    /* NEU 1.4 (23.11.2026, Rückmeldungen: die meisten Nutzer haben keine M.2): ohne M.2-Gerät (/dev/ssd1 fehlt) ist keine M.2 eingebaut -
     * dann kein Hinweis. Ist das Gerät da (oder /dev nicht lesbar), aber nichts eingehängt: Hinweis wie bisher. */
    if (!k->m2Da && k->M2_GERAET != 0) t = VERB(A, t, T("\n\nHINWEIS: Keine M.2-SSD gefunden. Steckt eine M.2 mit Spielen drin, die gerade nicht erkannt wird: abbrechen und die PS5 neu starten – sonst werden Lizenzen und Kacheln dieser Spiele mit gelöscht.",
                                   "\n\nNOTE: No M.2 SSD found. If an M.2 with games is installed but not detected right now: cancel and restart the PS5 – otherwise the licenses and tiles of those games will be deleted too."));
    else if (k->M2_OHNE_USER) t = VERB(A, t, T("\n\nHINWEIS: Die M.2-SSD ist leer oder wird gerade nicht richtig erkannt. Liegen darauf Spiele: abbrechen und die PS5 neu starten – sonst werden Lizenzen und Kacheln dieser Spiele mit gelöscht.",
                                              "\n\nNOTE: The M.2 SSD is empty or not detected properly right now. If it holds games: cancel and restart the PS5 – otherwise the licenses and tiles of those games will be deleted too."));
    if (k->USB_SPEICHER)     /* NEU 1.1 (U17); seit 27.10.2026 auch ohne Selbstschutz, gleich wie Windows 1.0.6 - nur Hinweis (Codex-Prüfung 22) */
        t = VERB(A, t, T("\n\nHINWEIS: Eine USB-Platte als erweiterter Speicher ist angeschlossen. Spiele darauf gelten als installiert.",
                         "\n\nNOTE: A USB drive is connected as extended storage. Games on it count as installed."));
    return t;
}

/* mitKachel */
static sliste mit_kachel(kern *k, const sliste *pf, const char *id, const sliste *sysmeta)
{
    if (h_hat(sysmeta, id) && !h_like(id, "NPXS*")) { sliste n = sl_kopie(A, pf); sl_add(A, &n, VERB(A, SYS_META "/", id)); return n; }
    return *pf;
}

static int vergleich_ci_kultur(const void *x, const void *y)
{
    /* OrderBy(StringComparer.CurrentCultureIgnoreCase) über Schlüssel der Form
     * NPWR\d{5}_\d{2} (nur solche kommen hier an): gleich lange Ziffernfolgen an
     * gleicher Stelle -> dieselbe Reihenfolge wie ein Vergleich ohne Groß/klein. */
    return strcasecmp(*(const char *const *)x, *(const char *const *)y);
}

