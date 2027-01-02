/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Zuordnung und Namen nur aus Metadaten.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* ---- NEU 1.0.7 (PS5-Test 02.11.2026, GTA V und Red Dead Redemption 2): Zuordnung und Namen nur aus Metadaten ----------------------
 * Ein installiertes Spiel nennt in seinen eigenen Angaben andere Kennungen, die zu ihm gehören:
 *  - SERVICE_ID_ADDCONT_ADD_1..7 (PS4: param.sfo; appinfo.db) bzw. addcont.serviceIdForSharing (PS5: param.json): dasselbe Spiel unter
 *    einer anderen Kennung (playstationdev.wiki/ps5devwiki Param.json: "Shares the game id of the same title on PS4 & PS5").
 *    -> gilt für alle Daten dieser Kennung: sie tragen den Namen des Spiels; Reste (Update, Zusatzinhalt, Lizenz, PlayGo, App-Daten) werden
 *    NICHT angeboten, solange das Spiel installiert ist - es kann sie brauchen (Codex-Prüfung 42 (1)).
 *  - INSTALL_DIR_SAVEDATA (PS4: param.sfo; PS4 und PS5: Sonys appinfo.db): unter dieser Kennung legt das Spiel seine Spielstände ab.
 *    -> belegt nur den Ordner der Spielstände, gilt darum nur für Spielstände (Codex-Prüfung 42 (3)).
 *    Beleg: da_Chris86s appinfo.db vom 02.11.2026 - Grand Theft Auto V (PPSA04264) INSTALL_DIR_SAVEDATA = PPSA03420 und
 *    SERVICE_ID_ADDCONT_ADD_1 = EP1004-PPSA03420_00; der Spielstand PPSA03420 stand bis 1.0.7 ohne Namen da und wurde als Rest gelöscht.
 * Nur diese Belege zählen - nie ähnliche Kennungen oder Namen. Nennen zwei installierte Spiele dieselbe Kennung: widersprüchlich, keine
 * Zuordnung. Ist die Kennung selbst installiert (auch ohne lesbaren Namen), gehört sie sich selbst (Codex-Prüfung 42 (4)).
 * Eine Zusatzinhalt-Kennung ist gültig als "EP1004-PPSA03420_00" oder leer/0 (unbenutzt). Alles andere ist kaputt - so bei einem umgebauten
 * Update von Red Dead Redemption 2 (7 x Zeilenumbruch + 2 Leerzeichen): beim Durchgehen der Spiele stürzt die PS5 daran ab (ShellCore
 * "invalid string position", da_Chris86s Aufzeichnungen 01./02.11.2026; github.com/skimasklover/Relapse-RDR2-Fix). */
static bool kennung_ok(const char *v) { return v && strlen(v) == 9 && r_m(v, "^[A-Z]{4}\\d{5}$"); }   /* Länge genau: "$" passt in PCRE2
                                                                                                    * auch vor einem Zeilenumbruch (Codex-Prüfung 42 (6)) */
static bool sid_gueltig(const char *v) { return v && strlen(v) == 19 && r_m(v, "^[A-Z]{2}\\d{4}-[A-Z]{4}\\d{5}_\\d{2}$"); }
/* leer/unbenutzt: "", "0" oder nur Leerzeichen. PS5-Test 03.11.2026 06:20: die GTA Definitive Editions haben in param.json 7 x 19 Leerzeichen
 * (Platzhalter in Kennungs-Länge) - Sony übernimmt sie gar nicht in appinfo.db/app.db (dort keine Zeile). Zeilenumbruch, Tab o. Ä. bleibt kaputt. */
static bool sid_leer(const char *v)
{
    if (!v || !strcmp(v, "0")) return true;   /* Codex-Prüfung 47 (2): "0" nur genau so, "  0" ist kaputt */
    while (*v == ' ') v++;
    return !*v;
}
/* NEU 2.1 (F-081): jeder Beleg dieser Suche - stellt sich danach ein Titel als leerer Rest heraus (kein installiertes Spiel), werden die Belege ohne ihn
 * neu ausgewertet: nennt ein installiertes Spiel ihn als dasselbe Spiel, bleiben seine Update- und Zusatzinhalt-Ordner geschützt */
typedef struct { mtab *ziel; const char *lid, *besitzer, *beleg; } verk_ruf;
static pliste VERK_RUFE;
static void verknuepfen(kern *k, mtab *ziel, const char *lid, const char *besitzer, const char *beleg)
{
    if (kennung_ok(lid)) { verk_ruf *r = a_hole(A, sizeof *r); *r = (verk_ruf){ ziel, a_kopie(A, lid), a_kopie(A, besitzer), a_kopie(A, beleg) }; pl_add(A, &VERK_RUFE, r); }
    if (!kennung_ok(lid) || h_like(lid, "NPXS*") || h_gleich(lid, besitzer)) return;
    if (mt_hat(&k->INSTALLIERT, lid)) return;   /* selbst installiert - gehört sich selbst */
    if (mt_hat(ziel, lid)) {
        const char *alt = mt_hole(ziel, lid);
        if (alt && alt[0] && !h_gleich(alt, besitzer)) {
            mt_setze(A, ziel, lid, (void *)"");
            mt_setze(A, &k->VERK_BELEG, lid, (void *)VERB(A, T("widersprüchlich: ", "contradictory: "), alt, " / ", besitzer));
        }
        return;
    }
    lid = a_kopie(A, lid);
    mt_setze(A, ziel, lid, (void *)a_kopie(A, besitzer));
    if (!mt_hat(&k->VERK_BELEG, lid)) mt_setze(A, &k->VERK_BELEG, lid, (void *)VERB(A, beleg, T(" von ", " of "), besitzer));
}
static void nicht_installiert(kern *k, const sliste *ids)   /* diese Titel sind nur leere Reste: aus INSTALLIERT und den Zuordnungen nehmen */
{
    mtab nur = mt_neu(true); for (int q = 0; q < k->INSTALLIERT.n; q++) if (!h_hat(ids, k->INSTALLIERT.e[q].k)) mt_setze(A, &nur, k->INSTALLIERT.e[q].k, k->INSTALLIERT.e[q].v);
    k->INSTALLIERT = nur;
    pliste rufe = VERK_RUFE; VERK_RUFE = (pliste){0};
    k->VERKNUEPFT = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true);
    for (int i = 0; i < rufe.n; i++) { const verk_ruf *r = rufe.e[i]; if (mt_hat(&k->INSTALLIERT, r->besitzer)) verknuepfen(k, r->ziel, r->lid, r->besitzer, r->beleg); }
}
/* eine Zusatzinhalt-Angabe: gültig -> Zuordnung, leer -> nichts, sonst kaputt. Ein kaputtes Feld zählt je Spiel einmal, egal aus welcher
 * Quelle (param.sfo, param.json, appinfo.db) - eine leere oder gültige Angabe der einen Quelle verdeckt nie eine kaputte der anderen
 * (Codex-Prüfung 42 (2)). */
