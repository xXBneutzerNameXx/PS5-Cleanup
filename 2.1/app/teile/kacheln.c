/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Auswahl als Kacheln (NEU 2.0, Arbeitsplan N4).
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen.
 * Entscheidungen da_Chris86 26.12.2026: drei Reiter wie auf dem PS5-Startbildschirm (Spiele, Medien, Weiteres), eine Kachel je Titel
 * mit allem, was dazugehört; geöffnet die bekannte Liste (Haken, Teile, Kasten rechts) nur mit den Blöcken dieser Kachel. Aussehen wie
 * 2.0: Kopf, Reiterleiste, Erklärspalte rechts, Fußleiste. Kachelbild: Spiel/App da -> ihr Bild; sonst Spielstand oder Trophäen-Liste;
 * sonst nur Buchstaben - nie eine Aufnahme. Was gelöscht wird, entscheidet weiter jede einzelne Zeile (kern_reiter.c: nur Anzeige). */
static bool rt_bleibt(eintrag *e);   /* NEU 2.0: weiter unten (Größe ohne Gesperrtes) */
static bool al_zeile_alle(int b), al_klappkopf(int b);
/* NEU 2.0 (27.12.2026, da_Chris86 16:19 "aus und einklappen ... nicht jeden Inhalt als Kachel"; E-2712-17): was zusammengehört, steht in der
 * geöffneten Kachel als EINE Zeile da (Kopf) und klappt auf derselben Seite auf und wieder zu. Gemerkt wird je offener Zeile einer ihrer
 * Einträge - so bleibt sie offen, wenn der Kern nach dem Zählen neu ordnet. Beim Öffnen einer Kachel ist alles zu. */
#define KL_MAX 256
static const eintrag *kl_e[KL_MAX]; static int kl_n; static bool kl_frisch = true;
static void rt_klapp_neu(void) { kl_n = 0; kl_frisch = true; }
static bool kl_offen(const pliste *p) { for (int i = 0; i < kl_n; i++) for (int j = 0; j < p->n; j++) if (p->e[j] == (const void *)kl_e[i]) return true; return false; }
static void kl_setzen(const pliste *p, bool auf)
{
    int m = 0;
    for (int i = 0; i < kl_n; i++) { bool drin = false; for (int j = 0; j < p->n && !drin; j++) if (p->e[j] == (const void *)kl_e[i]) drin = true; if (!drin) kl_e[m++] = kl_e[i]; }
    kl_n = m;
    if (!auf || p->n <= 0) return;
    if (kl_n == KL_MAX) { memmove(kl_e, kl_e + 1, sizeof kl_e - sizeof kl_e[0]); kl_n--; }
    kl_e[kl_n++] = p->e[0];
}
static const char *rt_name(int r) { return r == REITER_SPIELE ? T("Spiele", "Games") : r == REITER_MEDIEN ? T("Medien", "Media") : T("Weiteres", "More"); }

/* Prüfung 749 P3-1: Zeile der geöffneten Kachel zu einem gemerkten Kopf. Zuerst nach dem Kopf; sonst die Zeile, die ihn als Eintrag enthält -
 * eine nach Konto geteilte Zeile (al_ordnen_titel) hat ihren ERSTEN Eintrag als Kopf, und der ist ein anderer, sobald der Kern die Teile nach
 * dem Zählen nach Größe ordnet (kern_bloecke.c); der gemerkte Eintrag selbst bleibt in derselben Zeile (gleicher Block, gleiches Konto).
 * Ohne die Köpfe zum Aufklappen steht jeder Eintrag in höchstens einer Zeile; erst wenn seine Zeile zugeklappt ist, gilt ihr Kopf. */
static int al_zeile_von(const eintrag *k)
{
    if (!k) return -1;
    for (int r = 0; r < 4; r++) for (int b = 0; b < AL.n; b++) {
        if (al_klappkopf(b) != (r >= 2)) continue;
        if (r % 2 == 0) { if (AL.bl[b].kopf == k) return b; continue; }
        for (int q = 0; q < AL.bl[b].teile.n; q++) if (AL.bl[b].teile.e[q] == k) return b;
    }
    return -1;
}
static void rt_ordnen(void)
{
    if (rt_offen < 0) rt_klapp_neu();
    if (RT.a && RT.reiter == rt_reiter && RT.funde_n == K->Funde.n && RT.funde_e == (void *)K->Funde.e && RT.fnr == K->FUNDE_NR && RT.hg == A.hg_n && RT.sort == sortierung) return;
    /* NEU 2.0 (da_Chris86 26.12.2026): nach "Nochmal nachschauen" bzw. jedem neuen Nachschauen (FUNDE_NR) immer die Übersicht - nicht die
     * zuletzt geöffnete Kachel */
    if (RT.a && RT.fnr != K->FUNDE_NR && rt_offen >= 0) { rt_offen = -1; rt_block = -1; al_b = 0; al_t = -1; al_py = 0; AL.k = -1; rt_klapp_neu(); }
    const char *merk = RT.a && rt_fokus >= 0 && rt_fokus < RT.n ? a_kopie(fa, RT.t[rt_fokus].id) : NULL;
    const char *merk_offen = RT.a && rt_offen >= 0 && rt_offen < RT.n ? a_kopie(fa, RT.t[rt_offen].id) : NULL;
    /* Prüfung 748 P2-4: Markierung (al_b/al_t) und geöffneter Teil (rt_block) folgen beim Neusortieren (Größen fertig gezählt, Sortierung)
     * ihrem Block bzw. Eintrag - wie die alte Liste (auswahl.c al_ordnen, Codex-Prüfung 99). Gemerkt wird nach Eintrag (Zeiger aus K->Funde),
     * nur wenn die Liste AL gerade zu dieser Kachel gehört; gelesen BEVOR RT.a frei wird (die Teile-Listen in AL zeigen dorthin). */
    const eintrag *fo_kopf = NULL, *fo_teil = NULL, *fo_rb = NULL, *fo_kl = NULL; bool fo_da = false;
    if (merk_offen && AL.a && AL.bl && AL.bl == al_titel_bl && al_titel_offen == rt_offen && al_b >= 0 && al_b < AL.n) {   /* auch nach AL.k = -1 (Optionen "Reihenfolge") */
        fo_da = true; fo_kopf = AL.bl[al_b].kopf; if (al_klappkopf(al_b)) fo_kl = AL.bl[al_b].teile.e[0];
        if (al_mehr(al_b) && al_t >= 0 && al_t < AL.bl[al_b].teile.n) fo_teil = AL.bl[al_b].teile.e[al_t];
        if (rt_block >= 0 && rt_block < AL.n) fo_rb = AL.bl[rt_block].kopf;
    }
    if (RT.a) arena_frei(RT.a);
    RT.a = arena_neu();
    RT.n = kern_reiter_titel(K, RT.a, rt_reiter, sortierung, &RT.t);
    RT.reiter = rt_reiter; RT.funde_n = K->Funde.n; RT.funde_e = (void *)K->Funde.e; RT.fnr = K->FUNDE_NR; RT.hg = A.hg_n; RT.sort = sortierung;
    RT.netto = a_hole(RT.a, sizeof(long long) * (size_t)(RT.n + 1));   /* NEU 2.0: Größe je Kachel ohne Gesperrtes, das nie mitgeht */
    for (int i = 0; i < RT.n; i++) {
        const ktitel *t = &RT.t[i]; long long weg = 0;
        for (int b = 0; b < t->bloecke.n; b++) {
            const kblock *q = t->bloecke.e[b];
            for (int j = 0; j < q->teile.n; j++) { eintrag *e = q->teile.e[j]; if (!rt_bleibt(e)) continue; groesse *gg = kern_eintrag_groesse_in(K, RT.a, e, true); if (gg) weg += gg->Bytes; }
        }
        RT.netto[i] = t->bytes - weg > 0 ? t->bytes - weg : 0;
    }
    AL.k = -1;                                                           /* die geöffnete Liste hängt an diesen Blöcken */
    if (merk) for (int i = 0; i < RT.n; i++) if (!strcmp(RT.t[i].id, merk)) { rt_fokus = i; break; }
    if (merk_offen) { rt_offen = -1; for (int i = 0; i < RT.n; i++) if (!strcmp(RT.t[i].id, merk_offen)) { rt_offen = i; break; } }
    if (rt_fokus >= RT.n) rt_fokus = RT.n - 1;
    if (rt_fokus < 0) rt_fokus = 0;
    if (fo_da && rt_offen >= 0) {   /* Prüfung 748 P2-4: gleich neu aufbauen und dem gemerkten Block/Eintrag folgen */
        al_ordnen_titel();
        if (fo_rb) { int nb = al_zeile_von(fo_rb); rt_block = nb; if (nb < 0) al_t = -1; }   /* Prüfung 749 P3-1: auch geteilte Zeilen */
        int bb = -1, tt = -1, kb = al_zeile_von(fo_kopf);
        if (fo_kl) for (int b = 0; b < AL.n; b++) if (al_klappkopf(b)) for (int q = 0; q < AL.bl[b].teile.n; q++) if (AL.bl[b].teile.e[q] == fo_kl) kb = b;
        if (fo_teil) {   /* zuerst im Block mit demselben Kopf, sonst in jedem Block */
            for (int r = 0; r < 2 && bb < 0; r++)
                for (int b = 0; b < AL.n && bb < 0; b++) {
                    if (r == 0 && b != kb) continue;
                    for (int q = 0; q < AL.bl[b].teile.n; q++) if (AL.bl[b].teile.e[q] == fo_teil) { bb = b; tt = q; break; }
                }
        }
        if (bb < 0 && kb >= 0) { bb = kb; tt = -1; }
        if (bb >= 0) { al_b = bb; al_t = tt; }
        if (rt_block >= 0 && al_b != rt_block) { al_b = rt_block; al_t = 0; }   /* im geöffneten Teil bleibt die Markierung darin */
        if (al_b >= AL.n) { al_b = AL.n > 0 ? AL.n - 1 : 0; al_t = -1; }
        if (!al_mehr(al_b) || al_t >= AL.bl[al_b].teile.n) al_t = -1;
        if (rt_block >= 0 && al_t < 0) al_t = 0;
    }
}

/* Liste der geöffneten Kachel: die Blöcke des Titels (wie al_ordnen, nur andere Quelle)
 * NEU 2.0 (27.12.2026, da_Chris86 15:29 "wieso wird nicht alles einfach an der Übersichtsseite angezeigt" und 16:19 "aus und einklappen ...
 * nicht jeden Inhalt als Kachel"; E-2712-17): alles steht auf EINER Seite. Was zusammengehört, ist eine Zeile, die an Ort und Stelle auf- und
 * zuklappt (al_zkl 1 zu, 2 auf; die Teile eingerückt darunter = 3). ✕ setzt immer den Haken - am Kopf für alles, was in 1.9 der Haken des
 * Blocks nahm, am Teil nur für ihn. Eine Seite, die nur aus einem einzigen Kopf bestünde, ist gleich aufgeklappt.
 * - Spiel/App mit Programm: "Spiel" (Programm, Updates, was mitgeht) · "Zusatzinhalte (n)" · je Untergruppe des Blocks (z. B. ein Spiel aus Playden)
 *   eine Zeile; was nur einzeln geht (ablauf_block_nur_einzeln: Spieldatei, Sicherung ...), bleibt immer sichtbar als eigene Zeile;
 * - "Installationsdateien (n)": alle PKG-Dateien der Kachel, jede einzeln darunter;
 * - ohne Programm (nur Reste, Programm ohne Kachel): jeder Eintrag eine Zeile;
 * - Weiteres (Spielstände, Trophäen, Sonstiges, Jailbreak): ein Block des Kerns = eine Zeile, je Konto; mehrere Einträge klappen auf;
 * - Bilder & Videos (E-2712-22, da_Chris86 27.12.2026 22:31): zwei Überschriften "Eigene Aufnahmen" und "Trophäen-Aufnahmen", darunter je eine Zeile
 *   Bilder und Videos (je Konto) - ✕ öffnet das Raster mit den Vorschaubildern. Reste ohne Aufnahme stehen als eigene Zeile dahinter.
 * Nur Anzeige - Haken und Sperren je Eintrag wie bisher. */
enum { ZA_NORMAL = 0, ZA_SPIEL, ZA_DLC, ZA_EINZELN, ZA_AUFN_EIGEN, ZA_AUFN_TROPH, ZA_ALLE, ZA_GRUPPE };   /* ZA_ALLE: Kopf der Installationsdateien - ✕ nimmt alle (bis 1.9 EINE Zeile, kern pkg_zusammenfassen) */
#define GR_ZUSATZ 12
#define GR_DATEIEN 13
#define GR_GELADEN 14   /* E-2712-18: Kachel eines Payload-Verwalters - seine Downloads, selbst Hochgeladenes (kblock.sammel) */
#define GR_HOCH 15
static unsigned char *al_zart, *al_zgr, *al_zkl;   /* je Zeile von AL ihre Art (ZA_*), Gruppe (1 Spiel/App, GR_*, 0 = ihr Bereich) und Klappstand - gilt nur, solange AL.bl == al_titel_bl */
static const kblock **al_qbl; static int *al_qj;   /* je Zeile der ganze Block des Kerns, aus dem sie stammt, und die Stelle darin (-1 = keine einzelne) */
static bool al_zgueltig(int b) { return al_zart && AL.bl && AL.bl == al_titel_bl && b >= 0 && b < AL.n; }
static int al_zeilenart(int b) { return al_zgueltig(b) ? al_zart[b] : ZA_NORMAL; }
static int al_zeilengr(int b) { return al_zgueltig(b) ? al_zgr[b] : 0; }
static int al_klapp(int b) { return al_zgueltig(b) ? al_zkl[b] : 0; }
static bool al_klappkopf(int b) { int z = al_klapp(b); return z == 1 || z == 2; }
static bool al_zeile_alle(int b) { return al_zeilenart(b) == ZA_ALLE; }
static bool al_ist_programm(const eintrag *e) { return e->Art == ART_SPIEL || e->Art == ART_APP || e->Art == ART_SM_KACHEL || e->Art == ART_TOOL_KACHEL; }
typedef struct { kblock b; int za, gr, j; long long fk; const kblock *q; bool weg; } al_roh;   /* fk: gleiche Zahl = gehört in dieselbe aufklappbare Zeile, 0 = steht für sich */
/* E-2912-07: Gleichartiges ist EINE Zeile zum Aufklappen: 1 = Protokolle von PS5 Cleanup (unter Sonstiges und in seiner Kachel), 2 = leere Spielordner
 * (unter Sonstiges); 0 = steht für sich */
static int rt_sonst_art(const eintrag *e)
{
    if (e->Sich) return 3;   /* E-2912-08: Teile der Sicherung */
    char id[10]; arena *ta = arena_neu(); int r = kern_cleanup_protokoll(e) ? !strstr(e->PfadeBasis.e[0], "merkliste") : kern_leerer_spielordner(ta, e, id) ? 2 : 0;
    arena_frei(ta); return r;
}
#define FK_SONST (1LL << 62)
#define FK_SPIEL (FK_SONST + (1LL << 40))   /* E-3012-04: Reste desselben Spiels unter Sonstiges */
/* was ein Rest ist, aus seinem Pfad ("Web-Zwischenspeicher") - der Name des Spiels steht davor bzw. darüber; NULL = Text der Zeile lassen */
static const char *rt_rest_art(const eintrag *f)
{
    const char *p = f->PfadeBasis.n ? f->PfadeBasis.e[0] : ""; char id[10];
    if (strstr(p, "/httpcache/") || strstr(p, "/webkit/")) return T("Web-Zwischenspeicher", "web cache");
    if (!strncmp(p, "/user/playgo/", 13)) return T("Installationsdaten (PlayGo)", "install data (PlayGo)");
    if (!strncmp(p, "/user/license/", 14)) return T("Fake-Lizenz", "fake license");
    if (strstr(p, "/appmeta/addcont/") || strstr(p, "/appmeta/external/addcont/")) return T("Zusatzinhalt-Infos", "add-on info");
    arena *a = arena_neu(); bool leer = kern_leerer_spielordner(a, f, id) != NULL; arena_frei(a);
    return leer ? T("Leerer Spielordner", "Empty game folder") : NULL;
}
static bool rt_sich_vor(const eintrag *a, const eintrag *b)
{
    const sich_teil *x = a->Sich, *y = b->Sich; if (!x || !y) return false;
    if (x->eigene != y->eigene) return x->eigene;
    int v = strcmp(x->wo, y->wo); if (v) return v < 0;
    if (x->art != y->art) return x->art < y->art;   /* Konten, Apps, Aufnahmen ohne Kontoangabe */
    return x->konto && y->konto && strcmp(x->konto, y->konto) < 0;
}
/* E-2912-09 (da_Chris86 29.12.2026 21:34: "mit den Zahlen und ohne festes Konto kann ich wirklich nichts anfangen"): je Konsole eine Zeile zum Aufklappen */
static const char *rt_sich_kopf(arena *a, const sich_teil *s, int n)
{
    if (n > 0) return a_fmt(a, s->eigene ? T("Sicherung dieser PS5 (%d)", "Backup of this PS5 (%d)") : T("Sicherung einer anderen PS5 (%d)", "Backup of another PS5 (%d)"), n);
    return s->eigene ? T("Sicherung dieser PS5", "Backup of this PS5") : T("Sicherung einer anderen PS5", "Backup of another PS5");
}
static void al_ordnen_titel(void)
{
    if (rt_offen < 0 || rt_offen >= RT.n) return;
    if (AL.k == 1000 + rt_offen && AL.a) return;
    if (AL.a) arena_frei(AL.a);
    AL.a = arena_neu();
    const ktitel *t = &RT.t[rt_offen];
    int cap = 2; for (int i = 0; i < t->bloecke.n; i++) cap += 2 + 2 * ((kblock *)t->bloecke.e[i])->teile.n;
    AL.bl = a_hole(AL.a, sizeof(kblock) * (size_t)cap);
    al_zart = a_hole(AL.a, (size_t)cap); al_zgr = a_hole(AL.a, (size_t)cap); al_zkl = a_hole(AL.a, (size_t)cap);
    al_qbl = a_hole(AL.a, sizeof(kblock *) * (size_t)cap); al_qj = a_hole(AL.a, sizeof(int) * (size_t)cap);
    al_roh *r = a_hole(AL.a, sizeof(al_roh) * (size_t)cap); int m = 0, n = 0;
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *q = t->bloecke.e[i];
        int kat = q->kopf && q->kopf->Kat > 0 ? q->kopf->Kat : 0;
        if (q->kopf == &RESTE_ZEILE || q->teile.n == 0) { r[m++] = (al_roh){ .b = *q, .q = q, .j = -1 }; continue; }
        if (kat != 4) {   /* erst jeder Eintrag für sich, unten zusammengefasst */
            bool tit = (kat == 1 || kat == 6) && t->reiter != REITER_WEITERES, prog = false, pkg = true;
            for (int j = 0; j < q->teile.n; j++) { const eintrag *e = q->teile.e[j]; if (al_ist_programm(e)) prog = true; if (!(e->Paket || e->PkgOffen || e->Art == ART_PAKET_DATEI)) pkg = false; }
            bool spiel = tit && !pkg && !t->nur_pkg && (t->installiert || prog);
            long long fb = (long long)(i + 1) << 32; int ug = -1;   /* ug: Untergruppe - Stelle ihres Kopfs (kern_bloecke.c ebene 2, Teile 3; wie 1.9 al_teil_zeile) */
            for (int j = 0; j < q->teile.n; j++) {
                eintrag *e = q->teile.e[j]; int eb = j == 0 || !q->ebene ? 0 : q->ebene[j], kn = e->KontoNr > 0 ? e->KontoNr : 99;
                if (eb == 2) ug = j; else if (eb != 3) ug = -1;
                int so = kat == 5 || (tit && (e->Art == ART_PROTOKOLL || e->Sich)) ? rt_sonst_art(e) : 0; if (so == 2 && t->reiter != REITER_WEITERES) so = 0;   /* im Spiel höchstens zwei: PS4 und PS5 stehen einzeln da (.44, FIFA 23) */
                bool pk = e->PkgArt || e->Art == ART_PAKET_DATEI, gr_u = spiel && ug > 0; int sg = q->sammel == SAMMEL_GELADEN ? GR_GELADEN : q->sammel == SAMMEL_HOCH ? GR_HOCH : 0;
                kblock nb = *q; nb.teile = (pliste){0}; nb.ebene = NULL; nb.gekappt = false; nb.ohne_kachel = false; nb.kopf = e; pl_add(AL.a, &nb.teile, e);
                groesse *gg = kern_eintrag_groesse_in(K, AL.a, e, true); nb.groesse_da = gg != NULL; nb.bytes = gg ? gg->Bytes : 0; if (gg && gg->Gekappt) nb.gekappt = true;
                r[m++] = (al_roh){ .b = nb, .q = q, .j = kat == 2 || kat == 3 ? -1 : j,   /* Spielstände/Trophäen: Name = Spiel, Konto und Art in der Unterzeile (rt_teil_daten) */
                    .za = !tit ? (kat == 2 || kat == 3 ? ZA_NORMAL : ZA_EINZELN) : al_ist_programm(e) ? ZA_SPIEL : e->Art == ART_DLC ? ZA_DLC : ZA_EINZELN,
                    .gr = !tit ? 0 : sg ? sg : gr_u ? 1 : e->Art == ART_DLC ? GR_ZUSATZ : pk ? GR_DATEIEN : 1,
                    .fk = so ? FK_SONST + so : !tit ? fb + kn : sg ? sg : q->sammel ? 0 : gr_u ? fb + 0x1000000 + ug : e->Art == ART_DLC ? fb + 2 : pk ? 1 : spiel && !ablauf_block_nur_einzeln(e) ? fb + 1 : 0 };
            }
            continue;
        }
        /* Bilder & Videos: eigene/Trophäen-Aufnahmen getrennt, je Konto (KontoNr vom Kern, nur bei mehreren) */
        enum { AK_ART = 1000000, AK_TROPH = 2 * AK_ART, AK_REST = 4 * AK_ART };
        int *key = a_hole(AL.a, sizeof(int) * (size_t)q->teile.n), *ks = a_hole(AL.a, sizeof(int) * (size_t)q->teile.n), nk = 0;
        for (int j = 0; j < q->teile.n; j++) {
            const eintrag *e = q->teile.e[j]; int kn = e->KontoNr > 0 ? e->KontoNr : 0;
            /* AK_REST: unfertige/übrige Dateien, Reste ohne Aufnahme und der Sammeleintrag "Aufnahmen von X: 3 Screenshots, 2 Videos" (kein AufnSpiel, Prüfung 761 P2-1:
             * hieß "Eigene Aufnahmen › Bilder (1)", ✕ hätte alles genommen) - eigene Zeile mit ihrem Namen. Konto unter AK_ART (P3-6: ab Konto 100 überlappte es) */
            key[j] = (e->Art != ART_AUFNAHMEN || e->AufnRest || !e->AufnSpiel ? AK_REST : (e->AufnTrophae ? AK_TROPH : 0) + (e->AufnVideo ? AK_ART : 0)) + (kn > 0 && kn < AK_ART - 1 ? kn : AK_ART - 1);
            bool da = false; for (int x = 0; x < nk; x++) if (ks[x] == key[j]) da = true;
            if (!da) ks[nk++] = key[j];
        }
        for (int a1 = 1; a1 < nk; a1++) for (int a2 = a1; a2 > 0 && ks[a2 - 1] > ks[a2]; a2--) { int x = ks[a2]; ks[a2] = ks[a2 - 1]; ks[a2 - 1] = x; }
        #define ZA_VON(g) ((g) >= AK_REST ? ZA_NORMAL : (g) >= AK_TROPH ? ZA_AUFN_TROPH : ZA_AUFN_EIGEN)
        if (nk < 2) { r[m++] = (al_roh){ .b = *q, .q = q, .j = -1, .za = ZA_VON(ks[0]) }; continue; }
        for (int g = 0; g < nk; g++) {
            kblock nb = *q; nb.teile = (pliste){0}; nb.ebene = NULL; nb.bytes = 0; nb.groesse_da = true; nb.gekappt = false;
            bool kopf_da = false;
            for (int j = 0; j < q->teile.n; j++) {
                if (key[j] != ks[g]) continue;
                eintrag *e = q->teile.e[j];
                pl_add(AL.a, &nb.teile, e); if (e == q->kopf) kopf_da = true;
                groesse *gg = kern_eintrag_groesse_in(K, AL.a, e, true);
                if (!gg) nb.groesse_da = false; else { nb.bytes += gg->Bytes; if (gg->Gekappt) nb.gekappt = true; }
            }
            if (nb.teile.n == 0) continue;
            nb.kopf = kopf_da ? q->kopf : nb.teile.e[0];
            r[m++] = (al_roh){ .b = nb, .q = q, .j = -1, .za = ZA_VON(ks[g]) };
        }
        #undef ZA_VON
    }
    if (t->reiter == REITER_WEITERES) {   /* E-3012-04: mehrere Reste eines Spiels sind eine Zeile zum Aufklappen - ab zwei, die einen Namen haben */
        const char **sp = a_hole(AL.a, sizeof(char *) * (size_t)(m + 1)); int nr = 0;
        for (int x = 0; x < m; x++) sp[x] = r[x].b.teile.n == 1 && r[x].j >= 0 && rt_rest_art(r[x].b.teile.e[0]) ? kern_rest_spiel(K, AL.a, r[x].b.teile.e[0]) : NULL;
        for (int x = 0; x < m; x++) {
            const char *id = sp[x]; int z = 0; if (!id) continue;
            for (int y = x; y < m; y++) if (sp[y] && !strcmp(sp[y], id)) z++;
            for (int y = x; y < m; y++) if (sp[y] && !strcmp(sp[y], id)) { if (z > 1) r[y].fk = FK_SPIEL + nr; if (y > x) sp[y] = NULL; }
            if (z > 1) nr++;
        }
    }
    if (t->reiter != REITER_WEITERES) {   /* zusammen, auch über mehrere Blöcke (z. B. intern und M.2): Spiel/App, Zusatzinhalte, Installationsdateien, Rest wie bisher */
        /* E-2912-05: Aufnahmen mehrerer Fassungen (PS4/PS5) unter EINER Überschrift: erst alle eigenen, dann alle an Trophäen, dann Reste - sonst wechselten
         * die Überschriften je Fassung. Nur dann - sonst gilt weiter allein die gewählte Reihenfolge */
        const char *as = NULL; bool fassungen = false;
        for (int x = 0; x < m; x++) { const char *s = r[x].q && r[x].q->kopf ? r[x].q->kopf->AufnSpiel : NULL; if (!s) continue; if (!as) as = s; else if (strcmp(as, s)) fassungen = true; }
        #define RANG(x) (r[x].gr == 1 ? 1 : r[x].gr == GR_ZUSATZ ? 2 : r[x].gr == GR_DATEIEN ? 3 : r[x].gr >= GR_GELADEN ? r[x].gr : !fassungen ? 20 : r[x].za == ZA_AUFN_EIGEN ? 21 : r[x].za == ZA_AUFN_TROPH ? 22 : r[x].q && r[x].q->kopf && r[x].q->kopf->Kat == 4 ? 23 : r[x].q && r[x].q->kopf && r[x].q->kopf->Kat == 5 ? 24 : 20)
        for (int a1 = 1; a1 < m; a1++) for (int a2 = a1; a2 > 0 && RANG(a2 - 1) > RANG(a2); a2--) { al_roh x = r[a2]; r[a2] = r[a2 - 1]; r[a2 - 1] = x; }
        #undef RANG
    }
    for (int y = 0; y < m; y++) for (int v = y + 1; v < m; v++)   /* Teile der Sicherung geordnet statt nach Größe */
        if (r[y].b.teile.n && r[v].b.teile.n && rt_sich_vor(r[v].b.teile.e[0], r[y].b.teile.e[0])) { al_roh w = r[y]; r[y] = r[v]; r[v] = w; }
    {   const char *wo = NULL; int nr = -1;
        for (int x = 0; x < m; x++) { const sich_teil *s = r[x].b.teile.n ? ((const eintrag *)r[x].b.teile.e[0])->Sich : NULL; if (!s || r[x].fk < FK_SONST) continue; if (!wo || strcmp(wo, s->wo)) { wo = s->wo; nr++; } r[x].fk = FK_SONST + 3 + nr; } }
    #define ZEILE(blk, za_, gr_, kl_, q_, j_) do { al_zart[n] = (unsigned char)(za_); al_zgr[n] = (unsigned char)(gr_); al_zkl[n] = (unsigned char)(kl_); al_qbl[n] = (q_); al_qj[n] = (j_); AL.bl[n++] = (blk); } while (0)
    for (int x = 0; x < m; x++) {
        if (r[x].weg) continue;
        int zahl = 0; if (r[x].fk) for (int y = x; y < m; y++) if (r[y].fk == r[x].fk) zahl++;
        if (zahl < 2) { ZEILE(r[x].b, r[x].za, r[x].gr, 0, r[x].q, r[x].j); continue; }
        kblock kb = r[x].b; const kblock *q = r[x].q; kb.teile = (pliste){0}; kb.bytes = 0; kb.groesse_da = true; kb.gekappt = false;
        for (int y = x; y < m; y++) {
            if (r[y].fk != r[x].fk) continue;
            eintrag *e = r[y].b.teile.e[0]; pl_add(AL.a, &kb.teile, e); if (e == q->kopf) kb.kopf = e;
            kb.bytes += r[y].b.bytes; if (!r[y].b.groesse_da) kb.groesse_da = false; if (r[y].b.gekappt) kb.gekappt = true;
        }
        bool tit = r[x].gr != 0, unter = tit && r[x].fk < FK_SONST && (r[x].fk & 0x1000000);
        if (unter) { const char *z = ohne_ort_vorne(kern_zeile_anzeige(AL.a, r[x].b.kopf)), *rn = nach_name(z, q->name); kb.name = rn ? rn : z; }   /* Name ihres Kopfs ohne den Namen des Blocks (wie 1.9 teil_name) */
        if (r[x].fk >= FK_SPIEL) {
            const char *id = kern_rest_spiel(K, AL.a, kb.teile.e[0]), *nm = id ? kern_rest_spiel_name(K, AL.a, id) : NULL;
            kb.name = nm ? VERB(AL.a, nm, " (", id, ")") : VERB(AL.a, id ? id : "", " (", T("Spiel/App unbekannt", "game/app unknown"), ")");   /* heißt wie ein einzelner Rest, darunter "Reste (2)" */
            for (int y = 0; y < kb.teile.n; y++) if (kern_ampel(kb.teile.e[y]) > kern_ampel(kb.kopf)) kb.kopf = kb.teile.e[y];   /* was in der Zeile steht, sagt der heikelste Teil */
        } else if (r[x].fk >= FK_SONST) kb.name = r[x].fk >= FK_SONST + 3 ? rt_sich_kopf(AL.a, ((const eintrag *)kb.teile.e[0])->Sich, zahl) : a_fmt(AL.a, r[x].fk == FK_SONST + 1 ? T("Protokolle von PS5 Cleanup (%d)", "PS5 Cleanup logs (%d)") : T("Leere Spielordner (%d)", "Empty game folders (%d)"), zahl);   /* E-2912-07 */
        bool offen = kl_offen(&kb.teile);
        ZEILE(kb, !tit || r[x].fk >= FK_SONST ? ZA_NORMAL : unter ? ZA_GRUPPE : r[x].gr == GR_ZUSATZ ? ZA_DLC : r[x].gr >= GR_DATEIEN ? ZA_ALLE : ZA_SPIEL, r[x].gr, offen ? 2 : 1, q, -1);
        for (int y = x; y < m; y++) if (r[y].fk == r[x].fk) { r[y].weg = true; if (offen) ZEILE(r[y].b, r[y].za, r[x].fk >= FK_SONST ? r[x].gr : r[y].gr, 3, r[y].q, r[y].j); }   /* Prüfung 778 P3-3: Protokolle vom USB-Laufwerk und von der Konsole unter einer Zeile */
    }
    #undef ZEILE
    AL.n = n; AL.k = 1000 + rt_offen; al_titel_bl = AL.bl; al_titel_offen = rt_offen;
    AL.funde_n = K->Funde.n; AL.funde_e = (void *)K->Funde.e; AL.fnr = K->FUNDE_NR; AL.hg = A.hg_n; AL.sort = sortierung;
    if (kl_frisch) {   /* die Seite wäre nur ein Kopf: gleich aufgeklappt */
        kl_frisch = false;
        if (n == 1 && al_zkl[0] == 1) { kl_setzen(&AL.bl[0].teile, true); AL.k = -1; al_ordnen_titel(); return; }
    }
    if (al_b >= AL.n) { al_b = AL.n > 0 ? AL.n - 1 : 0; al_t = -1; }
    if (!al_mehr(al_b) || al_t >= AL.bl[al_b].teile.n) al_t = -1;
}
/* Zeile b auf- bzw. zuklappen; die Markierung steht danach auf ihrem Kopf */
static void rt_klapp(int b, bool auf)
{
    if (rt_block >= 0 || !al_klappkopf(b)) return;
    kl_setzen(&AL.bl[b].teile, auf); al_b = b; al_t = -1; AL.k = -1; al_ordnen_titel();
}
static int al_vater(int b) { if (al_klapp(b) == 3) while (b > 0 && al_klapp(b) == 3) b--; return b; }   /* Kopf eines eingerückten Teils */
/* NEU 2.0 (da_Chris86 26.12.2026, PS5 Cleanup-Kachel): Größe ohne Gesperrtes, das nie mitgeht (Selbstschutz, Sicherung ...) - was gesperrt
 * ist und trotzdem mitgeht (Zusatzinhalte mit dem Spiel), zählt. Nur Anzeige. */
