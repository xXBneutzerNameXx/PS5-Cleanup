/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: bekannte Apps, Kopf-Namen, Belege.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
const char *kern_bekannte_app(const char *ordner, const char **id, const char **wichtig)
{
    if (id) *id = NULL;
    if (wichtig) *wichtig = NULL;
    if (!ordner) return NULL;
    for (int i = 0; APP_DATEN[i].id; i++) if (h_gleich(ordner, APP_DATEN[i].ordner)) {
        if (id) *id = APP_DATEN[i].id;
        if (wichtig && APP_DATEN[i].w_de) *wichtig = T(APP_DATEN[i].w_de, APP_DATEN[i].w_en);
        return APP_DATEN[i].app;
    }
    for (int i = 0; PROG_DATEN[i].muster; i++) if (h_m(ordner, PROG_DATEN[i].muster)) {   /* NEU 1.6 */
        if (wichtig && PROG_DATEN[i].w_de) *wichtig = T(PROG_DATEN[i].w_de, PROG_DATEN[i].w_en);
        return PROG_DATEN[i].app;
    }
    const rez_prog *r = rezept_eintrag(ordner);   /* NEU 1.0.10: aus dem Rezept eines Programms - nur der Name (wem es gehört), keine Kennung */
    return r ? r->name : NULL;
}
/* NEU 1.6: die DATEIEN EINES Payloads aus PROG_DATEN direkt in /user/data (VIVR legte bis zu 30 davon in /data) stehen als EIN
 * Eintrag "<Programm> – Dateien (N)" statt als viele einzelne Zeilen; Ordner bleiben einzeln (Prüfung 628: ihre Schutzprüfungen - wichtiger
 * Inhalt, Kopie der App-Datenbank - sehen nur einen Ordner). Nur schlichte Einträge (nicht gesperrt, keine Kachel,
 * keine Spieldatei, keine PKG-Datei, ohne wichtigen Inhalt); ein Eintrag allein bleibt, wie er ist. Wählen nimmt alles davon mit - es gehört
 * alles demselben Programm. */
static bool ud_datei(kern *k, const char *name)   /* liegt in /user/data eine DATEI (kein Ordner, keine Verknüpfung) dieses Namens? */
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, "/user/data", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int i = 0; l && i < l->n; i++) if (!strcmp(l->e[i].name, name)) return !l->e[i].ist_ordner && !l->e[i].ist_link;
    return false;
}
static void prog_daten_zusammen(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if ((f->Kat != 5 && f->Kat != 6) || f->PfadeBasis.n != 1 || f->Gesperrt || f->Kachel || f->KachelId || f->Quelle[0] || f->PkgArt || f->PkgOffen || f->Jailbreak || f->SmDatei || f->ToolKachel || f->ToolOrdner) continue;
        htreffer m = h_mt(A, f->PfadeBasis.e[0], "^/user/data/([^/]+)$");
        if (!m.ok || !ud_datei(k, m.gr[1])) continue;   /* Prüfung 628: nur Dateien */
        int pi = -1;
        for (int j = 0; PROG_DATEN[j].muster && pi < 0; j++) if (h_m(m.gr[1], PROG_DATEN[j].muster)) pi = j;
        if (pi < 0 || PROG_DATEN[pi].w_de) continue;
        int n = 1; pliste weg = {0};
        for (int e = i + 1; e < k->bau.n; e++) {
            eintrag *g = k->bau.e[e];
            if (g->Kat != f->Kat || g->PfadeBasis.n != 1 || g->Gesperrt || g->Kachel || g->KachelId || g->Quelle[0] || g->PkgArt || g->PkgOffen || g->Jailbreak || g->SmDatei || g->ToolKachel || g->ToolOrdner) continue;
            htreffer mg = h_mt(A, g->PfadeBasis.e[0], "^/user/data/([^/]+)$");
            if (!mg.ok || !ud_datei(k, mg.gr[1])) continue;
            {   /* NEU 1.9 (17.12.2026): derselbe Programmname zählt, nicht dasselbe Muster - die Treiberdateien von VIVR / ps5-mvfg
                 * stehen mit den ps5-fg-Dateien in einer Zeile (erstes passendes Muster wie oben, ohne festen Hinweis) */
                int pj = -1;
                for (int j = 0; PROG_DATEN[j].muster && pj < 0; j++) if (h_m(mg.gr[1], PROG_DATEN[j].muster)) pj = j;
                if (pj < 0 || PROG_DATEN[pj].w_de || strcmp(PROG_DATEN[pj].app, PROG_DATEN[pi].app)) continue;
            }
            sl_add(A, &f->PfadeBasis, g->PfadeBasis.e[0]); sl_add(A, &f->Pfade, g->PfadeBasis.e[0]);
            pl_add(A, &weg, g); n++;
        }
        if (n < 2) continue;
        f->Text = f->TextBasis = f->SammelName = a_fmt(A, "%s%s (%d)", PROG_DATEN[pi].app, T(" – Dateien", " – files"), n);   /* Prüfung 628: auch die Anzeige (kern_art) */
        pliste bleibt = {0};
        for (int e = 0; e < k->bau.n; e++) { bool raus = false; for (int w = 0; w < weg.n; w++) if (weg.e[w] == k->bau.e[e]) raus = true; if (!raus) pl_add(A, &bleibt, k->bau.e[e]); }
        k->bau = bleibt;
    }
}
/* NEU 1.0.10 (Besitzer-Wechsel, zugriff_besitzer_bekannt): ist <name> der eigene Ordner eines bekannten Programms? Nur APP_DATEN und
 * BEKANNTE_TOOLS - ohne die Sammelordner homebrew und user. Seit 1.5.1 (#843) fragt die Zugriffsschicht das nur noch für Ordner im
 * Sammelordner homebrew; jeder andere Programmordner darf als sein Besitzer bearbeitet werden. (Die Einschränkung von 1.0.10 kam aus
 * Codex-Prüfung 126 und von Claude, nicht von da_Chris86 - am 05.12.2026 so richtiggestellt.) */
bool kern_ordner_bekannt(const char *name)
{
    if (!name || !name[0]) return false;
    if (h_gleich(name, "homebrew") || h_gleich(name, "user")) return false;
    for (int i = 0; APP_DATEN[i].id; i++) if (h_gleich(name, APP_DATEN[i].ordner)) return true;
    char s[208]; size_t j = 0;
    for (const char *p = name; *p && j + 5 < sizeof s; p++) {
        char c = *p; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) s[j++] = c; else if (c == '+') { memcpy(s + j, "plus", 4); j += 4; }
    }
    s[j] = 0;
    for (int i = 0; BEKANNTE_TOOLS[i]; i++) if (!strcmp(s, BEKANNTE_TOOLS[i])) return true;
    return false;
}
static bool tool_bekannt(kern *k, const char *ordner)
{
    if (rezept_programm(ordner)) return true;   /* NEU 1.0.10: steht im Rezept eines Programms auf der Konsole */
    const char *s = tool_schluessel(k, ordner);
    for (int i = 0; BEKANNTE_TOOLS[i]; i++) if (!strcmp(s, BEKANNTE_TOOLS[i])) return true;
    return false;
}
/* NEU 1.0.7 (PS5-Test 02.11.2026, da_Chris86: "alles, was zu einer Kachel gehört, soll auch aufgelistet werden" - "das sucht sich ja
 * der User dumm und dämlich"; Grundsatz 19:57: für jede Konsole, keine Namenslisten einzelner Apps): EIN Block pro Kachel. Unter jeder
 * Kachel (Spiel, App, Tool - eingeordnet, wie die PS5 es anzeigt) steht eingerückt alles, was dazugehört, egal wo es liegt: Daten-Ordner
 * unter /user/data (auch homebrew/<Kennung>), Ordner und Dateien auf M.2, USB-Speicher und USB-Stick, ELF/BIN-Payloads, PKG- und
 * Abbild-Dateien mit der Spielnummer im Namen. Zugeordnet wird
 *   1. über die Kennung im Namen (CUSA08519, FAKE77031 ...) - nur wenn genau EINE Kachel diese Kennung hat;
 *   2. sonst über den Namen der App (klein, nur Buchstaben/Ziffern): gleich > einer enthält den anderen (ab 5 Zeichen; bei Dateien muss
 *      der Name mit dem App-Namen anfangen). Es zählt die beste Stufe, in der überhaupt etwas passt - und nur, wenn darin genau EINE
 *      Kachel passt. Ein bloß gleicher Anfang (bis 02.11.2026 bei Tool-Kacheln ab 8 Zeichen) zählt nicht mehr: der Zufallstest fand
 *      "sprocketteil87" unter der Kachel "Sprocket Zenith" - das wäre geraten.
 * Passt nichts eindeutig, bleibt der Eintrag, wo er war (Unbekanntes unter "Sonstiges"). Jeder Eintrag behält seinen eigenen Haken; wie
 * bei den Tool-Daten gehen Teile einer mit angehakten Kachel nur, wenn die Kachel wirklich entfernt wurde (kern_loeschen.c, ToolKachel).
 * Nie verschoben: Jailbreak-Einstiege, Spieldateien von ShadowMount-Kacheln (eigene Regel), Update/Zusatzinhalt (gehören schon zum Spiel),
 * Spielstände, Trophäen, Aufnahmen. Zusätzlich: mehrere Trophäen-Listen EINES Spiels stehen zusammen (erste Liste oben). */
static const char *kopf_kennung(const eintrag *g)
{
    if (g->KachelId && g->KachelId[0]) return g->KachelId;
    if (g->Gruppe && ist_teil(g, "Spiel")) { const char *b = strrchr(g->Gruppe, '|'); if (b && r_m(b + 1, "^[A-Z]{4}\\d{5}$")) return b + 1; }
    return NULL;
}
static bool ist_block_kopf(const eintrag *g)
{
    /* NEU 1.0.10 (da_Chris86 12.11.2026 23:43: "die Elf-Datei kommt ja zu dem Programm dazu, wie bei den anderen Kacheln"): auch eine Kachel
     * ohne Dateien (nur noch Sonys Eintrag, z. B. TabShifter) ist der Kopf ihres Blocks - ihr Programm (selbst hochgeladen beim Payload
     * Manager oder auf dem USB-Stick) und ihre Daten stehen unter ihr und gehen mit ihr, wie bei jeder Kachel */
    bool ohne_dateien = g->Kachel && g->KachelId && !g->KachelOrdner && g->PfadeBasis.n == 0;
    if (g->Jailbreak || g->SmDatei || (g->Kat != 1 && g->Kat != 6) || (g->PfadeBasis.n == 0 && !ohne_dateien)) return false;
    if (g->Teil && strcmp(g->Teil, "Spiel") != 0) return false;
    return kopf_kennung(g) != NULL;
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 14): Kachel eines Jailbreak-Einstiegs als Kopf (nur für Programmdateien, siehe kopf_zaehlt) */
static bool ist_jb_kopf(const eintrag *g)
{
    if (!g->Jailbreak || g->SmDatei || g->Kat != 7 || g->PfadeBasis.n == 0) return false;
    if (g->Teil && strcmp(g->Teil, "Spiel") != 0) return false;
    return kopf_kennung(g) != NULL;
}
/* NEU 1.0.8 (Befund 14): eine Versionsangabe am Ende eines Titels zählt beim Namensvergleich nicht ("WebKit Autoloader v0.4.0" ->
 * "WebKit Autoloader", "Web File Manager 1.13-rc2" -> "Web File Manager"). Nur eindeutige Versionen ("v" mit Ziffer oder eine Zahl mit
 * Punkt) - "Train Sim World 6" bleibt, wie er ist. */
static const char *titel_ohne_version(kern *k, const char *t)
{
    const char *r = h_trim(A, h_r(A, t, "(?i)[\\s_\\-]*[\\(\\[]?(v\\d[\\w.+\\-]*|\\d+\\.\\d+[\\w.+\\-]*)[\\)\\]]?\\s*$", ""));
    return r[0] ? r : t;
}
static const char *kopf_titel(kern *k, const eintrag *g, const char *id)
{
    const char *t = app_titel(k, id);
    if (t && t[0]) return t;
    const char *x = g->TextBasis ? g->TextBasis : "";
    if (txt_beginnt(x, T("Tool-Kachel: ", "Tool tile: "))) x += strlen(T("Tool-Kachel: ", "Tool tile: "));
    if (txt_beginnt(x, T("Kachel ohne Dateien: ", "Tile without files: "))) x += strlen(T("Kachel ohne Dateien: ", "Tile without files: "));   /* NEU 1.0.10 (23:43) */
    const char *e = strstr(x, VERB(A, " (", id, ")"));
    return e ? a_kopie_n(A, x, (size_t)(e - x)) : "";
}
/* Der Teil eines Pfads, der sagt, wem er gehört: /user/data/<X>, /user/data/homebrew/<X>, /mnt/<Speicher>/<X> - bei reinen Sammelordnern
 * (homebrew, payloads, games ...) auf M.2/USB der Ordner darin. NULL = gehört keiner App (z. B. Sony-Ordner). */
