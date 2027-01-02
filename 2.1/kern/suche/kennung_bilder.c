/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Spur, Kennungen, Schluss, Bilder, Kürzel.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* die Kachel einer App, deren Kennung die Spur nennt - genau eine, sonst NULL. *unklar: die Spur nennt mehr als eine (oder ist
 * unvollständig) - dann zählt auch kein anderer Weg (Codex-Prüfung 343 (2)) */
static eintrag *spur_kachel(kern *k, pliste *liste, const spur *sp, const eintrag *ohne, bool *unklar)
{
    (void)k;
    *unklar = sp->fehler || sp->voll;
    if (*unklar) return NULL;
    eintrag *h = NULL; const char *hid = NULL;
    for (int t = 0; t < liste->n; t++) {
        eintrag *g = liste->e[t];
        if (g == ohne || !g->Kachel || !g->KachelId || !g->KachelId[0] || g->Gesperrt || g->SmDatei || (g->Kat != 6 && g->Kat != 7) || !h_hat(&sp->ids, g->KachelId)) continue;
        if ((hid && strcmp(hid, g->KachelId) != 0) || (h && h != g)) { *unklar = true; return NULL; }   /* zwei Apps bzw. zwei Kacheln derselben Kennung */
        h = g; hid = g->KachelId;
    }
    return h;
}
/* Spur eines Ordners: seine Programme; nennen sie keine Kachel, die Daten-Ordner /data/<x>, die sie nennen (deren Programme) - alle
 * gefundenen Wege müssen zu derselben Kachel führen */
