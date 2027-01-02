/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Ordner ohne Kachel, Reste, Payloads, Repos, Kopien.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* NEU 1.0.8 (Arbeitsplan 2.3, Vorschlag aus PLAN_1.0.7, da_Chris86 04.11.2026 14:30): Tools ohne Kachel. Auf da_Chris86s PS5 liegen
 * nanoDNS_0.4.elf und zftpd-ps5-v1.6.0.elf auf dem USB-Stick (bis 1.0.7 unter "Sonstiges"), ihre Daten unter /data/nanodns und /data/zftpd
 * ("Apps"). Jetzt steht die Payload-Datei (ELF/BIN) unter dem Daten-Ordner desselben Tools, beide unter "Apps" - ein Block "nanoDNS",
 * "ohne Kachel". Zugeordnet wird über den Namen wie bei den Kacheln (name_stufe): gleich (nanoDNS = nanodns), oder die Datei beginnt an
 * einer Grenze mit dem Ordnernamen (ab 5 Zeichen: zftpd-ps5 zu zftpd). Nur wenn in der besten Stufe genau EIN Daten-Ordner passt (nicht
 * raten). Ein Daten-Ordner unter "Sonstiges" kommt mit, wenn eine Payload-Datei genau zu ihm passt - dann ist er die Ablage dieses Tools.
 * Nur Anzeige (Begleit): anders als unter einer Kachel hängt beim Löschen nichts daran, jede Zeile behält ihren eigenen Haken. */
/* Codex-Prüfung 73: nur in einer Richtung - die Datei heißt wie der Ordner oder beginnt (an einer Grenze) mit seinem Namen
 * (zftpd-ps5-v1.6.0.elf zu zftpd), nie umgekehrt (Werkbank.elf nicht zu Werkbank-Archiv). Ein Ordner unter "Sonstiges" (kein bekanntes
 * Tool) nur bei GLEICHEM Namen - sonst käme fremder Inhalt als "Einstellungen" nach "Apps". */
static int ohne_kachel_ordner(kern *k, int n, const char **dk, const char **dn, const bool *bekannt, const char *stamm)
{
    const char *ek = tool_schluessel(k, stamm);
    int beste = 3, tr = -1, anz = 0;
    for (int t = 0; t < n; t++) {
        if (!dk[t]) continue;
        int st = !strcmp(dk[t], ek) ? 1 : (bekannt[t] && strlen(ek) > strlen(dk[t]) && strlen(dk[t]) >= 5 && beginnt_mit_schluessel(stamm, dk[t], false)) ? 2 : 0;
        if (!st) continue;
        if (st < beste) { beste = st; tr = t; anz = 1; }
        else if (st == beste) anz++;
    }
    return anz == 1 ? tr : anz > 1 ? -2 : -1;
}
static void tools_ohne_kachel(kern *k, pliste *liste)
{
    int n = liste->n;
    if (n == 0) return;
    const char **dk = a_hole(A, sizeof(char *) * (size_t)n), **dn = a_hole(A, sizeof(char *) * (size_t)n), **st = a_hole(A, sizeof(char *) * (size_t)n);
    bool *bekannt = a_hole(A, sizeof(bool) * (size_t)n);
    int *zu = a_hole(A, sizeof(int) * (size_t)n);
    for (int i = 0; i < n; i++) {   /* Daten-Ordner direkt unter /user/data, die zu keiner Kachel gehören */
        eintrag *f = liste->e[i];
        dk[i] = dn[i] = st[i] = NULL; zu[i] = -1;
        if ((f->Kat != 5 && f->Kat != 6) || f->ToolKachel || f->Erkannt || f->KachelId || f->Kachel || f->Jailbreak || f->Gesperrt || f->Teil || f->SmDatei || (f->PfadeBasis.n != 1 && !f->ToolOrdner)) continue;
        htreffer m = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");   /* Codex-Prüfung 85: Rest wie der Ordner */
        if (!m.ok || name_ist_datei(m.gr[1])) continue;
        const char *s = tool_schluessel(k, m.gr[1]);
        if (strlen(s) < 4) continue;                   /* zu kurz, um es einem Programm sicher zuzuordnen */
        dn[i] = m.gr[1]; dk[i] = s; bekannt[i] = f->Kat == 6;
    }
    bool je = false;
    for (int d = 0; d < n; d++) {   /* Payload-Dateien (ELF/BIN), die zu keiner Kachel gehören */
        eintrag *f = liste->e[d];
        if (dk[d] || (f->Kat != 5 && f->Kat != 6) || f->ToolKachel || f->Erkannt || f->KachelId || f->Kachel || f->Jailbreak || f->Gesperrt || f->Teil || f->SmDatei || f->PfadeBasis.n != 1) continue;
        const char *bl = h_blatt(A, f->PfadeBasis.e[0]);
        htreffer pm = h_mt(A, bl, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?:elf|bin)$");
        if (!pm.ok) continue;
        const char *stamm = pm.gr[1];
        int t = ohne_kachel_ordner(k, n, dk, dn, bekannt, stamm);
        /* NEU 1.7 (PS5-Test da_Chris86 08.12.2026 23:17, nexHEN: nexHEN-PS5.elf unter Apps, /data/nexHEN unter Sonstiges): "ps5-" vorne UND
         * "-ps5" hinten gehören nicht zum Namen - wie bei payload_gruppen seit 1.0.8. Bis hier nur vorne. Eine Regel für jedes Tool. */
        if (t == -1) { const char *s2 = h_r(A, h_r(A, stamm, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""); if (s2[0] && strcmp(s2, stamm)) { stamm = s2; t = ohne_kachel_ordner(k, n, dk, dn, bekannt, stamm); } }
        if (t >= 0) { zu[d] = t; st[d] = stamm; je = true; }
    }
    if (!je) return;
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (zu[i] >= 0) continue;
        eintrag *h = liste->e[i];
        pl_add(A, &neu, h);
        bool kopf = false;
        for (int o = -1; o <= ORT_USB_LAUFWERK; o++)              /* wie kachel_bloecke: nach Ort, darin in Fundreihenfolge */
            for (int d = 0; d < n; d++) if (zu[d] == i) {
                eintrag *f = liste->e[d];
                bool ort_ok = (f->Ort >= ORT_INTERN && f->Ort <= ORT_USB_LAUFWERK) ? f->Ort == o : o == -1;
                if (!ort_ok) continue;
                if (!kopf) {
                    kopf = true;
                    h->OhneKachel = true;
                    /* Name des Blocks: heißt die Datei genau wie der Ordner, ihre Schreibweise ("nanoDNS" statt "nanodns"), sonst der Ordner */
                    h->BlockName = !strcmp(tool_schluessel(k, st[d]), dk[i]) ? a_kopie(A, st[d]) : dn[i];
                    if (h->Kat != 6) { h->KatHer = h->Kat; h->Kat = 6; }
                }
                f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
                f->Begleit = h;
                if (f->Kat != 6) { f->KatHer = f->Kat; f->Kat = 6; }
                pl_add(A, &neu, f);
            }
    }
    *liste = neu;
}
/* Begleit-Blöcke (pkg_ohne_spiel, payload_gruppen): Kopf zuerst, darunter seine Teile nach Rang (rang(), 0 zuerst), darin nach Ort und
 * in Fundreihenfolge. zu[d] = Index des Kopfs von d (-1 = selbst Kopf oder für sich). */
static void begleit_ordnen(kern *k, pliste *liste, const int *zu, int (*rang)(const eintrag *), int kat_fest)
{
    int n = liste->n;
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (zu[i] >= 0) continue;
        eintrag *h = liste->e[i];
        pl_add(A, &neu, h);
        for (int r = 0; r < 3; r++) for (int o = -1; o <= ORT_USB_LAUFWERK; o++) for (int d = 0; d < n; d++) if (zu[d] == i) {
            eintrag *f = liste->e[d];
            bool ort_ok = (f->Ort >= ORT_INTERN && f->Ort <= ORT_USB_LAUFWERK) ? f->Ort == o : o == -1;
            if (!ort_ok || (rang ? rang(f) : 0) != r) continue;
            f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
            f->Begleit = h;
            int kat = kat_fest ? kat_fest : h->Kat;
            if (f->Kat != kat) { f->KatHer = f->Kat; f->Kat = kat; }
            pl_add(A, &neu, f);
        }
    }
    *liste = neu;
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12, da_Chris86: "Spiel nicht installiert und halt auch zum Aufklappen unten drunter Update und
 * DLCs"): die PKG-Dateien eines Spiels, das gerade nicht installiert ist, stehen als EIN Block "<Spiel> · nicht installiert" unter
 * "Spiele" (eine App unter "Apps"): oben die Installationsdatei, darunter Updates, dann Zusatzinhalte, je nach Speicher. Nur Anzeige
 * (Begleit) - jede Zeile behält ihren eigenen Haken. Ohne Spielnummer bleibt die Datei unter "Sonstiges". */
static int pkg_rang(const eintrag *f) { return f->PkgArt == PKG_SPIEL || f->PkgArt == PKG_APP ? 0 : f->PkgArt == PKG_UPDATE ? 1 : 2; }
/* NEU 1.0.10 (da_Chris86 14.11.2026 19:36, Spider-Man 2: die ps4mount-Daten standen unter Sonstiges, die PKG-Datei unter Spiele - "waere gut,
 * wenn alles seine Ordnung haette"): die Daten je Kennung in /system_data (ps4mount, Web-Zwischenspeicher, kern_suche.c "auch ausserhalb der
 * festen Zonen"), die zu keiner Kachel gehoeren, stehen im Block "<Spiel> - nicht installiert" mit derselben Kennung - wie bei einer
 * Kachel. Nur Anzeige (Begleit): eigener Haken, Art bleibt Rest (KatHer). Nur wenn ALLE Pfade genau <Ort>/<Kennung> sind. */
/* NEU 1.9 (da_Chris86 19.12.2026, Testkonsole .102: "01.01.1980 ... ein sehr wichtiger Hinweis auf die Struktur des Datensystems"): Sonys
 * Systembereiche (/system_ex) kommen ab Werk bzw. mit dem Systemupdate als fertiges Abbild - jede Datei trägt dort den Nullpunkt der exFAT-Uhr,
 * den 01.01.1980. Ein echtes Datum heißt: erst auf der Konsole geschrieben (die nexHEN-Symbole: 13.12.2026). Kein Beweis allein (Sony legt
 * selbst Ordner wie DeviceIdHashSalts an), aber ein zweites Schloss und eine Spur fürs Protokoll. 1 = echtes Datum, 0 = Nullpunkt, -1 = unklar */