/* NEU 1.8 (Arbeitsplan R4: Warnung auch bei Homebrew, #1372 CRST00001, #1375 PPSA99078 "Title Name" - echte Gefahr oder Platzhalter?):
 * das erste kaputte Feld je Spiel mit seinem Wert (höchstens 40 Zeichen, Steuerzeichen raus) - steht in der Warnzeile, damit die nächsten
 * Rückmeldungen zeigen, was da steht. Angaben aus param.json/param.sfo/appinfo.db, keine Nutzerdaten. */
static mtab SID_BEISPIEL;
static void sid_angabe(kern *k, const char *besitzer, const char *feld, const char *wert)
{
    if (sid_leer(wert)) return;
    if (sid_gueltig(wert)) { verknuepfen(k, &k->VERKNUEPFT, a_kopie_n(A, wert + 7, 9), besitzer, feld); return; }
    const char *gz = VERB(A, besitzer, "|", feld);
    if (mt_hat(&k->SID_GEZAEHLT, gz)) return;
    mt_setze(A, &k->SID_GEZAEHLT, gz, (void *)1);
    besitzer = a_kopie(A, besitzer);
    if (!mt_hat(&SID_BEISPIEL, besitzer)) {
        char w[44]; size_t j = 0;
        for (const char *c = wert ? wert : ""; *c && j < 40; c++) w[j++] = ((unsigned char)*c < 0x20 || *c == 0x7f) ? '?' : *c;
        w[j] = 0;
        mt_setze(A, &SID_BEISPIEL, besitzer, (void *)VERB(A, feld, " = \"", w, (wert && strlen(wert) > 40) ? "…" : "", "\""));
    }
    mt_setze(A, &k->SID_KAPUTT, besitzer, (void *)((intptr_t)mt_hole(&k->SID_KAPUTT, besitzer) + 1));
}
/* NEU 1.0.8 (Protokoll 174343 vom PS5-Test 07.11.2026: "Spielstand PPSA03420 (Gespeicherte Daten, nicht mehr auf der Konsole)" - der
 * Spielstand von GTA V): manche Spiele geben ihren Spielständen statt ihres Namens einen allgemeinen Titel ("Gespeicherte Daten", "Saved
 * Data", "Spielstand 2" ...). Das ist kein Spielname und belegt nichts - dann bleibt es "Spiel/App unbekannt" (mit dem Bild des Spielstands).
 * Nur der ganze Titel zählt (Groß-/Kleinschreibung egal), höchstens mit einer kleinen Nummer dahinter. */
static bool titel_allgemein(const char *t)
{
    return t && h_m(t, "^\\s*(gespeicherte daten|spielst(and|ände)|spieldaten|speicherdaten|systemdaten|benutzerdaten|saved? ?data|saves?|save ?game|saved game|"
                       "auto ?saves?|game ?data|system ?data|user ?data|données sauvegardées|sauvegardes?|datos guardados|partida guardada|"
                       "dati salvati|salvataggio|dados salvos|dados guardados|opgeslagen gegevens|zapisane dane|сохран[её]нные данные|"
                       "セーブデータ|存档|存檔|保存数据|저장 데이터|세이브 데이터)(\\s*[#.:-]?\\s*\\d{1,3})?\\s*$");
}
static void appinfo_zeile(kern *k, const char *titel, const char *feld, const char *wert)
{
    if (!titel || !feld) return;
    /* NEU 1.0.10 (Datenbank-Übersicht): je Titel die Angaben aus app.db - für jede Kennung, auch nicht installierte */
    if (!strcmp(feld, "APPDB")) { if (kennung_ok(titel) && wert) mt_setze(A, &k->APPDB, a_kopie(A, titel), (void *)a_kopie(A, wert)); return; }
    if (!strcmp(feld, "BIBLIOTHEK")) { if (kennung_ok(titel) && !h_like(titel, "NPXS*") && wert) mt_setze(A, &k->BIBLIOTHEK, a_kopie(A, titel), (void *)a_kopie(A, wert)); return; }   /* NEU 2.1 (F-081) */
    /* NEU 2.0 (B5/B10): je Aufnahme aus Sonys av_content.db - Länge, Konto, Trophäe (Pfad wie in der Liste, "/av_contents/...") */
    if (!strcmp(feld, "AUFNAHME")) { if (wert && !strncmp(titel, "/av_contents/", 13)) mt_setze(A, &k->AUFNAHMEN, VERB(A, "/user", titel), (void *)a_kopie(A, wert)); return; }
    /* NEU 1.0.8 (PS5-Test 07.11.2026): Titel aus Sonys Spielstand-Liste (savedata.db) - für jede Kennung, auch nicht installierte. Wie
     * MAINTITLE in rest_name: tragen die Spielstände einer Kennung verschiedene Titel, ist der Name nicht belegt ("") */
    if (!strcmp(feld, "SPIELSTAND_TITEL")) {
        if (!kennung_ok(titel)) return;
        const char *w = h_trim(A, wert ? wert : "");
        if (net_laenge(w) < 2 || net_laenge(w) > 100) return;
        if (titel_allgemein(w)) return;   /* NEU 1.0.8: "Gespeicherte Daten" ist kein Spielname */
        if (!mt_hat(&k->SPST_TITEL, titel)) mt_setze(A, &k->SPST_TITEL, a_kopie(A, titel), (void *)a_kopie(A, w));
        else { const char *alt = mt_hole(&k->SPST_TITEL, titel); if (alt && alt[0] && strcmp(alt, w) != 0) mt_setze(A, &k->SPST_TITEL, a_kopie(A, titel), (void *)""); }
        return;
    }
    if (!mt_hat(&k->INSTALLIERT, titel)) return;
    titel = a_kopie(A, titel);
    if (!strcmp(feld, "INSTALL_DIR_SAVEDATA")) { if (kennung_ok(wert)) verknuepfen(k, &k->VERK_SPST, a_kopie(A, wert), titel, "INSTALL_DIR_SAVEDATA (appinfo.db)"); }
    else if (r_m(feld, "^SERVICE_ID_ADDCONT_ADD_\\d+$")) sid_angabe(k, titel, a_kopie(A, feld), wert ? a_kopie(A, wert) : "");
}
/* nennt mindestens ein installiertes Spiel id als dasselbe Spiel (auch wenn es mehrere sind - Besitzer dann unbekannt)? Dann werden Reste
 * dieser Kennung nicht angeboten (Codex-Prüfung 43 (1)) */
static bool verk_belegt(kern *k, const char *id) { return id && mt_hat(&k->VERKNUEPFT, id); }
/* Kennung des installierten Spiels, das id als dasselbe Spiel nennt (Zusatzinhalt-Kennung) - sonst NULL (auch bei Widerspruch) */
static const char *verk_inst(kern *k, const char *id)
{
    if (!id || !mt_hat(&k->VERKNUEPFT, id)) return NULL;
    const char *o = mt_hole(&k->VERKNUEPFT, id);
    return o && o[0] ? o : NULL;
}
/* Name eines nicht (mehr) installierten Spiels aus verbliebenen Metadaten:
 *  1. Begleitdatei einer Aufnahme (Sony schreibt den Spielnamen hinein)
 *  2. NEU 1.0.8: ein früheres Protokoll von PS5 Cleanup (dort steht der Name so, wie PS5 Cleanup ihn damals aus den Angaben des
 *     installierten Spiels gelesen hat - protokoll_namen_lesen)
 *  3. Beschreibung der Spielstände (<savedata>_meta/user/<Kennung>/<Datei>.sfo, Feld MAINTITLE) - nur wenn ALLE denselben Namen tragen
 *     (ein Spiel kann seinen Spielständen eigene Titel geben - dann ist der Name nicht belegt). NEU 1.0.8: ein Spielstand, dessen Titel
 *     gleich seinem Untertitel ist, zählt nicht (L.A. Noire: "Benutzereinstellungen & Freischaltobjekte" - kein Spielname)
 *  4. NEU 1.0.8: derselbe Titel aus Sonys Spielstand-Liste (savedata.db, SPST_TITEL) - die .sfo liegt nur bei manchen Spielständen
 * "" = kein Beleg. */