static bool rt_bleibt(eintrag *e) { const char *g; return ablauf_eintrag_gesperrt(&A, e, &g) && !al_geht_mit(e); }
/* Konsole .43 26.12.2026: Kopfzeile über den Kacheln zählte mit Gesperrtem (Medien "105,3 GB", die Kacheln zusammen 31 MB) - jetzt wie die
 * Kacheln ohne Gesperrtes, das nie mitgeht. Die Startseite (weiche_reiter, "Das liegt auf deiner PS5") zählt weiter alles, was auf der PS5 liegt. */
static long long rt_titel_netto(arena *a, const ktitel *t)
{
    long long weg = 0;
    for (int b = 0; b < t->bloecke.n; b++) { const kblock *q = t->bloecke.e[b];
        for (int j = 0; j < q->teile.n; j++) { eintrag *e = q->teile.e[j]; if (!rt_bleibt(e)) continue; groesse *gg = kern_eintrag_groesse_in(K, a, e, true); if (gg) weg += gg->Bytes; } }
    return t->bytes - weg > 0 ? t->bytes - weg : 0;
}
static long long rt_netto(int ti) { return RT.netto && ti >= 0 && ti < RT.n ? RT.netto[ti] : ti >= 0 && ti < RT.n ? RT.t[ti].bytes : 0; }

/* Versions-Pille oben in der Kopfzeile (da_Chris86 26.12.2026 11:51: "das soll im neuen UI auch angezeigt werden") - nur, wenn sie
 * zwischen xl und xr ganz passt (in der Testfassung stehen davor die Pillen SIMULATION/TESTMODUS) */
static void version_kopf11(int xl, int xr, int cy)
{
    char un[32]; upd_holen(un, sizeof un);
    int w = textbreite(0, 24, VERB(fa, kennz11(), " · ", VERSION_ANZEIGE)) + 36 + (un[0] ? 260 : 0);
    if (xr - xl >= w) version_pille11(xr, cy, xl);
}
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:43): Spielstände und Trophäen stehen unter Weiteres, nicht mehr in der Kachel ihres Titels.
 * Ihr Bild bleibt nach der Regel vom 26.12. trotzdem das Kachelbild eines Titels, der nicht mehr da ist (sonst Spielstand oder Trophäen-Liste):
 * Kennung (kern_block_kennung, dieselbe Zuordnung wie bisher) -> Kopf des Blocks; je Nachschauen einmal gebaut. Nur Anzeige. */
/* F-054 (30.12.2026, Fallout 4 auf der .44: Kachel nur mit Buchstaben, obwohl seine Trophäen-Liste ein Bild hat): kennt die Trophäen-Liste die Kennung des
 * Spiels nicht (Spiel nicht mehr da), zählt der genau gleiche Name - wie beim Zusammenführen der Reste (kern_reiter.c) */
static const eintrag *rt_rest_bild(const char *id, const char *name)
{
    static arena *ra; static mtab m, mn; static int nr = -1, fn = -1; static void *fe;
    if (!id || !id[0]) return NULL;
    if (!ra || nr != K->FUNDE_NR || fn != K->Funde.n || fe != (void *)K->Funde.e) {
        if (ra) arena_frei(ra);
        ra = arena_neu(); m = mt_neu(true); mn = mt_neu(true);
        for (int q = 2; q <= 3; q++) {   /* Spielstand vor Trophäen-Liste (Regel 26.12.) */
            kblock *bl = NULL; int nb = kern_bloecke(K, ra, q, SORT_GROESSTE, &bl);
            for (int i = 0; i < nb; i++) {
                const kblock *b = &bl[i]; if (!b->kopf || b->kopf->AufnSpiel) continue;
                const char *kid = kern_block_kennung(K, ra, b);
                if (kid && kid[0] && !mt_hole(&m, kid)) mt_setze(ra, &m, kid, (void *)b->kopf);
                const char *bn = bild_spielname(b->kopf); if (strlen(bn) >= 2 && !mt_hole(&mn, bn)) mt_setze(ra, &mn, a_kopie(ra, bn), (void *)b->kopf);
            }
        }
        nr = K->FUNDE_NR; fn = K->Funde.n; fe = (void *)K->Funde.e;
    }
    const eintrag *e = (const eintrag *)mt_hole(&m, id);
    return e || !name || strlen(name) < 2 ? e : (const eintrag *)mt_hole(&mn, name);
}
/* Bild einer Kachel nach der Regel vom 26.12.2026; NULL = nur Buchstaben (USB-Stick: sein Symbol, usb_kachel11) */
static const eintrag *rt_bild(const ktitel *t)
{
    if (t->stick) return NULL;
    if (t->haupt) return t->ohne_kachel ? block_bild(t->haupt) : t->haupt->kopf;   /* 27.12.2026: Programm ohne Kachel - Bild aus seiner ELF, auch wenn die erste Zeile seine Einstellungen sind (wie 1.9) */
    for (int q = 2; q <= 3; q++)
        for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; if (b->kopf && b->kopf->Kat == q && !b->kopf->AufnSpiel) return b->kopf; }
    if (t->reiter != REITER_WEITERES) return rt_rest_bild(t->id, t->name);   /* 22:43: Spielstand/Trophäen-Liste stehen jetzt unter Weiteres */
    return NULL;
}

static int rt_gewaehlt(const ktitel *t)
{
    int n = 0;
    for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; for (int j = 0; j < b->teile.n; j++) if (((eintrag *)b->teile.e[j])->Wahl) n++; }
    return n;
}

/* NEU 2.0 (wie 1.9 haken42 0/1/2): Haken einer Kachel in der Übersicht - 0 nichts, 1 teilweise, 2 alles gewählt. Gezählt wird ohne Gesperrtes,
 * das nie mitgeht (rt_bleibt, wie die Größe der Kachel); TV-App und Browser zählen genauso (fd_titel_json "bl" je Eintrag) */
static int rt_kachel_zustand(const ktitel *t)
{
    int w = 0, m = 0;
    for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; for (int j = 0; j < b->teile.n; j++) { eintrag *e = b->teile.e[j]; if (rt_bleibt(e)) continue; m++; if (e->Wahl) w++; } }
    return w == 0 ? 0 : w >= m ? 2 : 1;
}
/* Zeichen oben rechts auf der Kachel: voll = gefüllter Kreis mit Haken, teilweise = Ring mit Strich (deutlich anders, wie 1.9 haken42) */
static void rt_kachel_haken(int x, int y, int w, int z)
{
    if (z == 2) { kreis(x + w - 26, y + 26, 16, S_TUERKIS); symbol(SYM_HAKEN, x + w - 38, y + 14, 24, 0x0D1119); }
    else if (z == 1) { kreis(x + w - 26, y + 26, 16, 0x0D1119); ring(x + w - 26, y + 26, 15.f, 2.5f, S_TUERKIS); rund(x + w - 34, y + 24, 16, 4, 2, S_TUERKIS); }
}

/* ---- Raster: Kacheln in Zeilen zu 8, Abschnitte "Installiert" / "Nicht mehr auf der Konsole" als eigene Zeile ---- */
#define RT_SP 8   /* NEU 2.0 (Spez Punkt 2, 26.12.2026): ohne Erklärspalte 8 je Zeile (vorher 6) - so noch in der TV-App (anzeige.h) */
#define RT_UEB 44
/* NEU 2.0 (da_Chris86 26.12.2026: "3 Kachelreihen pro Seite statt 2, Platz ist da"): am Fernseher 10 je Reihe, Kachel = Bild + 52 (Name, Größe;
 * gewählt zeigt der Haken oben rechts), Überschrift 34 - damit passen Überschrift + 3 Reihen auf eine Seite */
/* E-2912-11 (da_Chris86 29.12.2026 23:03: "Der Gedanke mit 9 statt 10 Kacheln ... hätten wir mehr Platz, das passt schon"): 9 je Reihe, Name in zwei Zeilen,
 * weiter 3 Reihen je Seite (Überschrift 30 + 3 x 217 + 2 x 14 = 709 von 710); das Bild bleibt fast so groß wie vorher (128, vorher 133) */
#define RT_SP11 9
#define RT_BILD11 128
#define RT_GAP11 14
#define RT_UEB11 30
#define RT_TH11(tw) 217
typedef struct { int i, x, y, w, h; } rt_rect;   /* i = Kachel, -1 = Überschrift installiert, -2 = Überschrift Reste, -3 = nicht installiert (nur PKG), -4 = Programme ohne Kachel */
static int rt_layout(int x0, int w, rt_rect *r)
{
    int n = 0, y = 0, gap = RT_GAP11, tw = (w - (RT_SP11 - 1) * gap) / RT_SP11, th = RT_TH11(tw), sp = 0;
    bool weiteres = rt_reiter == REITER_WEITERES;
    int abschnitt = -9;
    for (int i = 0; i < RT.n; i++) {
        int a = weiteres ? 0 : RT.t[i].installiert ? 1 : RT.t[i].ohne_kachel ? 4 : RT.t[i].nur_pkg ? 3 : 2;   /* NEU 2.0 (Helfer g3): ktitel.nur_pkg */
        if (a != abschnitt) {
            if (sp) { y += th + gap; sp = 0; }
            if (!weiteres) { r[n++] = (rt_rect){ a == 1 ? -1 : a == 2 ? -2 : -a, x0, y, w, RT_UEB11 }; y += RT_UEB11; }
            abschnitt = a;
        }
        r[n++] = (rt_rect){ i, x0 + sp * (tw + gap), y, tw, th };
        if (++sp == RT_SP11) { y += th + gap; sp = 0; }
    }
    return n;
}

static void rt_kachel(const rt_rect *q, bool fok)
{
    const ktitel *t = &RT.t[q->i];
    int x = q->x, y = q->y, w = q->w, h = q->h, s = RT_BILD11, bx = x + (w - s) / 2;
    if (fok) { leuchten(x, y, w, h, 16, 18, S_TUERKIS, .45f); rund(x, y, w, h, 16, S_TUERKIS); flaeche d = { false, V1(0x163052, .96f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 4, y + 4, w - 8, h - 8, 13, &d); }
    else { flaeche f = { true, V1(0x19232E, .85f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 16, &f); }
    const eintrag *bf = rt_bild(t);
    int kat = t->reiter == REITER_WEITERES ? t->kat : t->reiter == REITER_MEDIEN ? 6 : 1;
    if (t->reiter == REITER_WEITERES) {
        const bild11 *b = &b11_sym_k[kat_index11(kat == 2 ? 2 : kat == 3 ? 3 : kat == 4 ? 4 : kat == 7 ? 7 : kat == 6 ? 6 : 5)];
        if (b->px && b->w > 0) { int bw = s * 3 / 4, bh = bw * b->h / b->w; bild11_zeichnen(b, x + (w - bw) / 2, y + 10 + (s - bh) / 2, bw, bh, 0); }
    } else if (t->stick) usb_kachel11(bx, y + 10, s, 12);
    else bild_kachel11(bx, y + 10, s, 12, bf, kat, t->name, 1.f);
    int ny = kachel_name_zeichnen(x + w / 2, y + 10 + s + 21, w - 14, t->name, fok, t, 10);
    const char *gr = t->groesse_da ? kern_groesse_text(fa, rt_netto(q->i)) : T("wird gezählt", "counting");   /* NEU 2.0: ohne Gesperrtes */
    text_mitte_passend(x + w / 2, ny + 22, 2, 19, 15, S_TUERKIS, gr, w - 20);
    /* NEU 2.0 (3 Reihen): "n von m gewählt" entfällt - der Haken oben rechts zeigt es; teilweise gewählt mit eigenem Zeichen (wie 1.9 haken42) */
    rt_kachel_haken(x, y, w, rt_kachel_zustand(t));
    if (kat == 7) { flaeche r2 = { false, V1(0, 0), 0x6B5520, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 16, &r2); }
}

/* Reiterleiste Spiele / Medien / Weiteres (wie bisher die Bereiche: Symbol, Name, Zahl; der gewählte blau)
 * NEU 2.0 (Prüfung 750 Nr. 8): nie unter der Statusleiste - lässt sie zu wenig Platz, kompakt (reiter11_stufe, seiten_11.h) */
static void rt_reiterleiste(int ty, int th)
{
    int x = R11_X, cy = ty + th / 2;
    x += kappe11(x, cy, "L1", S_TEXT2) + 8;
    static const int sym_k[3] = { 1, 6, 5 };
    const char *nm[3], *lab[3]; int grund[3], nw[3], nmax = 0;
    for (int r = 0; r < 3; r++) {
        ktitel *tt = NULL; int n = r == rt_reiter ? RT.n : rt_titel_gemerkt(r, sortierung, &tt);   /* K5: nicht in jedem Bild neu */
        if (r == rt_reiter) tt = RT.t;
        /* NEU 2.0 (wie 1.9 app.c Reiter "n von m"): ist im Reiter etwas gewählt, "Kacheln mit Auswahl von allen Kacheln" */
        int g = 0; for (int i = 0; i < n; i++) if (rt_gewaehlt(&tt[i])) g++;
        lab[r] = g ? a_fmt(fa, T("%d von %d", "%d of %d"), g, n) : a_fmt(fa, "%d", n); nm[r] = rt_name(r);
        grund[r] = 6 + 44 + 8 + textbreite(2, 24, lab[r]) + 14 + 6; nw[r] = textbreite(1, 24, nm[r]) + 8;
    }
    int stufe = reiter11_stufe(3, grund, nw, rt_reiter, x, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(statusleiste11_min(th, 10)), reiter11_grenze(statusleiste11_min(th, 11)), &nmax);
    if (stufe > 0) {   /* F-065: enge Leiste - erst die Zahl kürzer, dann der Name */
        for (int r = 0; r < 3; r++) { lab[r] = reiter11_kurz(lab[r]); grund[r] = 6 + 44 + 8 + textbreite(2, 24, lab[r]) + 14 + 6; }
        stufe = reiter11_stufe(3, grund, nw, rt_reiter, x, 20 + kappe11(0, -100, "R1", 0), reiter11_grenze(statusleiste11_min(th, 10)), reiter11_grenze(statusleiste11_min(th, 11)), &nmax);
    }
    for (int r = 0; r < 3; r++) {
        bool akt = r == rt_reiter, name = stufe == 0 || akt;
        int ng = 24; const char *nr = name && akt && stufe == 2 ? reiter11_name(nm[r], nmax, &ng) : nm[r];
        int w = 6 + 44 + 8 + (name ? textbreite(1, ng, nr) + 8 : 0) + textbreite(2, 24, lab[r]) + 14;
        if (akt) { leuchten(x, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(x, ty, w, th, th / 2, S_BLAU); flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 6, cy - 17, 44, 34, 12, &d); }
        else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, ty, w, th, th / 2, &f); }
        const bild11 *b = &b11_sym_k[kat_index11(sym_k[r])];
        if (b->px && b->w > 0 && b->h > 0) { int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; } bild11_zeichnen(b, x + 10 + (36 - bw) / 2, cy - bh / 2, bw, bh, 0); }
        int tx = x + 6 + 44 + 8;
        if (name) { text(tx, gl11(ty, th, ng), 1, ng, akt ? S_TEXT_W : S_TEXT, nr); tx += textbreite(1, ng, nr) + 8; }
        text(tx, gl11(ty, th, 24), 2, 24, akt ? S_TEXT_W : S_GRAU, lab[r]);
        x += w + 6;
    }
    rt_reiter_ende = x + 20 + kappe11(x + 20, cy, "R1", S_TEXT2);   /* NEU 2.0: rechte Kante für statusleiste11 */
}

/* Erklärspalte zur markierten Kachel: was drin ist und was danach passiert, je Bereich mit der Ampel seiner Zeilen */
static void rt_kasten_daten(kasten_d *d)   /* NEU 2.0 (N5): auch für Browser und TV-App (fern_tv.h) */
{
    memset(d, 0, sizeof *d);
    if (RT.n <= 0) return;
    const ktitel *t = &RT.t[rt_fokus];
    k_absatz *ab = d->ab; int n = 0;
    for (int q = 1; q <= KAT_ANZ && n < 6; q++) {
        if (!t->anz[q]) continue;
        long long by = 0; int rot = 0, gelb = 0, z = 0;
        for (int i = 0; i < t->bloecke.n; i++) {
            const kblock *b = t->bloecke.e[i]; if (!b->kopf || b->kopf->Kat != q) continue;
            by += b->bytes;
            for (int j = 0; j < b->teile.n; j++) { int am = kern_ampel(b->teile.e[j]); z++; if (am == AMPEL_ROT) rot++; else if (am == AMPEL_GELB) gelb++; }
        }
        const char *folge = rot ? T("endgültig weg", "gone for good") : gelb ? ((q == 1 || q == 6) && t->reiter != REITER_WEITERES ? T("neu installieren", "reinstall") : T("kommt nicht von selbst wieder", "does not come back by itself")) : T("es geht nichts verloren", "nothing is lost");
        uint32_t fb = rot ? N_ROT : gelb ? S_GOLD : S_GRUEN;
        ab[n++] = (k_absatz){ (q == 1 || q == 6) && t->reiter != REITER_WEITERES ? (q == 1 ? T("Spiel", "Game") : T("App", "App")) : kern_kat_name(q),
                              VERB(fa, a_fmt(fa, "%d", z), EINTRAEGE(z), " · ", kern_groesse_text(fa, by), " – ", folge), fb, NULL };
    }
    int ze = 0; for (int q = 1; q <= KAT_ANZ; q++) ze += t->anz[q];
    const char *unter = VERB(fa, a_fmt(fa, "%d", ze), EINTRAEGE(ze), t->groesse_da ? " · " : "", t->groesse_da ? kern_groesse_text(fa, t->bytes) : "");
    d->st_art = 5;
    /* NEU 2.0 (da_Chris86 26.12.2026 18:50, wie 1.9 "Alle an/aus"): △ in der Übersicht gilt für alle Kacheln des Reiters */
    /* ui_loesch 27.12.2026 (Befund F4/LS7): auch unter Weiteres derselbe Satz - △ hakt wie 1.9 "ganzen Bereich wählen" auch Gelbes an (vorher
     * hieß es dort "wobei nichts verloren geht", das stimmte nicht) */
    d->st = T("△ Alle an/aus: alles außer dem, was nur einzeln geht (z. B. Spielstände).", "△ All on/off: everything except what can only be chosen one by one (e.g. saves).");
    d->k = t->reiter == REITER_WEITERES ? t->kat : t->reiter == REITER_MEDIEN ? 6 : 1;
    d->bild = rt_bild(t); d->titel = t->name; d->unter = unter; d->n = n; d->wer = t;
}
static void rt_kasten(int x, int y, int w, int h)
{
    if (RT.n <= 0) { karte11(x, y, w, h, 20); return; }
    kasten_d d; rt_kasten_daten(&d);
    kasten_status_art = d.st_art; kasten_status = d.st;
    kasten_zeichnen(x, y, w, h, d.bild, d.k, d.titel, d.unter, d.ab, d.n, d.wer);
}