static int sys_zeit(kern *k, const char *p)
{
    antwort r = k->S->z->befehl(k->S->z, k->a, BEF_STAT_FRAGE, p);
    char art = 0; long long g = 0, zeit = 0; unsigned m = 0, u = 0, gi = 0;
    if (r.code != 200 || !r.text || sscanf(r.text, "200 %c %lld %o %u %u %lld", &art, &g, &m, &u, &gi, &zeit) != 6) return -1;
    if (art != 'f') return 0;   /* P3-8: nur eine gewöhnliche Datei zählt - ein Ordner wird nie als Symbol angeboten/gelöscht */
    return zeit > 315532800LL + 2 * 86400LL ? 1 : 0;   /* 01.01.1980 + 2 Tage (Zeitzone) */
}
/* nur Auskunft: Dateien unter /system_ex mit echtem Datum ins Protokoll (k->SCHUTZ.sys_datiert, höchstens 300) - nie angeboten */
static void sys_datiert_suchen(kern *k, const char *ordner, int tiefe)
{
    if (tiefe > 12 || k->SCHUTZ.sys_datiert.n >= 300) return;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, ordner, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) return;
    for (int i = 0; i < l->n && k->SCHUTZ.sys_datiert.n < 300; i++) {
        const datei *d = &l->e[i];
        if (d->ist_link || !d->name || !*d->name) continue;
        const char *p = VERB(k->a, ordner, "/", d->name);
        if (d->ist_ordner) { if (strcmp(p, "/system_ex/app") != 0) sys_datiert_suchen(k, p, tiefe + 1); }   /* P3-7: /system_ex/app = Einhängeorte der Apps/Spiele und der eigenen App - nicht hinein (sonst füllen Spieldateien die Liste) */
        else if (sys_zeit(k, p) == 1) sl_add(k->a, &k->SCHUTZ.sys_datiert, p);
    }
}
static bool pkg_rest_von(const eintrag *f, const char *id)
{
    static const char *const ORTE[] = { "/system_data/httpcache/nobackup/", "/system_data/ps4mount/app/", "/system_data/ps4mount/patch/", "/system_data/ps4mount/stage/",
                                        "/system_data/krakenmount/app/" };   /* NEU 1.9 */
    if (!id || f->PkgArt || f->ToolKachel || f->Begleit || f->Gesperrt || f->Jailbreak || f->Kachel || f->Teil || f->SmDatei || f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        const char *q = f->PfadeBasis.e[j]; bool ok = false;
        for (int o = 0; o < 5 && !ok; o++) { size_t l = strlen(ORTE[o]); if (!strncmp(q, ORTE[o], l) && !strcmp(q + l, id)) ok = true; }
        if (!ok) return false;
    }
    return true;
}
static void pkg_ohne_spiel(kern *k, pliste *liste)
{
    int n = liste->n, m;
    if (n == 0) return;
    const char **sch = a_hole(A, sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) {
        eintrag *f = liste->e[i]; sch[i] = NULL;
        if (f->PkgArt && f->PkgId && !f->ToolKachel && !f->Begleit && !f->Gesperrt) sch[i] = f->PkgId;
    }
    int *ix = pkg_sortiert(k, sch, n, &m), *zu = a_hole(A, sizeof(int) * (size_t)n);
    for (int i = 0; i < n; i++) zu[i] = -1;
    if (m == 0) return;
    for (int a = 0; a < m; ) {
        int b = a; while (b < m && !strcmp(sch[ix[a]], sch[ix[b]])) b++;
        int h = ix[a];   /* Kopf: die Installationsdatei (bzw. das erste Update), bei mehreren die zuerst gefundene */
        for (int j = a; j < b; j++) { eintrag *g = liste->e[ix[j]], *x = liste->e[h]; if (pkg_rang(g) < pkg_rang(x) || (pkg_rang(g) == pkg_rang(x) && ix[j] < h)) h = ix[j]; }
        const char *titel = NULL; bool app = false;
        for (int j = a; j < b; j++) { eintrag *g = liste->e[ix[j]]; if (g->PkgArt == PKG_APP) app = true; if (!titel && pkg_rang(g) == 0 && g->PkgTitel && g->PkgTitel[0]) titel = g->PkgTitel; }
        for (int j = a; j < b && !titel; j++) { eintrag *g = liste->e[ix[j]]; if (g->PkgTitel && g->PkgTitel[0]) titel = g->PkgTitel; }
        if (!titel) { int art = 3; const char *t = name_belegt(k, sch[ix[a]], &art); if (art <= 2 && t && t[0]) titel = t; }   /* bekannter Name zur Nummer */
        eintrag *kf = liste->e[h];
        kf->PkgOhneSpiel = true;
        kf->BlockName = VERB(A, titel ? titel : kf->PkgId, T(" · nicht installiert", " · not installed"));
        kf->PkgOhneTitel = titel ? titel : kf->PkgId;   /* NEU 2.0 (.43 26.12.2026): derselbe Name ohne Zusatz - für die Kachel (kern_reiter.c) */
        int kat = app ? 6 : 1;
        if (kf->Kat != kat) { kf->KatHer = kf->Kat; kf->Kat = kat; }
        for (int j = a; j < b; j++) if (ix[j] != h) zu[ix[j]] = h;
        for (int i = 0; i < n; i++) if (zu[i] < 0 && i != h && !sch[i] && pkg_rest_von(liste->e[i], sch[ix[a]])) zu[i] = h;   /* NEU 1.0.10 (19:36) */
        a = b;
    }
    begleit_ordnen(k, liste, zu, pkg_rang, 0);
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, da_Chris86 17:47: "das soll schon sauber geordnet sein, unabhängig, ob es installiert ist oder nicht"):
 * mehrere Programmdateien (ELF/BIN) desselben Tools, das weder eine Kachel noch einen Daten-Ordner hat (z. B. BFpilot_v0.4.4.elf und
 * BFpilot_v0.4.9-pre.elf auf dem USB-Laufwerk), stehen als EIN Block mit dem Namen des Tools unter "Apps". Derselbe heißt: gleicher Name
 * ohne Version, ohne "ps5-" vorne und "-ps5" hinten. Nur Anzeige (Begleit), jede Datei behält ihren eigenen Haken. */
static const char *payload_stamm_a(arena *a, const eintrag *f)
{
    if (f->PfadeBasis.n != 1) return NULL;
    const char *bl = strrchr(f->PfadeBasis.e[0], '/');
    htreffer pm = h_mt(a, bl ? bl + 1 : f->PfadeBasis.e[0], "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|bin)$");
    return pm.ok ? pm.gr[1] : NULL;
}
static const char *payload_stamm(kern *k, const eintrag *f) { return payload_stamm_a(A, f); }
static void payload_gruppen(kern *k, pliste *liste)
{
    int n = liste->n, m;
    if (n == 0) return;
    const char **sch = a_hole(A, sizeof(char *) * (size_t)n), **stn = a_hole(A, sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) {
        eintrag *f = liste->e[i]; sch[i] = stn[i] = NULL;
        if ((f->Kat != 5 && f->Kat != 6) || f->ToolKachel || f->Begleit || f->OhneKachel || f->KachelId || f->Kachel || f->Jailbreak || f->Gesperrt
            || f->Teil || f->SmDatei || f->PkgArt) continue;
        const char *st = payload_stamm(k, f);
        if (!st) continue;
        st = h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", "");
        const char *s = tool_schluessel(k, st);
        if (strlen(s) >= 3) { sch[i] = s; stn[i] = st; }
    }
    int *ix = pkg_sortiert(k, sch, n, &m), *zu = a_hole(A, sizeof(int) * (size_t)n);
    for (int i = 0; i < n; i++) zu[i] = -1;
    bool je = false;
    for (int a = 0; a < m; ) {
        int b = a; while (b < m && !strcmp(sch[ix[a]], sch[ix[b]])) b++;
        if (b - a >= 2) {
            int h = ix[a];   /* der Kopf: die zuerst gefundene Datei (ix ist in Fundreihenfolge sortiert) */
            eintrag *kf = liste->e[h];
            kf->OhneKachel = true; kf->BlockName = stn[h];   /* Name ohne Version, ohne "ps5-" ("web-file-manager", "BFpilot") */
            if (kf->Kat != 6) { kf->KatHer = kf->Kat; kf->Kat = 6; }
            for (int j = a + 1; j < b; j++) zu[ix[j]] = h;
            je = true;
        }
        a = b;
    }
    if (je) begleit_ordnen(k, liste, zu, NULL, 6);
}
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: "Spectrum Library · nicht installiert" stand mit Buchstaben unter Spiele, das Programm
 * SpectrumLibrary mit Bild unter Apps): ein Block "<Name> · nicht installiert" (PKG-Dateien ohne installiertes Spiel, pkg_ohne_spiel) gehört
 * zu dem Programm ohne Kachel mit genau diesem Namen - gleicher Schlüssel wie tools_ohne_kachel und payload_gruppen ("Spectrum Library" =
 * "SpectrumLibrary"), Kopf eines Blocks ohne Kachel oder eine einzelne Programmdatei. Nur bei genau EINEM passenden Programm (nicht raten).
 * Dann steht alles in einem Block unter Apps, mit dem Bild des Programms. Nur Anzeige (Begleit) - jede Zeile behält ihren eigenen Haken. */
/* NEU 1.5 (PS5-Test da_Chris86 03.12.2026: „CheatRunner · nicht installiert“ stand unter Spiele, obwohl die Datei cheatrunner-tile.pkg in
 * CheatRunners eigenem Ordner /user/data/cheatrunner liegt - „die kommt in Cheatrunner rein“): eine PKG-Datei ohne installiertes Spiel, die
 * im Daten-Ordner eines Programms unter /user/data liegt, gehört in dessen Block unter Apps - nur wenn genau EIN Block unter Apps ganz in
 * diesem Ordner liegt (nicht raten; unbekannte Ordner stehen unter Sonstiges und zählen nicht). Index des Blocks oder -1. */
static int pkg_im_ordner(kern *k, pliste *liste, int n, int i, const int *zu)
{
    eintrag *p = liste->e[i];
    if (p->PfadeBasis.n != 1) return -1;
    htreffer m = h_mt(A, p->PfadeBasis.e[0], "^(/user/data/[^/]+)/");
    if (!m.ok) return -1;
    const char *o = m.gr[1]; size_t lo = strlen(o);
    int t1 = -1, anz = 0;
    for (int t = 0; t < n; t++) {
        eintrag *g = liste->e[t];
        if (t == i || zu[t] >= 0 || g->Begleit || g->Jailbreak || g->Gesperrt || g->PkgArt || g->SmDatei || g->Kat != 6 || g->PfadeBasis.n < 1) continue;
        bool alle = true;
        for (int j = 0; j < g->PfadeBasis.n && alle; j++) { const char *q = g->PfadeBasis.e[j]; if (strncmp(q, o, lo) != 0 || (q[lo] && q[lo] != '/')) alle = false; }
        if (alle) { t1 = t; anz++; }
    }
    return anz == 1 ? t1 : -1;
}
static void pkg_zum_programm(kern *k, pliste *liste)
{
    int n = liste->n;
    if (n == 0) return;
    const char *nz = T(" · nicht installiert", " · not installed"); size_t lz = strlen(nz);
    int *zu = a_hole(A, sizeof(int) * (size_t)n); bool je = false;
    for (int i = 0; i < n; i++) zu[i] = -1;
    for (int i = 0; i < n; i++) {
        eintrag *p = liste->e[i];
        if (!p->PkgOhneSpiel || p->Begleit || !p->BlockName || p->Gesperrt || zu[i] >= 0) continue;
        size_t lb = strlen(p->BlockName);
        if (lb <= lz || strcmp(p->BlockName + lb - lz, nz) != 0) continue;
        const char *s = tool_schluessel(k, a_kopie_n(A, p->BlockName, lb - lz));
        if (strlen(s) < 4) continue;
        int t1 = -1, anz = 0; const char *st1 = NULL;
        for (int t = 0; t < n; t++) {
            eintrag *g = liste->e[t];
            if (t == i || zu[t] >= 0 || g->Begleit || g->ToolKachel || g->KachelId || g->Kachel || g->Jailbreak || g->Gesperrt || g->PkgArt || g->Teil
                || g->SmDatei || g->Kat != 6) continue;
            const char *gs = NULL, *st = NULL;
            if (g->OhneKachel && g->BlockName) gs = tool_schluessel(k, g->BlockName);
            else if ((st = payload_stamm(k, g))) { st = h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""); gs = tool_schluessel(k, st); }
            if (gs && !strcmp(gs, s)) { if (t1 < 0) { t1 = t; st1 = st; } anz++; }
        }
        bool im_ordner = false;
        if (anz != 1) {   /* NEU 1.5: kein Programm dieses Namens - liegt die Datei im Daten-Ordner eines Programms? (pkg_im_ordner) */
            t1 = pkg_im_ordner(k, liste, n, i, zu);
            if (t1 < 0) continue;
            im_ordner = true;
        }
        eintrag *h = liste->e[t1];
        if (!im_ordner && !h->OhneKachel) { h->OhneKachel = true; h->BlockName = st1; }   /* eine einzelne Programmdatei wird Kopf ihres Blocks */
        p->BlockName = NULL; p->PkgOhneSpiel = false; p->PkgOhneTitel = NULL;
        zu[i] = t1;
        for (int c = 0; c < n; c++) if (((eintrag *)liste->e[c])->Begleit == p) zu[c] = t1;   /* Updates, Zusatzinhalte und Reste des PKG-Blocks */
        je = true;
    }
    if (!je) return;
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (zu[i] >= 0) continue;
        int hi = i; eintrag *h = liste->e[hi];
        pl_add(A, &neu, h);
        bool hat = false;
        for (int d = 0; d < n && !hat; d++) if (zu[d] == hi) hat = true;
        if (!hat) continue;
        while (i + 1 < n && zu[i + 1] < 0 && ((eintrag *)liste->e[i + 1])->Begleit == h) pl_add(A, &neu, liste->e[++i]);   /* seine Teile bleiben vorn */
        for (int d = 0; d < n; d++) if (zu[d] == hi) {
            eintrag *f = liste->e[d];
            if (!f->Begleit) { f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis); }
            f->Begleit = h;
            if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
            pl_add(A, &neu, f);
        }
    }
    *liste = neu;
}
/* NEU 1.0.8 (Arbeitsplan 2.4, PLAN_1.0.8 Punkt 9, Anlass Nutzerfrage 04.11.2026): dasselbe Spiel mehr als einmal auf der Konsole -
 * installiert an zwei Orten (z. B. intern und auf der M.2, ein PS4-Spiel nach einer Neuinstallation), installiert und zusätzlich als
 * Spieldatei (Abbild), oder zwei Spieldateien. Bis 1.0.7 standen die Kopien als getrennte Zeilen da, ohne Hinweis. Jetzt kennt jede Kopie
 * die anderen (Doppelt), die Zeile sagt z. B. "doppelt: auch installiert auf der M.2-SSD" (kern_art.c kern_doppelt_text). Nur Anzeige:
 * was gelöscht wird, ändert sich nicht (gemeinsame Lizenz und Kachel-Infos bleiben geschützt, solange eine Kopie bleibt - kern_ps4.c).
 * Installationsdateien (PKG) zählen nicht als Kopie, sie stehen schon unter ihrem Spiel. Jailbreak-Einstiege bleiben außen vor. */
