/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Auswahl.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.3): Auswahl nach Entwurf 2
 * Links die Bereiche, in der Mitte die Einträge als Blöcke (eine Kachel mit allem, was dazugehört - zugeklappt mit Gesamtgröße; der
 * markierte Block ist aufgeklappt), rechts der Kasten zum markierten Eintrag, unten die Auswahl-Leiste. Größte zuerst oder A–Z
 * (Optionen). Was gelöscht wird, entscheidet weiter jede einzelne Zeile (ablauf_eintrag_setzen) - die Blöcke sind nur Anzeige
 * (kern_bloecke, Arbeitsplan 2.6). Gezählt werden überall Einträge (Zeilen), wie in der Zusammenfassung vor dem Löschen.
 * Abweichung vom Entwurf (eigene Entscheidung, 05.11.2026): der Kopf eines Blocks ist zweizeilig (oben der Name, darunter "3 Teile" bzw.
 * was es ist und das Schildchen) - in einer Zeile blieben für lange Spielnamen nur 175 Pixel. */
static eintrag RESTE_ZEILE;                 /* Kopf des Blocks "Reste" - wird nie gelöscht, steht nur für seine Teile */
/* Codex-Prüfung 98 (P1): in die Sammelzeile "Reste" kommt nur wirklich Harmloses - was rot ist, nur einzeln geht oder eine PKG-Datei ist
 * (z. B. ein Ordner "Temporäre Dateien", in dem PS5 Cleanup nicht nach PKG-Dateien suchen konnte), bleibt eine eigene Zeile */
static bool ist_rest(const eintrag *f) { return (f->Art == ART_REST || f->Art == ART_TR_LISTE_REST || f->Art == ART_GALERIE_REST) && !f->Rot && !f->NurEinzeln && !f->Paket && !f->PkgOffen; }
static int sortierung = SORT_GROESSTE;      /* da_Chris86 04.11.2026 17:04: Standard "größte zuerst", A–Z im Options-Menü */
static struct { int k, funde_n, hg, sort, fnr; void *funde_e; arena *a; kblock *bl; int n; } AL = { .k = -1 };   /* NEU 1.2: fnr = K->FUNDE_NR */
static int al_b = 0, al_t = -1, al_py = 0;  /* Markierung: Block, Teil (-1 = Kopf); Bildlauf in Pixeln */
/* NEU 2.0 (N4, kacheln.c): Reiter Spiele/Medien/Weiteres mit Kacheln je Titel; rt_offen >= 0 = diese Kachel ist als Liste geöffnet */
static struct { arena *a; ktitel *t; int n, reiter, funde_n, fnr, hg, sort; void *funde_e; long long *netto; } RT = { .reiter = -1 };   /* NEU 2.0: netto = Größe je Kachel ohne Gesperrtes (kacheln.c rt_ordnen) */
static int rt_reiter = 0, rt_fokus = 0, rt_offen = -1, rt_py = 0;
static void version_kopf11(int xl, int xr, int cy); static void rt_ordnen(void); static void schirm_kacheln(void); static void al_ordnen_titel(void); static void rt_reiterleiste(int ty, int th);
static int rt_block = -1;   /* NEU 2.0 (N7): in der geöffneten Kachel der geöffnete Teil (z. B. Aufnahmen), -1 = keiner */
static const kblock *al_titel_bl; static int al_titel_offen = -1;   /* Prüfung 748 P2-4: AL ist für diese Kachel gebaut (kacheln.c al_ordnen_titel) */
static void rt_teile_mitte(int lx, int y0, int lw, int ph, int k); static bool rt_aufklappbar(int b); static const char *rt_seite_text; static bool al_zeile_alle(int b); static int al_klapp(int b); static int rt_alles_zustand(const ktitel *t);
static void rt_seite_offen(int y0, int ph, int k); static int rt_reiter_ende = 0;   /* NEU 2.0 (Spez 26.12.2026, kacheln.c) */
static bool rt_sich_eigen(int b); static const char *rt_konten(void *const *e, int n, int kat); static const char *rt_herkunft(const ktitel *t); static const char *rt_teile_kurz(const kblock *bl);
static const char *rt_gewaehlt_text(void);   /* NEU 2.0 (Vorlage 26.12.2026, kacheln.c): Fußleiste "Gewählt: …" */
static bool al_mehr(int b) { return b >= 0 && b < AL.n && AL.bl[b].teile.n > 1; }
static eintrag *al_markiert(void)
{
    if (AL.n <= 0 || al_b < 0 || al_b >= AL.n) return NULL;
    return al_t < 0 || !al_mehr(al_b) ? AL.bl[al_b].kopf : AL.bl[al_b].teile.e[al_t];
}
/* Blöcke des Bereichs k; Harmloses ("es geht nichts verloren") als ein Block "Reste" ganz unten (ab zwei, nie bei Spielen und
 * Jailbreak - wie bis 1.0.7). Der markierte Eintrag bleibt beim Umsortieren markiert. */
/* NEU 1.9 (da_Chris86 13.12.2026: "29 Einträge · 48,2 GB · größte zuerst"): Größe aller Einträge des Reiters für die Zeile über der Liste.
 * "" solange noch nichts gezählt ist; "mind. …", solange Größen fehlen oder gekappt sind (wie in der Übersicht). */
static const char *bereich_groesse_text(arena *ar, const kblock *b, int nb)   /* Prüfung 676: aus den Blöcken, die Liste/Browser schon haben */
{
    long long s = 0; bool alle = true, kap = false, eins = false;
    for (int i = 0; i < nb; i++) { if (!b[i].groesse_da) alle = false; else { s += b[i].bytes; eins = true; } if (b[i].gekappt) kap = true; }
    if (!eins) return "";
    return VERB(ar, (!alle || kap) ? T("mind. ", "min. ") : "", kern_groesse_text(ar, s));
}
static int bloecke_holen(arena *ar, int k, int sort, kblock **aus)   /* NEU 1.0.9: aus al_ordnen (auch für den Browser) */
{
    kblock *bl = NULL; int nb = kern_bloecke(K, ar, k, sort, &bl), nr = 0;
#define ALS_REST(x) (k != 1 && k != 7 && (x)->teile.n == 1 && ist_rest((x)->kopf))
    for (int b = 0; b < nb; b++) if (ALS_REST(&bl[b])) nr++;
    if (nr >= 2) {
        kblock *neu = a_hole(ar, sizeof(kblock) * (size_t)(nb - nr + 1));
        kblock r; memset(&r, 0, sizeof r); r.kopf = &RESTE_ZEILE; r.groesse_da = true; r.name = T("Reste", "Leftovers");
        int n = 0;
        for (int b = 0; b < nb; b++) {
            if (!ALS_REST(&bl[b])) { neu[n++] = bl[b]; continue; }
            pl_add(ar, &r.teile, bl[b].kopf);
            if (!bl[b].groesse_da) r.groesse_da = false; else r.bytes += bl[b].bytes;
            if (bl[b].gekappt) r.gekappt = true;
        }
        neu[n++] = r; bl = neu; nb = n;
    }
#undef ALS_REST
    *aus = bl; return nb;
}
static void al_ordnen(int k)
{
    if (k == AL.k && AL.funde_n == K->Funde.n && AL.funde_e == (void *)K->Funde.e && AL.fnr == K->FUNDE_NR && AL.hg == A.hg_n && AL.sort == sortierung) return;
    const eintrag *merk = k == AL.k ? al_markiert() : NULL;
    /* Codex-Prüfung 99 (P2): der erste Teil eines Blocks ist oft derselbe Eintrag wie sein Kopf. War eine Teilzeile markiert, bleibt es eine
     * Teilzeile - bisher sprang die Markierung beim Umsortieren (Größen fertig gezählt, Reihenfolge geändert) auf den Kopf, und ✕ hakte
     * dann den ganzen Block an statt des einen Teils */
    const bool merk_teil = merk && al_t >= 0 && al_mehr(al_b);
    if (k != AL.k) { al_b = 0; al_t = -1; al_py = 0; }
    if (AL.a) arena_frei(AL.a);
    AL.a = arena_neu();
    kblock *bl = NULL; int nb = bloecke_holen(AL.a, k, sortierung, &bl);
    AL.bl = bl; AL.n = nb; AL.k = k; AL.funde_n = K->Funde.n; AL.funde_e = (void *)K->Funde.e; AL.fnr = K->FUNDE_NR; AL.hg = A.hg_n; AL.sort = sortierung;
    al_titel_bl = NULL;   /* Prüfung 748 P2-4: AL gehört jetzt zu keiner Kachel */
    if (merk) {
        bool da = false;
        for (int b = 0; b < AL.n && !da; b++) {
            if (!merk_teil && AL.bl[b].kopf == merk) { al_b = b; al_t = -1; da = true; break; }
            for (int t = 0; t < AL.bl[b].teile.n; t++) if (AL.bl[b].teile.e[t] == merk) { al_b = b; al_t = t; da = true; break; }
        }
        for (int b = 0; b < AL.n && !da; b++) if (AL.bl[b].kopf == merk) { al_b = b; al_t = -1; da = true; }   /* als Teil nicht mehr da: sein Block */
    }
    if (al_b >= AL.n) { al_b = AL.n > 0 ? AL.n - 1 : 0; al_t = -1; }
    if (!al_mehr(al_b) || al_t >= AL.bl[al_b].teile.n) al_t = -1;
}
/* Zeilen der Liste: jeder Block mit seinem Kopf (68 Pixel), der markierte Block (nur in der Liste) dazu mit allen Teilen (je 48).
 * y/h in Pixeln, mit dem Rand des Blocks; zwischen den Blöcken 8 Pixel. */
#define AL_KOPF 86   /* 1.1 (Entwurf): Bild 76 + 2 x 5 */
#define AL_TEIL 46   /* 1.1 (Entwurf): Haken 42 + 2 x 2 */
#define AL_WARN 74   /* 1.1 (Entwurf 2b): Warnung unter einer angehakten Zeile */
static const char *al_warnung(int b);
static const char *al_warnung_e(const eintrag *e);   /* NEU 2.0: Warnung zu einem Eintrag (weiter unten) */
typedef struct { int b, t, y, h; } al_zeile;
static int al_zeilen(al_zeile *z)
{
    int n = 0, y = 0;
    for (int b = 0; b < AL.n; b++) {
        bool auf = fokus_zone == 1 && b == al_b && al_mehr(b);
        int hk = AL_KOPF + (al_warnung(b) ? AL_WARN : 0);
        z[n++] = (al_zeile){ b, -1, y, hk }; y += hk;
        if (auf) for (int t = 0; t < AL.bl[b].teile.n; t++) { z[n++] = (al_zeile){ b, t, y, AL_TEIL }; y += AL_TEIL; }
        y += 3;
    }
    return n;
}
static int al_zustand(int b)   /* Haken des Blocks: 0 nichts, 1 teilweise, 2 alles gewählt */
{
    int w = 0, m = 0; const char *g;
    for (int i = 0; i < AL.bl[b].teile.n; i++) { eintrag *f = AL.bl[b].teile.e[i]; if (ablauf_eintrag_gesperrt(&A, f, &g)) continue; m++; if (f->Wahl) w++; }
    return w == 0 ? 0 : w == m ? 2 : 1;
}
static bool eintrag_warnung(const eintrag *f)   /* Hinweis beim Anhaken: Jailbreak-Einstieg, gehört zu einem anderen Programm, Achtung */
{
    /* NEU 1.0.6 (da_Chris86 29.10.2026 07:28): beim Anwählen eines Jailbreak-Einstiegs deutlich warnen */
    if (!f) return false;
    if (f->Jailbreak) kurz(kern_jb_warnung(fa, (eintrag *)f));
    else if (f->BezugWarnung) kurz(f->BezugWarnung);   /* NEU 1.3: Elf Launcher - gehört zu WK Store */
    else if (f->Achtung) kurz(VERB(fa, T("Achtung: ", "Caution: "), f->Achtung));   /* NEU 1.9 (GitHub #9) */
    else return false;
    hinweis_dauer(8000); return true;
}
static void eintrag_umschalten(eintrag *f)
{
    const char *g;
    if (ablauf_eintrag_gesperrt(&A, f, &g)) { kurz(g ? g : T("Nicht wählbar.", "Not selectable.")); return; }
    bool vorher = f->Wahl;
    ablauf_eintrag_setzen(&A, f, !f->Wahl);
    if (!vorher && f->Wahl && eintrag_warnung(f)) return;
    if (vorher && !f->Wahl && f->Achtung) hinweis_bis = 0;
    else if (vorher && !f->Wahl && f->BezugWarnung) hinweis_bis = 0;
    else if (vorher && !f->Wahl && f->Jailbreak) hinweis_bis = 0;   /* da_Chris86 29.10.2026 (Fernsehtest): abgewählt - Warnung sofort weg */
}
/* Teile, die ✕ auf dem Kopf nicht mit anhakt: was endgültig weg ist oder nur einzeln geht (wie bei "ganzen Bereich wählen").
 * NEU 1.3 (21.11.2026): die Regel steht jetzt im Kern (kern/ablauf.c ablauf_block_nur_einzeln, ablauf_block_setzen) - derselbe Wortlaut,
 * damit der Test der Löschliste je Auswahlweg genau das prüft, was Fernseher und Browser tun */
static bool nur_einzeln_teil(int b, const eintrag *f) { (void)b; return ablauf_block_nur_einzeln(f); }
/* ✕ auf dem Kopf eines Blocks: alle anderen Teile an bzw. aus. Abwählen nimmt alles raus. Bei den Resten geht alles. */
static void block_setzen_p(const pliste *p, bool reste, bool browser)   /* NEU 1.0.9: aus al_block_setzen (auch für den Browser) */
{
    if (p->n == 1 && !reste) { eintrag_umschalten(p->e[0]); return; }
    if (!ablauf_block_setzen(&A, p))
        kurz(browser ? T("Diese Teile nur einzeln anhaken: den Block aufklappen und einzeln wählen.", "Tick these parts one by one: open the block and select them individually.")
                     : rt_offen >= 0 ? T("Diese Teile nur einzeln anhaken: den Teil mit ✕ öffnen, dann einzeln wählen.", "Tick these parts one by one: open the part with ✕, then choose individually.")
                     : T("Diese Teile nur einzeln anhaken: mit ↓ in den Block, dann ✕.", "Tick these parts one by one: ↓ into the block, then ✕."));
}
static void al_block_setzen(int b) { block_setzen_p(&AL.bl[b].teile, AL.bl[b].kopf == &RESTE_ZEILE, false); }
static void al_schritt(int d)
{
    if (AL.n <= 0) return;
    if (d > 0) {
        if (al_mehr(al_b) && al_t < AL.bl[al_b].teile.n - 1) al_t++;   /* in den Block hinein bzw. zum nächsten Teil */
        else if (al_b < AL.n - 1) { al_b++; al_t = -1; }
    } else {
        if (al_t >= 0) al_t--;                                           /* vom ersten Teil zurück auf den Kopf */
        else if (al_b > 0) { al_b--; al_t = -1; }
    }
}
/* ---- kleine Bausteine der Auswahl */
static const char *ohne_ort_vorne(const char *t)
{
    for (int o = ORT_M2; o <= ORT_USB_LAUFWERK; o++) { const char *v = kern_ort_vorsatz(o); if (v && v[0] && txt_beginnt(t, v)) return t + strlen(v); }
    return t;
}
/* F8 (da_Chris86s Bilder vom 04.11.2026): die Kachel eines ShadowMount-Spiels liegt intern - "M.2" gehört nur zur Zeile der Spieldatei */
static int anzeige_ort(const eintrag *f) { return f->Quelle && f->Quelle[0] && !f->SmDatei ? ORT_INTERN : f->Ort; }
/* NEU 1.8 (Prüfung 665 P3-1): "Speicher danach" - die Größe einer Zeile ihrem Speicher zurechnen; der App-Datenspeicher einer Spieldatei
 * (in der Größe der Zeile enthalten) liegt immer intern */