static void schirm_kacheln(void)
{
    hintergrund11();
    ablauf_texte_frei(&A);
    rt_ordnen();
    /* NEU 2.0 (wie 1.9 app.c schirm_liste "Auswahl insgesamt"): Pille "✓ 2 ausgewählt · 181 Byte" - Größe nur, wenn alles gezählt ist */
    int gw = 0; long long gb = 0; bool galle = true, ggek = false, jbw = false;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i]; if (!f->Wahl) continue;
        gw++; if (f->Jailbreak) jbw = true;
        groesse *g = kern_eintrag_groesse_in(K, fa, f, true); if (!g) galle = false; else { gb += g->Bytes; if (g->Gekappt) ggek = true; }
    }
    {   /* Kopf wie in der Liste: Schriftzug | Was soll weg? ... Optionen, Auswahl */
        int cy = R11_O + 22, x = R11_X;
        x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
        const char *pt = gw == 0 ? T("Nichts ausgewählt", "Nothing selected")
                                 : VERB(fa, a_fmt(fa, T("%d ausgewählt", "%d selected"), gw), galle ? VERB(fa, " · ", groesse_von(fa, gb, ggek)) : "");
        int pw = 24 + 34 + 12 + textbreite(1, 26, pt) + 24, px = BREITE - R11_X - pw;
        const char *ot = T("Optionen", "Options"); int ow = 12 + 42 + 12 + textbreite(1, 26, ot) + 22, ox = px - 16 - ow;
        int pb = warn_pillen11_breite(22), xr = ox - 12;
        int tb = xr - x - 24 - pb > 160 ? xr - x - 24 - pb : 160, tg = 30; const char *ti = T("Was soll weg?", "What should go?"); while (tg > 22 && textbreite(1, tg, ti) > tb) tg--;   /* F-065: russischer Titel war abgeschnitten */
        ti = kuerzen(1, tg, ti, tb);
        text(x, gl11(cy - 22, 44, tg), 1, tg, S_TEXT, ti); x += textbreite(1, tg, ti) + 24;
        x = warn_pillen11_bis(x, cy, xr);
        version_kopf11(x + 8, ox - 16, cy);
        /* ui_loesch 27.12.2026 (Befund F10, wie 1.9 app.c schirm_liste jbp = jbw && k == 7): goldene Pille, wenn ein Jailbreak-Eintrag gewählt
         * ist und der Reiter mit dem Jailbreak (Weiteres) offen ist */
        bool jbp = jbw && rt_reiter == REITER_WEITERES;
        if (jbp) gold11(px, cy - 25, pw, 50, 25, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .05f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(px, cy - 25, pw, 50, 25, &f); }
        symbol(SYM_HAKEN, px + 24, cy - 17, 34, gw ? (jbp ? S_GOLD : S_SYM) : S_GRAU2);
        text(px + 24 + 34 + 12, gl11(cy - 25, 50, 26), 1, 26, gw ? S_TEXT_W : S_GRAU, pt);
        { flaeche f = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(ox, cy - 25, ow, 50, 25, &f); }
        knopf11(KN_OPT, ox + 12, cy, S_TEXT_W);
        text(ox + 12 + 42 + 12, gl11(cy - 25, 50, 26), 1, 26, S_TEXT_W, ot);
    }
    int ty = R11_O + 50 + 20, th = 46;
    rt_reiterleiste(ty, th);
    statusleiste11(rt_reiter_ende, ty, th);   /* NEU 2.0 (Spez Punkt 1): Konsole, Laufwerke, Kopplung, Jailbreak */
    /* NEU 2.0 (Spez Punkt 2, da_Chris86 26.12.2026): keine Erklärspalte mehr - die Kacheln nehmen die ganze Breite */
    int y0 = ty + th + 20, ph = FUSS11_Y - 20 - y0, lx = R11_X, lw = BREITE - 2 * R11_X;
    karte11(lx, y0, lw, ph, 20);
    const char *kopf_zt = "";
    {   /* Zeile über den Kacheln - gezeichnet weiter unten, wenn die Seite feststeht */
        long long s = 0; bool alle = true; int inst = 0;
        for (int i = 0; i < RT.n; i++) { if (RT.t[i].groesse_da) s += rt_netto(i); else alle = false; if (RT.t[i].installiert) inst++; }
        const char *zt = rt_reiter == REITER_WEITERES ? BEREICHE_N(RT.n)
                       : TITEL_INST(RT.n, inst);
        zt = VERB(fa, zt, " · ", alle ? "" : T("mind. ", "min. "), kern_groesse_text(fa, s), " · ", sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first"));
        /* NEU 2.0 (wie 1.9 app.c schirm_liste): solange im Hintergrund gezählt wird, steht dabei, wie weit */
        if (A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt) zt = VERB(fa, zt, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), A.hg_n, A.hg_gesamt));
        kopf_zt = zt;
    }
    int ox = lx + 24, ow = lw - 48 - 14, oy = y0 + 56, oh = y0 + ph - 12 - oy;   /* NEU 2.0: 3 Reihen je Seite */
    rt_rect *r = a_hole(fa, sizeof(rt_rect) * (size_t)(RT.n + 6));
    int nr = rt_layout(ox, ow, r), gesamt = 0, fr = -1;
    for (int i = 0; i < nr; i++) { if (r[i].y + r[i].h > gesamt) gesamt = r[i].y + r[i].h; if (r[i].i == rt_fokus) fr = i; }
    if (fr >= 0) { if (r[fr].y < rt_py) rt_py = r[fr].y - (fr > 0 && r[fr - 1].i < 0 ? RT_UEB11 : 0); if (r[fr].y + r[fr].h > rt_py + oh) rt_py = r[fr].y + r[fr].h - oh; }
    if (rt_py > gesamt - oh) rt_py = gesamt - oh;
    if (rt_py < 0) rt_py = 0;
    {   /* NEU 2.0 (Prüfbild 26.12.): der Bildlauf beginnt immer mit einer ganzen Zeile (Überschrift oder Kacheln) - Bilder halb sichtbarer
         * Kacheln werden nicht gezeichnet, sonst bliebe oben ein leerer Streifen */
        int s0 = 0;
        for (int i = 0; i < nr; i++) if (r[i].y <= rt_py && r[i].y > s0) s0 = r[i].y;
        while (fr >= 0 && r[fr].y + r[fr].h > s0 + oh) { int nx = 1 << 30; for (int i = 0; i < nr; i++) if (r[i].y > s0 && r[i].y < nx) nx = r[i].y; if (nx == 1 << 30) break; s0 = nx; }
        for (int i = 0; i < nr; i++) if (r[i].i < 0 && r[i].y + RT_UEB11 == s0 && (fr < 0 || r[fr].y + r[fr].h <= r[i].y + oh)) s0 = r[i].y;   /* Überschrift mitnehmen */
        rt_py = s0;
    }
    {   /* Kopfzeile: links Anzahl, Größe, Sortierung; rechts "Seite x von y"; dazwischen klein grau der △-Hinweis (bisher in der Spalte) */
        int seiten = gesamt > oh ? (gesamt + oh - 1) / oh : 1, s = rt_py + oh >= gesamt ? seiten : (rt_py + oh / 2) / oh + 1;   /* NEU 2.0: gerundet (Bildlauf in ganzen Reihen) */
        if (s > seiten) seiten = s;
        const char *st = seiten > 1 ? a_fmt(fa, T("Seite %d von %d", "page %d of %d"), s, seiten) : "";
        int sw = st[0] ? textbreite(0, 24, st) : 0, zw = textbreite(0, 24, kopf_zt), zmax = lw - 48 - (sw ? sw + 32 : 0);
        if (st[0]) text_rechts(lx + lw - 24, y0 + 40, 0, 24, S_GRAU, st);
        if (zw > zmax) zw = zmax;
        text_passend(lx + 24, y0 + 40, 0, 24, 20, S_GRAU, kopf_zt, zw);
        if (RT.n > 0) {
            kasten_d kd; rt_kasten_daten(&kd);
            int hx = lx + 24 + zw + 40, hb = lx + lw - 24 - (sw ? sw + 40 : 0) - hx;
            if (kd.st && kd.st[0] && hb > 220) text_passend_satz(hx, y0 + 39, 0, 20, 16, S_GRAU2, kd.st, hb);
        }
    }
    if (RT.n == 0) text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here."));
    int inst = 0, rest = 0, npk = 0, ohk = 0; for (int i = 0; i < RT.n; i++) { if (RT.t[i].installiert) inst++; else if (RT.t[i].ohne_kachel) ohk++; else if (RT.t[i].nur_pkg) npk++; else rest++; }
    clip_y0 = oy - 6; clip_y1 = oy + oh + 6;
    for (int i = 0; i < nr; i++) {
        rt_rect q = r[i]; q.y = oy + r[i].y - rt_py;
        if (q.y < oy - 6 || q.y + q.h > oy + oh + 6) continue;   /* nur ganz sichtbare Kacheln (Bilder halten sich nicht an clip_y) */
        if (q.i < 0 && (i + 1 >= nr || oy + r[i + 1].y - rt_py + r[i + 1].h > oy + oh + 6)) continue;   /* NEU 2.0: Überschrift nur mit ihren Kacheln */
        if (q.i == -1) text_gesperrt(q.x, q.y + 21, 1, 20, S_GRAU2, VERB(fa, rt_reiter == REITER_MEDIEN ? T("INSTALLIERT", "INSTALLED") : T("INSTALLIERT", "INSTALLED"), a_fmt(fa, " · %d", inst)), .12f);
        else if (q.i == -4) text_gesperrt(q.x, q.y + 21, 1, 20, S_GRAU2, VERB(fa, gross11(T("Programme ohne Kachel", "Apps without a tile")), a_fmt(fa, " · %d", ohk)), .12f);
        else if (q.i == -3) text_gesperrt(q.x, q.y + 21, 1, 20, S_GRAU2, VERB(fa, T("NICHT INSTALLIERT · NUR INSTALLATIONSDATEIEN", "NOT INSTALLED · INSTALL FILES ONLY"), a_fmt(fa, " · %d", npk)), .12f);
        else if (q.i == -2) text_gesperrt(q.x, q.y + 21, 1, 20, S_GRAU2, VERB(fa, T("NICHT MEHR AUF DER KONSOLE · NUR NOCH RESTE", "NO LONGER ON THE CONSOLE · LEFTOVERS ONLY"), a_fmt(fa, " · %d", rest)), .12f);
        else rt_kachel(&q, q.i == rt_fokus);
    }
    clip_y0 = 0; clip_y1 = 1 << 30;
    if (gesamt > oh) {
        int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, tb = sh0 * oh / gesamt; if (tb < 40) tb = 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
        rund(sx, sy0 + (sh0 - tb) * (rt_py < gesamt - oh ? rt_py : gesamt - oh) / (gesamt - oh > 0 ? gesamt - oh : 1), 6, tb, 3, S_GRAU2);
    }
    bool auswahl = gw > 0;
#ifdef NUR_LESEN
    auswahl = false;
#endif
    if (testmodus) auswahl = false;
    if (!optionen_offen && !fuss11_opt_app) {
        fl_knopf tn[6] = { { KN_X, NULL, T("Kachel öffnen", "Open tile") },
                           { KN_DREIECK, NULL, T("Alle an/aus", "All on/off") },   /* NEU 2.0 (18:50): alle Kacheln des Reiters */
                           { -1, "L1R1", T("Reiter", "Tab") }, { -1, "L2R2", T("Seite", "Page") }, { KN_O, NULL, T("Zurück", "Back") }, { KN_TOUCH, NULL, T("Backup", "Backup") } };
        fuss_liste11(tn, 6, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    } else fuss_liste11(NULL, 0, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    hinweis_ueber = FUSS11_Y - 16;
    fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;
    fuss11(NULL, 0, NULL);
    if (optionen_offen) optionen11();
}

/* △ auf einer Kachel (Spiele/Medien): wie 1.9 der Haken am Block (ablauf_block_setzen) - AN: alles Freie der Kachel (frei = nicht gesperrt und
 * nicht "nur einzeln" - ablauf_block_nur_einzeln; Teile einer App auf dem USB-Laufwerk gehen wie 1.9 mit); "nur einzeln" Angehaktes bleibt
 * dabei stehen. Prüfung 748 P2-1: nicht je Block umschalten - angehakt wird über den Kern (ablauf_block_setzen für Blöcke, in denen noch
 * Freies fehlt). AUS (alles Freie ist schon gewählt, oder es gibt nichts Freies, aber etwas ist angehakt): NEU 2.0 (ui_loesch 27.12.2026,
 * Befund L2) wie 1.9 ablauf_block_setzen(ein = false) - ALLES in der Kachel heraus, was nicht gesperrt ist, auch einzeln Angehaktes
 * (vorher blieb es stehen). Kacheln unter Weiteres sind in 1.9 ein Bereich: dort gilt die Regel von "Alle an/aus" (rt_bereich_umschalten). */
static bool rt_frei(eintrag *f) { const char *g; return !ablauf_eintrag_gesperrt(&A, f, &g) && !ablauf_block_nur_einzeln(f); }
static void rt_liste_dazu(pliste *p, const ktitel *t)   /* alle Einträge einer Kachel (jeder steht in genau einem Block) */
{
    for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; for (int j = 0; j < b->teile.n; j++) pl_add(fa, p, b->teile.e[j]); }
}
/* NEU 2.0 (ui_loesch 27.12.2026, Befund B1/L1/LS1): △ "Alle an/aus" wie 1.9 (app.c taste_liste T_DREIECK, ablauf_bereich_setzen) - für die
 * Einträge p: ist nicht alles an (ablauf_liste_bereich_zustand != 2), alles an, was "ganzer Bereich" anhakt (ablauf_bereich_frei: nie Paket,
 * nur einzeln, Rotes, USB-Laufwerk); sonst ALLES heraus, was nicht gesperrt ist (auch einzeln Angehaktes). Geht nichts gesammelt und ist nichts
 * angehakt: nur der Hinweis. */
/* Ein Druck über mehrere Bereiche (Reiter Weiteres): ein Eintrag, den "an" zwar zählt, der Kern aber gleich wieder abwählt (z. B. eine Liste der
 * PS4-Trophäen, die nur mit dem Fortschritt geht - kern_abhaengige_mitnehmen), ließ den Zustand nie "alles an" werden; in 1.9 tat △ in so
 * einem Bereich nur nichts, hier blieb dadurch der ganze Reiter angehakt (PC-Test 27.12.2026, Testbaum zuordnung_baum.py). Darum: ändert
 * "an" nichts mehr, schaltet derselbe Druck aus. Wo 1.9 "alles an" erreicht, ist es dasselbe. */
static void rt_bereich_umschalten(const pliste *p, const char *hinweis_einzeln)
{
    if (p->n <= 0) return;
    int z = ablauf_liste_bereich_zustand(&A, p);
    if (ablauf_liste_bereich_nur_einzeln(&A, p) && z == 0) { kurz(hinweis_einzeln); return; }
    if (z != 2) {
        int n = K->Funde.n; unsigned char *vor = a_hole(fa, (size_t)n + 1); bool anders = false;
        for (int i = 0; i < n; i++) vor[i] = ((eintrag *)K->Funde.e[i])->Wahl;
        ablauf_liste_bereich_setzen(&A, p, true);
        for (int i = 0; i < n && !anders; i++) if (vor[i] != (unsigned char)((eintrag *)K->Funde.e[i])->Wahl) anders = true;
        if (anders) return;
    }
    ablauf_liste_bereich_setzen(&A, p, false);
}
static void rt_alles(const ktitel *t)
{
    if (t->reiter == REITER_WEITERES) {
        pliste p = {0}; rt_liste_dazu(&p, t);
        rt_bereich_umschalten(&p, T("Hier nur einzeln wählbar: die Kachel mit ✕ öffnen.", "Individually only here: open the tile with ✕."));
        return;
    }
    int frei = 0, an = 0, alle_an = 0; const char *g;
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *b = t->bloecke.e[i];
        for (int j = 0; j < b->teile.n; j++) {
            eintrag *f = b->teile.e[j]; if (ablauf_eintrag_gesperrt(&A, f, &g)) continue;
            if (f->Wahl) alle_an++;
            if (ablauf_block_nur_einzeln(f)) continue;
            frei++; if (f->Wahl) an++;
        }
    }
    if (frei == 0 && alle_an == 0) { kurz(T("Hier nur einzeln wählbar: die Kachel mit ✕ öffnen.", "Individually only here: open the tile with ✕.")); return; }
    if (frei == 0 || an == frei) {   /* AUS wie 1.9 ablauf_block_setzen(ein = false) */
        for (int i = 0; i < t->bloecke.n; i++) {
            const kblock *b = t->bloecke.e[i];
            for (int j = 0; j < b->teile.n; j++) { eintrag *f = b->teile.e[j]; if (f->Wahl && !ablauf_eintrag_gesperrt(&A, f, &g)) ablauf_eintrag_setzen(&A, f, false); }
        }
        return;
    }
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *b = t->bloecke.e[i]; bool fehlt = false;   /* erst beim Erreichen des Blocks prüfen - der Kern nimmt Abhängiges mit */
        for (int j = 0; j < b->teile.n && !fehlt; j++) { eintrag *f = b->teile.e[j]; if (!f->Wahl && rt_frei(f)) fehlt = true; }
        if (fehlt) ablauf_block_setzen(&A, &b->teile);
    }
}

/* ✕ auf einer Zeile der geöffneten Kachel (bzw. △ im geöffneten Teil): der Haken der Zeile (al_block_setzen -> ablauf_block_setzen; ein Eintrag:
 * eintrag_umschalten, mit allem, was der Kern von selbst mitnimmt).
 * LS8 (27.12.2026): wird die Zeile "Spiel"/"App" abgewählt, gehen wie 1.9 (ein Block, ablauf_block_setzen mit ein = false) auch die eigenen
 * Zeilen desselben Blocks heraus (Spieldatei, Installations-/Update-Datei ...). Ein eingerückter Teil (aufgeklappt) schaltet wie in 1.9 nur sich.
 * Installationsdateien (ZA_ALLE): sind alle freien an, gehen alle heraus, sonst alle an - dieselben Einträge, die bis 1.9 EINE Zeile waren
 * E-2712-18 (da_Chris86 27.12.2026 17:54 "wenn Payload Manager zum Löschen ausgewählt wird, dass alles mitgeht"): die Zeile "App" eines
 * Payload-Verwalters nimmt seine Downloads mit (an und aus) - einzeln abwählen geht danach. Selbst Hochgeladenes nie still (13.11.2026). */
static bool rt_zeile_an(const kblock *x) { const char *g; for (int i = 0; i < x->teile.n; i++) { eintrag *f = x->teile.e[i]; if (f->Wahl && !ablauf_eintrag_gesperrt(&A, f, &g)) return true; } return false; }
static bool rt_programm_an(const kblock *x) { for (int i = 0; i < x->teile.n; i++) { const eintrag *f = x->teile.e[i]; if (f->Wahl && al_ist_programm(f)) return true; } return false; }
/* Ordner der Info-Karte: die Downloads, die rt_zeile_setzen mit der Zeile "App" eines Payload-Verwalters mitnimmt (gleiche Bedingungen) */
static void rt_ordner_dazu(int b, pliste *p)
{
    if (rt_offen < 0 || rt_offen >= RT.n || !RT.t[rt_offen].verwalter || al_zeilenart(b) != ZA_SPIEL || al_klapp(b) == 3) return;
    bool prog = false; for (int i = 0; i < AL.bl[b].teile.n; i++) if (al_ist_programm(AL.bl[b].teile.e[i])) prog = true;
    if (!prog) return;
    const ktitel *t = &RT.t[rt_offen]; const char *g;
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *d = t->bloecke.e[i]; if (d->sammel != SAMMEL_GELADEN) continue;
        for (int j = 0; j < d->teile.n; j++) { eintrag *f = d->teile.e[j]; if (!ablauf_block_nur_einzeln(f) && !ablauf_eintrag_gesperrt(&A, f, &g)) pl_add(fa, p, f); }
    }
}
static void rt_zeile_setzen(int b)
{
    if (b < 0 || b >= AL.n) return;
    const char *g = NULL, *g0 = NULL;
    {   /* E-2912-08: ✕ auf der Sicherung führt zum Zurückholen */
        const eintrag *e0 = AL.bl[b].teile.n ? AL.bl[b].teile.e[0] : NULL;
        if (rt_sich_eigen(b)) { sp_oeffnen(1); return; }
        if (e0 && e0 != &RESTE_ZEILE && e0->Sich) { kurz(T("Diese Sicherung gehört zu einer anderen PS5 – zurückholen lässt sie sich nur dort.", "This backup belongs to another PS5 – it can only be restored there.")); return; }
    }
    if (al_zeile_alle(b)) {
        const pliste *p = &AL.bl[b].teile; int frei = 0, an = 0;
        for (int i = 0; i < p->n; i++) { eintrag *f = p->e[i]; if (ablauf_eintrag_gesperrt(&A, f, &g)) { if (!g0) g0 = g; continue; } frei++; if (f->Wahl) an++; }
        if (!frei) { kurz(g0 && g0[0] ? g0 : T("Nicht wählbar.", "Not selectable.")); return; }
        const eintrag *w = NULL;
        for (int i = 0; i < p->n; i++) {
            eintrag *f = p->e[i]; if (f->Wahl == (an < frei) || ablauf_eintrag_gesperrt(&A, f, &g)) continue;
            ablauf_eintrag_setzen(&A, f, an < frei); if (f->Wahl && !w && (f->Jailbreak || f->BezugWarnung || f->Achtung)) w = f;
        }
        eintrag_warnung(w); if (an == frei) hinweis_bis = 0;   /* Prüfung 758 P2: dieselben Hinweise wie beim einzelnen Anhaken */
        return;
    }
    bool vorher = rt_zeile_an(&AL.bl[b]), prog = rt_programm_an(&AL.bl[b]);
    al_block_setzen(b);
    const kblock *q = al_zgueltig(b) ? al_qbl[b] : NULL;
    if (al_zeilenart(b) == ZA_SPIEL && al_klapp(b) != 3 && rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].verwalter && rt_programm_an(&AL.bl[b]) != prog) {   /* Prüfung 759 P3-2: nach dem Programm selbst - waren nur die Einstellungen schon an, gingen die Downloads nicht mit */
        const ktitel *t = &RT.t[rt_offen];
        for (int i = 0; i < t->bloecke.n; i++) {
            const kblock *d = t->bloecke.e[i]; if (d->sammel != SAMMEL_GELADEN) continue;
            for (int j = 0; j < d->teile.n; j++) { eintrag *f = d->teile.e[j]; if (f->Wahl == prog && (prog || !ablauf_block_nur_einzeln(f)) && !ablauf_eintrag_gesperrt(&A, f, &g)) ablauf_eintrag_setzen(&A, f, !prog); }
        }
    }
    if (!vorher || rt_zeile_an(&AL.bl[b]) || al_zeilenart(b) != ZA_SPIEL || al_klapp(b) == 3 || !q || q->kopf == &RESTE_ZEILE) return;
    for (int j = 0; j < q->teile.n; j++) { eintrag *f = q->teile.e[j]; if (f->Wahl && !ablauf_eintrag_gesperrt(&A, f, &g)) ablauf_eintrag_setzen(&A, f, false); }
}

/* NEU 2.0 (da_Chris86 26.12.2026 18:50: "Alle an/aus" wie in 1.9): △ in der Übersicht - für alle Einträge ALLER Kacheln des Reiters.
 * ui_loesch 27.12.2026 (Befund B1, P1): jetzt genau die Regel von 1.9 "ganzen Bereich wählen" (rt_bereich_umschalten) - vorher ging es über den
 * Block-Haken und hakte so auch Teile einer App auf dem USB-Laufwerk an (1.9 nie); "aus" ließ einzeln Angehaktes stehen (1.9 nahm alles raus). */
static void rt_alles_reiter(void)
{
    pliste p = {0};
    /* Prüfung 753 B2: in 1.9 war Jailbreak ein eigener Bereich - "alle an" in Sonstiges fasste ihn nie an. Im Reiter Weiteres bleibt die Kachel
     * Jailbreak darum aus dem △ der Übersicht heraus (wie die Sichern-Seite sk_ohne_jb), solange dort noch andere Kacheln stehen; in der
     * geöffneten Kachel Jailbreak wirkt △ weiter wie 1.9 "ganzen Bereich wählen". */
    bool andere = false;
    for (int ti = 0; ti < RT.n; ti++) if (!(RT.t[ti].reiter == REITER_WEITERES && RT.t[ti].kat == 7)) andere = true;
    for (int ti = 0; ti < RT.n; ti++) if (!(andere && RT.t[ti].reiter == REITER_WEITERES && RT.t[ti].kat == 7)) rt_liste_dazu(&p, &RT.t[ti]);
    rt_bereich_umschalten(&p, T("Hier geht alles nur einzeln: eine Kachel mit ✕ öffnen.", "Everything here goes individually only: open a tile with ✕."));
}

static void rt_reiter_wechsel(int d)
{
    int nr = rt_reiter + d;
    if (nr < 0 || nr > 2) return;
    rt_reiter = nr; rt_fokus = 0; rt_offen = -1; rt_py = 0; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; rt_block = -1;
}