static const char *besitzer_teil(kern *k, const char *p)
{
    /* NEU 1.0.10: Spieldateien und Spielstände eines Playden-Spiels gehören laut Playdens Liste seiner Kachel (playden_spiele) */
    for (int i = 0; i < PL_PFAD.n; i++) {   /* auch Teile darin (Codex-Prüfung 160 (3): Ordner mit geschütztem Inhalt wird aufgeteilt) */
        size_t l = strlen(PL_PFAD.e[i]);
        if (!strncmp(p, PL_PFAD.e[i], l) && (p[l] == 0 || p[l] == '/')) return PL_ID.e[i];
    }
    /* 1.3 (Freigabe da_Chris86 20.11.2026 17:47): ein Unterordner mit der Kennung einer Kachel ist nur am Namen erkannt - KEINE feste
     * Zuordnung mehr (er ging sonst mit dem Block-Haken und der vollständigen Bereinigung mit); angezeigt wird er im Block der Kachel mit
     * eigenem Haken (kennung_erkannt, wie erkannt_anzeigen) */
    /* NEU 1.3: Spieldatei bzw. Spielordner eines Kraken-Spiels gehören laut seinem Zwischenspeicher der Kachel mit dieser Kennung (kraken_spiele) */
    for (int i = 0; i < KR_PFAD.n; i++) {
        size_t l = strlen(KR_PFAD.e[i]);
        if (!strncmp(p, KR_PFAD.e[i], l) && (p[l] == 0 || p[l] == '/')) return KR_ID.e[i];
    }
    /* NEU 1.9: Daten-Ordner einer bekannten App in /data/homebrew (HB_DATEN, aus ihrem Quellcode) gehören der App mit dieser Kennung -
     * fest nur, wenn ihre Kachel genau einmal da ist (Schritt 1 in kachel_bloecke), sonst wie bisher nicht raten. Prüfung 691 (P3-1): nur
     * der Ordner selbst - ist er aufgeklappt (z. B. ein Spiel-Abbild darin), bleiben seine Teile, wie sie waren (rot wird nur der Ordner) */
    {   htreffer mh = h_mt(A, p, "^/user/data/homebrew/([^/]+)$");
        const char *hid = NULL;
        if (mh.ok && kern_hb_app(mh.gr[1], &hid, NULL) && hid) return hid; }
    /* NEU 1.0.10: Daten je App in /system_data (Web-Zwischenspeicher, ps4mount) gehören der App mit dieser Kennung, eine Sicherung von
     * Sonys App-Datenbank dem Tool in ihrem Namen (Schritt 5 der Suche) */
    htreffer ms = h_mt(A, p, "^/system_data/(?:httpcache/nobackup|ps4mount/(?:app|patch|stage|addcont))/([A-Z]{4}\\d{5})$");
    if (ms.ok) return ms.gr[1];
    /* E-2912-07: Sonys Notiz zum Cloud-Abgleich eines Spiels (savedata..._for_cloud/sync|auto_sync/<Kennung>.dat) gehört dem Spiel mit dieser Kennung */
    ms = h_mt(A, p, "^/user/home/[0-9a-f]{8}/savedata(?:_prospero)?_for_cloud/(?:sync|auto_sync)/([A-Z]{4}\\d{5})(?:_local)?\\.dat$");
    if (ms.ok) return ms.gr[1];
    /* NEU 1.5 (#587): die Zusatzinhalt-Infos (Sony) eines Spiels gehören dem Spiel mit dieser Kennung */
    /* NEU 2.0 (da_Chris86 25.12.2026, Originalkonsole .24: "Store-Bildercache: 6 Ordner, davon passen 0 zu installierten Spielen" - sie gehörten aber
     * zu GT7, Forza 5, F1 25 und GTA VI): Sonys Store-Bilder gehören dem Spiel - catalog_downloader/appmeta/<Kennung> direkt, conceptmeta/<conceptId>
     * über die conceptId aus /user/appmeta/<Kennung>/param.json (STORE_KONZEPT, beim Store-Bildercache in der Suche gefüllt) */
    ms = h_mt(A, p, "^/user/catalog_downloader/appmeta/([A-Z]{4}\\d{5})$");
    if (ms.ok) return ms.gr[1];
    ms = h_mt(A, p, "^/user/catalog_downloader/conceptmeta/(\\d+)$");
    if (ms.ok) { const char *sid = mt_hole(&k->STORE_KONZEPT, ms.gr[1]); if (sid) return sid; }
    ms = h_mt(A, p, "^/user/appmeta/(?:addcont|push_resource)/([A-Z]{4}\\d{5})$");   /* push_resource: E-2712-24, Kachelbilder im Block ihrer Kachel */
    if (ms.ok) return ms.gr[1];
    /* NEU 1.9 (Konsolentest .102 21.12.2026 06:30: "Kachel-Infos der PS5: DRIVECLUB" stand unter Sonstiges statt im Block des Spiels):
     * Sonys Angaben zu einem Spiel auf dem erweiterten Speicher gehören dem Spiel mit dieser Kennung */
    ms = h_mt(A, p, "^(?:/system_data/priv|/user)/appmeta/external/([A-Z]{4}\\d{5})$");   /* 21.12.2026: auch die Kachelbilder (/user/appmeta/external) */
    if (ms.ok) return ms.gr[1];
    /* NEU 1.6 (da_Chris86 06.12.2026 22:24: "die backports müssen sitzen je nach spiel"): ShadowMountPlus' Ordner backports enthält je Spiel
     * einen Ordner, dessen Name mit der Kennung beginnt - er gehört diesem Spiel (merke_backports; 07.12.: nur direkt darin, wie ShadowMount+) */
    ms = h_mt(A, p, "(?i)^" BP_ORT "/([A-Z]{4}\\d{5})(?!\\d)[^/]*(?:/|$)");
    if (ms.ok) return a_gross(A, ms.gr[1]);
    /* NEU 1.3 (21.11.2026): die Dateien je Spiel in ps4mounts Datenordner (<Kennung>.src, <Inhalts-ID>.accopy/.acpg) gehören dem Spiel */
    ms = h_mt(A, p, "(?-i)^/user/data/ps4mount/(?:([A-Z]{4}\\d{5})\\.(?:src|dlcoff|upd)|[A-Z]{2}\\d{4}-([A-Z]{4}\\d{5})_\\d{2}-[A-Z0-9]{16}\\.(?:accopy|acpg|acpend|removed))$");
    if (ms.ok) return ms.gr[1] && ms.gr[1][0] ? ms.gr[1] : ms.gr[2];
    ms = h_mt(A, p, "^/system_data/priv/mms/(?:app|appinfo)\\.db\\.([A-Za-z0-9_-]+)\\.bak$");
    if (ms.ok) {   /* Codex-Prüfung 159 (4): klein - app.db.TabShifter.bak und appinfo.db.tabshifter.bak gehören demselben */
        char *kl = (char *)a_kopie(A, ms.gr[1]);
        for (char *c = kl; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
        return kl;
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026): selbst hochgeladenes Programm im Ordner eines Payload-Verwalters (ablage_ausgliedern) gehört dem
     * Programm mit diesem Namen, nicht dem Verwalter ("TabShifter.elf ist kein offizieller Download vom Payload Manager") */
    ms = h_mt(A, p, "^/user/data/[^/]+/payloads/local/([^/]+?)(?:@[^/]*)?(?:\\.(?i:elf|bin))?(?:/|$)");
    if (ms.ok && ms.gr[1][0]) return ms.gr[1];
    htreffer m = h_mt(A, p, "^/user/data/homebrew/([^/]+)");
    if (m.ok) return m.gr[1];
    m = h_mt(A, p, "^/user/data/([^/]+)");
    if (m.ok) return h_gleich(m.gr[1], "homebrew") ? NULL : m.gr[1];
    m = h_mt(A, p, "^/mnt/(?:ext\\d+|usb\\d+)/([^/]+)(?:/([^/]+))?");
    if (m.ok) {
        if (h_m(m.gr[1], "^(homebrew|payloads?|games|data|user|system_data|lost\\+found)$")) return m.gr[2][0] ? m.gr[2] : NULL;
        return m.gr[1];
    }
    return NULL;
}
static bool name_ist_datei(const char *x) { return r_m(x, "\\.[A-Za-z][A-Za-z0-9]{0,7}$"); }
/* Beginnt der Text (Ordner-/Dateiname oder Titel) mit dem Schlüssel s (klein, nur Buchstaben/Ziffern - andere Zeichen im Text zählen beim
 * Vergleich nicht), und endet der Schlüssel dort an einer Grenze? Grenze: Ende, - _ . + oder eine Ziffer; mit leer_ok auch ein Leerzeichen.
 * Codex-Prüfung 40 (2): "Minecraft Dungeons" (ein anderes Produkt) gehört nicht zur Kachel "Minecraft" - "playden-games", "blackbox-v2",
 * "orbit_store" schon (App-Ordner tragen Trenner, Produktnamen Leerzeichen). */
static bool beginnt_mit_schluessel(const char *text, const char *s, bool titel)
{
    const char *p = text;
    if (!s[0]) return false;
    while (*s) {
        unsigned char c = (unsigned char)*p;
        if (!c) return false;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
        bool an = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        /* Codex-Prüfung 56: "+" ist im Schlüssel "plus" (tool_schluessel) - hier genauso ("SpiegelMount+-cache" unter "Spiegel Mount+") */
        if (c == '+') { if (strncmp(s, "plus", 4) != 0) return false; s += 4; p++; continue; }
        if (!an) { p++; continue; }   /* Leerzeichen, Satz- und Sonderzeichen (auch ™ ®) zählen beim Vergleich nicht - wie tool_schluessel */
        if (c != (unsigned char)*s) return false;
        p++; s++;
    }
    unsigned char n = (unsigned char)*p;
    if (n == 0) return true;
    /* Codex-Prüfung 41 (5): im Titel ist JEDES Zeichen außer Buchstabe/Ziffer eine Grenze ("ProsperoEden™ Switch UI") */
    if (titel) return !((n >= 'a' && n <= 'z') || (n >= 'A' && n <= 'Z') || (n >= '0' && n <= '9'));
    return n == '-' || n == '_' || n == '.' || n == '+' || (n >= '0' && n <= '9');
}
/* NEU 1.9 (Zuordnungs-Test 16.12.2026 auf der Testkonsole: /data/PS5-Cooling-Center stand allein unter Sonstiges, obwohl die Kachel
 * "PS5 Cooling & System Center - Pro" da war - der Name passte weder ganz noch am Anfang): alle Wörter des Ordner- bzw. Dateinamens kommen
 * in derselben Reihenfolge als ganze Wörter im Namen der Kachel vor, der mehr Wörter hat. Mindestens zwei Wörter mit 3 oder mehr Zeichen
 * zählen, "ps4"/"ps5" nicht mit (sagt nur, für welche Konsole) - ein einzelnes Wort reicht nie. Nur ein Indiz: der Ordner kommt als
 * "erkannt, nicht bewiesen" in den Block (Beleg 5) - der Block-Haken nimmt ihn nicht mit, Löschen bleibt wie bisher (Gesamttest: echte
 * Aufstellung von da_Chris86s PS5 vom 21.11.2026, dort ist er über das Programm genauso nur "erkannt"). */
static int woerter_teilen(const char *s, char *buf, size_t bl, const char **w, int max)   /* Wörter klein in buf, je mit 0 dahinter */
{
    int n = 0; size_t o = 0;
    while (*s && n < max) {
        while (*s && !(((unsigned char)*s | 32) >= 'a' && ((unsigned char)*s | 32) <= 'z') && !(*s >= '0' && *s <= '9')) s++;
        const char *b = s;
        while ((((unsigned char)*s | 32) >= 'a' && ((unsigned char)*s | 32) <= 'z') || (*s >= '0' && *s <= '9')) s++;
        size_t l = (size_t)(s - b);
        if (!l) continue;
        if (o + l + 1 > bl) break;
        w[n++] = buf + o;
        for (size_t i = 0; i < l; i++) buf[o++] = (char)((b[i] >= 'A' && b[i] <= 'Z') ? b[i] - 'A' + 'a' : b[i]);
        buf[o++] = 0;
    }
    return n;
}
static bool woerter_im_titel(const char *stamm, const char *titel)
{
    const char *w1[12], *w2[16]; char b1[512], b2[512];
    int n1 = woerter_teilen(stamm, b1, sizeof b1, w1, 12), n2 = woerter_teilen(titel, b2, sizeof b2, w2, 16), stark = 0;
    if (n1 < 2 || n2 <= n1) return false;
    for (int i = 0; i < n1; i++) if (strlen(w1[i]) >= 3 && strcmp(w1[i], "ps5") && strcmp(w1[i], "ps4")) stark++;
    if (stark < 2) return false;
    int j = 0;
    for (int i = 0; i < n1; i++) { while (j < n2 && strcmp(w1[i], w2[j])) j++; if (j >= n2) return false; j++; }
    return true;
}
/* 1 = gleich, 2 = einer beginnt mit dem anderen (an einer Grenze); 0 = passt nicht (alle Wörter im Kachelnamen: woerter_im_titel, nur
 * Indiz in Beleg 5). Nur der ANFANG zählt - ein Name irgendwo mittendrin nicht mehr (Codex-Prüfung 40). tk/dk: Schlüssel von App und
 * Eintrag, titel/stamm: die Originale dazu. */
static int name_stufe(const char *tk, const char *titel, const char *ak, const char *dk, const char *stamm)
{
    size_t lt = strlen(tk), ld = strlen(dk);
    if (ld == 0) return 0;
    if ((ak[0] && !strcmp(ak, dk)) || (lt && !strcmp(tk, dk))) return 1;
    if (lt == 0) return 0;
    if (ld > lt && lt >= 5 && beginnt_mit_schluessel(stamm, tk, false)) return 2;   /* "playden-games" unter "Playden" */
    if (lt > ld && ld >= 5 && beginnt_mit_schluessel(titel, dk, true)) return 2;     /* "prosperoeden" unter "ProsperoEden Switch UI" */
    return 0;
}
/* NEU 1.0.7 (PS5-Test 03.11.2026): bester Kopf für einen Namen (Stufen wie name_stufe). -1 = keiner passt, -2 = mehrere.
 * Passen in der besten Stufe mehrere Kacheln mit GENAU demselben Namen (da_Chris86s PS5: zwei Kacheln "Orbit Store" - ORBT00001 vom
 * Programm orbit_store.elf und dessen TV-App PPSA99177), ist es dasselbe Programm: der Eintrag steht unter der Kachel im passenden
 * Bereich (Daten und Dateien unter der App/Tool-Kachel, Spiele unter dem Spiel) - nur, wenn es dort genau EINE davon gibt. Gelöscht wird er trotzdem nur,
 * wenn er selbst angehakt ist und seine Kachel wirklich entfernt wurde (kern_loeschen.c). */
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 14): auch Kacheln eines Jailbreak-Einstiegs (WebKit-Autoloader WKAL00001) sind Köpfe - aber nur
 * für Programmdateien (ELF/BIN, z. B. webkit-autoloader-installer_v0.6.2.elf) und feste Zuordnungen (tool_alias: ps5_autoloader). Andere
 * Daten kommen nie per Namensvergleich in den Bereich Jailbreak. kjb[t]: Kopf t ist so eine Kachel; payload: der Eintrag ist eine
 * Programmdatei. */
