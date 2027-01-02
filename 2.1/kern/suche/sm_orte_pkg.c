/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: ShadowMount-Orte, Spieldateien, PKG-Felder, ELF-Katalog.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* ---------------------------------------------------------------
 * ShadowMount-Hilfen der Suche
 * --------------------------------------------------------------- */
typedef struct { sliste Links; const char *Name; bool Gesperrt; bool Mehrfach; bool Vermutet; bool Jb; const char *JbName; } qinfo;   /* Jb NEU 29.10.2026 (Codex-Prüfung 37): eine Kachel eines Jailbreak-Einstiegs zeigt hierher */   /* Vermutet NEU 27.10.2026: nur vermutete Spieldatei einer Kachel (Codex-Prüfung 11) */   /* Mehrfach NEU 1.1: mehrere Kacheln zeigen auf dieselbe Spieldatei */

static const char *sm_quelle(kern *k, const char *id)
{
    const char *lnk[2] = { "mount_img.lnk", "mount.lnk" };
    for (int i = 0; i < 2; i++) {
        sliste z = r_split(A, s_text(k->S, VERB(A, "/user/app/", id, "/", lnk[i])), "\r?\n");
        for (int j = 0; j < z.n; j++) {
            const char *s = h_trim(A, z.e[j]);
            if (s[0] == 0 || h_like(s, "/mnt/shadowmnt*")) continue;
            if (h_like(s, "/data/*")) s = VERB(A, "/user", s);
            /* NEU 1.1 (Codex-Prüfung 26.10.2026): Schreibweise vereinheitlichen ("//", "/./"), damit zwei Kacheln auf
             * dieselbe Datei als Mehrfach-Zuordnung erkannt werden: Ungewöhnliche Schreibweise ("//", "/./", "..") ->
             * Ort unbekannt, die Spieldatei wird gar nicht angeboten (nur die Kachel, bei unklarer M.2 gesperrt). */
            if (k->SCHUTZ.aktiv && h_m(s, "//|(^|/)\\.\\.?(/|$)")) return VERB(A, "?", s);   /* Ort unbekannt: keine Spieldatei anbieten */
            return s;
        }
    }
    return "";
}
static const char *quelle_ort(kern *k, const char *q)
{
    if (h_steuerzeichen(q)) return "";
    const char *m = h_escape(A, M2);
    if (h_m(q, VERB(A, "^", m, "/(user|system_data|lost\\+found)(/|$)"))) return "";
    if (h_m(q, VERB(A, "^", m, "/[^/]+"))) return "M.2";
    /* NEU 1.0.6 (da_Chris86 28.10.2026): USB wie M.2 - auch Spieldateien auf USB-Speicher und USB-Stick */
    const char *u = h_escape(A, USB_ERW);
    if (h_m(q, VERB(A, "^", u, "/(user|system_data|lost\\+found)(/|$)"))) return "";
    if (h_m(q, VERB(A, "^", u, "/[^/]+"))) return "USB";
    if (h_m(q, "^/mnt/usb\\d+/[^/]+")) return "USB-Stick";
    if (h_m(q, "^/user/data/[^/]+")) return "intern";
    return "";
}
/* NEU 1.1/1.0.6 (27.10.2026, Fehler auf da_Chris86s PS5): Die Kachel merkt sich den Ort der Spieldatei beim Eintragen
 * (mount_img.lnk). Wird die Datei danach verschoben (z. B. von /mnt/ext1/homebrew nach /data/homebrew), stimmt der
 * gemerkte Ort nicht mehr - das Spiel ist aber da, und ShadowMountPlus findet es beim nächsten Durchsuchen wieder.
 * Darum vor "tote Kachel" an allen Orten nachsehen, die ShadowMountPlus durchsucht (Standardliste aus
 * ShadowMountPlus include/sm_paths.h, dazu scanpath= aus /data/shadowmount/config.ini, Suchtiefe 1).
 * Ein Fund ist NUR EIN HINWEIS (Codex-Prüfung 11): gleicher Name oder gleiche Kennung beweist nicht dasselbe Spiel
 * (andere Version, fremde Datei). Darum wird nie zugeordnet - Kachel und vermutete Datei werden sichtbar gesperrt,
 * bis ShadowMount die Kachel neu eingetragen hat. Rückgabe: gleicher Dateiname; *idtreffer: nur gleiche Kennung. */
static const char *const SM_ORTE[] = {
    "/user/data/homebrew", "/user/data/homebrew/backports", "/user/data/etaHEN/games",
    USB_ERW "/homebrew", USB_ERW "/etaHEN/games", M2 "/homebrew", M2 "/etaHEN/games",
    "/mnt/usb0/homebrew", "/mnt/usb1/homebrew", "/mnt/usb2/homebrew", "/mnt/usb3/homebrew", "/mnt/usb4/homebrew", "/mnt/usb5/homebrew", "/mnt/usb6/homebrew", "/mnt/usb7/homebrew",
    "/mnt/usb0/etaHEN/games", "/mnt/usb1/etaHEN/games", "/mnt/usb2/etaHEN/games", "/mnt/usb3/etaHEN/games",
    "/mnt/usb4/etaHEN/games", "/mnt/usb5/etaHEN/games", "/mnt/usb6/etaHEN/games", "/mnt/usb7/etaHEN/games",
    "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", USB_ERW, M2, NULL };
/* NEU 1.0.10 (wie ShadowMountPlus 1.7beta12 "Keep inaccessible scan roots from stopping the payload"): ein gesperrter Suchort bricht die
 * Suche nicht mehr ab - er wird übersprungen und in *gesperrt gemerkt; der Aufrufer sagt dann nicht "tote Kachel" (dort konnte nicht
 * nachgesehen werden). Bis 1.0.9 brach ein gesperrter Ordner die ganze Suche ab. */
/* NEU 1.6 (Prüfung 626): alle Suchordner von ShadowMount+ - die festen (SM_ORTE) und die eigenen aus der config.ini (bis 1.6 nur in sm_neue_orte) */
static sliste sm_orte_alle(kern *k)
{
    sliste orte = {0};
    for (int j = 0; SM_ORTE[j]; j++) sl_add(A, &orte, SM_ORTE[j]);
    sliste z = r_split(A, s_text(k->S, SM_ORDNER "/config.ini"), "\r?\n");
    /* NEU 1.0.9 (08.11.2026, ShadowMountPlus 1.7 src/sm_config_file.c): Einstellungen im Format 2 ("[config] version = 2") haben Abschnitte -
     * eigene Suchorte stehen dort als "path = ..." unter [scan], der Wert auch in Anführungszeichen (darin \\ und \"). Abschnitt und
     * Schlüssel ohne Rücksicht auf Groß- und Kleinschreibung wie dort. Das alte "scanpath=" gilt weiter. */
    const char *abschnitt = "";
    for (int j = 0; j < z.n; j++) {
        htreffer ab = h_mt(A, z.e[j], "^\\s*\\[\\s*([^\\]]*?)\\s*\\]\\s*([#;].*)?$");
        if (ab.ok) { abschnitt = ab.gr[1]; continue; }
        const char *o = NULL;
        htreffer t = h_mt(A, z.e[j], "^\\s*(?i:scanpath)\\s*=\\s*(/[^#;]*?)\\s*([#;].*)?$");   /* Kommentar nach # oder ; wie ShadowMountPlus */
        if (t.ok) o = t.gr[1];
        else if (txt_gleich_ci(abschnitt, "scan")) {
            htreffer q = h_mt(A, z.e[j], "^\\s*(?i:path)\\s*=\\s*\"((?:[^\"\\\\]|\\\\[\\\\\"])*)\"\\s*([#;].*)?$");
            if (q.ok) o = h_r(A, q.gr[1], "\\\\([\\\\\"])", "$1");
            else { htreffer u = h_mt(A, z.e[j], "^\\s*(?i:path)\\s*=\\s*([^#;\"]*?)\\s*([#;].*)?$"); if (u.ok) o = u.gr[1]; }
        }
        if (!o || o[0] != '/') continue;
        if (h_like(o, "/data/*")) o = VERB(A, "/user", o);
        while (strlen(o) > 1 && o[strlen(o) - 1] == '/') o = a_kopie_n(A, o, strlen(o) - 1);
        if (!h_m(o, "//|(^|/)\\.\\.?(/|$)") && !h_hat(&orte, o)) sl_add(A, &orte, o);
    }
    return orte;
}
/* NEU 1.7: für die Löschschicht - ein leerer Oberordner auf M.2/USB geht nur mit, wenn er kein Suchordner von ShadowMount ist */
sliste kern_sm_suchorte(kern *k) { return sm_orte_alle(k); }
static int sm_neue_orte(kern *k, const char *q, const char *id, sliste *treffer, sliste *gesperrt)
{
    *treffer = (sliste){0};
    *gesperrt = (sliste){0};
    int i = txt_letzter(q, '/');
    if (i < 0) return 0;
    const char *name = q + i + 1;
    if (name[0] == 0) return 0;
    sliste orte = sm_orte_alle(k);
    /* ALLE Treffer (Codex-Prüfung 14): zuerst gleicher Name, dann gleiche Kennung - jeder wird gesperrt.
     * NEU 1.0.6 (Codex-Prüfung 30): ein nicht lesbarer USB-Stick bricht die Suche nicht ab - dort wird dann nichts gefunden. */
    for (int j = 0; j < orte.n; j++) {
        const char *kand = VERB(A, orte.e[j], "/", name);
        if (strcmp(kand, q) == 0 || sl_enthaelt(treffer, kand)) continue;
        volatile bool da = false;
        VERSUCHE { da = s_existiert(k->S, kand); }   /* 1.0.10: an jedem Suchort, nicht nur USB (Codex-Prüfung 30) */
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; if (!h_hat(gesperrt, orte.e[j])) sl_add(A, gesperrt, orte.e[j]); } ENDE_VERSUCHE;
        if (da) sl_add(A, treffer, kand);
    }
    for (int j = 0; j < orte.n; j++) {
        sliste n = {0};
        if (h_like(orte.e[j], "/mnt/usb*")) {
            VERSUCHE { n = s_namen(k->S, orte.e[j], false); }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); n = (sliste){0}; } ENDE_VERSUCHE;
        }
        else n = s_namen(k->S, orte.e[j], false);
        for (int m = 0; m < n.n; m++) if (h_like(n.e[m], VERB(A, "*", id, "*"))) {
            const char *kand = VERB(A, orte.e[j], "/", n.e[m]);
            if (strcmp(kand, q) != 0 && !sl_enthaelt(treffer, kand)) sl_add(A, treffer, kand);
        }
    }
    return treffer->n;
}
static bool ist_zwischendatei(const char *name) { return h_m(name, "\\.gc-compress\\.tmp"); }
static bool wird_komprimiert(kern *k, const char *q, const char *id)
{
    int i = txt_letzter(q, '/');
    if (i < 0) wirf(AUSN_FEHLER, "Die Länge darf nicht kleiner als 0 sein.");
    const char *eltern = a_kopie_n(A, q, (size_t)i);        /* q.Substring(0, LastIndexOf('/')) */
    const char *name = q + i + 1;
    const char *basis = h_r(A, name, "\\.[^.]+$", "");
    if (!mt_hat(&k->ORDNER_CACHE, eltern)) { sliste *n = a_hole(A, sizeof *n); *n = s_namen(k->S, eltern, true); mt_setze(A, &k->ORDNER_CACHE, eltern, n); }
    sliste *l = mt_hole(&k->ORDNER_CACHE, eltern);
    for (int j = 0; j < l->n; j++) {
        const char *n = l->e[j];
        if (!ist_zwischendatei(n)) continue;
        const char *ohne = n; while (*ohne == '.') ohne++;     /* TrimStart('.') */
        if (h_like(n, VERB(A, "*", id, "*")) || txt_beginnt(ohne, basis)) return true;
    }
    return false;
}