/* ←→↑↓ im Raster: die nächste Kachel in dieser Richtung (nach Lage auf dem Bildschirm) */
static void rt_schritt(int dx, int dy)
{
    if (RT.n <= 0) return;
    rt_rect *r = a_hole(fa, sizeof(rt_rect) * (size_t)(RT.n + 6));
    int nr = rt_layout(0, 1000, r), von = -1;
    for (int i = 0; i < nr; i++) if (r[i].i == rt_fokus) von = i;
    if (von < 0) { rt_fokus = 0; return; }
    if (dx) { int z = rt_fokus + dx; if (z >= 0 && z < RT.n) rt_fokus = z; return; }
    int cx = r[von].x + r[von].w / 2, cy = r[von].y, best = -1; long bd = 1L << 40;
    for (int i = 0; i < nr; i++) {
        if (r[i].i < 0) continue;
        int ddy = r[i].y - cy; if ((dy > 0 && ddy <= 0) || (dy < 0 && ddy >= 0)) continue;
        long d = (long)(ddy < 0 ? -ddy : ddy) * 4 + (long)abs(r[i].x + r[i].w / 2 - cx);
        if (d < bd) { bd = d; best = r[i].i; }
    }
    if (best >= 0) rt_fokus = best;
}

/* ==== NEU 2.0 (N7, da_Chris86 26.12.2026 12:08): geöffnete Kachel = ihre Teile als Kacheln (Spiel, Zusatzinhalte, Spielstände je Konto,
 * Trophäen-Liste, Aufnahmen ...). Ein Teil mit mehreren Einträgen öffnet sich mit ✕ als Raster seiner Einträge (Aufnahmen mit Vorschaubild).
 * Gewählt wird wie bisher: ✕ auf einem einzelnen Teil = Haken, △ = ganzes Spiel bzw. im geöffneten Teil alle an/aus (ablauf_block_setzen:
 * was nur einzeln geht, bleibt). Die Erklärspalte rechts zeigt den markierten Teil (al_kasten wie in der Liste). */