static const bool *kopf_jb; static bool kopf_payload;
static bool kopf_zaehlt(const char **kid, int t, const char *dk)
{
    if (!kid[t]) return false;
    if (!kopf_jb || !kopf_jb[t] || kopf_payload) return true;
    const char *ak = tool_alias(kid[t]);
    return ak[0] && !strcmp(ak, dk);
}
static int kopf_fuer_namen(pliste *liste, int n, const char **kid, const char **ktk, const char **ktt, const char *dk, const char *stamm, int kat)
{
    int beste = 4, tr = -1, anz = 0;
    for (int t = 0; t < n; t++) {
        if (!kopf_zaehlt(kid, t, dk)) continue;
        int st = name_stufe(ktk[t], ktt[t], tool_alias(kid[t]), dk, stamm);
        if (!st) continue;
        if (st < beste) { beste = st; tr = t; anz = 1; }
        else if (st == beste) anz++;
    }
    if (anz <= 1) return tr;
    /* Codex-Prüfung 56: zwei verschiedene Apps mit gleichem Namen im selben Bereich ("FTP Server") - nicht raten */
    int erst = -1, passend = -1, np = 0, will = kat == 1 ? 1 : 6;
    for (int t = 0; t < n; t++) {
        if (!kopf_zaehlt(kid, t, dk) || name_stufe(ktk[t], ktt[t], tool_alias(kid[t]), dk, stamm) != beste) continue;
        if (erst < 0) erst = t;
        else if (strcmp(ktt[t], ktt[erst]) != 0) return -2;
        if (((eintrag *)liste->e[t])->Kat == will) { passend = t; np++; }
    }
    return np == 1 ? passend : -2;
}
/* NEU 1.9 (Regel 1c): liegt in p genau ein Eintrag, der leere Ordner games? */
static bool etahen_nur_leeres_games(kern *k, const char *p)
{
    dliste *d = s_liste(k->S, p, false);
    if (!d || d->n != 1 || !d->e[0].ist_ordner || d->e[0].ist_link || !h_gleich(d->e[0].name, "games")) return false;
    dliste *g = s_liste(k->S, VERB(A, p, "/games"), false);
    return g && g->n == 0;
}
/* Regel 2 (Name) der Zuordnung für den Besitzer-Teil oc eines Pfads: eine Programmdatei ohne Version und Endung, eine Datei ohne Endung, sonst
 * der Name. NEU 1.0.7 (PS5-Test 03.11.2026): "ps5-" vorne sagt nur, für welche Konsole es ist (ps5-web-file-manager_v1.11b.elf -> Kachel
 * "Web File Manager") - zählt nur, wenn mit dem vollen Namen gar nichts passt. Codex-Prüfung 103 (P2): als eigene Funktion, damit eine
 * PKG-Datei ohne lesbare Nummer (kachel_bloecke) genau dieselbe Regel bekommt wie ihr Ordner. Setzt kopf_payload. */
static int kopf_fuer_besitzer_namen(kern *k, pliste *liste, int n, const char **kid, const char **ktk, const char **ktt, const char *oc, int kat)
{
    bool datei = name_ist_datei(oc);
    htreffer pm = h_mt(A, oc, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?:elf|bin)$");
    bool payload = pm.ok;
    const char *stamm = payload ? pm.gr[1] : (datei ? h_r(A, oc, "\\.[A-Za-z][A-Za-z0-9]{0,7}$", "") : oc);
    /* 1.0.10 (da_Chris86 12.11.2026 06:48: garlic-savemgr.instance.lock stand als "Inhalt unklar" unter Sonstiges): eine Datei mit zwei
     * Endungen (.instance.lock, .tar.gz) - auch die zweite weg, sonst passt der Name zu keinem Programm */
    if (!payload && datei && name_ist_datei(stamm)) { const char *s2 = h_r(A, stamm, "\\.[A-Za-z][A-Za-z0-9]{0,7}$", ""); if (strlen(s2) >= 3) stamm = s2; }
    const char *dk = tool_schluessel(k, stamm);
    kopf_payload = payload;
    int t1 = kopf_fuer_namen(liste, n, kid, ktk, ktt, dk, stamm, kat);
    if (t1 == -1) { htreffer mp = h_mt(A, stamm, "^ps5[-_ ](.+)$"); if (mp.ok) t1 = kopf_fuer_namen(liste, n, kid, ktk, ktt, tool_schluessel(k, mp.gr[1]), mp.gr[1], kat); }
    return t1;
}
static bool gleich_ci_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y || !x) return false;
    }
    return true;
}
/* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86 16:15 und 16:22: "jedes Spiel und jede Kachel-App soll alles an Daten bekommen, was sie
 * selbst anlegt" - "nicht nur nach meinen Programmen ... auch zukünftig für die Community"): BELEG AUS DER APP SELBST. Was nach Kennung
 * und Namen keiner Kachel gehört, wird im Programm der Kacheln gesucht - nur lesen, stückweise. Programm = ELF-Dateien (eboot.bin, *.elf,
 * erkannt an den ersten 4 Bytes) direkt im App-Ordner der Kachel, in ihrem Homebrew-Ordner unter /data (ShadowMount-Quelle) und in den
 * Daten-Ordnern und Payload-Dateien, die schon unter ihr stehen. Steht dort der Pfad (/data/<Name>, /data/homebrew/<Name>) bzw. bei einer
 * Punkt-Datei direkt auf einem Speicher ihr Name (.orbit-drive), gehört der Eintrag zu dieser Kachel. da_Chris86s PS5: /data/PCSX2,
 * /data/PS5SXHelper.lock und /data/whitelist.txt stehen im Programm von PS5SX2, .orbit-drive in orbit_store.elf (Orbit Store).
 * Nennen mehrere Kacheln den Pfad, zählt die mit den meisten Programmdateien, die ihn nennen (PS5SX2: eboot.bin, PS5SXHelper.elf und
 * PS5SX2Installer.elf - die Disc-Kachel "Reload PS2 Disc", die PS5SX2 anlegt, nur ihre Kopie der eboot.bin); bei Gleichstand bleibt
 * der Eintrag, wo er war - nicht raten. Nie so zugeordnet: Kennungs-Ordner, Daten-Ordner bekannter Tools ohne Kachel (etaHEN, garlic ...),
 * ELF-, BIN- und PKG-Dateien (ein Programm nennt oft fremde Tools, die es nur benutzt), Gesperrtes (PS5 Cleanup selbst). Grenzen:
 * Programmdateien bis 128 MB, zusammen höchstens 1 GB - was danach käme, wird nicht gelesen und kann eine Zuordnung verhindern, nie
 * herbeiführen. Verknüpfungen werden nie verfolgt, auch nicht im Weg davor. Höchstens 4096 ungeklärte Einträge je Suche, EIN Durchgang.
 * (Codex-Prüfung 56/57: linke Grenze, nicht Lesbares zählt als offen, gleichnamige Apps, Speicher, Abbrechen.) */
#ifndef BELEG_DATEI_MAX   /* NEU 1.8: im Test kleiner (lauf_zuordnung.sh Lauf 13) */
#define BELEG_DATEI_MAX (128LL << 20)   /* Codex-Prüfung 58: Abbrechen wirkt zwischen zwei Dateien - eine Datei ist in Bruchteilen einer Sekunde gelesen */
#endif
#define BELEG_UNBEKANNT 1000000          /* Codex-Prüfung 58: Ordner nicht lesbar - unbekannt viele Programme, keine sichere Zuordnung */
/* NEU 1.9 (Zuordnungs-Test .102 17.12.2026: mit 18 zusätzlichen Apps aus dem ProsperoStore lagen 2,2 GB Programmdateien auf der Konsole - über
 * 1 GB wurde nicht mehr gelesen, und Ordner, die vorher fest bei ihrer Kachel standen (suds-and-sorcery, pcc-*.log), fielen nach Sonstiges
 * zurück): zusammen höchstens 4 GB wie beim Rezept (REZ_GESAMT_MAX, dort 2,2 GB in 6 s gelesen), dazu höchstens BELEG_ZEIT_S Sekunden (je Stück geprüft) -
 * auf langsamem Speicher zählt der Rest wie bisher als nicht gelesen (verhindert eine Zuordnung, führt nie eine herbei) */
/* NEU 1.9 (Haertetest .102 19.12.2026: 100 Apps = 5,1 GB Programmdateien allein in den App-Ordnern - 9 Programme blieben ungelesen, und Ordner
 * wie genplus, nfs-blackbox, machete_* fielen nach Sonstiges): 16 GB; was bremst, ist die Zeitgrenze BELEG_ZEIT_S (langsamer Speicher),
 * und gelesen wird kleinste Datei zuerst (beleg_gr_vgl) - reicht die Zeit nicht, bleiben nur die groessten ungelesen */
#ifndef BELEG_GESAMT_MAX
#define BELEG_GESAMT_MAX (16LL << 30)
#endif
#define BELEG_ZEIT_S 60
static double beleg_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
#define BELEG_KANDIDATEN 4096  /* je Suche höchstens so viele ungeklärte Einträge (Speicher) - der Rest bleibt, wo er war */
typedef struct { const char *pfad; int kopf; long long gr; bool zu_gross; const unsigned long long *lauf; int nl; } bdatei;   /* NEU 1.3: lauf != NULL = Programm in einem Abbild (pfad), nl Stücke (Stelle, Länge) */
typedef struct { bdatei *e; int n, cap; mtab gesehen; int *offen; } bliste;
static int beleg_gr_vgl(const void *a, const void *b)   /* NEU 1.9: kleinste Programmdatei zuerst, bei gleicher Groesse nach Pfad (immer gleiche Reihenfolge) */
{
    const bdatei *x = a, *y = b;
    if (x->gr != y->gr) return x->gr < y->gr ? -1 : 1;
    return strcmp(x->pfad, y->pfad);
}
/* Art eines Pfads: 0 = gibt es nicht oder ein Teil des Wegs ist eine Verknüpfung (wird nie verfolgt - Codex-Prüfung 56/57: auch nicht im
 * Weg davor), 1 Datei, 2 Ordner, -1 nicht lesbar (zählt als offen). Geprüft wird jeder Teil unterhalb der Speicherwurzel
 * (/user/app, /user/data, /mnt/extN, /mnt/usbN ...) aus der Liste seines Ordners. */