/* NEU 1.0.10 (da_Chris86 12.11.2026 06:48, Liste auf der PS5: garlic-savemgr.instance.lock stand als "Inhalt unklar" unter Sonstiges):
 * eine Datei direkt in /user/data, die heißt wie ein Payload ohne Kachel (Name ohne alle Endungen = Name der ELF-Datei ohne Version),
 * gehört zu ihm - Sperr-, Protokoll- und Einstellungsdateien, die ein Payload neben sich legt. Sie steht im Block des Payloads (bzw. des
 * Daten-Ordners, unter dem er schon steht). Nur bei genau EINEM passenden Block (nicht raten), nur Anzeige (Begleit) - jede Zeile behält
 * ihren eigenen Haken. Steht der Payload unter einer Kachel, regelt das kachel_bloecke. */
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026 18:16: "AM-PR Studio war doch zu einer Kachel zugeordnet ... PS4 Mount hat unter Apps wieder
 * 2 Einträge"): Reste, die allein unter Apps stehen, obwohl klar ist, wem sie gehören - zwei Fälle, beide nur ANZEIGE (Begleit, jede Zeile
 * behält ihren eigenen Haken, beim Löschen hängt nichts daran):
 *  1. ein Daten-Ordner aus der festen Liste (TOOL_ALIAS, z. B. /data/AMPRStudio = LZ4 Game Compressor LZGC50001), dessen Kachel fehlt: er
 *     steht unter der Programmdatei, die diese Kennung in sich trägt (gelesen wie die Spuren, spur_text) - nur bei genau EINER solchen Datei;
 *  2. ps4mount-Daten einer nicht mehr installierten App ("ps4mount – Daten einer nicht mehr installierten App", Entscheidung 22.11.2026:
 *     "das kann ruhig da rein, wo es zugeordnet war"): im Block von ps4mount (Kachel PMNT00001, Block "ps4mount" ohne Kachel oder die
 *     einzelne ps4mount.elf) - nur bei genau EINEM solchen Block. */