static void weg_zurechnen(long long weg[4], const eintrag *f, long long bytes)
{
    int o = anzeige_ort(f); if (o < 0 || o > 3) return;
    long long ad = o != ORT_INTERN ? kern_app_daten_bytes(K, f) : 0;
    if (ad > bytes) ad = bytes;
    weg[o] += bytes - ad; weg[ORT_INTERN] += ad;
}
static const char *ort_kurz(int o) { return o == ORT_M2 ? "M.2" : o == ORT_ERW ? T("Erweiterter Speicher", "Extended storage") : o == ORT_USB_LAUFWERK ? "USB" : ""; }
static const char *al_name(const eintrag *f) { const char *n = kern_name(fa, f); return n && n[0] ? n : ohne_ort_vorne(kern_zeile_anzeige(fa, f)); }
/* Was nach "Name – " in der Zeile steht ("Grand Theft Auto V – Spielstände" -> "Spielstände"); NULL = die Zeile fängt nicht so an */
static const char *nach_name(const char *z, const char *n)
{
    size_t l = n ? strlen(n) : 0, s = strlen(" – ");
    if (l && !strncmp(z, n, l) && !strncmp(z + l, " – ", s) && z[l + s]) return z + l + s;
    return NULL;
}
/* Zeile eines Teils ohne den Namen des Blocks und ohne den "Jailbreak-Start: …", der schon am Kopf steht */
static const char *kopf_kurz(const eintrag *f, const char *block);
/* NEU 2.0 (Prüfungen 744 P3-3, 745 P3-1/P3-2): der Abschnitt " – Jailbreak-Start: …" des Kopfs fällt in einer Zeile des Blocks weg - auch
 * wenn dahinter " – Konto N" bzw. der Kontoname steht (am Kopf, am Teil oder an beiden). Für Fernseher (teil_name) und Browser gleich. */
static const char *ohne_kopf_jb(const eintrag *kopf, const char *z)
{
    const char *js = T(" – Jailbreak-Start", " – jailbreak start");
    const char *kz = kopf ? ohne_ort_vorne(kern_zeile(fa, kopf)) : NULL, *p = kz ? strstr(kz, js) : NULL, *q = z ? strstr(z, js) : NULL;
    if (!p || !q || q <= z) return z;
    const char *e = strstr(p + strlen(js), " – ");
    size_t l = e ? (size_t)(e - p) : strlen(p);
    if (strncmp(q, p, l) != 0 || (q[l] && strncmp(q + l, " – ", strlen(" – ")) != 0)) return z;
    return VERB(fa, a_kopie_n(fa, z, (size_t)(q - z)), q + l);
}
static const char *teil_name(int b, const eintrag *f)
{
    const char *kk = f == AL.bl[b].kopf ? kopf_kurz(f, AL.bl[b].name) : NULL;   /* NEU 1.0.10 (13.11.2026): Spieldatei ohne Kachel als Kopf */
    if (kk) return kk;
    const char *z = ohne_ort_vorne(kern_zeile_anzeige(fa, f)), *r = nach_name(z, AL.bl[b].name);
    if (r) z = r;
    return ohne_kopf_jb(AL.bl[b].kopf, z);
}
/* im Bereich Jailbreak steht in jeder Zeile "Jailbreak-Start: …" - dort reicht der Weg selbst ("Y2JB (YouTube)"), der Bereich sagt den Rest */
static const char *ohne_jb_start(const char *t, int k)
{
    if (k != 7) return t;
    const char *v = T("Jailbreak-Start: ", "jailbreak start: ");
    return r_r(fa, txt_beginnt(t, v) ? t + strlen(v) : t, T(" – Jailbreak-Start: ", " – jailbreak start: "), " – ");
}
static const char *schild_text(const eintrag *f, int k)
{
    if (k != 7 || f->Art != ART_JAILBREAK) return kern_folge_kurz(f);
    /* NEU 1.3: hat der Kern für diesen Teil eines Einstiegs einen eigenen kurzen Satz (die Ordner von WK Store: "gehört zu WK Store",
     * "endgültig weg"), steht der da - sonst wie bisher "neu einrichten" */
    const char *kz = kern_folge_kurz(f);
    return strcmp(kz, T("Jailbreak neu einrichten", "set up jailbreak again")) != 0 ? kz : T("neu einrichten", "set up again");
}
/* Name und Zusatz einer Zeile für die zweizeilige Anzeige ("Grand Theft Auto V" / "Spielstände"):
 * - "Name – Zusatz" (der Name kommt aus dem Kern, kern_name)
 * - "Aufnahmen von Name (ID): 1 Screenshot" -> Name / "1 Screenshot"
 * - "Kurzer Vorsatz: Rest" (Fake-Lizenz, App-Daten ohne App, Kachel ohne Spiel, Spieldatei ohne Kachel ...) -> Rest / Vorsatz
 * Sonst die ganze Zeile als Name, ohne Zusatz. */
static void zeile_teilen(const eintrag *f, int k, const char **name, const char **was)
{
    const char *z = ohne_ort_vorne(kern_zeile_anzeige(fa, f)), *n = al_name(f), *r = nach_name(z, n);
    *name = z; *was = "";
    if (r) { *name = n; *was = ohne_jb_start(r, k); return; }
    const char *v = T("Aufnahmen von ", "Captures of "), *e = strstr(z, "): ");
    if (txt_beginnt(z, v) && e) {
        const char *p = e; while (p > z && *p != '(') p--;
        if (p > z + strlen(v) + 1 && p[-1] == ' ') { *name = a_kopie_n(fa, z + strlen(v), (size_t)(p - 1 - (z + strlen(v)))); *was = e + 3; return; }
    }
    const char *d = strstr(z, ": ");
    /* NEU 1.1 (PS5-Test da_Chris86 17.11.2026: "Fallout: New Vegas – Spieldateien (Playden)" wurde zu "New Vegas – Spieldateien" / "Fallout"):
     * steht vor dem ersten " – " genau der Name eines anderen Eintrags mit derselben Kennung (Kachel, Spiel), ist es "Name – Zusatz" und kein
     * "Vorsatz: Rest" - für jeden Namen mit Doppelpunkt, ohne Sonderregel. Nur hier gesucht (Doppelpunkt vor dem " – "), das ist selten. */
    if (d && d - z <= 40 && d[2]) {
        const char *s0 = strstr(z, " – "), *bid = s0 && s0 > d ? bild_kennung(f) : NULL;
        if (bid && bid[0]) {
            size_t l = (size_t)(s0 - z);
            for (int i = 0; i < K->Funde.n; i++) {
                const eintrag *g = K->Funde.e[i]; if (g == f) continue;
                const char *gb = bild_kennung(g); if (!gb || strcmp(gb, bid) != 0) continue;
                const char *gn = kern_name(fa, g);
                if (gn && strlen(gn) == l && !strncmp(gn, z, l) && s0[strlen(" – ")]) { *name = gn; *was = s0 + strlen(" – "); return; }
            }
        }
    }
    if (d && d - z <= 40 && d[2]) {
        const char *s = strstr(z, " – ");
        if (!s || s > d) { *name = d + 2; *was = a_kopie_n(fa, z, (size_t)(d - z)); }
        /* NEU 1.3 (da_Chris86 21.11.2026 15:23, PS5-Test: "CUSA08519 (Red Dead Redemption 2)" / "ps4mount-Daten" neben "Red Dead Redemption 2" /
         * "Spiel"): steht hinter dem Vorsatz "KENNUNG (Name)", ist der Name der Name - wie bei allen anderen Teilen, ohne Kennung. Gilt für jeden
         * Vorsatz (ps4mount-Daten, Web-Zwischenspeicher, Fake-Lizenz ...). Ohne bekannten Namen bleibt die Kennung stehen. */
        if (*name == d + 2) {
            htreffer mk = h_mt(fa, *name, "^[A-Z]{4}\\d{5} \\((.+)\\)$");
            if (mk.ok && strcmp(mk.gr[1], T("Spiel/App unbekannt", "game/app unknown")) != 0 && strcmp(mk.gr[1], T("unbekannter Name", "unknown name")) != 0) *name = mk.gr[1];
        }
        /* NEU 1.0.10 (da_Chris86 13.11.2026 21:04: "man muss nicht nach BlackBox noch die Dateiinfo hinschreiben"): Spieldatei ohne Kachel - in
         * der Liste nur der Name; Ordner und Dateiname in Klammern stehen weiter in der Zeile des Kerns (Protokoll, Info). Sie bleiben nur, wenn
         * zwei Spieldateien desselben Spiels am selben Ort liegen (sonst wären sie nicht zu unterscheiden). */
        if (f->Art == ART_ABBILD && *name == d + 2) {
            bool zwei = false;
            for (int x = 0; x < f->Doppelt.n; x++) { const eintrag *g = f->Doppelt.e[x]; if (g != f && g->Art == ART_ABBILD && g->Ort == f->Ort) zwei = true; }
            const char *kn = kern_name(fa, f); size_t lk = strlen(kn);
            if (!zwei && lk > 0 && !strncmp(*name, kn, lk) && (*name)[lk] == ' ' && (*name)[lk + 1] == '(') {
                const char *rest = *name + lk, *zu = strstr(rest, ") – ");
                size_t lr = strlen(rest);
                if (zu) *name = VERB(fa, kn, zu + 1);                 /* dahinter steht noch etwas (z. B. "– doppelt: ...") */
                else if (lr > 0 && rest[lr - 1] == ')') *name = kn;
            }
        }
    }
}
/* NEU 1.0.10 (PS5-Test 13.11.2026 21:38, Zeile "Spieldatei ohne Kachel: Playd…" abgeschnitten): die Zeile des Kopfs im aufgeklappten Block
 * einer Spieldatei ohne Kachel - der Name steht schon in der Kopfzeile darüber, hier reicht, was es ist */
static const char *kopf_kurz(const eintrag *f, const char *block)
{
    if (!f || f->Art != ART_ABBILD || !block) return NULL;
    const char *nm, *w; zeile_teilen(f, f->Kat, &nm, &w);
    return (w[0] && !strcmp(nm, block)) ? w : NULL;
}
/* NEU 1.1 (Entwurf): Bild eines Eintrags - das Kachelbild, sonst ein Kürzel aus dem Namen auf einer Farbe ("PS5 Cleanup" -> "PC") */
static const char *kuerzel11(const char *n)
{
    static char k[8]; int j = 0; bool neu = true;
    for (const unsigned char *p = (const unsigned char *)(n ? n : ""); *p && j < 2; p++) {
        unsigned char c = *p;
        bool trenn = c == ' ' || c == '_' || c == '-' || c == '.' || c == '(' || c == '[' || c == '/';
        if (trenn) { neu = true; continue; }
        if (neu && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) { k[j++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c); }
        neu = false;
    }
    if (j == 1) {   /* ein Wort: die ersten beiden Buchstaben */
        for (const unsigned char *p = (const unsigned char *)n; *p; p++) if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) {
            const unsigned char *q = p + 1;
            if ((*q >= 'A' && *q <= 'Z') || (*q >= 'a' && *q <= 'z') || (*q >= '0' && *q <= '9')) { k[1] = (char)(*q >= 'a' && *q <= 'z' ? *q - 32 : *q); j = 2; }
            break;
        }
    }
    k[j] = 0;
    return j ? k : "?";
}
static uint32_t kuerzel_farbe11(const char *n, int k)
{
    static const uint32_t F[6] = { 0x1F4FA8, 0x1E3A5F, 0x2A3346, 0x4B3A8F, 0x1F5F57, 0x5A2E6E };
    unsigned h = 5381; for (const char *p = n ? n : ""; *p; p++) h = h * 33 + (unsigned char)*p;
    if (k == 7) return (h & 1) ? 0x7A1F1F : 0x2A3346;
    return F[h % 6];
}
static void bild_kachel11(int x, int y, int s, int r, const eintrag *f, int k, const char *name, float deck)
{
    if (NUR_LOGIK) return;   /* NEU 2.0 (27.12.2026): der Hintergrundteil lädt für sein unsichtbares Bild keine Kachelbilder mehr (TV-App und Browser holen ihre über fern_bilder) */
    /* 97 bis 128: überall dasselbe Bild (RT_BILD11, 128) - sonst lüde die Backup-Seite (117) jedes noch einmal (Prüfung 783 P3-3) */
    SDL_Surface *b = f ? kachelbild(f, s <= 96 ? 76 : s <= 128 ? 128 : s) : NULL;
    if (b) {
        surf_rund(b, x, y, s, s, r);
        if (deck < 1.f) { flaeche d = { false, V1(S_HG, 1.f - deck), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, y, s, s, r, &d); }   /* gesperrt: abgedunkelt */
        return;
    }
    uint32_t c = kuerzel_farbe11(name, k);
    if (deck < 1.f) c = farbmisch(c, S_HG, deck);
    rund(x, y, s, s, r, c);
    const char *kz = kuerzel11(name); int gr = s * 30 / 76; if (gr < 18) gr = 18;
    text_mitte(x + s / 2, y + s / 2 + gr * 36 / 100, 3, gr, deck < 1.f ? farbmisch(0xFFFFFF, S_HG, deck) : 0xFFFFFF, kz);
}
static void usb_kachel11(int x, int y, int s, int r)   /* E-2712-18: Kachel "Programme auf dem USB-Stick" - Symbol statt Bild (auch TV-App) */
{
    if (NUR_LOGIK) return;
    rund(x, y, s, s, r, 0x1F4FA8); symbol(SYM_USB, x + s / 4, y + s / 4, s / 2, 0xFFFFFF);
}
static const char *block_groesse(int b)
{
    const kblock *x = &AL.bl[b];
    return x->groesse_da ? groesse_von(fa, x->bytes, x->gekappt) : "…";
}
static int block_rot(int b) { int n = 0; for (int i = 0; i < AL.bl[b].teile.n; i++) if (kern_ampel(AL.bl[b].teile.e[i]) == AMPEL_ROT) n++; return n; }
/* NEU 1.0.8 (Vorschau 06.11.2026, Block "WebKit Autoloader"): Dateinamen in der Mitte kürzen ("webkit-autolo…er_v0.6.2.elf"), damit Version
 * und Endung sichtbar bleiben - zwei Dateien desselben Tools sahen sonst gleich aus ("webkit-autoloader-…") */