static int beleg_art(kern *k, const char *p, long long *gr)
{
    htreffer w = h_mt(A, p, "^(/[^/]+/[^/]+)(/.+)$");
    if (!w.ok) return 0;
    const char *ob = w.gr[1], *rest = w.gr[2];
    int art = 0;
    while (*rest == '/') {
        rest++;
        const char *e = strchr(rest, '/');
        const char *teil = e ? a_kopie_n(A, rest, (size_t)(e - rest)) : rest;
        dliste *dl = NULL;
        VERSUCHE { dl = s_liste(k->S, ob, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        if (!dl) return -1;
        art = 0;
        for (int i = 0; i < dl->n; i++) if (!strcmp(dl->e[i].name, teil)) {
            if (dl->e[i].ist_link) return 0;
            if (gr && !dl->e[i].ist_ordner) *gr = S_GR0(k->S, VERB(A, ob, "/", teil), &dl->e[i]);
            art = dl->e[i].ist_ordner ? 2 : 1;
            break;
        }
        if (!art) return 0;
        if (!e) break;
        if (art != 2) return 0;
        ob = VERB(A, ob, "/", teil); rest = e;
    }
    return art;
}
/* NEU 1.5 (da_Chris86 02.12.2026: "der Helfer von VLC hat einen eigenen Eintrag - müsste der nicht zu VLC gehören?"): Regel 2b für
 * Programmdateien (.elf/.bin) mit kurzem App-Namen. Die Namensregel verlangt für "beginnt mit" mindestens 5 Zeichen (sonst passt
 * zu viel), darum blieb vlc_helper_0.6.1.elf neben der Kachel "VLC". Jetzt reicht der kurze Name (3-4 Zeichen, an einer Grenze),
 * wenn die Programmdatei SELBST die Kennung dieser Kachel nennt (vlc_helper nennt PPSA85300) - zwei unabhängige Belege statt einer
 * Liste bekannter Programme. Passt es zu mehr als einer Kachel: nicht raten. Nur lesen, Datei bis BELEG_DATEI_MAX. */
/* Codex-Prüfung 590 (P1): die Kennung zählt nur als ganzes Wort (davor und dahinter kein Buchstabe und keine Ziffer - "KURZ710501"
 * ist nicht "KURZ71050"); (P2) Abbrechen wirkt auch mitten in einer Datei. Ein Treffer ganz am Dateiende (ohne Zeichen dahinter)
 * zählt nicht - im Zweifel keine Zuordnung. */
typedef struct { kern *k; const char *was; size_t wl; unsigned char rest[24]; size_t rn; bool gefunden, abbruch; unsigned char *buf; } nennt_st;
static bool nennt_wort(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
static bool nennt_weiter(void *c, const unsigned char *d, size_t n)
{
    nennt_st *s = c;
    if (s->gefunden) return false;
    if (s->k->abbruch) { s->abbruch = true; return false; }
    memcpy(s->buf, s->rest, s->rn); memcpy(s->buf + s->rn, d, n);
    size_t m = s->rn + n;
    for (size_t i = s->rn ? 1 : 0; i + s->wl < m; i++) {   /* "<": dahinter muss noch ein Zeichen liegen; Stelle 0 des Rests war schon dran */
        if (s->buf[i] != (unsigned char)s->was[0] || memcmp(s->buf + i, s->was, s->wl)) continue;
        if (i > 0 && nennt_wort(s->buf[i - 1])) continue;
        if (nennt_wort(s->buf[i + s->wl])) continue;
        s->gefunden = true; return false;
    }
    s->rn = m < s->wl + 1 ? m : s->wl + 1; memmove(s->rest, s->buf + m - s->rn, s->rn);   /* Kennung + ein Zeichen davor über die Grenze */
    return true;
}
#define NENNT_DATEI_MAX (32LL << 20)    /* Codex-Prüfung 590 (P2): Helfer-Programme sind klein - größere werden für Regel 2b nicht gelesen */
#define NENNT_GESAMT_MAX (512LL << 20)  /* und je Lauf zusammen höchstens so viel */
static long long nennt_gesamt;
static int datei_nennt(kern *k, const char *pfad, const char *was, long long gr)   /* 1 ja, 0 nein, -1 nicht lesbar/zu viel/Abbruch */
{
    nennt_st st = { k, was, strlen(was), {0}, 0, false, false, NULL };
    if (st.wl < 4 || st.wl > 16 || gr > NENNT_DATEI_MAX || nennt_gesamt + gr > NENNT_GESAMT_MAX) return -1;
    nennt_gesamt += gr;
    st.buf = malloc((1u << 20) + sizeof st.rest); if (!st.buf) return -1;
    volatile int r = -1; unsigned char *volatile puf = st.buf;
    VERSUCHE { r = s_stuecke(k->S, pfad, (1u << 20), nennt_weiter, &st); } FANGE { free(puf); WEITERWERFEN(); } ENDE_VERSUCHE;   /* Codex-Prüfung 591 (P3) */
    free(puf);
    if (st.abbruch) wirf(AUSN_ABBRUCH, "");
    return st.gefunden ? 1 : r < 0 ? -1 : 0;
}
static int kurzname_payload_kopf(kern *k, int n, const char **kid, const char **ktk, const char *oc, const char *pfad)
{
    htreffer pm = h_mt(A, oc, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?:elf|bin)$");
    if (!pm.ok || !h_m(pfad, "(?i)\\.(elf|bin)$")) return -1;
    const char *stamm = pm.gr[1];
    long long gr = 0; if (beleg_art(k, pfad, &gr) != 1 || gr <= 0 || gr > NENNT_DATEI_MAX) return -1;
    int treffer = -1, z = 0, gelesen = 0;
    for (int t = 0; t < n && z < 2; t++) {
        if (!kid[t] || !h_m(kid[t], "^[A-Z]{4}\\d{5}$")) continue;
        size_t lt = strlen(ktk[t]);
        if (lt < 3 || lt > 4 || !beginnt_mit_schluessel(stamm, ktk[t], false)) continue;
        if (++gelesen > 4) return -1;   /* zu viele kurze Namen passen - nicht raten */
        int r = datei_nennt(k, pfad, kid[t], gr);
        if (r < 0) return -1;
        if (r == 1) { treffer = t; z++; }
    }
    return z == 1 ? treffer : -1;
}
static void beleg_datei(kern *k, bliste *l, const char *p, long long gr, int kopf)
{
    if (!h_m(h_blatt(A, p), "\\.(elf|self|bin)$")) return;
    const char *sch = a_fmt(A, "%d|%s", kopf, p);
    if (mt_hat(&l->gesehen, sch)) return;
    mt_setze(A, &l->gesehen, sch, (void *)1);
    const unsigned char *d; size_t dn;
    if (!s_kopf(k->S, p, 4, &d, &dn)) { l->offen[kopf]++; return; }   /* Codex-Prüfung 57: nicht lesbar = offen */
    if (dn < 4) return;
    bool elf = d[0] == 0x7F && d[1] == 'E' && d[2] == 'L' && d[3] == 'F', self = d[0] == 0x4F && d[1] == 0x15 && d[2] == 0x3D && d[3] == 0x1D;
    if (!elf && !self) return;
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 32; bdatei *neu = a_hole(A, sizeof(bdatei) * (size_t)l->cap); if (l->n) memcpy(neu, l->e, sizeof(bdatei) * (size_t)l->n); l->e = neu; }
    l->e[l->n++] = (bdatei){ p, kopf, gr, gr > BELEG_DATEI_MAX, NULL, 0 };   /* zu große Programme zählen als "nicht gelesen" */
}
static void beleg_pfad(kern *k, bliste *l, const char *p, int kopf)   /* Datei: sie selbst; Ordner: seine oberste Ebene */
{
    long long gr = 0;
    int art = beleg_art(k, p, &gr);
    if (art < 0) { l->offen[kopf] = BELEG_UNBEKANNT; return; }
    if (art == 1) { beleg_datei(k, l, p, gr, kopf); return; }
    if (art != 2) return;
    dliste *dl = NULL;
    VERSUCHE { dl = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl) { l->offen[kopf] = BELEG_UNBEKANNT; return; }
    for (int i = 0; i < dl->n; i++) if (!dl->e[i].ist_ordner && !dl->e[i].ist_link && h_m(dl->e[i].name, "\\.(elf|self|bin)$")) { const char *q = VERB(A, p, "/", dl->e[i].name); beleg_datei(k, l, q, S_GR0(k->S, q, &dl->e[i]), kopf); }   /* NEU 2.1 (G1): Größe nur für Programme (beleg_datei sieht sich nur sie an) */
}
/* Suche in den Programmdateien (Codex-Prüfung 56/57/59): EIN Durchgang je Datei, Aufwand linear in der Dateigröße - egal wie viele
 * Einträge gesucht werden. Gefunden wird
 *  - "/data/<Weg>" bzw. "/user/data/<Weg>" mit Grenze links (Anfang der Datei, \0 oder Anführungszeichen davor - "/mnt/usb0/data/X" und
 *    "/mnt/usb0/user/data/X" zählen also nicht) und rechts (\0, "/" oder Anführungszeichen): jeder Teil-Weg bis zu einem "/" wird in einer
 *    Streutabelle nachgeschlagen ("PCSX2/bios/x" -> "PCSX2", "PCSX2/bios", ...);
 *  - Punkt-Namen (".orbit-drive") mit \0, "/" oder Anführungszeichen davor und \0, "/" oder Anführungszeichen dahinter.
 * Gelesen wird in Stücken zu 1 MB; zwischen zwei Stücken wird das Abbrechen geprüft. */
#define BELEG_STUECK (1u << 20)
#define BELEG_WEG_MAX 1000
#define BELEG_REST (BELEG_WEG_MAX + 100)    /* so viel bleibt vom Ende eines Stücks für das nächste stehen */
typedef struct { const char *k; size_t kl; int c; } bh_eintrag;
typedef struct { bh_eintrag *e; size_t cap; } bhash;
static uint32_t bh_wert(uint32_t h, unsigned char c) { return (h ^ c) * 16777619u; }
#define BH_SCHRITTE 64   /* Codex-Prüfung 60: jede Suche in der Streutabelle höchstens so viele Schritte - Aufwand bleibt begrenzt */
static bool bh_rein(bhash *t, const char *k, int c, int *naechster)   /* false: passt nicht (wird dann nicht geprüft) */
{
    uint32_t h = 2166136261u; size_t kl = strlen(k);
    for (size_t i = 0; i < kl; i++) h = bh_wert(h, (unsigned char)k[i]);
    size_t i = h & (t->cap - 1);
    for (int s = 0; s < BH_SCHRITTE; s++, i = (i + 1) & (t->cap - 1)) {
        if (!t->e[i].k) { t->e[i] = (bh_eintrag){ k, kl, c }; return true; }
        if (t->e[i].kl == kl && !memcmp(t->e[i].k, k, kl)) { naechster[c] = t->e[i].c; t->e[i].c = c; return true; }   /* gleicher Name: Kette */
    }
    return false;
}
static int bh_hole(const bhash *t, uint32_t h, const char *k, size_t kl)
{
    if (!t->cap) return -1;
    size_t i = h & (t->cap - 1);
    for (int s = 0; s < BH_SCHRITTE && t->e[i].k; s++, i = (i + 1) & (t->cap - 1))
        if (t->e[i].kl == kl && !memcmp(t->e[i].k, k, kl)) return t->e[i].c;
    return -1;
}
typedef struct {
    kern *k; bhash wege, punkte; int *naechster; bool *traf;
    unsigned char *b; size_t rn, schon; bool abbruch;
    double bis; bool zeit_um;   /* NEU 1.9 (Prüfung 693 P3-4): Lesezeit auch mitten in einer Datei */
} bscan;
static void beleg_treffer(bscan *st, int c) { for (; c >= 0; c = st->naechster[c]) st->traf[c] = true; }
static bool links_frei(const unsigned char *b, size_t q) { return q == 0 || b[q - 1] == 0 || b[q - 1] == '"'; }
static void beleg_bereich(bscan *st, const unsigned char *b, size_t len, size_t von, size_t bis)
{
    for (size_t p = von; p < bis; ) {
        const unsigned char *t = basis_suche(b + p, len - p, "/data/", 6);
        if (!t) break;
        size_t q = (size_t)(t - b);
        if (q >= bis) break;
        p = q + 1;
        bool frei = (q >= 5 && !memcmp(b + q - 5, "/user", 5)) ? links_frei(b, q - 5) : links_frei(b, q);
        if (!frei) continue;
        size_t i = q + 6; uint32_t h = 2166136261u;
        const char *w = (const char *)(b + i);
        while (i < len && i - (q + 6) < BELEG_WEG_MAX && b[i] != 0 && b[i] != '"') {
            if (b[i] == '/' && i > q + 6) { int c = bh_hole(&st->wege, h, w, i - (q + 6)); if (c >= 0) beleg_treffer(st, c); }
            h = bh_wert(h, b[i]); i++;
        }
        if (i - (q + 6) >= BELEG_WEG_MAX) { p = i; continue; }
        if (i > q + 6) { int c = bh_hole(&st->wege, h, w, i - (q + 6)); if (c >= 0) beleg_treffer(st, c); }
        p = i;                                              /* weiter hinter dem Weg - jedes Byte höchstens zweimal angesehen */
    }
    if (!st->punkte.cap) return;
    for (size_t p = von; p < bis; ) {
        const unsigned char *t = memchr(b + p, '.', bis - p);
        if (!t) break;
        size_t q = (size_t)(t - b);
        p = q + 1;
        if (!(q == 0 || b[q - 1] == 0 || b[q - 1] == '/' || b[q - 1] == '"')) continue;
        size_t i = q; uint32_t h = 2166136261u;
        while (i < len && i - q < 256 && b[i] != 0 && b[i] != '/' && b[i] != '"') { h = bh_wert(h, b[i]); i++; }
        if (i - q < 2 || i - q >= 256) { p = i > q ? i : q + 1; continue; }
        int c = bh_hole(&st->punkte, h, (const char *)(b + q), i - q);
        if (c >= 0) beleg_treffer(st, c);
        p = i;
    }
}
static bool beleg_weiter(void *c, const unsigned char *d, size_t n)
{
    bscan *st = c;
    if (st->k->abbruch) { st->abbruch = true; return false; }   /* Codex-Prüfung 59: zwischen zwei Stücken */
    if (st->bis > 0 && beleg_jetzt() > st->bis) { st->zeit_um = true; return false; }   /* NEU 1.9 (Prüfung 693 P3-4): die Datei zählt dann als nicht gelesen */
    if (d && n > BELEG_STUECK) {                               /* Codex-Prüfung 60: nie mehr als ein Stück auf einmal in den Puffer */
        for (size_t o = 0; o < n; o += BELEG_STUECK) if (!beleg_weiter(c, d + o, n - o < BELEG_STUECK ? n - o : BELEG_STUECK)) return false;
        return true;
    }
    bool ende = d == NULL;
    if (!ende) memcpy(st->b + st->rn, d, n);
    size_t len = st->rn + (ende ? 0 : n);
    size_t bis = ende ? len : (len > BELEG_REST ? len - BELEG_REST : 0);
    if (bis > st->schon) beleg_bereich(st, st->b, len, st->schon, bis);
    size_t neu = bis > st->schon ? bis : st->schon;
    size_t ab = neu > 8 ? neu - 8 : 0;                     /* 8 Bytes davor bleiben für die Grenze links ("/user", \0) */
    memmove(st->b, st->b + ab, len - ab);
    st->rn = len - ab; st->schon = neu - ab;
    return true;
}
/* NEU 1.3 (PS5-Test da_Chris86 19.11.2026: Jobee'sLair ist über ShadowMount als JobeesLair.exfat installiert - seine eboot.bin, in der
 * "/data/ps5-react" steht, lag für den Beleg aus der App unerreichbar im Abbild): die eboot.bin einer Kachel auch aus ihrem exFAT-Abbild
 * lesen. Gesucht wie in exf_innen: im Hauptverzeichnis, sonst in einem einzigen Unterordner. Liegt sie nicht am Stück, wird ihrer
 * FAT-Kette gefolgt. Nur lesen.
 *  1 = Programm gefunden (*lauf: nl Stücke Stelle/Länge im Abbild; bei zu großen Programmen *lauf = NULL, *zu_gross = true)
 *  0 = sicher kein Programm darin (lesbar, aber kein exFAT, keine eboot.bin, oder sie beginnt nicht mit dem Kopf eines Programms) -
 *      wie eine Datei, die kein Programm ist (beleg_datei)
 * -1 = nicht (ganz) lesbar - zählt als "nicht gelesen" (offen) */
#define BELEG_FAT_PUF 16384   /* FAT-Einträge je Lesevorgang */
static int exf_programm(exf *x, long long gr, unsigned long long **lauf, int *nl, unsigned long long *len, bool *zu_gross)
{
    unsigned char kopf[512];
    *lauf = NULL; *nl = 0; *len = 0; *zu_gross = false;
    if (gr < (long long)sizeof kopf) return 0;                     /* zu klein für ein exFAT */
    if (!exf_lies(x, 0, sizeof kopf, kopf)) return -1;
    if (memcmp(kopf + 3, "EXFAT   ", 8) != 0 || kopf[510] != 0x55 || kopf[511] != 0xAA) return 0;
    unsigned bps = kopf[108], spc = kopf[109];
    if (bps < 9 || bps > 12 || spc > 25 - bps) return 0;
    unsigned long long sek = 1ULL << bps;
    x->cl = 1ULL << (bps + spc); x->fat = pkg_le32(kopf + 80) * sek; x->heap = pkg_le32(kopf + 88) * sek; x->anz = pkg_le32(kopf + 92);
    uint32_t wurzel = pkg_le32(kopf + 96);
    if (x->fat < 24 * sek || x->heap <= x->fat || x->anz == 0 || x->anz > 0xFFFFFFF5u || wurzel < 2 || wurzel - 2 >= x->anz) return 0;
    size_t n; exf_eintrag e = {0}, eb = {0}, einzig = {0}; int ordner = 0; bool da = false;
    unsigned char *v = exf_daten_ganz(x, wurzel, EXF_VERZ_MAX, false, false, EXF_VERZ_MAX, &n);   /* Codex-Prüfung 372: streng */
    if (!v) return -1;
    for (size_t i = 0; (i = exf_naechster(v, n, i, &e)) != 0; ) {
        if (e.ordner) { ordner++; einzig = e; }
        else if (exf_gleich(e.name, "eboot.bin")) { eb = e; da = true; }
    }
    if (!da && ordner == 1) {
        unsigned char *u = exf_daten_ganz(x, einzig.c, einzig.laenge, true, einzig.am_stueck, EXF_VERZ_MAX, &n);
        if (!u) return -1;
        for (size_t i = 0; (i = exf_naechster(u, n, i, &e)) != 0; ) if (!e.ordner && exf_gleich(e.name, "eboot.bin")) { eb = e; da = true; break; }
    }
    if (!da || eb.laenge < 64) return 0;
    if (eb.c < 2 || eb.c - 2 >= x->anz) return -1;
    unsigned char m[4];
    if (!exf_lies(x, x->heap + (unsigned long long)(eb.c - 2) * x->cl, 4, m)) return -1;
    bool elf = m[0] == 0x7F && m[1] == 'E' && m[2] == 'L' && m[3] == 'F', self = m[0] == 0x4F && m[1] == 0x15 && m[2] == 0x3D && m[3] == 0x1D;
    if (!elf && !self) return 0;
    *len = eb.laenge;
    if (eb.laenge > (unsigned long long)BELEG_DATEI_MAX) { *zu_gross = true; return 1; }   /* zählt beim Lesen als "nicht gelesen" */
    unsigned long long cls = (eb.laenge + x->cl - 1) / x->cl;
    if (cls > (unsigned long long)(x->anz - (eb.c - 2))) return -1;
    kern *k = x->k;   /* für A */
    unsigned long long *lf = a_hole(A, sizeof(unsigned long long) * 2 * (size_t)cls);
    int z = 0;
    unsigned char *fp = NULL; uint32_t fb = 0, fn = 0;               /* Puffer für die FAT: Einträge fb .. fb+fn-1 */
    uint32_t c = eb.c;
    unsigned long long rest = eb.laenge;
    for (unsigned long long i = 0; i < cls; i++) {
        unsigned long long a = x->heap + (unsigned long long)(c - 2) * x->cl, m2 = rest < x->cl ? rest : x->cl;
        if (z && lf[2 * (z - 1)] + lf[2 * (z - 1) + 1] == a) lf[2 * (z - 1) + 1] += m2;
        else { lf[2 * z] = a; lf[2 * z + 1] = m2; z++; }
        rest -= m2;
        if (i + 1 == cls) break;
        if (eb.am_stueck) { c++; if (c - 2 >= x->anz) return -1; continue; }
        if (!fp || c < fb || c >= fb + fn) {                       /* FAT-Stück um c lesen */
            if (!fp) fp = a_hole(A, 4 * BELEG_FAT_PUF);
            fb = c; fn = BELEG_FAT_PUF;
            if ((unsigned long long)fb + fn > (unsigned long long)x->anz + 2) fn = x->anz + 2 - fb;
            if (!exf_lies(x, x->fat + (unsigned long long)fb * 4, (size_t)fn * 4, fp)) return -1;
        }
        uint32_t nx = pkg_le32(fp + 4 * (c - fb));
        if (nx < 2 || nx - 2 >= x->anz) return -1;                  /* Kette zu Ende oder kaputt, bevor die Datei voll ist */
        c = nx;
    }
    *lauf = lf; *nl = z;
    return 1;
}
static void beleg_abbild(kern *k, bliste *l, const char *p, int kopf)
{
    if (!h_m(p, "(?i)\\.exfat$")) return;
    const char *sch = a_fmt(A, "%d|%s|abbild", kopf, p);
    if (mt_hat(&l->gesehen, sch)) return;
    mt_setze(A, &l->gesehen, sch, (void *)1);
    long long gr = 0;
    if (beleg_art(k, p, &gr) != 1) { l->offen[kopf]++; return; }   /* nicht da, nicht lesbar oder Verknüpfung auf dem Weg */
    exf x = { k, p, A, 0, 0, 0, gr > 0 ? (unsigned long long)gr : 0, 0, 0, 0, NULL };
    unsigned long long *lauf = NULL, len = 0; int nl = 0; bool zg = false;
    volatile int r = -1;
    VERSUCHE { r = exf_programm(&x, gr, &lauf, &nl, &len, &zg); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
    if (r < 0) { l->offen[kopf]++; return; }
    if (r == 0) return;                                            /* sicher kein Programm darin */
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 32; bdatei *neu = a_hole(A, sizeof(bdatei) * (size_t)l->cap); if (l->n) memcpy(neu, l->e, sizeof(bdatei) * (size_t)l->n); l->e = neu; }
    static const unsigned long long leer[2] = { 0, 0 };
    l->e[l->n++] = (bdatei){ p, kopf, (long long)len, zg, lauf ? lauf : leer, lauf ? nl : 0 };
}
/* NEU 1.3: ein Programm im Abbild stückweise lesen (wie s_stuecke), Stück für Stück seiner Kette - 1 gelesen, -1 nicht lesbar */
static int beleg_abbild_lesen(kern *k, const bdatei *b, bscan *st)
{
    unsigned char *puf = malloc(BELEG_STUECK);
    if (!puf) return -1;
    int r = 1;
    for (int j = 0; j < b->nl && r > 0 && !st->abbruch; j++) {
        unsigned long long a = b->lauf[2 * j], ln = b->lauf[2 * j + 1];
        for (unsigned long long weg = 0; weg < ln; ) {
            size_t m = ln - weg < BELEG_STUECK ? (size_t)(ln - weg) : BELEG_STUECK, got = 0;
            if (!s_lies_ab(k->S, b->pfad, (long long)(a + weg), m, puf, &got) || got != m) { r = -1; break; }
            if (!beleg_weiter(st, puf, m)) { r = 0; break; }
            weg += m;
        }
    }
    free(puf);
    if (r > 0 && !st->abbruch) beleg_weiter(st, NULL, 0);           /* Ende: den Rest auswerten */
    return r < 0 ? -1 : 1;
}
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026, PS5 Medic): ein Prüf-Tool nennt die Ordner anderer Tools, die es nur liest (/data/PS5-Cooling-Center,
 * /data/krakenmount) - sie standen unter seiner Kachel und wären mit ihr gelöscht worden. Hat ein Programm ohne Kachel den Ordner als seinen
 * eigenen (Rezept, kern_suche.c REZ: am häufigsten genannt, klar vorn), bekommt eine Kachel ihn über Belege nur, wenn sie dieses Programm ist:
 * dieselbe Kennung oder derselbe Name (Groß/klein, Zeichen und "ps5" vorne zählen nicht; einer im anderen enthalten, mindestens 4 Zeichen). */
static void beleg_schluessel(const char *s, char *o, size_t on)
{
    size_t j = 0;
    for (; s && *s && j + 1 < on; s++) { char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o[j++] = c; }
    o[j] = 0;
    if (!strncmp(o, "ps5", 3) && strlen(o) > 3) memmove(o, o + 3, strlen(o + 3) + 1);
}
/* Codex-Prüfung 524 (Befund 3): derselbe Name nur, wenn gleich oder einer beginnt mit dem anderen und der kürzere hat mindestens 5 Zeichen
 * ("save" ist nicht "savetool") - nicht mehr "irgendwo enthalten" */
static bool beleg_name_gleich(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    if (la < 4 || lb < 4) return false;
    if (!strcmp(a, b)) return true;
    const char *kurz = la < lb ? a : b, *lang = la < lb ? b : a;
    return strlen(kurz) >= 5 && !strncmp(lang, kurz, strlen(kurz));
}
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 11:48, Kraken Mount): liegt im Ordner sein gleichnamiges Programm (/data/krakenmount/kraken-mount.elf),
 * ist es dessen Ordner - auch wenn das Rezept das Programm nicht lesen konnte (Rust-Programme schreiben ihre Wege ohne Trennzeichen
 * hintereinander, das Rezept zählt nur sauber begrenzte). Gibt den Namen des Programms zurück, sonst NULL. Nur lesen, oberste Ebene. */