static bool spur_datei(kern *k, const char *p, spur *sp)
{
    const char *o = h_eltern(A, p), *bl = h_blatt(A, p);
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    long long gr = -1;
    for (int i = 0; l && i < l->n; i++) if (!l->e[i].ist_ordner && !l->e[i].ist_link && !strcmp(l->e[i].name, bl)) gr = S_GR(k->S, p, &l->e[i]);
    if (gr <= 0 || gr > (long long)SPUR_DATEI_MAX) return false;
    spur_lesen st = { k, sp, malloc(BELEG_STUECK + SPUR_REST), 0, 0, false };
    if (!st.b) return false;
    volatile int r = -1;
    VERSUCHE { r = s_stuecke(k->S, p, BELEG_STUECK, spur_weiter, &st); }
    FANGE { free(st.b); st.b = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
    if (st.abbruch) { free(st.b); wirf(AUSN_ABBRUCH, ""); }
    bool ok = r == 1 && st.gelesen == (unsigned long long)gr;
    if (ok && st.rn) spur_text(k, st.b, st.rn, sp, st.gelesen > st.rn ? 1 : 0, true);
    free(st.b);
    return ok && !sp->voll && !sp->fehler;
}
static bool rest_frei(const eintrag *f)
{
    return !(f->Begleit || f->ToolKachel || f->KachelId || f->Kachel || f->OhneKachel || f->Jailbreak || f->Gesperrt || f->Teil || f->SmDatei
             || f->PkgArt || f->Erkannt || f->RepoName || f->StoreTeil || f->Kat != 6 || f->PfadeBasis.n < 1);
}
static bool ps4m_rest(const eintrag *f)
{
    for (int j = 0; j < f->PfadeBasis.n; j++)
        if (!h_m(f->PfadeBasis.e[j], "(?-i)^/system_data/ps4mount/(?:app|patch|stage|addcont)/[A-Z]{4}\\d{5}$")
            && !h_m(f->PfadeBasis.e[j], "(?-i)^/user/data/ps4mount/[^/]*[A-Z]{4}\\d{5}[^/]*$")) return false;
    return true;
}
static bool prog_einzeln(kern *k, const eintrag *g)
{
    return g->Kat == 6 && g->PfadeBasis.n == 1 && !g->Begleit && !g->ToolKachel && !g->KachelId && !g->Kachel && !g->Gesperrt && !g->Jailbreak
           && !g->Teil && !g->PkgArt && !g->SmDatei && !g->RepoName && payload_stamm(k, g);
}
static const char *prog_name(kern *k, const eintrag *g)
{
    const char *st = payload_stamm(k, g);
    return st ? h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", "") : NULL;
}
static void reste_ohne_kachel(kern *k, pliste *liste)
{
    int n = liste->n;
    if (n == 0) return;
    int *zu = a_hole(A, sizeof(int) * (size_t)n); bool je = false;
    bool *verm = a_hole(A, sizeof(bool) * (size_t)n);   /* Codex-Prüfung 583: Zuordnung nur über die Spur der Programmdatei */
    for (int i = 0; i < n; i++) { zu[i] = -1; verm[i] = false; }
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (!rest_frei(f)) continue;
        bool kopf = false;
        for (int e = 0; e < n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->Begleit == f || g->ToolKachel == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
        if (kopf) continue;
        int t = -1, anz = 0;
        if (ps4m_rest(f)) {
            for (int e = 0; e < n; e++) {
                eintrag *g = liste->e[e]; bool ja = false;
                if (g == f || zu[e] >= 0 || g->Gesperrt || g->Jailbreak || g->Begleit || g->ToolKachel) continue;
                if (g->Kachel && g->KachelId && !strcmp(g->KachelId, "PMNT00001")) ja = true;
                else if (g->OhneKachel && g->BlockName && !strcmp(tool_schluessel(k, g->BlockName), "ps4mount")) ja = true;
                else if (prog_einzeln(k, g) && !g->OhneKachel && !strcmp(tool_schluessel(k, prog_name(k, g)), "ps4mount")) ja = true;
                if (ja) { t = e; anz++; }
            }
        } else if (f->ToolOrdner || f->PfadeBasis.n == 1) {   /* Codex-Prüfung 580 (P3): auch ein aufgeteilter Ordner (ToolOrdner) */
            htreffer m = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
            const char *id = m.ok ? tool_alias_kennung(k, m.gr[1]) : NULL;
            const char *on = m.ok ? m.gr[1] : "";   /* Codex-Prüfung 581 (P2): genau dieser Ordnername, nicht nur derselbe Schlüssel */
            bool kachel = false;
            for (int e = 0; id && e < n && !kachel; e++) { const eintrag *g = liste->e[e]; if (g->KachelId && !strcmp(g->KachelId, id)) kachel = true; }
            if (id && !kachel)
                for (int e = 0; e < n && anz < 2; e++) {
                    eintrag *g = liste->e[e];
                    if (g == f || zu[e] >= 0 || !prog_einzeln(k, g)) continue;
                    spur sp; memset(&sp, 0, sizeof sp);
                    if (!spur_datei(k, g->PfadeBasis.e[0], &sp) || !h_hat(&sp.ids, id)) continue;
                    /* Codex-Prüfung 580 (P2): nur ein starker Beleg - das Programm nennt den Ordner selbst (/data/<Ordner>/...) und trägt
                     * genau EINE Kennung der festen Liste (ein Programm, das mehrere Apps aufzählt, gilt für keine) */
                    int fest = 0; bool nennt = false;
                    for (int q = 0; TOOL_ALIAS[q][0]; q++) if (h_hat(&sp.ids, TOOL_ALIAS[q][0])) fest++;
                    for (int q = 0; q < sp.daten.n && !nennt; q++) if (!strcmp(sp.daten.e[q], on)) nennt = true;
                    if (fest == 1 && nennt) { t = e; anz++; verm[d] = true; }
                }
        }
        if (anz == 1) { zu[d] = t; je = true; }
    }
    if (!je) return;
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (zu[i] >= 0) continue;
        int hi = i; eintrag *h = liste->e[hi];
        pl_add(A, &neu, h);
        bool hat = false;
        for (int d = 0; d < n && !hat; d++) if (zu[d] == hi) hat = true;
        if (!hat) continue;
        while (i + 1 < n && zu[i + 1] < 0 && schluss_kopf(liste->e[i + 1]) == h) pl_add(A, &neu, liste->e[++i]);   /* seine Teile bleiben vorn */
        if (!h->Kachel && !h->OhneKachel) { h->OhneKachel = true; h->BlockName = prog_name(k, h); }   /* einzelne Programmdatei wird Kopf */
        for (int d = 0; d < n; d++) if (zu[d] == hi) {
            eintrag *f = liste->e[d];
            f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
            f->Begleit = h;
            /* Codex-Prüfung 583 (P2): ein Ordner der festen Liste, den nur die Spur einer Programmdatei zuordnet (Text in der
             * Datei, nicht beweisbar), steht beim Programm, wird aber nie über dessen Block-Haken mitgewählt - nur einzeln */
            if (verm[d]) f->Erkannt = true;
            if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
            pl_add(A, &neu, f);
        }
    }
    *liste = neu;
}
static void payload_dateien(kern *k, pliste *liste)
{
    int n = liste->n;
    if (n == 0) return;
    int *zu = a_hole(A, sizeof(int) * (size_t)n);
    const char **pk = a_hole(A, sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) {   /* Programmdateien ohne Kachel und ihr Schlüssel */
        eintrag *f = liste->e[i]; zu[i] = -1; pk[i] = NULL;
        if ((f->Kat != 5 && f->Kat != 6) || f->ToolKachel || f->Erkannt || f->KachelId || f->Kachel || f->Jailbreak || f->Teil || f->SmDatei || f->PkgArt) continue;
        const char *st = payload_stamm(k, f);
        if (!st) continue;
        st = h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", "");
        const char *s = tool_schluessel(k, st);
        if (strlen(s) >= 3) pk[i] = s;
    }
    bool je = false;
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if ((f->Kat != 5 && f->Kat != 6) || f->ToolKachel || f->Begleit || f->OhneKachel || f->KachelId || f->Kachel || f->Jailbreak || f->Gesperrt
            || f->Teil || f->SmDatei || f->PkgArt || f->RepoName || f->HochName || (f->PfadeBasis.n != 1 && !f->ToolOrdner) || payload_stamm(k, f)) continue;
        const char *s = NULL, *s2 = NULL;
        if (f->PfadeBasis.n == 1 && !f->ToolOrdner) {
            htreffer md = h_mt(A, f->PfadeBasis.e[0], "^/user/data/([^/.]{3,})\\.[^/]+$");
            if (md.ok) s = tool_schluessel(k, h_r(A, h_r(A, md.gr[1], "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""));
        }
        /* NEU 1.3 (da_Chris86 21.11.2026 18:26, "gt7patcher.elf" und "gt7p – Einstellungen – gehört zu gt7patcher" standen als zwei Zeilen da:
         * "Wieso ist das nicht eine Kachel?"): ein Daten-Ordner /user/data/<Ordner>, den ein Programm als seinen eigenen nennt (Rezept bzw.
         * bekannte App - kern_bekannte_app, derselbe Beleg wie der Text "gehört zu ..."), steht im Block der Programmdatei, die so heißt. */
        if (!s) {
            htreffer mo = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
            /* Prüfung 693 (P3-3): zuerst das Programm, das ihn laut Rezept als eigenen hat (auch anders benannt, z. B. zt_lpz.elf), dann der
             * Listenname - sonst passte ein PROG_DATEN-Ordner nur zu einer Programmdatei, die genau wie der Listenname heißt */
            /* Prüfung 694 (P3-1): passt der Rezept-Name zu keiner Programmdatei (Programm im Kennungs-Ordner einer Kachel, eboot.bin ...), gilt
             * wie bis 19bec68f der Listenname - zweiter Schlüssel s2 */
            const char *pn = NULL, *pl = NULL;
            if (mo.ok && !name_ist_datei(mo.gr[1]) && !h_gleich(mo.gr[1], "homebrew")) { pn = rezept_programm(mo.gr[1]); pl = kern_bekannte_app(mo.gr[1], NULL, NULL); if (!pn || !pn[0]) { pn = pl; pl = NULL; } }
            if (pn && pn[0]) s = tool_schluessel(k, h_r(A, h_r(A, pn, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""));
            if (pl && pl[0]) s2 = tool_schluessel(k, h_r(A, h_r(A, pl, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""));
        }
        int ziel = -1; bool zwei = false;
        for (int v = 0; v < 2 && ziel < 0 && !zwei; v++) {
            const char *sv = v == 0 ? s : s2;
            if (!sv || strlen(sv) < 3) continue;
            for (int e = 0; e < n; e++) {
                if (!pk[e] || strcmp(pk[e], sv) != 0) continue;
                eintrag *g = liste->e[e];
                eintrag *h = g->Begleit ? g->Begleit : g;
                int hi = -1;
                for (int x = 0; x < n; x++) if (liste->e[x] == h) { hi = x; break; }
                if (hi < 0) continue;
                if (ziel < 0) ziel = hi; else if (ziel != hi) zwei = true;
            }
        }
        if (ziel < 0 || zwei) continue;
        eintrag *h = liste->e[ziel];
        if (!h->OhneKachel) {   /* eine einzelne Programmdatei wird Kopf ihres Blocks (wie payload_gruppen) */
            const char *st = payload_stamm(k, h);
            h->OhneKachel = true; h->BlockName = st ? h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", "") : h->BlockName;
            if (h->Kat != 6) { h->KatHer = h->Kat; h->Kat = 6; }
        }
        zu[d] = ziel; je = true;
    }
    if (je) begleit_ordnen(k, liste, zu, NULL, 6);
}
/* NEU 1.0.10 (da_Chris86 13.11.2026 00:11: "Shadowmount ... /data/pldmgr/payloads/repo/shadowmountplus@e8cce5d1 - angezeigt wird nur
 * die USB-Datei", 00:12: "bei allen ... die auf dem USB-Stick und in dem Ordner liegen"): ein Payload-Verwalter legt jedes Programm, das
 * er aus einer Quelle lädt, in einen eigenen Ordner /user/data/<Verwalter>/payloads/repo/<Programm>@<Quelle> (Programmdatei und meta.json;
 * Quellcode itsPLK/ps5-payload-manager slot.c slot_repo_key). Er bewahrt es nur auf - seine eigene Deinstallation löscht genau diesen Ordner
 * (slot.c slot_delete_unlocked). Zeigt PS5 Cleanup dasselbe Programm schon an - als Kachel, als Programmdatei auf einem Speicher oder als
 * Daten-Ordner unter /user/data, gleicher Name ohne Version und ohne "ps5-" -, steht die heruntergeladene Kopie als eigene Zeile in dessen
 * Block (nur Anzeige wie payload_dateien: Begleit, jede Zeile behält ihren eigenen Haken). Sonst bleibt sie beim Verwalter wie bisher.
 * Für jeden Verwalter mit diesem Aufbau, keine Liste. Was Geschütztes enthält (eine Kopie von PS5 Cleanup), bleibt, wie es ist. */
static const char *ohne_ps5_a(arena *a, const char *s) { return h_r(a, h_r(a, s, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""); }
static const char *ohne_ps5(kern *k, const char *s) { return ohne_ps5_a(A, s); }
static const char *repo_name(kern *k, const char *ordner) { const char *at = strchr(ordner, '@'); return at ? a_kopie_n(A, ordner, (size_t)(at - ordner)) : ordner; }
/* Steht g für das Programm mit dem Schlüssel rk? Kachel (Titel ohne Version oder feste Zuordnung), Programmdatei (Name ohne Version),
 * Daten-Ordner direkt unter /user/data. Nie: Geschütztes, Jailbreak-Einstiege, Spieldateien, PKG-Dateien, Teile eines Spiels, die Ablage
 * eines Verwalters selbst. */
static bool programm_passt_a(kern *k, arena *a, const eintrag *g, const char *rk)   /* F-111: a = Abfall, jeder Eintrag je Programm */
{
    if (g->RepoName || g->HochName || g->Gesperrt || g->Jailbreak || g->SmDatei || g->PkgArt || (g->Teil && strcmp(g->Teil, "Spiel") != 0)) return false;
    if (g->Kachel || (g->KachelId && g->KachelId[0])) {
        if (!g->KachelId || !g->KachelId[0] || !ist_block_kopf(g)) return false;
        const char *ak = tool_alias(g->KachelId);
        if (ak[0] && !strcmp(ak, rk)) return true;
        return !strcmp(tool_schluessel_a(a, ohne_ps5_a(a, titel_ohne_version(k, kopf_titel(k, g, g->KachelId)))), rk);
    }
    const char *p = g->ToolOrdner ? g->ToolOrdner : g->PfadeBasis.n == 1 ? g->PfadeBasis.e[0] : NULL;
    if (!p || h_m(p, "^/user/data/[^/]+/payloads/")) return false;
    const char *st = g->ToolOrdner ? NULL : payload_stamm_a(a, g);
    if (st) return !strcmp(tool_schluessel_a(a, ohne_ps5_a(a, st)), rk);
    htreffer m = h_mt(a, p, "^/user/data/([^/]+)$");
    if (m.ok && !name_ist_datei(m.gr[1]) && !h_gleich(m.gr[1], "homebrew")) return !strcmp(tool_schluessel_a(a, ohne_ps5_a(a, m.gr[1])), rk);
    return false;
}
static bool programm_passt(kern *k, const eintrag *g, const char *rk) { const abfall m = abfall_an(); const bool ja = programm_passt_a(k, m.a, g, rk); abfall_aus(m, A, NULL); return ja; }
/* F-111: liegt pfad unter ordner (oder ist es derselbe, gleich = true)? Ohne den Text "<ordner>/" je Vergleich neu abzulegen */
static bool liegt_unter(const char *pfad, const char *ordner, bool gleich) { const size_t l = strlen(ordner); return !strncmp(pfad, ordner, l) && (pfad[l] == '/' || (gleich && !pfad[l])); }
/* NEU 1.1 (da_Chris86 16.11.2026 17:36: "die ps5 save kachel hat kein bild ... also findet cleanup schlicht keine bilder oder?"): ein
 * Download-Ordner zeigt das Bild seiner Programmdatei - das eigene Bild in der ELF-Datei, sonst das aus dem Katalog des Verwalters
 * (elf_bild_merken: Prüfsumme, dann Name). Nur bei genau EINER Programmdatei im Ordner; gemerkt unter dem Schlüssel des Ordners, wie die
 * Oberfläche es sucht (app.c bild_kennung: kern_elf_bildschluessel des einzigen Pfads). Für jeden Verwalter mit diesem Aufbau gleich. */
static const char *repo_bild(kern *k, const char *cp)   /* NEU 2.0: Name der einen Programmdatei (sonst NULL) */
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, cp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    const datei *e = NULL; int n = 0;
    for (int i = 0; l && i < l->n; i++) if (!l->e[i].ist_ordner && !l->e[i].ist_link && h_m(l->e[i].name, "(?i)\\.(elf|bin)$")) { e = &l->e[i]; n++; }   /* NEU 1.4 (PS5-Test 25.11.2026: etaHEN_2.5B.bin ohne Katalogbild): auch .bin, wie bei hochgeladenen Programmen */
    if (n != 1) return NULL;
    const char *nm = a_kopie(A, e->name);
    const char *p = VERB(A, cp, "/", e->name), *ke = kern_elf_bildschluessel(A, p), *ko = kern_elf_bildschluessel(A, cp);
    elf_bild_merken(k, p, S_GR0(k->S, p, e));
    /* Codex-Prüfung 343 (6): nur ein Bild, das wirklich zu genau dieser Datei gehört (gleicher Schlüssel bei anderem Pfad möglich) */
    const char *von = mt_hat(&k->ELF_BILD_VON, ke) ? (const char *)mt_hole(&k->ELF_BILD_VON, ke) : NULL;
    if (!mt_hat(&k->BILD_ORT, ke) || !von || strcmp(von, p) != 0 || mt_hat(&k->BILD_ORT, ko)) return nm;
    mt_setze(A, &k->BILD_ORT, ko, mt_hole(&k->BILD_ORT, ke));
    mt_setze(A, &k->ELF_BILD_VON, ko, (void *)a_kopie(A, cp));
    return nm;
}
static void repo_ausgliedern(kern *k)
{
    sliste dirs = s_namen(k->S, "/user/data", false);
    for (int d = 0; d < dirs.n; d++) {
        if (h_gleich(dirs.e[d], "homebrew")) continue;
        const char *ro = VERB(A, "/user/data/", dirs.e[d], "/payloads/repo");
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, ro, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        for (int c = 0; l && c < l->n; c++) {
            const char *nm = l->e[c].name;
            if (!l->e[c].ist_ordner || l->e[c].ist_link || nm[0] == '.') continue;   /* nur echte Ordner (Verknüpfung: nie dahinter) */
            const char *id = repo_name(k, nm), *rk = tool_schluessel(k, ohne_ps5(k, id));
            if (strlen(rk) < 3) continue;
            const char *cp = VERB(A, ro, "/", nm), *cz = VERB(A, cp, "/");
            bool geschuetzt = false, passt = false;
            eintrag *schon = NULL;
            for (int i = 0; i < k->bau.n && !geschuetzt; i++) {
                eintrag *f = k->bau.e[i];
                for (int j = 0; j < f->PfadeBasis.n; j++) {
                    const char *q = f->PfadeBasis.e[j];
                    bool drin = !strcmp(q, cp) || txt_beginnt(q, cz), drueber = liegt_unter(cp, q, false);
                    if (f->Gesperrt && (drin || drueber)) geschuetzt = true;
                }
                if (f->PfadeBasis.n == 1 && !strcmp(f->PfadeBasis.e[0], cp)) schon = f;
                if (!passt && programm_passt(k, f, rk)) passt = true;
            }
            /* NEU 1.0.10 (da_Chris86 14.11.2026, Konsolen-Durchsuchung): WelcomeHubActivator lag nur im Ordner des Verwalters und stand nirgends - ein heruntergeladenes Programm
             * bekommt jetzt immer seine eigene Zeile, auch wenn PS5 Cleanup dasselbe Programm sonst nirgends zeigt (es bleibt dann für sich) */
            (void)passt;
            if (geschuetzt) continue;
            if (schon) { if (!schon->Kachel && !(schon->Quelle && schon->Quelle[0])) { schon->RepoName = id; schon->RepoDatei = repo_bild(k, cp); } continue; }
            if (herausloesen(k, cp, VERB(A, dirs.e[d], "/payloads/repo/", id, T("  (heruntergeladen)", "  (downloaded)")))) {
                ((eintrag *)k->bau.e[k->bau.n - 1])->RepoName = id; ((eintrag *)k->bau.e[k->bau.n - 1])->RepoDatei = repo_bild(k, cp);
            }
        }
    }
}
/* Kopf des Blocks, in dem g steht (wie kern_bloecke.c: Kachel, sonst Begleit-Kopf, sonst g selbst) */
static eintrag *repo_block_kopf(eintrag *g)
{
    for (int i = 0; g->ToolKachel && i < 8; i++) g = g->ToolKachel;
    return g->Begleit ? g->Begleit : g;
}
/* NEU 2.0: Kopie f in den Block kopf stellen (nur Anzeige: Begleit, eigener Haken) - unveraendert aus repo_kopien_ordnen, fuer beide Durchgaenge */
static void repo_kopie_setzen(kern *k, pliste *liste, int n, eintrag *f, eintrag *kopf, bool per_spur)
{
        /* Codex-Prüfung 210 (2): ein Programm ohne Kachel, das schon Teile unter sich hat (kachel_bloecke), bleibt mit ihnen in seinem Bereich */
        bool hat_teile = false;
        for (int e = 0; e < n && !hat_teile; e++) if (((eintrag *)liste->e[e])->ToolKachel == kopf || (((eintrag *)liste->e[e])->Erkannt && ((eintrag *)liste->e[e])->Begleit == kopf)) hat_teile = true;   /* Codex-Prüfung 225 */
        if (!kopf->Kachel && !(kopf->KachelId && kopf->KachelId[0]) && !kopf->OhneKachel && !(hat_teile && kopf->Kat == 1 && !kopf->Teil)) {   /* einzelne Programmdatei bzw. Daten-Ordner wird Kopf (wie payload_dateien) */
            const char *st = payload_stamm(k, kopf);
            kopf->OhneKachel = true;
            if (st) kopf->BlockName = ohne_ps5(k, st);
            if (kopf->Kat != 6) { kopf->KatHer = kopf->Kat; kopf->Kat = 6; }
        }
        f->Begleit = kopf;
        /* Codex-Prüfung 585 (P2): wie ein erkannter Daten-Ordner - steht im Block, aber nur einzeln wählbar; der Block-Haken nimmt eine
         * Kopie, die nur ihre Spur zuordnet, nie mit (gleich, wie ein Weg in der Datei aussieht: Verknüpfungen, Sonderzeichen ...) */
        if (per_spur) f->Erkannt = true;
        f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
        if (f->Kat != kopf->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = kopf->Kat; }
}
static void repo_kopien_ordnen(kern *k, pliste *liste)
{
    int n = liste->n; bool je = false;
    bool *zug = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));   /* NEU 1.6: hier zugeordnet (auch selbst Hochgeladenes) */
    for (int r = 0; r < n; r++) zug[r] = false;
    for (int r = 0; r < n; r++) {
        eintrag *f = liste->e[r];
        /* NEU 1.3 (da_Chris86 21.11.2026 18:28, nanoDNS_0.4.elf stand neben dem Block "nanoDNS"): auch selbst Hochgeladenes (HochName) steht im
         * Block des Programms, das so heißt (Name ohne Version) - wie die heruntergeladene Kopie; unter einer Kachel regelt das kachel_bloecke */
        const char *rn = f->RepoName, *rn2 = NULL;
        if (!rn && f->HochName) {
            htreffer hm = h_mt(A, f->HochName, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|bin)$"); if (hm.ok) rn = hm.gr[1];
            /* NEU 1.6 (PS5-Test da_Chris86 06.12.2026: pbc-engine2.elf stand unter Sonstiges): ein hochgeladener ORDNER des Verwalters trägt
             * den Namen, unter dem der Verwalter das Programm führt (meta.json "id") - z. B. payloads/local/pbc-backup-center mit pbc-engine2.elf.
             * Passt die Programmdatei zu nichts, zählt dieser Ordnername (gleiche Regel wie oben: Kachel, Programmdatei, Daten-Ordner). */
            htreffer om = f->PfadeBasis.n == 1 ? h_mt(A, f->PfadeBasis.e[0], "^/user/data/[^/]+/payloads/local/([^/]+)$") : (htreffer){0};
            if (om.ok && !h_m(om.gr[1], "(?i)\\.(elf|bin)$")) rn2 = om.gr[1];
        }
        if ((!rn && !rn2) || f->ToolKachel || f->Begleit || f->Jailbreak || f->Gesperrt) continue;
        eintrag *kopf = NULL; bool zwei = false, ueber_erkannt = false;
        const char *namen[2] = { rn, rn2 };
        for (int v = 0; v < 2 && !kopf && !zwei; v++) {
            if (!namen[v]) continue;
            const char *rk = tool_schluessel(k, ohne_ps5(k, namen[v]));
            if (strlen(rk) < 3) continue;
            ueber_erkannt = false;
            for (int e = 0; e < n; e++) {
                eintrag *g = liste->e[e];
                if (e == r || !programm_passt(k, g, rk)) continue;
                eintrag *h = repo_block_kopf(g);
                if (g->Erkannt) ueber_erkannt = true;   /* Codex-Prüfung 586 (P2): der Namenstreffer hängt selbst nur über eine Spur am Block */
                if (!kopf) kopf = h; else if (kopf != h) zwei = true;
            }
        }
        /* NEU 1.1 (da_Chris86 16.11.2026 17:22): passt kein Name, die Spur im heruntergeladenen Programm (spur_von) - auch zu einer
         * Kachel im Bereich Jailbreak (WebKit Autoloader); die Kopie behält ihren eigenen Haken wie jede heruntergeladene Kopie */
        bool per_spur = ueber_erkannt;   /* Codex-Prüfung 585/586 (P2): nur über Text in einer Programmdatei zugeordnet - nicht beweisbar */
        if (!kopf && !zwei && f->RepoName && f->PfadeBasis.n == 1) { eintrag *sg = spur_von(k, liste, f->PfadeBasis.e[0], f); if (sg) { kopf = repo_block_kopf(sg); per_spur = true; } }
        if (!kopf || zwei || kopf == f || kopf->RepoName || kopf->HochName) continue;   /* nicht eindeutig: bleibt für sich (nicht raten) */
        repo_kopie_setzen(k, liste, n, f, kopf, per_spur); zug[r] = true;
        je = true;
    }
    /* NEU 2.0 (da_Chris86 26.12.2026 22:29, Konsole .43: "etaHEN_2.5B.bin" und "pldmgr/payloads/repo/etahen" als zwei Kacheln nebeneinander -
     * "eine Kachel, und wenn es 3, 4 Kopien sind, dann sind diese Kopien in der Kachel mit drin"): 1.0.10-Regel unveraendert (gleicher Name ohne
     * Version und ohne "ps5-"), nur EIN Ort mehr, an dem PS5 Cleanup das Programm schon zeigt: die von dir hochgeladene Programmdatei beim
     * Verwalter (payloads/local, HochName). Erst NACH dem ersten Durchgang und nur fuer Downloads, die sonst nirgends hingehoeren - eine Kachel,
     * eine Programmdatei auf einem Speicher oder ein Daten-Ordner gehen weiter vor; steht die hochgeladene Datei selbst schon in einem Block,
     * kommt der Download in denselben. Mehrdeutig: bleibt fuer sich. */
    for (int r = 0; r < n; r++) {
        eintrag *f = liste->e[r];
        if (!f->RepoName || zug[r] || f->Begleit || f->ToolKachel || f->Jailbreak || f->Gesperrt || f->PfadeBasis.n != 1) continue;
        const char *rk = tool_schluessel(k, ohne_ps5(k, f->RepoName));
        if (strlen(rk) < 3) continue;
        eintrag *kopf = NULL; bool zwei = false;
        for (int e = 0; e < n && !zwei; e++) {
            eintrag *g = liste->e[e];
            if (e == r || !g->HochName || g->RepoName || g->Gesperrt || g->Jailbreak || !kern_selbst_hochgeladen(g)) continue;
            htreffer hm = h_mt(A, g->HochName, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|bin)$");
            htreffer om = g->PfadeBasis.n == 1 ? h_mt(A, g->PfadeBasis.e[0], "^/user/data/[^/]+/payloads/local/([^/]+)$") : (htreffer){0};
            bool passt = (hm.ok && !strcmp(tool_schluessel(k, ohne_ps5(k, hm.gr[1])), rk))
                      || (om.ok && !h_m(om.gr[1], "(?i)\\.(elf|bin)$") && !strcmp(tool_schluessel(k, ohne_ps5(k, om.gr[1])), rk));
            if (!passt) continue;
            eintrag *h = repo_block_kopf(g);
            if (!kopf) kopf = h; else if (kopf != h) zwei = true;
        }
        if (!kopf || zwei || kopf == f || kopf->RepoName) continue;
        repo_kopie_setzen(k, liste, n, f, kopf, false); zug[r] = true; je = true;
    }
    if (!je) return;
    /* jede zugeordnete Kopie hinter den letzten Teil ihres Blocks */
    pliste rest = {0}, neu = {0};
    for (int i = 0; i < n; i++) { eintrag *f = liste->e[i]; if (!((f->RepoName && f->Begleit) || zug[i])) pl_add(A, &rest, f); }
    bool *dran = a_hole(A, sizeof(bool) * (size_t)n);
    for (int i = 0; i < n; i++) dran[i] = false;
    for (int i = 0; i < rest.n; i++) {
        eintrag *x = rest.e[i], *hx = repo_block_kopf(x);
        pl_add(A, &neu, x);
        if (i + 1 < rest.n && repo_block_kopf(rest.e[i + 1]) == hx) continue;
        for (int r = 0; r < n; r++) { eintrag *f = liste->e[r]; if (!dran[r] && ((f->RepoName && f->Begleit) || zug[r]) && f->Begleit == hx) { pl_add(A, &neu, f); dran[r] = true; } }
    }
    for (int r = 0; r < n; r++) { eintrag *f = liste->e[r]; if (!dran[r] && ((f->RepoName && f->Begleit) || zug[r])) pl_add(A, &neu, f); }   /* Kopf nicht gefunden: hinten anhängen */
    *liste = neu;
}
static const char *kopie_kennung(kern *k, const eintrag *f)
{
    if (f->Jailbreak || f->PfadeBasis.n == 0) return NULL;
    if (ist_teil(f, "Spiel") && !(f->Quelle && f->Quelle[0])) return kopf_kennung(f);              /* installiert */
    if (f->SmDatei) return f->SmKachel && f->SmKachel->KachelId && f->SmKachel->KachelId[0] ? f->SmKachel->KachelId : NULL;   /* Spieldatei einer ShadowMount-Kachel */
    if (f->Art == ART_ABBILD && f->PfadeBasis.n == 1) {                                            /* Spieldatei ohne Kachel: Nummer im Dateinamen */
        htreffer m = h_mt(A, h_blatt(A, f->PfadeBasis.e[0]), "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
        return m.ok ? m.gr[1] : NULL;
    }
    return NULL;
}
/* Codex-Prüfung 73: eine installierte Kopie zählt nur, wenn ihr App-Ordner das Spiel wirklich enthält (app.pkg - PS4 und PS5 - oder
 * eboot.bin). Ein leerer Installationsrest neben einer echten Installation ist keine zweite Kopie - sonst stimmte der Satz "Löschst du
 * nur eine Kopie, bleibt die andere" nicht. Gelesen wird nur die Ordnerliste, und nur bei Spielen, die mehr als einmal vorkommen. */
static bool kopie_echt(kern *k, const eintrag *f, const char *id)
{
    if (!ist_teil(f, "Spiel") || (f->Quelle && f->Quelle[0])) return true;   /* Spieldatei: die Datei selbst ist die Kopie */
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        const char *p = f->PfadeBasis.e[j], *b = strrchr(p, '/');
        if (!b || strcmp(b + 1, id) != 0 || !h_m(p, "(^|/)user/app/[^/]+$")) continue;
        dliste *l = s_liste(k->S, p, false);
        if (!l) return false;
        for (int i = 0; i < l->n; i++) if (!l->e[i].ist_ordner && !l->e[i].ist_link && (txt_gleich_ci(l->e[i].name, "app.pkg") || txt_gleich_ci(l->e[i].name, "eboot.bin"))) return true;
        return false;
    }
    return false;                                          /* kein App-Ordner dabei: nicht als Kopie zählen */
}
static void doppelte_spiele(kern *k)
{
    int n = k->Funde.n;
    if (n == 0) return;
    const char **id = a_hole(A, sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) id[i] = kopie_kennung(k, k->Funde.e[i]);
    for (int i = 0; i < n; i++) {                          /* nur Spiele, die mehr als einmal vorkommen, genauer ansehen */
        if (!id[i]) continue;
        bool mehr = false; for (int j = 0; j < n && !mehr; j++) if (j != i && id[j] && !strcmp(id[i], id[j])) mehr = true;
        if (mehr && !kopie_echt(k, k->Funde.e[i], id[i])) id[i] = NULL;
    }
    for (int i = 0; i < n; i++) {
        if (!id[i]) continue;
        eintrag *f = k->Funde.e[i];
        f->Doppelt = (pliste){0};
        for (int j = 0; j < n; j++) if (j != i && id[j] && !strcmp(id[i], id[j])) pl_add(A, &f->Doppelt, k->Funde.e[j]);
    }
}
/* NEU 1.0.7 (PS5-Test 02.11.2026): Datenbank-Kopien, die ältere Versionen von PS5 Cleanup angelegt haben (ps5cleanup_db_<Zeit>_…),
 * stehen als EIN Eintrag je Speicher unter "Apps" - "PS5 Cleanup – alte Sicherungen" (bis hier je Datei unter "Sonstiges" mit dem falschen
 * Satz "neu herunterladen"). Eigene Dateinamen von PS5 Cleanup, keine Namensliste fremder Apps. */
static bool ist_alte_sicherung(const eintrag *f)
{
    if (f->PfadeBasis.n == 0) return false;
    for (int j = 0; j < f->PfadeBasis.n; j++) if (!h_m(f->PfadeBasis.e[j], "/ps5cleanup_db_[^/]*$")) return false;
    return true;
}
static void alte_sicherungen_zusammen(kern *k)
{
    pliste neu = {0};
    eintrag *je_ort[ORT_USB_LAUFWERK + 1] = { NULL };
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Gesperrt || f->Jailbreak || !ist_alte_sicherung(f) || f->Ort < 0 || f->Ort > ORT_USB_LAUFWERK) { pl_add(A, &neu, f); continue; }
        eintrag *z = je_ort[f->Ort];
        if (!z) {
            z = a_hole(A, sizeof *z); *z = *f;
            z->Pfade = sl_kopie(A, &f->Pfade); z->PfadeBasis = sl_kopie(A, &f->PfadeBasis); z->Kat = 6;
            je_ort[f->Ort] = z; pl_add(A, &neu, z);
        } else { sl_add_alle(A, &z->Pfade, &f->Pfade); sl_add_alle(A, &z->PfadeBasis, &f->PfadeBasis); z->NurEinzeln = z->NurEinzeln || f->NurEinzeln; }
    }
    for (int o = 0; o <= ORT_USB_LAUFWERK; o++) {
        eintrag *z = je_ort[o]; if (!z) continue;
        int nd = z->PfadeBasis.n;
        z->Text = z->TextBasis = VERB(A, kern_ort_vorsatz(o), T("PS5 Cleanup – alte Sicherungen (", "PS5 Cleanup – old backups ("), a_fmt(A, "%d", nd),
                                      nd == 1 ? T(" Datei)", " file)") : T(" Dateien)", " files)"));
    }
    k->bau = neu;
}
/* NEU 1.0.7: Bereiche nach der Suche festlegen - Apps aus "Spiele" heraus (Sony sagt, ob Spiel oder App), Daten-Ordner ohne
 * bekanntes Tool nach "Sonstiges". Jailbreak-Einstiege sind schon unter 7. Nur der Bereich ändert sich - Pfade und Schutz bleiben. */