static eintrag *spur_von(kern *k, pliste *liste, const char *ordner, const eintrag *ohne)
{
    spur sp; memset(&sp, 0, sizeof sp);
    spur_ordner(k, ordner, 0, &sp);
    bool unklar = false;
    eintrag *h = spur_kachel(k, liste, &sp, ohne, &unklar);
    if (h || unklar) return h;
    eintrag *z = NULL;
    for (int i = 0; i < sp.daten.n; i++) {
        const char *x = sp.daten.e[i], *p = VERB(A, "/user/data/", x);
        if (h_gleich(x, "homebrew") || txt_beginnt(ordner, VERB(A, p, "/")) || !strcmp(ordner, p)) continue;   /* nicht die eigene Ablage */
        volatile bool da = false;
        VERSUCHE { da = s_existiert(k->S, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
        if (!da) continue;
        spur s2; memset(&s2, 0, sizeof s2);
        spur_ordner(k, p, 0, &s2);
        bool u2 = false;
        eintrag *g = spur_kachel(k, liste, &s2, ohne, &u2);
        if (u2) return NULL;
        if (!g) continue;
        if (z && z != g) return NULL;
        z = g;
    }
    return z;
}
/* NEU 1.0.10 (PS5-Test 14.11.2026 00:31, PS5 Backup Center PPSA99950 von der M.2 eingehängt - /data/pbc-backup-center stand weit weg unter
 * Apps und blieb beim Löschen der App liegen; Entscheidung da_Chris86 01:21): nennt das Rezept für einen Daten-Ordner /user/data/<y>, der
 * bis zum Schluss niemandem zugeordnet wurde, ein Programm im Kennungs-Ordner einer Kachel und gibt es genau eine nicht gesperrte Kachel
 * mit dieser Kennung, wird er in ihrem Block ANGEZEIGT (Erkannt, Begleit) - eigener Haken (der Haken am Block nimmt ihn nicht mit), beim
 * Löschen hängt nichts daran. KEINE feste Zuordnung (Codex-Prüfungen 156, 221, 223).
 * Läuft als ALLERLETZTER Schritt der Suche, nach jeder Gruppierung (Codex-Prüfungen 225 bis 227: jede frühere Stelle ließ einen späteren
 * Schritt etwas über den Ordner an die App hängen, das dann mit dem Block-Haken gewählt wurde). Darum auch nur ein Ordner, an dem selbst
 * nichts hängt. Nie ein Kennungs-Ordner, nie ein Ordner aus der festen Liste. Der Eintrag wird nur umgestellt: hinter den Block der Kachel. */
static void erkannt_anzeigen(kern *k, pliste *liste)
{
    const int n = liste->n;
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (f->ToolKachel || f->Begleit || f->KachelId || f->Kachel || f->Jailbreak || f->SmDatei || f->Teil || f->Gesperrt || f->RepoName || f->ToolOrdner
            || f->OhneKachel || f->PkgArt || f->PfadeBasis.n != 1 || (f->Kat != 5 && f->Kat != 6)) continue;
        htreffer md = h_mt(A, f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
        if (!md.ok) continue;
        const char *y = md.gr[1];
        if (h_m(y, "^[A-Z]{4}\\d{5}") || h_gleich(y, "homebrew")) continue;
        bool rez = REZ_AN; REZ_AN = false;   /* nur die feste Liste */
        bool fest = tool_bekannt(k, y) || kern_bekannte_app(y, NULL, NULL);
        REZ_AN = rez;
        if (fest) continue;
        const rez_prog *rp = rezept_eintrag(y);
        /* NEU 1.1: ohne Rezept die Spur in den eigenen Programmen des Ordners (spur_von) */
        const char *rid = rp && rp->id ? rp->id : NULL;
        if (!rid) { const eintrag *sg = spur_von(k, liste, f->PfadeBasis.e[0], f); if (sg && !sg->Jailbreak) rid = sg->KachelId; }
        if (!rid) continue;
        bool kopf = false;   /* hängt etwas an ihm, bleibt er ein eigener Block */
        for (int e = 0; e < n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->ToolKachel == f || g->Begleit == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
        if (kopf) continue;
        eintrag *h = NULL; int kn = 0;
        for (int t = 0; t < n; t++) { eintrag *g = liste->e[t]; if (g != f && g->KachelId && !g->Gesperrt && !g->Jailbreak && !strcmp(g->KachelId, rid)) { h = g; kn++; } }
        if (kn != 1 || h->ToolKachel || h->Begleit || (h->Teil && !ist_teil(h, "Spiel")) || h->SmDatei) continue;   /* Codex-Prüfung 228: eine installierte App ist Teil "Spiel" und selbst Kopf */
        int ziel = -1;   /* der letzte Eintrag im Block von h */
        for (int e = 0; e < n; e++) {
            const eintrag *w = liste->e[e];
            if (w->SmDatei && w->SmKachel) w = w->SmKachel;
            for (int i = 0; i < 8 && w != h && (w->ToolKachel || w->Begleit); i++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
            if (w == h) ziel = e;
        }
        if (ziel < 0) continue;
        f->Erkannt = true; f->Begleit = h;
        f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
        if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
        if (d < ziel) { memmove(&liste->e[d], &liste->e[d + 1], sizeof(liste->e[0]) * (size_t)(ziel - d)); liste->e[ziel] = f; d--; }
        else if (d > ziel + 1) { memmove(&liste->e[ziel + 2], &liste->e[ziel + 1], sizeof(liste->e[0]) * (size_t)(d - ziel - 1)); liste->e[ziel + 1] = f; }
    }
}
/* NEU 1.3 (da_Chris86 21.11.2026 21:22-21:28: "die App soll das machen, nicht du" - universelle Erkennung statt Nacharbeit je Fall):
 * letzter Durchgang nach aller Zuordnung. Was dann noch allein steht (Apps oder Sonstiges, eine Datei oder ein Ordner, nichts hängt daran),
 * bekommt eine zweite Chance mit den Belegen, die die Suche schon gelesen hat - nichts wird neu von der Konsole gelesen:
 *  1. Programme, die den Ordner /data/<Ordner> als ihren eigenen nennen (Rezept, REZ_ALLE) - Programme im Ordner selbst zählen nicht.
 *     Nennen ihn Programme, dann gilt nur dieser Beleg: alle müssen auf genau EINEN Block zeigen, sonst bleibt er stehen.
 * Nur dieser Beleg (das Programm schreibt den Ordner selbst im Klartext). Name oder Kennung allein reichen hier NICHT: dafür gibt es die
 * Regeln weiter vorn mit ihren bewussten Grenzen (Gesamttest 21.11.2026 21:52 - ein lockererer Namensvergleich hätte "Spielwiese-ps5_v1.elf"
 * an den Ordner "Spielwiese" gehängt und leere Zusatzinhalt-Ordner gelöschter Spiele an deren Block).
 * Wie erkannt_anzeigen: nur ANGEZEIGT (Erkannt, Begleit) - eigener Haken, der Block-Haken nimmt ihn nicht mit, die vollständige Bereinigung
 * auch nicht. Am Löschen ändert sich nichts. */
static const char *payload_stamm(kern *k, const eintrag *f);
static const char *ohne_ps5(kern *k, const char *s);
static bool ld_kopf(kern *k, const eintrag *h)
{
    if (h->ToolKachel || h->Begleit || h->Gesperrt || h->Jailbreak || h->SmDatei || h->Erkannt) return false;
    if (ist_block_kopf(h) || h->OhneKachel) return true;
    /* eine einzelne Programmdatei ohne Kachel (ZetaKit_v1.2.elf) wird Kopf ihres Blocks, wie bei payload_dateien */
    return h->Kat == 6 && !h->Teil && !h->KachelId && !h->Kachel && !h->PkgArt && h->PfadeBasis.n == 1 && payload_stamm(k, h);
}
static const char *ld_name(kern *k, const eintrag *h)
{
    const char *id = kopf_kennung(h);
    const char *t = id ? titel_ohne_version(k, kopf_titel(k, h, id)) : NULL;
    if (!t || !t[0]) t = h->BlockName;
    if (!t || !t[0]) t = payload_stamm(k, h);
    return t && t[0] ? tool_schluessel(k, ohne_ps5(k, t)) : NULL;
}
static void ld_anhaengen(kern *k, pliste *liste, int *dp, eintrag *f, eintrag *h)
{
    const int n = liste->n; int d = *dp, ziel = -1;
    for (int e = 0; e < n; e++) {
        const eintrag *w = liste->e[e];
        if (w->SmDatei && w->SmKachel) w = w->SmKachel;
        for (int i = 0; i < 8 && w != h && (w->ToolKachel || w->Begleit); i++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
        if (w == h) ziel = e;
    }
    if (ziel < 0) return;
    if (!h->OhneKachel && !ist_block_kopf(h)) {   /* einzelne Programmdatei wird Kopf (wie payload_dateien) */
        const char *st = payload_stamm(k, h);
        h->OhneKachel = true; if (st) h->BlockName = ohne_ps5(k, st);
        if (h->Kat != 6) { h->KatHer = h->Kat; h->Kat = 6; }
    }
    f->Erkannt = true; f->Begleit = h;
    f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
    if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
    if (d < ziel) { memmove(&liste->e[d], &liste->e[d + 1], sizeof(liste->e[0]) * (size_t)(ziel - d)); liste->e[ziel] = f; *dp = d - 1; }
    else if (d > ziel + 1) { memmove(&liste->e[ziel + 2], &liste->e[ziel + 1], sizeof(liste->e[0]) * (size_t)(d - ziel - 1)); liste->e[ziel + 1] = f; }
}
/* NEU 1.8 (da_Chris86 12.12.2026 21:26: "Mach das mit der Zuordnung ... Universell bitte"; PS5-Test: /data/pbc-backup-center und
 * pbc-engine2.elf im Payload Manager standen als "pbc-backup-center – Einstellungen" unter Apps mit dem Bild von PS5 Center, obwohl beide
 * zu PS5 Center und PS5 Backup Center gehören): Besitzer über die Programme bestimmen - für jede App gleich, keine Namensliste.
 * Was nach allen Regeln noch allein unter Apps oder Sonstiges steht, bekommt seinen Besitzer aus genau zwei Belegen, die die Suche schon hat:
 *  1. Programme, die den Ordner /data/<Ordner> als ihren eigenen nennen (Rezept). Jedes dieser Programme muss einer installierten App
 *     zuzuordnen sein: es liegt in ihrem Ordner, trägt ihre Kennung, oder ist dieselbe Datei wie ein Programm in ihrem Ordner
 *     (Größe und Prüfwert, PROG_APPS). Bleibt eins ohne App (ein fremdes Programm), bleibt der Ordner stehen - nicht raten.
 *  2. Nennt kein Programm den Ordner: liegen darin bzw. ist er selbst Programmdateien, die eine installierte App mitbringt (dieselbe
 *     Datei in ihrem Ordner, z. B. eine Kopie im Payload Manager), gehört er dieser App. Jede Programmdatei darin muss so einer App gehören.
 * Gehört er so mehreren installierten Apps (eine gemeinsame Programmdatei in beiden), steht er bei der App, deren Name am längsten im
 * Ordnernamen vorkommt (pbc-backup-center -> "Backup Center"), sonst bei der kleinsten Kennung; der Info-Kasten nennt die anderen.
 * Wie der letzte Durchgang: nur ANGEZEIGT (Erkannt, Begleit) - Bereich und Bild wie der Block, eigener Haken, der Block-Haken und die
 * vollständige Bereinigung nehmen ihn nicht mit. Am Löschen ändert sich nichts. */
static const char *bs_schl(kern *k, const char *s)   /* Kleinbuchstaben und Ziffern, ohne "PS5" vorne/hinten */
{
    s = ohne_ps5(k, s ? s : "");
    char *r = a_hole(A, strlen(s) + 1); size_t n = 0;
    for (const char *c = s; *c; c++) { char x = *c; if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a'); if ((x >= 'a' && x <= 'z') || (x >= '0' && x <= '9')) r[n++] = x; }
    r[n] = 0;
    return r;
}
static bool bs_prog(kern *k, const char *prog, const char *rez_id, sliste *ids)
{
    if (rez_id && rez_id[0]) { if (!sl_enthaelt(ids, rez_id)) sl_add(A, ids, rez_id); return true; }
    const sliste *pa = prog_apps(prog);
    if (!pa || pa->n == 0) return false;
    for (int i = 0; i < pa->n; i++) if (!sl_enthaelt(ids, pa->e[i])) sl_add(A, ids, pa->e[i]);
    return true;
}
/* NEU 1.8: Programmdateien in einem Eintrag, die installierte Apps mitbringen (dieselbe Datei in ihrem Ordner); false = keine oder eine fremde */
static bool bs_kopien(kern *k, const char *p, sliste *ids)
{
    size_t lp = strlen(p); int np = 0;
    for (int j = 0; j < PROG_ALLE.n; j++) {   /* Prüfung 667 (P3): auch nicht ganz gelesene - dann keine Aussage */
        const char *q = PROG_ALLE.e[j].k;
        if (strcmp(q, p) && !(!strncmp(q, p, lp) && q[lp] == '/')) continue;
        np++;
        if (!bs_prog(k, q, NULL, ids)) return false;
    }
    return np > 0;
}
static void besitzer_schluss(kern *k, pliste *liste)
{
    const int n = liste->n;
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (f->ToolKachel || f->Begleit || f->KachelId || f->Kachel || f->Jailbreak || f->SmDatei || f->Teil || f->Gesperrt || f->Erkannt
            || f->PkgArt || f->KrakenId || f->StoreTeil || f->PfadeBasis.n != 1 || (f->Kat != 5 && f->Kat != 6)) continue;
        /* Kopf eines Blocks ohne Kachel (Daten-Ordner, darunter z. B. seine Programmdatei im Payload Manager): der Block wandert als Ganzes -
         * nur wenn darunter nichts fest hängt (Tool-Kachel, Spieldatei) und nichts darunter selbst Kopf ist */
        bool kopf = false, fest = false;
        for (int e = 0; e < n && !fest; e++) {
            const eintrag *g = liste->e[e];
            if (g == f) continue;
            if (g->ToolKachel == f || (g->SmDatei && g->SmKachel == f)) fest = true;
            else if (g->Begleit == f) {
                kopf = true;
                for (int e2 = 0; e2 < n && !fest; e2++) { const eintrag *u = liste->e[e2]; if (u != g && (u->Begleit == g || u->ToolKachel == g || (u->SmDatei && u->SmKachel == g))) fest = true; }
            }
        }
        if (fest) continue;
        const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0];
        htreffer md = h_mt(A, p, "^/user/data/([^/]+)$");
        const char *y = md.ok && !h_gleich(md.gr[1], "homebrew") ? md.gr[1] : NULL;
        sliste ids = {0}; bool ok = true, kopie = false; int na = 0;
        const sliste *al = y && REZ_AN ? mt_hole(&REZ_ALLE, y) : NULL;   /* 1. Rezept */
        for (int i = 0; al && i < al->n && ok; i++) {
            const char *nm, *id;
            if (rez_eintrag(k, al->e[i], y, &nm, &id)) continue;   /* Programm im Ordner selbst: Teil des Ordners */
            const char *t1 = strchr(al->e[i], '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
            na++;
            if (!bs_prog(k, t2 ? t2 + 1 : "", id, &ids)) ok = false;
        }
        /* 2. Programmdateien, die eine installierte App mitbringt - nur eine Programmdatei selbst oder eine Ablage im Payload-Verwalter
         *    (Prüfung 667: tiefer liegende Programme in einem großen Ordner sieht das Rezept nicht alle) */
        if (ok && na == 0) { if ((mt_hat(&PROG_ALLE, p) || kern_selbst_hochgeladen(f)) && bs_kopien(k, p, &ids)) kopie = true; else ok = false; }
        if (!ok || ids.n == 0) continue;
        eintrag *hk[8]; const char *hid[8]; int nh = 0;   /* nur installierte Apps: genau ein Kopf je Kennung */
        for (int i = 0; i < ids.n && ok; i++) {
            eintrag *t = NULL; int tn = 0;
            for (int e = 0; e < n; e++) {
                eintrag *g = liste->e[e];
                if (g == f || !ld_kopf(k, g)) continue;
                const char *gk = kopf_kennung(g);
                if (gk && !strcmp(gk, ids.e[i]) && g != t) { t = g; tn++; }
            }
            if (tn > 1) ok = false;
            else if (tn == 1 && nh < 8) { hk[nh] = t; hid[nh] = ids.e[i]; nh++; }
        }
        if (!ok || nh == 0) continue;
        int w = 0;
        if (nh > 1) {   /* gemeinsame Daten mehrerer Apps: die App, deren Name am längsten im Ordnernamen steht, sonst die kleinste Kennung */
            const char *on = bs_schl(k, h_m(h_blatt(A, p), "\\.[A-Za-z0-9]{1,6}$") ? h_r(A, h_blatt(A, p), "\\.[A-Za-z0-9]{1,6}$", "") : h_blatt(A, p));
            size_t best = 0; int bn = 0;
            for (int i = 0; i < nh; i++) {
                const char *at = app_titel(k, hid[i]); const char *tn = bs_schl(k, titel_ohne_version(k, at ? at : ""));
                size_t l = strlen(tn);
                if (l >= 4 && strstr(on, tn)) { if (l > best) { best = l; w = i; bn = 1; } else if (l == best) bn++; }
            }
            if (best == 0 || bn != 1) { w = 0; for (int i = 1; i < nh; i++) if (strcmp(hid[i], hid[w]) < 0) w = i; }
        }
        eintrag *h = hk[w];
        bool war_ohne = f->OhneKachel;
        f->OhneKachel = false;   /* ab jetzt Teil des Blocks der App, kein eigener Block "ohne Kachel" mehr */
        ld_anhaengen(k, liste, &d, f, h);
        if (f->Begleit != h) { f->OhneKachel = war_ohne; continue; }
        if (kopf) {   /* was unter ihm stand, kommt mit: direkt dahinter, im Bereich der App */
            int fi = -1;
            for (int e = 0; e < n; e++) if (liste->e[e] == f) fi = e;
            for (int e = 0; fi >= 0 && e < n; e++) {
                eintrag *g = liste->e[e];
                if (g == f || g->Begleit != f) continue;
                if (g->Kat != h->Kat) { if (!g->KatHer) g->KatHer = g->Kat; g->Kat = h->Kat; }
                if (!g->Erkannt) g->Erkannt = true;   /* wie der Kopf: nur angezeigt, eigener Haken */
                if (e > fi + 1) { memmove(&liste->e[fi + 2], &liste->e[fi + 1], sizeof(liste->e[0]) * (size_t)(e - fi - 1)); liste->e[fi + 1] = g; fi++; }
                else if (e < fi) {   /* Prüfung 667 (P2): d nur zurück, wenn der Untereintrag vor dem nächsten zu prüfenden stand (dann rückt ein ungeprüfter nach) */
                    memmove(&liste->e[e], &liste->e[e + 1], sizeof(liste->e[0]) * (size_t)(fi - e)); liste->e[fi] = g; fi--;
                    if (e <= d) d--;
                    e--;
                }
                else fi = e;
            }
        }
        const char *andere = "";
        for (int i = 0; i < nh; i++) if (i != w) { const char *t = app_titel(k, hid[i]); andere = VERB(A, andere, andere[0] ? ", " : "", t && t[0] ? t : hid[i]); }
        if (andere[0] && !f->Bezug) f->Bezug = VERB(A, T("Gehört auch zu ", "Also belongs to "), andere, ".");   /* Prüfung 667 (P3): ohne Begründung, die nicht immer stimmt */
        kern_melde(k, VERB(A, "   ", p, TP(" - Besitzer über die Programme: im Block von ", " - owner from the programs: in the block of "), h->Text ? h->Text : "?",
                           " (", hid[w], ")", andere[0] ? VERB(A, TP(", auch ", ", also "), andere) : "",
                           kopie ? TP(" - dieselbe Programmdatei liegt im Ordner der App", " - the same program file is in the app's folder")
                                 : TP(" - die Programme, die den Ordner als ihren eigenen nennen, gehören zu dieser App", " - the programs naming the folder as their own belong to this app")));
    }
    /* "von dir hochgeladen" stimmt nicht, wenn die Datei dieselbe ist wie ein Programm im Ordner einer installierten App - auch wenn der
     * Eintrag über eine andere Regel im Block steht (gleicher Name, unter seinem Daten-Ordner): dann heißt er "Programmdatei von <App>",
     * genannt wird die App, in deren Block er steht (Kopf-Kette); steht er im Block einer anderen App oder für sich, bleibt es, wie es ist */
    for (int d = 0; d < liste->n; d++) {
        eintrag *f = liste->e[d];
        if (f->AblageVon || !kern_selbst_hochgeladen(f) || f->PfadeBasis.n != 1) continue;
        sliste ids = {0};
        if (!bs_kopien(k, f->PfadeBasis.e[0], &ids) || ids.n == 0) continue;
        const eintrag *h = f;
        for (int s2 = 0; s2 < 8 && h && !h->KachelId; s2++) h = h->ToolKachel ? h->ToolKachel : h->Begleit;
        const char *hid = h ? kopf_kennung(h) : NULL;
        if (!hid || !sl_enthaelt(&ids, hid)) continue;
        const char *t = app_titel(k, hid);
        f->AblageVon = t && t[0] ? t : hid;
    }
}
static void letzter_durchgang(kern *k, pliste *liste)
{
    const int n = liste->n;
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (f->ToolKachel || f->Begleit || f->KachelId || f->Kachel || f->Jailbreak || f->SmDatei || f->Teil || f->Gesperrt || f->Erkannt
            || f->OhneKachel || f->PkgArt || f->KrakenId || f->PfadeBasis.n != 1 || (f->Kat != 5 && f->Kat != 6)) continue;
        bool kopf = false;
        for (int e = 0; e < n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->ToolKachel == f || g->Begleit == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
        if (kopf) continue;
        const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0];
        htreffer md = h_mt(A, p, "^/user/data/([^/]+)$");
        const char *y = md.ok && !name_ist_datei(md.gr[1]) && !h_gleich(md.gr[1], "homebrew") ? md.gr[1] : NULL;
        eintrag *h = NULL; const char *wie = NULL; bool zwei = false, rez = false;
        /* 1. Rezept */
        const sliste *al = y && REZ_AN ? mt_hole(&REZ_ALLE, y) : NULL;
        for (int i = 0; al && i < al->n && !zwei; i++) {
            const char *nm, *id;
            if (rez_eintrag(k, al->e[i], y, &nm, &id)) continue;
            rez = true;
            eintrag *t = NULL; int tn = 0;
            const char *nk = nm[0] ? tool_schluessel(k, ohne_ps5(k, titel_ohne_version(k, nm))) : "";
            for (int e = 0; e < n; e++) {
                eintrag *g = liste->e[e];
                if (g == f || !ld_kopf(k, g)) continue;
                const char *gk = kopf_kennung(g);
                bool passt = id[0] ? (gk && !strcmp(gk, id)) : (strlen(nk) >= 4 && ld_name(k, g) && !strcmp(ld_name(k, g), nk));
                if (passt && g != t) { t = g; tn++; }
            }
            if (tn != 1) zwei = true;
            else if (h && h != t) zwei = true;
            else h = t;
        }
        if (rez) { if (zwei || !h) continue; wie = T("das Programm nennt den Ordner als seinen eigenen", "the program names the folder as its own"); }
        if (!h) continue;
        ld_anhaengen(k, liste, &d, f, h);
        if (f->Begleit == h) kern_melde(k, VERB(A, "   ", p, T(" - letzter Durchgang: im Block von ", " - last pass: in the block of "), h->Text ? h->Text : "?", " (", wie, ")"));
    }
}
/* NEU 1.9 (da_Chris86 22.12.2026 17:45, .23: "GEHÖRT DAS MIT NEXHEN NICHT ZUSAMMEN"): nexHENs Einstellungen (/user/data/nexHEN) und die
 * Symbole seiner Toolbox im Systembereich (kern_nexhen_symbol) standen als zwei Zeilen da - jetzt ein Block "nexHEN". Nur Anzeige wie
 * letzter_durchgang (Begleit: eigener Haken je Teil, Bereich und Bild wie der Block); am Löschen und Sichern ändert sich nichts. */
static void nexhen_block(kern *k, pliste *liste)
{
    int dn = -1, ds = -1;
    for (int i = 0; i < liste->n; i++) {
        const eintrag *f = liste->e[i];
        if (f->Begleit || f->ToolKachel || f->PfadeBasis.n < 1) continue;
        if (f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], "(?i)^/user/data/nexHEN$")) dn = i;
        else if (kern_nexhen_symbol(f->PfadeBasis.e[0])) ds = i;
    }
    if (dn < 0 || ds < 0) return;
    eintrag *h = liste->e[dn], *f = liste->e[ds];
    ld_anhaengen(k, liste, &ds, f, h);
    if (f->Begleit == h) { h->BlockName = "nexHEN"; kern_melde(k, TP("   nexHEN: Einstellungen und Symbole der Toolbox in einem Block", "   nexHEN: settings and icons of the toolbox in one block"));   /* 2.0 (#2859): stand deutsch im englischen Protokoll */ }
}
/* 1.3 (Freigabe da_Chris86 20.11.2026 17:47): der Unterordner /user/data/<Baukasten>/<Kennung> (kennung_unterordner) steht im Block der
 * Kachel mit dieser Kennung - Erkannt + Begleit wie erkannt_anzeigen: eigener Haken, der Block-Haken nimmt ihn nicht mit, die vollständige
 * Bereinigung auch nicht (kern_auswahl.c komplett_basis). Nur Anzeige, keine Zuordnung beim Löschen. */
static void kennung_erkannt(kern *k, pliste *liste)
{
    const int n = liste->n;
    for (int i = 0; i < KO_PFAD.n; i++) {
        int d = -1;
        for (int e = 0; e < n; e++) { eintrag *f = liste->e[e]; if (f->PfadeBasis.n == 1 && !strcmp(f->PfadeBasis.e[0], KO_PFAD.e[i])) { d = e; break; } }
        if (d < 0) continue;
        eintrag *f = liste->e[d];
        if (f->ToolKachel || f->Begleit || f->KachelId || f->Kachel || f->Jailbreak || f->SmDatei || f->Teil || f->Gesperrt || f->Erkannt) continue;
        bool kopf = false;
        for (int e = 0; e < n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->ToolKachel == f || g->Begleit == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
        if (kopf) continue;
        eintrag *h = NULL; int kn = 0;
        for (int t2 = 0; t2 < n; t2++) { eintrag *g = liste->e[t2]; if (g != f && g->KachelId && !g->Gesperrt && !strcmp(g->KachelId, KO_ID.e[i]) && !g->SmDatei && (!g->Teil || ist_teil(g, "Spiel"))) { h = g; kn++; } }
        if (kn != 1 || h->ToolKachel || h->Begleit) continue;
        int ziel = -1;
        for (int e = 0; e < n; e++) {
            const eintrag *w = liste->e[e];
            if (w->SmDatei && w->SmKachel) w = w->SmKachel;
            for (int j = 0; j < 8 && w != h && (w->ToolKachel || w->Begleit); j++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
            if (w == h) ziel = e;
        }
        if (ziel < 0) continue;
        f->Erkannt = true; f->Begleit = h;
        f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
        if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
        if (d < ziel) { memmove(&liste->e[d], &liste->e[d + 1], sizeof(liste->e[0]) * (size_t)(ziel - d)); liste->e[ziel] = f; }
        else if (d > ziel + 1) { memmove(&liste->e[ziel + 2], &liste->e[ziel + 1], sizeof(liste->e[0]) * (size_t)(d - ziel - 1)); liste->e[ziel + 1] = f; }
    }
}
/* NEU 1.3 (da_Chris86 21.11.2026): ein Ordner wie /user/data/ps5-react, dessen einzige Kennung (PPSA99471) keine Kachel mehr hat, heißt
 * nicht nur "ps5-react", sondern "ps5-react – Daten von Jobee'sLair (Kachel nicht mehr da)". Der Name kommt aus den Belegen der Kennung
 * (name_belegt) oder aus einem Spiel-Abbild mit dieser Kennung. Ohne sicheren Namen bleibt die Zeile, wie sie ist. Nur Anzeige. */
static void kennung_ohne_kachel(kern *k, pliste *liste)
{
    for (int i = 0; i < KO_OHNE_ORDNER.n; i++) {
        eintrag *f = NULL;
        for (int e = 0; e < liste->n; e++) { eintrag *g = liste->e[e]; if (g->PfadeBasis.n == 1 && !strcmp(g->PfadeBasis.e[0], KO_OHNE_ORDNER.e[i])) { f = g; break; } }
        if (!f || f->Gesperrt || f->Kachel || f->KachelId || f->ToolKachel || f->Begleit || f->Jailbreak || f->Teil) continue;
        /* PS5-Test 21.11.2026 13:51: mehrere Kennungen ("A,B") - nur wenn ALLE einen sicheren Namen haben */
        const char *namen = NULL; bool alle = true; int anz = 0;
        for (const char *z = KO_OHNE_ID.e[i]; z && *z && alle; ) {
            const char *km = strchr(z, ','); const char *id = km ? a_kopie_n(A, z, (size_t)(km - z)) : z, *nm = NULL; int art = 3;
            const char *t = name_belegt(k, id, &art);
            if (art <= 2 && t && t[0]) nm = t;
            for (int e = 0; !nm && e < liste->n; e++) {
                const eintrag *g = liste->e[e];
                if (g->Art != ART_ABBILD || !g->TextBasis) continue;
                htreffer m = h_mt(A, g->TextBasis, VERB(A, "\\[", kern_spiel_marke_rx(A), ": (.+?) \\(", id, "\\)\\]"));
                if (m.ok && m.gr[1][0]) nm = m.gr[1];
            }
            if (!nm) alle = false;
            else { namen = namen ? VERB(A, namen, km ? ", " : T(" und ", " and "), nm) : nm; anz++; }
            z = km ? km + 1 : NULL;
        }
        if (!alle || !namen) continue;
        const char *nm = namen; (void)anz;
        const char *zus = VERB(A, T(" – Daten von ", " – data of "), nm, T(" (Kachel nicht mehr da)", " (tile gone)"));
        f->Text = VERB(A, f->Text ? f->Text : "", zus);
        if (f->TextBasis) f->TextBasis = VERB(A, f->TextBasis, zus);
    }
}
/* NEU 1.3 (da_Chris86 21.11.2026 11:29, nach dem groben Fehler mit BlackBox: "sowas sollte niemals passieren ... die universelle Trennung oder
 * Erkennung hat hier wiedereinmal deutlich versagt"): SCHLUSSPRÜFUNG über die fertige Liste - egal, auf welchem Weg ein Eintrag entstanden ist.
 * Daten einer App unter /user/data/<Ordner>/<Kennung> (kennung_unterordner) gehören in den Block der Kachel mit dieser Kennung, wenn es genau eine
 * gibt (gleiche Regel wie dort: bekannte Tools und homebrew haben eigene Regeln und bleiben, wie sie sind). Zwei Fälle:
 *  1. ein Eintrag liegt in so einem Ordner, steht aber nicht im Block dieser Kachel: steht er für sich, kommt er dorthin ("<App> – Daten", eigener
 *     Haken wie kennung_erkannt); sonst wird er gesperrt - lieber nicht anbieten als unter falschem Namen;
 *  2. ein Eintrag ist der Ordner /user/data/<Ordner> selbst und darin liegt noch so ein Kennungs-Ordner (er wurde nicht herausgelöst): gesperrt -
 *     sonst nähme das Löschen des Ordners die Daten der App mit.
 * Jeder Fall steht im Protokoll. Nur Anzeige und Sperre - nie wird dadurch etwas zum Löschen dazugenommen. */
static const eintrag *schluss_kopf(const eintrag *f)
{
    for (int j = 0; j < 8 && f; j++) {
        const eintrag *n = f->SmDatei && f->SmKachel ? f->SmKachel : f->ToolKachel ? f->ToolKachel : f->Begleit;
        if (!n) break;
        f = n;
    }
    return f;
}
static eintrag *schluss_kachel(pliste *liste, const char *id, int *anz)   /* dieselbe Regel wie kennung_unterordner */
{
    eintrag *t = NULL; *anz = 0;
    for (int i = 0; i < liste->n; i++) { eintrag *g = liste->e[i]; if (g->KachelId && !strcmp(g->KachelId, id) && !g->SmDatei && (!g->Teil || ist_teil(g, "Spiel"))) { t = g; (*anz)++; } }
    return t;
}
static bool schluss_ordner_frei(kern *k, const char *x)
{
    return x && x[0] && !h_gleich(x, "homebrew") && !h_m(x, "(?-i)^[A-Z]{4}\\d{5}") && !tool_bekannt(k, x) && !kern_bekannte_app(x, NULL, NULL);
}
static void schluss_sperren(kern *k, eintrag *f, const char *p, const char *id, const char *was)
{
    const char *t = app_titel(k, id); if (!t || !t[0]) t = id;
    f->Gesperrt = true;
    f->SperrGrund = VERB(A, T("enthält Daten von ", "contains data of "), t, " (", id, T(") – sie stehen nicht in ihrem Block, darum gesperrt", ") – they are not in its block, so it is locked"));
    kern_melde(k, VERB(A, T("Schlussprüfung: ", "Final check: "), p, " - ", was, " ", t, " (", id, T(") – gesperrt", ") – locked")));
}
static void kennung_schluss(kern *k, pliste *liste)
{
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        if (f->Gesperrt || f->KachelId || f->Kachel || f->Jailbreak || f->SmDatei) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            htreffer m = h_mt(A, p, "^/user/data/([^/]+)/([A-Z]{4}\\d{5})(?:/|$)");
            if (m.ok) {   /* Fall 1 */
                const char *id = m.gr[2]; int nt = 0;
                if (!schluss_ordner_frei(k, m.gr[1])) continue;
                eintrag *t = schluss_kachel(liste, id, &nt);
                if (nt == 0 || t->Gesperrt) continue;   /* keine Kachel (oder eine gesperrte): nichts zu prüfen */
                bool richtig = false;   /* Codex-Prüfung 524 (Befund 4): die Kennung irgendwo in der Kopf-Kette zählt (verschachtelte Blöcke) */
                for (const eintrag *w = f; w && !richtig; w = w->SmDatei && w->SmKachel ? w->SmKachel : w->ToolKachel ? w->ToolKachel : w->Begleit) {
                    if (w != f && w->KachelId && !strcmp(w->KachelId, id)) richtig = true;
                    if (w == schluss_kopf(f)) break;
                }
                if (richtig) continue;   /* steht richtig */
                bool kopf = false;
                for (int e = 0; e < liste->n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->ToolKachel == f || g->Begleit == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
                int ziel = -1;
                if (nt == 1 && !kopf && !f->ToolKachel && !f->Begleit && !f->Teil && !f->Erkannt && f->PfadeBasis.n == 1)   /* Codex-Prüfung 524 (Befund 4): auch unter einer Kachel, die selbst in einem Block steht */
                    for (int e = 0; e < liste->n; e++) {
                        const eintrag *w = liste->e[e];
                        if (w->SmDatei && w->SmKachel) w = w->SmKachel;
                        for (int s = 0; s < 8 && w != t && (w->ToolKachel || w->Begleit); s++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
                        if (w == t) ziel = e;
                    }
                if (ziel < 0) { schluss_sperren(k, f, p, id, T("liegt im Ordner von", "is in the folder of")); break; }
                const char *tt = app_titel(k, id);
                const char *alt = f->Text ? f->Text : "";
                f->Text = f->TextBasis = VERB(A, "   – ", tt && tt[0] ? tt : id, T(" – Daten", " – data"));
                f->Erkannt = true; f->Begleit = t;
                if (f->Kat != t->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = t->Kat; }
                if (i < ziel) { memmove(&liste->e[i], &liste->e[i + 1], sizeof(liste->e[0]) * (size_t)(ziel - i)); liste->e[ziel] = f; i--; }
                else if (i > ziel + 1) { memmove(&liste->e[ziel + 2], &liste->e[ziel + 1], sizeof(liste->e[0]) * (size_t)(i - ziel - 1)); liste->e[ziel + 1] = f; }
                kern_melde(k, VERB(A, T("Schlussprüfung: ", "Final check: "), p, T(" stand als \"", " was listed as \""), alt,
                                   T("\" – gehört zu ", "\" – belongs to "), tt && tt[0] ? tt : id, " (", id, T("), in ihren Block gestellt", "), moved to its block")));
                break;
            }
            htreffer mo = h_mt(A, p, "^/user/data/([^/]+)$");   /* Fall 2 */
            if (!mo.ok || !schluss_ordner_frei(k, mo.gr[1])) continue;
            dliste *volatile l = NULL;
            VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
            bool gesperrt = false;
            for (int c = 0; l && c < l->n && !gesperrt; c++) {
                const char *id = l->e[c].name; int nt = 0;
                if (!l->e[c].ist_ordner || l->e[c].ist_link || !h_m(id, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
                eintrag *t = schluss_kachel(liste, id, &nt);
                if (nt == 0 || t->Gesperrt) continue;
                const eintrag *h = schluss_kopf(f);
                if (h && h->KachelId && !strcmp(h->KachelId, id)) continue;
                schluss_sperren(k, f, VERB(A, p, "/", id), id, T("wurde nicht herausgelöst, gehört zu", "was not separated, belongs to"));
                gesperrt = true;
            }
            if (gesperrt) break;
        }
    }
}
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 16:00: "shadowmount – Einstellungen" ohne Bild - "warum nimmt es das nicht von der ELF?"; "gt7p" ohne
 * das Bild von GT7Patcher): ein Daten-Ordner /user/data/<Ordner> ohne Kachel zeigt das Bild der Programmdatei, die ihn als ihren eigenen nennt
 * (BILD_PROG aus rezept_payloads - das Programm schreibt den Ordner selbst im Klartext). Nur Programme, deren Bild bekannt ist (BILD_ORT). Bei
 * mehreren: das eine, dessen Dateiname mit dem Ordnernamen beginnt; sonst keins (nicht raten). Nur Anzeige - an Zuordnung, Haken und Löschen
 * ändert sich nichts. */
static bool bild_prog_da(kern *k, const char *p)
{
    const char *ks = kern_elf_bildschluessel(A, p);
    const char *von = mt_hat(&k->ELF_BILD_VON, ks) ? (const char *)mt_hole(&k->ELF_BILD_VON, ks) : NULL;
    return von && mt_hat(&k->BILD_ORT, ks) && !strcmp(von, p);
}
/* NEU 1.4 (da_Chris86 29.11.2026 15:52: "etaHEN wird aus dem Payload Manager geladen, da ist ja auch ein Bild drin"): liegt keine
 * Programmdatei auf der Konsole (der Payload Manager lädt etaHEN direkt), zeigt ein Eintrag das Bild aus dem Katalog eines
 * Payload-Verwalters, dessen Dateiname ohne Version genau so heißt (etaHEN = etaHEN_2.5B.bin, kern_elf_katalog_schluessel). Passen dazu
 * verschiedene Bilder, keines (wie bei den Programmdateien). Das Bild bekommt einen eigenen Schlüssel ("katalog:<Name>") - nur Anzeige. */
static void bild_aus_katalog(kern *k, eintrag *f, const char *name)
{
    if (f->BildDatei || !name || !name[0]) return;
    elf_katalog_laden(k);   /* Codex-Prüfung 576 (P3): auch wenn keine Programmdatei den Katalog schon geladen hat */
    if (k->ELF_KAT_STAND <= 0) return;
    const char *nk = kern_elf_katalog_schluessel(A, name);
    if (strlen(nk) < 4) return;
    const kat_wert *w = mt_hole(&k->ELF_KAT_NAME, nk);
    if (!w || !w->ort || !w->ort[0]) return;
    const char *q = VERB(A, "katalog:", nk), *ks = kern_elf_bildschluessel(A, q);
    const char *von = mt_hat(&k->ELF_BILD_VON, ks) ? (const char *)mt_hole(&k->ELF_BILD_VON, ks) : NULL;
    if (von && strcmp(von, q) != 0) return;   /* Schlüssel schon von einer Datei belegt - nichts überschreiben */
    mt_setze(A, &k->BILD_ORT, ks, (void *)w->ort); mt_setze(A, &k->ELF_BILD_VON, ks, (void *)a_kopie(A, q));
    f->BildDatei = a_kopie(A, q);
}
static const char *payload_stamm(kern *k, const eintrag *f);
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: "ps4mount – leere Ordner (4)" ohne Bild, ps4mount.elf daneben mit Bild): ein Eintrag unter Apps,
 * der kein einzelner Daten-Ordner /user/data/<Ordner> ist (z. B. mehrere Ordner in /system_data) und dessen Zeile mit dem Namen eines
 * Programms beginnt ("<Name> – ..."), zeigt das Bild der Programmdatei mit genau diesem Namen (ohne Version, ohne "ps5-" - derselbe
 * Schlüssel wie payload_gruppen). Nur bei genau einem Programm (bzw. lauter gleichnamigen Kopien), nur mit bekanntem Bild - nur Anzeige. */
static void bild_nach_name(kern *k, pliste *liste, eintrag *f)
{
    if (f->Kat != 6 || !f->TextBasis) return;
    const char *t = f->TextBasis, *ov = kern_ort_vorsatz(f->Ort);
    if (ov[0] && txt_beginnt(t, ov)) t += strlen(ov);
    htreffer mn = h_mt(A, t, "^([^/]+?) – ");
    if (!mn.ok) return;
    const char *s = tool_schluessel(k, mn.gr[1]);
    if (strlen(s) < 4) return;
    const char *eins = NULL; int n = 0; bool gleich = true;
    for (int i = 0; i < liste->n; i++) {
        const eintrag *g = liste->e[i];
        if (g == f || g->PfadeBasis.n != 1) continue;
        const char *st = payload_stamm(k, g);
        if (!st) continue;
        st = h_r(A, h_r(A, st, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", "");
        if (strcmp(tool_schluessel(k, st), s) != 0 || !bild_prog_da(k, g->PfadeBasis.e[0])) continue;
        if (eins && !h_gleich(h_blatt(A, g->PfadeBasis.e[0]), h_blatt(A, eins))) gleich = false;
        if (!eins) eins = g->PfadeBasis.e[0];
        n++;
    }
    if (n >= 1 && gleich) f->BildDatei = eins;
    else bild_aus_katalog(k, f, mn.gr[1]);
}
static void bild_programme(kern *k, pliste *liste)
{
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        if (f->BildDatei || f->KachelId || f->Kachel || f->SmDatei || f->Teil || f->PkgArt) continue;
        if (f->ToolKachel && f->ToolKachel->KachelId) continue;   /* steht im Block einer Kachel - die hat ihr Bild */
        const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.n == 1 ? f->PfadeBasis.e[0] : NULL;
        htreffer m = h_mt(A, p ? p : "", "^/user/data/([^/]+)$");
        if (!m.ok) { bild_nach_name(k, liste, f); continue; }   /* NEU 1.4 */
        const sliste *bp = mt_hole(&k->BILD_PROG, m.gr[1]);
        const char *eins = NULL, *name = NULL; int n = 0, nn = 0;
        const char *sk = tool_schluessel(k, m.gr[1]); size_t sl = strlen(sk);
        for (int j = 0; bp && j < bp->n; j++) {
            if (!bild_prog_da(k, bp->e[j])) continue;
            eins = bp->e[j]; n++;
            if (sl >= 3 && !strncmp(tool_schluessel(k, h_blatt(A, bp->e[j])), sk, sl)) { name = bp->e[j]; nn++; }
        }
        /* NEU 1.3 (PS5-Test 21.11.2026: "nanodns – Einstellungen" ohne Bild - nanoDNS_0.4.elf liegt auf dem Stick UND hochgeladen beim
         * Payload Manager): dieselbe Programmdatei an mehreren Orten ist EIN Programm - heißen alle Kandidaten gleich, gilt der erste */
        bool gleich = n > 1;
        for (int j = 0; bp && j < bp->n && gleich; j++) if (bild_prog_da(k, bp->e[j]) && !h_gleich(h_blatt(A, bp->e[j]), h_blatt(A, eins))) gleich = false;
        if (n == 1 || gleich) f->BildDatei = eins; else if (nn == 1) f->BildDatei = name;
        if (!f->BildDatei && n == 0) bild_aus_katalog(k, f, m.gr[1]);   /* NEU 1.4: keine Programmdatei mit Bild - das Bild aus dem Katalog */
    }
    /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: "titan-core – Einstellungen", "davinci-core – Einstellungen" und garlic-savemgr.instance.lock
     * ohne Bild, die Programmdatei daneben im selben Block mit Bild): in einem Block OHNE Kachel zeigt der Kopf ohne eigenes Bild das Bild
     * seiner Programmdatei im Block (genau eine bzw. lauter gleichnamige), und jeder Teil ohne Bild das Bild des Blocks. Nur Anzeige. */
    for (int i = 0; i < liste->n; i++) {
        eintrag *h = liste->e[i];
        if (!h->OhneKachel || h->KachelId || h->Kachel || h->BildDatei) continue;
        if (h->PfadeBasis.n == 1 && payload_stamm(k, h) && bild_prog_da(k, h->PfadeBasis.e[0])) continue;   /* selbst ein Programm mit Bild */
        const char *eins = NULL; bool gleich = true;
        for (int j = 0; j < liste->n; j++) {
            const eintrag *c = liste->e[j];
            if (c->Begleit != h || c->PfadeBasis.n != 1 || !payload_stamm(k, c) || !bild_prog_da(k, c->PfadeBasis.e[0])) continue;
            if (eins && !h_gleich(h_blatt(A, c->PfadeBasis.e[0]), h_blatt(A, eins))) gleich = false;
            if (!eins) eins = c->PfadeBasis.e[0];
        }
        if (eins && gleich) h->BildDatei = eins;
    }
    for (int i = 0; i < liste->n; i++) {
        eintrag *c = liste->e[i]; const eintrag *h = c->Begleit;
        if (!h || !h->OhneKachel || h->KachelId || h->Kachel || c->BildDatei || c->KachelId) continue;
        const char *b = h->BildDatei ? h->BildDatei : (h->PfadeBasis.n == 1 && payload_stamm(k, h) && bild_prog_da(k, h->PfadeBasis.e[0])) ? h->PfadeBasis.e[0] : NULL;
        if (b) c->BildDatei = b;
    }
}
static bool kopie_echt(kern *k, const eintrag *f, const char *id);
/* Codex-Prüfung 83/85: eine PKG-Datei hängt nur an einem Spiel, das wirklich installiert ist - nicht an einem leeren Rest /user/app/<Nummer>
 * und nicht an einer toten ShadowMount-Kachel (Spieldatei fehlt, Zeile "… - ShadowMount: …") */
static bool pkg_kopf_installiert(kern *k, const eintrag *g, const char *id)
{
    if (g->Quelle && g->Quelle[0]) return true;                                            /* ShadowMount mit Spieldatei */
    if (!g->Teil && g->TextBasis && (strstr(g->TextBasis, " - ShadowMount: ") || strstr(g->TextBasis, T(" - ShadowMount: ", " - ShadowMount: ")))) return false;   /* tote ShadowMount-Kachel (Prüfung 644: auch fr "ShadowMount : ") */
    if (!ist_teil(g, "Spiel")) {   /* Codex-Prüfung 90: eine Tool-/App-Kachel mit LEEREM App-Ordner ist kein installiertes Programm */
        for (int j = 0; j < g->PfadeBasis.n; j++) {
            const char *p = g->PfadeBasis.e[j], *b = strrchr(p, '/');
            if (!b || strcmp(b + 1, id) != 0 || !h_m(p, "(^|/)user/app/[^/]+$")) continue;
            dliste *l = s_liste(k->S, p, false);
            return !l || l->n > 0;                         /* nicht lesbar: wie bisher installiert */
        }
        return true;
    }
    return kopie_echt(k, g, id);
}
/* Die Teile des Kopfs i hinter ihm: nach Ort (intern, M.2, USB-Speicher, USB-Stick), darin in Fundreihenfolge - sonst stünde z. B. eine ELF
 * vom Stick (vorher "Apps") vor den Daten auf der internen SSD (vorher "Sonstiges"), weil die Liste vorher nach Bereichen sortiert war.
 * NEU 1.0.7 (03.11.2026): unter einer Trophäen-Liste zuerst die weiteren Listen, dann der Fortschritt (Durchgang 0 = Listen).
 * NEU 1.0.8 (Orbit Store, Codex-Prüfung 108): eine zusammengeführte ShadowMount-Kachel (sm_mit) hängt nur zur Anzeige am Block (Begleit),
 * direkt hinter ihr ihre Spieldatei-Zeile (zu = -2) und ihre eigenen Teile - die hängen weiter an IHR (ToolKachel), wie bisher. */
static void bloecke_teile(kern *k, pliste *neu, pliste *liste, int n, int *zu, const bool *tr_liste, const bool *sm_mit, int i)
{
    for (int dg = 0; dg < 2; dg++)
    for (int o = -1; o <= ORT_USB_LAUFWERK; o++)
    for (int d = 0; d < n; d++) if (zu[d] == i) {
        eintrag *f = liste->e[d], *h = liste->e[i];
        bool ort_ok = (f->Ort >= ORT_INTERN && f->Ort <= ORT_USB_LAUFWERK) ? f->Ort == o : o == -1;
        if (!ort_ok) continue;
        if ((dg == 0) != tr_liste[d]) continue;
        f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
        if (sm_mit[d]) f->Begleit = h; else f->ToolKachel = h;
        /* unter ihre Kachel - Trophäen bleiben, wo sie sind; NEU 1.0.8: eine PKG-Datei immer zu ihrem Spiel (auch zur zweiten Kopie ohne Kachel).
         * Codex-Prüfung 108 (P3): wurde der Eintrag schon vorher verschoben (bereiche_107), bleibt seine Herkunft */
        /* NEU 1.0.10 (13.11.2026): auch unter ein Programm ohne Kachel (Kopf unter "Spiele") - Reste stehen dort, wo das Programm steht */
        /* NEU 1.5 (#587): Daten je App (MitApp) stehen immer im Bereich ihres Spiels - auch bei einem Spiel ohne Kachel-Eintrag */
        if (h->KachelId || (!h->Teil && !h->Kachel && h->Kat == 1) || (f->PkgArt && f->Kat != h->Kat) || f->MitApp) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
        pl_add(A, neu, f);
        if (!sm_mit[d]) continue;
        for (int s = 0; s < n; s++) {
            eintrag *sd = liste->e[s];
            if (zu[s] != -2 || sd->SmKachel != f) continue;
            if (sd->Kat != f->Kat) { if (!sd->KatHer) sd->KatHer = sd->Kat; sd->Kat = f->Kat; }
            pl_add(A, neu, sd);
        }
        bloecke_teile(k, neu, liste, n, zu, tr_liste, sm_mit, d);   /* ihre eigenen Teile (eine Ebene tiefer gibt es nicht) */
    }
}
/* NEU 1.5 (da_Chris86 03.12.2026, PS5-Test: /user/data/GTAIV stand unter Sonstiges mit "Inhalt unklar", obwohl GTA IV installiert ist -
 * "es kann nicht sein, dass wir bei jeder neuen App manuell schauen, wie das zugeordnet wird"): allgemeine Kürzel-Regel, keine Liste
 * einzelner Apps. Ein Ordner direkt unter /user/data gehört zu einem Spiel oder einer App, wenn sein Name GENAU (ohne Groß/Klein) dem
 * Kürzel des Titels entspricht (Anfangsbuchstaben, Zahlen und römische Zahlen ganz: "Tekken Tag Tournament 2" -> TTT2, "Grand Theft
 * Auto IV" -> GTAIV, Abkürzungen in Großbuchstaben bleiben auf Wunsch ganz: "GTA IV" -> GTAIV) oder dem Namensteil der Content-ID
 * (UP9000-PPSA94004_00-GTAIVPS500000000 -> GTAIV). Mindestens 4 Zeichen, genau ein Spiel passt - sonst nicht raten. */
static bool wort_roemisch(const char *w, size_t l)
{
    if (l < 1 || l > 4) return false;
    for (size_t i = 0; i < l; i++) if (w[i] != 'I' && w[i] != 'V' && w[i] != 'X') return false;
    return true;
}
static bool kuerzel_wortzeichen(unsigned char c) { return isalnum(c) || c == '\'' || c >= 0x80; }
static const char *titel_kuerzel(kern *k, const char *t, bool abkuerzung)
{
    size_t tl = strlen(t), on = 0; char *o = a_hole(A, tl + 1);
    for (size_t i = 0; i < tl;) {
        if (!kuerzel_wortzeichen((unsigned char)t[i])) { i++; continue; }
        size_t s = i; while (i < tl && kuerzel_wortzeichen((unsigned char)t[i])) i++;
        size_t l = i - s; bool ziffern = true, gross = true;
        for (size_t j = s; j < i; j++) { if (!isdigit((unsigned char)t[j])) ziffern = false; if (!isupper((unsigned char)t[j])) gross = false; }
        if (ziffern || wort_roemisch(t + s, l) || (abkuerzung && gross && l >= 2 && l <= 5)) { memcpy(o + on, t + s, l); on += l; }
        else if (isalnum((unsigned char)t[s])) o[on++] = t[s];
    }
    o[on] = 0;
    return o;
}
static const char *cid_stamm(kern *k, const char *id)
{
    const char *cid = NULL;
    const char *jd[2] = { VERB(A, "/user/appmeta/", id, "/param.json"), VERB(A, SYS_META "/", id, "/param.json") };
    for (int i = 0; i < 2 && !cid; i++) {
        const char *t = s_text(k->S, jd[i]);
        htreffer m = h_mt(A, t ? h_ohne_bom(t) : "", "\"contentId\"\\s*:\\s*\"([^\"]+)\"");
        if (m.ok) cid = m.gr[1];
    }
    if (!cid) {
        const char *sd[2] = { VERB(A, "/user/appmeta/", id, "/param.sfo"), VERB(A, SYS_META "/", id, "/param.sfo") };
        for (int i = 0; i < 2 && !cid; i++) { mtab h = sfo_von(k, sd[i]); if (mt_hat(&h, "CONTENT_ID") && str_sfo(A, mt_hole(&h, "CONTENT_ID"))[0]) cid = str_sfo(A, mt_hole(&h, "CONTENT_ID")); }
    }
    const char *lab = cid ? strrchr(cid, '-') : NULL;
    if (!lab || !lab[1]) return "";
    size_t l = strlen(++lab); char *o = a_hole(A, l + 1); memcpy(o, lab, l + 1);
    while (l > 0 && o[l - 1] == '0') o[--l] = 0;
    if (l > 3 && toupper((unsigned char)o[l - 3]) == 'P' && toupper((unsigned char)o[l - 2]) == 'S' && (o[l - 1] == '4' || o[l - 1] == '5')) o[l -= 3] = 0;
    for (size_t i = 0; i < l; i++) if (!isalnum((unsigned char)o[i])) return "";
    return o;
}
static int kuerzel_kopf(kern *k, pliste *liste, int n, const char **kid, const char **ktt, const char *oc, const char **cache, signed char *echt)
{
    int t1 = -1, z = 0, te = -1, ae = 0; const char *id1 = NULL; bool zwei_ids = false;
    for (int t = 0; t < n; t++) {
        if (!kid[t] || !h_m(kid[t], "(?-i)^[A-Z]{4}\\d{5}$")) continue;
        const char **c = cache + 3 * t;
        if (!c[0]) { const char *tt = ktt[t] ? ktt[t] : ""; c[0] = titel_kuerzel(k, tt, false); c[1] = titel_kuerzel(k, tt, true); c[2] = cid_stamm(k, kid[t]); }
        bool treffer = false;
        for (int j = 0; j < 3; j++) if (strlen(c[j]) >= 4 && !strcasecmp(c[j], oc)) treffer = true;
        if (!treffer) continue;
        if (!id1) id1 = kid[t]; else if (strcmp(id1, kid[t]) != 0) zwei_ids = true;
        t1 = t; z++;
        if (!echt[t]) echt[t] = pkg_kopf_installiert(k, liste->e[t], kid[t]) ? 1 : 2;
        if (echt[t] == 1) { te = t; ae++; }
    }
    if (z == 0 || zwei_ids) return -1;            /* kein oder mehr als ein Spiel passt: nicht raten */
    if (z == 1) return t1;
    return ae == 1 ? te : -1;                     /* dasselbe Spiel mit zwei Köpfen (#587): zur wirklich installierten Kopie */
}
static void kachel_bloecke(kern *k, pliste *liste)
{
    int n = liste->n;
    int *zu = a_hole(A, sizeof(int) * (size_t)(n > 0 ? n : 1));
    for (int i = 0; i < n; i++) zu[i] = -1;
    BE_F = a_hole(A, sizeof(eintrag *) * (size_t)(n > 0 ? n : 1)); BE_H = a_hole(A, sizeof(eintrag *) * (size_t)(n > 0 ? n : 1));
    BE_HAT = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1)); memset(BE_HAT, 0, sizeof(bool) * (size_t)(n > 0 ? n : 1)); BE_N = 0;
    SELBST = mt_neu(true);   /* NEU 1.9: Selbstauskunft der Ordner (selbst_name) je Zuordnung neu */
    signed char *echt = a_hole(A, (size_t)(n > 0 ? n : 1));   /* Codex-Prüfung 83: Kopf wirklich installiert? 0 = noch nicht geprüft, 1 ja, 2 nein */
    /* Köpfe: Kennung, Name, Alias */
    const char **kid = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1)), **ktk = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1));
    const char **ktt = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1)), **kid_ohne_jb = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1));
    bool *kjb = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));
    const char **kkz = NULL;   /* NEU 1.5: Kürzel je Kopf (Titel, Titel mit Abkürzungen, Content-ID), erst bei Bedarf */
    for (int i = 0; i < n; i++) {
        eintrag *g = liste->e[i]; kid[i] = kid_ohne_jb[i] = NULL; ktk[i] = ""; ktt[i] = ""; kjb[i] = false;
        if (!ist_block_kopf(g) && !(kjb[i] = ist_jb_kopf(g))) continue;
        kid[i] = kopf_kennung(g);
        if (!kjb[i]) kid_ohne_jb[i] = kid[i];
        ktt[i] = titel_ohne_version(k, kopf_titel(k, g, kid[i]));   /* NEU 1.0.8 (Befund 14) */
        ktk[i] = tool_schluessel(k, ktt[i]);
    }
    /* NEU 1.0.10 (PS5-Test 13.11.2026 21:04, da_Chris86: "warum ist der Playden-Ordner nicht unter dem Playden-Spiel ... das soll universell
     * sein"): ein Programm OHNE Kachel (Spiel-Ordner oder Spieldatei ohne Kachel, Kennung aus dem Programm gelesen: "[Spiel: Name (ID)]") ist
     * der Kopf seines Blocks, solange es zu dieser Kennung keine Kachel (keinen anderen Kopf) gibt - seine Daten-Ordner, Programmdateien und
     * Reste stehen dann unter ihm und in seinem Bereich, nach denselben Regeln wie bei jeder Kachel (keine Liste einzelner Apps). */
    for (int i = 0; i < n; i++) {
        eintrag *g = liste->e[i];
        if (kid[i] || kjb[i] || g->Jailbreak || g->SmDatei || g->Teil || g->Kachel || g->Gesperrt || g->PkgArt || g->RepoName || g->Kat != 1 || g->PfadeBasis.n != 1) continue;
        htreffer mk = h_mt(A, g->TextBasis, VERB(A, "\\[", kern_spiel_marke_rx(A), ": (.*) \\(([A-Z]{4}\\d{5})\\)\\]"));   /* 1 = Name, 2 = Kennung */
        if (!mk.ok) continue;
        bool frei = true;
        for (int t = 0; t < n && frei; t++) if (t != i && kid[t] && !strcmp(kid[t], mk.gr[2])) frei = false;
        if (!frei) continue;
        kid[i] = kid_ohne_jb[i] = mk.gr[2];
        ktt[i] = titel_ohne_version(k, mk.gr[1]);   /* Codex-Prüfung 210 (3): der aus dem Programm gelesene Name, nicht der Dateiname */
        ktk[i] = tool_schluessel(k, ktt[i]);
    }
    kopf_jb = kjb;
    nennt_gesamt = 0;   /* NEU 1.5: Lese-Grenze der Regel 2b je Zuordnung */
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->PfadeBasis.n == 0) continue;
        if (f->RepoName) continue;   /* NEU 1.0.10 (13.11.2026): Download eines Payload-Verwalters - ordnet repo_kopien_ordnen zu */
        if (f->Kat != 1 && f->Kat != 5 && f->Kat != 6) continue;
        /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12): eine PKG-Datei gehört zu dem Spiel bzw. der App mit ihrer Spielnummer (aus dem Kopf
         * der Datei, sonst aus dem Namen) - egal in welchem Ordner und auf welchem Speicher sie liegt. Ist es zweimal installiert (intern
         * und M.2), zur ersten Kopie. Nicht installiert: eigener Block (pkg_ohne_spiel). */
        if (f->PkgArt) {
            /* Codex-Prüfung 83 (P2): zuerst zu einem Spiel, das wirklich installiert ist (App-Ordner mit app.pkg bzw. eboot.bin, ShadowMount
             * mit Spieldatei). NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 08:46: "bei Spiele sind jetzt wieder Doppelteinträge ... einen
             * Reiter mit der PKG und weiter unten die Spieledateien und die Kachel"): ist von dem Spiel nur noch ein Rest da (Kachel mit leerem
             * App-Ordner wie L.A. Noire, tote ShadowMount-Kachel, Tool-Kachel mit leerem App-Ordner), steht die PKG-Datei trotzdem in SEINEM
             * Block - mit eigenem Text (PkgSpielFehlt). Einen Block "· nicht installiert" gibt es nur noch, wenn von dem Spiel gar nichts da ist. */
            if (f->PkgId) {
                int rest = -1;
                for (int t = 0; t < n; t++) if (kid[t] && !strcmp(kid[t], f->PkgId)) {
                    if (!echt[t]) echt[t] = pkg_kopf_installiert(k, liste->e[t], kid[t]) ? 1 : 2;
                    if (echt[t] == 1) { zu[d] = t; break; }
                    if (rest < 0) rest = t;
                }
                if (zu[d] < 0 && rest >= 0) { zu[d] = rest; f->PkgSpielFehlt = true; }
            }
            continue;
        }
        /* NEU 1.0.9 (#145): ein Teil einer App aus den Ordnern von ProsperoStore (merke_store) gehört nur zu der Kachel mit seiner Kennung -
         * nie nach Name oder Programm (sonst stünde z. B. die aufgehobene Fassung einer gelöschten App unter ProsperoStore und ginge nur mit
         * ihm); ohne eindeutige Kachel bleibt er für sich */
        if (f->StoreTeil) {
            htreffer ms = h_mt(A, f->PfadeBasis.e[0], "(?-i)/prosperostore/(?:previous|backup|trash|staging|receipts)/([A-Z]{4}[0-9]{5})(?:\\.zip|\\.json)?(?:/|$)");
            int t1 = -1, a1 = 0;
            for (int t = 0; ms.ok && t < n; t++) if (kid_ohne_jb[t] && !strcmp(kid_ohne_jb[t], ms.gr[1])) { t1 = t; a1++; }
            if (a1 == 1) zu[d] = t1;
            continue;
        }
        /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 08:46: "unter Apps gibt es Orbit ... da sind auch zwei Reiter"): der Entpack-Ordner von
         * Orbit Store (".orbit-extract-<Zahl>", auf da_Chris86s M.2 51,3 GB) enthält den Ordner des Spiels, das Orbit gerade entpackt
         * ("LIZARD Marvel's Spider-Man 2 01.004.003 PPSA03016"). Tragen alle Einträge darin dieselbe Spielnummer, gehört der Entpack-Ordner
         * zu diesem Spiel - wie die halb geladene .rar.part daneben - statt als eigene Zeile unter Apps zu stehen. Nur bei genau einem
         * passenden Spiel; ist der Ordner nicht lesbar, leer oder gemischt, bleibt er, wo er war (nicht raten).
         * Codex-Prüfung 102 (P3): nur ein echter Ordner - bei einer Verknüpfung entschiede sonst der Inhalt ihres Ziels. */
        if (f->PfadeBasis.n == 1 && h_m(h_blatt(A, f->PfadeBasis.e[0]), "^\\.orbit-extract-[0-9A-Za-z]+$")) {
            const char *op = f->PfadeBasis.e[0], *ob = h_blatt(A, op);
            dliste *el = NULL, *ol = NULL;
            VERSUCHE { el = s_liste(k->S, h_eltern(A, op), false); ol = s_liste(k->S, op, false); }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); el = ol = NULL; } ENDE_VERSUCHE;
            bool echt_ordner = false;
            for (int j = 0; el && j < el->n; j++) if (!strcmp(el->e[j].name, ob)) { echt_ordner = el->e[j].ist_ordner && !el->e[j].ist_link; break; }
            const char *oid = NULL; bool eins = echt_ordner && ol != NULL;
            for (int j = 0; ol && j < ol->n && eins; j++) {
                if (!strcmp(ol->e[j].name, ".") || !strcmp(ol->e[j].name, "..")) continue;
                htreffer mo = h_mt(A, ol->e[j].name, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
                if (!mo.ok || ol->e[j].ist_link) eins = false;
                else if (!oid) oid = mo.gr[1];
                else if (strcmp(oid, mo.gr[1]) != 0) eins = false;
            }
            if (eins && oid) {
                int t1 = -1, a1 = 0;
                for (int t = 0; t < n; t++) if (kid_ohne_jb[t] && !strcmp(kid_ohne_jb[t], oid)) { t1 = t; a1++; }
                if (a1 == 1) { zu[d] = t1; continue; }
            }
        }
        /* alle Pfade müssen demselben gehören */
        const char *oc = NULL; bool gleich = true;
        for (int j = 0; j < f->PfadeBasis.n && gleich; j++) {
            const char *b = besitzer_teil(k, f->PfadeBasis.e[j]);
            if (!b) gleich = false; else if (!oc) oc = b; else if (strcmp(oc, b) != 0) gleich = false;
        }
        if (!gleich || !oc) continue;
        /* 0. Codex-Prüfung 40 (1) / 41 (2): eine SPIELDATEI (PKG, Spiel-Abbild - oder ein Eintrag unter "Spiele") mit Spielnummer im
         * eigenen Namen gehört zu dem Spiel mit dieser Nummer, egal in welchem Ordner sie liegt (.../OrbitStore/Spiel-CUSA31001.pkg).
         * Gibt es dieses Spiel nicht (genau einmal), bleibt sie für sich - nie unter der App, nach der ihr Ordner heißt. Gewöhnliche
         * App-Ordner mit einer Nummer im Namen (z. B. playden/cache-CUSA31001) gehen den normalen Weg über ihren Besitzer.
         * Codex-Prüfung 86: der Rest eines Tool-Ordners (ToolOrdner) steht für den Ordner selbst - nie nach dem Namen einer Datei oder eines
         * Unterordners darin (Schritte 0 und 0b), sondern über seinen Besitzer (/user/data/<Tool>) wie der ganze Ordner. */
        if (!f->ToolOrdner) {
            const char *bid = NULL; bool alle = true;
            for (int j = 0; j < f->PfadeBasis.n && alle; j++) {
                const char *bl = h_blatt(A, f->PfadeBasis.e[j]);
                htreffer mb = h_mt(A, bl, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
                if (!mb.ok || !(f->Kat == 1 || h_m(bl, "(?i)\\.(pkg|iso|" ABBILD_ENDUNGEN ")$"))) { alle = false; continue; }
                if (!bid) bid = mb.gr[1]; else if (strcmp(bid, mb.gr[1]) != 0) alle = false;
            }
            if (alle && bid) {
                int t1 = -1, a1 = 0;
                for (int t = 0; t < n; t++) if (kid[t] && !strcmp(kid[t], bid)) { t1 = t; a1++; }
                if (a1 == 1) zu[d] = t1;
                continue;                          /* Spiel nicht (eindeutig) da: nicht raten */
            }
        }
        /* 0b. Codex-Prüfung 41 (1): liegt der Eintrag IN seinem Besitzer-Ordner (z. B. /mnt/ext1/OrbitStore/pldmgr_v0.6.3.elf) und heißt er
         * selbst GENAU wie eine Kachel (gleicher Name oder feste Zuordnung), gehört er zu dieser Kachel - nicht zu der, nach der der Ordner heißt */
        if (f->PfadeBasis.n == 1 && f->Kat != 1 && !f->ToolOrdner) {
            const char *bl = h_blatt(A, f->PfadeBasis.e[0]);
            if (strcmp(bl, oc) != 0) {
                htreffer pb = h_mt(A, bl, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?:elf|bin)$");
                const char *sb = pb.ok ? pb.gr[1] : (name_ist_datei(bl) ? h_r(A, bl, "\\.[A-Za-z][A-Za-z0-9]{0,7}$", "") : bl);
                const char *kb = tool_schluessel(k, sb);
                int t1 = -1, a1 = 0;
                kopf_payload = pb.ok;
                for (int t = 0; t < n; t++) if (kopf_zaehlt(kid, t, kb) && name_stufe(ktk[t], ktt[t], tool_alias(kid[t]), kb, sb) == 1) { t1 = t; a1++; }
                if (a1 == 1) { zu[d] = t1; continue; }
            }
        }
        /* 1. Kennung im Namen */
        htreffer mi = h_mt(A, oc, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
        /* NEU 1.9 (da_Chris86 19.12.2026 07:47: "wieso ist der Web-Zwischenspeicher von Cleanup immer noch unter Sonstiges?"): die Oberfläche
         * von PS5 Cleanup läuft als PSCL00002 (eigener Startordner) - ihr Web-Zwischenspeicher /system_data/httpcache/nobackup/PSCL00002
         * gehört zu PS5 Cleanup (Kennung der Kachel PSCL00001), nicht unter Sonstiges */
        if (mi.ok && !strcmp(mi.gr[1], "PSCL00002")) mi.gr[1] = "PSCL00001";
        if (mi.ok) {
            int t1 = -1, a1 = 0;
            /* NEU 1.0.8: Jailbreak-Kachel nur für Programmdateien. 1.0.10 (da_Chris86 12.11.2026 06:48: der Zwischenspeicher von YouTube stand
             * unter Sonstiges): auch die Daten je Kennung in /system_data (Zwischenspeicher, ps4mount) - sie gehören genau dieser App */
            const char **kk = h_m(oc, "(?i)\\.(elf|bin)$") || f->MitApp || h_m(f->PfadeBasis.e[0], "^/system_data/(?:httpcache|ps4mount)/") ? kid : kid_ohne_jb;   /* 1.3 (Codex 525 (2)): MitApp - auch wenn nur Dateien in /data/ps4mount da sind */
            for (int t = 0; t < n; t++) if (kk[t] && !strcmp(kk[t], mi.gr[1])) { t1 = t; a1++; }
            /* NEU 1.5 (#587: Web-Zwischenspeicher von Bloodborne stand unter Sonstiges - das Spiel hatte zwei Köpfe, den leeren Rest /user/app/
             * CUSA00900 intern und das installierte Spiel auf der M.2): Daten je App (MitApp, /system_data) gehören zu der Kopie, die wirklich
             * installiert ist - wie die PKG-Datei (Codex-Prüfung 83). Ist es genau eine, dorthin; sonst wie bisher nicht raten. */
            if (a1 > 1 && (f->MitApp || h_m(f->PfadeBasis.e[0], "^/system_data/(?:httpcache|ps4mount)/"))) {
                int te = -1, ae = 0;
                for (int t = 0; t < n; t++) if (kk[t] && !strcmp(kk[t], mi.gr[1])) {
                    if (!echt[t]) echt[t] = pkg_kopf_installiert(k, liste->e[t], kk[t]) ? 1 : 2;
                    if (echt[t] == 1) { te = t; ae++; }
                }
                if (ae == 1) { t1 = te; a1 = 1; }
            }
            if (a1 == 1) zu[d] = t1;
            continue;                              /* eine Spielnummer, die zu keiner (oder mehreren) Kachel(n) passt: nicht raten */
        }
        if (f->Kat == 1) continue;                 /* Spiele nur über die Kennung */
        /* 1b. NEU 1.0.9 (#146): Daten-Ordner einer bekannten App unter /data (APP_DATEN, aus ihrem Quellcode) - fest zur Kachel mit dieser
         * Kennung, vor dem Namensvergleich; ist die App nicht (eindeutig) da, gelten die übrigen Regeln wie bisher */
        {   /* Codex-Prüfung 137 (P2): nur /user/data/<Ordner> selbst (so ist er belegt) - nie ein gleichnamiger Ordner in homebrew */
            htreffer mb = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)(?:/|$)");
            const char *aids[4]; int an = 0;
            if (mb.ok && !h_gleich(mb.gr[1], "homebrew") && h_gleich(mb.gr[1], oc)) an = kern_bekannte_app_ids(oc, aids, 4);
            if (an > 0) {   /* NEU 1.0.10: mehrere Kennungen je Ordner - genau eine davon muss als Kachel da sein */
                int ta = -1, aa = 0;
                for (int t = 0; t < n; t++) for (int j = 0; j < an; j++) if (kid_ohne_jb[t] && !strcmp(kid_ohne_jb[t], aids[j])) { ta = t; aa++; }
                if (aa == 1) { zu[d] = ta; continue; }
                /* NEU 2.1 (Wächter 02.01.2027): verschiedene Apps teilen sich den Ordner (" / " im Namen) und beide sind da - er steht für sich, sonst ginge er über den
                 * Namensvergleich mit einer von beiden weg (PS5LM und die Kachel "PS5LM Plus") */
                { const char *app = kern_bekannte_app(oc, NULL, NULL); if (aa > 1 && app && strstr(app, " / ")) { BE_HAT[d] = true; continue; } }   /* BE_HAT: auch die späteren Belege (Datei im Ordner, Programmdatei, Selbstauskunft) ordnen ihn keiner zu - Code-Prüfung 828 Nr. 4 */
            }
        }
        /* 1c. NEU 1.9 (Zuordnungs-Test 2 auf .102, 18.12.2026): /data/etaHEN/games ist ein gemeinsamer Spiele-Ordner - mindestens zehn
         * Programme nennen ihn (ShadowMount+, Spectrum Library, Kraken Mount, PS5Upload, Game Compressor, Davinci Core, TITAN CORE ...);
         * auf der .102 entstand er beim Start von ELF-Tools, etaHEN lief gar nicht. Liegt darin nichts außer dem LEEREN games, sind es keine
         * Einstellungen von etaHEN: Anzeige "etaHEN – leerer Ordner" (kern_art.c). Ein Besitzer wird nicht geraten (kein eindeutiger). */
        if (f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], "(?i)^/user/data/etaHEN$") && etahen_nur_leeres_games(k, f->PfadeBasis.e[0])) f->EtaLeer = true;
        /* Prüfung 750 Befund 5: eine gemeinsame Ablage /user/data/<games|music|cache|downloads|backup ...> (rez_gemeinsam, dieselbe Liste
         * wie belege.c und Schritt 4) gehört keinem Programm allein - nie über den Namen (Schritt 2) oder das Kürzel (Schritt 3) fest an
         * eine Kachel, auch wenn deren Titel so heißt oder damit beginnt. Bekannte App-Ordner (Schritt 1b) bleiben, wie sie sind. */
        {   htreffer mg = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)(?:/|$)");
            if (mg.ok && h_gleich(mg.gr[1], oc) && rez_gemeinsam(oc)) continue; }
        /* 2. Name (kopf_fuer_besitzer_namen, auch "ps5-" vorne) */
        int t1 = kopf_fuer_besitzer_namen(k, liste, n, kid, ktk, ktt, oc, f->Kat);
        /* Prüfung 792 P3-3: /user/data/<Ordner> einer bekannten App (APP_DATEN) gehört ihr, auch wenn sie fehlt - beginnt nur der Titel eines anderen
         * Spiels mit dem Ordnernamen (/data/horizon von Prospero Horizon und "Horizon Forbidden West"), ist das kein Beleg. Heißt die Kachel genau
         * wie der Ordner oder steckt der Name der App im Titel (oder umgekehrt), gilt sie weiter */
        if (t1 >= 0 && ktk[t1]) {
            htreffer mn = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)(?:/|$)"); const char *bn[4];
            if (mn.ok && h_gleich(mn.gr[1], oc) && kern_bekannte_app_ids(oc, bn, 4) > 0) {
                const char *app = kern_bekannte_app(oc, NULL, NULL), *ap = app ? tool_schluessel(k, app) : "", *ok = tool_schluessel(k, oc);
                size_t al = strlen(ap); if (al > 6 && !strcmp(ap + al - 3, "ps5")) ap = a_fmt(A, "%.*s", (int)(al - 3), ap);   /* Prüfung 793 P3-1: "Nuvio PS5" und die Kachel "Nuvio Pro" - wie 1.9 */
                if (strcmp(ktk[t1], ok) && !(ap[0] && (strstr(ktk[t1], ap) || strstr(ap, ktk[t1])))) t1 = -1;
            }
        }
        if (t1 >= 0) zu[d] = t1;
        else if (f->PfadeBasis.n == 1) { int t2 = kurzname_payload_kopf(k, n, kid_ohne_jb, ktk, oc, f->PfadeBasis.e[0]); if (t2 >= 0) zu[d] = t2; }
        /* 3. NEU 1.5: Kürzel-Regel (siehe kuerzel_kopf) - nur /user/data/<Ordner> selbst und was darin liegt, Name nur aus Buchstaben
         * und Ziffern, mindestens 4 Zeichen */
        if (zu[d] < 0 && f->PfadeBasis.n >= 1 && strlen(oc) >= 4 && h_m(oc, "^[A-Za-z0-9]+$")) {
            htreffer mk = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)(?:/|$)");
            const char *bk[4];   /* Codex-Prüfung 594 (P1): Ordner einer bekannten App (APP_DATEN) gehört ihr, auch wenn sie fehlt - nie per Kürzel einem anderen Spiel */
            if (mk.ok && !h_gleich(mk.gr[1], "homebrew") && h_gleich(mk.gr[1], oc) && kern_bekannte_app_ids(oc, bk, 4) == 0) {
                if (!kkz) { kkz = a_hole(A, sizeof(char *) * 3 * (size_t)(n > 0 ? n : 1)); memset(kkz, 0, sizeof(char *) * 3 * (size_t)(n > 0 ? n : 1)); }
                int t3 = kuerzel_kopf(k, liste, n, kid_ohne_jb, ktt, oc, kkz, echt);
                if (t3 >= 0) zu[d] = t3;
            }
        }
    }
    /* NEU 1.0.7 (PS5-Test 03.11.2026: ps5upload_startup.log stand unter Sonstiges, der Ordner ps5upload unter "PS5Upload Minion"): eine
     * Datei direkt in /user/data, deren Name mit dem Namen eines Daten-Ordners daneben beginnt (dahinter _ - oder .), gehört zu derselben
     * Kachel wie dieser Ordner. Bei zwei gleich langen passenden Ordnern verschiedener Kacheln: nicht raten. */
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (zu[d] >= 0 || kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->Gesperrt || f->PfadeBasis.n != 1) continue;
        if (f->Kat != 5 && f->Kat != 6) continue;
        htreffer mf = h_mt(A, f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
        if (!mf.ok || !name_ist_datei(mf.gr[1])) continue;
        int best = -1; size_t bl = 0; bool zwei = false;
        for (int e = 0; e < n; e++) {
            if (e == d || zu[e] < 0) continue;
            eintrag *g = liste->e[e];
            if (g->PfadeBasis.n != 1) continue;
            htreffer mg = h_mt(A, g->PfadeBasis.e[0], "^/user/data/([^/]+)$");
            if (!mg.ok || name_ist_datei(mg.gr[1])) continue;
            size_t lg = strlen(mg.gr[1]);
            if (lg < 3 || strlen(mf.gr[1]) <= lg || !gleich_ci_n(mf.gr[1], mg.gr[1], lg)) continue;
            char c = mf.gr[1][lg];
            if (c != '_' && c != '-' && c != '.') continue;
            if (lg > bl) { best = zu[e]; bl = lg; zwei = false; } else if (lg == bl && zu[e] != best) zwei = true;
        }
        if (best >= 0 && !zwei) zu[d] = best;
    }
    kopf_jb = NULL; kopf_payload = false;
    /* NEU 1.3 (da_Chris86 21.11.2026: "da lag irgendwo eine Datei, die dann ... hingewiesen hat"): Beleg 2 der festen Reihenfolge - die
     * Dateien im Ordner nennen die App. Liegt in /data/<Ordner> (oberste Ebene) eine Datei, deren Name eine Kachel nennt (ihr Name wie bei den
     * Namen oben, oder ihre Kennung: GT7Patcher.cfg, PPSA71034.json, ps5-react.lock), gehört der Ordner zu ihr - vor den bloßen Erwähnungen in
     * Programmen. Nur wenn alle Dateien, die eine Kachel nennen, dieselbe nennen; höchstens 64 Dateien, nur lesen, nie raten. */
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (zu[d] >= 0 || BE_HAT[d] || kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->Gesperrt || f->RepoName || (f->PfadeBasis.n != 1 && !f->ToolOrdner)) continue;
        if (f->Kat != 5 && f->Kat != 6) continue;
        const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0];
        htreffer md = h_mt(A, p, "^/user/data/([^/]+)$");
        if (!md.ok || name_ist_datei(md.gr[1]) || h_gleich(md.gr[1], "homebrew") || h_m(md.gr[1], "^[A-Z]{4}\\d{5}")) continue;
        /* NEU 1.8 (Arbeitsplan R2, Rückmeldungen #1363 #1372: /data/ps4mount -> SONIC, /data/ps5_autoloader und /data/payloads -> ShadowMount+,
         * /data/ps5-fg-patches -> GTA VI, /data/prospero-forwarder -> ein Forwarder-Spiel): Werkzeug- und Sammelordner enthalten Dateien,
         * die ein Spiel oder eine App nennen, ohne dazuzugehören - bekannte Tools, gemeinsame Ablagen (rez_gemeinsam) und Patch-/Forwarder-
         * Sammlungen nimmt diese Regel nicht. War ohnehin nur "erkannt" (Anzeige); am Löschen ändert sich nichts. */
        {   /* nur die feste Liste (REZ_AN aus) - nennt ein Programm den Ordner (Rezept), gelten weiter die Regeln dafür (gt7p: Mitschnitt 21.11.2026) */
            bool rez = REZ_AN; REZ_AN = false;
            bool fest = tool_bekannt(k, md.gr[1]);
            REZ_AN = rez;
            if (fest || rez_gemeinsam(md.gr[1]) || h_m(md.gr[1], "(?i)(^|[-_])(patch(es)?|forwarders?)([-_]|$)")) continue;
        }
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        if (!l || l->n > 64) continue;
        int ziel = -1; bool zwei = false; const char *wer = NULL;
        for (int i = 0; i < l->n && !zwei; i++) {
            if (l->e[i].ist_ordner || l->e[i].ist_link) continue;
            const char *nm = l->e[i].name;
            int t = -1;
            htreffer mk = h_mt(A, nm, "^([A-Z]{4}\\d{5})(?![0-9A-Za-z])");
            if (mk.ok) { for (int u = 0; u < n; u++) if (kid_ohne_jb[u] && !strcmp(kid_ohne_jb[u], mk.gr[1])) { t = u; break; } }
            else t = kopf_fuer_besitzer_namen(k, liste, n, kid_ohne_jb, ktk, ktt, nm, f->Kat);
            if (t == -2) zwei = true;
            else if (t >= 0) { if (ziel >= 0 && t != ziel) zwei = true; else { ziel = t; wer = nm; } }
        }
        kopf_payload = false;
        if (ziel < 0 || zwei) continue;
        if (beleg_fremder_ordner(k, md.gr[1], kid_ohne_jb[ziel])) {   /* hat ein anderes Programm ihn als eigenen: nicht raten */
            kern_melde(k, VERB(A, "   /data/", md.gr[1], T(": die Datei ", ": the file "), wer, T(" darin nennt ", " in it names "), app_titel(k, kid_ohne_jb[ziel]),
                               T(" - aber ein anderes Programm hat den Ordner als eigenen: ", " - but another program has the folder as its own: "), BF_WER ? BF_WER : "?"));   /* NEU 1.6 */
            continue;
        }
        be_merke(liste, d, ziel);   /* Codex-Prüfung 524: nur "erkannt" - ein Dateiname ist kein Beweis */
        kern_melde(k, VERB(A, "   /data/", md.gr[1], T(": die Datei ", ": the file "), wer, T(" darin nennt ", " in it names "), app_titel(k, kid_ohne_jb[ziel]),
                           T(" - in ihren Block", " - moved to its block")));
    }
    beleg_aus_programmen(k, liste, n, zu, kid_ohne_jb);   /* NEU 1.0.8: Belege nur aus den Programmen von App- und Tool-Kacheln (wie bisher) */
    /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026, gt7p stand allein, obwohl die Kachel GT7Patcher da ist): Beleg 4 der festen Reihenfolge - ein
     * Programm hat den Ordner als seinen eigenen (Rezept, oder sein gleichnamiges Programm liegt darin) und eine Kachel IST dieses Programm:
     * dieselbe Kennung oder derselbe Name (wie bei den Namen oben: gleich oder am Anfang, an einer Grenze). gt7patcher.elf nennt /data/gt7p
     * -> Kachel "GT7Patcher". Nur wenn alle Programme, die ihn als eigenen haben, auf genau EINE Kachel zeigen - sonst nicht raten. */
    for (int d = 0; REZ_AN && d < n; d++) {
        eintrag *f = liste->e[d];
        if (zu[d] >= 0 || BE_HAT[d] || kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->Gesperrt || f->RepoName || (f->PfadeBasis.n != 1 && !f->ToolOrdner)) continue;
        if (f->Kat != 5 && f->Kat != 6) continue;
        htreffer md = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
        if (!md.ok || name_ist_datei(md.gr[1])) continue;
        const sliste *al0 = mt_hole(&REZ_ALLE, md.gr[1]);
        sliste alle = {0};
        if (al0) sl_add_alle(A, &alle, al0);
        {   const char *eig = beleg_ordner_programm(k, md.gr[1]); if (eig) sl_add(A, &alle, VERB(A, eig, "\t")); }
        int ziel = -1; bool zwei = false, per_id = true; const char *wer = NULL;
        for (int i = 0; i < alle.n && !zwei; i++) {
            const char *nm, *id;
            if (rez_eintrag(k, alle.e[i], md.gr[1], &nm, &id)) continue;   /* NEU 1.3: liegt im Ordner selbst (ps_play) - kein anderer Besitzer */
            int t = -1;
            if (id[0]) { for (int u = 0; u < n; u++) if (kid_ohne_jb[u] && !strcmp(kid_ohne_jb[u], id)) { t = u; break; } }
            else if (nm[0]) { t = kopf_fuer_besitzer_namen(k, liste, n, kid_ohne_jb, ktk, ktt, nm, f->Kat); per_id = false; }
            if (t < 0) zwei = true;   /* Codex-Prüfung 524 (Befund 2): ein Besitzer ohne passende Kachel - nicht raten */
            else { if (ziel >= 0 && t != ziel) zwei = true; else { ziel = t; wer = nm; } }
        }
        if (ziel < 0 || zwei) continue;
        be_merke(liste, d, ziel);   /* Codex-Prüfung 524: nur "erkannt" - Namensgleichheit ist kein Beweis */
        if (per_id) f->BelegId = true;   /* NEU 1.9 (22.12.2026): alle Programme gehören über die Kennung zu dieser Kachel - belegt */
        kern_melde(k, VERB(A, "   /data/", md.gr[1], T(" gehört laut seiner Programmdatei zu ", " belongs according to its program file to "), wer ? wer : "?",
                           T(" - in den Block von ", " - moved to the block of "), app_titel(k, kid_ohne_jb[ziel])));
    }
    /* NEU 1.9: Beleg 5 - die Selbstauskunft des Ordners (selbst_name). Nennt er eine Kachel, kommt er als "erkannt" in ihren Block; nennt er
     * den Namen eines anderen Ordners ohne Besitzer (ps5-framegen-logs: "ps5-fg: ..."), steht er bei diesem; mehrere Ordner mit demselben
     * Namen stehen zusammen (der erste ist der Kopf). Sonst behält er seinen Platz und zeigt den Namen nur an - wenn er zum Ordner passt. */
    {
        int *kopf_s = a_hole(A, sizeof(int) * (size_t)(n > 0 ? n : 1));
        const char **sn_d = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1)), **on_d = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1));
        for (int d = 0; d < n; d++) { kopf_s[d] = -1; sn_d[d] = on_d[d] = NULL; }
        for (int d = 0; REZ_AN && d < n; d++) {
            eintrag *f = liste->e[d];
            if (zu[d] >= 0 || BE_HAT[d] || kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->Gesperrt || f->RepoName || f->Begleit || f->ToolKachel || (f->PfadeBasis.n != 1 && !f->ToolOrdner)) continue;
            if (f->Kat != 5 && f->Kat != 6) continue;
            htreffer md = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
            if (!md.ok || name_ist_datei(md.gr[1]) || h_gleich(md.gr[1], "homebrew")) continue;
            on_d[d] = md.gr[1];   /* Prüfung 684 (D): auch ein bekannter Ordner bleibt ein Ziel (ps5-framegen-logs nennt "ps5-fg") */
            /* Test auf der Testkonsole 16.12.2026 (Stufe A): kennt ein Programm auf der Konsole den Ordner als seinen eigenen (Rezept) oder
             * steht er in der Liste bekannter Tools, ordnet ihn das später zu - die Selbstauskunft greift nur, wo sonst niemand etwas weiß */
            if (tool_bekannt(k, md.gr[1])) continue;
            /* NEU 1.9 (Wächter 18.12.2026, Test .102: /data/tgovr stand als "gehört zu Ghost VR" ohne Block): ein Ordner aus PROG_DATEN (ohne
             * Kennung), den kein Programm laut Rezept als seinen eigenen hat, steht im Block der Kachel, die GENAU so heißt wie sein Programm
             * (Ghost VR legt ghostvr und tgovr an, das Rezept nimmt je Programm nur den meistgenannten Ordner). Nur gleicher Name (Stufe 1),
             * genau eine Kachel, kein fremdes Programm nennt ihn - sonst wie bisher. */
            bool bekannt = false;
            if (kern_bekannte_app(md.gr[1], NULL, NULL)) {
                const char *pa = NULL;
                for (int i = 0; PROG_DATEN[i].muster && !pa; i++) if (h_m(md.gr[1], PROG_DATEN[i].muster)) pa = PROG_DATEN[i].app;
                if (pa && !rezept_eintrag(md.gr[1])) {
                    const char *pk2 = tool_schluessel(k, pa);
                    kopf_payload = false;
                    int t = strlen(pk2) >= 3 ? kopf_fuer_namen(liste, n, kid_ohne_jb, ktk, ktt, pk2, pa, f->Kat) : -1;
                    if (t >= 0 && !strcmp(ktk[t], pk2) && !beleg_fremder_ordner(k, md.gr[1], kid_ohne_jb[t])) {
                        be_merke(liste, d, t);
                        kern_melde(k, VERB(A, "   /data/", md.gr[1], TP(" gehört zu ", " belongs to "), pa,
                                           TP(" - in den Block der gleichnamigen Kachel", " - moved to the block of the tile with that name")));
                        continue;
                    }
                } else continue;
                bekannt = true;   /* Prüfung 713 P3-4: Kachel heißt anders als das Programm ("PS5 Cooling & System Center - Pro") - Wort für Wort wie unten */
            }
            {   /* Ordnername Wort für Wort im längeren Namen genau einer Kachel ("PS5-Cooling-Center" - "PS5 Cooling & System Center - Pro") */
                int tw = -1, nw = 0;
                for (int t = 0; t < n; t++) if (kid_ohne_jb[t] && ktt[t][0] && woerter_im_titel(md.gr[1], ktt[t])) { tw = t; nw++; }
                if (nw == 1 && !beleg_fremder_ordner(k, md.gr[1], kid_ohne_jb[tw])) {
                    be_merke(liste, d, tw);
                    kern_melde(k, VERB(A, "   /data/", md.gr[1], TP(" heißt Wort für Wort wie ", " is named word for word like "), app_titel(k, kid_ohne_jb[tw]),
                                       TP(" - in ihren Block (erkannt)", " - moved to its block (detected)")));
                    continue;
                }
            }
            if (bekannt) continue;
            const char *sn = selbst_name(k, md.gr[1]);
            if (!sn) continue;
            sn_d[d] = sn;
            kopf_payload = false;
            int t = kopf_fuer_namen(liste, n, kid_ohne_jb, ktk, ktt, tool_schluessel(k, sn), sn, f->Kat);
            if (t >= 0 && !beleg_fremder_ordner(k, md.gr[1], kid_ohne_jb[t])) {
                be_merke(liste, d, t);   /* nur "erkannt" - eine Selbstauskunft ist kein Beweis */
                kern_melde(k, VERB(A, "   /data/", md.gr[1], TP(" nennt sich in seinen eigenen Dateien \"", " names itself \""), sn,
                                   TP("\" - in den Block von ", "\" in its own files - moved to the block of "), app_titel(k, kid_ohne_jb[t])));
                sn_d[d] = NULL;
            }
        }
        /* kopf_s: -1 frei, -2 ist Kopf (andere stehen bei ihm - er selbst wird nicht mehr eingereiht, Prüfung 683 P3-9), >= 0 steht bei */
        for (int d = 0; d < n; d++) {
            if (!sn_d[d] || BE_HAT[d]) continue;
            bool istkopf = kopf_s[d] == -2;   /* Prüfung 684 (C): schon Kopf - nicht mehr einreihen, aber den eigenen Namen zeigen (unten) */
            const char *ks = tool_schluessel(k, sn_d[d]);
            int g = -1;
            for (int e = 0; !istkopf && e < n && g < 0; e++) if (e != d && on_d[e] && !BE_HAT[e] && kopf_s[e] < 0 && !strcmp(tool_schluessel(k, on_d[e]), ks)) g = e;   /* ein Ordner, der so heißt */
            /* erster mit demselben Namen - Prüfung 683 (P3-5): nur, wenn der Name zu beiden Ordnern passt (keine Allerweltszeile) */
            for (int e = 0; !istkopf && e < d && g < 0; e++) if (sn_d[e] && !BE_HAT[e] && kopf_s[e] < 0 && !strcmp(tool_schluessel(k, sn_d[e]), ks)
                                                     && selbst_zum_ordner(k, sn_d[d], on_d[d]) && selbst_zum_ordner(k, sn_d[e], on_d[e])) g = e;
            if (g >= 0) {
                be_merke(liste, d, g); kopf_s[d] = g; kopf_s[g] = -2;
                kern_melde(k, VERB(A, "   /data/", on_d[d], TP(" nennt sich in seinen eigenen Dateien \"", " names itself \""), sn_d[d],
                                   TP("\" - steht bei /data/", "\" in its own files - placed with /data/"), on_d[g]));
            } else if (selbst_zum_ordner(k, sn_d[d], on_d[d])) {
                ((eintrag *)liste->e[d])->SelbstName = sn_d[d];   /* auch bei gleichem Namen: bestätigt, dass es die Daten dieses Programms sind */
                kern_melde(k, VERB(A, "   /data/", on_d[d], TP(" nennt sich in seinen eigenen Dateien \"", " names itself \""), sn_d[d], TP("\" - kein Programm dazu auf der Konsole", "\" in its own files - no program for it on the console")));
            }
        }
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 08:46: "Spectrum Library ist unter Sonstiges auch ein Eintrag drin, der eigentlich unter Apps
     * gehört"): eine PKG-Datei, deren Spielnummer sich nicht lesen ließ (SpectrumLibrary_1.4.8.pkg ist im PS5-Format), steht bei dem Tool, in
     * dessen Daten-Ordner sie liegt (/user/data/SpectrumLibrary/...) - der Rest dieses Ordners ("ohne PKG-Dateien", ToolOrdner) steht schon
     * dort. Nur wenn genau ein Ordner am tiefsten passt (nicht raten).
     * Codex-Prüfung 102 (P2): liegt im Ordner außer PKG-Dateien nichts, gibt es keinen Rest mit ToolOrdner - dann gilt der Ordner, dem der Pfad
     * gehört (/user/data/<Tool>, /mnt/<Speicher>/<Ordner>, besitzer_teil), wie der ganze Ordner: Spielnummer im Namen, sonst der Name (nur
     * bei genau einem passenden Kopf; Jailbreak-Köpfe wie im Hauptdurchlauf nur über feste Zuordnungen). */
    kopf_jb = kjb; kopf_payload = false;
    for (int d = 0; d < n; d++) {
        eintrag *f = liste->e[d];
        if (zu[d] >= 0 || kid[d] || !f->PkgArt || f->PkgId || f->Gesperrt || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->PfadeBasis.n != 1) continue;
        if (f->Kat != 1 && f->Kat != 5 && f->Kat != 6) continue;
        const char *p = f->PfadeBasis.e[0];
        int best = -1; size_t bl = 0; bool zwei = false;
        for (int e = 0; e < n; e++) {
            eintrag *g = liste->e[e];
            int ziel = zu[e] >= 0 ? zu[e] : kid[e] ? e : -1;
            if (e == d || ziel < 0 || !g->ToolOrdner) continue;
            size_t lo = strlen(g->ToolOrdner);
            if (strncmp(p, g->ToolOrdner, lo) != 0 || p[lo] != '/') continue;
            if (lo > bl) { best = ziel; bl = lo; zwei = false; } else if (lo == bl && ziel != best) zwei = true;
        }
        if (best >= 0 && !zwei) { zu[d] = best; continue; }
        if (zwei) continue;
        const char *oc = besitzer_teil(k, p);
        if (!oc || !strstr(p, VERB(A, "/", oc, "/"))) continue;   /* nur IN einem Ordner, nie die Datei selbst */
        htreffer mi = h_mt(A, oc, "(?-i)(?:^|[^A-Za-z0-9])([A-Z]{4}\\d{5})(?:[^0-9]|$)");
        int t1 = -1, a1 = 0;
        if (mi.ok) {
            for (int t = 0; t < n; t++) if (kid_ohne_jb[t] && !strcmp(kid_ohne_jb[t], mi.gr[1])) { t1 = t; a1++; }
            if (a1 != 1) t1 = -1;
        } else if (f->Kat != 1) t1 = kopf_fuer_besitzer_namen(k, liste, n, kid, ktk, ktt, oc, f->Kat);   /* Codex-Prüfung 103: dieselbe Regel 2 */
        if (t1 >= 0) zu[d] = t1;
    }
    kopf_jb = NULL; kopf_payload = false;
    /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86: Orbit Store "in einem Block unter Apps" - "es soll ja für alle zukünftigen Apps und Spiele
     * genauso laufen"): DASSELBE Programm mit zwei Kacheln - einer App- oder Tool-Kachel unter Apps (Orbit Store: ORBT00001 von
     * orbit_store.elf) und einer über ShadowMount eingetragenen App (PPSA99177 aus PPSA99177.ffpkg, stand unter Spiele) - steht als EIN Block
     * unter der Kachel unter Apps. Dasselbe Programm heißt: GENAU derselbe Name (ohne Versionsangabe, wie bei der Zuordnung von Daten), unter
     * Apps genau EINE Kachel und über ShadowMount genau EINE Kachel dieses Namens - sonst nicht raten. Die ShadowMount-Kachel steht im Block
     * mit ihrer Spieldatei-Zeile und allem, was unter ihr stand (bloecke_teile). Codex-Prüfung 108 (P1): nur Anzeige - die ShadowMount-
     * Kachel hängt über Begleit am Block, nicht über ToolKachel; ihre Teile hängen weiter an IHR. Beim Löschen ändert sich nichts. */
    bool *sm_mit = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));
    for (int p = 0; p < n; p++) sm_mit[p] = false;
    for (int p = 0; p < n; p++) {
        eintrag *gp = liste->e[p];
        if (!kid[p] || kjb[p] || zu[p] >= 0 || !gp->Kachel || !ktt[p][0] || !strstr(gp->TextBasis ? gp->TextBasis : "", "ShadowMount")) continue;
        int o = -1, ao = 0, ap = 0;
        for (int t = 0; t < n; t++) {
            if (!kid[t] || kjb[t] || strcmp(ktt[t], ktt[p]) != 0) continue;
            eintrag *gt = liste->e[t];
            if (strstr(gt->TextBasis ? gt->TextBasis : "", "ShadowMount")) ap++;
            else if ((gt->Kat == 6 || gt->KatHer == 6) && gt->KachelId && gt->KachelId[0]) { o = t; ao++; }   /* 1.0.8: KatHer 6 = Tool-Kachel unter Spiele (bereiche_107) */
        }
        if (ao != 1 || ap != 1 || zu[o] >= 0) continue;
        zu[p] = o; sm_mit[p] = true;
        for (int d = 0; d < n; d++) {
            eintrag *f = liste->e[d];
            if (f->SmDatei && f->SmKachel == gp && zu[d] < 0) zu[d] = -2;   /* kommt direkt hinter ihre Kachel (bloecke_teile) */
        }
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 06:55: "wenn Playden angehakt ist, die Kachel, dann soll alles weg"): die Kacheln der Spiele, die
     * Playden installiert hat (FAKE78xxx, laufen nur mit Playden - siehe playden_spiele), stehen im Block von Playden (FAKE77031) - jede mit
     * allem, was unter ihr steht (wie sm_mit: Begleit, ihre Teile hängen weiter an ihr). Den Block anhaken = alle Zeilen; einzeln geht weiter.
     * Nur bei genau EINER Kachel von Playden. */
    {
        int pl = -1, apl = 0;
        for (int t = 0; t < n; t++) if (kid[t] && !kjb[t] && zu[t] < 0 && ((eintrag *)liste->e[t])->KachelId && !strcmp(kid[t], "FAKE77031")) { pl = t; apl++; }   /* 13.11.2026: nur die Kachel, nicht das Programm ohne Kachel */
        for (int p = 0; apl == 1 && p < n; p++) {
            eintrag *gp = liste->e[p];
            if (p == pl || !kid[p] || kjb[p] || zu[p] >= 0 || sm_mit[p] || !r_m(kid[p], "^FAKE78[0-9]{3}$")) continue;
            if (!pl_kachel_beleg(k, kid[p])) continue;   /* NEU 1.9 (22.12.2026): die Kennung allein reicht nicht (Playmuth = FAKE78002) */
            zu[p] = pl; sm_mit[p] = true;
            for (int d = 0; d < n; d++) {
                eintrag *f = liste->e[d];
                if (f->SmDatei && f->SmKachel == gp && zu[d] < 0) zu[d] = -2;   /* kommt direkt hinter ihre Kachel (bloecke_teile) */
            }
        }
        /* NEU 1.0.10 (20:06): ein Spiel, das nur noch in Playdens Liste steht (keine Datei), steht ebenfalls in Playdens Block */
        for (int d = 0; apl == 1 && d < n; d++) if (d != pl && zu[d] < 0 && ((eintrag *)liste->e[d])->PlNurListe) zu[d] = pl;
    }
    /* NEU 1.0.7 (da_Chris86 03.11.2026 17:12: "das mit den Trophys genauso machen, dass die Liste und der Fortschritt untereinander ist"):
     * je Spiel EIN Block unter "Trophäen" - oben die (erste) Trophäen-Liste, darunter weitere Listen und der Fortschritt aller Konten.
     * Zusammen gehört, was dieselbe Trophäen-Nummer (NPWR...) hat oder laut npbind.dat zum selben Spiel gehört. Beides sind getrennte
     * Dateien (Liste = Namen/Bilder, kommt beim Spielstart wieder; Fortschritt = deine Trophäen, einzige Kopie) - jede Zeile behält ihren
     * eigenen Haken und ihre eigene Ampel. Gibt es keine Liste mehr, steht Fortschritt nur unter dem Fortschritt DESSELBEN Kontos
     * (Codex-Prüfung 40 (5)). Bis 02.11.2026 standen nur mehrere Listen eines Spiels zusammen. */
    {
        const char **tk = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1)), **tu = a_hole(A, sizeof(char *) * (size_t)(n > 0 ? n : 1));
        bool *tl = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));
        for (int d = 0; d < n; d++) {
            eintrag *f = liste->e[d];
            tk[d] = NULL; tu[d] = ""; tl[d] = false;
            if (f->Kat != 3 || f->PfadeBasis.n == 0 || zu[d] >= 0) continue;
            bool la = txt_beginnt(f->TextBasis, T("Trophäen-Liste: ", "Trophy list: "));
            if (!la && !txt_beginnt(f->TextBasis, T("Trophäen-Fortschritt: ", "Trophy progress: "))) continue;
            /* Codex-Prüfung 62: eine Liste kann an mehreren Orten liegen (trophy/conf, trophy2/nobackup/conf, np_uds) - alle Pfade dieselbe Nummer.
             * Codex-Prüfung 120 (P3): eine Kopie mit Endung (NPWR09412_00_BK, von der PS5 beim Neuinstallieren angelegt) gehört in den Block
             * ihrer Liste - Schlüssel ist die Nummer ohne Endung, wie bei Name und Listennummer (npwr_basis) */
            const char *npm = ("(?-i)/(NPWR\\d{5}_\\d{2})(?:_[A-Za-z0-9]{1,16})?$");
            htreffer mn = h_mt(A, f->PfadeBasis.e[0], npm);
            bool eine = mn.ok;
            for (int j = 1; j < f->PfadeBasis.n && eine; j++) { htreffer mj = h_mt(A, f->PfadeBasis.e[j], npm); eine = mj.ok && !strcmp(mj.gr[1], mn.gr[1]); }
            /* Abgleich 1.9 (T2, 27.12.2026): Sonys Statistik zur Liste (np_uds/nobackup/stats/<Liste>, NEU 2.0 B15/O2) geht mit dem Fortschritt mit -
             * sie zählt hier nicht als zweiter Ort, sonst stünde der Fortschritt nicht mehr unter seiner Liste (Block wie 1.9) */
            int eigene = 0;
            for (int j = 0; j < f->PfadeBasis.n; j++) if (!strstr(f->PfadeBasis.e[j], "/np_uds/nobackup/stats/")) eigene++;
            if (!eine || (!la && eigene != 1)) continue;
            tk[d] = mt_hat(&k->NPWR_KACHEL, mn.gr[1]) ? VERB(A, "S|", (const char *)mt_hole(&k->NPWR_KACHEL, mn.gr[1])) : VERB(A, "N|", mn.gr[1]);
            tl[d] = la;
            if (!la) { htreffer mu = h_mt(A, f->PfadeBasis.e[0], "^/user/home/([^/]+)/"); tu[d] = mu.ok ? mu.gr[1] : ""; }
        }
        /* Kopf je Spiel: die Liste mit der kleinsten Nummer (bei Gleichstand die zuerst gefundene) */
        for (int d = 0; d < n; d++) {
            if (!tk[d]) continue;
            int kopf = -1;
            for (int t = 0; t < n; t++) {
                if (!tk[t] || !tl[t] || strcmp(tk[t], tk[d]) != 0) continue;
                eintrag *g = liste->e[t];
                if (kopf < 0 || g->ListeNr < ((eintrag *)liste->e[kopf])->ListeNr) kopf = t;
            }
            if (kopf < 0) {   /* keine Liste: Fortschritt unter dem ersten Fortschritt desselben Kontos */
                for (int t = 0; t < n; t++) {
                    if (!tk[t] || tl[t] || strcmp(tk[t], tk[d]) != 0 || strcmp(tu[t], tu[d]) != 0) continue;
                    eintrag *g = liste->e[t];
                    if (kopf < 0 || g->ListeNr < ((eintrag *)liste->e[kopf])->ListeNr) kopf = t;
                }
            }
            if (kopf >= 0 && kopf != d) zu[d] = kopf;
        }
    }
    /* Codex-Prüfung 210 (1): unter ein Programm OHNE Kachel kommen nur Dinge aus den Daten-Bereichen (/user/data, M.2, USB) - nie etwas aus
     * /system_data (z. B. eine Sicherung von Sonys Datenbank): die bliebe sonst nicht mehr "nur einzeln" wählbar */
    for (int d = 0; d < n; d++) {
        if (zu[d] < 0) continue;
        eintrag *h = liste->e[zu[d]], *f = liste->e[d];
        if (h->KachelId || h->Teil || h->Kachel || h->Kat != 1) continue;
        bool ok = true;
        for (int j = 0; j < f->PfadeBasis.n && ok; j++) if (!h_m(f->PfadeBasis.e[j], "^(/user/data/|/mnt/(ext|usb)\\d+/)")) ok = false;
        if (!ok) zu[d] = -1;
    }
    /* Codex-Prüfung 524 (Befund 3): jede Zuordnung eines /data-Ordners zu einer Kachel gegenprüfen - hat ein anderes Programm ihn als
     * eigenen (Rezept, eigenes Programm im Ordner), steht er nicht fest im Block dieser Kachel */
    for (int d = 0; d < n; d++) {
        if (zu[d] < 0 || !kid[zu[d]]) continue;
        eintrag *f = liste->e[d];
        if (f->PfadeBasis.n != 1 && !f->ToolOrdner) continue;
        htreffer md = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
        if (!md.ok || !beleg_fremder_ordner(k, md.gr[1], kid[zu[d]])) continue;
        kern_melde(k, VERB(A, "   /data/", md.gr[1], T(" gehört laut einer Programmdatei einem anderen Programm – nicht fest zu ", " belongs to another program according to a program file – not fixed to "), app_titel(k, kid[zu[d]])));
        if (BF_WER) kern_melde(k, VERB(A, T("      (dieses Programm: ", "      (this program: "), BF_WER, ")"));   /* NEU 1.6 */
        zu[d] = -1;
    }
    /* NEU 1.0.7 (03.11.2026): vorher merken, welche Einträge Trophäen-Listen sind (der Text bekommt unten das Einrücken davor) */
    bool *tr_liste = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));
    for (int d = 0; d < n; d++) { eintrag *f = liste->e[d]; tr_liste[d] = f->Kat == 3 && txt_beginnt(f->TextBasis, T("Trophäen-Liste: ", "Trophy list: ")); }
    pliste neu = {0};
    for (int i = 0; i < n; i++) {
        if (zu[i] >= 0 || zu[i] == -2) continue;   /* -2: Spieldatei-Zeile einer zusammengeführten ShadowMount-Kachel (kommt mit ihr) */
        pl_add(A, &neu, liste->e[i]);
        bloecke_teile(k, &neu, liste, n, zu, tr_liste, sm_mit, i);
    }
    *liste = neu;
    be_einreihen(k, liste);   /* Codex-Prüfung 524: Indizien nur als "erkannt" in den Block */
}