/* Listet einen Ordner auf. Unterordner mit ShadowMount-Spielen werden
 * aufgeklappt; in Verknüpfungen (Symlinks) wird nie hineingeschaut. */
/* NEU 1.0.6 (PS5-Test 28.10.2026, da_Chris86: "Thema Benutzerfreundlichkeit"): Spiel-Abbild, dessen Spielnummer zu einer Kachel
 * gehört, die eine ANDERE Datei nutzt -> "zweite Spieldatei" statt "ohne Kachel". NULL = keine solche Kachel. */
static const char *zweite_spieldatei(kern *k, const char *p, const char *name)
{
    htreffer t = h_mt(A, name, "([A-Z]{4}\\d{5})");
    if (!t.ok) return NULL;
    for (int j = 0; j < k->SpielQuellen.n; j++) {
        const char *q = k->SpielQuellen.e[j];
        if (!strcmp(q, p)) continue;
        int i = txt_letzter(q, '/');
        if (!strstr(q + i + 1, t.gr[1])) continue;
        qinfo *qi = mt_hole(&k->QuelleInfo, q);
        const char *wo;
        switch (kern_pfad_ort(q)) {
            case ORT_M2: wo = "M.2"; break;
            case ORT_ERW: wo = T("erweiterten Speicher", "extended storage"); break;   /* Codex-Prüfung 48 */
            case ORT_USB_LAUFWERK: wo = (T("USB-Laufwerk", "USB drive")); break;
            default: wo = T("intern", "internal"); break;
        }
        (void)qi;   /* 28.10.2026 (da_Chris86: Texte zu lang): kurz, ohne Namen - die Spielnummer steht im Dateinamen */
        return VERB(A, T("  [2. Kopie – Kachel nutzt ", "  [2nd copy – tile uses "), wo, "]");
    }
    return NULL;
}
/* NEU 1.0.6: alles unter p einsammeln, was nicht zu PS5 Cleanup gehört (frei), und die Teile von PS5 Cleanup (eig).
 * Ordner, die PS5 Cleanup enthalten, werden weiter durchsucht und nie als Ganzes in "frei" aufgenommen. */
/* Codex-Prüfung 93: frei_d bekommt zu jedem freien Pfad seinen Eintrag aus der Ordnerliste (Ordner? Größe? - für die PKG-Dateien) */
static void sammle_ohne_schutz(kern *k, const char *p, sliste *frei, pliste *frei_d, sliste *eig)
{
    sl_add(A, &k->AUFGEKLAPPT, p);
    dliste *l = s_liste(k->S, p, true);
    for (int i = 0; l && i < l->n; i++) {
        const char *q = VERB(A, p, "/", l->e[i].name);
        if (!l->e[i].ist_link && l->e[i].ist_ordner && kern_selbstschutz_enthaelt(k, q)) sammle_ohne_schutz(k, q, frei, frei_d, eig);
        else if (!kern_selbstschutz_anbieten(k, q)) sl_add(A, eig, q);
        else { sl_add(A, frei, q); pl_add(A, frei_d, &l->e[i]); }
    }
}
/* NEU 1.0.6: entpacktes Spiel? (nur lesen; ein Lesefehler zählt als "nein" - dann bleibt der Ordner, wo er war) */
static bool spiel_ordner(kern *k, const char *p)
{
    volatile bool ja = false;
    VERSUCHE { ja = s_existiert(k->S, VERB(A, p, "/sce_sys/param.json")) || s_existiert(k->S, VERB(A, p, "/sce_sys/param.sfo")); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = false; } ENDE_VERSUCHE;
    return ja;
}
/* NEU 1.0.6 (PS5-Test da_Chris86 30.10.2026 08:10: "es ist ein Spiel, daher hat es da unter 6 nichts zu suchen"): liegt in einem
 * Ordner direkt ein Spiel (Spiel-Abbild, ISO mit Spielnummer oder entpacktes Spiel) ohne Kachel, wird der Ordner aufgeklappt wie
 * bei ShadowMount-Spielen - das Spiel steht dann unter "Spiele", der Rest des Ordners einzeln an seinem Platz.
 * Beispiel: USB-Stick /mnt/usb0/homebrew/PPSA03530.exfat. Nur lesen; ein Lesefehler zählt als "nein" (Ordner bleibt ein Eintrag). */
/* NEU 1.6 (PS5-Test da_Chris86 07.12.2026: "warum liegt T unter Sonstiges, wenn doch die Spiele eindeutig zugewiesen werden können"):
 * auf der M.2 lagen seine Spiele direkt in T und wurden erkannt, auf dem USB-Stick eine Ebene tiefer (T/homebrew: GTA San Andreas als
 * Ordner, GTA III .ffpkg, Vice City .exfat, Red Dead Redemption .ffpfs) - gesucht wurde nur eine Ebene tief, die vier Spiele (47,5 GB)
 * standen unerkannt in "T (ohne PKG-Dateien)" unter Sonstiges. Jetzt bis zu ENTH_TIEFE Ebenen (mit Grenze für die Anzahl gelesener
 * Einträge): enthält ein Ordner irgendwo darunter ein Spiel, wird er aufgeklappt, eine Ebene nach der anderen, bis das Spiel für sich steht -
 * egal, wie tief jemand seine Spiele ablegt. Nur lesen; ein Lesefehler zählt wie bisher als "nein". */
#define ENTH_TIEFE 4
#define ENTH_BUDGET 5000
static bool enthaelt_spiel_ab(kern *k, const char *p, int tiefe, int *budget)
{
    volatile bool ja = false;
    VERSUCHE {
        dliste *u = s_liste(k->S, p, false);
        if (u) *budget -= u->n;
        for (int i = 0; u && i < u->n && !ja; i++) {
            const datei *d = &u->e[i];
            if (d->ist_link || ist_zwischendatei(d->name)) continue;
            if (!d->ist_ordner && (h_m(d->name, "(?i)\\.(" ABBILD_ENDUNGEN ")$")
                                   || (h_m(d->name, "(?i)\\.iso$") && h_m(d->name, "(?i)(^|[^a-z])[a-z]{4}[-_]?\\d{5}")))) ja = true;
            else if (d->ist_ordner && h_m(d->name, "(^|[^A-Z0-9])[A-Z]{4}\\d{5}([^0-9]|$)") && spiel_ordner(k, VERB(A, p, "/", d->name))) ja = true;
        }
        for (int i = 0; u && i < u->n && !ja && tiefe > 1 && *budget > 0; i++) {
            const datei *d = &u->e[i];
            if (!d->ist_ordner || d->ist_link || ist_zwischendatei(d->name) || h_m(d->name, "(?i)^(sce_sys|sce_module|prosperostore|backports)$")) continue;
            if (enthaelt_spiel_ab(k, VERB(A, p, "/", d->name), tiefe - 1, budget)) ja = true;
        }
    }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = false; } ENDE_VERSUCHE;
    return ja;
}
/* Codex 622 (P1), zuordnung- und bloecke-Test: Ordner werden dafür wie bisher nur eine Ebene tief aufgeklappt - sonst verlören Tool- und
 * App-Ordner ihre Einordnung. Tiefer liegende Spiele löst spiele_herausloesen heraus (nur Stick, M.2, USB-Platte). */