/* NEU 1.0.10 (da_Chris86 11.11.2026): Rezept lesen - siehe REZ oben. Grenzen: höchstens REZ_LISTEN Ordner angesehen, REZ_DATEIEN Programme
 * (nur Dateien, die wirklich Programme sind - Kopf geprüft), je Programm 128 MB, zusammen 1 GB; Verknüpfungen nie. Gezählt wird je Programm,
 * wie viele VERSCHIEDENE Wege unter /data/<Ordner> es nennt (so zählt ein Weg an der Grenze zweier Lese-Stücke nie doppelt, und der Mitschnitt
 * ergibt dasselbe). Eigener Ordner nur, wenn er klar vorn liegt: mindestens 2 Wege und mindestens doppelt so viele wie der nächste (Codex-
 * Prüfung 155: ein Programm nennt auch Ordner anderer, die es nur liest). Wählen zwei Programme denselben Ordner, gilt keins (nicht raten). */
#define REZ_LISTEN 3000
#define REZ_DATEI_MAX (512LL << 20)   /* je Programm (da_Chris86s PS5 11.11.2026: eine App-eboot.bin 300 MB, alle Apps zusammen 1,8 GB) */
#define REZ_GESAMT_MAX (16LL << 30)   /* zusammen - NEU 1.9 (Haertetest .102 19.12.2026, 100 Apps: 4 GB reichten nicht): 16 GB, kleinste zuerst;
                                       * die Zeitgrenze REZ_ZEIT_S schuetzt langsamen Speicher */
