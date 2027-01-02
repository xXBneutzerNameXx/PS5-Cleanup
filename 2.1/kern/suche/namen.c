/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Namen.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* ---------------------------------------------------------------
 * Namen
 * --------------------------------------------------------------- */
/* HoleCI: erster Schlüssel (in der Reihenfolge des Wörterbuchs) ohne Groß/klein.
 * JavaScriptSerializer legt doppelte Schlüssel an der Stelle des ersten Auftretens
 * mit dem Wert des letzten Auftretens ab - genau so wird hier gesucht. */
static cJSON *hole_ci(cJSON *o, const char *schluessel)
{
    if (!o || !cJSON_IsObject(o) || !schluessel) return NULL;
    for (cJSON *c = o->child; c; c = c->next) {
        if (!txt_gleich_ci(c->string, schluessel)) continue;
        cJSON *letzter = c;
        for (cJSON *d = c->next; d; d = d->next) if (strcmp(d->string, c->string) == 0) letzter = d;
        return letzter;
    }
    return NULL;
}
/* Str(o) = Convert.ToString(o, InvariantCulture) für die Werte von JavaScriptSerializer */
static const char *str_json(arena *a, cJSON *o)
{
    if (!o || cJSON_IsNull(o)) return "";
    if (cJSON_IsString(o)) return a_kopie(a, o->valuestring);
    if (cJSON_IsBool(o)) return cJSON_IsTrue(o) ? "True" : "False";
    if (cJSON_IsNumber(o)) {
        double v = o->valuedouble;
        if (v == (double)(long long)v && v > -9.2e18 && v < 9.2e18) return a_fmt(a, "%lld", (long long)v);
        char b[64]; snprintf(b, sizeof b, "%.15g", v); return a_kopie(a, b);
    }
    if (cJSON_IsObject(o)) return "System.Collections.Generic.Dictionary`2[System.String,System.Object]";
    if (cJSON_IsArray(o)) return "System.Object[]";
    return "";
}

/* JsonTitel: Titel aus einer param.json (PS5): in der gewählten Sprache, sonst die andere, sonst Standard-Name. */
static const char *json_titel(arena *a, const char *t0, bool roh);
const char *kern_json_titel(arena *a, const char *t0) { return json_titel(a, t0, true); }
const char *kern_json_titel_sauber(arena *a, const char *t0) { return json_titel(a, t0, false); }   /* PKG-Dateien: nur ein richtig gelesener Name (Prüfung 257, 789 P3-4) */
static const char *json_titel(arena *a, const char *t0, bool roh)
{
    const char *t = h_ohne_bom(t0 ? t0 : "");
    if (!h_m(t, "titleName")) return "";
    /* wie JavaScriptSerializer: der ganze Text muss JSON sein (nichts dahinter) */
    cJSON *o = cJSON_ParseWithOpts(t, NULL, true);
    if (o) {
        cJSON *lp = hole_ci(o, "localizedParameters");
        if (lp) {
            const char *reihe[4];
            if (SP_SPRACHE == SP_ES) { reihe[0] = "es-ES"; reihe[1] = "es-419"; reihe[2] = "en-US"; }        /* NEU 1.5 */
            else if (SP_SPRACHE == SP_PT) { reihe[0] = "pt-BR"; reihe[1] = "pt-PT"; reihe[2] = "en-US"; }
            else if (SP_SPRACHE == SP_FR) { reihe[0] = "fr-FR"; reihe[1] = "fr-CA"; reihe[2] = "en-US"; }        /* NEU 1.7 */
            else if (SP_SPRACHE == SP_IT) { reihe[0] = "it-IT"; reihe[1] = "en-GB"; reihe[2] = "en-US"; }
            else if (SP_SPRACHE == SP_AR) { reihe[0] = "ar-AE"; reihe[1] = "en-GB"; reihe[2] = "en-US"; }   /* NEU 1.9 */
            else if (SP_SPRACHE == SP_RU) { reihe[0] = "ru-RU"; reihe[1] = "en-GB"; reihe[2] = "en-US"; }
            else if (SP_SPRACHE == SP_PL) { reihe[0] = "pl-PL"; reihe[1] = "en-GB"; reihe[2] = "en-US"; }
            else if (SP_SPRACHE == SP_TR) { reihe[0] = "tr-TR"; reihe[1] = "en-GB"; reihe[2] = "en-US"; }
            else if (SP_EN) { reihe[0] = "en-US"; reihe[1] = "en-GB"; reihe[2] = "de-DE"; }
            else { reihe[0] = "de-DE"; reihe[1] = "en-US"; reihe[2] = "en-GB"; }
            reihe[3] = str_json(a, hole_ci(lp, "defaultLanguage"));
            for (int i = 0; i < 4; i++) {
                const char *s = reihe[i];
                if (s[0] == 0) continue;
                cJSON *sp = hole_ci(lp, s);
                if (sp && str_json(a, hole_ci(sp, "titleName"))[0]) { const char *r = str_json(a, hole_ci(sp, "titleName")); cJSON_Delete(o); return r; }
            }
        }
        cJSON_Delete(o);
    }
    if (!roh) return "";
    htreffer m = h_mt(a, t, "\"titleName\"\\s*:\\s*\"([^\"]*)\"");
    if (m.ok) return m.gr[1];
    return "";
}