static bool enthaelt_spiel(kern *k, const char *p) { int b = ENTH_BUDGET; return enthaelt_spiel_ab(k, p, 1, &b); }
/* NEU 1.0.8 (Arbeitsplan 2.2): Spielname und Spielnummer aus einer PS4-PKG-Datei. Kopf "\x7FCNT" (Werte big-endian), in der
 * Eintragstabelle steht param.sfo unter der Kennung 0x1000 (nicht verschlüsselt). Anderes Format, Lesefehler, kein param.sfo: "" - dann
 * bleibt es beim Dateinamen wie bisher.
 * Geändert 05.11.2026 (Prüfung an da_Chris86s echten PKG-Dateien: 2 von 3 bekamen keinen Namen): Bei großen PKGs liegt param.sfo weit
 * hinten, hinter den Bildern, oft nach mehr als 1 MB. Statt vom Anfang an zu lesen, werden jetzt nur drei kleine Stücke an festen Stellen
 * gelesen: der Kopf (96 Byte), die Eintragstabelle (höchstens 8192 Einträge zu 32 Byte) und param.sfo selbst (höchstens 64 KB). */
#define PKG_KOPF 0x60
#define PKG_EINTRAEGE_MAX 8192
#define PKG_SFO_MAX 65536
static uint32_t pkg_be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3]; }
/* Codex-Prüfung 71 (P2): aus param.sfo (Werte little-endian) nur EIN Textfeld holen - direkt aus dem Puffer, höchstens max-1 Byte,
 * ohne die ganze Datei in den Kern-Speicher zu lesen (eine manipulierte Datei konnte sonst viele MB belegen). false = nicht da. */
static uint32_t pkg_le32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool pkg_sfo_feld(const unsigned char *b, size_t n, const char *schl, char *aus, size_t max)
{
    aus[0] = 0;
    if (n < 20 || memcmp(b, "\0PSF", 4) != 0) return false;
    size_t kt = pkg_le32(b + 8), dt = pkg_le32(b + 12), anz = pkg_le32(b + 16), sl = strlen(schl);
    if (anz > 1000 || 20 + anz * 16 > n || kt > n || dt > n) return false;
    for (size_t i = 0; i < anz; i++) {
        const unsigned char *e = b + 20 + i * 16;
        size_t ko = kt + ((size_t)e[0] | (size_t)e[1] << 8), art = (size_t)e[2] | (size_t)e[3] << 8, dl = pkg_le32(e + 4), dof = dt + pkg_le32(e + 12);
        if (ko > n || n - ko < sl + 1 || memcmp(b + ko, schl, sl + 1) != 0) continue;
        if ((art != 0x0204 && art != 0x0004) || dof > n || dl > n - dof) return false;   /* nur Text */
        size_t m = dl < max ? dl : max - 1;
        memcpy(aus, b + dof, m); aus[m] = 0;
        return true;
    }
    return false;
}
/* Titel einer param.sfo in der gewählten Sprache (Reihenfolge kern_sfo_titel_feld, F-066); true = einer gefunden */
static bool pkg_sfo_titel(const unsigned char *b, size_t n, char *aus, size_t max)
{
    const char *k;
    for (int i = 0; (k = kern_sfo_titel_feld(i)) != NULL; i++) if (pkg_sfo_feld(b, n, k, aus, max) && aus[0]) return true;
    if (max) aus[0] = 0;
    return false;
}
/* Anzeige-Text aus einer fremden Datei: Steuerzeichen werden Leerzeichen, ungültiges UTF-8 wird "?", ein am Ende
 * abgeschnittenes Zeichen fällt weg */
static const char *pkg_text(arena *a, const char *t)
{
    char *c = a_kopie(a, t ? t : "");
    unsigned char *q = (unsigned char *)c;
    while (*q) {
        int l = *q < 0x80 ? 1 : (*q & 0xE0) == 0xC0 ? 2 : (*q & 0xF0) == 0xE0 ? 3 : (*q & 0xF8) == 0xF0 ? 4 : 0, i = 1;
        while (i < l && (q[i] & 0xC0) == 0x80) i++;
        if (l == 0 || i < l) {                                   /* ungültig oder unvollständig */
            if (l > 1 && q[i] == 0) { *q = 0; break; }           /* am Ende abgeschnitten: das halbe Zeichen fällt weg */
            *q++ = '?'; continue;
        }
        if (l == 1 && *q < 0x20) *q = ' ';
        q += l;
    }
    return c;
}
static size_t pkg_zuletzt;   /* nur für die PC-Tests: so viele Bytes las der letzte Aufruf */
static bool pkg_lies(kern *k, const char *p, unsigned long long ab, size_t n, unsigned char *ziel, size_t *gelesen)
{
    size_t len = 0;
    if (!s_lies_ab(k->S, p, (long long)ab, n, ziel, &len) || len != n) return false;
    *gelesen += n;
    return true;
}
/* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12): die gelesenen Angaben auch einzeln - Spielnummer, Name, Art (Spiel, Update, Zusatzinhalt,
 * App) und Version. Art aus CATEGORY: gd = Spiel (auch gdO, PS2-Klassiker), gp... = Update, ac = Zusatzinhalt, andere gd... = App. */
/* NEU 1.0.8 (PS5-Test 07.11.2026): dazu der Anfang der Trophäen-Datei (Eintrag 0x1400, trophy/trophy00.trp, nicht verschlüsselt). Sony
 * legt genau diese Datei beim Installieren als /user/trophy/conf/<NPWR>/TROPHY.TRP ab - der Kopf (96 Byte mit Größe und Prüfsumme) ist
 * gleich (geprüft an L.A. Noire und Red Dead Redemption 2). So bekommt eine Trophäen-Liste ihren Namen, auch wenn das Spiel weg ist. */
/* NEU 1.0.8 (PS5-Test 07.11.2026 17:32, DRIVECLUB BIKES NPWR09396_00): ein PKG kann mehrere Trophäen-Dateien tragen (0x1400 trophy00.trp,
 * 0x1401 trophy01.trp, ...) - im Update von DRIVECLUB steckt die Liste von DRIVECLUB BIKES als 0x1401. Gelesen werden die ersten 8. */
#define PKG_TRP_MAX 8
/* NEU 1.0.9 (da_Chris86 08.11.2026 01:19: Bilder auch für nicht installierte Spiele): dazu, wo in der PKG-Datei das Bild des Spiels liegt
 * (icon0.png, Eintrag 0x1200). Nur wenn es nicht verschlüsselt ist und wie jede PNG-Datei beginnt - gelesen werden davon hier nur 8 Byte,
 * das Bild selbst liest die Oberfläche (spiel_bild). */
#define PKG_BILD_MAX (4u * 1024 * 1024)   /* wie die Oberfläche */
typedef struct { const char *id, *titel, *ver; int art; int trp_n; unsigned char trp[PKG_TRP_MAX][96]; unsigned long long bild_ab; uint32_t bild_len; } pkginfo;
/* NEU 2.0 (Konsolentest .43 26.12.2026: GTA VI PPSA38500 hieß in Übersicht und Protokoll "00000000PREORDER"; die Datei heißt
 * EP1004-PPSA38500_00-00000000PREORDER.pkg, 665 KB, und trägt als "Namen" nur das Kennwort ihrer Inhaltskennung - die 16 Zeichen nach "_00-").
 * Das ist kein Spielname. Gilt nur, wenn der Name GENAU dieses Kennwort ist: im Kopf der Datei (Inhaltskennung ab 0x40, Kennwort ab 0x54,
 * davon liegen 12 Zeichen im gelesenen Kopf) oder im Dateinamen direkt nach "_<zwei Zeichen>-". Dann kein Name aus dieser Datei - er kommt aus
 * einer anderen PKG-Datei desselben Spiels oder aus Sonys Angaben (pkg_ohne_spiel, name_belegt), sonst steht die Spielnummer da. Nie geraten. */