static bool endet_wie_datei(const char *t)
{
    const char *p = strrchr(t, '.');
    if (!p || p == t || !p[1] || strlen(p + 1) > 6) return false;
    for (const char *q = p + 1; *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9'))) return false;
    return true;
}
static const char *kuerzen_mitte(int f, int gr, const char *t, int breite)
{
    int tw = textbreite(f, gr, t), el = textbreite(f, gr, "…");
    if (tw <= breite) return t;
    if (breite - el < 60) return kuerzen(f, gr, t, breite);
    zu_lang("in der Mitte gekürzt", gr, breite, t);
    int platz = breite - el, hinten = platz * 45 / 100, vorne = platz - hinten, b = 0;
    const char *q = t, *kopf = t;
    while (*q) { Glyph *g = glyph(f, gr, cp_naechstes(&q)); b += g ? g->vorschub : 0; if (b > vorne) break; kopf = q; }
    q = t; b = 0;
    while (*q && tw - b > hinten) { Glyph *g = glyph(f, gr, cp_naechstes(&q)); b += g ? g->vorschub : 0; }
    if (q < kopf) q = kopf;
    return VERB(fa, a_kopie_n(fa, t, (size_t)(kopf - t)), "…", q);
}
/* Text in einer Zeile: zu lang -> erst kleiner, in der markierten Zeile dann Laufschrift, sonst "…" (ganz steht er im Kasten rechts).
 * Rückgabe: gezeichnete Breite */
static int name_zeichnen(int x, int y, int f, int gr, int gr_min, uint32_t farbe, const char *t, int breite, bool fok, const void *wer)
{
    if (breite < 20) return 0;
    int g = gr; while (g - 2 >= gr_min && textbreite(f, g, t) > breite) g -= 2;
    int tw = textbreite(f, g, t);
    if (tw <= breite) { text(x, y, f, g, farbe, t); return tw; }
    if (fok) laufschrift(x, y, f, g, farbe, t, breite, wer); else text(x, y, f, g, farbe, endet_wie_datei(t) ? kuerzen_mitte(f, g, t, breite) : kuerzen(f, g, t, breite));
    return breite;
}
/* NEU 2.0 (E-2912-11, da_Chris86 29.12.2026 23:02: "namen sind abgeschnitten, wenn wir die Kacheln nur ein wenig größer machen würden"): Name einer Kachel
 * in höchstens zwei Zeilen. Passt er in eine (Schrift 20 bis 17), bleibt es eine. Bleibt unten nur ein kurzes Wort übrig ("Horizon Forbidden" / "West"),
 * rückt das Wort davor mit nach unten. Passt er auch in zwei Zeilen nicht (lang), endet die zweite mit "…"; markiert läuft sie durch.
 * Browser: kachelName in fern_seite.html rechnet genauso */
typedef struct { const char *z[3]; int n, gr; bool lang; } kachelname;
static const char *kn_teilen(int gr, const char *t, const char *bis, int w)   /* letztes Leerzeichen vor "bis", bis zu dem der Text in w passt; NULL = keins */
{
    const char *r = NULL;
    for (const char *p = strchr(t, ' '); p && (!bis || p < bis); p = strchr(p + 1, ' ')) { if (p == t) continue; if (textbreite(1, gr, a_kopie_n(fa, t, (size_t)(p - t))) > w) break; r = p; }
    return r;
}
static const char *kn_rest(const char *p) { p += strspn(p, " "); if (!strncmp(p, "– ", strlen("– "))) p += strlen("– "); else if (!strncmp(p, "- ", 2)) p += 2; return p; }   /* kein Strich am Anfang der zweiten Zeile ("Grand Theft Auto III" / "The Definitive Edition") */
static kachelname kachel_name(const char *t, int w)
{
    t = mz_fa(t ? t : "");
    kachelname k = { { t, NULL, NULL }, 1, 20, false };
    for (; k.gr >= 17; k.gr--) if (textbreite(1, k.gr, t) <= w) return k;
    for (int g = 17; g >= 16; g--) {
        const char *p = kn_teilen(g, t, NULL, w); if (!p || textbreite(1, g, kn_rest(p)) > w) continue;
        const char *o = a_kopie_n(fa, t, (size_t)(p - t)), *q = kn_teilen(g, t, p, w);
        if (q && textbreite(1, g, kn_rest(p)) * 3 < textbreite(1, g, o) && textbreite(1, g, kn_rest(q)) <= w) { p = q; o = a_kopie_n(fa, t, (size_t)(p - t)); }
        k.z[0] = o; k.z[1] = kn_rest(p); k.n = 2; k.gr = g; return k;
    }
    /* F-068 (30.12.2026, da_Chris86: "wird irgendwas abgeschnitten"): drei Zeilen, bevor etwas fehlt ("Grand Theft Auto:" / "San Andreas – The" / "Definitive Edition") */
    for (int g = 16; g >= 15; g--) {
        const char *p = kn_teilen(g, t, NULL, w); if (!p) continue;
        const char *r = kn_rest(p), *q = kn_teilen(g, r, NULL, w); if (!q || textbreite(1, g, kn_rest(q)) > w) continue;
        k.z[0] = a_kopie_n(fa, t, (size_t)(p - t)); k.z[1] = a_kopie_n(fa, r, (size_t)(q - r)); k.z[2] = kn_rest(q); k.n = 3; k.gr = g; return k;
    }
    k.lang = true;
    for (k.gr = 17; k.gr >= 16; k.gr--) { const char *p = kn_teilen(k.gr, t, NULL, w); if (p) { k.z[0] = a_kopie_n(fa, t, (size_t)(p - t)); k.z[1] = kn_rest(p); k.n = 2; return k; } }
    /* kein Leerzeichen an brauchbarer Stelle (Dateiname): nach "-", "_" oder "." teilen, sonst mitten im Wort */
    k.gr = 16; if (textbreite(1, 16, t) <= w) { k.lang = false; return k; }
    const char *b = NULL, *q = t, *letzt = t;
    while (*q) { const char *v = q; int c = cp_naechstes(&q); if (textbreite(1, 16, a_kopie_n(fa, t, (size_t)(q - t))) > w) { q = v; break; } letzt = q; if ((c == '-' || c == '_' || c == '.') && *q) b = q; }
    if (!b || textbreite(1, 16, b) > w) b = letzt;
    if (b > t && *b) { k.z[0] = a_kopie_n(fa, t, (size_t)(b - t)); k.z[1] = b; k.n = 2; k.lang = textbreite(1, 16, b) > w; }
    return k;
}
/* mittig um mx, erste Grundlinie y, Zeilenabstand 20; tief: so viel rückt eine einzelne Zeile tiefer (der Text steht in der Mitte des freien Platzes,
 * da_Chris86 29.12.2026 23:08: "nach F1 25 kommt ja ein riesen Leerraum"); Rückgabe: Grundlinie der letzten Zeile */
static int kachel_name_zeichnen(int mx, int y, int w, const char *t, bool fok, const void *wer, int tief)
{
    kachelname k = kachel_name(t, w); int lh = k.n == 3 ? 16 : 20; if (k.n == 1) y += tief; else if (k.n == 3) y -= 5;
    for (int i = 0; i < k.n; i++) {
        int yy = y + i * lh;
        if (!k.lang || i < k.n - 1) text_mitte(mx, yy, 1, k.gr, S_TEXT_W, k.z[i]);
        else if (fok) laufschrift(mx - w / 2, yy, 1, k.gr, S_TEXT_W, k.z[i], w, wer);
        else text_mitte(mx, yy, 1, k.gr, S_TEXT_W, kuerzen(1, k.gr, k.z[i], w));
    }
    return y + (k.n - 1) * lh;
}
static void text_mitte_passend(int mx, int y, int f, int gr, int gmin, uint32_t farbe, const char *t, int w) { while (gr > gmin && textbreite(f, gr, t) > w) gr--; text_mitte(mx, y, f, gr, farbe, kuerzen(f, gr, t, w)); }
/* ---- links: Bereiche */
/* 1.0.8 (4.6): breite = Platz für die Zeile (0 = egal). Passt "53 Einträge · mind. 736,0 GB" nicht, steht nur die Größe da - bis hier wurde
 * die Zeile gekürzt ("53 Einträge · wird gez…", auf der PS5 so lange, wie das Zählen dauert) */
static const char *bereich_unter(int k, int breite)
{
    int n = 0, w = 0; long long b = 0; bool alle = true, gek = false;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i]; if (f->Kat != k) continue;
        n++; if (f->Wahl) w++;
        groesse *g = kern_eintrag_groesse_in(K, fa, f, true);
        if (!g) alle = false; else { b += g->Bytes; if (g->Gekappt) gek = true; }
    }
    if (w > 0) return a_fmt(fa, T("%d von %d gewählt", "%d of %d selected"), w, n);
    bool zl = zaehlen_laeuft();   /* Codex-Prüfung 105 (P2): nach beendetem Zählen mit fehlenden Größen "mind. …", nicht endlos "zählt …" */
    const char *gr = alle ? groesse_von(fa, b, gek) : zl ? T("zählt …", "counting …") : groesse_von(fa, b, true);
    const char *t = VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n), " · ", gr);
    if (breite > 0 && textbreite(0, 22, t) > breite) t = (alle || !zl) ? gr : VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n), " …");
    return t;
}
/* ---- rechts: Kasten zum markierten Eintrag. Alles ganz zeigen, Schrift mindestens 24 (Entwurf 2): passt es nicht, wird erst das Bild
 * kleiner, dann fällt es weg; reicht auch das nicht, laufen Fragen und Antworten langsam nach oben durch (wie die Laufschrift der Namen:
 * 3 s stehen, durchlaufen, 3 s stehen, wieder von vorn) - abgeschnitten wird nichts. */
typedef struct { const char *frage, *text; uint32_t farbe; const float *sym; } k_absatz;
/* NEU 1.1 (Entwurf "2 – Auswählen"): Überschriften in Großbuchstaben, gesperrt (24, grau; "ACHTUNG" gold), Text 26 in Weiß;
 * Absätze ohne Überschrift (Hinweise) mit Symbol in ihrer Farbe */
/* NEU 1.9 (Konsolentest 15.12.2026, Polnisch "TO ZOSTANIE USUNIęTE", Russisch "Будет удалено" klein): Großbuchstaben nicht nur für
 * a-z und Latin-1, sondern auch für Latin Extended-A (ą ę ł ś ż ğ ş …, ı -> I) und Kyrillisch - wie toUpperCase() im Browser */
static uint32_t gross_cp(uint32_t c)
{
    if (c == 'i' && SP_SPRACHE == SP_TR) return 0x130;                  /* Prüfung 679 (A-5): türkisches i -> İ */
    if (c >= 'a' && c <= 'z') return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 0x20;           /* Latin-1: à-þ (ohne ÷) */
    if (c == 0x131) return 'I';                                          /* türkisches ı */
    if (c >= 0x100 && c <= 0x17F) {                                      /* Latin Extended-A: Paare groß/klein */
        if (c == 0x138 || c == 0x149 || c == 0x17F) return c;
        if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c : c - 1;   /* hier groß ungerade, klein gerade */
        return (c & 1) ? c - 1 : c;
    }
    if (c >= 0x430 && c <= 0x44F) return c - 0x20;                      /* Kyrillisch а-я */
    if (c >= 0x450 && c <= 0x45F) return c - 0x50;                      /* ѐ-џ (ё …) */
    return c;
}
static bool ist_jb(const char *q) { const char *w = "jailbreak"; for (int i = 0; i < 9; i++) if ((q[i] | 32) != w[i]) return false; return true; }
static const char *gross11(const char *t)   /* Großbuchstaben, auch äöü, ąęł, кириллица */
{
    size_t l = strlen(t ? t : ""); char *o = a_hole(fa, 2 * l + 1); size_t j = 0;   /* 2*l: i -> İ wird länger (Prüfung 679) */
    const char *q = t ? t : ""; const char *lehn = NULL;   /* Prüfung 681 (A-5): Lehnwort "Jailbreak" im Türkischen ohne İ */
    while (*q) {
        if (SP_SPRACHE == SP_TR && !lehn && (q == t || !((q[-1] | 32) >= 'a' && (q[-1] | 32) <= 'z')) && ist_jb(q)
            && !((q[9] | 32) >= 'a' && (q[9] | 32) <= 'z')) lehn = q + 9;
        if (lehn && q >= lehn) lehn = NULL;
        const char *v = q; uint32_t c = (uint32_t)cp_naechstes(&q), g = (lehn && c == 'i') ? 'I' : gross_cp(c);
        if (g == c) { memcpy(o + j, v, (size_t)(q - v)); j += (size_t)(q - v); continue; }   /* unverändert: Bytes wie sie sind */
        if (g < 0x80) o[j++] = (char)g;
        else if (g < 0x800) { o[j++] = (char)(0xC0 | (g >> 6)); o[j++] = (char)(0x80 | (g & 0x3F)); }
        else { o[j++] = (char)(0xE0 | (g >> 12)); o[j++] = (char)(0x80 | ((g >> 6) & 0x3F)); o[j++] = (char)(0x80 | (g & 0x3F)); }
    }
    o[j] = 0; return o;
}
static void text_gesperrt(int x, int y, int f, int gr, uint32_t farbe, const char *t, float abst)   /* letter-spacing (em) */
{
    if (SP_SPRACHE == SP_AR) { text(x, y, f, gr, farbe, t); return; }   /* NEU 1.9 (Arabisch): ohne Sperrung, sonst reißen die verbundenen Buchstaben auseinander */
    char z[8]; int sp = (int)(gr * abst + .5f);
#ifdef VORSCHAU   /* Vergleich Browser/Fernseher: das ganze Wort, nicht jeden Buchstaben */
    FILE *vt = vt_texte; if (vt && *t) fprintf(vt, "%s\n", t); vt_texte = NULL;
#endif
    for (const char *p = t; *p; ) {
        int n = 1; unsigned char c = (unsigned char)*p; if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
        memcpy(z, p, (size_t)n); z[n] = 0; text(x, y, f, gr, farbe, z); x += textbreite(f, gr, z) + sp; p += n;
    }
#ifdef VORSCHAU
    vt_texte = vt;
#endif
}
static int kasten_absaetze(int tx, int ty, int bw, const k_absatz *ab, int n, bool zeichnen)
{
    int y = ty, letzt = ty;
    for (int i = 0; i < n; i++) {
        const k_absatz *a = &ab[i];
        if (!a->text || !a->text[0]) continue;
        bool achtung = a->frage && (a->farbe == N_ORANGE || a->farbe == N_GELB) && a->sym == SYM_JAILBREAK;
        if (a->frage) { if (zeichnen) text_gesperrt(tx, y + 24, 1, 24, achtung ? S_GOLD : S_GRAU2, gross11(a->frage), .14f); y += 24 + 10; }
        bool hinweis = !a->frage && a->sym;
        int ax = tx + (hinweis ? 38 : 0);
        zeilen z = umbrechen(0, 26, a->text, bw - (ax - tx));
        uint32_t tf = hinweis ? (a->farbe == N_ROT ? 0xFFB4AE : a->farbe == N_GRUEN ? S_GRUEN : a->farbe == N_GRAU || a->farbe == N_GRAU2 ? S_TEXT2 : S_GOLD_T) : S_TEXT_W;
        if (zeichnen) {
            if (hinweis) symbol(a->sym, tx, y + 6, 26, a->farbe == N_GELB || a->farbe == N_ORANGE ? S_GOLD : a->farbe);
            for (int j = 0; j < z.n; j++) text(ax, y + 27 + j * 38, 0, 26, tf, z.z[j]);
        }
        y += z.n * 38; letzt = y; y += 24;
    }
    return letzt - ty;
}
static const void *kasten_wer; static Uint32 kasten_seit;
static int kasten_status_art; static const char *kasten_status;   /* unten im Kasten: 1 grün, 2 gold, 3 rot, 4 gesperrt (setzt al_kasten) */
static void kasten_zeichnen(int x, int y, int w, int h, const eintrag *bild_f, int k, const char *titel, const char *unter, const k_absatz *ab, int n, const void *wer)
{
    karte11(x, y, w, h, 20);
    if (k == 7) { flaeche r = { false, V1(0, 0), 0x6B5520, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, y, w, h, 20, &r); }   /* Entwurf 2b: Jailbreak mit goldenem Rand */
    int tx = x + 28, bw = w - 56, oben = y + 28, unten = y + h - 28;
    /* Statuskasten unten */
    if (kasten_status_art && kasten_status && kasten_status[0]) {
        passend sp = einpassen(0, 24, 24, 20, kasten_status, bw - 32 - 40, 2); sp.lh = sp.gr + 6;
        int sh = 32 + sp.z.n * sp.lh, sy = unten - sh;
        uint32_t sf = S_TEXT2; const float *sy_ = SYM_HAKEN; uint32_t ic = S_GRUEN;
        if (kasten_status_art == 1) gruen11(tx, sy, bw, sh, 14);
        else if (kasten_status_art == 2) { gold11(tx, sy, bw, sh, 14, 1); sy_ = SYM_NEU; ic = S_GOLD; sf = S_GOLD_T; }
        else if (kasten_status_art == 3) { flaeche f = { false, V2(135, N_ROT, .22f, 0x2A0D0D, .55f), N_ROT, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = SYM_WARNUNG; ic = N_ROT; sf = 0xFFD0CE; }
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(tx, sy, bw, sh, 14, &f); sy_ = kasten_status_art == 5 ? SYM_INFO : SYM_SCHLOSS; ic = S_GRAU; }   /* Prüfung 712 P3-5: 5 = Hinweis (wie im Browser), 4 = gesperrt */
        symbol(sy_, tx + 16, sy + sh / 2 - 14, 28, ic);
        for (int i = 0; i < sp.z.n; i++) text(tx + 16 + 28 + 12, sy + 16 + sp.gr - 2 + i * sp.lh, 0, sp.gr, sf, sp.z.z[i]);
        unten = sy - 24;
    }
    kasten_status_art = 0; kasten_status = NULL;
    /* Kopf: Bild 140 links, daneben Name (34, bis 3 Zeilen) und Unterzeile */
    int bg = 140, nx = tx + bg + 20, nb = x + w - 28 - nx;
    if (k == 7) leuchten(tx, oben, bg, bg, 30, 26, S_GOLD, .25f); else leuchten(tx, oben, bg, bg, 30, 26, S_TUERKIS, .3f);
    SDL_Surface *aufb = bild_f && bild_f->AufnBild ? aufn_bild_breit(bild_f, bg) : NULL;   /* NEU 2.0: Aufnahme ganz (16:9) statt Ausschnitt */
    if (aufb) surf_rund(aufb, tx, oben + (bg - bg * 9 / 16) / 2, bg, bg * 9 / 16, 16);
    else if (bild_f) bild_kachel11(tx, oben, bg, 30, bild_f, k, titel, 1.f);
    else { rund(tx, oben, bg, bg, 30, k == 7 ? 0x3A2A08 : 0x1F4FA8); symbol(kat_symbol(k), tx + bg / 4, oben + bg / 4, bg / 2, k == 7 ? S_GOLD : 0xFFFFFF); }
    passend tp = einpassen(3, 34, 34, 24, titel, nb, 3); tp.lh = tp.gr + 6;
    int th = tp.z.n * tp.lh + (unter[0] ? 8 + 30 : 0), ty0 = oben + (bg - th) / 2;
    if (ty0 < oben) ty0 = oben;
    for (int i = 0; i < tp.z.n; i++) text(nx, ty0 + tp.gr - 4 + i * tp.lh, 3, tp.gr, S_TEXT_W, tp.z.z[i]);
    if (unter[0]) text_passend(nx, ty0 + tp.z.n * tp.lh + 8 + 22, 0, 24, 20, S_GRAU, unter, nb);
    int ty = oben + bg + 24;
    /* Codex-Prüfung 593 (P3): unterer Rand des Kopfs (Bild, Name, Unterzeile samt Unterlängen) - der durchlaufende Inhalt beginnt nie darüber */
    int kopf_unten = oben + bg;
    { int ku = unter[0] ? ty0 + tp.z.n * tp.lh + 8 + 22 + 8 : ty0 + tp.gr - 4 + (tp.z.n - 1) * tp.lh + 10; if (ku > kopf_unten) kopf_unten = ku; }
    /* NEU 1.9 (Konsolentest 15.12.2026, Russisch: Name auf 3 Zeilen + Unterzeile - "205,9 GB · USB-накопитель" lag auf "Будет удалено"):
     * reicht der Kopf unter das Bild, beginnt der Inhalt erst darunter (Browser: fern_seite.html kasten, gleich) */
    if (kopf_unten + 16 > ty) ty = kopf_unten + 16;
    int inhalt = kasten_absaetze(tx, 0, bw, ab, n, false);
    int platz = unten - ty, off = 0;
    if (inhalt > platz) {
        if (wer != kasten_wer) { kasten_wer = wer; kasten_seit = SDL_GetTicks(); }
        off = lauf_versatz(kasten_seit, inhalt - platz + 8, 28, 3000);   /* 1.0.8 (4.7): langsam durchlaufen */
        /* 1.5 (PS5-Test 03.12.2026, es/pt): Platz für Akzente über Großbuchstaben ("ELIMINARÁ", "EXCLUÍDO", "GELÖSCHT") - aber nie in den Kopf (Codex 593) */
        clip_y0 = ty - 14 > kopf_unten ? ty - 14 : kopf_unten; clip_y1 = unten + 6;
    }
    kasten_absaetze(tx, ty - off, bw, ab, n, true);
    clip_y0 = 0; clip_y1 = 1 << 30;
}
static bool ordner_zeigen = false;   /* Options-Menü (da_Chris86 04.11.2026 16:20: "Ordner anzeigen" im Options-Menü) */
/* Codex-Prüfung 91: in einem Stück zusammengesetzt (Zeile für Zeile neu kostete bei 5000 Pfaden über 1 GB) und höchstens ORDNER_MAX
 * Zeilen - danach "… und N weitere".
 * NEU 2.0 (da_Chris86 27.12.2026 19:12, E-2712-20, F-027): auch für mehrere Einträge zusammen (Kopf einer aufklappbaren Zeile - dort stand gar
 * kein Ordner). Jeder Pfad einmal; ab ORDNER_ZUS Pfaden im selben Ordner eine Zeile "<Ordner>/ – N Einträge darin" statt N Zeilen. Gemerkt, bis
 * sich die Einträge ändern (al_kasten_daten läuft bei jedem Bild). */