/* param.sfo (PS4-Format) lesen */
typedef struct { bool zahl; uint32_t u; const char *s; } sfowert;
static uint32_t u32(const unsigned char *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); }
static uint16_t u16(const unsigned char *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
mtab kern_sfo_lesen(arena *a, const unsigned char *b, size_t n)
{
    mtab h = mt_neu(true);
    if (b == NULL || n < 20 || b[0] != 0 || b[1] != 0x50 || b[2] != 0x53 || b[3] != 0x46) return h;
    /* in C# fängt try/catch jeden Lesefehler ab - hier: bei jedem Zugriff außerhalb aufhören */
    uint32_t keyTab = u32(b + 8), datTab = u32(b + 12), anz = u32(b + 16);
    for (uint32_t i = 0; i < anz && i < 200; i++) {
        size_t e = 20 + 16 * (size_t)i;
        if (e + 16 > n) break;
        uint16_t kOff = u16(b + e), fmt = u16(b + e + 2);
        uint32_t len = u32(b + e + 4), dOff = u32(b + e + 12);
        size_t ks = (size_t)keyTab + kOff;
        if (ks > n) break;                                   /* Array.IndexOf: Start außerhalb -> Ausnahme */
        size_t ke = ks; while (ke < n && b[ke] != 0) ke++;
        if (ke >= n) continue;                               /* kein Nullbyte -> ke < 0 -> continue */
        char *key = a_kopie_n(a, (const char *)b + ks, ke - ks);
        for (char *c = key; *c; c++) if ((unsigned char)*c > 0x7F) *c = '?';   /* Encoding.ASCII */
        size_t ds = (size_t)datTab + dOff;
        sfowert *w = a_hole(a, sizeof *w);
        if (fmt == 0x0404 && len >= 4) {
            if (ds + 4 > n) break;
            w->zahl = true; w->u = u32(b + ds);
        } else {
            if (ds > n || (size_t)len > n - ds) break;
            /* GetString(b, ds, len).TrimEnd('\0'): Nullbytes am Ende weg, Nullbytes mittendrin
             * bleiben in .NET erhalten - hier als \x01 (siehe s_text) */
            size_t l = len; while (l > 0 && b[ds + l - 1] == 0) l--;
            char *k = a_kopie_n(a, (const char *)b + ds, l);
            for (size_t i = 0; i < l; i++) if (k[i] == 0) k[i] = 1;
            w->s = h_net_text(a, k);
        }
        mt_setze(a, &h, key, w);
    }
    return h;
}
static const char *str_sfo(arena *a, const sfowert *w) { if (!w) return ""; return w->zahl ? a_fmt(a, "%u", w->u) : w->s; }
const char *kern_sfo_wert(arena *a, const mtab *h, const char *schluessel) { return mt_hat(h, schluessel) ? str_sfo(a, mt_hole(h, schluessel)) : ""; }   /* NEU 1.0.7 (kern_ps4.c) */
/* F-066 (30.12.2026, aus der Rückmeldung #3494: russische Konsole, Name der PKG auf Deutsch): Reihenfolge der Namen in einer param.sfo nach der
 * gewählten Sprache, wie bei param.json (kern_json_titel); bis 1.9 stand für alle zuerst Deutsch. Nummern = Sprachen der PS4 (04 Deutsch, 01 Englisch
 * (US), 18 Englisch (UK), 03/20 Spanisch, 07/17 Portugiesisch, 02/22 Französisch, 05 Italienisch, 21 Arabisch, 08 Russisch, 16 Polnisch, 19 Türkisch) */
const char *kern_sfo_titel_feld(int i)
{
    const char *a, *b;
    switch (SP_SPRACHE) {
        case SP_ES: a = "TITLE_03"; b = "TITLE_20"; break;
        case SP_PT: a = "TITLE_17"; b = "TITLE_07"; break;
        case SP_FR: a = "TITLE_02"; b = "TITLE_22"; break;
        case SP_IT: a = "TITLE_05"; b = "TITLE_18"; break;
        case SP_AR: a = "TITLE_21"; b = "TITLE_18"; break;
        case SP_RU: a = "TITLE_08"; b = "TITLE_18"; break;
        case SP_PL: a = "TITLE_16"; b = "TITLE_18"; break;
        case SP_TR: a = "TITLE_19"; b = "TITLE_18"; break;
        default:    a = SP_EN ? "TITLE_01" : "TITLE_04"; b = SP_EN ? "TITLE_18" : "TITLE_01"; break;
    }
    return i == 0 ? a : i == 1 ? b : i == 2 ? "TITLE_01" : i == 3 ? "TITLE" : NULL;
}
const char *kern_sfo_titel(arena *a, const mtab *h)
{
    const char *k;
    for (int i = 0; (k = kern_sfo_titel_feld(i)) != NULL; i++) if (mt_hat(h, k) && str_sfo(a, mt_hole(h, k))[0]) return str_sfo(a, mt_hole(h, k));
    return "";
}
static mtab sfo_von(kern *k, const char *pfad)
{
    const unsigned char *d; size_t n;
    if (!s_bytes(k->S, pfad, &d, &n)) return kern_sfo_lesen(A, NULL, 0);
    return kern_sfo_lesen(A, d, n);
}

typedef struct { const char *T; const char *Roh; int Art; } titelinfo;
/* NEU 1.0.7: Spiel oder App? PS5 param.json "applicationCategoryType": 0 = Spiel, 65536/65792 = Medien-App;
 * PS4 param.sfo CATEGORY: "gd" = Spiel, "gdc"/"gde"/"gdk" = App (PS5/PS4 Dev Wiki, 31.10.2026). Alles andere: unbekannt -> bleibt Spiel. */
static int art_json(kern *k, const char *t)
{
    htreffer m = h_mt(A, t, "\"applicationCategoryType\"\\s*:\\s*(\\d+)");
    if (!m.ok) return 0;
    long v = strtol(m.gr[1], NULL, 10);
    return v == 0 ? 1 : (v >= 65536 && v < 131072) ? 2 : 0;   /* F-067 (.24 30.12.2026): 65536, 65792 und 66048 (Twitch, Joyn) sind Medien-Apps - alles mit 0x0001 vorne */
}
static int art_sfo(const mtab *h)
{
    const sfowert *w = mt_hole(h, "CATEGORY");
    if (!w || w->zahl || !w->s) return 0;
    if (!strcmp(w->s, "gd")) return 1;
    return (!strcmp(w->s, "gdc") || !strcmp(w->s, "gde") || !strcmp(w->s, "gdk")) ? 2 : 0;
}
static const char *app_titel_lesen(kern *k, const char *id)
{
    k->APP_ROH = ""; k->APP_ART = 0;
    const char *jd[3] = { VERB(A, "/user/appmeta/", id, "/param.json"), VERB(A, "/user/app/", id, "/sce_sys/param.json"), VERB(A, SYS_META "/", id, "/param.json") };
    for (int i = 0; i < 3; i++) {
        const char *t = h_ohne_bom(s_text(k->S, jd[i]));
        if (!h_m(t, "titleName")) continue;
        k->APP_ROH = t; k->APP_ART = art_json(k, t);
        const char *n = kern_json_titel(A, t);
        if (n[0]) return n;
    }
    /* PS4-Spiele haben statt param.json eine param.sfo */
    const char *sd[3] = { VERB(A, "/user/appmeta/", id, "/param.sfo"), VERB(A, "/user/app/", id, "/sce_sys/param.sfo"), VERB(A, SYS_META "/", id, "/param.sfo") };
    for (int i = 0; i < 3; i++) {
        mtab h = sfo_von(k, sd[i]);
        const char *n = kern_sfo_titel(A, &h);
        if (n[0]) { k->APP_ROH = n; k->APP_ART = art_sfo(&h); return n; }
    }
    /* NEU 1.3 (da_Chris86 21.11.2026, PS5-Test DRIVECLUB: Dateien an Sony vorbei gelöscht -> "unbekannter Name", obwohl Sonys Titel-Liste
     * "DRIVECLUB" führt; ebenso Meldung #87 und Issue #5 mit Sekiro): zuletzt der Name aus Sonys Titel-Liste (app.db) */
    return kern_appdb_name(k, id);
}
/* Name für einen Titel ohne eigene Angaben: Sonys Bibliothek (NEU 2.1), dann die Namensliste (NEU 1.8), sonst "unbekannter Name" */
static const char *titel_sonst(kern *k, const char *x)
{
    const char *t = kern_bibliothek_name(k, x);
    if (!t[0]) t = kern_titel_liste(A, x);
    return t[0] ? t : T("unbekannter Name", "unknown name");
}
/* 1.9 (21.12.2026): zwei Namen gleich - ohne Groß/klein, Leerzeichen und Zeichen wie ™ ® © : - .
 * Prüfung 716 P3-5: Nicht-lateinische Zeichen (japanisch, kyrillisch, arabisch ...) zählen mit - vorher fielen sie weg, und
 * "信長の野望・大志 with パワーアップキット" galt als gleich mit "信長の野望・新生 with パワーアップキット" (beide "with"). */
static bool titel_weg(const unsigned char *p, int *n)   /* Zeichen, das beim Vergleich nicht zählt; *n = Länge in Bytes */
{
    if (p[0] < 0x80) { *n = 1; return !((p[0] >= '0' && p[0] <= '9') || (p[0] >= 'a' && p[0] <= 'z') || (p[0] >= 'A' && p[0] <= 'Z')); }
    if (p[0] == 0xC2 && (p[1] == 0xAE || p[1] == 0xA9 || p[1] == 0xA0)) { *n = 2; return true; }   /* ® © geschütztes Leerzeichen */
    if (p[0] == 0xE2 && p[1] == 0x84 && p[2] == 0xA2) { *n = 3; return true; }                    /* ™ */
    /* Prüfung 717 P3-5: typografische Satzzeichen wie ASCII-Satzzeichen - ’ ‘ “ ” – — … und die übrigen Zeichen U+2000-U+206F,
     * Ideogramm-Leerzeichen und 、。「」 (U+3000-U+300F), ・ (U+30FB), breite Satzzeichen ！ ： ＆ usw. (U+FF01-U+FF0F, U+FF1A-U+FF20) */
    if (p[0] == 0xE2 && (p[1] == 0x80 || p[1] == 0x81) && p[2] >= 0x80 && p[2] <= 0xBF && (p[1] == 0x80 || p[2] <= 0xAF)) { *n = 3; return true; }
    if (p[0] == 0xE3 && p[1] == 0x80 && p[2] >= 0x80 && p[2] <= 0x8F) { *n = 3; return true; }
    if (p[0] == 0xE3 && p[1] == 0x83 && p[2] == 0xBB) { *n = 3; return true; }
    if (p[0] == 0xEF && p[1] == 0xBC && ((p[2] >= 0x81 && p[2] <= 0x8F) || (p[2] >= 0x9A && p[2] <= 0xA0))) { *n = 3; return true; }
    *n = 1; return false;
}
static bool titel_gleich(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b; int n, gezaehlt = 0;
    for (;;) {
        while (*x && titel_weg(x, &n)) x += n;
        while (*y && titel_weg(y, &n)) y += n;
        if (!*x || !*y) return *x || *y ? false : gezaehlt > 0 ? true : !strcmp(a, b);   /* nur Zeichen wie "-" oder "™": genau gleich */
        unsigned char c = *x, d = *y; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32;
        if (c != d) return false;
        x++; y++; gezaehlt++;
    }
}
bool kern_titel_gleich(const char *a, const char *b) { return titel_gleich(a, b); }   /* Prüfung 716 P3-8: für test_titel */
static const char *app_titel(kern *k, const char *id)            /* AppTitel */
{
    titelinfo *c = mt_hole(&k->TITEL_CACHE, id);
    if (c) { k->APP_ROH = c->Roh; k->APP_ART = c->Art; return c->T; }
    const char *t = app_titel_lesen(k, id);
    c = a_hole(A, sizeof *c); c->T = t; c->Roh = k->APP_ROH; c->Art = k->APP_ART;
    mt_setze(A, &k->TITEL_CACHE, id, c);
    return t;
}
/* MitName: hängt bei Ordnern, die nach einer Spiel-ID benannt sind, den Namen an.
 * NEU 1.0.7 (PS5-Test 02.11.2026, da_Chris86: "Wenn das Spiel nicht mehr da ist, dann ist alles ... nur noch mit der ID gekennzeichnet"):
 * auch Reste deinstallierter Spiele und Apps bekommen ihren Namen - aber nur aus Metadaten (name_belegt). Gibt es keinen Beleg, steht
 * ausdrücklich "Spiel/App unbekannt" da. art: 0 eigene Angaben, 1 gehört laut Metadaten zu einem installierten Spiel, 2 nicht mehr
 * installiert - Name aus verbliebenen Angaben, 3 unbekannt. */
static const char *name_belegt(kern *k, const char *id, int *art);
static const char *name_belegt_spst(kern *k, const char *id, int *art);
/* NEU 1.0.8 (PS5-Test 07.11.2026, L.A. Noire): name_belegt/name_belegt_spst sagen hier, ob "unbekannt" von einem Widerspruch kommt (dann
 * bleibt es dabei) oder nur daher, dass beim Anlegen des Eintrags noch kein Beleg da war. Nur solche Kennungen kommen nach NAMEN_OFFEN -
 * namen_nachtragen trägt nach der Suche den Namen ein, wenn eine PKG-Datei ihn belegt (die PKG-Dateien werden erst später gefunden). */
static bool nb_widerspruch;
static void offen_merken(kern *k, const char *id)
{
    if (!id || !id[0]) return;
    /* Codex-Prüfung 108 (P2): Widerspruch bei EINEM Eintrag (z. B. Spielstand mit zwei INSTALL_DIR_SAVEDATA-Belegen) - dann wird für diese
     * Kennung nirgends nachgetragen (2), auch nicht bei einer Aufnahme derselben Kennung ohne Beleg */
    if (nb_widerspruch) { mt_setze(A, &k->NAMEN_OFFEN, a_kopie(A, id), (void *)2); return; }
    if (!mt_hat(&k->NAMEN_OFFEN, id)) mt_setze(A, &k->NAMEN_OFFEN, a_kopie(A, id), (void *)1);
}
static const char *mit_name_art(kern *k, const char *x, bool spst)
{
    htreffer m = h_mt(A, x, "^([A-Z]{4}\\d{5})");
    if (!m.ok) return x;
    if (!strcmp(m.gr[1], "PSCL00001") || !strcmp(m.gr[1], "PSCL00002")) return VERB(A, x, " (PS5 Cleanup)");   /* NEU 1.8 (Konsolentest .102 13.12.2026): die eigene Oberfläche/App nicht "Spiel/App unbekannt" */
    int art = 3;
    const char *t = spst ? name_belegt_spst(k, m.gr[1], &art) : name_belegt(k, m.gr[1], &art);
    if (art <= 1) return VERB(A, x, " (", t, ")");
    if (art == 2) return VERB(A, x, " (", t, T(", nicht mehr auf der Konsole)", ", no longer on the console)"));
    offen_merken(k, m.gr[1]);
    { const char *tl = kern_titel_liste(A, m.gr[1]); if (tl[0]) return VERB(A, x, " (", tl, T(", nicht mehr auf der Konsole)", ", no longer on the console)")); }   /* NEU 1.8: Namensliste */
    return VERB(A, x, " (", T("Spiel/App unbekannt", "game/app unknown"), ")");
}
static const char *mit_name(kern *k, const char *x) { return mit_name_art(k, x, false); }
static const char *mit_name_spst(kern *k, const char *x) { return mit_name_art(k, x, true); }   /* Spielstände: auch INSTALL_DIR_SAVEDATA */
/* wie mit_name, aber ohne den Zusatz "nicht mehr auf der Konsole" (für Texte, die das schon selbst sagen) */
static const char *mit_name_kurz(kern *k, const char *x)
{
    htreffer m = h_mt(A, x, "^([A-Z]{4}\\d{5})");
    if (!m.ok) return mit_name(k, x);
    if (!strcmp(m.gr[1], "PSCL00001") || !strcmp(m.gr[1], "PSCL00002")) return VERB(A, x, " (PS5 Cleanup)");   /* NEU 1.8 (Konsolentest .102 13.12.2026): die eigene Oberfläche/App nicht "Spiel/App unbekannt" */
    int art = 3;
    const char *t = name_belegt(k, m.gr[1], &art);
    if (art <= 2) return VERB(A, x, " (", t, ")");
    offen_merken(k, m.gr[1]);
    { const char *tl = kern_titel_liste(A, m.gr[1]); if (tl[0]) return VERB(A, x, " (", tl, ")"); }   /* NEU 1.8: Namensliste */
    return VERB(A, x, " (", T("Spiel/App unbekannt", "game/app unknown"), ")");
}
/* NEU 1.0.8 (PS5-Test 07.11.2026 16:31, da_Chris86: "bei den PS4-Spielen sind die Bilder und die Beschriftung da, bei den PS5-Spielen
 * nicht"): Eine PS5-Trophäen-Liste (/user/trophy2/nobackup/conf/<NPWR>/TROPHY.UCP) trägt den Namen des Spiels selbst, offen lesbar.
 * Aufbau wie TROPHY.TRP: Kopf 0x60 Byte (Kennung B2 28 C6 0A, Gesamtlänge, Zahl der Einträge, Eintragsgröße 0x40), dann je Eintrag
 * Name (32 Byte), Anfang, Länge; darin tropmeta_<Sprache>.json mit "trophyNpCommId" und "metadata":{"titleMetadata":{"name":...}}
 * (auf da_Chris86s PS5 nachgesehen: NPWR23378_00 "Marvel's Spider-Man 2", NPWR21647_00 "Grand Theft Auto V"). Das ist Sonys eigene Angabe
 * zu genau dieser Liste - ein Beleg, kein Raten. Nur lesen: Kopf, Tabelle (höchstens 4096 Einträge = 256 KB) und eine JSON-Datei
 * (höchstens 256 KB); passt etwas nicht (andere Kennung, kaputt, zu groß, nicht lesbar), gibt es keinen Namen - wie bisher. */
#define UCP_EINTRAEGE_MAX 4096
#define UCP_JSON_MAX (256 * 1024)
static int net_laenge(const char *s);   /* steht weiter unten */
static uint32_t ucp_be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3]; }
static unsigned long long ucp_be64(const unsigned char *p) { return (unsigned long long)ucp_be32(p) << 32 | ucp_be32(p + 4); }
static const char *ucp_lesen(kern *k, arena *t, const char *npwr)
{
    const char *p = VERB(t, "/user/trophy2/nobackup/conf/", npwr, "/TROPHY.UCP");
    unsigned char kopf[0x60]; size_t len = 0;
    if (!s_lies_ab(k->S, p, 0, sizeof kopf, kopf, &len) || len != sizeof kopf) return "";
    if (memcmp(kopf, "\xB2\x28\xC6\x0A", 4) != 0 || ucp_be32(kopf + 0x14) != 0x40) return "";
    unsigned long long gesamt = ucp_be64(kopf + 0x08);
    uint32_t anz = ucp_be32(kopf + 0x10);
    if (anz == 0 || anz > UCP_EINTRAEGE_MAX || gesamt < 0x60 + (unsigned long long)anz * 0x40) return "";
    size_t tl = (size_t)anz * 0x40;
    unsigned char *tab = a_hole(t, tl);
    if (!s_lies_ab(k->S, p, 0x60, tl, tab, &len) || len != tl) return "";
    const char *wunsch[3] = { T("tropmeta_de-DE.json", "tropmeta_en-US.json"), "tropmeta_en-US.json", "tropmeta_en-GB.json" };
    int beste = 99; unsigned long long ab = 0, lg = 0;
    for (uint32_t i = 0; i < anz; i++) {
        const unsigned char *e = tab + (size_t)i * 0x40;
        char name[33]; memcpy(name, e, 32); name[32] = 0;
        int rang = -1;
        for (int w = 0; w < 3; w++) if (!strcmp(name, wunsch[w])) { rang = w; break; }
        if (rang < 0 && !strncmp(name, "tropmeta_", 9) && h_m(name, "\\.json$")) rang = 3;
        if (rang < 0 || rang >= beste) continue;
        beste = rang; ab = ucp_be64(e + 32); lg = ucp_be64(e + 40);
    }
    if (beste == 99 || lg < 2 || lg > UCP_JSON_MAX || ab < 0x60 || ab > gesamt || lg > gesamt - ab || ab > (unsigned long long)INT64_MAX) return "";
    unsigned char *j = a_hole(t, (size_t)lg + 1);
    if (!s_lies_ab(k->S, p, (long long)ab, (size_t)lg, j, &len) || len != (size_t)lg || memchr(j, 0, (size_t)lg)) return "";
    j[lg] = 0;
    cJSON *o = cJSON_ParseWithOpts(h_ohne_bom((const char *)j), NULL, true);
    if (!o) return "";
    const char *r = "";
    cJSON *id = hole_ci(o, "trophyNpCommId"), *md = hole_ci(o, "metadata"), *tm = md ? hole_ci(md, "titleMetadata") : NULL, *nm = tm ? hole_ci(tm, "name") : NULL;
    if (cJSON_IsString(id) && id->valuestring && h_gleich(id->valuestring, npwr) && cJSON_IsString(nm) && nm->valuestring) {
        const char *n = h_trim(t, nm->valuestring);
        if (net_laenge(n) >= 1 && net_laenge(n) <= 100 && !h_m(n, "[\\x00-\\x1f]")) r = a_kopie(A, n);
    }
    cJSON_Delete(o);
    return r;
}
static const char *ucp_titel(kern *k, const char *npwr)
{
    if (!h_m(npwr, "^NPWR\\d{5}_\\d{2}$")) return "";
    if (mt_hat(&k->NPWR_UCP, npwr)) return (const char *)mt_hole(&k->NPWR_UCP, npwr);
    arena *volatile t = arena_neu();
    const char *volatile r = "";
    VERSUCHE { r = ucp_lesen(k, t, npwr); }
    FANGE { arena_frei(t); t = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = ""; } ENDE_VERSUCHE;
    if (t) arena_frei(t);
    mt_setze(A, &k->NPWR_UCP, a_kopie(A, npwr), (void *)r);
    return r;
}
static const char *trophaen_name(kern *k, const char *npwr)
{
    const char *n = mt_hole(&k->NPWR_NAMEN, npwr);
    if (mt_hat(&k->NPWR_NAMEN, npwr) && n && n[0]) return VERB(A, n, " (", npwr, ")");
    if (mt_hat(&k->NPWR_GALERIE, npwr)) return VERB(A, (const char *)mt_hole(&k->NPWR_GALERIE, npwr), " (", npwr, ")");
    const char *u = ucp_titel(k, npwr);   /* NEU 1.0.8: Name aus der PS5-Trophäen-Liste selbst */
    if (u[0]) return VERB(A, u, " (", npwr, ")");
    if (mt_hat(&k->PROT_NPWR, npwr)) return VERB(A, (const char *)mt_hole(&k->PROT_NPWR, npwr), " (", npwr, ")");   /* NEU 1.0.8: früheres Protokoll */
    if (!mt_hat(&k->NPWR_OFFEN, npwr)) mt_setze(A, &k->NPWR_OFFEN, a_kopie(A, npwr), (void *)1);   /* NEU 1.0.8: namen_nachtragen */
    return VERB(A, npwr, " (", T("Spiel/App unbekannt", "game/app unknown"), ")");   /* NEU 1.0.7: unbekannte Zuordnung ausdrücklich nennen */
}
static const char *trophaen_weg(kern *k, const char *npwr) { return mt_hat(&k->NPWR_NAMEN, npwr) ? "" : T(" - Spiel nicht mehr auf der Konsole", " - game no longer on the console"); }
/* NEU 1.0.8 (PS5-Test 07.11.2026 17:31, NPWR09412_00_BK): eine Kopie des Trophäen-Fortschritts - der Ordner heißt wie die Liste, mit einer
 * Endung (auf da_Chris86s PS5 entstanden um 15:46, in derselben Minute wie der neue Ordner NPWR09412_00, als Red Dead Redemption 2 wieder
 * installiert wurde - vermutlich legt die PS5 dabei den alten Fortschritt beiseite). Name, Zuordnung und Zustand kommen von der Liste
 * ohne Endung; die Zeile sagt "Kopie" (kern_art.c). */