#define REZ_DATEIEN 400
/* NEU 1.8 (#1391: 65 Programmdateien, 3146 MB von einem langsamen USB-Stick - 18 Minuten nur für das Lesen der Programme): höchstens so viele
 * Sekunden für alle Programme zusammen. Auf der PS5-SSD reichen einige Sekunden für alles (REZ_GESAMT_MAX); auf einem langsamen Stick hört
 * das Lesen hier auf - was nicht gelesen ist, gilt als "nicht alles angesehen" (REZ_UNVOLL: keine Aussage "von keinem Programm genannt"),
 * und aus einer nur halb gelesenen Datei wird nichts zugeordnet. Nur Test: TEST_REZ_ZEIT_MS. */
#define REZ_ZEIT_S 60
static double REZ_BIS = 0;   /* Ende der Lesezeit (CLOCK_MONOTONIC, Sekunden); 0 = keine Grenze */
static volatile bool REZ_ZEIT_AUS = false;
static double rez_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
#define REZ_WEGE 1000    /* je Programm höchstens so viele verschiedene Wege - mehr: das Programm zählt nicht (Speicher, Laufzeit) */
#define REZ_GENANNT_MAX 5000   /* so viele verschiedene genannte Ordner insgesamt - mehr: keine Aussage "von keinem Programm genannt" */
typedef struct { kern *k; arena *a; mtab wege, zahl, nur_genannt; unsigned char rest[300]; size_t rn; bool abbruch, voll, erst, unvoll; long long gelesen;
                 bool kng; char kngv[12]; unsigned long long pw; bool ende_offen, voll_zeit; volatile bool *halt; } rscan;   /* halt: NEU 2.0 - Leser-Fäden sofort anhalten */   /* NEU 1.6 (#76b): Merkmal und Fassung von Kstuff-NG in dieser Programmdatei; NEU 1.8: pw = Prüfwert */
static long long REZ_FORT_BASIS, REZ_FORT_GESAMT;   /* NEU 1.6 (Codex 614): Fortschritt auch innerhalb einer großen Programmdatei (nur Anzeige) */
static bool rez_gemeinsam(const char *n)
{
    return h_m(n, "(?i)^(homebrew|etahen|payloads?|plugins?|pkgs?|games?|roms?|music|movies|videos?|downloads?|save_files|saves?|bin|lib|data|user|tmp|temp|"
                  "cache|config|logs?|backups?|ps5_autoloader|ps4|ps5|self|\\..*|%.*)$");
}
static void rez_bereich(rscan *st, const unsigned char *b, size_t len, bool anfang_ok)
{
    char k[256];
    for (size_t p = 0; p + 6 < len && !st->voll; ) {
        const unsigned char *t = basis_suche(b + p, len - p, "/data/", 6);
        if (!t) break;
        size_t q = (size_t)(t - b);
        p = q + 1;
        size_t links = (q >= 5 && !memcmp(b + q - 5, "/user", 5)) ? q - 5 : q;
        if (links == 0 ? !anfang_ok : (b[links - 1] != 0 && b[links - 1] != '"')) continue;   /* wie beleg_bereich und der Mitschnitt */
        size_t i = q + 6, s0 = i, ende = 0;
        while (i < len && i - s0 < 64 && (isalnum(b[i]) || b[i] == '_' || b[i] == '-' || b[i] == '.' || b[i] == '+' || b[i] == '@')) i++;
        if (i >= len) { st->ende_offen = true; continue; }   /* 1.8 (Prüfung 669): am Dateiende mitten im Namen */
        if (i - s0 >= 64) { st->unvoll = true; continue; }
        if (b[i] != 0 && b[i] != '/' && b[i] != '"') {
            /* Ordnername mit anderen Zeichen ("/data/Meine Daten/x", "Meine(Daten)"): nur als genannt merken, nie als Gewinner (Codex-Prüfung 157/158) */
            size_t j = i; while (j < len && j - s0 < 64 && b[j] && b[j] != '/' && b[j] != '"') j++;
            if (j >= len) { st->ende_offen = true; continue; }   /* 1.8 (Prüfung 669) */
            if (j - s0 >= 64) { st->unvoll = true; continue; }
            if (st->nur_genannt.n >= REZ_WEGE) { st->unvoll = st->voll = true; break; }   /* zu viele: Programm zählt nicht, Lesen hört auf */
            memcpy(k, b + s0, j - s0); k[j - s0] = 0;
            if (!mt_hat(&st->nur_genannt, k)) mt_setze(st->a, &st->nur_genannt, a_kopie(st->a, k), (void *)1);
            p = j; continue;
        }
        if (i == s0) continue;
        ende = i;
        while (ende < len && ende - q < 250 && b[ende] != 0 && b[ende] != '"') ende++;   /* ganzer Weg */
        if (ende >= len) { st->ende_offen = true; p = ende; continue; }   /* reicht über das Stück hinaus: kommt im Übergang ganz (1.8: am Dateiende nie - Prüfung 668) */
        if (ende - q >= 250) { st->unvoll = true; p = ende; continue; }
        if (st->wege.n >= REZ_WEGE) { st->voll = true; break; }   /* zu viele Wege: dieses Programm zählt nicht (Codex-Prüfung 156/157) */
        memcpy(k, b + q, ende - q); k[ende - q] = 0;
        if (mt_hat(&st->wege, k)) { p = ende; continue; }   /* erst prüfen, dann kopieren (Speicher) */
        mt_setze(st->a, &st->wege, a_kopie(st->a, k), (void *)1);
        memcpy(k, b + s0, i - s0); k[i - s0] = 0;
        int ix = mt_index(&st->zahl, k);
        if (ix >= 0) st->zahl.e[ix].v = (void *)(intptr_t)((intptr_t)st->zahl.e[ix].v + 1);
        else mt_setze(st->a, &st->zahl, a_kopie(st->a, k), (void *)(intptr_t)1);
        p = ende;
    }
}
/* NEU 1.6 (#76b, psxtools-Forum 06.12.2026: unter Kstuff-NG starten manche Homebrew-Apps nicht mehr): woran eine Programmdatei als Kstuff-NG
 * zu erkennen ist - im öffentlichen Quellcode (EchoStretch/kstuff-ng, src/main.c und src/core/core_main.c, beide in kstuff.elf) stehen die
 * Meldungen "kstuff-ng: ..." und "Welcome To Kstuff NG <Fassung>". Der Prozess heißt bei beiden "kstuff.elf" (sceKernelSetProcessName), die
 * Trigger in app.db legt auch das ältere kstuff an - beides unterscheidet nicht. Nur lesen, nur fürs Protokoll. */