#define ORDNER_MAX 100
#define ORDNER_KARTE 12   /* in der Info-Karte höchstens so viele Zeilen (Prüfung 760 P3-4: sonst käme "Danach" erst nach Minuten); alle stehen in "Einzelheiten" */
static void rt_ordner_dazu(int b, pliste *p);   /* kacheln.c: Downloads, die mit der Zeile "App" eines Payload-Verwalters gehen */
/* geht s von selbst mit, wenn e angehakt wird? Dieselben Regeln wie kern_abhaengige_mitnehmen bzw. kern_ps4tr_mitnehmen - nur für die Anzeige der
 * Ordner (Prüfung 760 P3-2). Backports und Listen, die nur mitgehen, wenn alles dazu gewählt ist, kommen dazu, sobald sie mitgehen (BpMit, Ps4TrMit). */
static bool al_kommt_mit(const eintrag *e, const eintrag *s)
{
    if (s->Gesperrt) return false;
    if (s->Teil && s->Gruppe && e->Teil && e->Gruppe && strcmp(s->Teil, "Spiel") != 0 && !strcmp(e->Teil, "Spiel") && txt_gleich_ci(e->Gruppe, s->Gruppe)) return true;
    if (s->MitApp && !s->PlBleibt && s->ToolKachel == e) return true;
    if (e->SmDatei && e->SmKachel == s) return true;
    if (e->PlSpiel && s->PlSpiel && !s->PlBleibt && !s->NurEinzeln && s->Ort != ORT_USB_LAUFWERK && !strcmp(e->PlSpiel, s->PlSpiel)) return true;
    if (e->Ps4TrKonto && s->Ps4TrKonto && !e->Ps4TrListe && !s->Ps4TrListe && !strcmp(e->Ps4TrKonto, s->Ps4TrKonto)) return true;
    if (e->BackportId && !s->BackportId) return false;
    return s->BpMit && e->Wahl && s->ToolKachel && (s->ToolKachel == e || (e->SmDatei && s->ToolKachel == e->SmKachel));
}
static void al_ordner_dazu(pliste *p)   /* p wächst beim Durchgehen: auch was über eine ShadowMount-Kachel mitgeht */
{
    for (int i = 0; i < p->n; i++) for (int j = 0; j < K->Funde.n; j++) {
        eintrag *s = K->Funde.e[j]; if (s == p->e[i] || !al_kommt_mit(p->e[i], s)) continue;
        bool da = false; for (int q = 0; q < p->n && !da; q++) if (p->e[q] == s) da = true;
        if (!da) pl_add(fa, p, s);
    }
}
#define ORDNER_ZUS 4   /* bei mehreren Einträgen zusammen schon ab 3 (z. B. .jxr/.meta/.dat einer Aufnahme) */
static const char *ordner_text_aus(const eintrag *const *e, int n, int max_z)
{
    static uint64_t alt; static char *alt_t;
    uint64_t h = 1469598103934665603ULL ^ (uint64_t)(unsigned)(SP_SPRACHE * 2 + (SP_EN ? 1 : 0) + max_z * 64);
    #define OT_H(w_) h = (h ^ (uint64_t)(w_)) * 1099511628211ULL
    for (int i = 0; i < n; i++) {
        OT_H((uintptr_t)e[i]); OT_H(e[i]->Pfade.n);
        for (int j = 0; j < e[i]->Pfade.n; j += e[i]->Pfade.n > 8 ? e[i]->Pfade.n - 1 : 1) for (const char *p = e[i]->Pfade.e[j]; *p; p++) OT_H((unsigned char)*p);
        for (const char *p = e[i]->SmDatei && e[i]->SmKachel && e[i]->SmKachel->SmAppDaten ? e[i]->SmKachel->SmAppDaten : ""; *p; p++) OT_H((unsigned char)*p);
    }
    #undef OT_H
    if (alt_t && alt == h) return a_kopie(fa, alt_t);
    mtab da = mt_neu(false), el = mt_neu(false), raus = mt_neu(false); sliste p = {0};
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < e[i]->Pfade.n; j++) if (!mt_hat(&da, e[i]->Pfade.e[j])) { mt_setze(fa, &da, e[i]->Pfade.e[j], (void *)1); sl_add(fa, &p, e[i]->Pfade.e[j]); }
        /* NEU 1.8 (Testreihe 12.12.2026): bei der Spieldatei einer ShadowMount-App auch ihr App-Datenspeicher - er geht mit (kern_eintrag_groesse_in) */
        const char *ad = e[i]->SmDatei && e[i]->SmKachel ? e[i]->SmKachel->SmAppDaten : NULL;
        if (ad && !mt_hat(&da, ad)) { mt_setze(fa, &da, ad, (void *)1); sl_add(fa, &p, VERB(fa, ad, T(" (App-Datenspeicher)", " (app data storage)"))); }
    }
    const char **el_von = a_hole(fa, sizeof(char *) * (size_t)(p.n + 1));
    for (int i = 0; i < p.n; i++) {
        const char *s = strrchr(p.e[i], '/'); el_von[i] = s && s > p.e[i] ? a_kopie_n(fa, p.e[i], (size_t)(s - p.e[i])) : NULL;
        if (el_von[i]) mt_setze(fa, &el, el_von[i], (void *)((intptr_t)mt_hole(&el, el_von[i]) + 1));
    }
    sliste z = {0}; int steht = 0, vor = 0;   /* Pfade in den Zeilen vor der letzten erlaubten / vor der aktuellen */
    for (int i = 0; i < p.n; i++) {
        int c = el_von[i] ? (int)(intptr_t)mt_hole(&el, el_von[i]) : 0; if (z.n == max_z - 1) steht = vor;
        if (c < (n > 1 ? ORDNER_ZUS - 1 : ORDNER_ZUS)) { sl_add(fa, &z, p.e[i]); vor++; continue; }
        if (mt_hat(&raus, el_von[i])) continue;
        vor += c;
        mt_setze(fa, &raus, el_von[i], (void *)1); sl_add(fa, &z, VERB(fa, el_von[i], a_fmt(fa, T("/ – %d Einträge darin", "/ – %d items in it"), c)));
    }
    if (z.n > max_z) { const char *mehr = a_fmt(fa, T("… und %d weitere", "… and %d more"), p.n - steht); z.n = max_z - 1; sl_add(fa, &z, mehr); }   /* Zahl der Pfade, nicht der Zeilen (Prüfung 760 P3-5) */
    const char *t = sl_join(fa, &z, "\n");
    free(alt_t); alt_t = strdup(t); alt = h;
    return t;
}
static const char *ordner_text(const eintrag *f) { return ordner_text_aus(&f, 1, ORDNER_MAX); }
/* NEU 1.1 (Entwurf): Überschriften "Das wird gelöscht", "Danach" (beim Jailbreak zuerst "Achtung"); was danach passiert, steht als
 * farbiger Kasten unten (grün nichts verloren, gold neu laden/einrichten, rot endgültig weg, grau gesperrt) */
static void al_status(int a, const char *kurz)
{
    kasten_status_art = a == AMPEL_ROT ? 3 : a == AMPEL_GELB ? 2 : 1;
    kasten_status = a == AMPEL_ROT ? T("Danach endgültig weg", "Gone for good afterwards")
                  : a == AMPEL_GELB ? (kurz && kurz[0] ? VERB(fa, T("Danach: ", "Afterwards: "), kurz) : T("Danach neu laden oder einrichten", "Download or set up again afterwards"))
                  : T("Es geht nichts verloren", "Nothing is lost");
}
/* NEU 1.4 (PS5-Prüfung 26.11.2026, Jailbreak "YouTube"): die Zeile sagt "neu einrichten", der rote Kasten sagte "Danach endgültig weg" -
 * beim Jailbreak sagt der Kasten jetzt dasselbe wie die Zeile (bleibt rot: ohne ihn startet der Jailbreak über diesen Weg nicht mehr) */
static void al_status_jb(int a, const eintrag *f)
{
    if (a == AMPEL_ROT && f && (f->Jailbreak || f->Art == ART_JAILBREAK))
        kasten_status = T("Danach Jailbreak neu einrichten", "Set up the jailbreak again afterwards");
}
static int block_rot(int b);
static int al_rot_jb(int b) { int n = 0; for (int i = 0; i < AL.bl[b].teile.n; i++) { const eintrag *e = AL.bl[b].teile.e[i]; if (kern_ampel(e) == AMPEL_ROT && (e->Jailbreak || e->Art == ART_JAILBREAK)) n++; } return n; }
/* NEU 1.1: Inhalt des Kastens (auch für die Browserseite, fern_tv.h) - gezeichnet wird in al_kasten */
/* ab[8]: NEU 2.0 - Platz für die zwei Zeilen, die die Info-Karte der geöffneten Kachel dazu nimmt (rt_info_ergaenzen: Ort, Ampel-Satz) */
typedef struct { const eintrag *bild; int k; const char *titel, *unter; k_absatz ab[8]; int n; int st_art; const char *st; const void *wer; } kasten_d;
#define KD(bild_, k_, ti_, un_, ab_, n_, wer_) do { d->bild = (bild_); d->k = (k_); d->titel = (ti_); d->unter = (un_); memcpy(d->ab, (ab_), sizeof(k_absatz) * (size_t)(n_)); \
    d->n = (n_); d->wer = (wer_); d->st_art = kasten_status_art; d->st = kasten_status; kasten_status_art = 0; kasten_status = NULL; } while (0)
/* NEU 2.0 (Runde 2, 26.12.2026): ein gesperrter Teil, der trotzdem mitgeht (Update/Zusatzinhalt mit dem Spiel, Backport, Liste mit dem Fortschritt,
 * ShadowMount-Kachel mit ihrer Spieldatei) - alles andere Gesperrte bleibt liegen (ablauf.c ablauf_eintrag_gesperrt) */