/* NEU 1.3 (da_Chris86 21.11.2026 18:26: "Der Spielstand von Astro's Playroom hat immer noch kein Bild"): ASTRO's PLAYROOM ist auf jeder PS5
 * vorinstalliert. Ist es gelöscht, steht sein Name nirgends mehr auf der Konsole (der Spielstand heißt nur "Gespeicherte Daten", Sonys Platzhalter
 * verschwindet, alte Protokolle können fehlen - auf da_Chris86s Stick lagen um 18:40 nur noch zwei). Darum steht der Name dieses einen Spiels
 * fest im Programm - als letzter Beleg, nach allem, was die Konsole selbst sagt. Mit dem Namen findet die Zeile auch ihr Bild (Trophäen-Liste). */
static const char *fest_name(const char *id) { return id && !strcmp(id, "PPSA01325") ? "ASTRO's PLAYROOM" : ""; }
static mtab REST_SPST;   /* NEU 2.1: Kennungen, deren Name nur aus der Beschriftung ihrer Spielstände stammt */
static const char *rest_name_roh(kern *k, const char *id)
{
    if (mt_hat(&k->REST_NAMEN, id)) return mt_hole(&k->REST_NAMEN, id);
    id = a_kopie(A, id);
    mt_setze(A, &k->REST_NAMEN, id, (void *)"");
    const char *n = kern_bibliothek_name(k, id);   /* NEU 2.1: 0. Sonys Bibliothek - vor den Spielstand-Titeln ("RebelSettings") und alten Protokollen */
    if (!n[0]) {
        sliste ordner = {0};
        const char *arten[2] = { "photo", "video" };
        for (int a1 = 0; a1 < 2; a1++) {
            sliste ag = s_namen(k->S, VERB(A, "/user/av_contents/", arten[a1]), false);
            for (int i = 0; i < ag.n; i++) {
                const char *p = VERB(A, "/user/av_contents/", arten[a1], "/", ag.e[i], "/", id);
                /* NEU 1.6 ("über den Regeln der PS5"): ein nicht lesbarer Galerie-Ordner bricht nicht mehr das Nachschauen ab - nur der Name fehlt */
                volatile bool da = false;
                VERSUCHE { da = s_existiert(k->S, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
                if (da) sl_add(A, &ordner, p);
            }
        }
        if (ordner.n > 0) n = galerie_dat_name(k, id, &ordner);
    }
    if (!n[0] && mt_hat(&k->PROT_NAMEN, id)) { const char *p = mt_hole(&k->PROT_NAMEN, id); if (p && p[0]) n = p; }
    const bool spst = !n[0];
    if (!n[0]) {
        sliste homes = s_namen(k->S, "/user/home", false);
        const char *sds[2] = { "savedata_meta", "savedata_prospero_meta" }, *unter[2] = { "/user/", "/" };
        const char *einer = NULL; bool gleich = true;
        for (int h = 0; h < homes.n; h++) for (int s = 0; s < 2; s++) for (int u = 0; u < 2; u++) {
            const char *o = VERB(A, "/user/home/", homes.e[h], "/", sds[s], unter[u], id);
            dliste *l = s_liste(k->S, o, false);
            if (!l) continue;
            for (int j = 0; j < l->n; j++) {
                datei *d = &l->e[j];
                if (d->ist_ordner || !h_like(d->name, "*.sfo")) continue;
                mtab sf = sfo_von(k, VERB(A, o, "/", d->name));
                const char *mt = h_trim(A, kern_sfo_wert(A, &sf, "MAINTITLE"));
                if (!mt[0]) continue;
                if (!strcmp(mt, h_trim(A, kern_sfo_wert(A, &sf, "SUBTITLE")))) continue;   /* NEU 1.0.8: Titel = Untertitel */
                if (titel_allgemein(mt)) continue;   /* NEU 1.0.8: "Gespeicherte Daten" ist kein Spielname */
                if (!einer) einer = mt; else if (strcmp(einer, mt) != 0) gleich = false;
            }
        }
        if (einer && gleich && net_laenge(einer) >= 2 && net_laenge(einer) <= 100) n = einer;
    }
    if (!n[0] && mt_hat(&k->SPST_TITEL, id)) { const char *s = mt_hole(&k->SPST_TITEL, id); if (s && s[0]) n = s; }
    if (spst && n[0]) mt_setze(A, &REST_SPST, id, (void *)1);
    if (!n[0]) n = fest_name(id);   /* NEU 1.3: zuletzt - Sonys vorinstalliertes Spiel */
    mt_setze(A, &k->REST_NAMEN, id, (void *)n);
    return n;
}
/* NEU 2.1 (#3646: "RebelSettings" für The Blood of Dawnwalker, "#00 Unused text" für Digimon Story Time Stranger, "Persistent" für Cronos): die Beschriftung
 * eines Spielstands ist nicht immer der Spielname. Widerspricht ihr die eingebaute Namensliste, gilt die Liste - an der .44 gemessen: 522 von 547 Namen gleich
 * wie in Sonys Bibliothek, der Rest nur eine andere Sprache oder eine Beta, kein falscher. Bleiben darf eine Beschriftung in der Sprache des Nutzers
 * ("Die Sims 4" / "The Sims 4"): dieselben Zahlen und ein gemeinsames Wort ("Battlefield 2042" / "Battlefield 6" also nicht). */
static bool anderes_spiel(const char *a, const char *b);   /* weiter unten */
static void nur_zahlen(const char *t, char z[32])   /* "Teil 2 - Ausgabe 7" -> "2 7" */
{
    size_t l = 0;
    for (; *t && l < 30; t++) { if (*t >= '0' && *t <= '9') z[l++] = *t; else if (l && z[l - 1] != ' ') z[l++] = ' '; }
    while (l && z[l - 1] == ' ') l--;
    z[l] = 0;
}
static bool buchstabe(char c) { c |= 32; return c >= 'a' && c <= 'z'; }
static bool name_verwandt(const char *a, const char *b)   /* dieselben Zahlen und ein gemeinsames Wort ab vier Buchstaben */
{
    char x[32], y[32]; nur_zahlen(a, x); nur_zahlen(b, y);
    if (strcmp(x, y)) return false;
    for (const char *p = a; *p; ) {
        size_t l = 0; while (buchstabe(p[l])) l++;
        for (const char *q = b; l >= 4 && *q; ) {
            size_t m = 0; while (buchstabe(q[m])) m++;
            if (m == l && !strncasecmp(p, q, l)) return true;
            q += m ? m : 1;
        }
        p += l ? l : 1;
    }
    return false;
}
static const char *rest_name(kern *k, const char *id)
{
    const char *n = rest_name_roh(k, id);
    if (!n[0] || !mt_hat(&REST_SPST, id)) return n;
    const char *l = kern_titel_liste(A, id);
    return l[0] && anderes_spiel(n, l) && !name_verwandt(n, l) ? l : n;
}
/* Prüfung 779 P3-4: beginnt der Rest des Namens mit einer Ausgabe ("Director's Cut", "The Definitive Edition", "PS5")? Alles andere ("Ragnarök") ist ein anderes Spiel */
static bool ausgabe_zusatz(const unsigned char *r)
{
    static const char *wort[] = { "director", "directors", "edition", "remastered", "remaster", "definitive", "complete", "ultimate", "deluxe", "digital", "standard", "gold", "premium", "goty", "game", "ps4", "ps5",
                                  "enhanced", "anniversary", "special", "legendary", "upgrade", "demo", "trial", "beta", "hd", NULL };
    for (int nr = 0, n; nr < 2; nr++) {
        char w[24]; int l = 0;
        while (*r && titel_weg(r, &n)) r += n;
        while (*r && !titel_weg(r, &n)) { if (l < 23) w[l++] = *r >= 'A' && *r <= 'Z' ? (char)(*r + 32) : (char)*r; r++; }
        w[l] = 0;
        if (!nr && !strcmp(w, "the")) continue;
        for (int i = 0; wort[i]; i++) if (!strcmp(w, wort[i])) return true;
        return false;
    }
    return false;
}
/* F-053 (30.12.2026): ist k die Kurzform von l ("GTA VI" / "Grand Theft Auto VI" - so heißen die Spielstände von GTA VI in Sonys Liste)? Erstes Wort =
 * Anfangsbuchstaben der ersten Wörter, der Rest gleich */
static bool titel_kurzform(const char *k, const char *l)
{
    const unsigned char *x = (const unsigned char *)k, *y = (const unsigned char *)l; int n, w = 0;
    while (*x && titel_weg(x, &n)) x += n;
    for (; *x && *x < 0x80 && !titel_weg(x, &n); x++, w++) {
        while (*y && titel_weg(y, &n)) y += n;
        unsigned char c = *x, d = *y; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32;
        if (!d || c != d) return false;
        while (*y && !titel_weg(y, &n)) y++;
    }
    if (w < 2) return false;
    while (*x && titel_weg(x, &n)) x += n;
    while (*y && titel_weg(y, &n)) y += n;
    return !*x || !*y ? !*x && !*y : titel_gleich((const char *)x, (const char *)y);
}
static bool titel_dasselbe(const char *a, const char *b) { return titel_gleich(a, b) || titel_kurzform(a, b) || titel_kurzform(b, a); }
/* Prüfung 778 P3-4: dasselbe Spiel mit einem Zusatz im Namen ("Ghost of Tsushima" / "Ghost of Tsushima DIRECTOR'S CUT") ist kein anderes; folgt gleich
 * eine Zahl ("Gran Turismo" / "Gran Turismo 7", "Grand Theft Auto" / "... V"), schon. Nur für Kennungen, die Sony selbst verknüpft hat */
static bool anderes_spiel(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b; int n, gezaehlt = 0; bool grenze = false;
    if (titel_dasselbe(a, b)) return false;
    for (;;) {
        bool wx = false, wy = false;
        while (*x && titel_weg(x, &n)) { x += n; wx = true; }
        while (*y && titel_weg(y, &n)) { y += n; wy = true; }
        if (!*x || !*y) { grenze = *x ? wx : wy; break; }
        unsigned char c = *x, d = *y; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32;
        if (c != d) return true;
        x++; y++; gezaehlt++;
    }
    const unsigned char *r = *x ? x : y;
    if (!grenze || gezaehlt < 4) return true;   /* mitten im Wort zu Ende ("... V" / "... VI") oder zu kurz, um etwas zu sagen */
    return !ausgabe_zusatz(r);
}
static const char *besitzer_name(kern *k, const char *o) { const char *t = app_titel(k, o); return t && t[0] ? t : o; }
static const char *name_belegt(kern *k, const char *id, int *art)
{
    if (!mt_hat(&k->NAMEN_CACHE, id)) mt_setze(A, &k->NAMEN_CACHE, a_kopie(A, id), (void *)app_titel(k, id));
    const char *t = mt_hole(&k->NAMEN_CACHE, id);
    /* Codex-Prüfung 44: nennen mehrere installierte Spiele diese Kennung, ist die Zuordnung unbekannt - dann auch kein Name aus Resten
     * oder verbliebenen eigenen Angaben (außer die Kennung ist selbst installiert) */
    bool widerspruch = mt_hat(&k->VERKNUEPFT, id) && !verk_inst(k, id);
    nb_widerspruch = false;
    if (t && t[0] && (!widerspruch || mt_hat(&k->INSTALLIERT, id))) {
        /* Prüfung 778 P2-1: auch mit eigenem Namen aus verbliebenen Kachel-Infos (F-045 galt nur für Namen aus Galerie und Spielstand) */
        const char *o = mt_hat(&k->INSTALLIERT, id) ? NULL : verk_inst(k, id), *bn = o && strcmp(o, id) ? besitzer_name(k, o) : NULL;
        if (bn && bn[0] && anderes_spiel(t, bn)) mt_setze(A, &k->VERK_ANDERS, a_kopie(A, id), (void *)1);
        *art = 0; return t;
    }
    if (widerspruch) { nb_widerspruch = true; *art = 3; return ""; }
    const char *o = verk_inst(k, id);
    if (o) {
        /* NEU 2.0 (B13, .24 25.12.2026): GTA VI (PPSA01547) nennt in param.json serviceIdForSharing PPSA01721 - Sonys Galerie und die
         * Aufnahmen selbst sagen aber "Grand Theft Auto V". Tragen die Daten der Kennung selbst einen ANDEREN Namen, gilt ihr eigener
         * (nur der Name - der Schutz über die Verknüpfung bleibt). Gleicher Name in anderer Schreibweise (™, Groß/klein) zählt als gleich. */
        const char *bn = besitzer_name(k, o), *eig = rest_name_roh(k, id);
        if (eig[0] && bn && bn[0] && !titel_dasselbe(eig, bn)) eig = rest_name(k, id);   /* NEU 2.1: erst dann zählt auch die Namensliste */
        if (eig[0] && bn && bn[0] && !titel_dasselbe(eig, bn)) { if (anderes_spiel(eig, bn)) mt_setze(A, &k->VERK_ANDERS, a_kopie(A, id), (void *)1); *art = 2; return eig; }
        *art = 1; return bn;
    }
    const char *r = rest_name(k, id);
    if (r[0]) { *art = mt_hat(&k->INSTALLIERT, id) ? 0 : 2; return r; }   /* Codex-Prüfung 45: installiert ohne lesbaren Namen ist nicht "nicht mehr da" */
    *art = 3;
    return "";
}
/* für Spielstände zusätzlich INSTALL_DIR_SAVEDATA; nennen die beiden Belege verschiedene Spiele: widersprüchlich -> unbekannt */
static const char *name_belegt_spst(kern *k, const char *id, int *art)
{
    const char *t = name_belegt(k, id, art);
    if (!mt_hat(&k->VERK_SPST, id)) return t;
    const char *o = mt_hole(&k->VERK_SPST, id), *g = verk_inst(k, id);
    bool widerspruch = !o || !o[0] || (g && !h_gleich(g, o)) || (!g && mt_hat(&k->VERKNUEPFT, id));
    if (*art == 0 && (mt_hat(&k->INSTALLIERT, id) || !widerspruch)) return t;   /* eigene Angaben - außer bei Widerspruch und nicht installiert (Codex 43 (4)) */
    if (widerspruch) { nb_widerspruch = true; *art = 3; return ""; }
    *art = 1;
    return besitzer_name(k, o);
}
/* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 13:32: "keine Daten speichern auf der PS5, außer die Logs"): Namen aus den Protokollen, die
 * PS5 Cleanup früher geschrieben hat (USB-Laufwerk, sonst /data/PS5-Cleanup-Protokolle bzw. dasselbe auf der M.2). Es zählen nur zwei
 * Arten von Zeilen - beide nennen den Namen so, wie PS5 Cleanup ihn damals aus den Angaben des installierten Spiels gelesen hat:
 *  - die Liste der PS4-Spiele beim Nachschauen   ("   L.A. Noire (CUSA09172) – intern – ...")
 *  - gelöschte oder unveränderte Spiele           ("  gelöscht   L.A. Noire (CUSA09172) - Spiel   (...)", auch "M.2 – X (ID) - ShadowMount-Spiel")
 * Platzhalter wie "unbekannter Name" zählen nicht. Neueste Datei zuerst (der Dateiname enthält Datum und Uhrzeit), der erste Fund gilt.
 * Nur lesen; höchstens PROT_DATEIEN_MAX Dateien zu je höchstens PROT_GROESSE_MAX, jede mit eigenem Speicher, der danach frei wird. */
/* 1.3 (PS5-Test da_Chris86 21.11.2026: der Spielstand von ASTRO's PLAYROOM hieß um 15:22 noch richtig, um 15:46 "Spiel/App unbekannt" - das
 * Protokoll mit seinem Namen war nach drei neuen Läufen nicht mehr unter den 40 neuesten; auf seinem Stick liegen 102 Protokolle): bis zu 400
 * Dateien, zusammen höchstens PROT_GESAMT_MAX. Jede Datei wird wie bisher mit eigenem Speicher gelesen, der danach frei wird. */
#define PROT_DATEIEN_MAX 400
#define PROT_GESAMT_MAX (48LL * 1024 * 1024)
#define PROT_GROESSE_MAX (2LL * 1024 * 1024)
static const char *prot_ohne_ort(const char *b)
{
    static const char *const V[] = { "M.2 – ", "USB – ", "Erweiterter Speicher – ", "Extended storage – ", "USB-Stick – ", "USB stick – ", "USB-Laufwerk – ", "USB drive – " };
    for (size_t i = 0; i < sizeof V / sizeof V[0]; i++) if (!strncmp(b, V[i], strlen(V[i]))) return b + strlen(V[i]);
    for (int o = ORT_ERW; o <= ORT_USB_LAUFWERK; o++) { const char *v = kern_ort_vorsatz(o); if (v[0] && !strncmp(b, v, strlen(v))) return b + strlen(v); }   /* 1.5: auch es/pt */
    /* Prüfung 644: das Protokoll kann aus einem Lauf in anderer Sprache stammen - Vorsatz jeder Sprache */
    static const char *const VS[][2] = { { "Erweiterter Speicher – ", "Extended storage – " }, { "USB-Laufwerk – ", "USB drive – " } };
    for (size_t i = 0; i < sizeof VS / sizeof VS[0]; i++) {
        const char *f[SP_ALLE_MAX]; int n = sp_alle(VS[i][0], VS[i][1], f);
        for (int j = 0; j < n; j++) if (!strncmp(b, f[j], strlen(f[j]))) return b + strlen(f[j]);
    }
    return b;
}
/* Codex-Prüfung 109 (P2): Teile eines Blocks stehen eingerückt im Protokoll ("gelöscht      – M.2 – X (ID) - ShadowMount-Spiel", seit 1.0.8
 * auch die ShadowMount-Kachel im Block ihrer gleichnamigen Tool-Kachel) - die Einrückung gehört nicht zum Namen */
static const char *prot_ohne_block(const char *b)
{
    while (*b == ' ') b++;
    if (!strncmp(b, "– ", strlen("– "))) b += strlen("– ");
    return b;
}
static void prot_zeile(kern *k, arena *t, const char *z, bool *ps4)
{
    htreffer zt = h_mt(t, z, "^\\d\\d:\\d\\d:\\d\\d (.*)$");
    if (!zt.ok) { *ps4 = false; return; }
    const char *r = zt.gr[1], *body = NULL;
    bool liste = false;
    if (!strncmp(r, "   ", 3) && r[3] != ' ') { if (*ps4) { body = r + 3; liste = true; } }
    else {
        *ps4 = !strncmp(r, "PS4-Spiele (", 12) || !strncmp(r, "PS4 games (", 11);
        htreffer s = h_mt(t, r, "^  (?:gelöscht|deleted|unverändert|unchanged)   (.*)$");
        if (s.ok) body = prot_ohne_block(s.gr[1]);
    }
    if (!body) return;
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:43: der Fortschritt NPWR13863_00 blieb "unbekannt", weil seine Liste "L.A. Noire (NPWR13863_00)"
     * vier Minuten vorher gelöscht worden war): auch gelöschte oder unveränderte Trophäen-Listen und Fortschritte nennen ihren Namen */
    if (!liste) {
        htreffer mt = h_mt(t, body, VERB(t, "(?-i)^(?:", sp_alle_rx(t, "Trophäen-Liste: ", "Trophy list: "), "|", sp_alle_rx(t, "Trophäen-Fortschritt: ", "Trophy progress: "),
                                            ") (.+?) \\((NPWR\\d{5}_\\d{2})\\)(?: |$)"));   /* Prüfung 643: alle Sprachen */
        if (mt.ok) {
            const char *n = h_trim(t, mt.gr[1]);
            bool unbekannt = false; const char *ub[SP_ALLE_MAX]; int nu = sp_alle("Spiel/App unbekannt", "game/app unknown", ub);
            for (int u = 0; u < nu; u++) if (strstr(n, ub[u])) unbekannt = true;
            if (!mt_hat(&k->PROT_NPWR, mt.gr[2]) && net_laenge(n) >= 1 && net_laenge(n) <= 100 && !h_m(n, "^NPWR\\d{5}_\\d{2}") && !unbekannt)
                mt_setze(A, &k->PROT_NPWR, a_kopie(A, mt.gr[2]), (void *)a_kopie(A, n));
            return;
        }
    }
    htreffer m = h_mt(t, prot_ohne_ort(body), liste ? "^(.+?) \\(([A-Z]{4}\\d{5})\\) – "
                                                    : VERB(t, "^(.+?) \\(([A-Z]{4}\\d{5})\\) (?:", sp_alle_rx(t, " - Spiel", " - game"), "|",
                                                           sp_alle_rx(t, " - ShadowMount-Spiel", " - ShadowMount game"), ")(?: |$)"));   /* Prüfung 643: alle Sprachen */
    if (!m.ok || mt_hat(&k->PROT_NAMEN, m.gr[2])) return;
    const char *n = h_trim(t, m.gr[1]);
    { const char *kv[SP_ALLE_MAX]; int nk = sp_alle("Kachel von ", "tile of ", kv);   /* Prüfung 713 P3-3: Protokollzeile der ShadowMount-Kachel (1.9) */
      for (int u = 0; u < nk; u++) if (kv[u] && kv[u][0] && !strncmp(n, kv[u], strlen(kv[u]))) { n += strlen(kv[u]); break; } }
    if (net_laenge(n) < 2 || net_laenge(n) > 100 || strchr(n, '(') == n) return;
    if (h_m(n, "^[A-Z]{4}\\d{5}$")) return;   /* Codex-Prüfung 109 (P3): ohne lesbaren Namen steht dort die Kennung selbst ("CUSA09172 (CUSA09172)") */
    /* Platzhalter zählen nicht - Prüfung 644: in jeder Sprache (das Protokoll kann aus einem Lauf in anderer Sprache stammen) */
    static const char *const PLATZ[][2] = { { "unbekannter Name", "unknown name" }, { "entferntes Spiel", "removed game" } };
    for (size_t i = 0; i < sizeof PLATZ / sizeof PLATZ[0]; i++) {
        const char *f[SP_ALLE_MAX]; int nf = sp_alle(PLATZ[i][0], PLATZ[i][1], f);
        for (int j = 0; j < nf; j++) if (!strcmp(n, f[j])) return;
    }
    { const char *f[SP_ALLE_MAX]; int nf = sp_alle("Spiel/App unbekannt", "game/app unknown", f); for (int j = 0; j < nf; j++) if (strstr(n, f[j])) return; }
    mt_setze(A, &k->PROT_NAMEN, a_kopie(A, m.gr[2]), (void *)a_kopie(A, n));
}
/* Codex-Prüfung 108 (P2): gelesen werden höchstens so viele Bytes, wie die Ordnerliste nannte (bis PROT_GROESSE_MAX) - wächst die Datei
 * inzwischen, bleibt es dabei; zwischen den Dateien und alle 256 Zeilen wird das Abbrechen geprüft */
static void prot_datei(kern *k, arena *tf, const char *pfad, long long groesse)
{
    sitzung *ts = sitzung_neu(k->S->z, tf); ts->abbruch = k->S->abbruch; ts->abbruch_ctx = k->S->abbruch_ctx;
    if (groesse <= 0 || groesse > PROT_GROESSE_MAX) return;
    unsigned char *b = a_hole(tf, (size_t)groesse + 1);
    size_t len = 0;
    if (!s_lies_ab(ts, pfad, 0, (size_t)groesse, b, &len) || len > (size_t)groesse) return;
    bool ps4 = false;
    size_t q = 0; int z = 0;
    while (q < len) {
        if ((++z & 255) == 0 && k->abbruch) wirf(AUSN_ABBRUCH, "");
        size_t e = q;
        while (e < len && b[e] != '\n') e++;
        size_t l = e - q;
        if (l > 0 && b[q + l - 1] == '\r') l--;
        if (l > 0 && l < 1000 && !memchr(b + q, 0, l)) prot_zeile(k, tf, a_kopie_n(tf, (const char *)b + q, l), &ps4); else ps4 = false;
        q = e + 1;
    }
}
typedef struct { const char *name, *pfad; long long gr; } prot_dat;
static int prot_vgl_dat(const void *x, const void *y) { return -strcmp(((const prot_dat *)x)->name, ((const prot_dat *)y)->name); }
static void prot_dateien(kern *k, arena *t)
{
    sitzung *ts = sitzung_neu(k->S->z, t); ts->abbruch = k->S->abbruch; ts->abbruch_ctx = k->S->abbruch_ctx;
    prot_dat *da = NULL; int nd = 0, cap = 0;   /* sortiert nach dem Dateinamen (Datum und Uhrzeit), neueste zuerst */
    const char *orte[12]; int no = 0;
    for (int u = 0; u < 8; u++) orte[no++] = a_fmt(t, "/mnt/usb%d", u);
    orte[no++] = "/user/data/PS5-Cleanup-Logs"; orte[no++] = "/mnt/ext1/PS5-Cleanup-Logs";   /* 1.4: neuer Name */
    orte[no++] = "/user/data/PS5-Cleanup-Protokolle"; orte[no++] = "/mnt/ext1/PS5-Cleanup-Protokolle";   /* bis 1.3 */
    for (int o = 0; o < no; o++) {
        dliste *l = s_liste(ts, orte[o], false);
        for (int i = 0; l && i < l->n; i++) {
            const datei *d = &l->e[i];
            if (d->ist_ordner || d->ist_link || !h_m(d->name, "(?i)^ps5cleanup_(protokoll|log)_.*\\.txt$")) continue;
            const char *dp = a_fmt(t, "%s/%s", orte[o], d->name); long long dg = S_GR(ts, dp, d); if (dg <= 0 || dg > PROT_GROESSE_MAX) continue;
            if (nd == cap) { cap = cap ? cap * 2 : 16; prot_dat *nn = a_hole(t, sizeof(prot_dat) * (size_t)cap); if (nd) memcpy(nn, da, sizeof(prot_dat) * (size_t)nd); da = nn; }
            da[nd++] = (prot_dat){ d->name, dp, dg };
        }
    }
    if (nd > 1) qsort(da, (size_t)nd, sizeof(prot_dat), prot_vgl_dat);
    long long gesamt = 0;
    for (int i = 0; i < nd && i < PROT_DATEIEN_MAX; i++) {
        if (k->abbruch) wirf(AUSN_ABBRUCH, "");
        if (gesamt + da[i].gr > PROT_GESAMT_MAX) break;
        gesamt += da[i].gr;
        arena *tf = arena_neu();
        VERSUCHE { prot_datei(k, tf, da[i].pfad, da[i].gr); }
        FANGE { arena_frei(tf); if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); continue; } ENDE_VERSUCHE;   /* nicht lesbar: nächste Datei */
        arena_frei(tf);
    }
}
static void protokoll_namen_lesen(kern *k)
{
    arena *t = arena_neu();
    VERSUCHE { prot_dateien(k, t); }
    FANGE { arena_frei(t); if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); return; } ENDE_VERSUCHE;   /* Namen sind ein Zusatz - kein Abbruch der Suche */
    arena_frei(t);
}
/* NEU 1.8 (Arbeitsplan E1, da_Chris86 09.12.2026): Schutz vor dem Systemupdate - NUR ANSEHEN, nichts wird verändert. Die PS5 lädt ein
 * Systemupdate nach /update/PS5UPDATE.PUP (während des Ladens /update/PS5UPDATE.PUP.net.temp); Update-Sperren legen an genau diesen beiden
 * Stellen Platzhalter-ORDNER an (Epinorr/ps5-update-blocker README; gbatemp PS5 Exploit Guide). Installiert die PS5 die Datei, ist der
 * Jailbreak weg. Gemeldet wird nur, was da ist - nichts, wenn /update leer, nicht lesbar oder (wie bei etaHEN/onionHEN, die /update
 * aushängen - onionHEN docs/arch.md) nicht eingehängt ist. Ob das Entfernen der Datei sicher ist, ist nicht belegt: PS5 Cleanup bietet es
 * NICHT an, und die Löschschicht lässt /update nicht zu (zugriff_datei.c speicherwurzel). Abhilfe laut Sony: automatisches Herunterladen und
 * Installieren unter Einstellungen > System > Systemsoftware ausschalten (playstation.com "automatic updates").
 * 1.8 (da_Chris86 10.12.2026 09:35: "Entweder wir können es ganz belegen, nachstellen oder wir lassen es"): das Löschen der Datei (E1 vom
 * 09.12., 864affda) ist wieder ausgebaut - Sony führt ein selbst geladenes Update zusätzlich in seiner Download-Liste (bgft.db, Bereich
 * "PUP") und in den Benachrichtigungen; ob das Löschen nur der Datei dort etwas stehen lässt, ließ sich ohne echten Update-Download nicht
 * prüfen. Zum Löschen nennt die Warnung Sonys eigenen Weg (playstation.com: Notifications > OPTIONS > Delete). */