/* Codex 620 (P2): die beiden Suchwörter stehen nur verschlüsselt (XOR 0x5A) im Programm - sonst stünden sie in PS5 Cleanup selbst, und eine
 * ELF von PS5 Cleanup auf dem Stick galt als Kstuff-NG. Entschlüsselt wird erst beim Suchen, auf den Stack. */
static const unsigned char KNG_M1[10] = { 0x31, 0x29, 0x2E, 0x2F, 0x3C, 0x3C, 0x77, 0x34, 0x3D, 0x60 };
static const unsigned char KNG_M2[10] = { 0x11, 0x29, 0x2E, 0x2F, 0x3C, 0x3C, 0x7A, 0x14, 0x1D, 0x7A };
static void kng_merkmal(rscan *st, const unsigned char *b, size_t len)
{
    char m1[10], m2[10];
    for (int i = 0; i < 10; i++) { m1[i] = (char)(KNG_M1[i] ^ 0x5A); m2[i] = (char)(KNG_M2[i] ^ 0x5A); }
    if (!st->kng && basis_suche(b, len, m1, 10)) st->kng = true;
    if (st->kngv[0]) return;
    const unsigned char *t = basis_suche(b, len, m2, 10);
    if (!t) return;
    size_t o = (size_t)(t - b) + 10, j = 0;
    char v[sizeof st->kngv];
    while (o < len && j < sizeof v - 1 && (isdigit(b[o]) || b[o] == '.')) v[j++] = (char)b[o++];
    if (o >= len || j == 0) return;   /* am Stückende abgeschnitten: der Übergang bringt es ganz */
    v[j] = 0; memcpy(st->kngv, v, j + 1); st->kng = true;
}
static bool rez_weiter(void *c, const unsigned char *d, size_t n)
{
    rscan *st = c;
    if (d) st->ende_offen = false;   /* NEU 1.8 (Prüfung 668): gilt nur, wenn es beim letzten Stück passiert */
    if (__atomic_load_n(&st->k->abbruch, __ATOMIC_RELAXED) || (st->halt && __atomic_load_n(st->halt, __ATOMIC_RELAXED))) { st->abbruch = true; return false; }
    if (REZ_BIS > 0 && rez_jetzt() > REZ_BIS) { st->voll = st->voll_zeit = true; __atomic_store_n(&REZ_ZEIT_AUS, true, __ATOMIC_RELAXED); return false; }   /* NEU 1.8 (#1391): Lesezeit um - diese Datei zählt nicht */
    if (!d) return true;
    {   /* NEU 1.8: Prüfwert über den ganzen Inhalt (8 Bytes je Schritt; die Stücke sind bei gleicher Größe immer gleich geschnitten) */
        unsigned long long h = st->pw; size_t i = 0;
        for (; i + 8 <= n; i += 8) { unsigned long long w; memcpy(&w, d + i, 8); h = (h ^ w) * 0x100000001b3ULL; h ^= h >> 29; }
        for (; i < n; i++) h = (h ^ d[i]) * 0x100000001b3ULL;
        st->pw = h;
    }
    __atomic_add_fetch(&st->gelesen, (long long)n, __ATOMIC_RELAXED);   /* 2.0: die Anzeige liest den Stand mit (lesen_parallel.c rez_stand) */
    if (REZ_FORT_GESAMT > 0) { long long t = (REZ_FORT_BASIS + st->gelesen) * KERN_SUCHE_TEILE / REZ_FORT_GESAMT; st->k->SUCHE_TEIL = (int)(t > KERN_SUCHE_TEILE ? KERN_SUCHE_TEILE : t); }
    /* Übergang zwischen zwei Stücken: Ende des vorigen und Anfang dieses zusammen (mit Zusammenhang links) - doppelt Gefundenes zählt nicht
     * (verschiedene Wege); das Stück selbst nur mit Zusammenhang, sein Anfang zählt nur in der allerersten Lesung (Codex-Prüfung 156) */
    if (st->rn) {
        unsigned char tmp[600]; size_t m = n < 300 ? n : 300;
        memcpy(tmp, st->rest, st->rn); memcpy(tmp + st->rn, d, m);
        rez_bereich(st, tmp, st->rn + m, false);
        kng_merkmal(st, tmp, st->rn + m);   /* NEU 1.6 (#76b) */
    }
    kng_merkmal(st, d, n);
    rez_bereich(st, d, n, !st->erst);
    st->erst = true;
    st->rn = n < 300 ? n : 300; memcpy(st->rest, d + n - st->rn, st->rn);
    return !st->voll;
}
static const char *rez_name(kern *k, const char *p, const char **id)
{
    const char *bl = h_blatt(A, p);
    *id = NULL;
    /* liegt das Programm im Kennungs-Ordner einer Kachel (/data/homebrew/<Kennung>/..., /system_ex/app/<Kennung>/...), gehört es zu ihr.
     * NEU 1.9 (Rückmeldungen #2308, #2514: "/data/hydroid belongs to PPSA90001-v1.1.2.zip-app ... not to ProsperoBlox (PPSA90001)",
     * ebenso Home Screen Manager in PPSA97979-2.4.zip-app und PS5 PC Game Launcher in PPSA99587-1.4.5.zip-app): Installer legen den
     * Ordner auch als "<Kennung>-<Version>.zip-app" an - die Kennung vorne zählt, wenn es eine Kachel mit ihr gibt */
    htreffer mk = h_mt(A, p, "^(?:/user/data/homebrew|/system_ex/app|/mnt/(?:ext|usb)\\d+/homebrew)/([A-Z]{4}\\d{5})(?:[-_. ][^/]*)?/");
    if (mk.ok) { const char *t = app_titel(k, mk.gr[1]); if (t && t[0]) { *id = mk.gr[1]; return t; } }
    if (h_m(bl, "(?i)^(eboot\\.bin|homebrew\\.elf)$")) return h_blatt(A, h_eltern(A, p));
    htreffer m = h_mt(A, bl, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|self|bin|plugin|prx|sprx)$");
    return m.ok ? m.gr[1] : bl;
}
/* ist p ein Programm? Kopf: ELF, fake-signiertes SELF (4F153D1D) oder etaHEN-Plugin. Verschlüsseltes zählt nicht. */
static bool rez_programm(kern *k, const char *p)
{
    const unsigned char *d; size_t dn;
    if (!s_kopf(k->S, p, 16, &d, &dn)) { rez_unvoll(TP("Anfang nicht lesbar", "start not readable"), p, NULL); return false; }   /* nicht lesbar: vielleicht ein Programm (Codex-Prüfung 158) */
    if (dn < 4) return false;
    return (d[0] == 0x7F && d[1] == 'E' && d[2] == 'L' && d[3] == 'F') || (d[0] == 0x4F && d[1] == 0x15 && d[2] == 0x3D && d[3] == 0x1D)
        || (dn >= 13 && !memcmp(d, "etaHEN_PLUGIN", 13));
}
/* NEU 1.9 (da_Chris86 21.12.2026 17:09: "Es kann ja nicht sein, dass das alles immer zäher und langsamer wird"): "Programme lesen" brauchte
 * 11 von 25 s - jedes Mal alle 348 Programmdateien (5,5 GB) ganz. Merkliste (17:17 seine Wahl: Datei auf dem USB-Laufwerk, neben den
 * Protokollen): je Programmdatei Größe, Änderungszeit und was das Lesen ergab. Passen Größe und Zeit, wird sie nicht noch einmal gelesen.
 * Gilt nur für denselben Bau (andere Lese-Regeln: alles neu). kern_merkliste setzt die PS5-Fassung, PC-Tests lassen es leer (aus). */
char kern_merkliste[200];
static arena *MERK_AR; static mtab MERK; static bool MERK_GELADEN; static char MERK_PFAD[200];
static int MERK_TREFFER, MERK_NEU, MERK_GELESEN;   /* NEU = neu gelesen und gemerkt; GELESEN = alle neu gelesenen */
static const char *merk_kennung(void) { return "PS5CLEANUP-MERKLISTE 1 " __DATE__ " " __TIME__; }
static void merk_laden(kern *k)
{
    if (MERK_GELADEN && !strcmp(MERK_PFAD, kern_merkliste)) return;
    MERK_GELADEN = true; snprintf(MERK_PFAD, sizeof MERK_PFAD, "%s", kern_merkliste);
    if (!MERK_AR) MERK_AR = arena_neu();
    MERK = mt_neu(true);
    if (!MERK_PFAD[0]) return;
    const char *volatile t = "";
    VERSUCHE { t = s_text(k->S, MERK_PFAD); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); t = ""; } ENDE_VERSUCHE;
    const char *kn = merk_kennung(); size_t kl = strlen(kn);
    if (!t || strncmp(t, kn, kl) || t[kl] != '\n' || !strstr(t, "\nENDE\n")) return;   /* anderer Bau oder unvollständig: alles neu lesen */
    const char *z = t + kl + 1;
    while (*z && strncmp(z, "ENDE\n", 5)) {
        const char *e = strchr(z, '\n'); if (!e) break;
        const char *tab = memchr(z, '\t', (size_t)(e - z));
        if (tab && tab > z) {
            char *pf = a_hole(MERK_AR, (size_t)(tab - z) + 1); memcpy(pf, z, (size_t)(tab - z)); pf[tab - z] = 0;
            char *w = a_hole(MERK_AR, (size_t)(e - tab)); memcpy(w, tab + 1, (size_t)(e - tab - 1)); w[e - tab - 1] = 0;
            mt_setze(MERK_AR, &MERK, pf, w);
        }
        z = e + 1;
    }
}
/* Änderungszeit einer Datei (SITE STAT?), -1 = unbekannt: dann nichts merken und nichts übernehmen */
static long long merk_zeit(kern *k, const char *p)
{
    volatile long long z = -1;
    VERSUCHE {
        antwort r = k->S->z->befehl(k->S->z, A, BEF_STAT_FRAGE, p);   /* wie kern_sicherung.c */
        char art = 0; long long gr = 0, zt = 0; unsigned mo = 0, u = 0, g = 0;
        if (r.code == 200 && r.text && sscanf(r.text, "200 %c %lld %o %u %u %lld", &art, &gr, &mo, &u, &g, &zt) == 6 && art == 'f') z = zt;
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); z = -1; } ENDE_VERSUCHE;
    return z;
}
/* Wert: "<Größe>\t<Zeit>\t<Kennzeichen>\t<Prüfwert>\t<Kstuff-NG-Fassung>\t<Name=Zahl|...>\t<Name|...>"
 * Kennzeichen: 1 voll, 2 unvoll, 4 ende_offen, 8 Kstuff-NG, 16 ganz gelesen, 32 nicht lesbar */