static const char *npwr_basis(kern *k, const char *x)
{
    htreffer m = h_mt(A, x, "(?-i)^(NPWR\\d{5}_\\d{2})_[A-Za-z0-9]{1,16}$");
    return m.ok ? m.gr[1] : x;
}
static const char *npwr_kopie(kern *k, const char *x, const char *xb) { return strcmp(x, xb) ? VERB(A, T("  [Kopie: ", "  [copy: "), x, "]") : ""; }

#define MEDIEN "\\.(jxr|jpe?g|png|mp4|webm|mov)$"
static int zaehle_medien(kern *k, const char *p)
{
    int n = 0;
    dliste *l = s_liste(k->S, p, false);
    if (!l) return 0;
    for (int i = 0; i < l->n; i++) {
        datei *e = &l->e[i];
        if (e->ist_ordner) {
            dliste *u = s_liste(k->S, VERB(A, p, "/", e->name), false);
            if (u) for (int j = 0; j < u->n; j++) if (!u->e[j].ist_ordner && h_m(u->e[j].name, MEDIEN)) n++;
        }
        else if (h_m(e->name, MEDIEN)) n++;
    }
    return n;
}
/* string.Length in .NET = UTF-16-Einheiten */
static int net_laenge(const char *s)
{
    int n = 0; const unsigned char *p = (const unsigned char *)s;
    while (*p) { uint32_t c = utf8_naechstes(&p); n += c >= 0x10000 ? 2 : 1; }
    return n;
}
/* Spielname aus der Begleitdatei (.dat) einer Aufnahme - NEU 1.0.7 aus galerie_name herausgelöst (auch für Spielstände, Lizenzen ...).
 * Sony schreibt beim Aufnehmen den Spielnamen hinein - ein Beleg aus Metadaten. "" = keiner. */