static bool pkg_name_ist_kennwort(const unsigned char *kopf, const char *p, const char *ti)
{
    if (!ti || strlen(ti) != 16) return false;
    for (int i = 0; i < 16; i++) if (!((ti[i] >= 'A' && ti[i] <= 'Z') || (ti[i] >= '0' && ti[i] <= '9'))) return false;
    if (kopf && kopf[0x46] == '-' && kopf[0x50] == '_' && kopf[0x53] == '-' && !memcmp(kopf + 0x54, ti, PKG_KOPF - 0x54)) return true;
    const char *bl = p ? strrchr(p, '/') : NULL; bl = bl ? bl + 1 : p;
    for (const char *s = bl ? strstr(bl, ti) : NULL; s; s = strstr(s + 1, ti))
        if (s - bl >= 4 && s[-1] == '-' && s[-4] == '_' && (s[16] == 0 || s[16] == '.')) return true;
    return false;
}
static const char *pkg_zusatz_info(kern *k, const char *p, pkginfo *pi);
static const char *pkg_zusatz(kern *k, const char *p) { return pkg_zusatz_info(k, p, NULL); }
static const char *pkg_zusatz_info(kern *k, const char *p, pkginfo *pi)
{
    if (pi) *pi = (pkginfo){ NULL, "", "", PKG_KEINE, 0, {{0}}, 0, 0 };
    unsigned char kopf[PKG_KOPF], trp[PKG_TRP_MAX][96];
    unsigned char *volatile tab = NULL, *volatile sb = NULL;
    volatile size_t sn = 0, g = 0;
    volatile int trp_n = 0;
    volatile unsigned long long bild_ab = 0, basis = 0;   /* basis: NEU 1.0.10 (da_Chris86 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild) */
    volatile uint32_t bild_len = 0;
    unsigned char *volatile jb = NULL; volatile size_t jn = 0;   /* param.json einer PS5-PKG */
    volatile uint32_t inhalt = 0;   /* NEU 2.0 (27.12.2026): Art des Inhalts im Kopf einer PS5-PKG (Feld 0x74) */
    pkg_zuletzt = 0;
    VERSUCHE {
        size_t gl = 0;
        bool da = pkg_lies(k, p, 0, sizeof kopf, kopf, &gl);
        /* NEU 1.0.10 (da_Chris86 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild): eine PS5-PKG beginnt mit "\x7F" "FIH"; ihr innerer Behälter "\x7F" "CNT" (gleicher Aufbau wie bei
         * der PS4) beginnt an der Stelle im Feld 0x58 (64 Bit, kleinstes Byte zuerst), und seine Einträge zählen ab dort. Statt param.sfo
         * trägt er param.json (Eintrag 0x2000). Nur lesen, nur Unverschlüsseltes. */
        if (da && memcmp(kopf, "\x7F" "FIH", 4) == 0) {
            unsigned long long b = 0;
            for (int i = 7; i >= 0; i--) b = b << 8 | kopf[0x58 + i];
            da = b >= PKG_KOPF && b < (1ULL << 46) && pkg_lies(k, p, b, sizeof kopf, kopf, &gl);
            if (da) basis = b;
        }
        if (da && memcmp(kopf, "\x7F" "CNT", 4) == 0) {
            uint32_t anz = pkg_be32(kopf + 0x10), to = pkg_be32(kopf + 0x18);
            if (anz > 0 && anz <= PKG_EINTRAEGE_MAX && to >= PKG_KOPF && (tab = malloc((size_t)anz * 32)) != NULL && pkg_lies(k, p, basis + to, (size_t)anz * 32, tab, &gl)) {
                int i_sfo = -1, i_trp[PKG_TRP_MAX], n_trp = 0, i_bild = -1, i_json = -1;
                for (uint32_t i = 0; i < anz; i++) {
                    uint32_t eid = pkg_be32(tab + (size_t)i * 32);
                    if (eid == 0x1000 && i_sfo < 0) i_sfo = (int)i;
                    else if (eid == 0x2000 && i_json < 0) i_json = (int)i;   /* PS5-PKG: param.json */
                    else if (eid == 0x1200 && i_bild < 0) i_bild = (int)i;   /* NEU 1.0.9: icon0.png */
                    else if (eid >= 0x1400 && eid <= 0x1463 && n_trp < PKG_TRP_MAX) i_trp[n_trp++] = (int)i;   /* trophy00.trp bis trophy99.trp */
                }
                if (i_sfo >= 0) {
                    const unsigned char *e = tab + (size_t)i_sfo * 32;
                    uint32_t o = pkg_be32(e + 16), s = pkg_be32(e + 20);
                    if (s >= 20 && s <= PKG_SFO_MAX && (sb = malloc(s)) != NULL && pkg_lies(k, p, basis + o, s, sb, &gl)) sn = s;
                }
                if (basis) { unsigned char ia[4]; if (pkg_lies(k, p, basis + 0x74, sizeof ia, ia, &gl)) inhalt = pkg_be32(ia); }
                if (i_json >= 0 && basis) {
                    const unsigned char *e = tab + (size_t)i_json * 32;
                    uint32_t o = pkg_be32(e + 16), s = pkg_be32(e + 20);
                    if (!(pkg_be32(e + 8) & 0x80000000u) && s >= 20 && s <= PKG_SFO_MAX && (jb = malloc((size_t)s + 1)) != NULL && pkg_lies(k, p, basis + o, s, jb, &gl)) { jb[s] = 0; jn = s; }
                }
                for (int j = 0; j < n_trp; j++) {   /* NEU 1.0.8: nur wenn nicht verschlüsselt (Bit 31 der ersten Kennzeichen) */
                    const unsigned char *e = tab + (size_t)i_trp[j] * 32;
                    uint32_t o = pkg_be32(e + 16), s = pkg_be32(e + 20);
                    unsigned char *z = trp[trp_n];
                    if (!(pkg_be32(e + 8) & 0x80000000u) && s >= 96 && pkg_lies(k, p, basis + o, 96, z, &gl)
                        && z[0] == 0xDC && z[1] == 0xA2 && z[2] == 0x4D && z[3] == 0x00) trp_n++;
                }
                if (i_bild >= 0) {   /* NEU 1.0.9: nur nicht verschlüsselt und wirklich eine PNG-Datei */
                    const unsigned char *e = tab + (size_t)i_bild * 32;
                    uint32_t o = pkg_be32(e + 16), s = pkg_be32(e + 20);
                    unsigned char sig[8];
                    if (!(pkg_be32(e + 8) & 0x80000000u) && s >= 8 && s <= PKG_BILD_MAX && pkg_lies(k, p, basis + o, sizeof sig, sig, &gl)
                        && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8)) { bild_ab = basis + o; bild_len = s; }
                }
            }
        }
        g = gl;
    } FANGE { free(tab); free(sb); free(jb); if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); tab = sb = jb = NULL; sn = 0; jn = 0; trp_n = 0; bild_ab = 0; bild_len = 0; } ENDE_VERSUCHE;
    if (pi && trp_n > 0) { pi->trp_n = trp_n; memcpy(pi->trp, trp, sizeof trp[0] * (size_t)trp_n); }
    if (pi && bild_len) { pi->bild_ab = bild_ab; pi->bild_len = bild_len; }
    const char *z = "";
    if (sn > 0) {
        char f_ti[128], f_id[16], f_kat[8], f_ver[16];   /* Titel wie kern_sfo_titel */
        const unsigned char *b = sb;
        pkg_sfo_titel(b, sn, f_ti, sizeof f_ti);
        pkg_sfo_feld(b, sn, "TITLE_ID", f_id, sizeof f_id); pkg_sfo_feld(b, sn, "CATEGORY", f_kat, sizeof f_kat); pkg_sfo_feld(b, sn, "APP_VER", f_ver, sizeof f_ver);
        const char *ti = pkg_text(A, f_ti), *id = pkg_text(A, f_id), *kat = f_kat, *ver = pkg_text(A, f_ver);
        if (pkg_name_ist_kennwort(kopf, p, h_trim(A, ti))) ti = "";   /* NEU 2.0 (.43 26.12.2026): "00000000PREORDER" ist kein Name */
        if (!id[0] && kopf[0x46] == '-') {   /* sonst die Spielnummer aus der Inhaltskennung im Kopf (UP0001-CUSA12345_00-...) */
            char t[10]; memcpy(t, kopf + 0x47, 9); t[9] = 0;
            if (h_m(t, "(?-i)^[A-Z]{4}\\d{5}$")) id = a_kopie(A, t);
        }
        if (ti[0] || id[0]) {
            const char *art = !strncmp(kat, "gp", 2) ? VERB(A, T(", Update", ", update"), ver[0] ? " " : "", ver) : !strncmp(kat, "ac", 2) ? T(", Zusatzinhalt", ", add-on") : "";
            z = ti[0] && id[0] ? VERB(A, "  [PKG: ", ti, " (", id, ")", art, "]") : VERB(A, "  [PKG: ", ti[0] ? ti : id, art, "]");
            if (pi) {
                pi->id = id[0] && h_m(id, "(?-i)^[A-Z]{4}\\d{5}$") ? id : NULL; pi->titel = h_trim(A, ti); pi->ver = ver;
                pi->art = !strncmp(kat, "gp", 2) ? PKG_UPDATE : !strncmp(kat, "ac", 2) ? PKG_DLC
                        : (!strcmp(kat, "gd") || !strcmp(kat, "gdO") || !kat[0]) ? PKG_SPIEL : !strncmp(kat, "gd", 2) ? PKG_APP : PKG_SPIEL;
            }
        }
    }
    if (jn > 0 && !z[0]) {   /* NEU 1.0.10 (da_Chris86 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild): Kennung, Name und Version aus param.json - der Name in der Hauptsprache des Spiels */
        const char *js = (const char *)jb;
        /* Codex-Prüfung 257: mit dem JSON-Leser (Anführungszeichen und \\u-Zeichen im Namen); die Art steht nicht in param.json - ob Update,
         * sagt nur der Dateiname. NEU 2.0 (27.12.2026, da_Chris86 15:29, GTA VI: 13 Zusatzinhalte standen als "Installationsdateien"): den
         * Zusatzinhalt sagt der Kopf - Feld 0x74 ist 0x20 bei einem Spiel und 0x21 bei einem Zusatzinhalt (gelesen auf der .43: GTA VI, GTA IV und
         * EP1004-PPSA38500_00-ULTIMATEPACK0000.pkg). 0x22 (nach dem Muster der PS4: Zusatzinhalt ohne Daten) nur, wenn param.json auch keine
         * Programmart (applicationCategoryType) nennt; alles andere wie bisher nach dem Dateinamen */
        bool dlc = inhalt == 0x21;
        const char *id = "", *ti = "", *ve = "", *bl2 = h_blatt(A, p);
        cJSON *jo = cJSON_ParseWithOpts(h_ohne_bom(js), NULL, false);
        if (cJSON_IsObject(jo)) {
            const cJSON *e1 = cJSON_GetObjectItemCaseSensitive(jo, "titleId"), *e2 = cJSON_GetObjectItemCaseSensitive(jo, "contentVersion");
            const char *tn = kern_json_titel_sauber(A, js);   /* F-066: in der gewählten Sprache wie bei installierten Titeln (vorher nur defaultLanguage) */
            if (cJSON_IsString(e1) && e1->valuestring && h_m(e1->valuestring, "(?-i)^[A-Z]{4}\\d{5}$")) id = a_kopie(A, e1->valuestring);
            if (cJSON_IsString(e2) && e2->valuestring && h_m(e2->valuestring, "^[0-9.]{1,20}$")) ve = a_kopie(A, e2->valuestring);
            if (inhalt == 0x22 && !cJSON_GetObjectItemCaseSensitive(jo, "applicationCategoryType")) dlc = true;
            if (tn && tn[0] && strlen(tn) <= 200) ti = h_trim(A, h_r(A, a_kopie(A, tn), "[\\x00-\\x1f]+", " "));
        }
        cJSON_Delete(jo);
        const char *kennwort = "";   /* bei einem Zusatzinhalt das Einzige, was ihn von den anderen unterscheidet ("ULTIMATEPACK0000") - wie bei installierten */
        if (pkg_name_ist_kennwort(kopf, p, ti)) { kennwort = ti; ti = ""; }   /* NEU 2.0 (.43 26.12.2026): "00000000PREORDER" ist kein Name */
        if (ti[0] || id[0]) {
            const char *art = dlc ? T(", Zusatzinhalt", ", add-on") : "";
            z = ti[0] && id[0] ? VERB(A, "  [PKG: ", ti, " (", id, ")", art, "]") : VERB(A, "  [PKG: ", ti[0] ? ti : id, art, "]");
            if (pi) { pi->id = id[0] && h_m(id, "(?-i)^[A-Z]{4}\\d{5}$") ? id : NULL; pi->titel = dlc && !ti[0] ? kennwort : ti; pi->ver = ve;
                       pi->art = dlc ? PKG_DLC : h_m(bl2, "(?i)(^|[^a-z])(update|patch)([^a-z]|$)") ? PKG_UPDATE : h_m(bl2, "(?i)(^|[^a-z])(dlc|add-?ons?|zusatz\\w*)([^a-z]|$)") ? PKG_DLC : PKG_SPIEL; }
        }
    }
    pkg_zuletzt = g;
    free(tab); free(sb); free(jb);
    return z;
}
/* NEU 1.1 (da_Chris86 15.11.2026 10:54, Bild des Payload Managers: "Warum haben die denn hier ein Bild?"): hat eine ELF-Datei kein eigenes
 * Bild, das Bild aus dem Katalog eines Payload-Verwalters, der auf der Konsole liegt. Der Payload Manager (itsPLK) lädt ihn aus dem Netz und
 * speichert ihn in /data/<Verwalter>: repo_cache_<x>.json ("payloads": je "filename", "checksum" = SHA-256 der Datei, "icon_key") und
 * repo_icons_<x>.json ("icons": icon_key -> "data:image/png;base64,..." oder jpeg). PS5 Cleanup geht nie ins Netz, liest nur diese Kopie und
 * schreibt nichts hinein. Gesucht wird zuerst die Prüfsumme (genau diese Datei), dann der Name ohne Version (dasselbe Programm in anderer
 * Version, kern_elf_katalog_schluessel; passen dazu verschiedene Bilder, keines). Jeder Verwalter mit diesem Aufbau, keine Liste. Fehlt
 * der Katalog oder passt etwas nicht, bleibt alles wie vorher (eigenes Bild der ELF-Datei, sonst das Symbol). Gelesen wird der base64-Text
 * erst von der Oberfläche (BILD_ORT mit der Zeile "b64"). */