static const char *beleg_ordner_programm(kern *k, const char *ordner)
{
    char a[160], b[160];
    beleg_schluessel(ordner, a, sizeof a);
    if (strlen(a) < 4) return NULL;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, VERB(A, "/user/data/", ordner), false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    for (int i = 0; l && i < l->n; i++) {
        if (l->e[i].ist_ordner || l->e[i].ist_link || S_GR(k->S, VERB(A, "/user/data/", ordner, "/", l->e[i].name), &l->e[i]) < 256) continue;
        htreffer m = h_mt(A, l->e[i].name, "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|self)$");
        if (!m.ok) continue;
        beleg_schluessel(m.gr[1], b, sizeof b);
        if (beleg_name_gleich(a, b)) return m.gr[1];
    }
    return NULL;
}
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 19:52, ps_play stand unter Sonstiges "Inhalt unklar", PS Play 3.0 unter Spiele): ein Eintrag aus
 * REZ_ALLE ("Name\tKennung\tPfad") - Name und Kennung getrennt; true = das Programm liegt im Ordner selbst (/data/ps_play/appassets/payloads/
 * bckscan.elf nennt /data/ps_play). So ein Programm ist ein Teil des Ordners und kein anderer Besitzer - es zählt nicht. Gilt für jeden Ordner. */