static void update_pruefen(kern *k)
{
    dliste *volatile u = NULL;
    VERSUCHE { u = s_liste(k->S, "/update", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); u = NULL; } ENDE_VERSUCHE;
    if (!u) return;
    const datei *pup = NULL, *tmp = NULL;
    for (int i = 0; i < u->n; i++) {
        if (!strcmp(u->e[i].name, "PS5UPDATE.PUP")) pup = &u->e[i];
        else if (!strcmp(u->e[i].name, "PS5UPDATE.PUP.net.temp")) tmp = &u->e[i];
    }
    const char *was = T(" Wird es installiert, ist der Jailbreak weg. Starte die PS5 nicht über „Aktualisieren und neu starten“ und schalte unter Einstellungen > System > Systemsoftware das automatische Herunterladen und Installieren von Aktualisierungsdateien aus.",
                        " Once it is installed, the jailbreak is gone. Do not restart the PS5 via “Update and restart”, and under Settings > System > System Software turn off downloading and installing update files automatically.");
    if (pup && !pup->ist_ordner && !pup->ist_link)
        sl_add(A, &k->SID_WARNUNG, VERB(A, T("ACHTUNG: Ein Systemupdate ist schon heruntergeladen (/update/PS5UPDATE.PUP, ", "WARNING: A system update has already been downloaded (/update/PS5UPDATE.PUP, "),
                                         kern_groesse_text(A, S_GR0(k->S, "/update/PS5UPDATE.PUP", pup)), ").", was,
                                         T(" PS5 Cleanup löscht die Datei nicht. Löschen geht über Sonys eigenen Weg: Benachrichtigungen > OPTIONS > Löschen.",
                                           " PS5 Cleanup does not delete the file. To delete it, use Sony's own way: Notifications > OPTIONS > Delete.")));
    else if (tmp && !tmp->ist_ordner && !tmp->ist_link)
        sl_add(A, &k->SID_WARNUNG, VERB(A, T("ACHTUNG: Die PS5 lädt gerade ein Systemupdate herunter (/update/PS5UPDATE.PUP.net.temp, bisher ", "WARNING: The PS5 is downloading a system update right now (/update/PS5UPDATE.PUP.net.temp, so far "),
                                         kern_groesse_text(A, S_GR0(k->S, "/update/PS5UPDATE.PUP.net.temp", tmp)), ").", was,
                                         T(" Den Download brichst du unter Downloads/Uploads mit „Abbrechen und löschen“ ab – PS5 Cleanup fasst die Datei während des Ladens nicht an.",
                                           " Cancel the download under Downloads/Uploads with “Cancel and delete” – PS5 Cleanup does not touch the file while it is downloading.")));
    if ((pup && pup->ist_ordner) || (tmp && tmp->ist_ordner))
        sl_add(A, &k->SID_WARNUNG, T("Systemupdate: Update-Sperre gefunden (Platzhalter-Ordner in /update) – PS5 Cleanup lässt sie stehen.",
                                     "System update: update block found (placeholder folders in /update) – PS5 Cleanup leaves them alone."));
}
/* NEU 1.8 (Wächter 09.12.2026, Playden 0.14.0-beta.2): beim Deinstallieren verschiebt Playden den Titelordner /data/homebrew/<Kennung>
 * zuerst in seinen Papierkorb /data/playden/runtime-state/trash/<Kennung>-<Vorgang> und löscht ihn erst im letzten Schritt (Quellcode
 * leolobato/playden-ps5 src/homebrew/runtime_host.cpp RetireTitle, state_root = runtime_data_root/runtime-state in src/homebrew/ps5.cpp).
 * Bricht das ab, macht Playden beim nächsten Start selbst weiter ("The removal will continue when Playden starts again"). Darum keine
 * eigene Löschzeile (der Papierkorb gehört zu Playdens Datenordner, kern_art.c playden_daten) - nur ein Hinweis, warum der Ordner so
 * groß ist. Nur ansehen. */