/* Grenzen (Codex-Prüfungen 332, 333) - der echte Katalog hat etwa 25 KB und 34 Einträge. Ein Katalogpaar wird ganz genommen oder gar
 * nicht: Liste höchstens 2 MB und 60000 JSON-Knoten (vor dem Zerlegen gezählt), höchstens 4 Bilder-Dateien (jede lesbar, höchstens
 * 8 MB) mit zusammen 4096 Bildern (doppelte mitgezählt); alle Kataloge zusammen höchstens 1000 Einträge, 16 Paare und 16 MB Bildtext. Wird eine Grenze
 * überschritten, zählt das Paar nicht; mehr als 64 Listen in einem Ordner: der Ordner zählt nicht. Die Bildtabelle eines Paars liegt in
 * eigenem Speicher und wird danach freigegeben; behalten wird nur, was ein Eintrag braucht (Codex-Prüfung 334). */
#define ELF_KAT_CACHE_MAX (2u * 1024 * 1024)
#define ELF_KAT_ICONS_MAX (8u * 1024 * 1024)
#define ELF_KAT_TEXT_MAX (16u * 1024 * 1024)   /* Codex-Prüfung 335: Bildtext aller Kataloge zusammen (wird geprüft und gerechnet) */
#define ELF_KAT_BILDER_MAX 4096
#define ELF_KAT_KNOTEN_MAX 60000
#define ELF_KAT_EINTRAEGE_MAX 1000   /* Codex-Prüfung 336: der echte Katalog hat 34 */
/* ort: BILD_ORT ("" = nicht eindeutig), ik: SHA-256 des base64-Textes - welches Bild es ist (Codex-Prüfung 333: nicht der Bildschlüssel,
 * der kann in zwei Katalogen für verschiedene Bilder stehen) */