#define RT_TSP 4
#define RT_BILD 160   /* Bildfläche der Teil-Kacheln: quadratisch, ganz */
static int rt_teil_n(void) { return rt_block >= 0 && rt_block < AL.n ? AL.bl[rt_block].teile.n : AL.n; }
static int rt_teil_fokus(void) { return rt_block >= 0 ? (al_t < 0 ? 0 : al_t) : al_b; }
static void rt_teil_setzen(int i) { int n = rt_teil_n(); if (n <= 0) return; if (i < 0) i = 0; if (i > n - 1) i = n - 1; if (rt_block >= 0) al_t = i; else { al_b = i; al_t = -1; } }
static void rt_teil_pruefen(void)   /* nach al_ordnen_titel: geöffneter Teil noch da? */
{
    if (rt_block >= 0 && (rt_block >= AL.n || !rt_aufklappbar(rt_block))) { rt_block = -1; al_t = -1; }
    if (rt_block >= 0) { al_b = rt_block; if (al_t < 0 || al_t >= AL.bl[rt_block].teile.n) al_t = 0; }
}
static uint32_t rt_ampel_farbe(const pliste *p)
{
    int rot = 0, gelb = 0;
    for (int i = 0; i < p->n; i++) { int a = kern_ampel(p->e[i]); if (a == AMPEL_ROT) rot++; else if (a == AMPEL_GELB) gelb++; }
    return rot ? N_ROT : gelb ? S_GOLD : S_GRUEN;
}
static int rt_teil_hoehe(int bh) { return 12 + bh + 10 + 92; }
static int rt_block_kat(int b, int k) { return AL.bl[b].kopf && AL.bl[b].kopf->Kat > 0 ? AL.bl[b].kopf->Kat : k; }
/* öffnet ein Raster: Zeilen von Bilder & Videos mit mehreren Einträgen; alles andere klappt auf der Seite auf (al_klappkopf) */
static bool rt_aufklappbar(int b) { return al_mehr(b) && !al_klappkopf(b); }
static void rt_symbol(int x, int y, int s, int kat, float deck)   /* Symbol des Bereichs statt Bildschnipsel (12:15 "sieht schrecklich aus") */
{
    flaeche d = { false, V1(0x0A1018, .55f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, s, s, 12, &d);
    const bild11 *b = &b11_sym_g[kat_index11(kat)];   /* das große Symbol (132) - das kleine (40) würde unscharf */
    if (b->px && b->w > 0) { int bw = s * 3 / 4, bh = bw * b->h / b->w; if (bh > s * 3 / 4) { bh = s * 3 / 4; bw = bh * b->w / b->h; } bild11_zeichnen(b, x + (s - bw) / 2, y + (s - bh) / 2, bw, bh, 0); }
    if (deck < 1.f) { flaeche g = { false, V1(S_HG, 1.f - deck), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, s, s, 12, &g); }
}
/* was eine Teil-Kachel zeigt: Name, Größe, Folge (Ampel), Bild (art 0 = Kachelbild von bild, 1 = Bereichssymbol, 2 = Aufnahme 16:9),
 * Haken (0/1/2), gesperrt, Jailbreak, aufklappbar; sl: Schloss statt Kästchen, obwohl die Zeile mitgehen kann (Zusatzinhalt - geht nur mit dem Spiel) */
typedef struct { const char *name, *gr, *unter; uint32_t uf; char uc; const eintrag *bild; int art, z; bool gesp, jb, auf, ne, zb, sl; int kl; } rt_td;   /* ne: aufklappbar, aber nichts im Ganzen anhakbar (Konsole .43 26.12.) */
/* kl: Klappstand (al_klapp) - 1 zugeklappter Kopf, 2 aufgeklappter Kopf, 3 eingerückter Teil darunter.
 * zb: NEU 2.0 (Entscheidung 22:43) - Zeile zeigt links das Kachelbild ihres Spiels (Weiteres -> Spielstände/Trophäen: "je Spiel mit Bild") */
static bool rt_weiteres_spiele(int k)   /* geöffnet ist die Weiteres-Kachel Spielstände bzw. Trophäen (Liste über alle Spiele) */
{
    return (k == 2 || k == 3) && rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_WEITERES;
}
static const char *rt_block_groesse(int b); static bool rt_mehr_konten(void); static const char *rt_gross_erst(const char *t);
/* Name einer Zeile aus einem Eintrag: wie der Teil im aufgeklappten Block von 1.9 (app.c al_teil_zeile, browser_befehle.c fd_block_json "n":
 * "Spiel", "ShadowMount-Kachel", "Spieldatei", "Web-Zwischenspeicher", "Zusatzinhalt: ...", "Installationsdatei"). Teile einer Untergruppe (z. B.
 * ein Spiel aus Playden) behalten den Namen davor. Unter Weiteres steht keine Überschrift darüber: dort mit dem Namen des Blocks */
static const char *rt_zeile_name19(int b, int k)
{
    const kblock *q = al_zgueltig(b) ? al_qbl[b] : NULL; int j = al_zgueltig(b) ? al_qj[b] : -1;
    if (!q || j < 0 || j >= q->teile.n) return NULL;
    const eintrag *e = q->teile.e[j]; const char *kk = e == q->kopf ? kopf_kurz(e, q->name) : NULL;
    if (kk) return kk;
    const char *z = ohne_ort_vorne(kern_zeile_anzeige(fa, e)), *r = nach_name(z, q->name);
    const char *nm = ohne_jb_start(ohne_kopf_jb(q->kopf, r ? r : z), k);
    if (al_klapp(b) != 3 && rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_WEITERES && q->name && q->name[0] && (q->teile.n > 1 || r) && strncmp(nm, q->name, strlen(q->name))) return VERB(fa, q->name, " – ", nm);
    return r ? rt_gross_erst(nm) : nm;   /* eigene Namen ("pshare – Einstellungen") bleiben, wie sie sind */
}
/* NEU 2.0: erster Buchstabe groß - Bereichsnamen sind in manchen Sprachen klein geschrieben („zapisane dane“), als Zeilenname groß */
static const char *rt_gross_erst(const char *t)
{
    if (!t || !t[0]) return t;
    const char *q = t; uint32_t c = (uint32_t)cp_naechstes(&q), g = gross_cp(c); if (g == c) return t;
    char o[8]; int j = 0;
    if (g < 0x80) o[j++] = (char)g; else if (g < 0x800) { o[j++] = (char)(0xC0 | (g >> 6)); o[j++] = (char)(0x80 | (g & 0x3F)); }
    else { o[j++] = (char)(0xE0 | (g >> 12)); o[j++] = (char)(0x80 | ((g >> 6) & 0x3F)); o[j++] = (char)(0x80 | (g & 0x3F)); }
    o[j] = 0;
    /* dauerhaft gemerkt (nicht im Bild-Speicher fa): das Ergebnis darf in Listen stehen, die länger leben als ein Bild */
    /* Prüfung 748 P2-2: nach dem TEXT gemerkt (nicht nach der Adresse - Bildspeicher wird jedes Bild neu vergeben) */
    static struct { char ein[96]; char aus[96]; } merk[96]; static int mn = 0;
    for (int m = 0; m < mn; m++) if (!strcmp(merk[m].ein, t)) return merk[m].aus;
    if (strlen(t) >= sizeof merk[0].ein || strlen(o) + strlen(q) >= sizeof merk[0].aus) return VERB(fa, o, q);
    if (mn >= 96) mn = 0;   /* voll: von vorn überschreiben - nur Texte des Hauptfadens, alte Zeiger zeigen dann auf einen anderen, aber gültigen Text */
    snprintf(merk[mn].ein, sizeof merk[0].ein, "%s", t); snprintf(merk[mn].aus, sizeof merk[0].aus, "%s%s", o, q); return merk[mn++].aus;
}
/* Haken einer Zeile: wie al_zustand, aber was gesperrt ist und trotzdem mitgeht (Zusatzinhalte/Updates mit dem Spiel), zählt mit */
static int rt_zustand(int b)
{
    int w = 0, m = 0;
    for (int i = 0; i < AL.bl[b].teile.n; i++) { eintrag *f = AL.bl[b].teile.e[i]; if (rt_bleibt(f)) continue; m++; if (f->Wahl) w++; }
    return w == 0 ? 0 : w == m ? 2 : 1;
}
static const char *rt_konto_von(const eintrag *f);
/* Spielstände (Vorlage): Zeilenname "Konto 1 (Name)" - nur, wenn alle Einträge der Zeile genau einem Konto gehören, sonst NULL */
static const char *rt_konto_zeile(const kblock *bl)
{
    const char *nm = NULL; int nr = 0;
    for (int i = 0; i < bl->teile.n; i++) {
        const eintrag *f = bl->teile.e[i]; const char *k = rt_konto_von(f);
        if (!k || (nm && strcmp(nm, k))) return NULL;
        nm = k; if (f->KontoNr > 0) nr = f->KontoNr;
    }
    if (!nm) return NULL;
    if (!nr && !rt_mehr_konten()) nr = 1;
    const char *kv = T("Konto ", "account ");
    if (!nr || !strncmp(nm, kv, strlen(kv))) return rt_gross_erst(nm);   /* ohne Namen steht schon "Konto n" da */
    return VERB(fa, a_fmt(fa, T("Konto %d", "Account %d"), nr), " (", nm, ")");
}
/* heißen alle Spiel-/App-Zeilen der Kachel gleich (z. B. intern und M.2)? Dann genügt "Spiel"/"App" - sonst jede mit ihrem Namen */
static bool rt_ein_programm(void)
{
    const char *n = NULL;
    for (int b = 0; b < AL.n; b++) { if (al_zeilenart(b) != ZA_SPIEL || al_klapp(b) == 3) continue; const char *m = AL.bl[b].name; if (!n) n = m; else if (!m || strcmp(n, m)) return false; }
    return true;
}
/* E-2712-22: "Bilder (12)" sagt nur unter seiner Überschrift, wessen Aufnahmen es sind - in Kopfzeile, Raster und Info-Karte steht sie davor */
static const char *rt_aufn_ueber(int za) { return za == ZA_AUFN_EIGEN ? T("Eigene Aufnahmen", "Own captures") : za == ZA_AUFN_TROPH ? T("Trophäen-Aufnahmen", "Trophy captures") : NULL; }
static bool rt_mit_ueberschriften(void) { return !(rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_WEITERES); }   /* unter Weiteres stehen keine - dort trägt die Zeile den ganzen Namen (Prüfung 761 P3-2) */
static const char *rt_aufn_voll(int b, const char *name) { const char *u = rt_mit_ueberschriften() ? rt_aufn_ueber(al_zeilenart(b)) : NULL; return u && name ? VERB(fa, u, " › ", name) : name; }
static int rt_ohne_reste(const kblock *bl) { int n = 0; for (int i = 0; i < bl->teile.n; i++) if (!((eintrag *)bl->teile.e[i])->AufnRest) n++; return n; }   /* wie "Eigene Aufnahmen (n)" */
/* E-2912-05 (da_Chris86 29.12.2026 18:23, .44 Gran Turismo 7: "werden PS4 und PS5 Bilder nicht eindeutig getrennt" - zweimal "Bilder (n)" mit demselben
 * Konto untereinander): stehen Aufnahmen mehrerer Fassungen in einer Kachel, nennt die Zeile ihre; zwei Fassungen für dieselbe Konsole mit Spielnummer */
static const char *rt_fassung(const char *id)
{
    if (!id || rt_offen < 0 || rt_offen >= RT.n || RT.t[rt_offen].reiter == REITER_WEITERES) return NULL;
    #define FASSUNG(x) (!strncmp((x), "CUSA", 4) ? "PS4" : !strncmp((x), "PPSA", 4) ? "PS5" : NULL)
    const ktitel *t = &RT.t[rt_offen]; const char *art = FASSUNG(id); if (!art) return NULL;
    bool andere = false, gleiche = false;
    for (int i = -1; i < t->bloecke.n; i++) {
        const kblock *q = i < 0 ? NULL : t->bloecke.e[i]; const char *x = i < 0 ? t->id : q->kopf ? q->kopf->AufnSpiel : NULL, *xa = x ? FASSUNG(x) : NULL;
        if (!xa || !strcmp(x, id)) continue;
        andere = true; if (!strcmp(xa, art)) gleiche = true;
    }
    #undef FASSUNG
    if (!andere) return NULL;
    const char *f = a_fmt(fa, T("%s-Fassung", "%s version"), art);
    return gleiche ? VERB(fa, f, " (", id, ")") : f;
}
/* E-2912-08: wem ein Teil der Sicherung gehört - Name und Nummer nur am Bildschirm, nie im Protokoll */
static const char *sp_datum(long long t, bool uhr); static void sp_oeffnen(int tab);
static bool rt_sich_eigen(int b)   /* Zeile der Sicherung dieser PS5? */
{
    if (b < 0 || b >= AL.n) return false;
    for (int i = 0; i < AL.bl[b].teile.n; i++) { const eintrag *e = AL.bl[b].teile.e[i]; if (e != &RESTE_ZEILE && e->Sich && e->Sich->eigene) return true; }
    return false;
}
static const char *rt_sich_name(const sich_teil *s)
{
    if (s->art == SICH_GANZ) return T("Ganze Sicherung", "Whole backup");
    if (s->art == SICH_APPS) return T("Apps (für alle Konten)", "Apps (for all accounts)");
    if (s->art == SICH_AUFN) return T("Bilder und Videos, Konto unbekannt", "Pictures and videos, account unknown");
    return s->name && s->name[0] ? s->name : a_fmt(fa, T("Unbekanntes Konto (%s)", "Unknown account (%s)"), s->konto);
}
static const char *rt_sich_unter(const sich_teil *s)
{
    const char *u = !s->n ? "" : s->n == 1 ? T("1 Eintrag", "1 entry") : a_fmt(fa, T("%d Einträge", "%d entries"), s->n);
    if (s->zeit) u = VERB(fa, u, u[0] ? " · " : "", a_fmt(fa, T("gesichert am %s", "backed up on %s"), sp_datum(s->zeit, false)));
    if (s->eigene) return VERB(fa, u, u[0] ? " · " : "", T("✕ zurückholen", "✕ to restore"));
    if (s->art == SICH_KONTO && !s->name) return VERB(fa, u, u[0] ? " · " : "", T("Name fehlt in dieser älteren Sicherung", "name missing in this older backup"));
    return u;
}
static const char *rt_sich_kopf_unter(const sich_teil *s)   /* wo sie liegt, steht rechts im Schild ("USB", "M.2") */
{
    size_t l = strlen(s->ordner); const char *w = T("wird nie mitgelöscht", "never deleted along with anything");
    if (s->eigene) return VERB(fa, w, " · ", T("✕ zurückholen", "✕ to restore"));
    const char *g = s->geraet ? s->geraet : "";
    if (strncmp(g, "PS5", 3)) g = VERB(fa, a_fmt(fa, "PS5 …%s", l > 4 ? s->ordner + l - 4 : s->ordner), g[0] ? " · " : "", g);   /* Modell nicht bekannt (781 P3-7) */
    return VERB(fa, g, " · ", w);
}
static void rt_teil_daten(int b, int t, int k, rt_td *d)
{
    char lid[10];
    memset(d, 0, sizeof *d);
    const kblock *bl = &AL.bl[b]; const char *g = NULL;
    bool reste = bl->kopf == &RESTE_ZEILE, einzeln = t >= 0 || (bl->teile.n == 1 && !reste);
    int za = t < 0 ? al_zeilenart(b) : ZA_NORMAL;
    eintrag *f = t >= 0 ? bl->teile.e[t] : bl->teile.e[0];
    bool gsp = einzeln && ablauf_eintrag_gesperrt(&A, f, &g), mit = gsp && al_geht_mit(f);
    d->gesp = gsp && !mit;   /* NEU 2.0 (Vorlage): gesperrt, geht aber mit (Zusatzinhalt mit dem Spiel ...) - Haken und Größe wie sonst */
    const char *mit_text = mit ? (kern_nur_mit_spiel(K, f) ? (k == 6 || k == 7 ? T("geht nur mit der App", "goes only with the app") : T("geht nur mit dem Spiel", "goes only with the game")) : g) : NULL;
    bool konto_im_namen = false;
    int am; bool ws = !reste && rt_weiteres_spiele(k), kopf = t < 0 && al_klappkopf(b), kind = t < 0 && al_klapp(b) == 3;
    d->kl = t < 0 ? al_klapp(b) : 0;
    if (t >= 0) {
        d->name = reste ? ohne_ort_vorne(kern_zeile_anzeige(fa, f)) : unter_name(bl, t, ohne_jb_start(teil_name(b, f), k));
        if (!reste && f->AufnSpiel && f->KontoNr > 0 && d->name) {   /* F-065 (.44 30.12.2026: langer Kontoname, Name der Aufnahme abgeschnitten): das Konto steht in der zweiten Zeile */
            const char *ko = rt_konten((void *const *)&f, 1, k), *en = ko ? VERB(fa, " – ", ko) : NULL; size_t ln = strlen(d->name), le = en ? strlen(en) : 0;
            if (le && ln > le && !strcmp(d->name + ln - le, en)) d->name = a_kopie_n(fa, d->name, ln - le);
        }
        d->unter = d->gesp && g && g[0] ? gesperrt_text(g) : mit_text ? mit_text : schild_text(f, k);
        am = kern_ampel(f);
        /* Bild-Helfer 26.12.2026: Teile von Spiel/App (Installationsdatei, Update-Datei ...) mit dem Bild des Spiels statt des Bereichssymbols */
        if ((k == 1 || k == 6) && !reste) { const char *bk = bild_kennung(f); d->bild = bk && bk[0] ? f : block_bild(bl); d->art = d->bild ? 0 : 1; }
        else { d->bild = f; d->art = k == 4 && f->AufnBild ? 2 : k == 4 ? 0 : 1; }
        if (!reste && !d->gesp) { const char *w = al_warnung_e(f); if (w) d->unter = w; }   /* NEU 2.0: Warnung auch am Teil eines geöffneten Teils */
    } else {
        const char *was = NULL, *zusatz = NULL;
        const char *n19 = einzeln && !ws ? rt_zeile_name19(b, k) : NULL;
        if (n19) {
            d->name = bl->sammel ? kern_name(fa, f) : n19;   /* E-2712-18: wo sie liegt, sagt schon die Kachel */
            if (kind) { int v = al_vater(b); const char *r2 = al_zeilenart(v) == ZA_GRUPPE ? nach_name(n19, AL.bl[v].name) : NULL; if (r2) d->name = rt_gross_erst(r2); }   /* wie 1.9 unter_name: "3DMark – Spieldateien" -> "Spieldateien" */
            if (al_zeilengr(b) == GR_DATEIEN && f->PfadeBasis.n == 1) { const char *bn = strrchr(f->PfadeBasis.e[0], '/'); if (bn && bn[1]) zusatz = bn + 1; }   /* welche Datei - mehrere heißen gleich */
        }
        else if (kopf && za == ZA_ALLE && bl->sammel) d->name = bl->name;
        else if (kopf && za == ZA_ALLE) d->name = VERB(fa, T("Installationsdateien", "Install files"), a_fmt(fa, " (%d)", bl->teile.n));
        else if (kopf && za == ZA_DLC) d->name = a_fmt(fa, T("Zusatzinhalte (%d)", "Add-ons (%d)"), bl->teile.n);
        else if (kopf && za == ZA_SPIEL && rt_ein_programm()) d->name = k == 1 ? T("Spiel", "Game") : T("App", "App");
        else if (einzeln) zeile_teilen(f, k, &d->name, &was); else d->name = bl->name ? bl->name : "";
        if (ws && einzeln && was && was[0]) {
            zusatz = was;   /* das Konto am Ende (" – Konto 2") fällt weg - es steht dahinter in der Unterzeile (rt_konten), wie in der Titel-Kachel */
            const char *p = strstr(was, " – "), *letzt = NULL; while (p) { letzt = p; p = strstr(p + 1, " – "); }
            if (f->KontoNr > 0 && letzt) zusatz = a_kopie_n(fa, was, (size_t)(letzt - was));
            if (kind && zusatz[0] && d->name && bl->name && !strcmp(d->name, bl->name)) { d->name = rt_gross_erst(zusatz); zusatz = NULL; }   /* eingerückt unter seinem Spiel: gleich, was es ist */
        }   /* 22:43: Name = Spiel, der Zusatz ("Trophäen-Liste", "Spielstände – Konto 2") in die Unterzeile */
        if (ws && k == 3 && einzeln && !reste && f->Art == ART_TR_LISTE_REST && !f->SperrGrund && !f->TrFortschritt) zusatz = T("Trophäen-Liste ohne Fortschritt", "Trophy list without progress");   /* E-3012-04 */
        if (zusatz && d->name && !strcmp(zusatz, d->name)) zusatz = NULL;   /* 30.12.2026: die Datei heißt schon wie die Zeile ("Nurpaket_1.0.pkg") */
        if (zusatz && einzeln && f->KontoNr > 0 && k != 5) { const char *ko = rt_konten((void *const *)&f, 1, k); if (ko && !strcmp(ko, zusatz)) zusatz = NULL; }   /* F-050: "Trophäen-Gesamtzähler – Konto 1" - das Konto stand zweimal da */
        if (ws && kopf && k == 3 && !reste) {   /* F-050: mehrere Listen zusammengefasst - auch hier steht da, ob Liste oder Fortschritt */
            bool gl = true; for (int i = 1; i < bl->teile.n; i++) if (((const eintrag *)bl->teile.e[i])->Art != f->Art) gl = false;
            const char *w3 = !gl ? NULL : f->Art == ART_TR_LISTE ? T(" – Trophäen-Liste", " – trophy list") : f->Art == ART_TR_FORTSCHRITT ? T(" – dein Trophäen-Fortschritt", " – your trophy progress") : NULL;
            if (w3) zusatz = VERB(fa, w3 + strlen(" – "), " · ", a_fmt(fa, "%d", bl->teile.n), EINTRAEGE(bl->teile.n));
        }
        if (f->NurKachel && f->Art == ART_SPIEL && !reste && (k == 1 || k == 6)) zusatz = T("keine Spieldatei im Ordner", "no game file in the folder");   /* F-071 */
        {   /* F-068: "Kachel ohne Dateien: Share Factory Studio (PPSA01280) – Sonys Kachel, nicht heruntergeladen" - wie sie heißt, sagt schon die Kachel */
            const char *oh = T("Kachel ohne Dateien: ", "Tile without files: ");
            if (einzeln && !reste && d->name && (k == 1 || k == 6) && !strncmp(d->name, oh, strlen(oh))) {
                size_t l0 = strlen(oh); while (l0 && (oh[l0 - 1] == ' ' || oh[l0 - 1] == ':')) l0--;
                const char *p = strstr(d->name, ") – ");   /* hinter der Kennung */
                if (p) zusatz = p + strlen(") – ");
                d->name = a_kopie_n(fa, oh, l0);
            }
        }
        {   /* F-068: "ps4mount – Daten einer nicht mehr installierten App: CUSA09172 (L.A. Noire, nicht mehr auf der Konsole)" war abgeschnitten */
            const char *pm = T("ps4mount – Daten einer nicht mehr installierten App: ", "ps4mount – data of an app that is no longer installed: ");
            if (einzeln && !reste && d->name && !strncmp(d->name, pm, strlen(pm))) {
                const char *r = d->name + strlen(pm), *kl = strstr(r, " ("), *km = NULL, *q = kl; while (q && (q = strstr(q, ", ")) != NULL) { km = q; q += 2; }
                const char *nm = T(", nicht mehr auf der Konsole", ", no longer on the console"); nm += !strncmp(nm, "، ", strlen("، ")) ? strlen("، ") : strspn(nm, ", ");
                d->name = kl && km ? VERB(fa, "ps4mount – ", a_kopie_n(fa, kl + 2, (size_t)(km - kl - 2)), " (", a_kopie_n(fa, r, (size_t)(kl - r)), ")") : VERB(fa, "ps4mount – ", r);
                zusatz = nm;
            }
        }
        if (za == ZA_AUFN_EIGEN || za == ZA_AUFN_TROPH) {
            d->name = a_fmt(fa, f->AufnVideo ? T("Videos (%d)", "Videos (%d)") : T("Bilder (%d)", "Photos (%d)"), bl->teile.n);   /* wessen: Überschrift (rt_ueber) bzw. rt_aufn_voll */
            if (!rt_mit_ueberschriften()) d->name = VERB(fa, rt_aufn_ueber(za), " › ", d->name);
        }
        else if (za == ZA_NORMAL && !reste && einzeln && f->Art == ART_AUFNAHMEN && !f->AufnSpiel && f->TextBasis && strstr(f->TextBasis, ": ")) {   /* Prüfung 761 P2-1: Sammeleintrag - sagen, was alles darin ist */
            const char *s = f->TextBasis, *p; while ((p = strstr(s, ": ")) != NULL) s = p + 2;
            d->name = VERB(fa, rt_gross_erst(kern_kat_name(k)), ": ", s);
        }
        else if (za == ZA_NORMAL && !reste && einzeln && f->AufnRest && f->AufnDetail && !strncmp(f->AufnDetail, " – ", strlen(" – "))) d->name = f->AufnDetail + strlen(" – ");   /* E-2712-22: eigene Zeile "Reste ohne Aufnahme (n Dateien)" - sonst hieße sie bloß "Bilder & Videos" */
        else if (za == ZA_NORMAL && (k == 2 || k == 3 || k == 4) && !reste && rt_offen >= 0 && rt_offen < RT.n && d->name && RT.t[rt_offen].name) {
            const char *tn = RT.t[rt_offen].name, *av = T("Aufnahmen von ", "Captures of ");   /* nur wenn der Teil bloß wie das Spiel heißt */
            /* NEU 2.0 (Spez 26.12.2026): eine Zeile aus einem Eintrag heißt wie ihr Zusatz ("Trophäen-Liste", "Trophäen-Fortschritt") - sonst
             * stünden zwei Zeilen "Trophäen" untereinander; das Konto dahinter fällt weg, es steht in der Unterzeile */
            if (einzeln && was && was[0] && !strcmp(d->name, tn)) {
                const char *s = was, *p = strstr(s, " – "), *letzt = NULL;
                while (p) { letzt = p; p = strstr(p + 1, " – "); }
                d->name = f->KontoNr > 0 && letzt ? a_kopie_n(fa, s, (size_t)(letzt - s)) : s;
            } else if (!strcmp(d->name, tn) || (!strncmp(d->name, av, strlen(av)) && !strncmp(d->name + strlen(av), tn, strlen(tn)))) d->name = rt_gross_erst(kern_kat_name(k));
        }
        if (k == 5 && !reste && einzeln) {   /* E-2912-07 */
            const char *sa = rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_WEITERES ? rt_rest_art(f) : NULL, *sid = sa ? kern_rest_spiel(K, fa, f) : NULL;
            bool im_rest = false;   /* E-3012-04: eingerückt unter seinem Spiel (nicht unter "Leere Spielordner") */
            if (kind && sid) { const kblock *vb = &AL.bl[al_vater(b)]; for (int i = 0; i < vb->teile.n; i++) if (!kern_leerer_spielordner(fa, vb->teile.e[i], lid)) im_rest = true; }
            const char *lo = im_rest ? NULL : kern_leerer_spielordner(fa, f, lid); bool im_spiel = rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_SPIELE;
            if (lo) {
                const char *fs = im_spiel ? rt_fassung(lid) : NULL;
                if (im_spiel && !fs && (!strncmp(lid, "CUSA", 4) || !strncmp(lid, "PPSA", 4))) fs = a_fmt(fa, T("%s-Fassung", "%s version"), lid[0] == 'C' ? "PS4" : "PS5");   /* hier immer dabei (da_Chris86 29.12.2026 19:27) */
                d->name = im_spiel ? VERB(fa, T("Leerer Spielordner", "Empty game folder"), fs ? " · " : "", fs ? fs : "") : kind ? lo : VERB(fa, T("Leerer Spielordner: ", "Empty game folder: "), lo);
                if (!kind) zusatz = T("von Sony beim Deinstallieren stehen gelassen", "left behind by Sony when uninstalling");
            } else if (im_rest) {
                d->name = rt_gross_erst(sa);
                const kblock *vb = &AL.bl[al_vater(b)]; int gl = 0; for (int i = 0; i < vb->teile.n; i++) { const char *s2 = rt_rest_art(vb->teile.e[i]); if (s2 && !strcmp(s2, sa)) gl++; }
                if (gl > 1 && f->PfadeBasis.n) {   /* Prüfung 788 P3-2: zwei Lizenzen (Spiel und Zusatzinhalt) hießen gleich - dann mit ihrem Dateinamen */
                    const char *p0 = f->PfadeBasis.e[0], *bn = strrchr(p0, '/'); bn = bn ? bn + 1 : p0; size_t l0 = strlen(bn); if (l0 > 4 && (!strcmp(bn + l0 - 4, ".rif") || !strcmp(bn + l0 - 4, ".idx"))) l0 -= 4;
                    zusatz = VERB(fa, strstr(p0, "/external/") ? "external/" : "", a_kopie_n(fa, bn, l0));
                }
            }
            else if (sid) { const char *nm = kern_rest_spiel_name(K, fa, sid); d->name = nm ? VERB(fa, nm, " (", sid, ")") : VERB(fa, sid, " (", T("Spiel/App unbekannt", "game/app unknown"), ")"); zusatz = rt_gross_erst(sa); }
            else if (im_spiel && f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], "_for_cloud/")) {   /* F-072 (.44 30.12.2026, FIFA 22): die Zeile hieß wie das Konto - es steht jetzt darunter */
                d->name = T("Notiz zum Cloud-Abgleich", "Cloud sync note"); if (f->KontoNr > 0 && was && was[0]) zusatz = was;
            }
            else if (im_spiel && was && was[0]) d->name = rt_gross_erst(was);   /* im Spiel reicht die Art ("Zusatzinhalt-Infos") */
        }
        if (k == 4 && !reste && f->AufnSpiel) { const char *fs = rt_fassung(f->AufnSpiel); if (fs) d->name = VERB(fa, d->name, " · ", fs); }
        if (k == 2 && !reste && za == ZA_NORMAL && !ws) { const char *kz = rt_konto_zeile(bl); if (kz) { d->name = kz; konto_im_namen = true; } }   /* Vorlage: je Konto eine Zeile */
        if (kopf && k == 5 && !reste && !f->Sich) { const char *sid = kern_rest_spiel(K, fa, bl->teile.e[0]); if (sid && bl->name && strstr(bl->name, sid)) zusatz = a_fmt(fa, T("Reste (%d)", "Leftovers (%d)"), bl->teile.n); }   /* E-3012-04 */
        pliste gen = {0}; gen.e = a_hole(fa, sizeof(void *) * (size_t)(bl->teile.n + 1));
        for (int i = 0; i < bl->teile.n; i++) { eintrag *e = bl->teile.e[i]; const char *g2; if (((ablauf_eintrag_gesperrt(&A, e, &g2) && !al_geht_mit(e)) || (nur_einzeln_teil(b, e) && za != ZA_ALLE)) && !e->Wahl) continue; gen.e[gen.n++] = e; }   /* Prüfung 748 P3-8: einzeln Angehaktes zählt mit */
        const pliste *gp = gen.n > 0 && !reste ? &gen : &bl->teile;
        pliste ohne_mit = {0}; ohne_mit.e = a_hole(fa, sizeof(void *) * (size_t)(gp->n + 1));   /* F-070 (.24 30.12.2026, GTA III: am Kopf "Spiel" stand "nur mit dem Spiel"): was nur mitgeht, bestimmt weder Satz noch Farbe */
        for (int i = 0; i < gp->n; i++) { eintrag *e = gp->e[i]; const char *g2; if (!(ablauf_eintrag_gesperrt(&A, e, &g2) && al_geht_mit(e))) ohne_mit.e[ohne_mit.n++] = e; }
        if (ohne_mit.n > 0 && !reste) gp = &ohne_mit;
        /* E-3012-04 (.24 30.12.2026: "Konto 1 + für alle Konten · nichts geht verloren" in Rot): der Satz kommt vom heikelsten Teil - von dem, der auch die Farbe gibt */
        const eintrag *fo = einzeln ? f : bl->kopf;
        if (!einzeln && !reste) { bool drin = false; for (int i = 0; i < gp->n; i++) if (gp->e[i] == (void *)fo) drin = true; if (!drin && gp->n > 0) fo = gp->e[0]; for (int i = 0; i < gp->n; i++) if (kern_ampel(gp->e[i]) > kern_ampel(fo)) fo = gp->e[i]; }
        const char *folge = reste ? T("nichts geht verloren", "nothing is lost") : schild_text(fo, k);
        if (za == ZA_AUFN_TROPH) folge = f->AufnVideo ? T("die Trophäe bleibt, nur das Video geht", "the trophy stays, only the video goes") : T("die Trophäe bleibt, nur das Bild geht", "the trophy stays, only the picture goes");
        if (kopf && za == ZA_DLC) { bool alle_mit = true; for (int i = 0; i < bl->teile.n; i++) if (!kern_nur_mit_spiel(K, bl->teile.e[i])) alle_mit = false; if (alle_mit) folge = k == 6 ? T("geht nur mit der App", "goes only with the app") : T("gehen nur mit dem Spiel", "go only with the game"); }
        d->unter = d->gesp && g && g[0] ? gesperrt_text(g) : mit_text ? mit_text : folge;
        d->sl = mit && !f->Wahl;
        if (kopf) { d->sl = true; for (int i = 0; i < bl->teile.n; i++) { eintrag *e = bl->teile.e[i]; const char *g2; if (e->Wahl || !ablauf_eintrag_gesperrt(&A, e, &g2) || !al_geht_mit(e)) d->sl = false; } }   /* Zusatzinhalt/Update: Schloss, bis das Spiel angehakt ist - dann der Haken (geht mit) */
        if (zusatz && (!d->gesp || ws)) d->unter = d->unter && d->unter[0] ? VERB(fa, zusatz, " · ", d->unter) : zusatz;
        uint32_t c = rt_ampel_farbe(gp); am = c == N_ROT ? AMPEL_ROT : c == S_GOLD ? AMPEL_GELB : AMPEL_GRUEN;
        d->bild = (k == 1 || k == 6) && !reste ? block_bild(bl) : NULL; d->art = (k == 1 || k == 6) ? 0 : 1;
        if (ws) { d->bild = block_bild(bl); d->art = 0; d->zb = !kind || (k == 3 && f->ListeNr > 0); }   /* 22:43: je Spiel eine Zeile mit dem Bild des Spiels */
        if (!reste && bl->teile.n > 1) {   /* NEU 2.0 (Runde 2): alles im Teil gesperrt (und nichts geht mit) - die Zeile sagt warum */
            const char *gg = NULL; bool alle = true;
            for (int i = 0; i < bl->teile.n && alle; i++) { eintrag *e = bl->teile.e[i]; const char *g2; if (!ablauf_eintrag_gesperrt(&A, e, &g2) || al_geht_mit(e)) alle = false; else if (!gg) gg = g2; }
            if (alle) { d->gesp = true; d->unter = gg && gg[0] ? gesperrt_text(gg) : T("Gesperrt", "Locked"); if (zusatz && ws) d->unter = VERB(fa, zusatz, " · ", d->unter); }
        }
        d->auf = rt_aufklappbar(b);
        if (za == ZA_AUFN_EIGEN && d->auf && !d->gesp) d->unter = T("✕ aufklappen – jede einzeln mit Vorschaubild", "✕ to open – each one with its preview");
        /* Prüfung 748 P3-8: "1 Teil davon ist danach endgültig weg."; NEU 2.0 (wie 1.9 al_kopf_zeile): auch bei einer Zeile aus EINEM Eintrag
         * ("Danach endgültig weg – …" bzw. B12 "Gesichert am … – mit „Backup“ zurückholbar.") */
        if (!reste && !d->gesp) { const char *w = al_warnung(b); if (w) d->unter = zusatz ? VERB(fa, zusatz, " · ", w) : w; }   /* 27.12.2026: Dateiname/Art bleiben auch angehakt stehen - 17 Zeilen "Installationsdatei" sind sonst nicht zu unterscheiden */
        /* ui_loesch 27.12.2026 (Befund F11, wie 1.9 app.c al_kopf_zeile "%d Teile · ohne Kachel"): Programm ohne Kachel mit mehreren Teilen */
        if (!reste && !d->gesp && bl->ohne_kachel && bl->teile.n > 1) {
            const char *ok = a_fmt(fa, T("%d Teile · ohne Kachel", "%d parts · no tile"), bl->teile.n);
            d->unter = d->unter && d->unter[0] ? VERB(fa, ok, " · ", d->unter) : ok;
        }
    }
    if (einzeln && !reste && f->Sich) { const char *wer = rt_sich_name(f->Sich); d->name = kind ? wer : VERB(fa, rt_sich_kopf(fa, f->Sich, 0), " · ", wer); d->unter = rt_sich_unter(f->Sich); }   /* E-2912-08/-09 */
    else if (kopf && !reste && bl->teile.n && ((const eintrag *)bl->teile.e[0])->Sich) d->unter = rt_sich_kopf_unter(((const eintrag *)bl->teile.e[0])->Sich);
    d->uf = d->gesp ? S_GRAU : am == AMPEL_ROT ? N_ROT : am == AMPEL_GELB ? S_GOLD : S_GRUEN;
    d->uc = d->gesp ? 'd' : am == AMPEL_ROT ? 'r' : am == AMPEL_GELB ? 'y' : 'g';
    d->z = einzeln ? (f->Wahl ? 2 : 0) : rt_zustand(b);
    d->jb = k == 7 || (einzeln && f->Jailbreak);
    if (!einzeln && (d->auf || kopf) && !d->gesp && za != ZA_ALLE) {   /* Konsole .43 26.12.2026: "Eigene Aufnahmen (3)" zeigte ein leeres Kästchen, obwohl ✕ nur öffnet */
        bool fr = false; for (int i = 0; i < bl->teile.n && !fr; i++) if (rt_frei(bl->teile.e[i])) fr = true;
        d->ne = !fr;
    }
    /* E-2912-08 (da_Chris86 20:11: "bei PS5 Cleanup allgemein fehlen die Größen"): auch Gesperrtes zeigt, wie groß es ist - in keiner Summe */
    const char *gg_gesp = !d->gesp ? NULL : einzeln ? h_trim(fa, ablauf_eintrag_groesse(&A, f)) : block_groesse(b);
    d->gr = d->gesp ? gg_gesp && gg_gesp[0] ? gg_gesp : "–" : einzeln ? h_trim(fa, ablauf_eintrag_groesse(&A, f)) : d->auf ? VERB(fa, rt_block_groesse(b), a_fmt(fa, " · %d", rt_ohne_reste(bl))) : rt_block_groesse(b);
    if (t < 0 && (k == 1 || k == 6) && !reste && !d->gesp) d->gr = VERB(fa, d->gr, " · ", einzeln ? ort_lang(anzeige_ort(f)) : al_orte(b));   /* wo das Spiel liegt */
    if (!reste) {   /* NEU 2.0 (Spez, 13:55/13:56): wem es gehört (auch gesperrt); beim Spiel/der App was dazugehört und woher es kommt */
        bool ohne_ko = konto_im_namen || za == ZA_DLC || za == ZA_EINZELN || za == ZA_ALLE;   /* Vorlage: Zusatzinhalte/Dateien gehören zum Spiel, Konto steht im Namen */
        const char *vor = "", *ko = ohne_ko ? NULL : t >= 0 ? rt_konten((void *const *)&f, 1, k) : rt_konten(bl->teile.e, bl->teile.n, k);
        if (!d->gesp && t < 0 && (k == 1 || k == 6) && (za == ZA_SPIEL || za == ZA_NORMAL) && rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter != REITER_WEITERES) {
            const char *hk = bl->kopf && bl->kopf->Art == ART_PROTOKOLL ? NULL : rt_herkunft(&RT.t[rt_offen]);
            vor = rt_teile_kurz(bl);
            if (hk) vor = vor[0] ? VERB(fa, vor, " · ", hk) : hk;
        }
        if (ko) vor = vor[0] ? VERB(fa, vor, " · ", ko) : ko;
        if (vor[0]) d->unter = d->unter && d->unter[0] ? VERB(fa, vor, " · ", d->unter) : vor;
        if (t < 0 && !kopf && bl->sammel && al_zgueltig(b) && al_qj[b] >= 0 && al_qbl[b]->auch && al_qbl[b]->auch[al_qj[b]]) {   /* E-2712-18: es gibt noch eine Kopie */
            const char *au = a_fmt(fa, T("Kopie auch bei: %s", "copy also in: %s"), al_qbl[b]->auch[al_qj[b]]);
            d->unter = d->unter && d->unter[0] ? VERB(fa, d->unter, " · ", au) : au;
        }
    }
    if (t < 0 && d->name && k >= 2 && k <= 4 && !ws) d->name = rt_gross_erst(d->name);   /* 22:43: unter Weiteres heißt die Zeile wie das Spiel - unverändert */   /* Spielstände/Trophäen/Aufnahmen: Zeilenname beginnt groß (in manchen Sprachen ist der Bereichsname klein) */
    if (!d->name) d->name = "";
    /* F-074 (da_Chris86 30.12.2026 18:16 "immer haben wir das Problem mit den abgeschnittenen Texten"): passt der Name auch in der kleinsten Schrift nicht in die
     * Zeile, wandert sein letzter Zusatz nach unten - "Spieldatei ohne Kachel: X (…)" / "doppelt: auch installiert auf der internen SSD" */
    for (int v = 0; v < 2 && textbreite(1, 18, d->name) > 880; v++) {
        const char *tr = NULL, *q = d->name; size_t tl = 0;
        while ((q = strstr(q, " – ")) != NULL) { tr = q; tl = strlen(" – "); q += tl; }
        if (!tr) { q = d->name; while ((q = strstr(q, ": ")) != NULL) { tr = q; tl = 2; q += 2; } }
        if (!tr || tr < d->name + 12 || !tr[tl]) break;
        const char *rest = tr + tl; d->unter = d->unter && d->unter[0] ? VERB(fa, rest, " · ", d->unter) : rest; d->name = a_kopie_n(fa, d->name, (size_t)(tr - d->name));
    }
}
static void rt_teil_kachel(int x, int y, int w, int h, int b, int t, int k, bool fok, int bh)
{
    rt_td d; rt_teil_daten(b, t, k, &d);
    int s = bh, bx = x + (w - bh) / 2;   /* quadratisches Bild mittig, ganz */
    if (fok) { leuchten(x, y, w, h, 16, 18, S_TUERKIS, .45f); rund(x, y, w, h, 16, S_TUERKIS); flaeche fl = { false, V1(0x163052, .96f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 4, y + 4, w - 8, h - 8, 13, &fl); }
    else { flaeche fl = { true, V1(0x19232E, .85f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 16, &fl); }
    float deck = d.gesp ? .55f : 1.f;
    SDL_Surface *ab = d.art == 2 ? aufn_bild_breit(d.bild, w - 24) : NULL;   /* Aufnahmen: Sonys Vorschaubild im ganzen 16:9 */
    if (ab) surf_rund(ab, x + 12, y + 12, w - 24, bh, 12);
    else if (d.art == 1) rt_symbol(bx, y + 12, s, k, deck);
    else bild_kachel11(bx, y + 12, s, 12, d.bild, k, d.name, deck);
    haken42(x + w - 12 - 42, y + 12, d.z, d.gesp, d.jb);
    int ty = y + 12 + bh + 10;
    text_passend(x + 12, ty + 20, 1, 22, 16, d.gesp ? S_GRAU : S_TEXT_W, d.name, w - 24);
    text_passend(x + 12, ty + 48, 2, 20, 16, S_TUERKIS, d.gr, w - 24);
    if (d.unter && d.unter[0]) text_passend(x + 12, ty + 76, 0, 18, 14, d.uf, d.unter, w - 24);
}
static const char *rt_seite_text; static char rt_seite_buf[96];   /* "Seite x von y" wie zuletzt gezeichnet - auch für TV-App und Browser (fern_tv.h rts) */
static void rt_teile_mitte(int lx, int y0, int lw, int ph, int k)
{
    rt_seite_text = NULL;
    rt_teil_pruefen();
    int ox = lx + 24, ow = lw - 48 - 14, oy = y0 + 60, oh = y0 + ph - 12 - oy, gap = 16;
    int tw = (ow - (RT_TSP - 1) * gap) / RT_TSP, n = rt_teil_n(), fo = rt_teil_fokus();
    bool breit = rt_block >= 0 && rt_block_kat(rt_block, k) == 4;   /* Raster der Aufnahmen: Bilder 16:9 */
    int bh = breit ? (tw - 24) * 9 / 16 : (RT_BILD < tw - 24 ? RT_BILD : tw - 24), th = rt_teil_hoehe(bh);
    if (n == 0) { text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here.")); return; }
    int zeilen = (n + RT_TSP - 1) / RT_TSP, gesamt = zeilen * (th + gap) - gap, fy = (fo / RT_TSP) * (th + gap);
    if (fy < al_py) al_py = fy;
    if (fy + th > al_py + oh) al_py = fy + th - oh;
    if (al_py > gesamt - oh) al_py = gesamt - oh;
    if (al_py < 0) al_py = 0;
    al_py = (al_py + (th + gap) / 2) / (th + gap) * (th + gap); if (fy < al_py) al_py = fy; if (fy + th > al_py + oh) al_py -= th + gap;   /* ganze Zeilen */
    if (al_py < 0) al_py = 0;
    for (int i = 0; i < n; i++) {
        int x = ox + (i % RT_TSP) * (tw + gap), y = oy + (i / RT_TSP) * (th + gap) - al_py;
        if (y < oy - 6 || y + th > oy + oh + 6) continue;   /* nur ganz sichtbare Kacheln */
        int b = rt_block >= 0 ? rt_block : i, t = rt_block >= 0 ? i : -1;
        int kb = rt_block_kat(b, k);
        rt_teil_kachel(x, y, tw, th, b, t, kb, i == fo, bh);
    }
    if (gesamt > oh) {
        int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, tb = sh0 * oh / gesamt; if (tb < 40) tb = 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
        rund(sx, sy0 + (sh0 - tb) * (al_py < gesamt - oh ? al_py : gesamt - oh) / (gesamt - oh > 0 ? gesamt - oh : 1), 6, tb, 3, S_GRAU2);
    }
    if (zeilen > 1) {   /* oben rechts: Seite */
        int proseite = oh / (th + gap); if (proseite < 1) proseite = 1;
        int seiten = (zeilen + proseite - 1) / proseite, s = (al_py / (th + gap) + proseite - 1) / proseite + 1; if (s > seiten) s = seiten;   /* Seite der letzten sichtbaren Zeile */
        if (seiten > 1) { snprintf(rt_seite_buf, sizeof rt_seite_buf, T("Seite %d von %d", "page %d of %d"), s, seiten); rt_seite_text = rt_seite_buf; }
        if (seiten > 1) text_rechts(lx + lw - 38, y0 + 40, 0, 24, S_GRAU, a_fmt(fa, T("Seite %d von %d", "page %d of %d"), s, seiten));
    }
}

/* ==== NEU 2.0 (Spez "Liste in der geöffneten Kachel", da_Chris86 26.12.2026 13:49, Entwurf Spiel.png/Aufnahmen.png): geöffnete Kachel =
 * LINKS Info-Karte (breites Startbildschirm-Bild, Name, Größe, Herkunft, Kennung, darunter was zur markierten Zeile gehört, unten der
 * Statuskasten), RECHTS die Teile als Zeilen mit kleiner Kachel, gruppiert nach Bereich; unter "Aufnahmen" ein Bilderstreifen. Ein
 * geöffneter Teil ist bei Bilder & Videos ein Raster (5 Spalten 16:9), sonst dieselbe Zeilenliste. Gewählt wird wie bisher (rt_teile_taste:
 * eintrag_umschalten, al_block_setzen, rt_alles - die Regeln stehen im Kern). Nur die Darstellung ist neu. */

/* breites Bild eines Titels (pic0, "PIC_<Kennung>" in kachelbild_laden_innen) ganz in w x h auf dunklem Grund; ohne pic0 das quadratische
 * Kachelbild mittig, ohne Eintrag das Bereichssymbol. Auch für Sichern/Zurückholen (rueckwahl.h). */
#define RT_IB_H 180   /* Höhe des Bilds im Kopf der Info-Karte (E-2712-20: vorher 249; 120 war da_Chris86 zu klein, 27.12.2026 19:27) */
/* Rückgabe: 1 = breites Bild steht da, 2 = es kommt noch, 0 = es gibt keins (Kachelbild bzw. Symbol) */
static int breitbild11(int x, int y, int w, int h, const eintrag *f, int k, const char *name)
{
    flaeche d = { false, V1(0x0D1119, .92f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 18, &d);
    const char *id = f ? bild_kennung(f) : NULL;
#if defined(PS5_APP)
    id = NULL;   /* TV-App: "PIC_..." gibt es über /bild nicht (fern.c kennung_ok) - das breite Bild kommt dort über /hgbild?id= (fd_reiter "pk") */
#endif
    if (id && id[0] && strncmp(id, "AUF", 3) && strlen(id) < 16) {
        char p[24]; snprintf(p, sizeof p, "PIC_%s", id);
        SDL_Surface *b = kk_holen(p, w, h);
        if (b) { surf_rund(b, x, y, w, h, 18); return 1; }
        if (h == RT_IB_H && !kk_bekannt(p, w, h)) return 2;
    }
    bool kopf = h == RT_IB_H;   /* Kopf der Info-Karte: Kachelbild links, Name daneben (rt_ib_text) */
    int s = h - (kopf ? 32 : 40), bx = kopf ? x + 16 : x + (w - s) / 2, by = y + (h - s) / 2;
    if (f) bild_kachel11(bx, by, s, 16, f, k, name, 1.f);
    else rt_symbol(bx, by, s, k, 1.f);
    return 0;
}
/* NEU 2.0 (E-2712-20, da_Chris86 27.12.2026 19:13/19:27): Name, "… zusammen" und Herkunft im Kopf der Info-Karte - auf dem breiten Bild unten bzw. oben
 * links, ohne breites Bild rechts neben dem Kachelbild. Eine Fassung für ELF und TV-App; Browser: rtInfoKarte */
static void rt_ib_text(int x, int y, int w, bool breit, const char *nm, const char *sum, const char *hk)
{
    const int h = RT_IB_H;
    if (breit) {
        flaeche v = { false, V3(180, 0x0A0F18, .10f, .40f, 0x0A0F18, .20f, 0x0A0F18, .95f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, w, h, 18, &v);
        passend tp = einpassen(3, 30, 30, 21, nm, w - 32, 2); tp.lh = tp.gr + 5;
        int ys = y + h - 16;   /* Grundlinie "… zusammen" */
        text_passend(x + 16, ys, 2, 22, 16, S_TUERKIS, sum, w - 32);
        for (int i = 0; i < tp.z.n; i++) text(x + 16, ys - 30 - (tp.z.n - 1 - i) * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
        if (hk && hk[0]) {
            const char *hs = kuerzen(1, 16, hk, w - 20 - 20); int hw = textbreite(1, 16, hs) + 20;
            flaeche hf = { false, V1(0x0A1420, .82f), S_TUERKIS, .8f, .8f, 2, 0, 0 }; flaeche_zeichnen(x + 10, y + 10, hw, 28, 9, &hf);
            text(x + 20, y + 10 + 20, 1, 16, S_TEXT_W, hs);
        }
        return;
    }
    int nx = x + h - 32 + 34, nb = w - (nx - x) - 14;
    passend tp = einpassen(3, 28, 28, 20, nm, nb, 3); tp.lh = tp.gr + 5;
    int th = tp.z.n * tp.lh + 30 + (hk && hk[0] ? 40 : 0), yy = y + (h - th) / 2; if (yy < y + 6) yy = y + 6;
    for (int i = 0; i < tp.z.n; i++) text(nx, yy + tp.gr - 1 + i * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
    yy += tp.z.n * tp.lh;
    text_passend(nx, yy + 23, 2, 22, 16, S_TUERKIS, sum, nb); yy += 30;
    if (hk && hk[0]) {
        int hg = 18; while (hg > 15 && textbreite(1, hg, hk) > nb - 24) hg--;
        while (textbreite(1, hg, hk) > nb - 24) { const char *q = hk, *l = NULL; while ((q = strstr(q, " · ")) != NULL) { l = q; q += strlen(" · "); } if (!l || l == hk) break; hk = a_kopie_n(fa, hk, (size_t)(l - hk)); }   /* F-074 */
        const char *hs = kuerzen(1, hg, hk, nb - 24); int hw = textbreite(1, hg, hs) + 24;
        flaeche hf = { false, V1(0x36D4DC, .12f), S_TUERKIS, .8f, .8f, 2, 0, 0 }; flaeche_zeichnen(nx, yy + 8, hw, 32, 10, &hf);
        text(nx + 12, yy + 8 + 22, 1, hg, S_TEXT_W, hs);
    }
}
static bool ist_kennung11(const char *s)
{
    if (!s || strlen(s) != 9) return false;
    for (int i = 0; i < 4; i++) if (s[i] < 'A' || s[i] > 'Z') return false;
    for (int i = 4; i < 9; i++) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}
/* Kennung(en) des Titels: die des Titels, dazu andere Kachel-Kennungen seiner Spiel-/App-Teile - höchstens 3, "" = keine */
static const char *rt_kennungen(const ktitel *t)
{
    const char *ids[3]; int n = 0;
    if (ist_kennung11(t->id)) ids[n++] = t->id;
    for (int i = 0; i < t->bloecke.n && n < 3; i++) {
        const kblock *b = t->bloecke.e[i]; if (!b->kopf || (b->kopf->Kat != 1 && b->kopf->Kat != 6)) continue;
        for (int j = 0; j < b->teile.n && n < 3; j++) {
            const char *id = ((eintrag *)b->teile.e[j])->KachelId; bool da = false;
            if (!ist_kennung11(id)) continue;
            for (int q = 0; q < n; q++) if (!strcmp(ids[q], id)) da = true;
            if (!da) ids[n++] = id;
        }
    }
    return n == 0 ? "" : n == 1 ? ids[0] : n == 2 ? VERB(fa, ids[0], " · ", ids[1]) : VERB(fa, ids[0], " · ", ids[1], " · ", ids[2]);
}
/* Herkunft des Spiels/der App - nur, was der Kern eindeutig belegt (sonst NULL, nie raten):
 * ShadowMount: Kachel mit eingehängter Spieldatei (kern_art.c art_von_kat: Quelle -> ART_SM_KACHEL; SmDatei = die Spieldatei selbst);
 * Kraken Mount/TITAN CORE: Spieldatei laut deren Zwischenspeicher (KrakenId, suche/ablagen.c); Playden: PlSpiel (suche/ablagen.c, nachtrag.c);
 * selbst installiert (fPKG): eine Fake-Lizenz /user/license/fake*.rif hängt am Teil "Spiel" (suche/lauf.c: nur wenn es genau diese eine Kopie
 * gibt) bzw. PS4-Inventar mit Fake-Lizenz (kern_ps4.c, ps4_spiel.fake). Store-Spiel und Original-Disc unterscheidet der Kern nicht. */
static const char *rt_herkunft(const ktitel *t)
{
    if (!t || t->reiter == REITER_WEITERES) return NULL;
    bool sm = false, pl = false, fp = false; const char *kr = NULL;
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *b = t->bloecke.e[i]; if (!b->kopf || (b->kopf->Kat != 1 && b->kopf->Kat != 6)) continue;
        for (int j = 0; j < b->teile.n; j++) {
            const eintrag *e = b->teile.e[j];
            if ((e->Art == ART_SM_KACHEL && e->Quelle && e->Quelle[0]) || e->SmDatei) sm = true;
            if (e->KrakenId) kr = e->KrakenWer ? e->KrakenWer : "Kraken Mount";
            if (e->PlSpiel && !e->PlNurListe) pl = true;
            if (e->Art == ART_SPIEL || e->Art == ART_APP)
                for (int q = 0; q < e->Pfade.n; q++) if (!strncmp(e->Pfade.e[q], "/user/license/fake", 18)) fp = true;
        }
    }
    for (int i = 0; i < K->PS4.n; i++) { const ps4_spiel *s = K->PS4.e[i]; if (s->fake && s->id && t->id && !strcmp(s->id, t->id)) fp = true; }
    const char *r = "";
    if (sm) r = t->reiter == REITER_MEDIEN ? T("ShadowMount-App", "ShadowMount app") : T("ShadowMount-Spiel", "ShadowMount game");
    if (kr) r = VERB(fa, r, r[0] ? " · " : "", a_fmt(fa, T("%s-Spiel", "%s game"), kr));
    if (pl) r = VERB(fa, r, r[0] ? " · " : "", T("Playden-Spiel", "Playden game"));
    if (fp) r = VERB(fa, r, r[0] ? " · " : "", T("Selbst installiert (fPKG)", "Self-installed (fPKG)"));
    return r[0] ? r : NULL;
}
/* ---- wem gehört was (da_Chris86 26.12.2026 13:56: "alles muss einem Nutzer lückenlos zugeteilt werden"). Nur Anzeige, nur Bildschirm
 * (Kontonamen nie ins Protokoll): KontoNr/Konto setzt der Kern (suche/lauf.c konten_nummern: Eintrag ganz in /user/home/<Konto>/, Aufnahmen
 * aus av_content.db) - der Kern nummeriert nur, wenn die Konsole mehrere Konten hat. Runde 4 (da_Chris86 "lückenlos", wie die
 * Sicherungsseite): auch bei nur einem Konto steht es da - dann aus dem Pfad /user/home/<8 Hex>/ bzw. dem Konto der Aufnahme, Nummer 1. */
static bool rt_mehr_konten(void)
{
    static int nr = -1, fn = -1; static void *fe; static bool m;
    if (nr == K->FUNDE_NR && fn == K->Funde.n && fe == (void *)K->Funde.e) return m;
    m = false; for (int i = 0; i < K->Funde.n && !m; i++) if (((eintrag *)K->Funde.e[i])->KontoNr > 0) m = true;
    nr = K->FUNDE_NR; fn = K->Funde.n; fe = (void *)K->Funde.e;
    return m;
}
static const char *rt_konto_name(const char *id, int nr)
{
    const char *n = id && kern_konto_name ? kern_konto_name(id) : NULL;
    return n && n[0] ? n : a_fmt(fa, T("Konto %d", "account %d"), nr);
}
static bool rt_hex8(const char *s) { if (!s || strlen(s) < 8) return false; for (int i = 0; i < 8; i++) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return false; return true; }
static const char *rt_konto_von_id(const char *id)   /* Name zur Kennung aus dem Pfad (Nummer wie beim Kern; ein Konto: 1) */
{
    for (int i = 0; i < K->Funde.n; i++) { const eintrag *e = K->Funde.e[i]; if (e->KontoNr > 0 && e->Konto && !strcmp(e->Konto, id)) return rt_konto_name(id, e->KontoNr); }
    if (!rt_mehr_konten()) return rt_konto_name(id, 1);
    /* mehrere Konten, aber diese Kennung hat der Kern nicht gezählt: ihr Ordner /user/home/<Kennung> ist nicht (mehr) da (suche/lauf.c konten_nummern) */
    const char *n = kern_konto_name ? kern_konto_name(id) : NULL;
    return n && n[0] ? n : T("Konto nicht mehr auf der Konsole", "account no longer on the console");
}
/* Konto eines Eintrags, NULL = keins (ganz in einem /user/home/<Konto>/ oder Aufnahme mit Konto aus Sonys Liste) - ohne Zusammenhang, auch für
 * die Sicherungsseite */
static const char *rt_konto_von(const eintrag *f)
{
    if (!f || f == &RESTE_ZEILE) return NULL;
    if (f->KontoNr > 0 && f->Konto) return rt_konto_name(f->Konto, f->KontoNr);
    if (rt_hex8(f->Konto)) { char id[9]; memcpy(id, f->Konto, 8); id[8] = 0; return rt_konto_von_id(a_kopie(fa, id)); }
    const char *id = NULL;
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        const char *p = f->PfadeBasis.e[j];
        if (strncmp(p, "/user/home/", 11) || strlen(p) < 20 || p[19] != '/' || !rt_hex8(p + 11)) return NULL;
        if (id && strncmp(id, p + 11, 8)) return NULL;
        id = p + 11;
    }
    return id ? rt_konto_von_id(a_kopie_n(fa, id, 8)) : NULL;
}
/* Konto einer Zeile (Einträge e[0..n-1]); NULL = nichts anzuzeigen */
static const char *rt_konten(void *const *e, int n, int kat)
{
    if (n <= 0) return NULL;
    const char *hn[4]; int nh = 0; bool ohne = false;
    for (int i = 0; i < n; i++) {
        const eintrag *f = e[i];
        if (f == &RESTE_ZEILE || f->Art == ART_PROTOKOLL || f->Sich) return NULL;   /* E-2912-07: ein Protokoll von PS5 Cleanup hat mit Konten nichts zu tun */
        const char *k = rt_konto_von(f);
        if (k) { bool da = false; for (int q = 0; q < nh; q++) if (!strcmp(hn[q], k)) da = true; if (!da && nh < 4) hn[nh++] = k; continue; }
        bool teils = false;   /* ein Eintrag über mehrere Konten: deren Namen */
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            if (strncmp(p, "/user/home/", 11) || strlen(p) < 20 || p[19] != '/' || !rt_hex8(p + 11)) continue;
            const char *nm = rt_konto_von_id(a_kopie_n(fa, p + 11, 8)); bool da = false; teils = true;
            for (int q = 0; q < nh; q++) if (!strcmp(hn[q], nm)) da = true;
            if (!da && nh < 4) hn[nh++] = nm;
        }
        if (!teils) ohne = true;
    }
    if (nh > 0) {
        const char *r = nh == 1 ? hn[0] : nh == 2 ? VERB(fa, hn[0], " + ", hn[1]) : nh == 3 ? VERB(fa, hn[0], " + ", hn[1], " + ", hn[2]) : T("mehrere Konten", "several accounts");
        if (!ohne) return r;
        return VERB(fa, r, kat == 1 || kat == 3 || kat == 6 ? T(" + für alle Konten", " + for all accounts") : T(" + ohne Konto", " + no account"));
    }
    /* Runde 2 (26.12.2026): in Weiteres und bei Systemresten gibt es keine Konten-Frage - dort nur Kontonamen, nie "für alle"/"keinem" */
    if (rt_offen < 0 || rt_offen >= RT.n || RT.t[rt_offen].reiter == REITER_WEITERES) return NULL;
    if (kat == 4) return K->AUFNAHMEN.n > 0 ? T("keinem Konto zugeordnet", "not assigned to any account") : NULL;   /* Sonys Liste gelesen, Aufnahme ohne Konto */
    if (kat == 2) return T("keinem Konto zugeordnet", "not assigned to any account");
    if (kat == 1 || kat == 3 || kat == 6) return T("für alle Konten", "for all accounts");   /* Spiel/App samt Lizenz, Trophäen-Liste */
    return NULL;
}
/* Spiel samt Patches und Zusatzinhalten in Worten ("mit Update und 2 Zusatzinhalten") */
static const char *rt_teile_kurz(const kblock *bl)
{
    int up = 0, dlc = 0;
    for (int i = 0; i < bl->teile.n; i++) { int a = ((eintrag *)bl->teile.e[i])->Art; if (a == ART_UPDATE) up++; else if (a == ART_DLC) dlc++; }
    if (up && dlc) return dlc == 1 ? T("mit Update und 1 Zusatzinhalt", "with update and 1 add-on") : a_fmt(fa, T("mit Update und %d Zusatzinhalten", "with update and %d add-ons"), dlc);
    if (up) return T("mit Update", "with update");
    if (dlc) return dlc == 1 ? T("mit 1 Zusatzinhalt", "with 1 add-on") : a_fmt(fa, T("mit %d Zusatzinhalten", "with %d add-ons"), dlc);
    return "";
}
/* NEU 2.0: Größe einer Zeile ohne Gesperrtes, das nie mitgeht (wie block_groesse sonst) */
static const char *rt_block_groesse(int b)
{
    const kblock *x = &AL.bl[b];
    if (!x->groesse_da || x->kopf == &RESTE_ZEILE) return block_groesse(b);
    long long s = 0; bool weg = false;
    for (int i = 0; i < x->teile.n; i++) { eintrag *e = x->teile.e[i]; if (!rt_bleibt(e)) continue; groesse *gg = kern_eintrag_groesse_in(K, fa, e, true); if (gg) { s += gg->Bytes; weg = true; } }
    if (!weg) return block_groesse(b);
    return groesse_von(fa, x->bytes - s > 0 ? x->bytes - s : 0, x->gekappt);
}
/* Größe einer Zeile rechts (ohne Ort - der steht links in der Info-Karte) */
static const char *rt_zeile_groesse(int b, int t)
{
    const kblock *bl = &AL.bl[b];
    eintrag *f = t >= 0 ? bl->teile.e[t] : bl->teile.n == 1 && bl->kopf != &RESTE_ZEILE ? bl->teile.e[0] : NULL;
    if (f) { const char *g = h_trim(fa, ablauf_eintrag_groesse(&A, f)); return g[0] || !rt_bleibt(f) ? g : "–"; }   /* E-2912-08: auch Gesperrtes mit Größe */
    bool alle = bl->teile.n > 0 && bl->kopf != &RESTE_ZEILE; for (int i = 0; i < bl->teile.n && alle; i++) if (!rt_bleibt(bl->teile.e[i])) alle = false;
    return alle ? block_groesse(b) : rt_block_groesse(b);
}
/* NEU 2.0 (ui_loesch 27.12.2026, Befund F7/LS5/E6, wie 1.9 app.c al_kopf_zeile/al_teil_zeile ort_kaestchen): Ort jeder Zeile ("Intern", "M.2",
 * "Intern + USB" ...) - auch der Teile einer aufgeklappten Zeile; nur Reste haben keinen. NULL = keiner. Für TV-App und Browser: rtt[].ort */
static const char *rt_zeile_ort(int b, int t)
{
    const kblock *bl = &AL.bl[b];
    if (bl->kopf == &RESTE_ZEILE || bl->teile.n == 0) return NULL;
    if (t >= 0) return t < bl->teile.n ? ort_lang(anzeige_ort(bl->teile.e[t])) : NULL;
    return bl->teile.n == 1 ? ort_lang(anzeige_ort(bl->teile.e[0])) : al_orte(b);
}
/* Ort-Kästchen der Zeile, klein im Stil der Zeilen: rechtsbündig bis xr, mittig auf cy; Rückgabe: Breite (0 = keins) */
#define RT_ORT_GR 17
static int rt_ort_kaestchen(int xr, int cy, const char *o)
{
    if (!o || !o[0]) return 0;
    int w = textbreite(0, RT_ORT_GR, o) + 14, x = xr - w;
    flaeche f = { false, V1(0, 0), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, cy - 13, w, 26, 7, &f);
    text(x + 7, cy + 6, 0, RT_ORT_GR, S_TEXT2, o);
    return w;
}
static void rt_haken(int x, int y, int s, int z, bool gesp, bool jb)   /* wie haken42, Größe s */
{
    flaeche rf = { false, V1(0x0D1119, .55f), 0xC0CADA, 1, 1, 2, 0, 0 };
    int r = s / 4;
    if (gesp) { rf.rand = 0x3B4A63; flaeche_zeichnen(x, y, s, s, r, &rf); symbol(SYM_SCHLOSS, x + s / 5, y + s / 5, s * 3 / 5, S_GRAU); return; }
    uint32_t f = jb ? S_GOLD : S_TUERKIS;
    if (z == 2) { rund(x, y, s, s, r, f); symbol(SYM_HAKEN, x + s / 6, y + s / 6, s * 2 / 3, 0x0D1119); }
    else if (z == 1) { rf.rand = f; flaeche_zeichnen(x, y, s, s, r, &rf); rund(x + s / 4, y + s / 2 - 2, s / 2, 4, 2, f); }
    else flaeche_zeichnen(x, y, s, s, r, &rf);
}
/* Konsole .43 26.12.2026: Zeile, in der sich nichts im Ganzen anhaken lässt (nur aufklappen, dann einzeln) - statt des leeren Kästchens ein
 * Pfeil "öffnen" im Rahmen (kein Schloss: gesperrt ist nichts). Ist darin schon etwas einzeln angehakt, zeigt die Zeile wie bisher den Haken. */
static void rt_haken_oder_pfeil(int x, int y, int s, int z, bool gesp, bool jb, bool ne)
{
    if (!ne || z != 0 || gesp) { rt_haken(x, y, s, z, gesp, jb); return; }
    flaeche rf = { false, V1(0x0D1119, .55f), 0x5B9BF0, 1, 1, 2, 0, 0 }; flaeche_zeichnen(x, y, s, s, s / 4, &rf);
    symbol(SYM_RECHTS, x + s / 5, y + s / 5, s * 3 / 5, S_TUERKIS);
}
/* ---- Zeilenliste: Überschrift je Bereich, Zeile (96), unter "Aufnahmen" der Bilderstreifen; ganze Seiten (L2/R2) */
#define RTZ_ZEILE 96
#define RTZ_UEB 30
#define RTZ_STREIFEN 126
/* NEU 2.0 (Vorlage 26.12.2026): am Fernseher kompakte Zeilen ohne Bildchen - Haken links, Name, Unterzeile, Größe rechts; Streifen 16:9 100 hoch.
 * RTZ_ZEILE/RTZ_UEB/RTZ_STREIFEN bleiben für die TV-App (anzeige.h), bis sie nachgezogen wird */
#define RTZ_Z11 64
#define RTZ_U11 30
#define RTZ_S11 100
#define RTZ_GAP11 8
typedef struct { int art, b, t, i, y, h, seite; } rt_z;   /* art 0 Überschrift, 1 Zeile, 2 Streifen; i = Nummer der Zeile (Markierung) */
static int rt_liste_oh(int ph) { return ph - 82; }
static int rt_gruppe(int b, int k) { int kb = rt_block_kat(b, k); return al_zeilengr(b) || kb == 6 ? 1 : kb; }   /* eine Überschrift "Spiel"/"App" für alles davon */
#define UEB_EIGEN 41   /* E-2712-22: Überschriften in Bilder & Videos */
#define UEB_TROPH 42
static int rt_ueber(int b, int k) { int za = al_zeilenart(b); return za == ZA_AUFN_EIGEN ? UEB_EIGEN : za == ZA_AUFN_TROPH ? UEB_TROPH : rt_gruppe(b, k); }   /* worunter die Zeile steht (JSON "grp") */
static bool rt_hat_streifen(int b, int k)
{
    if (rt_block_kat(b, k) != 4 || AL.bl[b].kopf == &RESTE_ZEILE) return false;
    for (int i = 0; i < AL.bl[b].teile.n; i++) if (((eintrag *)AL.bl[b].teile.e[i])->AufnBild) return true;
    return false;
}
/* NEU 2.0 (Vorlage): ein Bilderstreifen unter der LETZTEN Aufnahmen-Zeile. E-2712-22: er zeigt, was in der markierten Zeile steckt (Bilder
 * oder Videos, eigene oder Trophäen); ist keine Aufnahmen-Zeile markiert, alle zusammen. "Reste ohne Aufnahme" und Unfertiges stehen dahinter
 * unter eigener Überschrift - der Streifen gehört nicht zu ihnen */
static bool rt_streifen_hier(int i, int k)
{
    if (rt_block >= 0 || i < 0 || i >= AL.n || rt_gruppe(i, k) != 4) return false;
    bool aufn = rt_aufn_ueber(al_zeilenart(i)) != NULL;
    for (int b = 0; b < AL.n; b++) if (rt_gruppe(b, k) == 4 && (aufn ? b > i && rt_aufn_ueber(al_zeilenart(b)) : b > i || rt_aufn_ueber(al_zeilenart(b)))) return false;
    for (int b = 0; b < AL.n; b++) if (rt_gruppe(b, k) == 4 && rt_hat_streifen(b, k)) return true;
    return false;
}
static int rt_streifen_bilder(int k, const eintrag **aus, int max)   /* Aufnahmen mit Vorschaubild in der Reihenfolge der Zeilen */
{
    int m = 0; bool nur = rt_block < 0 && al_b >= 0 && al_b < AL.n && rt_aufn_ueber(al_zeilenart(al_b)) && rt_hat_streifen(al_b, k);
    for (int b = 0; b < AL.n && m < max; b++) {
        if (rt_gruppe(b, k) != 4 || AL.bl[b].kopf == &RESTE_ZEILE || (nur && b != al_b)) continue;
        for (int j = 0; j < AL.bl[b].teile.n && m < max; j++) { const eintrag *e = AL.bl[b].teile.e[j]; if (e->AufnBild) aus[m++] = e; }
    }
    return m;
}
static int rt_zeilen_bauen(int k, int oh, rt_z *z, int *seiten)
{
    int n = 0, nz = rt_teil_n(), y = 0, seite = 0, gap = RTZ_GAP11, letzte_g = -99;
    bool ueber = rt_block < 0 && rt_mit_ueberschriften();
    for (int i = 0; i < nz; i++) {
        int b = rt_block >= 0 ? rt_block : i, t = rt_block >= 0 ? i : -1, g = rt_ueber(b, k);
        bool mit_ueb = ueber && g != letzte_g, mit_str = rt_streifen_hier(i, k);
        int h = (mit_ueb ? RTZ_U11 + 4 : 0) + RTZ_Z11 + (mit_str ? gap + RTZ_S11 : 0);
        if (y > 0 && y + h > oh) { seite++; y = 0; if (ueber) mit_ueb = true; }   /* neue Seite beginnt immer mit der Überschrift */
        if (mit_ueb) { z[n++] = (rt_z){ 0, b, t, i, y, RTZ_U11, seite }; y += RTZ_U11 + 4; }
        z[n++] = (rt_z){ 1, b, t, i, y, RTZ_Z11, seite }; y += RTZ_Z11;
        if (mit_str) { y += gap; z[n++] = (rt_z){ 2, b, t, i, y, RTZ_S11, seite }; y += RTZ_S11; }
        y += gap; letzte_g = g;
    }
    *seiten = seite + 1;
    return n;
}
static const char *rt_gruppe_name(int g)
{
    const ktitel *tt = rt_offen >= 0 && rt_offen < RT.n ? &RT.t[rt_offen] : NULL;
    if (g == 1) return tt && tt->reiter == REITER_MEDIEN ? T("App", "App") : T("Spiel", "Game");
    if (g == UEB_EIGEN || g == UEB_TROPH) return rt_aufn_ueber(g == UEB_EIGEN ? ZA_AUFN_EIGEN : ZA_AUFN_TROPH);
    if (g == 5 && tt && tt->reiter == REITER_SPIELE) return T("Reste", "Leftovers");   /* E-2912-07 */
    return kern_kat_name(g);
}
static const char *rt_zeile_kennung(int b, int t)   /* Kennung einer Zeile (nur eine echte Titelkennung), NULL = keine */
{
    const kblock *bl = &AL.bl[b]; const eintrag *f = t >= 0 ? bl->teile.e[t] : bl->kopf;
    if (!f || f == &RESTE_ZEILE) return NULL;
    /* 22:43: unter Weiteres -> Spielstände/Trophäen heißen zwei Zeilen gleich, wenn zwei Spiele denselben Namen haben - dann die Kennung des
     * Spiels, zu dem der Block gehört (kern_block_kennung, dieselbe Zuordnung wie bisher). Zuerst, denn bild_kennung nimmt bei Spielständen
     * das Bild eines gleichnamigen Spiels - beide Zeilen hätten dieselbe Kennung */
    if (t < 0 && rt_weiteres_spiele(rt_block_kat(b, 2))) { const char *id = kern_block_kennung(K, fa, bl); if (ist_kennung11(id)) return id; }
    const char *c[3] = { f->KachelId, f->PkgId, bild_kennung(f) };
    for (int i = 0; i < 3; i++) if (ist_kennung11(c[i])) return c[i];
    return NULL;
}
#define RTZ_EIN 44   /* Einzug der Teile unter einem aufgeklappten Kopf */
static int rt_klapp_pfeil(int x, int cy, int kl)   /* ▸ zu, ▾ auf - zwischen Kästchen und Name; Rückgabe: Breite */
{
    if (kl != 1 && kl != 2) return 0;
    symbol(kl == 2 ? SYM_RUNTER : SYM_RECHTS, x - 4, cy - 13, 26, S_TUERKIS); return 30;
}
static void rt_zeile(int x, int y, int w, int h, int b, int t, int k, bool fok, const char *kz)
{
    rt_td d; rt_teil_daten(b, t, k, &d);
    if (d.kl == 3) { x += RTZ_EIN; w -= RTZ_EIN; }
    if (kz && !d.gesp) d.unter = d.unter && d.unter[0] ? VERB(fa, kz, " · ", d.unter) : kz;   /* gleich heißende Zeilen: Kennung vorne */
    if (fok) { leuchten(x, y, w, h, 14, 16, S_TUERKIS, .40f); flaeche fl = { false, V1(0x2D73D6, .26f), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    else { flaeche fl = { true, V1(0x19232E, .70f), 0x5B9BF0, .16f, .16f, 2, 0, 0 }; flaeche_zeichnen(x, y, w, h, 14, &fl); }
    /* NEU 2.0 (Vorlage 26.12.2026): Haken links, daneben Name und Unterzeile, rechts die Größe - ohne Bildchen (das Bild steht links groß) */
    int hs = 32, hx = x + 16;
    rt_haken_oder_pfeil(hx, y + (h - hs) / 2, hs, d.z, d.gesp || d.sl, d.jb, d.ne);
    const char *gr = rt_zeile_groesse(b, t);
    int gw = textbreite(2, 22, gr);
    text_rechts(x + w - 22, y + h / 2 + 8, 2, 22, d.gesp ? S_GRAU : S_TEXT_W, gr);
    int ow_ = rt_ort_kaestchen(x + w - 22 - gw - 14, y + h / 2, rt_zeile_ort(b, t));   /* ui_loesch 27.12.2026 (F7): Ort links neben der Größe */
    if (ow_) gw += 14 + ow_;
    int tx = hx + hs + 18; tx += rt_klapp_pfeil(tx, y + h / 2, d.kl);
    if (d.zb) { int zs = h - 16; bild_kachel11(tx, y + 8, zs, 10, d.bild, k, d.name, d.gesp ? .55f : 1.f); tx += zs + 16; }   /* 22:43: Bild des Spiels (Weiteres -> Spielstände/Trophäen) */
    int tb = x + w - 22 - gw - 24 - tx;
    /* NEU 2.0 (wie 1.9 name_zeichnen): langer Name - erst kleiner, in der markierten Zeile dann Laufschrift, sonst "…" */
    const void *wer = t >= 0 ? (const void *)AL.bl[b].teile.e[t] : (const void *)((const char *)AL.bl[b].kopf + 1);
    if (d.unter && d.unter[0]) {
        name_zeichnen(tx, y + 28, 1, 22, 18, d.gesp ? S_GRAU : S_TEXT_W, d.name, tb, fok, wer);
        text_passend_satz(tx, y + 52, 0, 17, 14, d.uf, d.unter, tb);
    } else name_zeichnen(tx, y + h / 2 + 8, 1, 22, 18, d.gesp ? S_GRAU : S_TEXT_W, d.name, tb, fok, wer);
}
static void rt_streifen(int x, int y, int w, int k)
{
    int bh = RTZ_S11, bw = bh * 16 / 9, gap = 12, n = (w + gap) / (bw + gap);
    const eintrag **bi = a_hole(fa, sizeof(eintrag *) * (size_t)(n + 1)); int m = rt_streifen_bilder(k, bi, n);
    for (int q = 0; q < m; q++) {
        int bx = x + q * (bw + gap);
        flaeche d = { false, V1(0x0D1119, .92f), 0x5B9BF0, .20f, .20f, 2, 0, 0 }; flaeche_zeichnen(bx, y, bw, bh, 12, &d);
        SDL_Surface *s = aufn_bild_breit(bi[q], bw);
        if (s) surf_rund(s, bx, y, bw, bh, 12);
    }
}
/* Konsole .43 26.12.2026: "Eigene Aufnahmen (3)", geöffnet aber "4 Einträge" - der vierte war "Reste ohne Aufnahme". Ein Aufnahmen-Teil mit
 * Resten zählt jetzt wie seine Zeile: "3 Aufnahmen + <Name des Reste-Eintrags>"; sonst wie bisher "n Einträge" */
static const char *rt_block_zahl(int b)
{
    const kblock *rb = &AL.bl[b]; int rest = -1, nr = 0;
    for (int i = 0; i < rb->teile.n; i++) if (((eintrag *)rb->teile.e[i])->AufnRest) { rest = i; nr++; }
    if (rest < 0) return VERB(fa, a_fmt(fa, "%d", rb->teile.n), EINTRAEGE(rb->teile.n));
    int na = rb->teile.n - nr; rt_td d; rt_teil_daten(b, rest, 4, &d);
    return VERB(fa, na == 1 ? T("1 Aufnahme", "1 capture") : a_fmt(fa, T("%d Aufnahmen", "%d captures"), na), " + ", d.name ? d.name : "");
}
/* ---- Texte der geöffneten Kachel (Runde 2): dieselben für Fernseher, TV-App und Browser (fern_tv.h fd_reiter) */
static const char *rt_liste_kopf(int k)   /* "4 Teile · 1 von 4 gewählt · 146,1 GB" bzw. "Titel › Teil · n Einträge · m gewählt · Größe" */
{
    const char *zt;
    if (rt_block >= 0 && rt_block < AL.n) {
        const kblock *rb = &AL.bl[rt_block]; rt_td bd; rt_teil_daten(rt_block, -1, rt_block_kat(rt_block, k), &bd);
        int gw = 0; for (int i = 0; i < rb->teile.n; i++) if (((eintrag *)rb->teile.e[i])->Wahl) gw++;
        zt = VERB(fa, RT.t[rt_offen].name, " › ", rt_aufn_voll(rt_block, bd.name), " · ", rt_block_zahl(rt_block), " · ",
                  gw ? a_fmt(fa, T("%d gewählt", "%d selected"), gw) : T("nichts gewählt", "nothing selected"), " · ", rt_block_groesse(rt_block));
    } else {
        /* gezählt wird jeder Teil einmal, gleich ob seine Zeile auf- oder zugeklappt ist (offener Kopf: seine Teile stehen darunter); Zusatzinhalte
         * mit dem Spiel zählen als gewählt */
        int gw = 0, nz = 0; bool dopp = false;
        for (int i = 0; i < AL.n; i++) {
            int kl = al_klapp(i); if (kl == 2) { dopp = true; continue; }
            if (kl != 1) { nz++; if (rt_zustand(i)) gw++; continue; }
            for (int j = 0; j < AL.bl[i].teile.n; j++) { eintrag *e = AL.bl[i].teile.e[j]; nz++; if (e->Wahl && !rt_bleibt(e)) gw++; }
        }
        const char *gs = dopp && !(rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].groesse_da) ? "" : bereich_groesse_text(fa, AL.bl, AL.n);
        if (gs[0] && rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].groesse_da) gs = kern_groesse_text(fa, rt_netto(rt_offen));   /* NEU 2.0: wie die Info-Karte */
        zt = VERB(fa, nz == 1 ? T("1 Teil", "1 part") : a_fmt(fa, T("%d Teile", "%d parts"), nz), " · ", a_fmt(fa, T("%d von %d gewählt", "%d of %d selected"), gw, nz), gs[0] ? " · " : "", gs);
        /* ui_loesch 27.12.2026 (Befund U5): Reihenfolge im Jailbreak wie 1.9 (kern_bloecke, block_gruppe - dieselbe Ordnung); wie 1.9 app.c
         * schirm_liste steht dabei, wonach geordnet ist */
        if (rt_offen >= 0 && rt_offen < RT.n && RT.t[rt_offen].reiter == REITER_WEITERES && RT.t[rt_offen].kat == 7)
            zt = VERB(fa, zt, " · ", T("was der Jailbreak zum Starten braucht", "what the jailbreak needs to start"));
    }
    if (A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt) zt = VERB(fa, zt, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), A.hg_n, A.hg_gesamt));
    return zt;
}
/* NEU 2.0 (ui_loesch 27.12.2026, Befund TB3/TB4): zweite Kopfzeile des Aufnahmen-Rasters - Zahl · Größe ohne Gesperrtes (rt_block_groesse,
 * wie die Zeile) · gewählt, solange gezählt wird mit "Größen werden gezählt"; dieselbe für TV-App und Browser (fern_tv.h "rrz") */
static int rt_block_gewaehlt(int b) { int gw = 0; if (b >= 0 && b < AL.n) for (int i = 0; i < AL.bl[b].teile.n; i++) if (((eintrag *)AL.bl[b].teile.e[i])->Wahl) gw++; return gw; }
static const char *rt_raster_zeile(void)
{
    if (rt_block < 0 || rt_block >= AL.n) return "";
    int gw = rt_block_gewaehlt(rt_block);
    const char *z = VERB(fa, rt_block_zahl(rt_block), " · ", rt_block_groesse(rt_block), " · ", gw ? a_fmt(fa, T("%d gewählt", "%d selected"), gw) : T("nichts gewählt", "nothing selected"));
    if (A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt) z = VERB(fa, z, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), A.hg_n, A.hg_gesamt));
    return z;
}
static const char **rt_kz_liste(int k)   /* je Zeile: ihre Kennung, wenn eine andere Zeile gleich heißt (sonst NULL) */
{
    int nz = rt_teil_n();
    const char **nm = a_hole(fa, sizeof(char *) * (size_t)(nz + 1)), **kn = a_hole(fa, sizeof(char *) * (size_t)(nz + 1)), **kz = a_hole(fa, sizeof(char *) * (size_t)(nz + 1));
    for (int i = 0; i < nz; i++) {
        int b = rt_block >= 0 ? rt_block : i, t = rt_block >= 0 ? i : -1; rt_td d; rt_teil_daten(b, t, rt_block_kat(b, k), &d);
        nm[i] = d.name; kn[i] = rt_zeile_kennung(b, t); kz[i] = NULL;
    }
    for (int q = 0; q < nz; q++) for (int j = 0; j < nz && kn[q]; j++)
        if (j != q && nm[j] && nm[q] && !strcmp(nm[j], nm[q]) && (!kn[j] || strcmp(kn[j], kn[q]))) kz[q] = kn[q];
    return kz;
}
/* NEU 2.0 (ui_loesch 27.12.2026, Befund E7, wie 1.9 al_orte): Orte ALLER Spiel/App-Blöcke der Kachel zusammen ("Intern + M.2") - vorher nur
 * der erste Block. NULL = unter Weiteres bzw. keiner */