static void playden_papierkorb_pruefen(kern *k)
{
    dliste *volatile u = NULL;
    VERSUCHE { u = s_liste(k->S, "/user/data/playden/runtime-state/trash", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); u = NULL; } ENDE_VERSUCHE;
    if (!u) return;
    const char *ids = ""; int n = 0;
    for (int i = 0; i < u->n; i++) {
        if (!u->e[i].ist_ordner || u->e[i].ist_link) continue;
        htreffer m = h_mt(A, u->e[i].name, "^([A-Z]{4}\\d{5})-[0-9A-Fa-f][0-9A-Fa-f-]{7,}$");
        if (!m.ok) continue;
        if (n < 8) ids = n ? VERB(A, ids, ", ", m.gr[1]) : m.gr[1];
        n++;
    }
    if (!n) return;
    if (n > 8) ids = VERB(A, ids, ", …");
    sl_add(A, &k->SID_WARNUNG, VERB(A, T("Playden: Deinstallation nicht abgeschlossen (", "Playden: uninstall not finished ("), ids,
        T(") – die Spieldateien liegen noch in Playdens Papierkorb (/data/playden/runtime-state/trash) und zählen zu Playdens Datenordner. "
          "Playden räumt sie beim nächsten Start selbst weg; PS5 Cleanup fasst sie nicht einzeln an.",
          ") – the game files are still in Playden's trash (/data/playden/runtime-state/trash) and count towards Playden's data folder. "
          "Playden removes them itself the next time it starts; PS5 Cleanup does not touch them on their own.")));
}
/* Zuordnungen und kaputte Zusatzinhalt-Angaben ermitteln - einmal je Suche, nach dem Lesen der Kachel-Namen */
static void verknuepfungen_ermitteln(kern *k, const sliste *const *quellen, int nq)
{
    k->VERKNUEPFT = mt_neu(true); k->VERK_ANDERS = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true); k->INSTALLIERT = mt_neu(true); k->SPIEL_DA = mt_neu(true);
    k->SID_KAPUTT = mt_neu(true); k->SID_GEZAEHLT = mt_neu(true); k->SID_WARNUNG = (sliste){0}; k->REST_NAMEN = mt_neu(true);
    SID_BEISPIEL = mt_neu(true);   /* NEU 1.8 (R4) */
    k->PROT_NAMEN = mt_neu(true); k->SPST_TITEL = mt_neu(true); k->PROT_NPWR = mt_neu(true);   /* NEU 1.0.8 */
    k->BIBLIOTHEK = mt_neu(true); VERK_RUFE = (pliste){0}; REST_SPST = mt_neu(true);
    k->APPDB = mt_neu(true); k->APPDB_KACHEL = mt_neu(true); k->APPDB_ZEILEN = (sliste){0}; k->APPDB_RM[0] = 0;   /* NEU 1.0.10: Datenbank-Übersicht */
    k->STORE_KONZEPT = mt_neu(true); k->JB_ELNINO = false;   /* NEU 2.0: Store-Bildercache je Spiel */
    k->AUFNAHMEN = mt_neu(false); k->AUFN_BILD = mt_neu(false);   /* NEU 2.0 (B5/B10) */
    protokoll_namen_lesen(k);   /* NEU 1.0.8 (PS5-Test 07.11.2026) */
    /* installiert ist installiert - auch ohne lesbaren Namen (Codex-Prüfung 42 (4)) */
    for (int q = 0; q < nq; q++) for (int i = 0; i < quellen[q]->n; i++) {
        const char *id = quellen[q]->e[i];
        if (kennung_ok(id) && !h_like(id, "NPXS*")) mt_setze(A, &k->INSTALLIERT, id, (void *)1);
    }
    for (int i = 0; i < k->INSTALLIERT.n; i++) {
        const char *id = k->INSTALLIERT.e[i].k;
        /* alle drei Orte der Angaben (wie app_titel_lesen) - nicht nur der erste mit Namen (Codex-Prüfung 43 (2)/(3)) */
        const char *jd[3] = { VERB(A, "/user/appmeta/", id, "/param.json"), VERB(A, "/user/app/", id, "/sce_sys/param.json"), VERB(A, SYS_META "/", id, "/param.json") };
        for (int q = 0; q < 3; q++) {
        const char *roh = s_text(k->S, jd[q]);
        /* PS5: param.json addcont.serviceIdForSharing - mit cJSON gelesen, damit Escapes wie E richtig ankommen (Codex-Prüfung 42 (5));
         * Reihenfolge wie SERVICE_ID_ADDCONT_ADD_1..n in appinfo.db */
        if (roh && roh[0]) {
            cJSON *o = cJSON_ParseWithOpts(h_ohne_bom(roh), NULL, true);
            if (o && cJSON_IsObject(o)) {
                cJSON *ad = hole_ci(o, "addcont"), *arr = ad ? hole_ci(ad, "serviceIdForSharing") : NULL;
                if (!arr) arr = hole_ci(o, "serviceIdForSharing");
                if (arr && cJSON_IsArray(arr)) {
                    int j = 0;
                    for (cJSON *c = arr->child; c; c = c->next, j++)
                        sid_angabe(k, id, a_fmt(A, "SERVICE_ID_ADDCONT_ADD_%d", j + 1),
                                   cJSON_IsString(c) && c->valuestring ? a_kopie(A, c->valuestring) : cJSON_IsNull(c) ? "" : "?");
                }
                else if (arr && cJSON_IsString(arr) && arr->valuestring) sid_angabe(k, id, "SERVICE_ID_ADDCONT_ADD_1", a_kopie(A, arr->valuestring));
            }
            if (o) cJSON_Delete(o);
        }
        }
        /* PS4: param.sfo (dieselben Orte wie app_titel_lesen) */
        const char *sd[3] = { VERB(A, "/user/appmeta/", id, "/param.sfo"), VERB(A, "/user/app/", id, "/sce_sys/param.sfo"), VERB(A, SYS_META "/", id, "/param.sfo") };
        for (int s = 0; s < 3; s++) {
            mtab h = sfo_von(k, sd[s]);
            if (h.n == 0) continue;
            for (int j = 1; j <= 7; j++) { const char *f = a_fmt(A, "SERVICE_ID_ADDCONT_ADD_%d", j); if (mt_hat(&h, f)) sid_angabe(k, id, f, kern_sfo_wert(A, &h, f)); }
            const char *sv = kern_sfo_wert(A, &h, "INSTALL_DIR_SAVEDATA");
            if (kennung_ok(sv)) verknuepfen(k, &k->VERK_SPST, sv, id, "INSTALL_DIR_SAVEDATA (param.sfo)");
        }
    }
    k->APPDB_FEHLER = false;   /* Prüfung 761 P3-4: sonst galt ein einmaliges Teil-Lesen für jedes weitere Nachschauen (bis zum nächsten Löschlauf) */
    if (k->appinfo_lesen) k->appinfo_lesen(k, appinfo_zeile);
    kern_appdb_uebersicht(k);   /* NEU 1.0.10: Datenbank-Übersicht (nur lesen) */
    for (int i = 0; i < k->SID_KAPUTT.n; i++) {
        const char *id = k->SID_KAPUTT.e[i].k, *t = app_titel(k, id);
        int n = (int)(intptr_t)k->SID_KAPUTT.e[i].v;
        sl_add(A, &k->SID_WARNUNG, VERB(A, T("ACHTUNG: ", "WARNING: "), t[0] ? VERB(A, t, " (", id, ")") : id, " ",
            a_fmt(A, T("hat %d kaputte Angabe(n) zu Zusatzinhalten. Daran kann die PS5 abstürzen und sich ausschalten, wenn sie im Hintergrund die Spiele durchgeht – auch wenn das Spiel gar nicht läuft. Abhilfe: das Spiel mit PS5 Cleanup löschen (die kaputten Angaben werden vorher repariert) und mit einem unveränderten Update neu installieren.",
                       "has %d broken add-on entr(y/ies). This can make the PS5 crash and switch off when it goes through the games in the background – even if the game is not running. Fix: delete the game with PS5 Cleanup (the broken entries are repaired first) and reinstall it with an unmodified update."), n),
            mt_hat(&SID_BEISPIEL, id) ? VERB(A, T(" (z. B. ", " (e.g. "), (const char *)mt_hole(&SID_BEISPIEL, id), ")") : ""));   /* NEU 1.8 (R4) */
    }
    update_pruefen(k);   /* NEU 1.8 (E1): heruntergeladenes Systemupdate melden - nur ansehen */
    playden_papierkorb_pruefen(k);   /* NEU 1.8 (Wächter): abgebrochene Playden-Deinstallation melden - nur ansehen */
}
/* da_Chris86 28.10.2026: Astro's Playroom ist ein Spiel wie jedes andere - wird nicht mehr erkannt/geschützt */