typedef struct kat_wert { const char *ort, *ik; struct kat_wert *dauer; } kat_wert;   /* dauer: Kopie im Speicher der Suche (einmal je Bild, Codex-Prüfung 336) */
static const uint32_t SHA_K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
#define SHA_R(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha_block(uint32_t h[8], const unsigned char *b)
{
    uint32_t w[64], a = h[0], c1 = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = SHA_R(w[i - 15], 7) ^ SHA_R(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = SHA_R(w[i - 2], 17) ^ SHA_R(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = hh + (SHA_R(e, 6) ^ SHA_R(e, 11) ^ SHA_R(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
        uint32_t t2 = (SHA_R(a, 2) ^ SHA_R(a, 13) ^ SHA_R(a, 22)) + ((a & c1) ^ (a & c) ^ (c1 & c));
        hh = g; g = f; f = e; e = d + t1; d = c; c = c1; c1 = a; a = t1 + t2;
    }
    h[0] += a; h[1] += c1; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}
void kern_sha256(const void *dv, size_t n, unsigned char out[32])
{
    const unsigned char *d = dv;
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    size_t i = 0;
    for (; n - i >= 64; i += 64) sha_block(h, d + i);
    unsigned char r[128] = {0}; size_t rn = n - i;
    if (rn) memcpy(r, d + i, rn);
    r[rn] = 0x80;
    size_t bl = rn < 56 ? 64 : 128;
    unsigned long long bits = (unsigned long long)n * 8;
    for (int j = 0; j < 8; j++) r[bl - 1 - j] = (unsigned char)(bits >> (8 * j));
    sha_block(h, r); if (bl == 128) sha_block(h, r + 64);
    for (int j = 0; j < 8; j++) { out[4 * j] = (unsigned char)(h[j] >> 24); out[4 * j + 1] = (unsigned char)(h[j] >> 16); out[4 * j + 2] = (unsigned char)(h[j] >> 8); out[4 * j + 3] = (unsigned char)h[j]; }
}
/* "ftpsrv-drakmor_1.16-ng-stable.elf" -> "ftpsrvdrakmor", "PS5Save_v3.elf" -> "ps5save", "ps5-linux-loader_v2.5.elf" -> "ps5linuxloader":
 * ab einem Trennzeichen (- _ Leerzeichen), dem eine Version folgt (v und Ziffern, oder Ziffern mit Punkt oder bis zum Ende), fällt der Rest weg;
 * übrig bleiben Buchstaben und Ziffern, klein. Kürzer als 3 Zeichen: "" (kein Vergleich über den Namen). */
const char *kern_elf_katalog_schluessel(arena *a, const char *name)
{
    if (!name) return "";
    const char *b = strrchr(name, '/'); b = b ? b + 1 : name;
    size_t n = strlen(b);
    if (n > 4 && (!strcasecmp(b + n - 4, ".elf") || !strcasecmp(b + n - 4, ".bin"))) n -= 4;   /* Codex-Prüfung 535: auch .bin (repo_bild) */
    char *o = a_hole(a, n + 1); size_t m = 0;
    for (size_t i = 0; i < n; i++) {
        char c = b[i];
        if (i > 0 && (c == '-' || c == '_' || c == ' ')) {
            size_t j = i + 1;
            if (j < n && (b[j] == 'v' || b[j] == 'V')) j++;
            size_t z = j; while (z < n && isdigit((unsigned char)b[z])) z++;
            if (z > j && (j > i + 1 || z == n || b[z] == '.')) break;
        }
        if (isalnum((unsigned char)c)) o[m++] = (char)tolower((unsigned char)c);
    }
    o[m] = 0;
    return m >= 3 ? o : "";
}
static bool kat_hex(const char *s, size_t lo, size_t hi)
{
    size_t n = 0;
    for (; s[n]; n++) if (!isxdigit((unsigned char)s[n])) return false;
    return n >= lo && n <= hi;
}
/* Datei ganz lesen (höchstens max Bytes), mit abschließender 0; malloc, NULL = nicht lesbar oder zu groß */
static unsigned char *kat_ganz(kern *k, const char *p, long long gr, size_t max)
{
    if (gr <= 0 || (unsigned long long)gr > max) return NULL;
    unsigned char *volatile d = malloc((size_t)gr + 1);
    if (!d) return NULL;
    volatile bool ok = false;
    VERSUCHE { size_t g = 0; ok = pkg_lies(k, p, 0, (size_t)gr, (unsigned char *)d, &g); }
    FANGE { free(d); d = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
    if (!ok) { free(d); return NULL; }
    d[gr] = 0;
    return d;
}
/* repo_icons: "<Schlüssel>": "data:image/png;base64,<Text>" (oder jpeg). Gesucht wird textuell (die Datei kann groß sein); gemerkt wird
 * nur, was genau so dasteht - Schlüssel aus 16 bis 128 Hex-Zeichen, Text nur aus dem base64-Alphabet (ohne \-Folgen), Länge 12 bis
 * KERN_B64_MAX, durch 4 teilbar. Derselbe Schlüssel mit anderem Bild: keines. Jedes Bild zählt (*zahl, auch doppelte); mehr als
 * ELF_KAT_BILDER_MAX: -1 (das Paar zählt nicht). Die Tabelle liegt im Speicher ar des Paars. */
static int kat_bilder(arena *ar, const char *p, const unsigned char *d, size_t n, mtab *bilder, int *zahl, size_t *text)
{
    static const char *const VOR[2] = { "\"data:image/png;base64,", "\"data:image/jpeg;base64," };
    for (size_t i = 0; i < n; i++) {
        if (d[i] != '"' || n - i < 24) continue;
        int v = -1;
        for (int t = 0; t < 2; t++) if (!memcmp(d + i, VOR[t], strlen(VOR[t]))) v = t;
        if (v < 0) continue;
        if (++*zahl > ELF_KAT_BILDER_MAX) return -1;
        size_t ta = i + strlen(VOR[v]), te = ta;
        while (te < n && (isalnum(d[te]) || d[te] == '+' || d[te] == '/' || d[te] == '=')) te++;
        size_t q = i; i = te;
        while (q > 0 && (d[q - 1] == ' ' || d[q - 1] == '\t' || d[q - 1] == '\r' || d[q - 1] == '\n')) q--;
        if (q == 0 || d[q - 1] != ':') continue;
        q--; while (q > 0 && (d[q - 1] == ' ' || d[q - 1] == '\t' || d[q - 1] == '\r' || d[q - 1] == '\n')) q--;
        if (q == 0 || d[q - 1] != '"') continue;
        size_t ke = q - 1, ka = ke; while (ka > 0 && isxdigit(d[ka - 1])) ka--;
        if (ka == 0 || d[ka - 1] != '"' || ke - ka < 16 || ke - ka > 128) continue;
        if (te >= n || d[te] != '"' || te - ta < 12 || te - ta > KERN_B64_MAX || (te - ta) % 4) continue;
        if (te - ta > ELF_KAT_TEXT_MAX - *text) return -1;   /* Codex-Prüfung 335 */
        *text += te - ta;
        char key[129]; for (size_t j = ka; j < ke; j++) key[j - ka] = (char)tolower(d[j]); key[ke - ka] = 0;
        unsigned char sh[32]; char ik[65];
        kern_sha256(d + ta, te - ta, sh); for (int j = 0; j < 32; j++) snprintf(ik + 2 * j, 3, "%02x", sh[j]);
        kat_wert *alt = mt_hole(bilder, key);
        if (alt) { if (alt->ort[0] && strcmp(alt->ik, ik)) alt->ort = ""; continue; }
        kat_wert *w = a_hole(ar, sizeof *w);
        w->ort = a_fmt(ar, "%s\n%llu\n%llu\nb64 %s", p, (unsigned long long)ta, (unsigned long long)(te - ta), ik); w->ik = a_kopie(ar, ik);
        mt_setze(ar, bilder, key, w);
    }
    return 0;
}
/* streng (Name): gehören zu einem Schlüssel verschiedene Bilder, keines; sonst (Prüfsumme) gilt das erste. Kopiert in den Speicher der Suche. */
static void kat_merken(kern *k, mtab *t, const char *key, kat_wert *b, bool streng)
{
    if (!key[0]) return;
    if (!b->dauer) { kat_wert *w = a_hole(A, sizeof *w); w->ort = a_kopie(A, b->ort); w->ik = a_kopie(A, b->ik); b->dauer = w; }
    kat_wert *alt = mt_hole(t, key);
    if (!alt) { kat_wert *w = a_hole(A, sizeof *w); w->ort = b->dauer->ort; w->ik = b->dauer->ik; mt_setze(A, t, key, w); return; }
    if (streng && alt->ort[0] && strcmp(alt->ik, b->ik)) alt->ort = "";
}
/* repo_cache: "payloads": je "filename", "checksum", "icon_key". -1 = über einer Grenze (nichts übernommen), sonst die Zahl der Einträge */
static int kat_eintraege(kern *k, const unsigned char *d, mtab *bilder, int *gesamt)
{
    size_t knoten = 0;   /* cJSON legt je Wert einen Knoten an - vor dem Zerlegen zählen */
    for (const unsigned char *c = d; *c; c++) if (*c == ',' || *c == '{' || *c == '[') knoten++;
    if (knoten > ELF_KAT_KNOTEN_MAX) return -1;
    cJSON *j = cJSON_ParseWithOpts((const char *)d, NULL, false);
    const cJSON *pl = cJSON_IsObject(j) ? cJSON_GetObjectItemCaseSensitive(j, "payloads") : NULL, *e;
    int an = cJSON_IsArray(pl) ? cJSON_GetArraySize(pl) : 0;
    if (an > ELF_KAT_EINTRAEGE_MAX - *gesamt) { cJSON_Delete(j); return -1; }
    if (an > 0) cJSON_ArrayForEach(e, pl) {   /* Codex-Prüfung 337: ein zu langer Name - das Paar zählt nicht (nie nur einen Eintrag auslassen) */
        const cJSON *fn = cJSON_GetObjectItemCaseSensitive(e, "filename");
        if (cJSON_IsString(fn) && fn->valuestring && strlen(fn->valuestring) >= 128) { cJSON_Delete(j); return -1; }
    }
    *gesamt += an;
    if (an > 0) cJSON_ArrayForEach(e, pl) {
        const cJSON *fn = cJSON_GetObjectItemCaseSensitive(e, "filename"), *cs = cJSON_GetObjectItemCaseSensitive(e, "checksum"),
                    *ik = cJSON_GetObjectItemCaseSensitive(e, "icon_key");
        if (!cJSON_IsString(ik) || !ik->valuestring || !kat_hex(ik->valuestring, 16, 128)) continue;
        char key[129]; snprintf(key, sizeof key, "%s", ik->valuestring);
        for (char *c = key; *c; c++) *c = (char)tolower((unsigned char)*c);
        kat_wert *b = mt_hole(bilder, key);
        if (!b || !b->ort[0]) continue;
        if (cJSON_IsString(cs) && cs->valuestring && kat_hex(cs->valuestring, 64, 64)) {
            char sm[65]; snprintf(sm, sizeof sm, "%s", cs->valuestring);
            for (char *c = sm; *c; c++) *c = (char)tolower((unsigned char)*c);
            kat_merken(k, &k->ELF_KAT_SUM, sm, b, false);
        }
        if (cJSON_IsString(fn) && fn->valuestring)
            kat_merken(k, &k->ELF_KAT_NAME, kern_elf_katalog_schluessel(A, fn->valuestring), b, true);
    }
    cJSON_Delete(j);
    return an;
}
/* ein Katalogpaar: die Liste ld und ihre Bilder-Dateien (Kennung beginnt mit der der Liste, keine längere Liste passt). Bilder im eigenen
 * Speicher ar (der Aufrufer gibt ihn frei). 1 = übernommen, 0 = zählt nicht */
static int kat_paar(kern *k, arena *ar, const char *o, dliste *l, const char *const *kn, int nl, int li, const datei *ld, int *gesamt, size_t *text)
{
    mtab bilder = mt_neu(false); int nd = 0, zahl = 0;
    size_t ll = strlen(kn[li]);
    for (int c = 0; c < l->n; c++) {
        const datei *e = &l->e[c];
        htreffer m = h_mt(ar, e->name, "(?-i)^repo_icons_([0-9a-f]{4,64})\\.json$");
        if (e->ist_ordner || e->ist_link || !m.ok || strncmp(m.gr[1], kn[li], ll)) continue;
        bool fremd = false;
        for (int x = 0; x < nl; x++) if (strlen(kn[x]) > ll && !strncmp(m.gr[1], kn[x], strlen(kn[x]))) fremd = true;
        if (fremd) continue;
        if (++nd > 4) return 0;
        const char *p = a_fmt(ar, "%s/%s", o, e->name);
        long long eg = S_GR0(k->S, p, e); unsigned char *d = kat_ganz(k, p, eg, ELF_KAT_ICONS_MAX);
        if (!d) return 0;                                   /* Codex-Prüfung 334: eine Bilder-Datei fehlt - das Paar zählt nicht */
        int r = kat_bilder(ar, p, d, (size_t)eg, &bilder, &zahl, text);
        free(d);
        if (r < 0) return 0;
    }
    if (bilder.n == 0) return 0;
    unsigned char *d = kat_ganz(k, a_fmt(ar, "%s/%s", o, ld->name), S_GR0(k->S, a_fmt(ar, "%s/%s", o, ld->name), ld), ELF_KAT_CACHE_MAX);
    int r = d ? kat_eintraege(k, d, &bilder, gesamt) : -1;
    free(d);
    return r > 0;
}
#define KAT_LISTEN 64
#define KAT_PAARE 16
static void elf_katalog_laden(kern *k)
{
    if (k->ELF_KAT_STAND) return;
    k->ELF_KAT_STAND = -1;
    sliste dirs = {0};
    VERSUCHE { dirs = s_namen(k->S, "/user/data", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dirs = (sliste){0}; } ENDE_VERSUCHE;
    int gesamt = 0, paare = 0; size_t text = 0;
    for (int di = 0; di < dirs.n && di < 256 && paare < KAT_PAARE; di++) {
        if (dirs.e[di][0] == '.') continue;
        const char *o = VERB(A, "/user/data/", dirs.e[di]);
        dliste *volatile l = NULL;
        VERSUCHE { l = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        if (!l || l->n > 512) continue;
        const char *kn[KAT_LISTEN]; const datei *ld[KAT_LISTEN]; int nl = 0; bool zuviel = false;
        for (int c = 0; c < l->n; c++) {
            const datei *e = &l->e[c];
            htreffer m = h_mt(A, e->name, "(?-i)^repo_cache_([0-9a-f]{4,64})\\.json$");
            if (e->ist_ordner || e->ist_link || !m.ok) continue;
            if (nl == KAT_LISTEN) { zuviel = true; break; }   /* Codex-Prüfung 334: sonst fehlte eine Liste beim Zuordnen der Bilder-Dateien */
            kn[nl] = m.gr[1]; ld[nl] = e; nl++;
        }
        if (zuviel) continue;
        for (int li = 0; li < nl && paare < KAT_PAARE; li++) {
            paare++;
            arena *volatile ar = arena_neu();
            volatile int r = 0;
            VERSUCHE { r = kat_paar(k, ar, o, l, kn, nl, li, ld[li], &gesamt, &text); }
            FANGE { arena_frei(ar); ar = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = 0; } ENDE_VERSUCHE;
            if (ar) arena_frei(ar);
            if (r) k->ELF_KAT_STAND = 1;
        }
    }
}
/* NEU 1.0.10 (da_Chris86 14.11.2026 13:13: "die bekommen doch, wenn sie entpackt werden, ein Symbol"): ein Programm, das sich selbst eine Kachel anlegt, trägt
 * deren Bild in seiner ELF-Datei - geprüft am 14.11.2026 an den Dateien auf da_Chris86s USB-Laufwerk (ShadowMountPlus, ps5upload, BFpilot, Web File
 * Manager, Game Compressor, App Dumper: je ein PNG mit 512 x 512; nanoDNS, zftpd, TabShifter: keines). Hat ein Programm keine Kachel, zeigt
 * die Oberfläche dieses Bild. Genommen wird nur ein vollständiges PNG mit genau 512 x 512 (das erste); sonst bleibt das Symbol des Bereichs.
 * Nur lesen. Gemerkt in BILD_ORT unter einem Schlüssel aus dem Pfad (kern_elf_bildschluessel - so sucht es app.c bild_kennung). */
/* NEU 1.1 (PS5-Test 15.11.2026 22:26, Orbit Store: ELF mit 65 MB, das Bild darin wurde nie gefunden): die Datei wird nicht mehr am Stück
 * geladen (bis 1.0.10 nur Dateien bis 24 MB), sondern in Stücken von 4 MB durchsucht - so geht es auch bei großen Programmdateien, und
 * es braucht weniger Speicher als vorher. Die Prüfsumme für den Katalog wird dabei Stück für Stück mitgerechnet. */
#define ELF_BILD_MAX (512ull * 1024 * 1024)   /* größere Dateien sind keine Programmdateien */
#define ELF_FENSTER (4u * 1024 * 1024)        /* ein Vielfaches von 64 (Prüfsumme) */
typedef struct { uint32_t h[8]; unsigned char r[64]; size_t rn; unsigned long long n; } sha_lauf;
static void sha_start(sha_lauf *s) { static const uint32_t H0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 }; memcpy(s->h, H0, sizeof H0); s->rn = 0; s->n = 0; }
static void sha_dazu(sha_lauf *s, const unsigned char *d, size_t n)
{
    s->n += n;
    if (s->rn) { size_t m = 64 - s->rn; if (m > n) m = n; memcpy(s->r + s->rn, d, m); s->rn += m; d += m; n -= m; if (s->rn == 64) { sha_block(s->h, s->r); s->rn = 0; } }
    for (; n >= 64; d += 64, n -= 64) sha_block(s->h, d);
    if (n) { memcpy(s->r, d, n); s->rn = n; }
}
static void sha_ende(sha_lauf *s, unsigned char out[32])
{
    unsigned char r[128] = {0}; memcpy(r, s->r, s->rn); r[s->rn] = 0x80;
    size_t bl = s->rn < 56 ? 64 : 128; unsigned long long bits = s->n * 8;
    for (int j = 0; j < 8; j++) r[bl - 1 - j] = (unsigned char)(bits >> (8 * j));
    sha_block(s->h, r); if (bl == 128) sha_block(s->h, r + 64);
    for (int j = 0; j < 8; j++) { out[4 * j] = (unsigned char)(s->h[j] >> 24); out[4 * j + 1] = (unsigned char)(s->h[j] >> 16); out[4 * j + 2] = (unsigned char)(s->h[j] >> 8); out[4 * j + 3] = (unsigned char)s->h[j]; }
}
const char *kern_elf_bildschluessel(arena *a, const char *pfad)
{
    uint32_t h = 2166136261u;
    for (const unsigned char *c = (const unsigned char *)pfad; *c; c++) { h ^= *c; h *= 16777619u; }
    return a_fmt(a, "ELF%08X", (unsigned)h);
}
/* ist bei ab (in der Datei) ein vollständiges PNG mit Bilddaten? Länge oder 0 */
static uint32_t elf_png_laenge(kern *k, const char *p, unsigned long long ab, long long gr, unsigned char *puf)
{
    size_t n = (unsigned long long)gr - ab < PKG_BILD_MAX ? (size_t)((unsigned long long)gr - ab) : PKG_BILD_MAX, gl = 0;
    if (n < 33 || !pkg_lies(k, p, ab, n, puf, &gl)) return 0;
    size_t j = 8; bool ende = false, idat = false;
    for (int c = 0; c < 4096 && j + 12 <= n && !ende; c++) {
        uint32_t cl = pkg_be32(puf + j);
        if ((size_t)cl > n || j + 12 + (size_t)cl > n) break;
        ende = !memcmp(puf + j + 4, "IEND", 4);
        if (!memcmp(puf + j + 4, "IDAT", 4)) idat = true;   /* Codex-Prüfung 264: ohne Bilddaten kein Bild */
        j += 12 + (size_t)cl;
    }
    return ende && idat && j <= PKG_BILD_MAX ? (uint32_t)j : 0;
}
/* NEU 1.2 (Leistung): je Programmdatei (Pfad + Größe) das Ergebnis des Durchsuchens - eigener Speicher (malloc), frei mit dem Kern */
typedef struct { char *pfad; long long gr; unsigned long long ab; uint32_t len; bool sum_da; unsigned char sum[32]; } elf_merk;
typedef struct { elf_merk *e; int n, cap; } elf_merk_tab;
static elf_merk *elf_merk_hole(kern *k, const char *p, long long gr)
{
    elf_merk_tab *t = k->ELF_MERK;
    for (int i = 0; t && i < t->n; i++) if (t->e[i].gr == gr && !strcmp(t->e[i].pfad, p)) return &t->e[i];
    return NULL;
}
static void elf_merk_setzen(kern *k, const char *p, long long gr, unsigned long long ab, uint32_t len, bool sum_da, const unsigned char *sum)
{
    elf_merk_tab *t = k->ELF_MERK;
    if (!t && !(t = k->ELF_MERK = calloc(1, sizeof *t))) return;
    elf_merk *m = NULL;
    for (int i = 0; i < t->n && !m; i++) if (!strcmp(t->e[i].pfad, p)) m = &t->e[i];   /* gleicher Pfad, andere Größe: ersetzen */
    if (!m) {
        if (t->n >= 4096) return;                                  /* Obergrenze - mehr Programmdateien werden jedes Mal gelesen */
        if (t->n == t->cap) { int nc = t->cap ? t->cap * 2 : 64; elf_merk *ne = realloc(t->e, sizeof *ne * (size_t)nc); if (!ne) return; t->e = ne; t->cap = nc; }
        char *kp = strdup(p); if (!kp) return;
        m = &t->e[t->n++]; memset(m, 0, sizeof *m); m->pfad = kp;
    }
    m->gr = gr; m->ab = ab; m->len = len; m->sum_da = sum_da; if (sum_da) memcpy(m->sum, sum, 32);
}
void kern_elf_merk_frei(kern *k)
{
    elf_merk_tab *t = k ? k->ELF_MERK : NULL;
    if (!t) return;
    for (int i = 0; i < t->n; i++) free(t->e[i].pfad);
    free(t->e); free(t); k->ELF_MERK = NULL;
}
static void elf_bild_merken(kern *k, const char *p, long long gr)
{
    if (gr < 1024 || gr > (long long)ELF_BILD_MAX || strchr(p, '\n')) return;
    elf_katalog_laden(k);   /* NEU 1.1 */
    unsigned char *volatile d = NULL, *volatile puf = NULL;
    volatile unsigned long long ab = 0; volatile uint32_t len = 0;
    unsigned char sum[32]; volatile bool sum_da = false;   /* NEU 1.1: Prüfsumme für den Katalog, nur ohne eigenes Bild */
    /* NEU 1.2 (Leistung): schon einmal ganz durchsucht (gleicher Pfad, gleiche Größe)? Dann nicht noch einmal lesen - außer der Katalog
     * ist inzwischen da und die Prüfsumme fehlt noch */
    const elf_merk *em = elf_merk_hole(k, p, gr);
    volatile bool gemerkt = em && (em->len || em->sum_da || k->ELF_KAT_STAND <= 0), fertig = false;
    if (gemerkt) { ab = em->ab; len = em->len; sum_da = em->sum_da; if (em->sum_da) memcpy(sum, em->sum, 32); }
    if (!gemerkt) VERSUCHE {
        static const unsigned char sig[16] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
        const size_t UEB = 32;   /* Überlappung: eine Kennung über die Stückgrenze wird nicht verpasst */
        bool kat = k->ELF_KAT_STAND > 0; sha_lauf sl; sha_start(&sl);
        if ((d = malloc(ELF_FENSTER + UEB)) != NULL && (puf = malloc(PKG_BILD_MAX)) != NULL) {
            int kand = 0, kand2 = 0; unsigned long long fab = 0; uint32_t flen = 0; bool gut = true;   /* Codex-Prüfung 264: höchstens 64 Kandidaten je Datei */
            size_t vor = 0;   /* Bytes aus dem letzten Stück am Anfang von d */
            unsigned long long pos = 0;
            for (; pos < (unsigned long long)gr && gut; ) {
                size_t neu_n = (unsigned long long)gr - pos < ELF_FENSTER ? (size_t)((unsigned long long)gr - pos) : ELF_FENSTER, gl = 0;
                if (!pkg_lies(k, p, pos, neu_n, d + vor, &gl)) { gut = false; break; }
                if (kat) sha_dazu(&sl, d + vor, neu_n);
                size_t n = vor + neu_n; unsigned long long basis = pos - vor;
                for (size_t i = 0; i + 24 <= n && !len && kand < 64; i++) {
                    if (d[i] != 0x89 || memcmp(d + i, sig, 16) != 0) continue;
                    if (vor && i + 24 <= vor) continue;   /* schon im letzten Stück geprüft */
                    uint32_t bw = pkg_be32(d + i + 16);   /* PS5-Test 14.11.2026 13:53: websrv trägt 660 x 660 - quadratisch von 256 bis 1024, 512 geht vor */
                    if (bw != pkg_be32(d + i + 20) || bw < 256 || bw > 1024) continue;
                    if (bw != 512) { if (flen || kand2 >= 64) continue; kand2++; } else kand++;   /* Codex-Pruefung 268 (P3): andere Groessen verbrauchen die 64 Versuche fuer 512 nicht */
                    uint32_t l = elf_png_laenge(k, p, basis + i, gr, puf);
                    if (!l) continue;
                    if (bw == 512) { ab = basis + i; len = l; }
                    else if (!flen) { fab = basis + i; flen = l; }
                }
                pos += neu_n;
                if (len || kand >= 64) break;   /* das Bild ist da - die Prüfsumme braucht es nur ohne eigenes Bild */
                vor = n < UEB ? n : UEB; memmove(d, d + n - vor, vor);
            }
            if (gut && !len && flen) { ab = fab; len = flen; }
            if (gut && !len && kat && pos >= (unsigned long long)gr) { sha_ende(&sl, sum); sum_da = true; }   /* nur über die ganze Datei */
            fertig = gut;   /* NEU 1.2: nur ein vollständig durchsuchtes Ergebnis wird gemerkt */
        }
    } FANGE { free(d); d = NULL; free(puf); puf = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); len = 0; fertig = false; } ENDE_VERSUCHE;
    free(d); free(puf);
    if (!gemerkt && fertig) elf_merk_setzen(k, p, gr, ab, len, sum_da, sum);   /* NEU 1.2 */
    const char *ks = kern_elf_bildschluessel(A, p);
    if (mt_hat(&k->BILD_ORT, ks)) return;
    if (len) {
        mt_setze(A, &k->BILD_ORT, ks, (void *)a_fmt(A, "%s\n%llu\n%u", p, (unsigned long long)ab, (unsigned)len));
        mt_setze(A, &k->ELF_BILD_VON, ks, (void *)a_kopie(A, p));
        return;
    }
    if (k->ELF_KAT_STAND <= 0) return;   /* NEU 1.1: ohne eigenes Bild das Bild aus dem Katalog - erst die Prüfsumme, dann der Name */
    const char *o = NULL;
    if (sum_da) {
        char hx[65]; for (int i = 0; i < 32; i++) snprintf(hx + 2 * i, 3, "%02x", sum[i]);
        const kat_wert *w = mt_hole(&k->ELF_KAT_SUM, hx); o = w ? w->ort : NULL;
    }
    if (!o || !o[0]) { const char *nk = kern_elf_katalog_schluessel(A, p); const kat_wert *w = nk[0] ? mt_hole(&k->ELF_KAT_NAME, nk) : NULL; o = w ? w->ort : NULL; }
    if (o && o[0]) { mt_setze(A, &k->BILD_ORT, ks, (void *)o); mt_setze(A, &k->ELF_BILD_VON, ks, (void *)a_kopie(A, p)); }
}
/* NEU 1.0.10 (da_Chris86 14.11.2026 07:58, PS3-Spiele als ISO ohne Bild): Name und Bild eines PS3-Spiels aus seinem Abbild. Aufbau ISO 9660: der Hauptbeschreiber steht im
 * Block 16 (je 2048 Bytes, "CD001"), darin der Eintrag des Hauptverzeichnisses; im Verzeichnis PS3_GAME liegen PARAM.SFO (Name) und ICON0.PNG.
 * Nur lesen, nur wenige kleine Stücke; alles mit Obergrenzen - passt etwas nicht, gibt es eben keinen Namen und kein Bild. */
#define ISO_DIR_MAX (256u * 1024)
static uint32_t iso_le32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool iso_eintrag(const unsigned char *d, size_t n, const char *name, bool ordner, uint32_t *lba, uint32_t *gr)
{
    size_t nl = strlen(name);
    for (size_t i = 0; i + 34 <= n; ) {
        size_t len = d[i];
        if (len == 0) { i = (i / 2048 + 1) * 2048; continue; }   /* Rest des Blocks ist leer */
        if (len < 34 || i + len > n) return false;
        size_t il = d[i + 32];
        if (33 + il <= len && ((d[i + 25] & 2) != 0) == ordner && il >= nl && !strncasecmp((const char *)d + i + 33, name, nl) && (il == nl || d[i + 33 + nl] == ';')) {
            *lba = iso_le32(d + i + 2); *gr = iso_le32(d + i + 10);
            return true;
        }
        i += len;
    }
    return false;
}
static bool iso_ps3(kern *k, const char *p, char *titel, size_t tmax, unsigned long long *bab, uint32_t *blen)
{
    unsigned char pvd[190];
    unsigned char *volatile d1 = NULL, *volatile d2 = NULL, *volatile sf = NULL;
    volatile bool ok = false;
    titel[0] = 0; *bab = 0; *blen = 0;
    VERSUCHE {
        size_t gl = 0; uint32_t l2 = 0, g2 = 0;
        if (pkg_lies(k, p, 16ULL * 2048, sizeof pvd, pvd, &gl) && pvd[0] == 1 && !memcmp(pvd + 1, "CD001", 5)) {
            uint32_t lba = iso_le32(pvd + 158), gr = iso_le32(pvd + 166);
            if (gr >= 34 && gr <= ISO_DIR_MAX && (d1 = malloc(gr)) != NULL && pkg_lies(k, p, (unsigned long long)lba * 2048, gr, d1, &gl)
                && iso_eintrag(d1, gr, "PS3_GAME", true, &l2, &g2) && g2 >= 34 && g2 <= ISO_DIR_MAX && (d2 = malloc(g2)) != NULL
                && pkg_lies(k, p, (unsigned long long)l2 * 2048, g2, d2, &gl)) {
                uint32_t ls = 0, gs = 0, lb = 0, gb = 0; unsigned char sig[8];
                if (iso_eintrag(d2, g2, "PARAM.SFO", false, &ls, &gs) && gs >= 20 && gs <= PKG_SFO_MAX && (sf = malloc(gs)) != NULL
                    && pkg_lies(k, p, (unsigned long long)ls * 2048, gs, sf, &gl)) {
                    pkg_sfo_feld(sf, gs, "TITLE", titel, tmax);
                    if (titel[0]) ok = true;
                }
                if (iso_eintrag(d2, g2, "ICON0.PNG", false, &lb, &gb) && gb >= 8 && gb <= PKG_BILD_MAX
                    && pkg_lies(k, p, (unsigned long long)lb * 2048, sizeof sig, sig, &gl) && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8)) {
                    *bab = (unsigned long long)lb * 2048; *blen = gb; ok = true;
                }
            }
        }
    } FANGE { free(d1); free(d2); free(sf); d1 = d2 = sf = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; titel[0] = 0; *blen = 0; } ENDE_VERSUCHE;
    free(d1); free(d2); free(sf);
    return ok;
}