static const char *rt_titel_orte(const ktitel *t)
{
    if (!t || t->reiter == REITER_WEITERES) return NULL;
    bool da[4] = { false, false, false, false }; const char *r = "";
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *b = t->bloecke.e[i]; if (!b->kopf || b->kopf == &RESTE_ZEILE || (b->kopf->Kat != 1 && b->kopf->Kat != 6)) continue;
        for (int j = 0; j < b->teile.n; j++) { int o = anzeige_ort(b->teile.e[j]); if (o >= 0 && o < 4) da[o] = true; }
    }
    for (int o = 0; o < 4; o++) if (da[o]) r = r[0] ? VERB(fa, r, " + ", ort_lang(o)) : ort_lang(o);
    return r[0] ? r : NULL;
}
static const char *rt_info_gi(const ktitel *t)   /* Info-Karte: "152,3 GB · installiert · Intern" */
{
    const char *gr = t->groesse_da ? kern_groesse_text(fa, t->bytes) : T("wird gezählt", "counting");
    const char *st = t->reiter == REITER_WEITERES ? "" : t->ohne_kachel ? "" : t->installiert ? T("installiert", "installed") : t->nur_pkg ? T("nicht installiert", "not installed") : T("nur noch Reste", "leftovers only");
    const char *ort = rt_titel_orte(t);
    return VERB(fa, gr, st[0] ? " · " : "", st, ort && ort[0] ? " · " : "", ort ? ort : "");
}
/* NEU 2.0 (Vorlage 26.12.2026): Info-Karte - "152,3 GB zusammen", Aufteilung je Bereich, Kasten "Alles von diesem Spiel wählen" */
static const char *rt_ohne_spiel_text(const ktitel *t)   /* nicht installiert: nur Installationsdateien da, sonst nur noch Reste */
{
    if (t->nur_pkg) return T("nicht installiert", "not installed");
    for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; for (int j = 0; j < b->teile.n; j++) { const eintrag *e = b->teile.e[j]; if (e->Paket || e->PkgOffen || e->Art == ART_PAKET_DATEI) return T("nicht installiert", "not installed"); } }
    return T("nur noch Reste", "leftovers only");
}
static const char *rt_zusammen(const ktitel *t, int ti)
{
    bool ohne = t->reiter != REITER_WEITERES && !t->installiert && !t->ohne_kachel;   /* dann ohne "zusammen" - sonst reicht der Platz nicht ("nur no…") */
    const char *z = !t->groesse_da ? T("wird gezählt", "counting") : ohne ? kern_groesse_text(fa, rt_netto(ti)) : a_fmt(fa, T("%s zusammen", "%s in total"), kern_groesse_text(fa, rt_netto(ti)));
    return ohne ? VERB(fa, z, " · ", rt_ohne_spiel_text(t)) : z;
}
static const char *rt_aufteilung(const ktitel *t)   /* "Spiel 146,1 GB · Spielstände 4,0 GB · Bilder & Videos 2,1 GB · Trophäen 91 MB" */
{
    long long s[KAT_ANZ + 1]; bool da[KAT_ANZ + 1], hat[KAT_ANZ + 1];
    for (int q = 0; q <= KAT_ANZ; q++) { s[q] = 0; da[q] = true; hat[q] = false; }
    for (int i = 0; i < t->bloecke.n; i++) {
        const kblock *b = t->bloecke.e[i];
        for (int j = 0; j < b->teile.n; j++) {
            eintrag *e = b->teile.e[j]; int q = e->Kat > 0 ? e->Kat : b->kopf ? b->kopf->Kat : 0; if (q < 1 || q > KAT_ANZ) continue;
            hat[q] = true; if (rt_bleibt(e)) continue;
            groesse *gg = kern_eintrag_groesse_in(K, fa, e, true); if (!gg) da[q] = false; else s[q] += gg->Bytes;
        }
    }
    const char *r = "";
    static const int ord[KAT_ANZ] = { 1, 6, 2, 4, 3, 5, 7 };   /* wie die Vorlage: Spiel, Spielstände, Bilder & Videos, Trophäen */
    for (int oi = 0; oi < KAT_ANZ; oi++) {
        int q = ord[oi]; if (q > KAT_ANZ || !hat[q]) continue;
        if (q == 5 && t->reiter != REITER_WEITERES && da[q] && !s[q]) continue;   /* E-2912-07: ein leerer Ordner braucht hier keinen Platz */
        const char *nm = q == 5 && t->reiter == REITER_SPIELE ? T("Reste", "Leftovers") : (q == 1 || q == 6) && t->reiter != REITER_WEITERES ? (q == 1 ? T("Spiel", "Game") : T("App", "App")) : rt_gross_erst(kern_kat_name(q));
        r = VERB(fa, r, r[0] ? " · " : "", nm, " ", da[q] ? kern_groesse_text(fa, s[q]) : "…");
    }
    return r;
}
static int rt_alles_zustand(const ktitel *t)   /* △ in der Kachel: -1 nichts Freies (△ tut nichts), 0 nichts, 1 teilweise, 2 alles Freie gewählt */
{
    if (t->reiter == REITER_WEITERES) {   /* ui_loesch 27.12.2026: wie rt_alles - Regel "Alle an/aus" (1.9 ablauf_bereich_zustand) */
        pliste p = {0}; rt_liste_dazu(&p, t);
        int z = ablauf_liste_bereich_zustand(&A, &p); bool fr = false;
        for (int i = 0; i < p.n && !fr; i++) if (ablauf_bereich_frei(&A, p.e[i])) fr = true;
        return z == 0 && !fr ? -1 : z;
    }
    int frei = 0, an = 0, alle_an = 0;
    for (int i = 0; i < t->bloecke.n; i++) { const kblock *b = t->bloecke.e[i]; for (int j = 0; j < b->teile.n; j++) { eintrag *f = b->teile.e[j]; const char *g; if (ablauf_eintrag_gesperrt(&A, f, &g)) continue; if (f->Wahl) alle_an++; if (ablauf_block_nur_einzeln(f)) continue; frei++; if (f->Wahl) an++; } }
    if (frei == 0) return alle_an ? 1 : -1;   /* nichts Freies, aber einzeln Angehaktes: △ nimmt es heraus (wie 1.9 Block-Haken) */
    return an == 0 ? 0 : an == frei ? 2 : 1;
}
static const char *rt_alles_titel(const ktitel *t)
{
    if (rt_alles_zustand(t) < 0) return T("Hier geht alles nur einzeln", "Everything here goes individually only");
    if (t->reiter == REITER_WEITERES) return VERB(fa, "△ ", T("Alle an/aus", "All on/off"));   /* ui_loesch 27.12.2026 (F4): wie 1.9 - "ohne Folgen" stimmte nicht */
    return t->reiter == REITER_MEDIEN ? T("△ Alles von dieser App wählen", "△ Select everything of this app") : T("△ Alles von diesem Spiel wählen", "△ Select everything of this game");
}
static const char *rt_alles_unter(const ktitel *t)   /* 22:43: Spielstände stehen nicht mehr in der Spiel-Kachel - der Satz nennt nur noch Aufnahmen */
{
    if (rt_alles_zustand(t) < 0) return T("Hake die Zeilen rechts einzeln an.", "Tick the rows on the right one by one.");
    return t->reiter == REITER_WEITERES || t->verwalter ? T("Was nur einzeln geht, hakst du selbst an.", "What only goes individually, you tick yourself.") : T("Aufnahmen nur, wenn du sie einzeln anhakst.", "Captures only if you tick them one by one.");
}
static const char *rt_ort_text(const ktitel *t) { return rt_titel_orte(t); }   /* "Intern", "Intern + M.2" ... des Spiels/der App (E7: alle Blöcke) */
static const char *rt_gewaehlt_text(void)   /* Fußleiste: "Gewählt: 146,1 GB" - was in dieser Kachel angehakt ist */
{
    long long s = 0; bool alle = true, kap = false; int n = 0;
    for (int b = 0; b < AL.n; b++) if (al_klapp(b) != 2) for (int j = 0; j < AL.bl[b].teile.n; j++) {
        eintrag *e = AL.bl[b].teile.e[j]; if (!e->Wahl) continue; n++;
        groesse *gg = kern_eintrag_groesse_in(K, fa, e, true); if (!gg) alle = false; else { s += gg->Bytes; if (gg->Gekappt) kap = true; }
    }
    return VERB(fa, T("Gewählt: ", "Selected: "), n ? groesse_von(fa, s, !alle || kap) : T("nichts", "nothing"));
}
static const char *rt_markiert_name(int k)   /* Name der markierten Zeile wie in der Liste ("Spiel", "Spielstände", "Screenshot vom …") */
{
    if (AL.n <= 0 || al_b < 0 || al_b >= AL.n) return "";
    rt_td md; int b = rt_block >= 0 ? rt_block : al_b; rt_teil_daten(b, rt_block >= 0 ? (al_t < 0 ? 0 : al_t) : -1, rt_block_kat(b, k), &md);
    return md.name ? rt_block >= 0 ? md.name : rt_aufn_voll(b, md.name) : "";
}
static const char *rt_info_zn(int k, const kasten_d *d)   /* Überschrift über dem Text - NULL, wenn der Name schon im Text steht */
{
    const char *n = rt_markiert_name(k);
    if (!n[0]) return NULL;
    for (int i = 0; i < d->n; i++) if (d->ab[i].text && strstr(d->ab[i].text, n)) return NULL;
    return n;
}
static const char *rt_info_au(const kasten_d *d, eintrag *mk)   /* Raster: "Bild · 2,1 MB · angehakt · Konto" */
{
    const char *u = VERB(fa, d->unter ? d->unter : "", mk && mk->Wahl ? VERB(fa, d->unter && d->unter[0] ? " · " : "", T("angehakt", "ticked")) : "");
    const char *ko = mk ? rt_konten((void *const *)&mk, 1, 4) : NULL;
    return ko ? VERB(fa, u, u[0] ? " · " : "", ko) : u;
}
static void rt_zeilen_liste(int x, int y0, int w, int ph, int k)
{
    int ox = x + 24, ow = w - 48, oy = y0 + 64, oh = rt_liste_oh(ph), seiten = 1, fo = rt_teil_fokus();
    {   /* Kopfzeile: "4 Teile · 1 von 4 gewählt · 146,1 GB" bzw. im geöffneten Teil "Titel › Teil · n Einträge · Größe" */
        const char *zt = rt_liste_kopf(k);
        rt_z *z0 = a_hole(fa, sizeof(rt_z) * (size_t)(3 * rt_teil_n() + 4));
        const char *st = NULL; int sw = 0, fs = 0;
        int nz0 = rt_zeilen_bauen(k, oh, z0, &seiten);
        for (int i = 0; i < nz0; i++) if (z0[i].art == 1 && z0[i].i == fo) fs = z0[i].seite;
        rt_seite_text = NULL;
        if (seiten > 1) { snprintf(rt_seite_buf, sizeof rt_seite_buf, T("Seite %d von %d", "page %d of %d"), fs + 1, seiten); rt_seite_text = rt_seite_buf; st = rt_seite_buf; sw = textbreite(0, 24, st) + 24; text_rechts(x + w - 24, y0 + 40, 0, 24, S_GRAU, st); }
        text_passend(ox, y0 + 40, 0, 24, 19, S_GRAU, zt, ow - sw);
    }
    int nz = rt_teil_n();
    if (nz == 0) { text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here.")); return; }
    rt_z *z = a_hole(fa, sizeof(rt_z) * (size_t)(3 * nz + 4));
    int n = rt_zeilen_bauen(k, oh, z, &seiten), fs = 0;
    for (int i = 0; i < n; i++) if (z[i].art == 1 && z[i].i == fo) fs = z[i].seite;
    const char **kzl = rt_kz_liste(k);
    for (int i = 0; i < n; i++) {
        if (z[i].seite != fs) continue;
        int y = oy + z[i].y;
        if (z[i].art == 0) text_gesperrt(ox + 4, y + 22, 1, 17, S_GRAU2, gross11(rt_gruppe_name(rt_ueber(z[i].b, k))), .16f);
        else if (z[i].art == 1) {
            rt_zeile(ox, y, ow, RTZ_Z11, z[i].b, z[i].t, rt_block_kat(z[i].b, k), z[i].i == fo, kzl[z[i].i]);
        }
        else rt_streifen(ox + 4, y, ow - 4, k);
    }
}
/* Konsole .43 26.12.2026 (da_Chris86: "warum kannst du nicht Bilder und Videos unterscheiden"): ohne Vorschaubild sahen alle Kacheln gleich
 * aus. Jetzt je Art ein Zeichen (Bild: Bilder-Symbol, Video: Abspiel-Zeichen, Reste: Sonstiges) und unten die Zeile mit dem Namen des
 * Eintrags (Art und Datum, z. B. "Screenshot vom 26.12.2026, 19:34"; Videos mit "▶" davor) - dieselbe für TV-App und Browser */
static void aufn_symbol_s(int x, int y, int ss, bool video, bool rest)
{
    if (!video || rest) { rt_symbol(x, y, ss, rest ? 5 : 4, 1.f); return; }
    rund(x, y, ss, ss, ss / 2, 0x2D73D6);
    int fs = ss / 2, tw = textbreite(1, fs, "▶");
    text(x + (ss - tw) / 2 + fs / 12, y + ss / 2 + fs * 35 / 100, 1, fs, S_TEXT_W, "▶");
}
static void rt_aufn_symbol(int cx, int cy, int cw, int ch, bool video, bool rest)
{
    int ss = ch - 56; if (ss < 24) ss = 24;
    aufn_symbol_s(cx + (cw - ss) / 2, cy + 10, ss, video, rest);
}
/* NEU 2.0 (da_Chris86 28.12.2026 17:24/17:27): Ergebnisseite - eine Aufnahme zeigt ihr eigenes Bild; ist es schwarz oder fehlt es, das Foto- bzw.
 * Video-Symbol wie in der geöffneten Kachel (vorher das Kürzel "AV"), nie das Bild des Spiels. true = gezeichnet */
static bool erg_aufn_symbol(const char *bild, bool video, int x, int y, int s)
{
    if (NUR_LOGIK || !bild || strncmp(bild, "AUF", 3) || kachelbild_id(bild, 76)) return false;
    aufn_symbol_s(x, y, s, video, false); return true;
}
static void rt_aufn_unterschrift(int cx, int cy, int cw, int ch, const char *name, bool video)
{
    if (!name || !name[0]) return;
    int mw = cw - 38, gr = 16;
    const char *vt = video ? VERB(fa, "▶ ", name) : name;
    /* F-065: ist "Screenshot vom 29.12.2026, 19:34 – Konto 1" zu breit, bleibt erst das Datum mit dem Konto, sonst nur Datum und Uhrzeit - was es ist, zeigt
     * das Bild, Konto und voller Name stehen links bei der markierten Aufnahme */
    if (textbreite(1, 15, vt) > mw) {
        const char *d = name; while (*d && !(*d >= '0' && *d <= '9')) d++;
        if (*d) { vt = video ? VERB(fa, "▶ ", d) : d; const char *ko = strstr(d, " – "); if (ko && textbreite(1, 15, vt) > mw) { char nur[64]; snprintf(nur, sizeof nur, "%.*s", (int)(ko - d), d); vt = video ? VERB(fa, "▶ ", nur) : a_fmt(fa, "%s", nur); } }
    }
    const char *t = kuerzen(1, 13, vt, mw);
    while (gr > 13 && textbreite(1, gr, t) > mw) gr--;
    flaeche v = { false, V1(0x0D1119, .78f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(cx + 10, cy + ch - 36, textbreite(1, gr, t) + 18, 26, 9, &v);
    text(cx + 19, cy + ch - 17, 1, gr, S_TEXT_W, t);
}
/* ---- Raster der Aufnahmen: 5 Spalten 16:9, ganze Zeilen, Seiten */
#define RTA_SP 5
static void rt_raster_mass(int w, int ph, int *cw, int *ch, int *zeilen)
{
    int gap = 16; *cw = (w - 48 - (RTA_SP - 1) * gap) / RTA_SP; *ch = *cw * 9 / 16;
    *zeilen = (ph - 96 - 18 + gap) / (*ch + gap); if (*zeilen < 1) *zeilen = 1;
}
static void rt_aufn_raster(int x, int y0, int w, int ph, int k)
{
    const kblock *rb = &AL.bl[rt_block]; int n = rb->teile.n, fo = rt_teil_fokus(), cw, ch, zl, gap = 16;
    rt_raster_mass(w, ph, &cw, &ch, &zl);
    int proseite = RTA_SP * zl, seiten = (n + proseite - 1) / proseite, s = fo / proseite;
    if (seiten < 1) seiten = 1;
    {   /* Kopf: Bild des Titels, "Titel › Aufnahmen", darunter Zahl · Größe · gewählt; rechts Seite */
        const ktitel *tt = &RT.t[rt_offen];
        bild_kachel11(x + 24, y0 + 18, 60, 12, rt_bild(tt), tt->reiter == REITER_MEDIEN ? 6 : 1, tt->name, 1.f);
        rt_seite_text = NULL; int sw = 0;
        if (seiten > 1) { snprintf(rt_seite_buf, sizeof rt_seite_buf, T("Seite %d von %d", "page %d of %d"), s + 1, seiten); rt_seite_text = rt_seite_buf; sw = textbreite(0, 24, rt_seite_buf) + 24; text_rechts(x + w - 24, y0 + 56, 0, 24, S_GRAU, rt_seite_buf); }
        int tx = x + 24 + 60 + 16, tb = x + w - 24 - sw - tx;
        rt_td bd; rt_teil_daten(rt_block, -1, 4, &bd);   /* derselbe Name wie in der Zeile */
        text_passend_satz(tx, y0 + 46, 1, 28, 20, S_TEXT_W, VERB(fa, tt->name, " › ", rt_aufn_voll(rt_block, bd.name)), tb);
        text_passend(tx, y0 + 76, 0, 22, 18, S_GRAU, kuerzen(0, 18, rt_raster_zeile(), tb), tb);   /* TB3/TB4: wie TV-App und Browser */
    }
    int gx = x + 24, gy = y0 + 96;
    for (int i = s * proseite; i < n && i < (s + 1) * proseite; i++) {
        int q = i - s * proseite, cx = gx + (q % RTA_SP) * (cw + gap), cy = gy + (q / RTA_SP) * (ch + gap);
        const eintrag *f = rb->teile.e[i]; const char *g = NULL;
        bool fok = i == fo, gesp = ablauf_eintrag_gesperrt(&A, (eintrag *)f, &g);
        if (fok) leuchten(cx, cy, cw, ch, 16, 18, S_TUERKIS, .45f);
        flaeche d = { false, V1(0x0D1119, .92f), fok ? S_TUERKIS : 0x5B9BF0, fok ? 1.f : .22f, fok ? 1.f : .22f, fok ? 4 : 2, 0, 0 }; flaeche_zeichnen(cx, cy, cw, ch, 16, &d);
        SDL_Surface *b = aufn_bild_breit(f, cw - (fok ? 8 : 4));
        if (b) surf_rund(b, cx + (fok ? 4 : 2), cy + (fok ? 4 : 2), cw - (fok ? 8 : 4), (cw - (fok ? 8 : 4)) * 9 / 16, 13);
        else rt_aufn_symbol(cx, cy, cw, ch, f->AufnVideo, f->AufnRest);
        { rt_td dd; rt_teil_daten(rt_block, i, 4, &dd); rt_aufn_unterschrift(cx, cy, cw, ch, dd.name, f->AufnVideo); }
        rt_haken(cx + cw - 10 - 36, cy + 10, 36, f->Wahl ? 2 : 0, gesp, f->Jailbreak);
    }
}
/* ---- Info-Karte links */
/* NEU 2.0 (da_Chris86 27.12.2026 19:12/19:13, E-2712-20, F-027: "bei langen Texten, da streikt er … Kachelbild 'n bisschen kleiner machen und die
 * Schrift, dass halt dann alles hinpasst"): Bild der geöffneten Kachel 180 statt 249 Punkte hoch (ganze Breite), Name, "… zusammen" und Herkunft
 * stehen darauf statt darunter - das gibt dem Text rund 180 Punkte mehr. Die Schrift nimmt die größte Stufe (21 bis 18), bei der alles passt; nur
 * wenn es auch bei 18 nicht passt, läuft der Text durch. Er steht dabei nur an ganzen Zeilen still (vorher blieb unten eine halbe Zeile stehen).
 * Gleich in TV-App (anzeige.h) und Browser (fern_seite.html rtInfoKarte). */
typedef struct { int zh, kg, kh, ab; } rt_absmass;   /* Zeilenhöhe, Überschrift (Schrift, Höhe), Abstand nach dem Absatz */
static rt_absmass rt_abs_mass(int g)
{
    return g >= 21 ? (rt_absmass){ 30, 19, 30, 16 } : g == 20 ? (rt_absmass){ 28, 18, 28, 13 } : g == 19 ? (rt_absmass){ 26, 17, 26, 11 } : (rt_absmass){ 25, 16, 24, 9 };
}
/* bis: Unterkante - was nicht ganz darüber passt, wird nicht gezeichnet; oben: kleinster Zeilenanfang ab "ab_min" (für den Halt am Ende) */
static int rt_absaetze_g(int tx, int ty, int bw, const k_absatz *ab, int n, int g, bool zeichnen, int bis, int ab_min, int *oben)
{
    rt_absmass m = rt_abs_mass(g);
    int y = ty, letzt = ty;
    for (int i = 0; i < n; i++) {
        const k_absatz *a = &ab[i];
        if (!a->text || !a->text[0]) continue;
        bool achtung = a->frage && (a->farbe == N_ORANGE || a->farbe == N_GELB) && a->sym == SYM_JAILBREAK;
        if (oben && *oben < 0 && y - ty >= ab_min) *oben = y - ty;
        if (a->frage) { if (zeichnen && y + m.kh + m.zh <= bis) text_gesperrt(tx, y + m.kg + 1, 1, m.kg, achtung ? S_GOLD : S_GRAU2, gross11(a->frage), .14f); y += m.kh; }
        bool hinweis = !a->frage && a->sym;
        int ax = tx + (hinweis ? 32 : 0);
        zeilen z = umbrechen(0, g, a->text, bw - (ax - tx));
        uint32_t tf = hinweis ? (a->farbe == N_ROT ? 0xFFB4AE : a->farbe == N_GRUEN ? S_GRUEN : a->farbe == N_GRAU || a->farbe == N_GRAU2 ? S_TEXT2 : S_GOLD_T) : S_TEXT_W;
        if (zeichnen) {
            if (hinweis && y + m.zh <= bis) symbol(a->sym, tx, y + 4, g + 1, a->farbe == N_GELB || a->farbe == N_ORANGE ? S_GOLD : a->farbe);
            for (int j = 0; j < z.n; j++) if (y + (j + 1) * m.zh <= bis) text(ax, y + g + 1 + j * m.zh, 0, g, tf, z.z[j]);
        }
        if (oben) for (int j = 0; j < z.n && *oben < 0; j++) if (y - ty + j * m.zh >= ab_min) *oben = y - ty + j * m.zh;
        y += z.n * m.zh; letzt = y; y += m.ab;
    }
    return letzt - ty;
}
static int rt_absaetze(int tx, int ty, int bw, const k_absatz *ab, int n, bool zeichnen)   /* wie kasten_absaetze, kleiner (Entwurf 21 px) */
{
    return rt_absaetze_g(tx, ty, bw, ab, n, 21, zeichnen, 1 << 30, 0, NULL);
}
static int rt_text_mind(int bw, const k_absatz *ab, int n) { return rt_absaetze_g(0, 0, bw, ab, n, 18, false, 0, 0, NULL); }   /* Höhe bei der kleinsten Schrift */
/* Text zur markierten Zeile zwischen yy und unten - eine Fassung für ELF und TV-App */
static void rt_text_feld(int tx, int yy, int bw, int unten, const k_absatz *ab, int n, const void *wer)
{
    int platz = unten - yy, g = 21, inhalt = 0;
    while (g > 18 && rt_absaetze_g(tx, 0, bw, ab, n, g, false, 0, 0, NULL) > platz) g--;
    inhalt = rt_absaetze_g(tx, 0, bw, ab, n, g, false, 0, 0, NULL);
    if (inhalt <= 0) return;
#ifdef VORSCHAU   /* vt_texte gibt es nur in der PC-Vorschau (zeichnen.c). Läuft der Text durch, steht er ganz als "~"-Zeilen da - der Browser zeigt ihn ganz (Bildlauf), test/kern/browser_tv.py */
    if (vt_texte && inhalt > platz) for (int i = 0; i < n; i++) { if (ab[i].frage) fprintf(vt_texte, "~%s\n", gross11(ab[i].frage)); if (ab[i].text) fprintf(vt_texte, "~%s\n", ab[i].text); }
#endif
    if (wer != kasten_wer) { kasten_wer = wer; kasten_seit = SDL_GetTicks(); }
    if (platz < 34) {   /* LS4: Notfall - eine Zeile Laufschrift mit allen Absätzen */
        const char *lt = "";
        for (int i = 0; i < n; i++) { if (!ab[i].text || !ab[i].text[0]) continue; lt = VERB(fa, lt, lt[0] ? "   ·   " : "", ab[i].frage ? VERB(fa, gross11(ab[i].frage), ": ") : "", ab[i].text); }
        int ly = (platz >= 26 ? yy : unten - 26) + 21, tw = textbreite(0, 21, lt);
        int lo = tw > bw ? lauf_versatz(kasten_seit, tw - bw + 20, 90, 1500) : 0;
        clip_x0 = tx; clip_x1 = tx + bw; text(tx - lo, ly, 0, 21, S_TEXT_W, lt); clip_x0 = 0; clip_x1 = 1 << 30;
        return;
    }
    if (inhalt <= platz) { rt_absaetze_g(tx, yy, bw, ab, n, g, true, 1 << 30, 0, NULL); return; }
    int weg = -1; rt_absaetze_g(tx, 0, bw, ab, n, g, false, 0, inhalt - platz, &weg);   /* Halt am Ende: oben beginnt eine ganze Zeile */
    if (weg < 0) weg = inhalt - platz;
    int off = lauf_versatz(kasten_seit, weg, 28, 3000);
    clip_y0 = yy; clip_y1 = unten;
    rt_absaetze_g(tx, yy - off, bw, ab, n, g, true, off == 0 ? unten : 1 << 30, 0, NULL);
    clip_y0 = 0; clip_y1 = 1 << 30;
}
/* NEU 2.0 (wie 1.9 app.c al_kasten_daten "rb": Bild des Eintrags, sonst des Blocks): Bild der markierten Zeile für die Info-Karte - nur, wenn sie
 * wirklich eins hat (Kennung da, nicht als fehlend gemerkt, keine Aufnahme - Regel 26.12. "nie eine Aufnahme als Titelbild"); sonst NULL = das
 * Kachelbild. Damit zeigen z. B. Programmdateien unter Weiteres -> Programme und Spiele unter Weiteres -> Spielstände ihr eigenes Bild.
 * Dieselbe Regel für TV-App und Browser (fern_tv.h fd_reiter "info.zi"). */
static const eintrag *rt_info_bild(const kasten_d *d)
{
    const eintrag *f = d ? d->bild : NULL;
    if (!f || f == &RESTE_ZEILE) return NULL;
    const char *kb = bild_kennung(f);
    if (!kb || !kb[0] || bild_fehlt(kb) || !strncmp(kb, "AUF", 3) || !strncmp(kb, "AUB", 3)) return NULL;
    /* Bild muss sich laden lassen (Größe wie in breitbild11: RT_IB_H - 32) - sonst stünden Buchstaben statt des Kachelbilds da
     * (PC-Vorschau: Trophäen-Gesamtzähler zeigte "TR"); solange es auf der PS5 noch lädt, steht kurz das Kachelbild */
    if (!kachelbild(f, RT_IB_H - 32)) return NULL;
    return f;
}
/* F-058 (da_Chris86 30.12.2026 15:33: "wieso hat Anno 1800 Console Edition auf einmal das Titelbild von Forza Horizon genauso wie Need for Speed?"):
 * hat die markierte Zeile kein eigenes Bild, zeigte die Karte unter Weiteres (Spielstände, Trophäen - viele Spiele in einer Kachel) das Bild der
 * Kachel, also das eines ANDEREN Spiels (des größten). Dort jetzt das Symbol des Bereichs, wie auf der Backup-Seite (sicherung_seite.c k_sym).
 * Unter Spiele und Medien bleibt es das Bild der Kachel - es gehört zu demselben Titel. Auch für TV-App und Browser (fern_tv.h). */
static const eintrag *rt_info_ersatz(const ktitel *t) { return t->reiter == REITER_WEITERES ? NULL : rt_bild(t); }
/* NEU 2.0 (wie 1.9 app.c Kasten "67 Byte · M.2-SSD", Zeilen mit Ort-Kästchen): Größe und Ort der markierten Zeile - auch unter Weiteres */
static const char *rt_info_ort(int k)
{
    if (AL.n <= 0 || al_b < 0 || al_b >= AL.n || AL.bl[al_b].kopf == &RESTE_ZEILE) return NULL;
    int b = rt_block >= 0 ? rt_block : al_b, t = rt_block >= 0 ? (al_t < 0 ? 0 : al_t) : -1;
    if (b < 0 || b >= AL.n) return NULL;
    const kblock *bl = &AL.bl[b];
    if (t >= bl->teile.n) return NULL;
    const char *o = t >= 0 ? ort_lang(anzeige_ort(bl->teile.e[t])) : bl->teile.n == 1 ? ort_lang(anzeige_ort(bl->teile.e[0])) : al_orte(b);
    const char *gr = rt_zeile_groesse(b, t);
    (void)k;
    return VERB(fa, gr && gr[0] && strcmp(gr, "–") ? gr : "", gr && gr[0] && strcmp(gr, "–") && o && o[0] ? " · " : "", o ? o : "");
}
/* NEU 2.0 (ui_loesch 27.12.2026, Befund LS6 - Entscheidung Hauptsitzung "wie 1.9"): der Ampel-Satz zur markierten Zeile ("Es geht nichts
 * verloren" / "Danach: neu installieren" / "Danach endgültig weg" / "Gesperrte Einträge bleiben immer", al_status) steht wieder als fester
 * farbiger Statuskasten unten in der Info-Karte wie 1.9 (app.c kasten_zeichnen) - in der Zeilenliste über dem Kasten "Alles von diesem Spiel",
 * im Raster ganz unten. Vorher lief er als erste Zeile im Text mit (rt_info_ergaenzen, entfällt). Gezeichnet bis "unten"; Rückgabe: Höhe. */
static int rt_statuskasten(int tx, int unten, int bw, int art, const char *st, bool zeichnen)
{
    if (!art || !st || !st[0]) return 0;
    passend sp = einpassen(0, 21, 21, 18, st, bw - 32 - 36, 3); sp.lh = sp.gr + 6;
    int sh = 28 + sp.z.n * sp.lh, sy = unten - sh;
    if (!zeichnen) return sh;
    uint32_t sf = S_TEXT2; const float *sy_ = SYM_HAKEN; uint32_t ic = S_GRUEN;
    if (art == 1) gruen11(tx, sy, bw, sh, 14);
    else if (art == 2) { gold11(tx, sy, bw, sh, 14, 1); sy_ = SYM_NEU; ic = S_GOLD; sf = S_GOLD_T; }
    else if (art == 3) { flaeche f = { false, V2(135, N_ROT, .22f, 0x2A0D0D, .55f), N_ROT, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = SYM_WARNUNG; ic = N_ROT; sf = 0xFFD0CE; }
    else { flaeche f = { false, V1(0xFFFFFF, .045f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = art == 5 ? SYM_INFO : SYM_SCHLOSS; ic = S_GRAU; }
    symbol(sy_, tx + 14, sy + sh / 2 - 12, 24, ic);
    for (int i = 0; i < sp.z.n; i++) text(tx + 14 + 24 + 12, sy + 14 + sp.gr - 2 + i * sp.lh, 0, sp.gr, sf, sp.z.z[i]);
    return sh;
}
static void rt_info_karte(int x, int y, int w, int h, int k, bool raster)
{
    karte11(x, y, w, h, 20);
    const ktitel *t = &RT.t[rt_offen];
    int tx = x + 28, bw = w - 56, iy = y + 26, ih = raster ? bw * 9 / 16 : RT_IB_H, unten = y + h - 26;   /* E-2712-20: Bild klein, Name daneben; im Raster groß (die Aufnahme selbst) */
    eintrag *mk = al_markiert(); int mkk = mk && mk->Kat > 0 ? mk->Kat : k;
    kasten_d d; memset(&d, 0, sizeof d); al_kasten_daten(w, mkk, &d);
    int tk = t->reiter == REITER_WEITERES ? t->kat : t->reiter == REITER_MEDIEN ? 6 : 1;
    /* ---- Befund LS4 (ui_loesch 27.12.2026): erst alle Höhen, dann zeichnen. Der Text zur markierten Zeile fällt nie mehr ganz weg (vorher
     * "if (platz < 34) return;"): reicht der Platz nicht, entfallen zuerst Kennung/Ort, Herkunft, Aufteilung, dann Überschrift und Größe·Ort der
     * Zeile; reicht es dann noch nicht, läuft der Text als eine Zeile durch (Laufschrift). */
    int az = raster ? 0 : rt_alles_zustand(t), ahs = 30, aux = tx + 14 + ahs + 14, aub = bw - (aux - tx) - 14, sh_a = 0;
    passend asp; memset(&asp, 0, sizeof asp);
    if (!raster) { asp = einpassen(0, 19, 19, 16, rt_alles_unter(t), aub, 3); asp.lh = asp.gr + 5; sh_a = 16 + 24 + 6 + asp.z.n * asp.lh + 12; }
    int sy_a = unten - sh_a, unten_s = raster ? unten : sy_a - 18;   /* Kasten "Alles …" ganz unten, der Statuskasten darüber */
    int sh_s = rt_statuskasten(tx, unten_s, bw, d.st_art, d.st, false);
    int text_unten = sh_s ? unten_s - sh_s - 18 : unten_s;
    const char *nm = raster ? rt_markiert_name(k) : t->name;
    passend tp = einpassen(3, 30, 30, 22, nm, bw, 2); tp.lh = tp.gr + 6;
    int kh = raster ? ih + 16 + tp.z.n * tp.lh + 4 + 34 : ih + 14;   /* Höhe des Kopfs: im Raster Name und Größe unter dem Bild, sonst darauf */
    const char *au = raster ? "" : rt_aufteilung(t), *hk = raster ? NULL : rt_herkunft(t), *ko = "";
    passend ap; memset(&ap, 0, sizeof ap);
    if (au[0]) { ap = einpassen(0, 19, 19, 16, au, bw, 2); ap.lh = ap.gr + 7; }
    if (!raster) { const char *kn = rt_kennungen(t), *ort = rt_ort_text(t); ko = VERB(fa, kn, kn[0] && ort && ort[0] ? " · " : "", ort ? ort : ""); }
    const char *zn = raster ? NULL : rt_info_zn(k, &d);   /* steht der Name schon im Text darunter, keine eigene Überschrift */
    const char *zo = raster ? NULL : rt_info_ort(k);      /* NEU 2.0 (1.9: "67 Byte · M.2-SSD"): Größe und Ort der markierten Zeile */
    int mind = rt_text_mind(bw, d.ab, d.n), min_t = mind > 0 ? 34 : 0;
    #define RT_IK_OBEN (iy + kh + (au[0] ? ap.z.n * ap.lh + 10 : 0) + (ko[0] ? 30 : 0) + (zn ? 42 : 0) + (zo && zo[0] ? 32 : 0))
    /* E-2712-20: passt der Text auch in der kleinsten Schrift nicht, machen der Reihe nach Platz: Größe·Ort der Zeile (steht rechts in der Zeile),
     * Kennung/Ort, Aufteilung. Im Notfall (nicht einmal 34 Punkte) auch die Überschrift */
    if (RT_IK_OBEN + mind > text_unten) zo = NULL;
    if (RT_IK_OBEN + mind > text_unten) ko = "";
    if (RT_IK_OBEN + mind > text_unten && au[0] && ap.z.n > 1) { ap = einpassen(0, 19, 19, 16, au, bw, 1); ap.lh = ap.gr + 7; }   /* erst eine Zeile ("…") */
    if (RT_IK_OBEN + mind > text_unten) au = "";
    if (RT_IK_OBEN + min_t > text_unten) zn = NULL;
    #undef RT_IK_OBEN
    /* ---- zeichnen */
    SDL_Surface *ab = raster && mk ? aufn_bild_breit(mk, bw) : NULL;
    if (ab) { flaeche fd = { false, V1(0x0D1119, .92f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(tx, iy, bw, ih, 18, &fd); surf_rund(ab, tx, iy, bw, bw * 9 / 16, 18); }
    else {
        if (!raster && tk != 7) leuchten(tx, iy, bw, ih, 18, 26, S_TUERKIS, .22f);
        const eintrag *rib = raster ? NULL : rt_info_bild(&d);   /* NEU 2.0: Bild der markierten Zeile, wenn sie eins hat (1.9 "rb") */
        int br = breitbild11(tx, iy, bw, ih, raster && mk ? mk : rib ? rib : rt_info_ersatz(t), raster ? 4 : tk, t->name);
        if (!raster) rt_ib_text(tx, iy, bw, br != 0, nm, rt_zusammen(t, rt_offen), hk);   /* "152,3 GB zusammen" (Vorlage 26.12.2026); Herkunft gut sichtbar als Schild (da_Chris86 13:55: damit sich beim Löschen niemand wundert) */
    }
    int yy = iy + kh;
    if (raster) {
        for (int i = 0; i < tp.z.n; i++) text(tx, iy + ih + 16 + tp.gr - 2 + i * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
        text_passend(tx, yy - 12, 0, 22, 18, S_GRAU, rt_info_au(&d, mk), bw);
    } else {
        if (au[0]) {   /* Aufteilung je Bereich */
            for (int i = 0; i < ap.z.n; i++) text(tx, yy + ap.gr + i * ap.lh, 0, ap.gr, S_GRAU, ap.z.z[i]);
            yy += ap.z.n * ap.lh + 10;
        }
        if (ko[0]) { text_passend(tx, yy + 20, 0, 19, 16, S_GRAU2, ko, bw); yy += 30; }
    }
    if (!raster) {   /* NEU 2.0 (Vorlage): Kasten "Alles von diesem Spiel wählen" mit dem Haken, wie △ ihn setzen würde - ganz unten */
        flaeche f = { false, V1(0x36D4DC, .07f), S_TUERKIS, .75f, .75f, 2, 0, 0 }; flaeche_zeichnen(tx, sy_a, bw, sh_a, 14, &f);
        rt_haken(tx + 14, sy_a + 16, ahs, az < 0 ? 0 : az, az < 0, false);
        text_passend(aux, sy_a + 16 + 22, 1, 20, 16, S_TEXT_W, rt_alles_titel(t), aub);
        for (int i = 0; i < asp.z.n; i++) text(aux, sy_a + 16 + 24 + 6 + asp.gr - 2 + i * asp.lh, 0, asp.gr, S_TEXT2, asp.z.z[i]);
    }
    rt_statuskasten(tx, unten_s, bw, d.st_art, d.st, true);
    unten = text_unten;
    /* markierte Zeile: ihr Name als Überschrift, darunter was gelöscht wird und was danach passiert */
    if (zn) { text_passend_satz(tx, yy + 30, 1, 22, 18, S_TEXT_W, zn, bw); yy += 42; }   /* das Konto steht schon in der Zeile */
    if (zo && zo[0]) { text_passend(tx, yy + 22, 0, 20, 16, S_GRAU, zo, bw); yy += 32; }
    rt_text_feld(tx, yy, bw, unten, d.ab, d.n, d.wer);
}
static void rt_seite_offen(int y0, int ph, int k)
{
    rt_teil_pruefen();
    int lx = R11_X, lw = 500, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    bool raster = rt_block >= 0 && rt_block < AL.n && rt_block_kat(rt_block, k) == 4;
    rt_info_karte(lx, y0, lw, ph, k, raster);
    karte11(rx, y0, rw, ph, 20);
    if (raster) rt_aufn_raster(rx, y0, rw, ph, k); else rt_zeilen_liste(rx, y0, rw, ph, k);
}