static bool merk_uebernehmen(const char *w, long long gr, long long zt, rscan *st, int *r)
{
    long long g2 = -1, z2 = -2; unsigned fl = 0; unsigned long long pw = 0; int n = 0;
    /* kein Tab vor %n: ein Leerraum im Format überspringt beliebig viele Tabs - auch die leerer Felder dahinter */
    if (sscanf(w, "%lld\t%lld\t%u\t%llx%n", &g2, &z2, &fl, &pw, &n) != 4 || g2 != gr || z2 != zt || n <= 0 || w[n] != '\t') return false;
    const char *q = w + n + 1, *t1 = strchr(q, '\t'); if (!t1) return false;
    const char *t2 = strchr(t1 + 1, '\t'); if (!t2) return false;
    size_t kl = (size_t)(t1 - q); if (kl >= sizeof st->kngv) return false;
    memcpy(st->kngv, q, kl); st->kngv[kl] = 0;
    st->voll = fl & 1; st->unvoll = (fl & 2) != 0; st->ende_offen = (fl & 4) != 0; st->kng = (fl & 8) != 0;
    st->gelesen = (fl & 16) ? gr : 0; st->pw = pw; *r = (fl & 32) ? -1 : 1;
    for (const char *a = t1 + 1; a < t2; ) {   /* Name=Zahl|... */
        const char *e = memchr(a, '|', (size_t)(t2 - a)); if (!e) e = t2;
        const char *gl = memchr(a, '=', (size_t)(e - a));
        if (gl && gl > a) { char *nm = a_hole(st->a, (size_t)(gl - a) + 1); memcpy(nm, a, (size_t)(gl - a)); nm[gl - a] = 0;
                            mt_setze(st->a, &st->zahl, nm, (void *)(intptr_t)atol(gl + 1)); }
        a = e + 1;
    }
    for (const char *a = t2 + 1; *a; ) {   /* Name|... */
        const char *e = strchr(a, '|'); if (!e) e = a + strlen(a);
        if (e > a) { char *nm = a_hole(st->a, (size_t)(e - a) + 1); memcpy(nm, a, (size_t)(e - a)); nm[e - a] = 0; mt_setze(st->a, &st->nur_genannt, nm, (void *)1); }
        if (!*e) break;
        a = e + 1;
    }
    return true;
}
static bool merk_name_ok(const char *s) { for (; *s; s++) if (*s == '\t' || *s == '\n' || *s == '\r' || *s == '|' || *s == '=') return false; return true; }
static const char *merk_wert(const rscan *st, long long gr, long long zt, int r)
{
    if (!merk_name_ok(st->kngv)) return NULL;
    unsigned fl = (st->voll ? 1 : 0) | (st->unvoll ? 2 : 0) | (st->ende_offen ? 4 : 0) | (st->kng ? 8 : 0) | (st->gelesen == gr ? 16 : 0) | (r < 0 ? 32 : 0);
    size_t l = 96 + strlen(st->kngv);
    for (int j = 0; j < st->zahl.n; j++) { if (!merk_name_ok(st->zahl.e[j].k)) return NULL; l += strlen(st->zahl.e[j].k) + 24; }
    for (int j = 0; j < st->nur_genannt.n; j++) { if (!merk_name_ok(st->nur_genannt.e[j].k)) return NULL; l += strlen(st->nur_genannt.e[j].k) + 2; }
    char *w = a_hole(MERK_AR, l), *p = w;
    p += snprintf(p, l, "%lld\t%lld\t%u\t%llx\t%s\t", gr, zt, fl, (unsigned long long)st->pw, st->kngv);
    for (int j = 0; j < st->zahl.n; j++) p += snprintf(p, l - (size_t)(p - w), "%s%s=%ld", j ? "|" : "", st->zahl.e[j].k, (long)(intptr_t)st->zahl.e[j].v);
    *p++ = '\t';
    for (int j = 0; j < st->nur_genannt.n; j++) p += snprintf(p, l - (size_t)(p - w), "%s%s", j ? "|" : "", st->nur_genannt.e[j].k);
    *p = 0;
    return w;
}
static void merk_schreiben(kern *k, const mtab *jetzt)
{
    if (!MERK_PFAD[0]) return;
    {   /* Prüfung 715 P3-4a: nur auf ein eingehängtes Laufwerk - ist der Stick weg, ist /mnt/usbN ein leerer Ordner im Systembereich */
        char w[64]; const char *e = strchr(MERK_PFAD + 5, '/'); size_t l = e ? (size_t)(e - MERK_PFAD) : 0;
        if (!l || l >= sizeof w) return;
        memcpy(w, MERK_PFAD, l); w[l] = 0;
        volatile int n = 0;
        VERSUCHE { dliste *dl = s_liste(k->S, w, true); n = dl ? dl->n : 0; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); n = 0; } ENDE_VERSUCHE;
        if (n <= 0) { kern_melde(k, VERB(A, TP("Merkliste nicht geschrieben: ", "Note list not written: "), w, TP(" ist nicht eingehängt oder leer", " is not mounted or empty"))); return; }   /* Prüfung 716 P3-4 */
    }
    volatile bool da = true;   /* Prüfung 715 P3-4d: vom Nutzer gelöscht - in derselben Sitzung wieder anlegen */
    if (MERK_NEU == 0 && jetzt->n == MERK.n) { VERSUCHE { da = s_existiert(k->S, MERK_PFAD); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE; }
    if (MERK_NEU == 0 && jetzt->n == MERK.n && da) return;   /* nichts Neues, nichts weg */
    size_t l = strlen(merk_kennung()) + 16;
    for (int i = 0; i < jetzt->n; i++) l += strlen(jetzt->e[i].k) + strlen((const char *)jetzt->e[i].v) + 2;
    char *t = malloc(l); if (!t) return;
    char *p = t; p += snprintf(p, l, "%s\n", merk_kennung());
    for (int i = 0; i < jetzt->n; i++) p += snprintf(p, l - (size_t)(p - t), "%s\t%s\n", jetzt->e[i].k, (const char *)jetzt->e[i].v);
    p += snprintf(p, l - (size_t)(p - t), "ENDE\n");
    /* die Schicht überschreibt nie eine vorhandene Datei: neue Fassung als .neu schreiben, dann an die Stelle der alten setzen */
    size_t ml = strlen(MERK_PFAD); char neu[204];
    if (ml < 4 || strcmp(MERK_PFAD + ml - 4, ".txt")) { free(t); return; }
    snprintf(neu, sizeof neu, "%.*s.neu", (int)(ml - 4), MERK_PFAD);
    volatile bool ok = false; const char *volatile grund = "";   /* Prüfung 716 P3-4: mit Pfad und Antwort */
    VERSUCHE {
        k->S->z->befehl(k->S->z, A, BEF_SICHERUNG_WEG, neu);   /* liegengebliebene von einem abgebrochenen Lauf */
        if (!s_schreiben(k->S, neu, t, (size_t)(p - t))) grund = TP("Schreiben der .neu fehlgeschlagen", "writing the .neu failed");
        else {
            antwort r = k->S->z->befehl(k->S->z, A, BEF_SICHERUNG_ERSETZEN, a_fmt(A, "%s\x1f%s", neu, MERK_PFAD));
            ok = r.code == 200; if (!ok) grund = r.text ? r.text : "?";
        }
    } FANGE { if (ausn_art == AUSN_ABBRUCH) { free(t); WEITERWERFEN(); } ok = false; grund = ausn_text[0] ? a_kopie(A, ausn_text) : "?"; } ENDE_VERSUCHE;
    free(t);
    if (!ok) kern_melde(k, VERB(A, TP("Merkliste konnte nicht geschrieben werden (", "Note list could not be written ("), MERK_PFAD, ": ", grund,
                                TP(") - beim nächsten Nachschauen werden alle Programmdateien neu gelesen.", ") - all program files are read again on the next scan.")));   /* Prüfung 715 P3-4b */
    if (ok) { MERK = mt_neu(true); for (int i = 0; i < jetzt->n; i++) mt_setze(MERK_AR, &MERK, a_kopie(MERK_AR, jetzt->e[i].k), (void *)a_kopie(MERK_AR, (const char *)jetzt->e[i].v)); }
}
static void rez_datei(kern *k, const char *o, const datei *e, sliste *dateien, sliste *groessen)
{
    /* Programme: ELF, SELF, etaHEN-Plugin, eboot.bin - nicht die mitgelieferten Bibliotheken (.prx/.sprx in sce_module) */
    if (!h_m(e->name, "(?i)\\.(elf|self|bin|plugin)$") || strstr(o, "/sce_module")) return;
    const long long eg = S_GR(k->S, VERB(A, o, "/", e->name), e); if (eg < 0) { rez_unvoll(TP("Größe nicht feststellbar, nicht gelesen", "size cannot be determined, not read"), o, e->name); return; }
    if (eg < 256) return;
    if (dateien->n >= REZ_DATEIEN || (eg > REZ_DATEI_MAX && !h_m(e->name, "(?i)\\.bin$"))) { rez_unvoll(dateien->n >= REZ_DATEIEN ? TP("zu viele Programmdateien, nicht gelesen", "too many program files, not read") : TP("zu groß, nicht gelesen", "too large, not read"), o, e->name); return; }   /* nicht gelesen */
    if (eg > REZ_DATEI_MAX) return;   /* große .bin: Daten (ROM, Abbild) */
    /* .bin ist meist eine Daten-Datei (Zwischenspeicher, ROM, Spielstand): nur eboot.bin und .bin direkt oben in einer Zone sind Programme */
    if (h_m(e->name, "(?i)\\.bin$") && !h_gleich(e->name, "eboot.bin") && !h_m(o, "^(/user/data|/mnt/(ext|usb)\\d+)$")) return;
    const char *p = VERB(A, o, "/", e->name);
    if (!rez_programm(k, p)) return;
    sl_add(A, dateien, p); sl_add(A, groessen, a_fmt(A, "%lld", eg));
}
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026 22:52: gt7p und ps5medic blieben unter Sonstiges): im Windows-Papierkorb des USB-Sticks lagen
 * gelöschte Kopien von GT7Patcher und PS5 Medic ($RECYCLE.BIN/$ROH6A0W.elf, $RYCB984.elf). Gelesen wie Programme, galten sie als fremde
 * Besitzer der Ordner - darum wurde nicht zugeordnet. Papierkorb- und Systemordner von Windows und macOS sind keine Programme. */
static bool rez_papierkorb(const char *name)
{
    return h_m(name, "(?i)^(\\$RECYCLE\\.BIN|RECYCLER|RECYCLED|System Volume Information|\\.Trashes|\\.Trash(-\\d+)?|\\.Spotlight-V100|\\.fseventsd)$");
}
static void rez_sammeln(kern *k, const char *o, int tiefe, int *listen, sliste *dateien, sliste *groessen)
{
    if (*listen >= REZ_LISTEN || dateien->n >= REZ_DATEIEN) return;
    (*listen)++;
    dliste *dl = NULL;
    VERSUCHE { dl = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl) { rez_unvoll(TP("Ordner nicht lesbar", "folder not readable"), o, NULL); return; }   /* gesehener Ordner nicht lesbar: vielleicht liegt ein Programm darin (Codex-Prüfung 158) */
    for (int i = 0; dl && i < dl->n && dateien->n < REZ_DATEIEN; i++) {
        const datei *e = &dl->e[i];
        if (e->ist_link || !strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        if (e->ist_ordner) {
            if (h_m(e->name, "(?i)^ps5cleanup$") || rez_papierkorb(e->name)) continue;   /* PS5 Cleanup selbst nicht; NEU 1.6: kein Papierkorb */
            if (tiefe > 0) rez_sammeln(k, VERB(A, o, "/", e->name), tiefe - 1, listen, dateien, groessen);
            continue;
        }
        rez_datei(k, o, e, dateien, groessen);
    }
}