static const char *galerie_dat_name(kern *k, const char *id, const sliste *ordner)
{
    if (!mt_hat(&k->GALERIE_NAMEN, id)) {
        mt_setze(A, &k->GALERIE_NAMEN, id, (void *)"");
        bool fertig = false;
        for (int oi = 0; ordner && oi < ordner->n && !fertig; oi++) {
            const char *o = ordner->e[oi];
            dliste *l1 = s_liste(k->S, o, false); if (!l1) continue;
            for (int i = 0; i < l1->n && !fertig; i++) {
                datei *e = &l1->e[i];
                if (!e->ist_ordner) continue;
                dliste *l2 = s_liste(k->S, VERB(A, o, "/", e->name), false); if (!l2) continue;
                for (int j = 0; j < l2->n; j++) {
                    datei *d = &l2->e[j];
                    if (d->ist_ordner || !h_like(d->name, "*.dat")) continue;
                    const unsigned char *b; size_t bn;
                    if (!s_bytes(k->S, VERB(A, o, "/", e->name, "/", d->name), &b, &bn) || bn < 8) continue;
                    /* nach dem 8-Byte-Kopf: erster Klartext bis zum nächsten Nullbyte = Spielname */
                    size_t start = 8; while (start < bn && b[start] < 32) start++;
                    if (start >= bn) continue;
                    size_t ende = start; while (ende < bn && b[ende] != 0) ende++;
                    const char *roh = h_net_text(A, a_kopie_n(A, (const char *)b + start, ende - start));
                    const char *t = h_trim(A, h_r(A, roh, "_\\d{14}.*$", ""));
                    int tl = net_laenge(t);
                    if (tl < 2 || tl > 100) continue;
                    mt_setze(A, &k->GALERIE_NAMEN, id, (void *)t);
                    /* Begleitdatei .ext nennt die Trophäen-Kennung -> Name auch für Bereich 3 */
                    const char *ext = s_text(k->S, VERB(A, o, "/", e->name, "/", h_r(A, d->name, "\\.dat$", ".ext")));
                    htreffer nm = h_mt(A, ext, "NPWR\\d{5}_\\d{2}");
                    if (nm.ok) mt_setze(A, &k->NPWR_GALERIE, nm.wert, (void *)t);
                    fertig = true;
                    break;
                }
            }
        }
    }
    const char *g = mt_hole(&k->GALERIE_NAMEN, id);
    return g ? g : "";
}
/* GalerieName: erst die Kachel-Infos, sonst die Begleitdatei (.dat) einer Aufnahme */
static const char *galerie_name(kern *k, const char *id, const sliste *ordner)
{
    if (h_like(id, "NPXS*")) return VERB(A, T("Systemmenü (", "System menu ("), id, ")");
    /* NEU 1.0.8 (F4, da_Chris86s Bilder vom 04.11.2026): Aufnahmen, die während PS5 Cleanup lief, gehören zu dessen Startordner PSCL00002
     * (bis 1.0.7: "Aufnahmen von 20261104175554 (PSCL00002, Spiel nicht mehr auf der Konsole)") */
    if ((!strcmp(id, "PSCL00002") || !strcmp(id, "PSCL00001"))) return VERB(A, "PS5 Cleanup (", id, ")");
    /* NEU 1.0.7 (PS5-Test 02.11.2026): Name und Zuordnung nur aus Metadaten (name_belegt) - bis 1.0.10 danach noch der Weg über den
     * Ordnernamen und die Begleitdatei (nur im Vergleichsmodus 1.0.6 der Tests erreichbar, NEU 1.1 entfernt) */
    (void)ordner;
    int art = 3;
    const char *t = name_belegt(k, id, &art);
    if (art <= 1) return VERB(A, t, " (", id, ")");
    if (art == 2) return VERB(A, t, " (", id, T(", Spiel nicht mehr auf der Konsole)", ", game no longer on the console)"));
    offen_merken(k, id);   /* NEU 1.0.8: namen_nachtragen */
    return VERB(A, id, T(" (Spiel nicht mehr auf der Konsole, Spiel/App unbekannt)", " (game no longer on the console, game/app unknown)"));
}