static bool al_geht_mit(const eintrag *e)
{
    return !e->Gesperrt && (e->BpMit || e->Ps4TrMit || kern_nur_mit_spiel(K, e) || (e->MitApp == 2 && e->ToolKachel) || (e->Teil && strcmp(e->Teil, "Spiel") && e->Gruppe) || (e->Quelle && e->Quelle[0]));
}
static void al_kasten_daten(int w, int k, kasten_d *d)
{
    eintrag *f = al_markiert();
    int b = al_b;
    k_absatz ab[8]; memset(ab, 0, sizeof ab);
    if (!f) {   /* leerer Bereich */
        ab[0] = (k_absatz){ T("Was ist das", "What is it"), kern_kat_info(k), N_TEXT, NULL };
        KD(NULL, k, kern_kat_name(k), bereich_unter(k, w - 56 - 160), ab, 1, &sicht[fokus_bereich]);
        return;
    }
    const kblock *bl = &AL.bl[b];
    const char *unter_b = VERB(fa, a_fmt(fa, T("%d Teile", "%d parts"), bl->teile.n), " · ", block_groesse(b));
    if (f == &RESTE_ZEILE) {
        ab[0] = (k_absatz){ T("Das wird gelöscht", "This will be deleted"), T("Reste von Spielen und Apps, die es nicht mehr gibt, Zwischenspeicher und leere Ordner.",
                                                                          "Leftovers of games and apps that are gone, caches and empty folders."), N_TEXT, NULL };
        al_status(AMPEL_GRUEN, NULL);
        KD(NULL, k, bl->name, unter_b, ab, 1, &RESTE_ZEILE);
        return;
    }
    #define KB_EINZ(e_) (!al_zeile_alle(b) && nur_einzeln_teil(b, (e_)))   /* Zeile "Alle an/aus" der Installationsdateien (kacheln.c ZA_ALLE): ✕ nimmt alle */
    if (al_t < 0 && al_mehr(b)) {   /* Kopf eines Blocks mit mehreren Teilen */
        const char *teile = ""; int n = bl->teile.n, rot = block_rot(b), einz = 0, frei = 0, bleibt = 0; const char *g;
        for (int i = 0; i < n; i++) { eintrag *e = bl->teile.e[i]; if (ablauf_eintrag_gesperrt(&A, e, &g)) { if (!al_geht_mit(e)) bleibt++; continue; } if (KB_EINZ(e)) einz++; else frei++; }
        /* NEU 2.0 (da_Chris86 27.12.2026 19:12: "Ordner anzeigen" an, aber hier stand kein Ordner - F-027): die Ordner von allem, was ✕ auf dem Kopf
         * nimmt - samt dem, was dabei von selbst mitgeht (Zusatzinhalte, Downloads); nimmt ✕ im Ganzen nichts, die Ordner aller Teile (dann steht
         * darunter, dass hier nichts angehakt wird bzw. dass es nur mit dem Spiel geht) */
        k_absatz ordn = { NULL, NULL, N_TEXT, NULL };
        if (ordner_zeigen) {
            pliste op = {0};
            for (int i = 0; i < n; i++) { eintrag *e = bl->teile.e[i]; if (frei > 0 && ((ablauf_eintrag_gesperrt(&A, e, &g) && !al_geht_mit(e)) || KB_EINZ(e))) continue; pl_add(fa, &op, e); }
            if (frei > 0) { al_ordner_dazu(&op); rt_ordner_dazu(b, &op); }
            const char *ot = op.n > 0 ? ordner_text_aus((const eintrag *const *)op.e, op.n, ORDNER_KARTE) : ""; if (ot[0]) ordn = (k_absatz){ T("Ordner", "Folders"), ot, N_TEXT, NULL };
        }
        /* NEU 1.1 (PS5-Test 16.11.2026, Playden-Block): gehen manche Teile nur einzeln, nennt "Das wird gelöscht" nur die Teile, die ✕ auf
         * dem Kopf wirklich nimmt - sonst stand dort auch, was ✕ auslässt (z. B. Spielstände), und der Hinweis darunter war abgeschnitten */
        if (frei == 0 && einz == 0 && bleibt > 0) {   /* NEU 2.0 (Runde 2): alles gesperrt - dann ist nichts zu löschen, und der Grund steht da */
            const char *gg = NULL; for (int i = 0; i < n && !gg; i++) { eintrag *e = bl->teile.e[i]; const char *g2; if (ablauf_eintrag_gesperrt(&A, e, &g2) && !al_geht_mit(e)) gg = g2; }
            int i = 0;
            if (ordn.text) ab[i++] = ordn;
            ab[i++] = (k_absatz){ T("Das wird gelöscht", "This will be deleted"), T("Nichts – hier ist alles gesperrt.", "Nothing – everything here is locked."), N_TEXT, NULL };
            if (gg && gg[0]) ab[i++] = (k_absatz){ T("Warum gesperrt", "Why locked"), gg, N_TEXT, NULL };
            kasten_status_art = 4; kasten_status = T("Gesperrte Einträge bleiben immer – der Grund steht in der Zeile.", "Locked entries always stay – the reason is in the row.");
            KD(block_bild(bl), k, bl->name, unter_b, ab, i, (const char *)bl->kopf + 1);
            return;
        }
        bool nur_frei = (einz > 0 || bleibt > 0) && frei > 0; int m = n, z = 0;   /* 2.0: auch, wenn ein gesperrter Teil liegen bleibt */
        if (nur_frei) { m = 0; for (int i = 0; i < n; i++) { eintrag *e = bl->teile.e[i]; if (!((ablauf_eintrag_gesperrt(&A, e, &g) && !al_geht_mit(e)) || KB_EINZ(e))) m++; } }
        for (int i = 0; i < n && z < 6; i++) {
            eintrag *e = bl->teile.e[i];
            /* Codex-Prüfung 343 (5): ein Update oder Zusatzinhalt, das nur mit dem Spiel geht, kommt über das Spiel mit - es steht dabei;
             * Codex-Prüfung 344: nicht, wenn es selbst gesperrt ist (Selbstschutz) - das nimmt kern_abhaengige_mitnehmen nie mit */
            if (nur_frei && ((ablauf_eintrag_gesperrt(&A, e, &g) && !al_geht_mit(e)) || KB_EINZ(e))) continue;
            teile = VERB(fa, teile, z ? (z == m - 1 ? T(" und ", " and ") : ", ") : "", teil_name(b, e)); z++;
        }
        if (m > 6) teile = VERB(fa, teile, a_fmt(fa, T(" und %d weitere", " and %d more"), m - 6));
        if (al_zeile_alle(b)) teile = bl->sammel ? bl->name : VERB(fa, T("Installationsdateien", "Install files"), a_fmt(fa, " (%d)", m));   /* 27.12.2026: statt sechsmal "Installationsdatei" */
        const char *da = kern_art_info(fa, bl->kopf); int a = kern_ampel(bl->kopf); const eintrag *sk = bl->kopf;
        /* NEU 2.0 (E-2712-22): seit Bilder und Videos, eigene und Trophäen-Aufnahmen je eine Zeile haben, beschreibt "Danach" genau diese Zeile -
         * "Alle Screenshots und Videos dieses Spiels" stand sonst auch bei "Trophäen-Aufnahmen › Videos" und bei den Resten */
        bool gleich = true; for (int i = 1; i < n && gleich; i++) { const eintrag *e = bl->teile.e[i], *k0 = bl->kopf; gleich = e->AufnTrophae == k0->AufnTrophae && e->AufnVideo == k0->AufnVideo && e->AufnRest == k0->AufnRest; }
        if (bl->kopf->AufnSpiel && n > 1 && gleich) {
            const eintrag *k0 = bl->kopf;
            if (!k0->AufnRest)   /* Reste: kern_art_info spricht schon von allen */
                da = k0->AufnTrophae
                    ? k0->AufnVideo ? T("Diese Videos hängen an Trophäen: Die Trophäen bleiben, nur die Videos an ihnen verschwinden. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                                        "These videos belong to trophies: the trophies stay, only the videos on them disappear. Gone for good unless you saved them to PC, phone or USB.")
                                    : T("Diese Screenshots hängen an Trophäen: Die Trophäen bleiben, nur die Bilder an ihnen verschwinden. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                                        "These screenshots belong to trophies: the trophies stay, only the pictures on them disappear. Gone for good unless you saved them to PC, phone or USB.")
                    : k0->AufnVideo ? T("Die Videos dieser Zeile samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                                        "The videos in this row with thumbnails. Gone for good unless you saved them to PC, phone or USB.")
                                    : T("Die Screenshots dieser Zeile samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                                        "The screenshots in this row with thumbnails. Gone for good unless you saved them to PC, phone or USB.");
        }
        else if (bl->kopf->AufnSpiel && n > 1)   /* NEU 2.0 (B5/B10): der Block meint alle Aufnahmen des Spiels, nicht nur seine erste */
            da = !strncmp(bl->kopf->AufnSpiel, "NPXS", 4)
                ? T("Alle Screenshots und Videos aus dem Systemmenü der PS5 (außerhalb eines Spiels aufgenommen) samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                    "All screenshots and videos from the PS5 system menu (taken outside a game) with thumbnails. Gone for good unless you saved them to PC, phone or USB.")
                : T("Alle Screenshots und Videos dieses Spiels samt Vorschaubildern. Endgültig weg, außer du hast sie auf PC, Handy oder USB gesichert.",
                    "All screenshots and videos of this game with thumbnails. Gone for good unless you saved them to PC, phone or USB.");
        if (!da[0]) da = kern_folge(bl->kopf);
        /* NEU 1.4 (PS5-Prüfung 26.11.2026, Jailbreak "YouTube": "Das wird gelöscht: Web-Zwischenspeicher", darunter aber "Jailbreak startet nicht
         * mehr" und der rote Kasten): lässt ✕ auf dem Kopf Teile aus, beschreiben "Danach" und der Kasten nur die Teile, die ✕ wirklich nimmt */
        if (nur_frei) {
            const eintrag *w = NULL;
            for (int j = 0; j < n; j++) {
                eintrag *e = bl->teile.e[j];
                if ((ablauf_eintrag_gesperrt(&A, e, &g) && !al_geht_mit(e)) || KB_EINZ(e)) continue;
                if (!w || kern_ampel(e) > kern_ampel(w)) w = e;
            }
            if (w) { sk = w; a = kern_ampel(w); da = kern_art_info(fa, w); if (!da[0]) da = kern_folge(w); }
        }
        else if (!al_zeile_alle(b) && !bl->sammel && !bl->kopf->AufnSpiel) {   /* F-070 (.43 30.12.2026, "Steam Remote Play": die Zeile sagte "neu einrichten", der Kasten "Es geht nichts verloren") */
            const eintrag *w = bl->kopf;
            for (int j = 0; j < n; j++) { eintrag *e = bl->teile.e[j]; if (ablauf_eintrag_gesperrt(&A, e, &g)) continue; if (kern_ampel(e) > kern_ampel(w)) w = e; }
            if (w != bl->kopf) { const char *wi = kern_art_info(fa, w); if (!wi[0]) wi = kern_folge(w); sk = w; a = kern_ampel(w); if (strcmp(wi, da)) da = VERB(fa, da, "\n", teil_name(b, w), ": ", wi); }
        }
        if (al_zeile_alle(b) && bl->sammel == SAMMEL_HOCH)   /* E-2712-18: der Satz meint alle, nicht nur die erste */
            da = T("Diese Programme hast du selbst hochgeladen. PS5 Cleanup weiß nicht, ob du sie noch woanders hast. Willst du eins davon später wieder, musst du es neu laden.",
                   "You uploaded these programs yourself. PS5 Cleanup cannot know whether you still have them somewhere else. If you want one of them back later, you have to get it again.");
        if (al_zeile_alle(b) && !bl->sammel && n > 1 && bl->kopf->ToolKachel && bl->kopf->PkgId && !bl->kopf->PkgSpielFehlt)   /* 27.12.2026: hier stand der Satz zu EINER Datei ("Eine Installationsdatei von …") */
            da = T("Was installiert ist, bleibt – diese Dateien braucht nur, wer neu installieren will. Gelöscht sind sie endgültig weg.",
                   "What is installed stays – these files are only needed to reinstall. Once deleted, they are gone for good.");
        int i = 0;
        if (bl->kopf->Bezug) ab[i++] = (k_absatz){ T("Hinweis", "Note"), bl->kopf->Bezug, N_ORANGE, SYM_JAILBREAK };   /* NEU 1.3: Elf Launcher <-> WK Store - zuerst, sonst abgeschnitten */
        if (ordn.text) ab[i++] = ordn;   /* E-2712-20: bei "Ordner anzeigen" ganz oben (nur eine Warnung steht noch darüber) */
        /* NEU 1.3 (da_Chris86 21.11.2026 19:25, WK Store: "nicht dass ich beim Antippen die Sicherung mit lösche"): nimmt ✕ auf dem Kopf gar
         * nichts mit (alle Teile nur einzeln), stand hier trotzdem jeder Teil unter "Das wird gelöscht" - jetzt steht da, dass es nichts ist */
        if (einz > 0 && frei == 0) {
            ab[i++] = (k_absatz){ T("Das wird gelöscht", "This will be deleted"), rt_offen >= 0 ? T("Hier lässt sich nichts im Ganzen anhaken – den Teil mit ✕ öffnen und jeden Eintrag einzeln wählen.", "Nothing to tick as a whole here – open the part with ✕ and choose each entry individually.") : T("Hier lässt sich nichts im Ganzen anhaken – die Kachel mit ✕ öffnen und jeden Eintrag einzeln wählen.", "Nothing to tick as a whole here – open the tile with ✕ and choose each entry individually."), N_TEXT, NULL };
        } else {
            /* Prüfung 760 P3-3: alles hier geht nur zusammen mit etwas anderem (Zusatzinhalte eines installierten Spiels) - ✕ nimmt nichts, solange
             * das andere nicht gewählt ist; dann kein "Das wird gelöscht", "Danach" sagt es ("Geht nur zusammen mit dem Spiel weg") */
            bool mitgeher = frei == 0 && einz == 0; for (int j = 0; j < n && mitgeher; j++) if (((const eintrag *)bl->teile.e[j])->Wahl) mitgeher = false;
            if (!mitgeher) ab[i++] = (k_absatz){ T("Das wird gelöscht", "This will be deleted"), VERB(fa, teile, "."), N_TEXT, NULL };
        }
        ab[i++] = (k_absatz){ T("Danach", "Afterwards"), da, N_TEXT, NULL };
        const char *hw = NULL;
        if (al_zeile_alle(b)) hw = NULL;   /* Prüfung 758 P2: Kopf der Installationsdateien - ✕ nimmt alle, nichts bleibt aus; dass sie endgültig weg sind, sagt der Kasten unten */
        else if (einz > 0 && frei == 0) hw = rot ? T("Was rot ist, ist danach endgültig weg.", "What is red is gone for good afterwards.") : NULL;
        else if (rot > 0 && al_rot_jb(b) == rot) hw = rot == 1 ? T("✕ lässt hier 1 Teil aus, ohne den der Jailbreak nicht startet.",
                                                               "✕ leaves out 1 part here the jailbreak needs to start.")
                                                           : a_fmt(fa, T("✕ lässt hier %d Teile aus, ohne die der Jailbreak nicht startet.",
                                                                         "✕ leaves out %d parts here the jailbreak needs to start."), rot);
        /* 1.4 (PS5-Prüfung 26.11.2026 09:20, Cyberpunk/GTA V: der Satz war unten noch abgeschnitten) - kürzer; dass die Teile einzeln gehen,
         * steht an ihren Zeilen */
        else if (rot > 0) hw = rot == 1 ? T("✕ lässt hier 1 Teil aus, der endgültig weg wäre.",
                                            "✕ leaves out 1 part here that would be gone for good.")
                                        : a_fmt(fa, T("✕ lässt hier %d Teile aus, die endgültig weg wären.",
                                                      "✕ leaves out %d parts here that would be gone for good."), rot);
        else if (einz > 0) hw = einz == 1 ? T("1 Teil geht nur einzeln: ✕ auf dieser Zeile lässt ihn aus.", "1 part only goes individually: ✕ on this row leaves it out.")
                                          : a_fmt(fa, T("%d Teile gehen nur einzeln: ✕ auf dieser Zeile lässt sie aus.", "%d parts only go individually: ✕ on this row leaves them out."), einz);
        /* NEU 2.0 (Runde 3): aufklappbare Zeile Spiel/App in der geöffneten Kachel - deutlich sagen, was nur einzeln geht und wie */
        if (rt_offen >= 0 && rt_block < 0 && einz > 0 && bl->kopf && (bl->kopf->Kat == 1 || bl->kopf->Kat == 6) && al_klapp(b) && al_klapp(b) < 3) {
            const char *nm = ""; int q = 0;
            for (int j = 0; j < n && q < 3; j++) { eintrag *e = bl->teile.e[j]; if (ablauf_eintrag_gesperrt(&A, e, &g) || !KB_EINZ(e)) continue; nm = VERB(fa, nm, q ? ", " : "", teil_name(b, e)); q++; }
            const char *nh = VERB(fa, T("Nur einzeln: ", "Individually only: "), nm, T(" – → klappt die Zeile auf, dort einzeln anhaken.", " – → opens the row, tick it there."));
            if (i < 8) { memmove(&ab[1], &ab[0], sizeof(k_absatz) * (size_t)i); ab[0] = (k_absatz){ NULL, nh, rot ? N_ROT : N_GELB, rot ? SYM_WARNUNG : SYM_INFO }; i++; }
            hw = NULL;
        }
        if (hw) ab[i++] = (k_absatz){ NULL, hw, rot ? N_ROT : N_GELB, rot ? SYM_WARNUNG : SYM_INFO };
        /* NEU 1.4 (da_Chris86 25.11.2026: "Was rot ist ..." und darunter der rote Kasten sagten dasselbe, der Satz war abgeschnitten): der Kasten
         * unten sagt, was ✕ auf DIESER Zeile bewirkt - rote Teile lässt ✕ hier aus, dafür steht der Hinweis darüber. Nimmt ✕ hier gar nichts mit,
         * gibt es keinen Kasten */
        if (!(einz > 0 && frei == 0)) { al_status(a, schild_text(sk, k)); al_status_jb(a, sk); }
        /* Prüfung 748 P3-8: in der geöffneten Kachel steht keine Warnung unter der Zeile (alte Liste: al_kopf_zeile) - ist ein roter Teil
         * angehakt (z. B. einzeln die Spieldatei eines ShadowMount-Spiels), steht die Warnung aus 1.9 hier ganz oben */
        if (rt_offen >= 0) {
            const char *wn = al_warnung(b);
            if (wn) {
                bool wjb = false; for (int q = 0; q < n; q++) { const eintrag *e = bl->teile.e[q]; if (e->Wahl && e->Jailbreak && kern_ampel(e) == AMPEL_ROT) wjb = true; }
                if (i >= 8) i = 7;
                memmove(&ab[1], &ab[0], sizeof(k_absatz) * (size_t)i); ab[0] = (k_absatz){ NULL, wn, wjb ? N_ORANGE : N_ROT, wjb ? SYM_JAILBREAK : SYM_WARNUNG }; i++;
            }
        }
        KD(block_bild(bl), k, bl->name, unter_b, ab, i, (const char *)bl->kopf + 1);
        return;
    }
    #undef KB_EINZ
    /* eine Zeile (Block aus einer Zeile oder ein Teil) */
    const char *grund = NULL; bool gesp = ablauf_eintrag_gesperrt(&A, f, &grund);
    const char *gr = h_trim(fa, ablauf_eintrag_groesse(&A, f)); int o = anzeige_ort(f);
    const char *unter = VERB(fa, gr, o != ORT_INTERN ? VERB(fa, gr[0] ? " · " : "", kern_ort_name(o)) : "");
    const char *nm, *ws; zeile_teilen(f, k, &nm, &ws);
    int a = kern_ampel(f);
    const char *da = kern_art_info(fa, f); if (!da[0]) da = kern_folge(f);
    int i = 0;
    /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 3): eine Zeile, die sich gar nicht wählen lässt, braucht kein "Danach" - dann steht der Grund da */
    bool nie_waehlbar = gesp && grund && grund[0] && (f->Gesperrt || kern_nur_mit_spiel(K, f));
    if (f->Jailbreak && !gesp) ab[i++] = (k_absatz){ T("Achtung", "Caution"), kern_jb_hinweis(fa, f), N_ORANGE, SYM_JAILBREAK };
    else if (f->Bezug && !gesp) ab[i++] = (k_absatz){ T("Hinweis", "Note"), f->Bezug, N_ORANGE, SYM_JAILBREAK };   /* NEU 1.3 */
    if (f->Achtung && !gesp) ab[i++] = (k_absatz){ T("Achtung", "Caution"), f->Achtung, N_GELB, SYM_WARNUNG };   /* NEU 1.9 (GitHub #9) */
    if (ordner_zeigen) {   /* E-2712-20: vor "Das wird gelöscht" - die Option ist an, also zuerst; mit dem, was von selbst mitgeht (Prüfung 760 P3-2) */
        pliste op = {0}; pl_add(fa, &op, f); if (!gesp) { al_ordner_dazu(&op); rt_ordner_dazu(b, &op); }
        ab[i++] = (k_absatz){ T("Ordner", "Folders"), ordner_text_aus((const eintrag *const *)op.e, op.n, ORDNER_KARTE), N_TEXT, NULL };
    }
    if (f->Sich) {   /* E-2912-08/-09: was darin ist und wem es gehört - die Account-ID braucht man, um nach einer Neueinrichtung sein Konto wieder zu erkennen */
        const char *kid = f->Sich->id, *rp = kid ? kern_konto_fernspiel(fa, kid) : NULL;
        if (f->Sich->inhalt && f->Sich->inhalt[0]) ab[i++] = (k_absatz){ T("Darin gesichert", "Backed up in it"), f->Sich->inhalt, N_TEXT, NULL };
        if (kid) ab[i++] = (k_absatz){ T("Account-ID", "Account ID"), VERB(fa, "0x", kid, rp ? a_fmt(fa, T(" · für Remote Play: %s", " · for Remote Play: %s"), rp) : ""), N_TEXT, NULL };
        else if (f->Sich->art == SICH_KONTO && f->Sich->eigene) ab[i++] = (k_absatz){ T("Account-ID", "Account ID"), T("Keine gefunden.", "None found."), N_TEXT, NULL };
    }
    else ab[i++] = (k_absatz){ nie_waehlbar ? NULL : T("Das wird gelöscht", "This will be deleted"), ohne_ort_vorne(kern_zeile_anzeige(fa, f)), N_TEXT, NULL };   /* 30.12.2026: Gesperrtes wird nie gelöscht - nur sein Name, darunter "Warum gesperrt" */
    if (nie_waehlbar) ab[i++] = (k_absatz){ T("Warum gesperrt", "Why locked"), grund, N_TEXT, NULL };
    else {
        ab[i++] = (k_absatz){ T("Danach", "Afterwards"), da, N_TEXT, NULL };
        if (gesp && grund && grund[0]) ab[i++] = (k_absatz){ NULL, grund, N_GELB, SYM_SCHLOSS };
    }
    if (gesp && al_geht_mit(f)) { kasten_status_art = 4; kasten_status = T("Geht mit, sobald du wählst, wozu es gehört.", "Goes along when you select what it belongs to."); }   /* F-070: "bleiben immer" stimmte hier nicht (Store-Bilder, Update, Backport ...) */
    else if (gesp) { kasten_status_art = 4; kasten_status = T("Gesperrte Einträge bleiben immer – der Grund steht in der Zeile.", "Locked entries always stay – the reason is in the row."); }
    else { al_status(a, schild_text(f, k)); al_status_jb(a, f); }
    if (rt_offen >= 0 && !gesp) {   /* NEU 2.0 (wie 1.9 al_kopf_zeile, auch bei EINEM Eintrag): angehakt und danach endgültig weg - Warnung ganz oben */
        const char *wn = al_warnung_e(f);
        if (wn) { if (i >= 8) i = 7; memmove(&ab[1], &ab[0], sizeof(k_absatz) * (size_t)i); ab[0] = (k_absatz){ NULL, wn, f->Jailbreak ? N_ORANGE : N_ROT, f->Jailbreak ? SYM_JAILBREAK : SYM_WARNUNG }; i++; }
    }
    /* NEU 1.3 (PS5-Test 21.11.2026: "nanodns – Einstellungen" zeigte nur "NE", der Block nanoDNS hat ein Bild): ein Teil ohne eigenes Bild
     * zeigt das Bild seines Blocks - gilt für jeden Block */
    const eintrag *rb = f;
    { const char *kb = bild_kennung(f); if ((!kb || bild_fehlt(kb)) && al_mehr(b)) { const eintrag *bb = block_bild(bl); if (bb) rb = bb; } }
    KD(rb, k, nm, unter, ab, i, f);
}
#undef KD
static void al_kasten(int x, int y, int w, int h, int k)
{
    kasten_d d; memset(&d, 0, sizeof d); al_kasten_daten(w, k, &d);
    kasten_status_art = d.st_art; kasten_status = d.st;
    kasten_zeichnen(x, y, w, h, d.bild, d.k, d.titel, d.unter, d.ab, d.n, d.wer);
}
/* ---- eine Zeile der Liste: Kopf eines Blocks (zweizeilig) bzw. Teil eines aufgeklappten Blocks */
/* NEU 1.1 (Entwurf "2 – Auswählen", da_Chris86 15.11.2026 "Die Vorlage ist das neue Design"): Zeile mit Haken (42), Bild (76, sonst Kürzel
 * auf Farbe), Name (28) und darunter grau, was es ist und was danach passiert; rechts der Ort als Kästchen und die Größe. Angehakt und
 * danach endgültig weg: goldener (Jailbreak) bzw. roter Rahmen mit Warnung unter der Zeile (Entwurf 2b). Gesperrt: ausgegraut mit Schloss. */
static const char *ort_lang(int o) { return o == ORT_M2 ? "M.2" : o == ORT_ERW ? T("Erweiterter Speicher", "Extended storage") : o == ORT_USB_LAUFWERK ? "USB" : T("Intern", "Internal"); }
static const char *al_orte(int b)   /* "Intern + USB" */
{
    bool da[4] = { false, false, false, false }; const char *t = "";
    for (int i = 0; i < AL.bl[b].teile.n; i++) { int o = anzeige_ort(AL.bl[b].teile.e[i]); if (o >= 0 && o < 4) da[o] = true; }
    for (int o = 0; o < 4; o++) if (da[o]) t = t[0] ? VERB(fa, t, " + ", ort_lang(o)) : ort_lang(o);
    return t;
}
/* NEU 2.0 (B12, .24 25.12.2026): Stand dieses Eintrags in der neuesten Sicherung als "25.12., 15:49" - NULL = nicht gesichert. Nur Anzeige. */
static const char *gesichert_text(const eintrag *f)
{
    long long z = ablauf_gesichert_am(kern_sicherung_schluessel(fa, f));
    if (z <= 0) return NULL;
    time_t t = (time_t)z; struct tm tm; char d[48] = "";
    if (!localtime_r(&t, &tm) || tm.tm_year < 100) return NULL;
    strftime(d, sizeof d, T("%d.%m., %H:%M", "%d/%m, %H:%M"), &tm);
    return a_kopie(fa, d);
}
/* NEU 2.0: Warnung für EINEN Eintrag (Teil eines geöffneten Teils, Info-Karte) - dieselben Sätze wie al_warnung (1.9 app.c) */
static const char *al_warnung_e(const eintrag *e)
{
    if (!e || e == &RESTE_ZEILE || !e->Wahl || kern_ampel(e) != AMPEL_ROT) return NULL;
    if (e->Jailbreak) return T("Danach startet dein Jailbreak über diesen Weg nicht mehr. Du brauchst einen anderen Einstieg.", "Afterwards your jailbreak no longer starts this way. You need another entry point.");
    const char *g = gesichert_text(e);
    if (g) return a_fmt(fa, T("Gesichert am %s – mit „Backup“ zurückholbar.", "Backed up on %s – can be restored with \"Backup\"."), g);
    return T("Danach endgültig weg – das lässt sich nicht zurückholen.", "Gone for good afterwards – this cannot be brought back.");
}
static const char *al_warnung(int b)   /* Warnung unter der Zeile (NULL = keine) */
{
    if (b < 0 || b >= AL.n || AL.bl[b].kopf == &RESTE_ZEILE) return NULL;
    const kblock *bl = &AL.bl[b]; int rw = 0; bool jb = false;
    for (int i = 0; i < bl->teile.n; i++) { const eintrag *e = bl->teile.e[i]; if (e->Wahl && kern_ampel(e) == AMPEL_ROT) { rw++; if (e->Jailbreak) jb = true; } }
    if (!rw) return NULL;
    if (jb) return T("Danach startet dein Jailbreak über diesen Weg nicht mehr. Du brauchst einen anderen Einstieg.", "Afterwards your jailbreak no longer starts this way. You need another entry point.");
    {   /* NEU 2.0 (B12): alles Rote davon ist gesichert - dann nicht "lässt sich nicht zurückholen" */
        const char *gd = NULL; bool alle = true;
        for (int i = 0; i < bl->teile.n && alle; i++) { const eintrag *e = bl->teile.e[i]; if (!e->Wahl || kern_ampel(e) != AMPEL_ROT) continue; const char *g = gesichert_text(e); if (!g) alle = false; else if (!gd) gd = g; }
        if (alle && gd) return a_fmt(fa, T("Gesichert am %s – mit „Backup“ zurückholbar.", "Backed up on %s – can be restored with \"Backup\"."), gd);
    }
    if (bl->teile.n > 1) return rw == 1 ? T("1 Teil davon ist danach endgültig weg.", "1 part of it is gone for good afterwards.")
                                        : a_fmt(fa, T("%d Teile davon sind danach endgültig weg.", "%d parts of it are gone for good afterwards."), rw);
    return T("Danach endgültig weg – das lässt sich nicht zurückholen.", "Gone for good afterwards – this cannot be brought back.");
}
static bool al_warnung_jb(int b) { const kblock *bl = &AL.bl[b]; for (int i = 0; i < bl->teile.n; i++) { const eintrag *e = bl->teile.e[i]; if (e->Wahl && e->Jailbreak && kern_ampel(e) == AMPEL_ROT) return true; } return false; }
static void haken42(int x, int y, int z, bool gesperrt, bool jb)   /* 0 leer, 1 teilweise, 2 gewählt */
{
    flaeche rf = { false, V1(0, 0), 0x4A5B78, 1, 1, 2, 0, 0 };
    if (gesperrt) {   /* gestrichelt wirkt im Entwurf - hier gedämpfter Rand mit Schloss */
        rf.rand = 0x3B4A63; flaeche_zeichnen(x, y, 42, 42, 11, &rf); symbol(SYM_SCHLOSS, x + 9, y + 9, 24, S_GRAU); return;
    }
    uint32_t f = jb ? S_GOLD : S_BLAU;
    if (z == 2) { rund(x, y, 42, 42, 11, f); symbol(SYM_HAKEN, x + 7, y + 7, 28, jb ? 0x241A05 : 0xFFFFFF); }
    else if (z == 1) { rf.rand = f; flaeche_zeichnen(x, y, 42, 42, 11, &rf); rund(x + 11, y + 19, 20, 4, 2, f); }
    else flaeche_zeichnen(x, y, 42, 42, 11, &rf);
}
static void ort_kaestchen(int xr, int cy, const char *o)   /* rechtsbündig bis xr */
{
    if (!o || !o[0]) return;
    int w = textbreite(0, 24, o) + 16, x = xr - w;
    flaeche f = { false, V1(0, 0), 0x2A3B57, 1, 1, 1, 0, 0 }; flaeche_zeichnen(x, cy - 18, w, 36, 8, &f);
    text(x + 8, cy + 8, 0, 24, S_TEXT2, o);
}
static int ort_kaestchen_breite(const char *o) { return o && o[0] ? textbreite(0, 24, o) + 16 : 0; }
/* NEU 1.1 (da_Chris86 16.11.2026 15:55): Ebene eines Teils im Block (kern_bloecke) - 1 Teil, 2 Kopf einer Untergruppe, 3 Teil darin */
static int teil_ebene(const kblock *bl, int t) { return t == 0 ? 0 : bl->ebene ? bl->ebene[t] : 1; }
/* Name eines Teils in einer Untergruppe ohne den Namen ihres Kopfs ("Fallout Shelter – Starter (Playden)" -> "Starter (Playden)") */
static const char *unter_name(const kblock *bl, int t, const char *name)
{
    if (teil_ebene(bl, t) != 3) return name;
    for (int u = t - 1; u > 0; u--) if (teil_ebene(bl, u) == 2) { const char *r = nach_name(name, al_name(bl->teile.e[u])); return r ? r : name; }
    return name;
}
/* NEU 1.8 (Befund I9: "Gesperrt: Gesperrt – der Game Compressor …"): "Gesperrt: " nur vorne anfügen, wenn der Grund nicht schon so beginnt */
static const char *gesperrt_text(const char *g)
{
    const char *v = T("Gesperrt: ", "Locked: "); size_t l = strlen(v); while (l && (v[l - 1] == ' ' || v[l - 1] == ':')) l--;
    return !strncmp(g, v, l) ? g : VERB(fa, v, g);
}
static void al_kopf_zeile(int ox, int ow, int ry, int b, int k, bool fok, const char *gleich, const char *was_gleich)
{
    (void)gleich; (void)was_gleich;
    const kblock *bl = &AL.bl[b]; const char *g;
    bool reste = bl->kopf == &RESTE_ZEILE, einzeln = bl->teile.n == 1 && !reste;
    eintrag *f0 = bl->teile.e[0];
    bool gesp = einzeln && ablauf_eintrag_gesperrt(&A, f0, &g);
    const char *warn = al_warnung(b); bool wjb = warn && al_warnung_jb(b);
    int h = AL_KOPF + (warn ? AL_WARN : 0), cy = ry + AL_KOPF / 2;
    if (warn) {   /* Entwurf 2b: Rahmen um Zeile und Warnung */
        uint32_t wf = wjb ? S_GOLD : N_ROT;
        flaeche fl = { false, V1(wjb ? 0x1A1608 : 0x200C0C, .9f), wf, 1, 1, 2, 0, 0 };
        leuchten(ox, ry, ow, h, 14, 16, wf, .2f); flaeche_zeichnen(ox, ry, ow, h, 14, &fl);
    } else if (fok) fokus11(ox, ry, ow, AL_KOPF, 14, 2);
    if (warn && fok) { flaeche r = { false, V1(0, 0), S_BLAU_H, 1, 1, 3, 0, 0 }; flaeche_zeichnen(ox - 2, ry - 2, ow + 4, h + 4, 16, &r); }
    haken42(ox + 16, cy - 21, einzeln ? (f0->Wahl ? 2 : 0) : al_zustand(b), gesp, k == 7 || (einzeln && f0->Jailbreak));
    bild_kachel11(ox + 74, ry + 5, 76, 17, reste ? NULL : block_bild(bl), k, einzeln ? al_name(f0) : (bl->name ? bl->name : ""), gesp ? .55f : 1.f);
    int nx = ox + 74 + 76 + 16, xr = ox + ow - 16;
    const char *gr = gesp ? "–" : einzeln ? h_trim(fa, ablauf_eintrag_groesse(&A, f0)) : block_groesse(b);
    text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, gr);
    const char *ok = reste ? "" : einzeln ? ort_lang(anzeige_ort(f0)) : al_orte(b);
    int gw = textbreite(1, 26, gr); if (gw < 116) gw = 116;
    int okx = xr - gw - 16; ort_kaestchen(okx, cy, ok);
    int rechts = okx - ort_kaestchen_breite(ok) - 16;
    /* Name und Unterzeile */
    const char *name, *was;
    if (einzeln) zeile_teilen(f0, k, &name, &was);
    else { name = bl->name ? bl->name : ""; was = a_fmt(fa, bl->ohne_kachel ? T("%d Teile · ohne Kachel", "%d parts · no tile") : T("%d Teile", "%d parts"), bl->teile.n); }
    const char *folge = reste ? T("nichts geht verloren", "nothing is lost") : schild_text(einzeln ? f0 : bl->kopf, k);
    const char *unter = gesp && g && g[0] ? gesperrt_text(g)
                      : was[0] && folge && folge[0] && strcmp(was, folge) ? VERB(fa, was, " · ", folge) : was[0] ? was : folge ? folge : "";
    uint32_t nf = gesp ? S_GRAU : S_TEXT_W;
    if (unter[0]) {
        name_zeichnen(nx, ry + 39, 2, 28, 24, nf, name, rechts - nx, fok, einzeln ? (const void *)f0 : (const void *)bl->kopf);
        text_passend(nx, ry + 72, 0, 24, 18, gesp ? S_TEXT2 : S_GRAU, unter, rechts - nx);
    } else name_zeichnen(nx, cy + 10, 2, 28, 24, nf, name, rechts - nx, fok, einzeln ? (const void *)f0 : (const void *)bl->kopf);
    if (warn) {   /* Warnung unter der Zeile (Entwurf 2b) */
        int wx = ox + 16 + 58, wy = ry + AL_KOPF, ww = ow - 16 - 58 - 16, wh = AL_WARN - 12;
        if (wjb) gold11(wx, wy, ww, wh, 12, 1);
        else { flaeche f = { false, V2(135, N_ROT, .22f, 0x2A0D0D, .55f), N_ROT, 1, 1, 1, 0, 0 }; flaeche_zeichnen(wx, wy, ww, wh, 12, &f); }
        symbol(SYM_WARNUNG, wx + 16, wy + wh / 2 - 16, 32, wjb ? S_GOLD : N_ROT);
        passend p = einpassen(0, 26, 26, 20, warn, ww - 16 - 32 - 16 - 16, 2); p.lh = p.gr + 4;
        int ty = wy + (wh - p.z.n * p.lh) / 2 + p.gr - 4;
        for (int i = 0; i < p.z.n; i++) text(wx + 16 + 32 + 16, ty + i * p.lh, 0, p.gr, wjb ? S_GOLD_T : 0xFFD0CE, p.z.z[i]);
    }
}
static void al_teil_zeile(int ox, int ow, int ry, int b, int t, int k, bool fok, const char *gleich)
{
    (void)gleich;
    const kblock *bl = &AL.bl[b]; const char *g;
    eintrag *f = bl->teile.e[t]; int cy = ry + AL_TEIL / 2;
    if (fok) fokus11(ox, ry, ow, AL_TEIL, 12, 2);
    bool gesp = ablauf_eintrag_gesperrt(&A, f, &g);
    int eb = teil_ebene(bl, t), ein = eb == 3 ? 44 : 0;   /* NEU 1.1: Untergruppe eingerückt, ihr Kopf mit Bild */
    haken42(ox + 74 + ein, cy - 21, f->Wahl ? 2 : 0, gesp, k == 7 || f->Jailbreak);
    int nx = ox + 74 + ein + 42 + 16, xr = ox + ow - 16;
    if (eb == 2) { bild_kachel11(nx, cy - 18, 36, 8, f, k, al_name(f), gesp ? .55f : 1.f); nx += 36 + 12; }
    const char *gr = gesp ? "–" : h_trim(fa, ablauf_eintrag_groesse(&A, f));
    text_rechts(xr, cy + 10, 1, 26, S_TEXT_W, gr);
    const char *ok = ort_lang(anzeige_ort(f));
    int gw = textbreite(1, 26, gr); if (gw < 116) gw = 116;
    int okx = xr - gw - 16; ort_kaestchen(okx, cy, ok);
    int rechts = okx - ort_kaestchen_breite(ok) - 16;
    const char *name = bl->kopf == &RESTE_ZEILE ? ohne_ort_vorne(kern_zeile_anzeige(fa, f)) : unter_name(bl, t, ohne_jb_start(teil_name(b, f), k));
    const char *zu = gesp && g && g[0] ? gesperrt_text(g) : schild_text(f, k);
    int zb = zu && zu[0] ? textbreite(0, 24, zu) : 0;
    /* NEU 1.3 (auf der PS5 gesehen 21.11.2026 18:22: "Gesperrt: Geht nur zusammen mit dem Spiel we…", bei langen Namen "Geht nur zusammen m…"):
     * passt der Sperrgrund "nur mit dem Spiel" nicht neben den Namen, steht er in der Zeile kurz da - der ganze Satz steht im Kasten rechts. */
    if (gesp && zb && kern_nur_mit_spiel(K, f) && textbreite(2, 26, name) + 14 + zb > rechts - nx) {
        zu = T("Gesperrt: nur mit dem Spiel", "Locked: only with the game"); zb = textbreite(0, 24, zu);
    }
    int nmax = rechts - nx - (zb ? zb + 14 : 0); if (nmax < (rechts - nx) / 2) nmax = (rechts - nx) / 2;
    /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 13:3x: "PS5-Cooling-Center – Einstellungen – erkannt, nicht be…"): der Name geht vor - passt er
     * neben dem grauen Zusatz ("neu einrichten") auch in der kleinsten Schrift nicht, entfällt der Zusatz in dieser Zeile (er steht im Kasten
     * rechts). Ein Sperrgrund bleibt immer stehen. */
    /* NEU 1.8 (da_Chris86 09.12.2026 22:29 "ja"): ausgenommen eine rote Folge ("geht für immer verloren") - die bleibt immer stehen, dann
     * wird der Name gekürzt (auf Spanisch fiel sonst die Warnung weg). Der Browser macht es genauso (fern_seite.html). */
    if (zb && !gesp && textbreite(2, 22, name) > nmax && kern_ampel(f) != AMPEL_ROT) { zb = 0; nmax = rechts - nx; }
    int nb = name_zeichnen(nx, cy + 10, 2, 26, 22, gesp ? S_GRAU : S_TEXT_W, name, nmax, fok, f);
    if (zb) text_passend(nx + nb + 14, cy + 10, 0, 24, 18, gesp ? S_TEXT2 : S_GRAU, zu, rechts - nx - nb - 14);
}
/* NEU 1.9 (da_Chris86 20.12.2026: Sichern & Wiederherstellen "genau das gleiche User Interface wie Bereinigen", wenig neuer Code): Fußleiste
 * der Liste als Baustein - links die Tasten (art: Taste, -1 Kappenpaar k "L1R1", -2 →, -3 ←, 0 mit t NULL = keine), rechts der große Knopf
 * (wt, Zeichen wsym, auswahl = hell) */
typedef struct { int art; const char *k, *t; } fl_knopf;
static const char *fuss_gewaehlt11;   /* NEU 2.0 (Vorlage 26.12.2026): "Gewählt: 146,1 GB" links vom großen Knopf - gilt für den nächsten Aufruf */
static void fuss_liste11(const fl_knopf *tn, int n, const char *wt, const float *wsym, bool auswahl)
{
    const char *gwt = fuss_gewaehlt11; fuss_gewaehlt11 = NULL; int gwb = gwt && gwt[0] ? textbreite(1, 24, gwt) + 28 : 0;
    if (wt) {
        int bw = 24 + 32 + 16 + textbreite(1, 26, wt) + 24, bh = 60, bx = BREITE - R11_X - bw, by = FUSS11_Y + 22 - bh / 2;
        if (auswahl) { leuchten(bx, by, bw, bh, 16, 20, S_BLAU, .45f); flaeche f = F_HAUPT11(); flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
        else { flaeche f = F_NEBEN11(); flaeche_zeichnen(bx, by, bw, bh, 16, &f); }
        ring(bx + 24 + 16, by + bh / 2, 14.5f, 1.8f, auswahl ? S_TEXT_W : S_GRAU2); symbol(wsym, bx + 24 + 9 - (wsym[0] > 14 ? 1 : 0), by + bh / 2 - 7, 14, auswahl ? S_TEXT_W : S_GRAU2);
        text(bx + 24 + 32 + 16, gl11(by, bh, 26), 1, 26, auswahl ? S_TEXT_W : S_GRAU, wt);
    }
    if (!tn || n <= 0) return;
    int cy = FUSS11_Y + 22, x = R11_X;
    /* 1.7 (Rundgang in 6 Sprachen, Französisch): passt die Leiste nicht neben "Weiter zum Löschen", erst Schrift und Abstände kleiner */
    int fgr = 24, fab = 12;
    {
        int grenze = BREITE - R11_X - (wt ? 24 + 32 + 16 + textbreite(1, 26, wt) + 24 : 0) - 16 - gwb;
        for (; fgr >= 18; fgr -= 2, fab = fgr >= 22 ? 12 : 8) {
            int s = x;
            for (int i = 0; i < n; i++) {
                if (!tn[i].t) continue;
                int kq = tn[i].art >= 0 || tn[i].art <= -2 ? 42 : 0;
                if (tn[i].art == -1) { char a[3] = { tn[i].k[0], tn[i].k[1], 0 }, b[3] = { tn[i].k[2], tn[i].k[3], 0 }; kq = textbreite(1, 22, a) + 14 + 12 + textbreite(1, 22, b) + 14; }
                s += FUSS_PILLE_L + kq + 12 + textbreite(1, fgr, tn[i].t) + FUSS_PILLE_R + fab;
            }
            if (s - fab <= grenze) break;
            if (fgr == 18) {   /* NEU 2.0: passt auch klein nicht - zuerst "Gewählt: …" weglassen (die Pille oben zeigt die Auswahl), dann wie bisher */
                if (gwb) { gwb = 0; grenze = BREITE - R11_X - (wt ? 24 + 32 + 16 + textbreite(1, 26, wt) + 24 : 0) - 16; fgr = 26; fab = 12; continue; }
                break;
            }
        }
    }
    if (gwb) {   /* NEU 2.0 (Vorlage): "Gewählt: 146,1 GB" links vom großen Knopf */
        int bx0 = wt ? BREITE - R11_X - (24 + 32 + 16 + textbreite(1, 26, wt) + 24) : BREITE - R11_X;
        text_rechts(bx0 - 24, gl11(FUSS11_Y, 44, 24), 1, 24, S_TEXT_W, gwt);
    }
    for (int i = 0; i < n; i++) {
        if (!tn[i].t) continue;
        /* NEU 1.1 (17:58): jede Taste auf eigener heller Fläche, weiß (wie fuss11) - erst die Breite, dann zeichnen */
        int kw = tn[i].art >= 0 || tn[i].art <= -2 ? 42 : 0;
        char a[3] = { 0 }, b[3] = { 0 };
        if (tn[i].art == -1) { a[0] = tn[i].k[0]; a[1] = tn[i].k[1]; b[0] = tn[i].k[2]; b[1] = tn[i].k[3]; kw = textbreite(1, 22, a) + 14 + 12 + textbreite(1, 22, b) + 14; }
        int w = fuss_pille11(x, cy, kw + 12 + textbreite(1, fgr, tn[i].t)), xi = x + FUSS_PILLE_L;
        if (tn[i].art == -2 || tn[i].art == -3) { ring(xi + 21, cy, 19.5f, 1.6f, S_TEXT_W); symbol(tn[i].art == -2 ? SYM_RECHTS : SYM_LINKS, xi + 11, cy - 10, 20, S_TEXT_W); }
        else if (tn[i].art >= 0) knopf11((knopfart)tn[i].art, xi, cy, S_TEXT_W);
        else { int wa = kappe11(xi, cy, a, S_TEXT_W); kappe11(xi + wa + 12, cy, b, S_TEXT_W); }
        text(xi + kw + 12, gl11(FUSS11_Y, 44, fgr), 1, fgr, S_TEXT_W, tn[i].t); x += w + fab;
    }
}
/* ---- der Bildschirm */
static void schirm_liste(void)
{
    /* NEU 1.1 (Entwurf 15.11.2026, Seite "2 – Auswählen"): Bereiche als Reiter oben (L1/R1), die Einträge in der Mitte, rechts der
     * Kasten zum markierten Eintrag; die Auswahl steht oben rechts, "Weiter zum Löschen" (□) unten rechts. Die Bedienung der Liste
     * (↑↓, ✕, Blöcke mit Teilen) ist wie bisher. */
    hintergrund11();
    ablauf_texte_frei(&A);
    sicht_neu();
    fokus_zone = 1;
    /* NEU 2.0 (N4): erst die Kacheln; geöffnet zeigt die Liste nur die Blöcke dieser Kachel (Bereich je Block: sein Kopf) */
    rt_ordnen();
    if (rt_offen < 0) { bilder_neu = 0; schirm_kacheln(); return; }   /* NEU 2.0: auch in der Übersicht je Bild wieder 2 neue Bilder (sonst blieben nach den ersten zwei alle Buchstaben) */
    al_ordnen_titel();
    int k = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1;
    bilder_neu = 0;
    /* Auswahl insgesamt */
    int gw = 0; long long gb = 0; bool galle = true, ggek = false, rot = false, jbw = false;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i]; if (!f->Wahl) continue;
        gw++; if (kern_ampel(f) == AMPEL_ROT) rot = true; if (f->Jailbreak) jbw = true;
        groesse *g = kern_eintrag_groesse_in(K, fa, f, true); if (!g) galle = false; else { gb += g->Bytes; if (g->Gekappt) ggek = true; }
    }
    /* Kopf: Schriftzug | Was soll weg? ... Schritte, Auswahl-Pille */
    {
        int cy = R11_O + 22, x = R11_X;
        x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
        const char *pt = gw == 0 ? T("Nichts ausgewählt", "Nothing selected")
                                 : VERB(fa, a_fmt(fa, T("%d ausgewählt", "%d selected"), gw), galle ? VERB(fa, " · ", groesse_von(fa, gb, ggek)) : "");
        int pw = 24 + 34 + 12 + textbreite(1, 26, pt) + 24, px = BREITE - R11_X - pw;
        {   /* NEU 1.5: Titel und Warn-Pillen nur bis zum Optionen-Knopf (vorher liefen sie auf es/pt hinein) */
            const char *ot0 = T("Optionen", "Options"); int xr = px - 16 - (12 + 42 + 12 + textbreite(1, 26, ot0) + 22) - 12;
            int pb = warn_pillen11_breite(22); if (x + textbreite(1, 30, T("Was soll weg?", "What should go?")) + 24 + pb > xr) pb = warn_pillen11_breite(18);
            int tb = xr - x - 24 - pb > 160 ? xr - x - 24 - pb : 160, tg = 30; const char *ti = T("Was soll weg?", "What should go?"); while (tg > 22 && textbreite(1, tg, ti) > tb) tg--;   /* F-065: russischer Titel war abgeschnitten */
            ti = kuerzen(1, tg, ti, tb);
            text(x, gl11(cy - 22, 44, tg), 1, tg, S_TEXT, ti); x += textbreite(1, tg, ti) + 24;
            x = warn_pillen11_bis(x, cy, xr);
        }
        bool jbp = jbw && k == 7;
        if (jbp) gold11(px, cy - 25, pw, 50, 25, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .05f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(px, cy - 25, pw, 50, 25, &f); }
        symbol(SYM_HAKEN, px + 24, cy - 17, 34, gw ? (jbp ? S_GOLD : S_SYM) : S_GRAU2);
        text(px + 24 + 34 + 12, gl11(cy - 25, 50, 26), 1, 26, gw ? S_TEXT_W : S_GRAU, pt);
        /* NEU 1.3 (da_Chris86 20.11.2026: App und Browser gleich): Optionen-Knopf neben der Auswahl-Pille wie im Browser (fern_seite.html zListe) -
         * die Options-Taste öffnet hier das Menü, die Fußleiste ist voll. Die Schritte passen daneben (sonst in Kurzform). */
        const char *ot = T("Optionen", "Options");
        int ow = 12 + 42 + 12 + textbreite(1, 26, ot) + 22, ox = px - 16 - ow;   /* 1.4: Zeichen im Ring wie die Taste in der Fußleiste */
        { flaeche f = { false, V1(0xFFFFFF, .07f), 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(ox, cy - 25, ow, 50, 25, &f); }
        knopf11(KN_OPT, ox + 12, cy, S_TEXT_W);   /* NEU 1.4 (da_Chris86 25.11.2026): dasselbe Zeichen wie unten in der Leiste */
        text(ox + 12 + 42 + 12, gl11(cy - 25, 50, 26), 1, 26, S_TEXT_W, ot);
        if (rt_offen >= 0) version_kopf11(x + 8, ox - 16, cy);   /* NEU 2.0: Versions-Pille statt der Schritte */
        else schritte11_passend(x, ox - 12, cy, 2);   /* nur, wenn Platz ist (1.3: sonst in Kurzform) */
    }
    /* Reiter */
    int ty = R11_O + 50 + 20, th = 46;
    rt_reiterleiste(ty, th);   /* NEU 2.0 (N4) */
    statusleiste11(rt_reiter_ende, ty, th);   /* NEU 2.0 (Spez Punkt 1) */
    if (0) {
        int gws[8] = { 0 }; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; if (f->Wahl && f->Kat >= 0 && f->Kat < 8) gws[f->Kat]++; }
        const char *lab[8]; int lb[8], gesamt = 0;
        for (int i = 0; i < sicht_n; i++) {
            int kk = sicht[i], n = bereich_anzahl(kk);
            char z[48]; if (gws[kk]) { if (n > 999) snprintf(z, sizeof z, T("%d von 999+", "%d of 999+"), gws[kk] > 999 ? 999 : gws[kk]); else snprintf(z, sizeof z, T("%d von %d", "%d of %d"), gws[kk], n); }
            else snprintf(z, sizeof z, n > 999 ? "999+" : "%d", n);
            lab[i] = a_kopie(fa, z);
            lb[i] = 6 + 44 + 8 + textbreite(1, 24, kern_kat_name(kk)) + 8 + textbreite(2, 24, lab[i]) + 12;
            gesamt += lb[i] + 6;
        }
        int l1w = kappe11(0, -100, "L1", 0) , frei = BREITE - 2 * R11_X - 2 * (l1w + 8) - 20;   /* NEU 1.4: Platz für das Leuchten vor R1 */
        bool kompakt = gesamt > frei;   /* passt die Leiste nicht: nicht gewählte Reiter nur mit Symbol und Zahl (da_Chris86 15.11.2026 13:43) */
        int x = R11_X, cy = ty + th / 2;
        x += kappe11(x, cy, "L1", S_TEXT2) + 8;
        for (int i = 0; i < sicht_n; i++) {
            int kk = sicht[i]; bool akt = i == fokus_bereich, jb = kk == 7;
            bool name = !kompakt || akt;
            int w = 6 + 44 + 8 + (name ? textbreite(1, 24, kern_kat_name(kk)) + 8 : 0) + textbreite(2, 24, lab[i]) + 12;
            if (akt) {
                if (jb) { leuchten(x, ty, w, th, th / 2, 18, S_GOLD, .45f); rund(x, ty, w, th, th / 2, S_GOLD); }
                else { leuchten(x, ty, w, th, th / 2, 16, S_BLAU, .4f); rund(x, ty, w, th, th / 2, S_BLAU); }
                { flaeche d = { false, V1(0x0D1119, .6f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x + 6, cy - 17, 44, 34, 12, &d); }
            } else { flaeche f = { true, V1(0x19232E, .62f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, ty, w, th, th / 2, &f); }
            const bild11 *b = &b11_sym_k[kat_index11(kk)];
            if (b->px && b->w > 0 && b->h > 0) {   /* NEU 1.4 (da_Chris86 25.11.2026: "leicht eingedrückt der Controller"): im eigenen Seitenverhältnis statt in 36x30 gedrückt */
                int bw = 36, bh = 36 * b->h / b->w; if (bh > 30) { bh = 30; bw = 30 * b->w / b->h; }
                bild11_zeichnen(b, x + 10 + (36 - bw) / 2, cy - bh / 2, bw, bh, 0);
            }
            int tx = x + 6 + 44 + 8; uint32_t nf = akt ? (jb ? 0x241A05 : S_TEXT_W) : (jb ? S_GOLD : S_TEXT);
            if (name) { text(tx, gl11(ty, th, 24), 1, 24, nf, kern_kat_name(kk)); tx += textbreite(1, 24, kern_kat_name(kk)) + 8; }
            text(tx, gl11(ty, th, 24), 2, 24, akt ? nf : S_GRAU, lab[i]);
            x += w + 6;
        }
        kappe11(x + 20, cy, "R1", S_TEXT2);   /* NEU 1.4 (da_Chris86 25.11.2026): Abstand, damit R1 nicht im Leuchten des gewählten Reiters sitzt */
    }
    int y0 = ty + th + 20, ph = FUSS11_Y - 20 - y0, kw = 520, kx = BREITE - R11_X - kw, lx = R11_X, lw = kx - 24 - lx;
    /* NEU 2.0 (Spez Punkt 3/4, 26.12.2026): geöffnete Kachel - links Info-Karte, rechts Zeilenliste bzw. Raster der Aufnahmen */
    if (rt_offen >= 0 && rt_offen < RT.n) { rt_seite_offen(y0, ph, k); lw = BREITE - 2 * R11_X; goto rt_fuss; }
    /* Mitte: Einträge */
    karte11(lx, y0, lw, ph, 20);
    const char *gleich = NULL, *was_gleich = NULL;   /* 1.1: jede Zeile sagt selbst, was danach passiert (Entwurf) */
    int ox = lx + 16, ow = lw - 16 - 30, oy = y0 + 56, oh = y0 + ph - 8 - oy;
    {
        int n = bereich_anzahl(k);
        const char *rf = k == 7 ? T("was der Jailbreak zum Starten braucht", "what the jailbreak needs to start") : sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first");
        const char *gs = AL.k == k ? bereich_groesse_text(fa, AL.bl, AL.n) : "";   /* NEU 1.9: Summe des Reiters (al_ordnen lief oben) */
        const char *zt = VERB(fa, a_fmt(fa, "%d", n), EINTRAEGE(n), gs[0] ? " · " : "", gs, " · ", rf);
        if (rt_offen >= 0 && rt_offen < RT.n) {   /* NEU 2.0 (N4): geöffnete Kachel */
            int ze = 0; for (int i = 0; i < AL.n; i++) ze += AL.bl[i].teile.n;
            const char *g2 = bereich_groesse_text(fa, AL.bl, AL.n);
            zt = VERB(fa, RT.t[rt_offen].name, " · ", a_fmt(fa, "%d", ze), EINTRAEGE(ze), g2[0] ? " · " : "", g2);
            if (rt_block >= 0 && rt_block < AL.n) {   /* NEU 2.0 (N7): geöffneter Teil */
                const kblock *rb = &AL.bl[rt_block];
                zt = VERB(fa, RT.t[rt_offen].name, " › ", rb->name ? rb->name : "", " · ", a_fmt(fa, "%d", rb->teile.n), EINTRAEGE(rb->teile.n), " · ", block_groesse(rt_block));
            }
        }
        if (A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt) zt = VERB(fa, zt, a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), A.hg_n, A.hg_gesamt));
        text_passend(lx + 24, y0 + 40, 0, 24, 20, S_GRAU, zt, lw - 48 - 260);
    }
    if (rt_offen >= 0) { rt_teile_mitte(lx, y0, lw, ph, k); goto rt_rechts; }   /* NEU 2.0 (N7): Teile als Kacheln statt Liste */
    al_zeile *z = a_hole(fa, sizeof(al_zeile) * (size_t)(2 * K->Funde.n + 8));
    int nz = al_zeilen(z), gesamt = nz ? z[nz - 1].y + z[nz - 1].h : 0, fz = -1;
    for (int i = 0; i < nz; i++) if (z[i].b == al_b && z[i].t == (fokus_zone == 1 && al_mehr(al_b) ? al_t : -1)) fz = i;
    if (fokus_zone == 1 && fz >= 0) {   /* markierte Zeile ganz sichtbar halten */
        if (z[fz].y < al_py) al_py = z[fz].y;
        if (z[fz].y + z[fz].h > al_py + oh) al_py = z[fz].y + z[fz].h - oh;
    }
    if (al_py > gesamt - oh) al_py = gesamt - oh;
    if (al_py < 0) al_py = 0;
    for (int i = 0; i < nz; i++) if (z[i].y >= al_py) { al_py = z[i].y; break; }   /* der Bildlauf beginnt immer mit einer ganzen Zeile */
    int erster = -1, letzter = -1;
    if (nz == 0) text(ox, oy + 40, 0, 24, N_GRAU2, T("Nichts gefunden – hier ist alles sauber.", "Nothing found – all clean here."));
    for (int i = 0; i < nz; i++) {
        if (z[i].y < al_py || z[i].y + z[i].h > al_py + oh) continue;
        int ry = oy + z[i].y - al_py, b = z[i].b;
        if (erster < 0) erster = b;
        letzter = b;
        int kb = AL.bl[b].kopf && AL.bl[b].kopf->Kat > 0 ? AL.bl[b].kopf->Kat : k;   /* NEU 2.0 (N4): Bereich des Blocks */
        if (z[i].t == -1) al_kopf_zeile(ox, ow, ry, b, kb, fokus_zone == 1 && i == fz, gleich, was_gleich);
        else al_teil_zeile(ox, ow, ry, b, z[i].t, kb, fokus_zone == 1 && i == fz, gleich);
    }
    if (gesamt > oh) {   /* Bildlaufleiste */
        int sx = lx + lw - 16, sy0 = y0 + 56, sh0 = y0 + ph - 14 - sy0, th = sh0 * oh / gesamt; if (th < 40) th = 40;
        { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(sx, sy0, 6, sh0, 3, &sb); }
        rund(sx, sy0 + (sh0 - th) * al_py / (gesamt - oh > 0 ? gesamt - oh : 1), 6, th, 3, S_GRAU2);
    }
    {   /* oben rechts in der Karte: welche Zeilen zu sehen sind */
        const char *bz = AL.n == 0 || erster < 0 ? "" : erster == 0 && letzter == AL.n - 1 ? (AL.n == 1 ? T("1 Zeile", "1 row") : a_fmt(fa, T("%d Zeilen", "%d rows"), AL.n))
                                                       : a_fmt(fa, T("Zeile %d–%d von %d", "rows %d–%d of %d"), erster + 1, letzter + 1, AL.n);
        text_rechts(lx + lw - 38, y0 + 40, 0, 24, S_GRAU, bz);
    }
rt_rechts:;
    /* rechts: Kasten zum markierten Eintrag (Entwurf: ganze Höhe; was danach passiert, steht unten im Kasten) */
    { eintrag *mk = al_markiert(); al_kasten(kx, y0, kw, ph, mk && mk->Kat > 0 ? mk->Kat : k); }   /* NEU 2.0: Bereich des markierten Eintrags */
rt_fuss:;
    (void)rot;
    /* Fußleiste und "Weiter zum Löschen" */
    bool auswahl = gw > 0;
#ifdef NUR_LESEN
    auswahl = false;
#endif
    if (testmodus) auswahl = false;
    if (rt_offen >= 0 && rt_offen < RT.n && !optionen_offen && !fuss11_opt_app) {   /* NEU 2.0 (N7): Tasten der Teil-Kacheln */
        bool imb = rt_block >= 0, auf = !imb && AL.n > 0 && rt_aufklappbar(al_b); const ktitel *tt = &RT.t[rt_offen]; int kl = imb ? 0 : al_klapp(al_b);
        fl_knopf tn[7] = { { KN_X, NULL, auf ? T("Öffnen", "Open") : !imb && rt_sich_eigen(al_b) ? T("Zurückholen", "Restore") : T("Haken setzen", "Tick") }, { kl == 1 ? -2 : -3, NULL, kl == 1 ? T("Aufklappen", "Expand") : kl ? T("Zuklappen", "Collapse") : NULL },
                           /* Konsole .43 26.12.2026 (DRIVECLUB): Kasten "Hier geht alles nur einzeln", die Leiste bot trotzdem "△ Ganzes Spiel" (△ zeigte
                            * dann nur einen Hinweis) - gibt es nichts im Ganzen zu wählen, fehlt △ in der Leiste wie im Kasten */
                           { KN_DREIECK, NULL, !imb && rt_alles_zustand(tt) < 0 ? NULL : imb ? T("Alle an/aus", "All on/off") : tt->reiter == REITER_WEITERES ? T("Alle an/aus", "All on/off") /* ui_loesch 27.12.2026 (F4): wie 1.9 */ : tt->reiter == REITER_MEDIEN ? T("Ganze App", "Whole app") : T("Ganzes Spiel", "Whole game") },
                           { -1, "L1R1", T("Reiter", "Tab") }, { -1, "L2R2", rt_seite_text ? T("Seite", "Page") : NULL }, { KN_O, NULL, imb ? T("Zurück", "Back") : T("Zur Übersicht", "To overview") }, { KN_TOUCH, NULL, T("Backup", "Backup") } };
        fuss_gewaehlt11 = rt_gewaehlt_text();   /* NEU 2.0 (Vorlage): "Gewählt: …" dieser Kachel */
        fuss_liste11(tn, 7, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    } else if (!optionen_offen && !fuss11_opt_app) {   /* Tasten links - 1.8 (Vergleich Browser/Fernseher): unter dem Options-Fenster nicht, wie fuss11 seit 1.4 */
        /* NEU 1.1 (da_Chris86 16.11.2026 17:55: "Teile zeigen ... springt er nur auf die Kachel. Sonst macht er gar nichts"): die Teile eines
         * Blocks stehen schon offen da, sobald er markiert ist - → führt hinein, ← wieder hinaus. Die Leiste sagt jetzt, was die Taste dort
         * wirklich tut: auf dem Kopf eines Blocks mit Teilen "Teile wählen", in einem Block "Zurück zum Block", sonst nichts */
        bool im_block = AL.n > 0 && al_t >= 0, teile = AL.n > 0 && al_t < 0 && al_mehr(al_b);
        fl_knopf tn[7] = {
            { KN_X, NULL, T("Haken setzen", "Tick") }, { im_block ? -3 : teile ? -2 : 0, NULL, im_block ? T("Zurück zum Block", "Back to block") : teile ? T("Teile wählen", "Choose parts") : NULL },
            { KN_DREIECK, NULL, T("Alle an/aus", "All on/off") },
            { -1, "L1R1", T("Reiter", "Tab") }, { -1, "L2R2", T("Seite", "Page") }, { KN_O, NULL, T("Zur Übersicht", "To overview") } , { KN_TOUCH, NULL, T("Backup", "Backup") } };
        fuss_liste11(tn, 7, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    } else fuss_liste11(NULL, 0, T("Weiter zum Löschen", "Continue to delete"), SYM_KN_QUADRAT, auswahl);
    hinweis_ueber = FUSS11_Y - 16;
    fuss11_ohne_version = true; hinweis_mx11 = lx + lw / 2;   /* Meldung über der Liste, nicht über dem Hinweis rechts */
    fuss11(NULL, 0, NULL);   /* nur kurze Meldung und Halten-Balken */
    if (optionen_offen) optionen11();
}