static bool rez_eintrag(kern *k, const char *e, const char *ordner, const char **nm, const char **id)
{
    const char *t1 = strchr(e, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
    *nm = t1 ? a_kopie_n(A, e, (size_t)(t1 - e)) : e;
    *id = t1 ? (t2 ? a_kopie_n(A, t1 + 1, (size_t)(t2 - t1 - 1)) : t1 + 1) : "";
    if (!t2 || !ordner) return false;
    const char *vor = VERB(A, "/user/data/", ordner, "/");
    return txt_beginnt(t2 + 1, vor);
}
static const char *BF_WER;   /* NEU 1.6 (PS5-Test 06.12.2026: gt7p und ps5medic blieben unter Sonstiges, am PC mit denselben Dateien zugeordnet):
                              * welches Programm den Ordner als eigenen hat - fürs Protokoll, damit so ein Fall nachvollziehbar ist */
static const char *bf_wer_text(kern *k, const char *e)
{
    char *t = (char *)a_kopie(A, e);
    for (char *c = t; *c; c++) if (*c == '\t') *c = ' ';
    return t;
}
static const char *BF_NAME, *BF_ID, *BF_PFAD;   /* NEU 1.7: dasselbe getrennt (Name, Kennung, Programmdatei) - für die Zeile "gehört zu ... nicht zu ..." */
static void bf_teile(kern *k, const char *e, const char *nm, const char *id)   /* NEU 1.7: Name, Kennung, Programmdatei des fremden Besitzers merken */
{
    const char *t1 = strchr(e, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
    BF_NAME = a_kopie(A, nm); BF_ID = a_kopie(A, id ? id : ""); BF_PFAD = t2 ? a_kopie(A, t2 + 1) : "";
}
static bool beleg_fremder_ordner(kern *k, const char *ordner, const char *kachel_id)
{
    BF_WER = NULL; BF_NAME = BF_ID = BF_PFAD = NULL;
    if (!REZ_AN || !ordner || strchr(ordner, '/')) return false;   /* nur /data/<Ordner> - homebrew/<...> regelt das Rezept nicht */
    const sliste *al0 = mt_hole(&REZ_ALLE, ordner);
    sliste alle = {0};
    if (al0) sl_add_alle(A, &alle, al0);
    {   const char *eig = beleg_ordner_programm(k, ordner); if (eig) sl_add(A, &alle, VERB(A, eig, "\t")); }
    const sliste *al = &alle;
    if (al->n == 0) return false;                         /* kein Programm hat ihn klar als eigenen */
    char b[160];
    beleg_schluessel(kachel_id ? app_titel(k, kachel_id) : NULL, b, sizeof b);
    /* Codex-Prüfung 524 (Befund 2): fremd, sobald EIN Programm, das ihn als eigenen hat, nicht diese Kachel ist (vorher reichte einer, der passt) */
    for (int i = 0; i < al->n; i++) {                     /* PS5-Test 21.11.2026: auch wenn ihn zwei Programme als eigenen haben (Kraken Mount auf dem Stick und als Kopie) */
        const char *nm0, *id;
        (void)rez_eintrag(k, al->e[i], ordner, &nm0, &id);   /* Codex-Prüfung 527 (2): hier zählt auch ein Programm IM Ordner - es kann ein
                                                              * eigenständiges fremdes Programm sein; ohne diesen Schutz würde der Ordner fest
                                                              * (mit Block-Haken) zugeordnet. Nur die Anzeige-Regeln (Beleg 4, letzter Durchgang)
                                                              * lassen Programme im Ordner selbst aus - dort entsteht nur "erkannt". */
        if (id[0]) { if (!kachel_id || strcmp(id, kachel_id)) { BF_WER = bf_wer_text(k, al->e[i]); bf_teile(k, al->e[i], nm0, id); return true; } continue; }
        char a[160]; size_t ln = strlen(nm0); if (ln >= sizeof a) ln = sizeof a - 1;
        char nm[160]; memcpy(nm, nm0, ln); nm[ln] = 0;
        beleg_schluessel(nm, a, sizeof a);
        if (!beleg_name_gleich(a, b)) { BF_WER = bf_wer_text(k, al->e[i]); bf_teile(k, al->e[i], nm0, id); return true; }   /* ein anderes Programm */
    }
    return false;
}
/* Codex-Prüfung 524 (Befund 1): Indizien (eine Datei im Ordner nennt die Kachel, Name des Programms = Name der Kachel, die Kachel des
 * eigentlichen Besitzers) sind kein Beweis. Solche Ordner kommen nur ANGEZEIGT in den Block - "erkannt", mit eigenem Haken, nie über den
 * Block-Haken, einen Bereich oder "Alles bereinigen" (wie kennung_erkannt). Gemerkt in kachel_bloecke, eingereiht am Ende (be_einreihen). */
static eintrag **BE_F, **BE_H; static bool *BE_HAT; static int BE_N;
static void be_merke(pliste *liste, int d, int ziel) { if (!BE_F || BE_HAT[d]) return; BE_F[BE_N] = liste->e[d]; BE_H[BE_N] = liste->e[ziel]; BE_N++; BE_HAT[d] = true; }
static void be_einreihen(kern *k, pliste *liste)
{
    for (int b = 0; b < BE_N; b++) {
        eintrag *f = BE_F[b], *h = BE_H[b];
        int d = -1, hi = -1;
        for (int e = 0; e < liste->n; e++) { if (liste->e[e] == f) d = e; if (liste->e[e] == h) hi = e; }
        if (d < 0 || hi < 0 || f->ToolKachel || f->Begleit || f->Gesperrt) continue;
        bool kopf = false;   /* hängt etwas an ihm, bleibt er ein eigener Block */
        for (int e = 0; e < liste->n && !kopf; e++) { const eintrag *g = liste->e[e]; if (g != f && (g->ToolKachel == f || g->Begleit == f || (g->SmDatei && g->SmKachel == f))) kopf = true; }
        if (kopf) continue;
        int ziel = -1;   /* der letzte Eintrag im Block von h */
        for (int e = 0; e < liste->n; e++) {
            const eintrag *w = liste->e[e];
            if (w->SmDatei && w->SmKachel) w = w->SmKachel;
            for (int i = 0; i < 8 && w != h && (w->ToolKachel || w->Begleit); i++) w = w->ToolKachel ? w->ToolKachel : w->Begleit;
            if (w == h) ziel = e;
        }
        if (ziel < 0) continue;
        f->Erkannt = true; f->Begleit = h;
        f->Text = VERB(A, "   – ", f->Text ? f->Text : ""); f->TextBasis = VERB(A, "   – ", f->TextBasis ? f->TextBasis : "");
        if (f->Kat != h->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = h->Kat; }
        if (d < ziel) { memmove(&liste->e[d], &liste->e[d + 1], sizeof(liste->e[0]) * (size_t)(ziel - d)); liste->e[ziel] = f; }
        else if (d > ziel + 1) { memmove(&liste->e[ziel + 2], &liste->e[ziel + 1], sizeof(liste->e[0]) * (size_t)(d - ziel - 1)); liste->e[ziel + 1] = f; }
    }
    BE_F = BE_H = NULL; BE_HAT = NULL; BE_N = 0;
}
/* NEU 1.9 (da_Chris86 16.12.2026: "die Zuordnung ist der wichtigste Punkt"; Zuordnungs-Test mit den häufigsten Tools ohne Kachel aus den
 * Rückmeldungen): SPUREN IM ORDNER SELBST. Liegt die Programmdatei eines Tools nicht auf der Konsole (übers Netz geladen, Stick abgezogen,
 * Tool gelöscht), weiß kein Programm etwas über seinen Ordner - der Ordner aber oft schon: seine Protokolle und Einstellungen nennen das
 * Programm, das sie schreibt, in der ersten Zeile ("LPZ Framegen 2.0.0 | fw 13.60", "VI-Patch Payload v1.9.5", "ps5-fg: one payload").
 * Gelesen werden höchstens 8 kleine Textdateien direkt im Ordner (Endung txt/log/conf/cfg/ini/json/toml/kv/md/xml/yaml oder keine, bis
 * 4 MB, je die ersten 2 KB, nur wenn sie wie Text aussehen), darin die ersten 4 Zeilen. Ein Name zählt, wenn danach eine Versionsnummer
 * steht ("Name 1.2", "Name v1.2"), oder ein einzelnes Wort mit Ziffer oder Bindestrich gefolgt von ":" ("ps5-fg:"). Allerweltswörter
 * (Version, Firmware, Error ...) nie. Gibt es mehrere, zählt der, den die meisten Dateien nennen. Ergebnis je Ordner gemerkt (SELBST).
 * Das ist ein Indiz, kein Beweis: Es ordnet nur zu, was sonst "Inhalt unklar" bliebe, und hält eine Kachel ab, die den Ordner bloß kennt. */
static mtab SELBST;
static bool selbst_text(const unsigned char *d, size_t n)
{
    size_t schlecht = 0;
    for (size_t i = 0; i < n; i++) if (d[i] == 0 || (d[i] < 32 && d[i] != '\n' && d[i] != '\r' && d[i] != '\t')) schlecht++;
    return n > 0 && schlecht * 50 <= n;
}
static const char *selbst_kandidat(arena *a, const char *zeile)
{
    while (*zeile && strchr("#=*-> \t[]|", *zeile)) zeile++;
    htreffer m = h_mt(a, zeile, "^([A-Za-z][A-Za-z0-9+._-]{1,40}(?: [A-Za-z][A-Za-z0-9+._-]{1,40}){0,2}) +[vV]?\\d+\\.\\d+");
    const char *n = NULL;
    if (m.ok) n = m.gr[1];
    else { htreffer m2 = h_mt(a, zeile, "^([A-Za-z][A-Za-z0-9+._-]{1,40}):(?: |$)"); if (m2.ok && h_m(m2.gr[1], "[0-9_-]")) n = m2.gr[1]; }
    if (!n) return NULL;
    /* Prüfung 683 (P3-5): "Listening on 0.0.0.0:9090", "Connected to 192.168.1.5" - eine IP-Adresse ist keine Version, ein Verhältniswort
     * an zweiter Stelle macht aus dem Satz keinen Namen */
    if (m.ok && (h_m(zeile, "^[^0-9]*\\d+\\.\\d+\\.\\d+\\.\\d+") || h_m(n, "(?i)^\\S+ (on|to|at|from|of|in|for|by|with|is|was|has)( |$)"))) return NULL;
    n = h_r(a, n, "(?i) (payload|daemon|plugin)$", "");
    if (h_m(n, "(?i)^(version|ver|firmware|fw|build|update|file|line|step|cycle|page|size|port|http|https|error|warning|info|debug|log|note|time|date|sdk|api|kernel|system|libc|python|lua|java)$")) return NULL;
    return strlen(n) >= 2 ? n : NULL;
}
static const char *selbst_name(kern *k, const char *ordner)
{
    if (mt_hat(&SELBST, ordner)) { const char *v = mt_hole(&SELBST, ordner); return v && v[0] ? v : NULL; }
    const char *p = VERB(A, "/user/data/", ordner);
    dliste *dl = NULL;
    VERSUCHE { dl = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
    if (!dl) kern_melde(k, VERB(A, "   ", p, TP(": Inhalt nicht lesbar - keine Selbstauskunft", ": content not readable - no self-description")));   /* Prüfung 683 (P3-8) */
    const char *nm[8]; int zahl[8], nn = 0, gelesen = 0;
    for (int i = 0; dl && i < dl->n && gelesen < 8; i++) {
        const datei *e = &dl->e[i];
        if (e->ist_ordner || e->ist_link || e->name[0] == '.') continue;
        if (name_ist_datei(e->name) && !h_m(e->name, "(?i)\\.(txt|log|conf|cfg|ini|json|toml|kv|md|xml|yaml|yml)$")) continue;
        { long long eg = S_GR(k->S, VERB(A, p, "/", e->name), e); if (eg <= 0 || eg > (4LL << 20)) continue; }
        const unsigned char *d = NULL; size_t len = 0;
        bool ok = false;
        VERSUCHE { ok = s_kopf(k->S, VERB(A, p, "/", e->name), 2048, &d, &len); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
        gelesen++;
        if (!ok) kern_melde(k, VERB(A, "   ", p, "/", e->name, TP(": nicht lesbar - zählt nicht für die Selbstauskunft", ": not readable - does not count for the self-description")));   /* Prüfung 683 (P3-8) */
        if (!ok || !d || !selbst_text(d, len)) continue;
        const char *t = a_kopie_n(A, (const char *)d, len);
        int zeilen = 0;
        for (const char *z = t; *z && zeilen < 4; ) {
            const char *e2 = strchr(z, '\n'); size_t l = e2 ? (size_t)(e2 - z) : strlen(z);
            const char *zz = h_trim(A, a_kopie_n(A, z, l));
            z = e2 ? e2 + 1 : z + l;
            if (!zz[0]) continue;
            zeilen++;
            const char *kd = selbst_kandidat(A, zz);
            if (!kd) continue;
            const char *ks = tool_schluessel(k, kd);
            int j = 0; for (; j < nn; j++) if (!strcmp(tool_schluessel(k, nm[j]), ks)) break;
            if (j < nn) zahl[j]++; else if (nn < 8) { nm[nn] = kd; zahl[nn] = 1; nn++; }
            break;   /* je Datei der erste Name */
        }
    }
    const char *best = NULL; int bz = 0;
    for (int j = 0; j < nn; j++) if (zahl[j] > bz) { bz = zahl[j]; best = nm[j]; }
    mt_setze(A, &SELBST, a_kopie(A, ordner), (void *)(best ? a_kopie(A, best) : ""));
    return best;
}
/* Passt der Name zum Ordner selbst? (gleich, einer beginnt mit dem anderen, oder dasselbe erste Wort ab 3 Zeichen - nicht "ps5") */
static bool selbst_zum_ordner(kern *k, const char *name, const char *ordner)
{
    const char *a = tool_schluessel(k, name), *b = tool_schluessel(k, ordner);
    size_t la = strlen(a), lb = strlen(b);
    if (!la || !lb) return false;
    /* Prüfung 683 (P2-3): nur gleich oder einer beginnt mit dem anderen - "gleiches erstes Wort" war zu locker ("game-saves" / "Game Launcher") */
    return !strcmp(a, b) || (la > lb && lb >= 3 && !strncmp(a, b, lb)) || (lb > la && la >= 4 && !strncmp(a, b, la));
}
/* Passt der Name zum Titel einer Kachel? (wie die Namensregel: gleich, Anfang an einer Grenze, alle Wörter) */
static bool selbst_zur_kachel(kern *k, const char *name, const char *titel)
{
    if (!titel || !titel[0]) return true;   /* nichts zum Vergleichen - kein Einwand */
    const char *t = titel_ohne_version(k, titel);
    /* Prüfung 683 (P2-3): kurze Namen ("mGBA" / Kachel "mGBA Emulator") - so locker wie der Bezug zum Ordner, sonst hält das Veto eine richtige Kachel ab */
    if (selbst_zum_ordner(k, name, t)) return true;
    {   const char *w1[4], *w2[8]; char b1[256], b2[256];
        int n1 = woerter_teilen(name, b1, sizeof b1, w1, 4), n2 = woerter_teilen(t, b2, sizeof b2, w2, 8);
        if (n1 && n2 && strlen(w1[0]) >= 3 && strcmp(w1[0], "ps5") && strcmp(w1[0], "ps4") && !strcmp(w1[0], w2[0])) return true; }   /* gleiches erstes Wort: kein Einwand */
    return name_stufe(tool_schluessel(k, t), t, "", tool_schluessel(k, name), name) > 0
        || name_stufe(tool_schluessel(k, name), name, "", tool_schluessel(k, t), t) > 0 || woerter_im_titel(name, t) || woerter_im_titel(t, name);
}
static void beleg_aus_programmen(kern *k, pliste *liste, int n, int *zu, const char **kid)
{
    /* 1. Kandidaten (höchstens BELEG_KANDIDATEN - EIN Durchgang, damit die Lesegrenze für die ganze Suche gilt; Codex-Prüfung 57) */
    int *kand = a_hole(A, sizeof(int) * BELEG_KANDIDATEN), nk = 0;
    const char **was = a_hole(A, sizeof(char *) * BELEG_KANDIDATEN);
    bool *punkt = a_hole(A, sizeof(bool) * BELEG_KANDIDATEN);
    for (int d = 0; d < n && nk < BELEG_KANDIDATEN; d++) {
        eintrag *f = liste->e[d];
        if (zu[d] >= 0 || (BE_HAT && BE_HAT[d]) || kid[d] || f->Jailbreak || f->SmDatei || f->Teil || f->Kachel || f->Gesperrt || f->RepoName || (f->PfadeBasis.n != 1 && !f->ToolOrdner)) continue;
        if (f->Kat != 5 && f->Kat != 6) continue;
        const char *p = f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], *x = NULL;   /* Codex-Prüfung 85: Rest ohne PKG-Dateien wie der Ordner */
        bool pk = false;
        htreffer md = h_mt(A, p, "^/user/data/(homebrew/)?([^/]+)$");
        htreffer mr = h_mt(A, p, "^/mnt/(?:ext\\d+|usb\\d+)/(\\.[^/]+)$");
        if (md.ok) {
            const char *y = md.gr[2];
            bool rez = REZ_AN; REZ_AN = false;   /* NEU 1.0.10: hier zählt nur die Liste - ein Ordner aus dem Rezept darf trotzdem zu einer Kachel */
            bool liste = !md.gr[1][0] && (tool_bekannt(k, y) || kern_bekannte_app(y, NULL, NULL));
            REZ_AN = rez;
            if (h_m(y, "^[A-Z]{4}\\d{5}") || h_gleich(y, "homebrew") || liste) continue;   /* 1.0.9 (#146): auch bekannte App-Ordner */
            /* NEU 2.0 (Wächter 26.12.2026, NextPort Store PPSA13099: src/np_types.h NP_PKG_DIR "/data/pkg" - die App lädt PKG-Dateien in den
             * GEMEINSAMEN Ordner /data/pkg, den auch PS5SX3 und andere nutzen; im Nachbau stand er danach fest bei NextPort und wäre mit ihrem
             * Block gelöscht worden): gemeinsame Ablagen (rez_gemeinsam: pkg, games, roms, downloads, saves, cache, logs ...) gehören keinem
             * Programm allein - wie beim Rezept zählt das Nennen hier nie. Für jede Kachel gleich; was darin liegt, behandeln die übrigen Regeln
             * (PKG-Dateien z. B. über ihre Kennung). */
            if (rez_gemeinsam(y)) continue;
            x = VERB(A, md.gr[1], y);                   /* hinter "/data/" */
        } else if (mr.ok) { x = mr.gr[1]; pk = true; }
        if (!x || strlen(x) > 1000 || h_m(h_blatt(A, p), "\\.(elf|self|bin|pkg)$")) continue;
        kand[nk] = d; was[nk] = x; punkt[nk] = pk; nk++;
    }
    if (nk == 0) return;
    /* 2. Programmdateien je Kachel - Verknüpfungen nie (beleg_art); was sich nicht lesen lässt, zählt als offen */
    int *offen = a_hole(A, sizeof(int) * (size_t)n);
    memset(offen, 0, sizeof(int) * (size_t)n);
    bliste l = { NULL, 0, 0, mt_neu(true), offen };
    for (int t = 0; t < n; t++) {
        eintrag *g = liste->e[t];
        if (!kid[t] || g->Gesperrt) continue;
        for (int j = 0; j < g->PfadeBasis.n; j++) if (h_m(g->PfadeBasis.e[j], "^(/mnt/ext\\d+)?/user/app/[A-Z]{4}\\d{5}$")) beleg_pfad(k, &l, g->PfadeBasis.e[j], t);
        if (g->Quelle && h_m(g->Quelle, "^/user/data/")) beleg_pfad(k, &l, g->Quelle, t);
        if (g->Quelle && g->Quelle[0]) beleg_abbild(k, &l, g->Quelle, t);   /* NEU 1.3: eboot.bin im exFAT-Abbild (ShadowMount) */
        /* NEU 1.0.10 (13.11.2026): Programm-Ordner ohne Kachel (Kopf, siehe kachel_bloecke) - seine Programmdateien zählen wie die einer Kachel; ein Abbild nicht (zu groß) */
        if (!g->KachelId && !g->Teil && !g->Kachel && g->Kat == 1 && g->PfadeBasis.n == 1 && h_m(g->PfadeBasis.e[0], "^/user/data/")
            && !h_m(g->PfadeBasis.e[0], "(?i)\\.(" ABBILD_ENDUNGEN ")$")) beleg_pfad(k, &l, g->PfadeBasis.e[0], t);
        for (int d = 0; d < n; d++) {
            eintrag *f = liste->e[d];
            if (zu[d] != t || f->Gesperrt) continue;
            for (int j = 0; j < f->PfadeBasis.n; j++) beleg_pfad(k, &l, f->PfadeBasis.e[j], t);
        }
    }
    if (l.n == 0) return;
    /* nur Kacheln mit Programmen bekommen eine Spalte (Codex-Prüfung 57: Speicher) */
    int *spalte = a_hole(A, sizeof(int) * (size_t)n), ns = 0;
    for (int t = 0; t < n; t++) spalte[t] = -1;
    for (int i = 0; i < l.n; i++) if (spalte[l.e[i].kopf] < 0) spalte[l.e[i].kopf] = ns++;
    int *zahl = a_hole(A, sizeof(int) * (size_t)nk * (size_t)ns);
    memset(zahl, 0, sizeof(int) * (size_t)nk * (size_t)ns);
    qsort(l.e, (size_t)l.n, sizeof(bdatei), beleg_gr_vgl);   /* NEU 1.9: kleinste zuerst - an der Grenze bleiben nur die groessten ungelesen */
    /* 3. lesen: jede Datei einmal, ein Durchgang; nicht gelesene Programme zählen als offen */
    bscan st = { k, { NULL, 0 }, { NULL, 0 }, NULL, NULL, NULL, 0, 0, false, 0, false };
    size_t cap = 16; while (cap < (size_t)nk * 2) cap <<= 1;
    st.wege.e = a_hole(A, sizeof(bh_eintrag) * cap); memset(st.wege.e, 0, sizeof(bh_eintrag) * cap); st.wege.cap = cap;
    st.naechster = a_hole(A, sizeof(int) * (size_t)nk);
    bool punkte = false;
    for (int c = 0; c < nk; c++) { st.naechster[c] = -1; if (punkt[c]) punkte = true; }
    if (punkte) { st.punkte.e = a_hole(A, sizeof(bh_eintrag) * cap); memset(st.punkte.e, 0, sizeof(bh_eintrag) * cap); st.punkte.cap = cap; }
    bool *ungelesen = a_hole(A, sizeof(bool) * (size_t)(l.n > 0 ? l.n : 1));   /* NEU 1.8 */
    memset(ungelesen, 0, sizeof(bool) * (size_t)(l.n > 0 ? l.n : 1));
    bool *geprueft = a_hole(A, sizeof(bool) * (size_t)nk);
    for (int c = 0; c < nk; c++) geprueft[c] = bh_rein(punkt[c] ? &st.punkte : &st.wege, was[c], c, st.naechster);
    st.traf = a_hole(A, sizeof(bool) * (size_t)nk);
    st.b = malloc(BELEG_REST + 8 + BELEG_STUECK);
    if (!st.b) return;                                            /* kein Speicher: nichts zuordnen */
    long long summe = 0;
    volatile int fehler_art = 0;
    const double beleg_bis = beleg_jetzt() + BELEG_ZEIT_S;   /* NEU 1.9 */
    st.bis = beleg_bis;
    /* NEU 2.0 (28.12.2026, .43: 9 von 27 s, jedes Mal rund 190 Programmdateien noch einmal ganz gelesen): das Rezept hat die meisten schon ganz gelesen und
     * weiß, welche /data-Ordner jede nennt (PROG_NENNT, auch aus der Merkliste). Nennt eine keinen einzigen gesuchten, fände auch das Lesen hier nichts -
     * dieselbe Regel, die seit 1.8 unten für nicht gelesene Dateien gilt (prog_nennt_nicht). Gesuchte Punkt-Ordner auf USB/M.2 stehen nicht in der
     * Liste, dann wird wie bisher gelesen; ebenso eboot.bin in Abbildern. Bei "homebrew/<Ordner>" zählt der erste Teil */
    const char **erster = a_hole(A, sizeof(char *) * (size_t)nk);
    for (int c = 0; c < nk; c++) { const char *s = strchr(was[c], '/'); erster[c] = s ? a_kopie_n(A, was[c], (size_t)(s - was[c])) : was[c]; }
    k->MESS_BELEG_GELESEN = k->MESS_BELEG_BEKANNT = 0;
    volatile int ueber_grenze = 0;   /* NEU 1.9 (Prüfung 693 P3-1): wegen 4 GB bzw. Lesezeit nicht gelesen - steht im Protokoll */
    VERSUCHE {
        for (int i = 0; i < l.n; i++) {
            bool lesen = punkte || l.e[i].lauf;
            for (int c = 0; c < nk && !lesen; c++) if (geprueft[c] && !prog_nennt_nicht(l.e[i].pfad, erster[c])) lesen = true;
            if (!lesen) { k->MESS_BELEG_BEKANNT++; continue; }
            if (!l.e[i].zu_gross && (summe + l.e[i].gr > BELEG_GESAMT_MAX || st.zeit_um || beleg_jetzt() > beleg_bis)) { ueber_grenze++; offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }
            if (l.e[i].zu_gross) { offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }
            summe += l.e[i].gr; k->MESS_BELEG_GELESEN++;
            st.rn = 0; st.schon = 0; st.abbruch = false;
            memset(st.traf, 0, sizeof(bool) * (size_t)nk);
            int r = l.e[i].lauf ? beleg_abbild_lesen(k, &l.e[i], &st) : s_stuecke(k->S, l.e[i].pfad, BELEG_STUECK, beleg_weiter, &st);
            if (st.abbruch) wirf(AUSN_ABBRUCH, "");
            if (st.zeit_um) { ueber_grenze++; offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }   /* mitten in der Datei: nicht gelesen */
            if (r < 0) { offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }
            for (int c = 0; c < nk; c++) if (st.traf[c]) zahl[c * ns + spalte[l.e[i].kopf]]++;
        }
    } FANGE { fehler_art = ausn_art == AUSN_ABBRUCH ? 1 : 2; } ENDE_VERSUCHE;
    free(st.b);
    if (fehler_art == 1) wirf(AUSN_ABBRUCH, "");
    if (fehler_art == 2) return;                                   /* etwas ging schief: nichts zuordnen */
    if (ueber_grenze) kern_melde(k, a_fmt(A, TP("Programme der Kacheln lesen: nach %d s bzw. %d GB aufgehört – %d Programmdateien nicht gelesen, aus ihnen wird nichts zugeordnet.",
                                                 "Reading the tiles' programs: stopped after %d s or %d GB – %d program files not read, nothing is assigned from them."), BELEG_ZEIT_S, (int)(BELEG_GESAMT_MAX >> 30), (int)ueber_grenze));
    /* 4. die Kachel mit den meisten Belegen - nur wenn sie sicher vorne liegt: keine andere Kachel käme mit ihren nicht gelesenen
     *    Programmen auch nur auf Gleichstand */
    /* NEU 1.8 (Blindtest 12.12.2026: mit 20 Apps mehr fielen hydroid und ps5-opengl.log aus ihren Blöcken - Tekken mit 225 MB wurde hier
     * nicht gelesen, und schon EINE nicht gelesene Datei machte jede Zuordnung unsicher; je mehr Apps, desto weniger wurde zugeordnet):
     * eine hier nicht gelesene Programmdatei zählt für einen Ordner nicht als offen, wenn das Rezept sie ganz gelesen hat (bis 512 MB je
     * Datei) und sie diesen Ordner nicht nennt (prog_nennt_nicht). Nennt sie ihn, oder weiß das Rezept nichts über sie, bleibt sie offen. */
    int *offen_c = a_hole(A, sizeof(int) * (size_t)n);
    for (int c = 0; c < nk; c++) {
        int beste = -1, max = 0;
        for (int t = 0; t < n; t++) if (spalte[t] >= 0 && zahl[c * ns + spalte[t]] > max) { max = zahl[c * ns + spalte[t]]; beste = t; }
        if (beste < 0 || !geprueft[c]) continue;
        memcpy(offen_c, offen, sizeof(int) * (size_t)n);
        if (!punkt[c]) for (int i = 0; i < l.n; i++) if (ungelesen[i] && !l.e[i].lauf && prog_nennt_nicht(l.e[i].pfad, was[c])) offen_c[l.e[i].kopf]--;
        bool sicher = true;
        for (int t = 0; t < n && sicher; t++) if (t != beste && (spalte[t] >= 0 ? zahl[c * ns + spalte[t]] : 0) + offen_c[t] >= max) sicher = false;
        if (!punkt[c] && beleg_fremder_ordner(k, was[c], kid[beste])) {   /* NEU 1.3: Ordner eines anderen Programms (siehe beleg_fremder_ordner) */
            const char *bn = BF_NAME, *bi = BF_ID, *bp = BF_PFAD;   /* Prüfung 639 (P3-1): vor der Schleife unten sichern - sie ruft beleg_fremder_ordner erneut */
            const sliste *al = mt_hole(&REZ_ALLE, was[c]); const char *wer = al && al->n ? h_r(A, al->e[0], "\t.*$", "") : NULL;
            if (!wer) wer = beleg_ordner_programm(k, was[c]);
            /* PS5-Test 21.11.2026 11:49: nennt die Kachel DIESES Programms den Ordner auch (PS5 Cooling & System Center - Pro, ihre ELF auf dem
             * Stick), gehört er zu ihr - auch wenn eine andere Kachel ihn öfter nennt (PS5 Medic mit zwei Programmdateien). Nur wenn es genau eine ist. */
            int eigen = -1, ne = 0;
            for (int t = 0; t < n; t++) if (t != beste && spalte[t] >= 0 && zahl[c * ns + spalte[t]] > 0 && !beleg_fremder_ordner(k, was[c], kid[t])) { eigen = t; ne++; }
            /* NEU 1.7 (#1165: "/data/rpcs3-ps5 gehört laut seiner Programmdatei zu PS5SX3 - nicht zu PS5SX3"): genannt wird das Programm, das
             * den Ordner wirklich als fremd ausweist (BF_*, vorher der erste Eintrag des Rezepts), mit Kennung bzw. Programmdatei, und die
             * Kachel mit ihrer Kennung - so sind zwei Programme mit gleichem Namen unterscheidbar. Nur Protokoll: Englisch bzw. Deutsch (TP). */
            const char *wt = bn ? (bi && bi[0] ? VERB(A, bn, " (", bi, ")") : bp && bp[0] ? VERB(A, bn, " (", bp, ")") : bn)
                                : (wer ? wer : "?");
            kern_melde(k, VERB(A, "   /data/", was[c], TP(" gehört laut seiner Programmdatei zu ", " belongs to "), wt,
                               TP(" - nicht zu ", " according to its program file – not to "), app_titel(k, kid[beste]), " (", kid[beste], ")",
                               ne == 1 ? VERB(A, TP(", sondern zu ", ", but to "), app_titel(k, kid[eigen]), " (", kid[eigen], ")") : ""));
            if (ne == 1) be_merke(liste, kand[c], eigen);   /* Codex-Prüfung 524: nur "erkannt" (Indiz) */
            continue;
        }
        /* NEU 1.9 (Zuordnungs-Test 16.12.2026: /data/vi-patch kam ohne die Programmdatei von VI-Patch zu Launcher5, weil Launcher5 den
         * Ordner kennt): nennt der Ordner in seinen eigenen Dateien ein anderes Programm als diese Kachel, und passt der Name zum Ordner,
         * ist das Nennen in der Kachel nur Kennen - keine Zuordnung (nicht raten) */
        if (sicher && !punkt[c]) {
            const char *sn = selbst_name(k, was[c]);
            if (sn && selbst_zum_ordner(k, sn, was[c]) && !selbst_zur_kachel(k, sn, app_titel(k, kid[beste]))) {
                kern_melde(k, VERB(A, "   /data/", was[c], TP(" nennt sich in seinen eigenen Dateien \"", " names itself \""), sn,
                                   TP("\" - nicht zu ", "\" in its own files - not to "), app_titel(k, kid[beste]), " (", kid[beste], ")"));
                continue;
            }
        }
        if (sicher) zu[kand[c]] = beste;
    }
}
/* NEU 1.1 (da_Chris86 16.11.2026 17:22-17:29: "PS5 Cleanup muss unabhängig von jeder App und jedem Spiel das richtig zuordnen können"):
 * Spuren IN den Programmen. Ein Programm, das eine Kachel anlegt, trägt ihre Kennung in sich (PS5-Test: der heruntergeladene WebKit
 * Autoloader Installer trägt WKAL00001, das Programm des ps-patch-system in /data/user/patch_backup trägt ILNY26228, die Kachel "Patch
 * Manager"); ein Programm, das Daten anlegt, nennt den Ordner (/data/user/patch_backup/...). Gelesen werden nur Programmdateien (.elf,
 * .self, .bin, bis 16 MB, höchstens 8 je Ordner, 4 Ebenen tief, keine Verknüpfungen; mehr davon, ein Lesefehler oder über 64 Kennungen: die
 * Spur zählt nicht - Codex-Prüfung 343). Es zählt nur eine Kennung, zu der es genau eine
 * Kachel einer App (Bereich Apps oder Jailbreak, kein Spiel) gibt - nennt ein Programm zwei solche Kacheln, gilt keine. Nie geraten. */
#define SPUR_DATEI_MAX (16u << 20)
typedef struct { sliste ids, daten; int dateien, liste; bool fehler, voll; } spur;   /* fehler: etwas nicht ganz gelesen; voll: eine Grenze erreicht (Codex-Prüfung 343) */
static bool spur_an(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
/* ab: davor liegt der Rest des letzten Stücks; ende: dahinter kommt nichts mehr. Codex-Prüfung 343 (1): eine Kennung, die genau am Ende
 * eines Stücks steht, zählt erst im nächsten (dort ist das Zeichen danach bekannt) - oder am Ende der Datei */
/* NEU 1.4 (Codex-Prüfung 582-584): ein Ordnername aus /data/<Ordner>/... zählt nur, wenn der ganze Weg (bis SPUR_WEG Zeichen, Ende an einem
 * Steuerzeichen oder Anführungszeichen) aufgelöst in diesem Ordner bleibt: "/data/X/../Fremd" nennt X nicht, "/data/X/./bin" und
 * "/data/X/bin/../bin" schon. Ein längerer Weg zählt nicht; einer, der am Stückende abreißt, erst im nächsten Stück (dort steht er ganz,
 * SPUR_REST ist länger) */
#define SPUR_WEG 1024
static bool spur_weg_bleibt(const unsigned char *d, size_t n, size_t e, bool ende, bool *spaeter)
{
    size_t w = e;
    *spaeter = false;
    while (w < n && w - e < SPUR_WEG && d[w] >= ' ' && d[w] != 0x7f && d[w] != '"' && d[w] != '\'' && d[w] != '`') w++;
    if (w - e >= SPUR_WEG) return false;
    if (w >= n && !ende) { *spaeter = true; return false; }
    int tief = 1;
    for (size_t s = e + 1, p = e + 1; p <= w; p++) {
        if (p < w && d[p] != '/') continue;
        size_t l = p - s;
        if (l == 2 && d[s] == '.' && d[s + 1] == '.') { if (--tief < 1) return false; }
        else if (l > 0 && !(l == 1 && d[s] == '.')) tief++;
        s = p + 1;
    }
    return true;
}
static void spur_text(kern *k, const unsigned char *d, size_t n, spur *sp, size_t ab, bool ende)
{
    for (size_t i = ab; i + 9 <= n; i++) {
        if (i > 0 && spur_an(d[i - 1])) continue;
        bool ok = true;
        for (int j = 0; j < 9 && ok; j++) ok = j < 4 ? (d[i + j] >= 'A' && d[i + j] <= 'Z') : (d[i + j] >= '0' && d[i + j] <= '9');
        if (!ok || (i + 9 < n && spur_an(d[i + 9])) || (i + 9 == n && !ende)) continue;
        const char *id = a_kopie_n(A, (const char *)d + i, 9);
        if (h_hat(&sp->ids, id)) continue;
        if (sp->ids.n >= 64) { sp->voll = true; break; }   /* Codex-Prüfung 343 (3): zu viele Kennungen - keine zählt */
        sl_add(A, &sp->ids, id);
    }
    static const char D[] = "/data/";
    for (size_t i = ab; i + sizeof D < n; i++) {
        if (memcmp(d + i, D, sizeof D - 1) != 0 || (i > 0 && (spur_an(d[i - 1]) || d[i - 1] == '/'))) continue;
        size_t a = i + sizeof D - 1, e = a;
        while (e < n && e - a < 64 && (spur_an(d[e]) || d[e] == '_' || d[e] == '-' || d[e] == '.')) e++;
        if (e == a || e >= n || d[e] != '/' || d[a] == '.') continue;
        bool spaeter;
        if (!spur_weg_bleibt(d, n, e, ende, &spaeter)) continue;   /* Codex-Prüfung 582-584 */
        const char *x = a_kopie_n(A, (const char *)d + a, e - a);
        if (h_hat(&sp->daten, x)) continue;
        if (sp->daten.n >= 16) { sp->voll = true; break; }
        sl_add(A, &sp->daten, x);
    }
}
#define SPUR_REST 1200   /* 1.4: länger als ein ganzer Weg (SPUR_WEG + /data/<Ordner>) - vorher 96 */
typedef struct { kern *k; spur *sp; unsigned char *b; size_t rn; unsigned long long gelesen; bool abbruch; } spur_lesen;
static bool spur_weiter(void *c, const unsigned char *d, size_t n)
{
    spur_lesen *st = c;
    if (st->k->abbruch) { st->abbruch = true; return false; }
    if (!d) return true;   /* das Ende prüft spur_ordner (spur_text mit ende) */
    for (size_t o = 0; o < n; o += BELEG_STUECK) {
        size_t m = n - o < BELEG_STUECK ? n - o : BELEG_STUECK;
        memcpy(st->b + st->rn, d + o, m);
        size_t len = st->rn + m;
        spur_text(st->k, st->b, len, st->sp, st->rn ? 1 : 0, false);
        st->gelesen += m;
        st->rn = len < SPUR_REST ? len : SPUR_REST;
        memmove(st->b, st->b + len - st->rn, st->rn);
    }
    return true;
}
static void spur_ordner(kern *k, const char *o, int tiefe, spur *sp)
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l) { sp->fehler = true; return; }   /* Codex-Prüfung 343 (4): nicht ganz gelesen - die Spur zählt nicht */
    for (int i = 0; i < l->n; i++) {
        const datei *x = &l->e[i];
        if (++sp->liste > 5000) { sp->voll = true; return; }   /* viele Daten-Dateien (z. B. Patch-Listen) sind normal - gelesen werden nur Programme */
        if (x->ist_link || !strcmp(x->name, ".") || !strcmp(x->name, "..")) continue;
        const char *p = VERB(A, o, "/", x->name);
        if (x->ist_ordner) { if (tiefe < 4) spur_ordner(k, p, tiefe + 1, sp); else sp->voll = true; continue; }
        if (!h_m(x->name, "\\.(elf|self|bin)$")) continue;
        if (sp->dateien >= 8 || S_GR(k->S, p, x) > (long long)SPUR_DATEI_MAX) { sp->voll = true; continue; }   /* ein Programm nicht gelesen: unvollständig */
        if (S_GR(k->S, p, x) < 0) { sp->fehler = true; continue; }   /* NEU 2.1: Größe nicht feststellbar - nicht ganz gelesen */
        if (S_GR(k->S, p, x) == 0) continue;
        sp->dateien++;
        /* stückweise (wie die Belege): nie die ganze Datei im Speicher; die letzten SPUR_REST Bytes eines Stücks kommen vor das nächste */
        spur_lesen st = { k, sp, malloc(BELEG_STUECK + SPUR_REST), 0, 0, false };
        if (!st.b) { sp->fehler = true; continue; }
        volatile int r = -1;
        VERSUCHE { r = s_stuecke(k->S, p, BELEG_STUECK, spur_weiter, &st); }
        FANGE { free(st.b); st.b = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
        if (st.abbruch) { free(st.b); wirf(AUSN_ABBRUCH, ""); }
        /* Codex-Prüfung 343 (4): nicht ganz gelesen - die Spur zählt nicht (auch nicht, was schon gefunden war) */
        if (r != 1 || st.gelesen != (unsigned long long)S_GR(k->S, p, x)) sp->fehler = true;
        else if (st.rn) spur_text(k, st.b, st.rn, sp, st.gelesen > st.rn ? 1 : 0, true);   /* das Ende der Datei */
        free(st.b);
    }
}
