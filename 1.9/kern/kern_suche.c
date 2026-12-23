/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE)
 *
 * kern_suche.c - die Suche, 1:1 aus Suche.cs (1.0.5):
 * Namen lesen (param.json/param.sfo, Galerie, Trophäen), Einträge merken,
 * ShadowMount-Quellen, M.2 aufklappen, SucheFunde.
 * Muster und Texte sind wörtlich übernommen; jede Funktion trägt den Namen
 * der C#-Methode.
 */
#include "kern.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* NEU 1.8: strncasecmp */
#include <stdint.h>
#include <ctype.h>
#include <time.h>   /* NEU 1.5 (#812): clock_gettime */

#define A (k->a)
static void usb_app_teile(kern *k);   /* NEU 1.4 - siehe unten */
static sliste L1(arena *a, const char *x) { sliste l = {0}; sl_add(a, &l, x); return l; }
static bool sl_enthaelt(const sliste *l, const char *s) { for (int i = 0; i < l->n; i++) if (strcmp(l->e[i], s) == 0) return true; return false; }  /* List.Contains (ordinal) */
static const char *zahl(arena *a, long long n) { return a_fmt(a, "%lld", n); }

/* NEU 1.0.7: Anzeige-Reihenfolge - Apps direkt nach Spielen, Jailbreak zuletzt */
static const int ALLE_KAT_107[KAT_ANZ] = { 1, 6, 2, 3, 4, 5, 7 };
const int *kern_alle_kat(void) { return ALLE_KAT_107; }

/* NEU 1.0.6 (da_Chris86 28.10.2026): Speicherorte - steht vorne am Eintrag, die Bereiche sind danach sortiert */
int kern_pfad_ort(const char *p)
{
    if (!p) return ORT_INTERN;
    if (!strncmp(p, M2 "/", strlen(M2) + 1) || !strcmp(p, M2)) return ORT_M2;
    if (!strncmp(p, USB_ERW "/", strlen(USB_ERW) + 1) || !strcmp(p, USB_ERW)) return ORT_ERW;
    if (!strncmp(p, "/mnt/usb", 8)) return ORT_USB_LAUFWERK;
    return ORT_INTERN;
}
const char *kern_ort_vorsatz(int ort)
{
    /* da_Chris86 03.11.2026 06:28: erweiterter Speicher (USB-Festplatte für Spiele) und USB-Stick (Dateien) klar trennen */
    switch (ort) { case ORT_M2: return "M.2 – "; case ORT_ERW: return T("Erweiterter Speicher – ", "Extended storage – ");
                   case ORT_USB_LAUFWERK: return (T("USB-Laufwerk – ", "USB drive – ")); }   /* da_Chris86 03.11.2026 16:15: auch Festplatten */
    return "";
}
const char *kern_ort_name(int ort)
{
    switch (ort) { case ORT_M2: return T("M.2-SSD", "M.2 SSD");
                   case ORT_ERW: return (T("erweiterter Speicher (USB-Festplatte)", "extended storage (USB drive)"));
                   case ORT_USB_LAUFWERK: return (T("USB-Laufwerk", "USB drive")); }
    return T("interne SSD", "internal SSD");
}

const char *kern_kat_name(int k)
{
    switch (k) {
    case 1: return T("Spiele", "Games");
    case 2: return T("Spielstände", "Saved data");
    case 3: return T("Trophäen", "Trophies");
    case 4: return T("Bilder & Videos", "Photos & videos");
    case 5: return T("Sonstiges", "Other");
    case 6: return T("Apps", "Apps");
    case 7: return T("Jailbreak", "Jailbreak");
    }
    return "";
}
const char *kern_kat_info(int k)
{
    switch (k) {
    case 1: return T("Spiele samt Update und Zusatzinhalten – intern, auf der M.2 und auf dem erweiterten Speicher (USB-Festplatte). Der Ort steht vorne.", "Games with their update and add-ons – internal, on the M.2 and on the extended storage (USB drive). The location comes first.");
    case 2: return T("Spielstände auf der Konsole. Ohne eigene Sicherung endgültig weg.", "Saved data on the console. Without your own backup it is gone for good.");
    case 3: return T("Trophäen-Fortschritt und Trophäen-Listen. Nie mit dem PSN abgeglichene Trophäen sind endgültig weg.", "Trophy progress and trophy lists. Trophies never synced with PSN are gone for good.");
    case 4: return T("Screenshots und Videoclips, je Spiel mit Anzahl.", "Screenshots and video clips, per game with count.");
    case 5: return T("Was keinem Spiel und keiner App mehr gehört oder wo nicht sicher ist, wem es gehört: Updates und Zusatzinhalte ohne Spiel, Reste gelöschter Spiele, Fehlerberichte, temporäre Dateien, unbekannte Ordner.", "Whatever no longer belongs to a game or app, or where it is not certain who it belongs to: updates and add-ons without a game, leftovers of deleted games, error reports, temporary files, unknown folders.");
    case 6: return T("Normale Apps und Homebrew-Tools – Kachel und Daten zusammen, dazu ELF-Dateien aller Speicher.", "Regular apps and homebrew tools – tile and data together, plus ELF files on all storage.");
    case 7: return T("Nur, was dein Jailbreak zum Starten braucht. Nur einzeln wählbar, nie bei der vollständigen Bereinigung.", "Only what your jailbreak needs to start. Single selection only, never part of the full cleanup.");
    }
    return "";
}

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
const char *kern_json_titel(arena *a, const char *t0)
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
const char *kern_sfo_titel(arena *a, const mtab *h)
{
    const char *k[3] = { "TITLE_04", "TITLE_01", "TITLE" };
    for (int i = 0; i < 3; i++) if (mt_hat(h, k[i]) && str_sfo(a, mt_hole(h, k[i]))[0]) return str_sfo(a, mt_hole(h, k[i]));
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
    return v == 0 ? 1 : (v == 65536 || v == 65792) ? 2 : 0;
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
    /* NEU 1.0.8 (F4, Christians Bilder vom 04.11.2026): Aufnahmen, die während PS5 Cleanup lief, gehören zu dessen Startordner PSCL00002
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
static void verknuepfen(kern *k, mtab *ziel, const char *lid, const char *besitzer, const char *beleg)
{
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
 * verschwindet, alte Protokolle können fehlen - auf Christians Stick lagen um 18:40 nur noch zwei). Darum steht der Name dieses einen Spiels
 * fest im Programm - als letzter Beleg, nach allem, was die Konsole selbst sagt. Mit dem Namen findet die Zeile auch ihr Bild (Trophäen-Liste). */
static const char *fest_name(const char *id) { return id && !strcmp(id, "PPSA01325") ? "ASTRO's PLAYROOM" : ""; }
static const char *rest_name(kern *k, const char *id)
{
    if (mt_hat(&k->REST_NAMEN, id)) return mt_hole(&k->REST_NAMEN, id);
    id = a_kopie(A, id);
    mt_setze(A, &k->REST_NAMEN, id, (void *)"");
    const char *n = "";
    {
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
    if (!n[0]) n = fest_name(id);   /* NEU 1.3: zuletzt - Sonys vorinstalliertes Spiel */
    mt_setze(A, &k->REST_NAMEN, id, (void *)n);
    return n;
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
    if (t && t[0] && (!widerspruch || mt_hat(&k->INSTALLIERT, id))) { *art = 0; return t; }
    if (widerspruch) { nb_widerspruch = true; *art = 3; return ""; }
    const char *o = verk_inst(k, id);
    if (o) { *art = 1; return besitzer_name(k, o); }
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
/* 1.3 (PS5-Test Christian 21.11.2026: der Spielstand von ASTRO's PLAYROOM hieß um 15:22 noch richtig, um 15:46 "Spiel/App unbekannt" - das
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
            if (d->ist_ordner || d->ist_link || d->groesse <= 0 || d->groesse > PROT_GROESSE_MAX || !h_m(d->name, "(?i)^ps5cleanup_(protokoll|log)_.*\\.txt$")) continue;
            if (nd == cap) { cap = cap ? cap * 2 : 16; prot_dat *nn = a_hole(t, sizeof(prot_dat) * (size_t)cap); if (nd) memcpy(nn, da, sizeof(prot_dat) * (size_t)nd); da = nn; }
            da[nd++] = (prot_dat){ d->name, a_fmt(t, "%s/%s", orte[o], d->name), d->groesse };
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
                                         kern_groesse_text(A, pup->groesse), ").", was,
                                         T(" PS5 Cleanup löscht die Datei nicht. Löschen geht über Sonys eigenen Weg: Benachrichtigungen > OPTIONS > Löschen.",
                                           " PS5 Cleanup does not delete the file. To delete it, use Sony's own way: Notifications > OPTIONS > Delete.")));
    else if (tmp && !tmp->ist_ordner && !tmp->ist_link)
        sl_add(A, &k->SID_WARNUNG, VERB(A, T("ACHTUNG: Die PS5 lädt gerade ein Systemupdate herunter (/update/PS5UPDATE.PUP.net.temp, bisher ", "WARNING: The PS5 is downloading a system update right now (/update/PS5UPDATE.PUP.net.temp, so far "),
                                         kern_groesse_text(A, tmp->groesse), ").", was,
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
    k->VERKNUEPFT = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true); k->INSTALLIERT = mt_neu(true); k->SPIEL_DA = mt_neu(true);
    k->SID_KAPUTT = mt_neu(true); k->SID_GEZAEHLT = mt_neu(true); k->SID_WARNUNG = (sliste){0}; k->REST_NAMEN = mt_neu(true);
    SID_BEISPIEL = mt_neu(true);   /* NEU 1.8 (R4) */
    k->PROT_NAMEN = mt_neu(true); k->SPST_TITEL = mt_neu(true); k->PROT_NPWR = mt_neu(true);   /* NEU 1.0.8 */
    k->APPDB = mt_neu(true); k->APPDB_KACHEL = mt_neu(true); k->APPDB_ZEILEN = (sliste){0}; k->APPDB_RM[0] = 0;   /* NEU 1.0.10: Datenbank-Übersicht */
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

/* ---------------------------------------------------------------
 * Einträge merken
 * --------------------------------------------------------------- */
const char *kern_gesperrt_text(void) { return T("  [GESPERRT: Game Compressor arbeitet gerade daran]", "  [LOCKED: Game Compressor is working on it]"); }
/* NEU 1.1 (Sicherheitsprüfung Punkt 7) */
/* NEU 1.0.6: bekannte Jailbreak-Einstiege. da_Chris86 29.10.2026: NUR die Einstiege, mit denen der Jailbreak gestartet wird
 * (keine Jailbreak-Tools wie etaHEN, Payload Manager, Autoloader-Ordner, ELF-Dateien - die bleiben wie bisher):
 *   YouTube (Y2JB: PPSA01650/1/2), Netflix ('N Hack: PPSA01614/5/6), Lua-Jailbreak (remote_lua_loader: 18 Artemis-Spiele),
 *   PS2-Spielstand-Jailbreak (mast1c0re/Luac0re: Okage CUSA02199, Star Wars Racer Revenge CUSA03474/CUSA03492) - jeweils mit
 *   Spielstand; dazu der Browserspeicher (offline gespeicherter WebKit-Jailbreak). BD-JB läuft von der Disc - nichts auf der Konsole. */
#define JB_Y2JB "PPSA0165[0-2]"
#define JB_NETFLIX "PPSA0161[4-6]"
#define JB_LUA "CUSA(16074|17068|27389|27390|16229|19556|17112|17126|13303|13586|25179|25180|29745|29746|14324|11977|11481|17122|19555|09825)"
#define JB_PS2 "CUSA(02199|02282|03474|03492|07842|07992)"
/* NEU 1.0.6 (Recherche 29.10.2026 19:4x, da_Chris86: "alle Jailbreak-Varianten"): Ren'Py-Jailbreak yarpe (A Year of Springs,
 * Arcade Spirits) - Spiel + Spielstand; WebKit-Autoloader-Kacheln (itsPLK WKAL00001, Goldengames GGAU00001) - Kachel + Browserspeicher */
#define JB_YARPE "CUSA(30428|30429|30430|30431|32096|32097)|PPSA(06409|06410)"
#define JB_WEBKIT "WKAL00001|WKAG00001|GGAU00001|LITE00001"   /* 1.0.6 Fix (Recherche 30.10.2026): + WKAG00001 = Yahballon JB_AUTOLOADER, Kachel "JAILBREAK ME" */
/* NEU 1.7 (Punkt 11, Quellcode github.com/Edigax/PS5-LiteJB gelesen 08.12.2026: include/litejb.h LITEJB_TITLE_ID "LITE00001",
 * assets/param.json.template deeplinkUri http://127.0.0.1:18182/app/index.html): PS5 LiteJB ist wie der WebKit-Autoloader eine Web-Kachel,
 * deren Offline-Seite im Browser-Zwischenspeicher liegt (Kachel + Browserspeicher), und lädt autoload.txt aus ps5_autoloader */
#define JB_LITEJB "LITE00001"
#define JB_IDS JB_Y2JB "|" JB_NETFLIX "|" JB_LUA "|" JB_PS2 "|" JB_YARPE "|" JB_WEBKIT
#define JB_MUSTER "^(/user/(app|appmeta|appmeta/addcont|appmeta/external/addcont|patch|addcont|download)|/system_data/priv/appmeta(/external)?|/mnt/ext[01]/user/(app|patch|addcont)|/user/home/[^/]+/savedata(_prospero)?)/(" JB_IDS ")(/|$)"
/* NEU 1.0.6 (Recherche 29.10.2026): der Offline-Jailbreak liegt im AppCache (appcache) UND in localStorage (local) - beide nötig */
#define JB_BROWSER "^/user/home/[^/]+/webkit/shell/(local|appcache)$"
/* Codex-Prüfung 36: Spiel-Abbild eines Einstiegs (z. B. "Raspberry Cube - CUSA16074.exfat"), auch als eigener Eintrag ohne Kachel */
#define JB_KENNUNG(x) "(^|[^A-Z0-9])(" x ")([^0-9]|$)"
#define JB_ABBILD "^(?=.*" JB_KENNUNG(JB_IDS) ").*\\.(?i:" ABBILD_ENDUNGEN ")$"
/* NEU 1.3 (Christian 21.11.2026: "als JB einstieg berücksichtigen?", "der JB-Einstieg ist immer noch nicht da"): WK Store (X-F1REBALL-X/wk-store,
 * Quellcode gelesen, auf Christians PS5 nachgesehen) macht aus der PS-Store-Kachel den Jailbreak-Start. Die Kachel selbst und Sonys Datenbank
 * fasst PS5 Cleanup nie an; auf der Konsole liegen dazu zwei eigene Ordner: /data/wkal (Programme für Neustart/Ausschalten/Ruhemodus, Kopie des
 * Browser-Zwischenspeichers - src/ps5_launcher.c, store/appcache_clean.c) und /data/autojb-store-only-backup (Kopie von Sonys App-Datenbank
 * vor dem Umbau - store/config.h BACKUP_DIR; nur die Restore-ELF braucht sie). Beide stehen unter "Jailbreak" im Block des Einstiegs, nur
 * einzeln wählbar, die vollständige Bereinigung fragt wie bei jedem Einstieg. */
#define JB_WKSTORE "^/user/data/(wkal|autojb-store-only-backup)$"
static bool jb_pfad(const char *p) { return h_m(p, JB_MUSTER) || h_m(p, JB_ABBILD) || h_m(p, JB_WKSTORE); }
bool kern_jb_abbild(const char *p) { return h_m(p, JB_ABBILD); }   /* Codex-Prüfung 37: für den Nachkommenschutz beim Löschen */
static bool ist_abbild(const char *p) { return h_m(p, "(?i)\\.(" ABBILD_ENDUNGEN ")$"); }
bool kern_jb_einstieg(const char *id) { return h_m(id, "^(" JB_IDS ")$"); }
/* NEU 1.0.6: zu welchem Jailbreak ein Pfad gehört - NULL = zu keinem */
const char *kern_jb_weg(const char *p)
{
    if (!p) return NULL;
    if (h_m(p, JB_BROWSER)) return T("WebKit-Jailbreak (Browser)", "WebKit jailbreak (browser)");
    if (h_m(p, JB_WKSTORE) || h_m(p, JB_WKSTORE_PROG)) return T("WK Store (PS-Store-Kachel)", "WK Store (PS Store tile)");   /* NEU 1.3 */
    if (h_m(p, JB_KENNUNG(JB_Y2JB))) return "Y2JB (YouTube)";
    if (h_m(p, JB_KENNUNG(JB_NETFLIX))) return T("Netflix-Jailbreak", "Netflix jailbreak");
    if (h_m(p, JB_KENNUNG(JB_LUA))) return T("Lua-Jailbreak", "Lua jailbreak");
    if (h_m(p, JB_KENNUNG(JB_PS2))) return T("PS2-Spielstand-Jailbreak", "PS2 save jailbreak");
    if (h_m(p, JB_KENNUNG(JB_YARPE))) return T("Ren'Py-Jailbreak (yarpe)", "Ren'Py jailbreak (yarpe)");
    if (h_m(p, JB_KENNUNG(JB_LITEJB))) return "PS5 LiteJB";   /* NEU 1.7 */
    if (h_m(p, JB_KENNUNG(JB_WEBKIT))) return "WebKit-Autoloader";
    return NULL;
}
const char *kern_jb_weg_eintrag(const eintrag *f)
{
    for (int j = 0; j < f->PfadeBasis.n; j++) { const char *w = kern_jb_weg(f->PfadeBasis.e[j]); if (w) return w; }
    for (int j = 0; j < f->Pfade.n; j++) { const char *w = kern_jb_weg(f->Pfade.e[j]); if (w) return w; }
    { const char *w = kern_jb_weg(f->TextBasis ? f->TextBasis : f->Text); if (w) return w; }   /* Codex-Prüfung 37: Spiel-Abbild, Kennung nur im Namen */
    return T("Jailbreak", "jailbreak");
}
/* NEU 1.1 (Anforderungen 27.10.2026): Jailbreak-Einstiege sind einzeln löschbar, die vollständige Bereinigung fragt nach.
 * NEU 1.0.6 (da_Chris86 29.10.2026): mit dem Namen des Jailbreaks */
static bool jb_wkstore(const eintrag *f) { return f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], JB_WKSTORE); }
static bool jb_wkprog(const eintrag *f) { return f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], JB_WKSTORE_PROG); }
static const char *jb_hinweis_innen(arena *a, const eintrag *f);
const char *kern_jb_hinweis(arena *a, const eintrag *f)
{
    const char *t = jb_hinweis_innen(a, f);
    return f->Bezug ? VERB(a, t, " ", f->Bezug) : t;   /* NEU 1.3: Zusammenhang mit einem anderen Eintrag (Elf Launcher) */
}
static const char *jb_hinweis_innen(arena *a, const eintrag *f)
{
    if (jb_wkprog(f))   /* NEU 1.3: die Programme, die WK Store einrichten bzw. wieder entfernen */
        return VERB(a, T("Gehört zum Jailbreak: ", "Belongs to the jailbreak: "), kern_jb_weg_eintrag(f),
                    T(". Nur einzeln wählbar. Mit diesem Programm wird WK Store eingerichtet oder wieder entfernt – du hast es selbst hochgeladen. Die vollständige Bereinigung lässt es liegen.",
                      ". Can only be selected individually. This program sets WK Store up or removes it again – you uploaded it yourself. The full cleanup leaves it in place."));
    if (jb_wkstore(f))   /* NEU 1.3: die Ordner von WK Store - der Start selbst steckt in der PS-Store-Kachel, die PS5 Cleanup nie anfasst */
        return VERB(a, T("Gehört zum Jailbreak: ", "Belongs to the jailbreak: "), kern_jb_weg_eintrag(f),
                    T(". Nur einzeln wählbar. WK Store hat diesen Ordner angelegt und nutzt ihn weiter. Die vollständige Bereinigung lässt ihn liegen.",
                      ". Can only be selected individually. WK Store created this folder and keeps using it. The full cleanup leaves it in place."));
    return VERB(a, T("Gehört zum Jailbreak: ", "Belongs to the jailbreak: "), kern_jb_weg_eintrag(f),
                /* NEU 1.4 (PS5-Prüfung 26.11.2026): ohne den Satz zur Folge - der steht unter "Danach"; sonst war der Kasten zu lang (abgeschnitten) */
                T(". Nur einzeln wählbar, die vollständige Bereinigung lässt es liegen.",
                  ". Can only be selected individually, the full cleanup leaves it in place."));
}
/* NEU 1.0.6 (da_Chris86 29.10.2026 07:28): Warnung beim Anwählen */
const char *kern_jb_warnung(arena *a, const eintrag *f)
{
    if (jb_wkprog(f))   /* NEU 1.3 */
        return VERB(a, T("ACHTUNG: Gehört zum Jailbreak „", "WARNING: belongs to the jailbreak \""), kern_jb_weg_eintrag(f),
                    T("“ – damit wird WK Store eingerichtet oder wieder entfernt.", "\" – WK Store is set up or removed with it."));
    if (jb_wkstore(f))   /* NEU 1.3 */
        return VERB(a, T("ACHTUNG: Gehört zum Jailbreak „", "WARNING: belongs to the jailbreak \""), kern_jb_weg_eintrag(f),
                    T("“ – WK Store nutzt diesen Ordner weiter.", "\" – WK Store keeps using this folder."));
    return VERB(a, T("ACHTUNG: Gehört zum Jailbreak „", "WARNING: belongs to the jailbreak \""), kern_jb_weg_eintrag(f),
                T("“ – wird es gelöscht, geht dieser Jailbreak nicht mehr.", "\" – if it is deleted, this jailbreak stops working."));
}
/* NEU 1.0.6 (da_Chris86 28.10.2026 23:16, erweitert 29.10.2026): Anzeige in der Konsole-Karte. Als eingerichtet gilt ein
 * Einstieg nur mit seinen Jailbreak-Daten: YouTube/Netflix mit /user/download/<Kennung> (bei Y2JB die download0.dat),
 * Lua- und PS2-Spielstand-Jailbreak mit dem Spielstand des Spiels. Der Browserspeicher kann einen offline gespeicherten
 * WebKit-Jailbreak enthalten - das ist nicht sicher erkennbar, deshalb nur ein Hinweis. Ein Jailbreak über eine Disc
 * hinterlässt nichts. Rückgabe: Namen der eingerichteten Einstiege (NULL = keiner); *warnung: was man dafür nicht löschen darf. */
/* NEU 1.0.7 (da_Chris86 03.11.2026): eingerichtete Jailbreak-Einstiege als Kürzel für die freiwillige QR-Rückmeldung -
 * nur feste Kürzel, keine Namen und keine Kennungen. "" = keiner erkannt. */
const char *kern_jailbreak_kuerzel(kern *k, arena *a)
{
    static const char *const KZ[] = { "y2jb", "netflix", "lua", "ps2", "renpy", "webkit" };
    static const char *const MU[] = { "/(" JB_Y2JB ")(/|$)", "/(" JB_NETFLIX ")(/|$)", "/(" JB_LUA ")(/|$)", "/(" JB_PS2 ")(/|$)", "/(" JB_YARPE ")(/|$)", "/(" JB_WEBKIT ")(/|$)" };
    bool da[6] = {0}, browser = false;
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (!f->Jailbreak) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            if (h_m(p, JB_BROWSER)) { browser = true; continue; }
            for (int x = 0; x < 6; x++) if (!da[x] && h_m(p, MU[x])) da[x] = true;
        }
    }
    const char *t = "";
    for (int x = 0; x < 6; x++) if (da[x]) t = VERB(a, t, t[0] ? "," : "", KZ[x]);
    if (k->BD_DISC) t = VERB(a, t, t[0] ? "," : "", "bd");
    if (browser) t = VERB(a, t, t[0] ? "," : "", "browser");
    return t;
}
const char *kern_jailbreak_erkannt(kern *k, arena *a, const char **warnung)
{
    *warnung = NULL;
    sliste ids = {0}, namen = {0};
    bool browser = false;
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (!f->Jailbreak) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            if (h_m(p, JB_BROWSER)) { browser = true; continue; }
            if (h_m(p, "^/user/data/wkal$")) { const char *wn = kern_jb_weg(p); if (wn && !sl_enthaelt(&namen, wn)) sl_add(a, &namen, wn); continue; }   /* NEU 1.3: WK Store */
            htreffer t = h_mt(a, p, "/(" JB_IDS ")(/|$)");
            if (!t.ok) continue;
            bool daten = (h_m(t.gr[1], "^(" JB_Y2JB "|" JB_NETFLIX ")$") && txt_beginnt(p, "/user/download/"))
                      || (h_m(t.gr[1], "^(" JB_LUA "|" JB_PS2 "|" JB_YARPE ")$") && h_m(p, "^/user/home/[^/]+/savedata(_prospero)?/"))
                      || (h_m(t.gr[1], "^(" JB_WEBKIT ")$") && txt_beginnt(p, "/user/app/"));   /* NEU 1.0.6: Autoloader-Kachel */
            if (!daten) continue;
            if (!sl_enthaelt(&ids, t.gr[1])) sl_add(a, &ids, t.gr[1]);
            const char *nm = kern_jb_weg(p);
            if (nm && !sl_enthaelt(&namen, nm)) sl_add(a, &namen, nm);
        }
    }
    /* betroffene Einträge je Bereich: „Name (Kennung)“ (unter „Bereich“) */
    sliste gruppen = {0};
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int kk = ALLE_KAT[ki];
        sliste eintraege = {0};
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            if (!f->Jailbreak || f->Kat != kk) continue;
            bool dabei = false;
            for (int j = 0; j < f->PfadeBasis.n && !dabei; j++) for (int x = 0; x < ids.n && !dabei; x++) if (h_m(f->PfadeBasis.e[j], VERB(a, "(^|[^A-Z0-9])", ids.e[x], "([^0-9]|$)"))) dabei = true;
            if (!dabei) continue;
            const char *t = f->TextBasis ? f->TextBasis : f->Text, *z = strstr(t, "  [");
            if (z) t = a_kopie_n(a, t, (size_t)(z - t));
            htreffer m = h_mt(a, t, "^([^()]*\\([A-Z]{4}\\d{5}\\))");      /* nur "Name (Kennung)" */
            const char *e = VERB(a, "„", m.ok ? m.gr[1] : t, "“");
            if (!sl_enthaelt(&eintraege, e)) sl_add(a, &eintraege, e);
        }
        if (eintraege.n > 0) sl_add(a, &gruppen, VERB(a, sl_join(a, &eintraege, ", "), T(" (unter „", " (under \""), kern_kat_name(kk), T("“)", "\")")));
    }
    const char *w = gruppen.n > 0 ? VERB(a, T("Nicht löschen, wenn du ihn behalten willst: ", "Do not delete if you want to keep it: "), sl_join(a, &gruppen, "; "), ".") : NULL;
    if (browser) {
        const char *bk = kern_kat_name(7);   /* 1.0.7: Bereich "Jailbreak" (bis 1.0.6 "Jailbreak & Homebrew") */
        const char *bt = VERB(a, T("Ein offline gespeicherter WebKit-Jailbreak kann im „Browserspeicher“ liegen (unter „", "An offline-saved WebKit jailbreak may be in the \"Browser storage\" (under \""),
                              bk, T("“).", "\")."));
        w = w ? VERB(a, w, " ", bt) : bt;
    }
    /* NEU 1.0.8 (F7, Christians Bilder vom 04.11.2026): die Karte passt zur Liste - der Browserspeicher steht unter "Jailbreak", also auch
     * hier (als "möglich", sicher erkennen lässt es sich nicht); die Disc hat keinen Eintrag, darum "nichts zu löschen" */
    if (browser) sl_add(a, &namen, T("WebKit im Browser (möglich)", "WebKit in the browser (possible)"));
    if (k->BD_DISC) sl_add(a, &namen, (T("Blu-ray-Disc im Laufwerk (nichts zu löschen)", "Blu-ray disc in the drive (nothing to delete)")));   /* NEU 1.0.6 */
    *warnung = w;
    return namen.n > 0 ? sl_join(a, &namen, ", ") : NULL;
}
const char *kern_nur_einzeln_text(void) { return T("  [Jailbreak-Einstieg – nur einzeln]", "  [jailbreak entry – individually only]"); }
/* NEU 1.1 (Anforderungen 27.10.2026): der App-Datenspeicher /user/download/<ID> geht mit der App - nur wenn es ihn gibt,
 * die App keine Sony-App ist und keine SICHTBARE Kopie auf der USB-Erweiterung liegt. */
const char *kern_app_daten(kern *k, const char *id)
{
    if (id == NULL || id[0] == 0 || h_like(id, "NPXS*")) return NULL;
    const char *p = VERB(A, "/user/download/", id);
    if (!s_existiert(k->S, p)) return NULL;
    if (k->USB_SPEICHER) {
        volatile bool usb = true;
        VERSUCHE { sliste u = s_namen(k->S, USB_ERW "/user/app", true); usb = h_hat(&u, id); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); usb = false; } ENDE_VERSUCHE;   /* da_Chris86 27.10.2026 21:39: nur eine SICHTBARE Kopie zählt (Codex-Prüfung 22) */
        if (usb) return NULL;
    }
    return p;
}
static const char *selbst_grund(void) { return T("Das ist PS5 Cleanup selbst – es wird ganz zum Schluss entfernt (vollständige Bereinigung: immer, Auswahl: auf Nachfrage).", "This is PS5 Cleanup itself – it is removed at the very end (full cleanup: always, selection: on request)."); }

/* NEU 1.0.7 (Codex-Prüfung 48): Eintrag von PS5 Cleanup selbst, der zum Schluss entfernt wird - zählt nicht als "bleibt" */
bool kern_selbst_gesperrt(const eintrag *f) { return f && f->Gesperrt && f->SperrGrund && !strcmp(f->SperrGrund, selbst_grund()); }
typedef struct { const char *quelle; bool gesperrt, kachel, smTipp, protokoll; const char *sperrtext, *sperrgrund, *achtung; } merke_opt;   /* protokoll: NEU 1.7 (Weg B); achtung: NEU 1.9 */
/* NEU 1.0.7 (Recherche 31.10.2026): Einhängeordner der Tools und die Merkdatei von ShadowMount gar nicht erst anbieten
 * (Löschen lehnt kern_nie_anfassen ohnehin ab - so stehen sie auch nicht in der Liste) */
static bool einhaengeordner(const char *p)
{
    return h_m(p, "^/user/data/(imgmnt|save_mnt|mount_sd|mount_owner)(/|$)") || h_m(p, "^/user/data/\\.kstuff_noautomount$") || h_m(p, "^/mnt/ps5upload(/|$)")
        || h_m(p, "^/user/data/(homebrew/)?[^/]+/folder-source(/|$)")   /* LZ4 Game Compressor: eingeblendeter Spielordner (Recherche 31.10.2026) */
        || h_m(p, "^/user/data/PS5-Cleanup-(Protokolle|Logs)(/|$)")            /* NEU 02.11.2026: Protokolle von PS5 Cleanup ohne USB-Stick (Ordner) */
        || h_m(p, "^/mnt/ext1/PS5-Cleanup-(Protokolle|Logs)(/|$)");            /* NEU 02.11.2026 17:23: dasselbe auf der M.2 */
}
static void merke_o(kern *k, const sliste *pfade, int kat, const char *text, merke_opt o)
{
    {
        sliste ohne = {0};
        for (int i = 0; i < pfade->n; i++) {
            /* NEU 1.7 (Weg B): ein altes Protokoll schon - nie der Ordner, nie eine andere Datei darin, nie das laufende */
            if (einhaengeordner(pfade->e[i]) && !(o.protokoll && kern_altes_protokoll(k, pfade->e[i]))) continue;
            /* NEU 1.0.7 (02.11.2026): die Protokoll-Datei, in die gerade geschrieben wird, nie anbieten */
            if (k->EIGENES_PROTOKOLL && k->EIGENES_PROTOKOLL[0] && !strcmp(pfade->e[i], k->EIGENES_PROTOKOLL)) continue;
            /* NEU 1.0.8 (Arbeitsplan 2.7): Mitschnitt und Bilder der Test-Fassung nie anbieten */
            if (kern_test_ordner(k, pfade->e[i])) continue;
            sl_add(A, &ohne, pfade->e[i]);
        }
        if (ohne.n == 0) { k->MERKE_OK = false; return; }
        if (ohne.n != pfade->n) { sliste *np = a_hole(A, sizeof *np); *np = ohne; pfade = np; }
    }
    /* Astro bleibt immer - seine Pfade werden gar nicht erst angeboten */
    sliste p = {0};
    /* 1.0.6 Fix (da_Chris86 30.10.2026: "keinen Hinweis"): private, nicht lesbare Ordner (z. B. Playden) erscheinen gar nicht -
     * sie bleiben geschützt und unangetastet */
    if (k->SCHUTZ.unlesbar.n > 0) {
        sliste ohne = {0};
        for (int i = 0; i < pfade->n; i++) if (!kern_selbstschutz_unlesbar(k, pfade->e[i])) sl_add(A, &ohne, pfade->e[i]);
        if (ohne.n == 0) { k->MERKE_OK = false; return; }
        if (ohne.n != pfade->n) { sliste *np = a_hole(A, sizeof *np); *np = ohne; pfade = np; }
    }
    /* NEU 1.1, Selbstschutz: Ein Eintrag, der irgendetwas betrifft, das PS5 Cleanup oder der
     * Homebrew Launcher braucht (ein Pfad oder die Spieldatei), ist als Ganzes gesperrt - auch nicht
     * teilweise löschbar, damit nie ein Eintrag mehr verspricht, als gelöscht werden darf.
     * Anforderungen 27.10.2026: sichtbar gesperrt mit Grund statt versteckt. */
    /* NEU 1.9 (Sichern und Wiederherstellen): die Sicherung selbst - sichtbar gesperrt, mit eigenem Grund */
    {
        bool sich = o.quelle && o.quelle[0] && kern_sicherung_pfad(o.quelle);
        for (int i = 0; i < pfade->n && !sich; i++) if (kern_sicherung_pfad(pfade->e[i])) sich = true;
        if (sich && !o.gesperrt) {
            o.gesperrt = true;
            o.sperrtext = T("  [Sicherung von PS5 Cleanup – bleibt]", "  [PS5 Cleanup backup – stays]");
            o.sperrgrund = T("Hier liegt deine Sicherung von PS5 Cleanup. Sie wird nie gelöscht – auch nicht bei „Alles bereinigen“. Nicht mehr gebraucht? Optionen → „Sicherung löschen“.",
                             "This is your PS5 Cleanup backup. It is never deleted – not even by \"Clean up everything\". No longer needed? Options → \"Delete backup\".");
        }
    }
    if (k->SCHUTZ.aktiv) {
        bool betroffen = o.quelle && o.quelle[0] && !kern_selbstschutz_anbieten(k, o.quelle);
        for (int i = 0; i < pfade->n && !betroffen; i++) if (!kern_selbstschutz_anbieten(k, pfade->e[i])) betroffen = true;
        bool nur_eigen = betroffen;              /* NEU 28.10.2026: gehört alles zu PS5 Cleanup selbst -> "wird zum Schluss entfernt" */
        /* 1.0.6 Fix (PS5-Test 30.10.2026 15:50): eine geschützte Spieldatei, die NICHT zu PS5 Cleanup gehört, ist nie "PS5 Cleanup" */
        if (nur_eigen && o.quelle && o.quelle[0] && !kern_selbstschutz_anbieten(k, o.quelle) && !kern_selbst_eigen(k, o.quelle) && !kern_selbst_app(k, o.quelle)) nur_eigen = false;
        for (int i = 0; i < pfade->n && nur_eigen; i++) if (!kern_selbstschutz_anbieten(k, pfade->e[i]) && !kern_selbst_eigen(k, pfade->e[i]) && !kern_selbst_app(k, pfade->e[i])) nur_eigen = false;
        /* NEU 1.0.6: eine Kopie auf einem USB-Stick wird nie automatisch entfernt - eigener Text */
        bool stick = false;
        for (int i = 0; i < pfade->n && nur_eigen && !stick; i++) if (kern_pfad_ort(pfade->e[i]) == ORT_USB_LAUFWERK) stick = true;
        if (betroffen && !o.gesperrt && nur_eigen && stick) {
            o.gesperrt = true;
            o.sperrtext = (T("  [PS5 Cleanup – Kopie auf dem USB-Laufwerk, bleibt]", "  [PS5 Cleanup – copy on the USB drive, stays]"));
            o.sperrgrund = (T("Das ist eine Kopie von PS5 Cleanup auf einem USB-Laufwerk. Sie wird nie automatisch entfernt – bei Bedarf am PC löschen.", "This is a copy of PS5 Cleanup on a USB drive. It is never removed automatically – delete it on a PC if needed."));
        }
        if (betroffen && !o.gesperrt) {
            o.gesperrt = true;
            /* NEU 1.0.8 (F1): "wird entfernt" stimmt nur bei der vollständigen Bereinigung - nach einer Auswahl fragt PS5 Cleanup am Ende */
            o.sperrtext = nur_eigen ? ((T("  [PS5 Cleanup selbst – kommt erst ganz am Ende dran]", "  [PS5 Cleanup itself – only at the very end]")))
                                    : T("  [GESPERRT: nicht sicher prüfbar]", "  [LOCKED: cannot be checked safely]");
            o.sperrgrund = nur_eigen ? selbst_grund() : T("Gesperrt – ließ sich nicht sicher prüfen (Lesefehler oder Ort von PS5 Cleanup unklar).", "Locked – could not be checked safely (read error or location of PS5 Cleanup unclear).");
        }
    }
    for (int i = 0; i < pfade->n; i++) sl_add(A, &p, pfade->e[i]);
    k->MERKE_OK = p.n > 0;
    if (!k->MERKE_OK) return;
    /* NEU 1.0.6: Ort = Ort der Spieldatei (ShadowMount) bzw. des ersten Pfads außerhalb der internen SSD */
    int ort = ORT_INTERN;
    if (o.quelle && o.quelle[0]) ort = kern_pfad_ort(o.quelle);
    else for (int i = 0; i < p.n && ort == ORT_INTERN; i++) ort = kern_pfad_ort(p.e[i]);
    text = VERB(A, kern_ort_vorsatz(ort), text);
    if (o.gesperrt) text = VERB(A, text, o.sperrtext ? o.sperrtext : kern_gesperrt_text());
    eintrag *f = a_hole(A, sizeof *f);
    f->Pfade = p; f->PfadeBasis = sl_kopie(A, &p); f->Kat = kat; f->Text = text; f->TextBasis = text;
    f->Quelle = o.quelle ? o.quelle : ""; f->Gesperrt = o.gesperrt; f->Kachel = o.kachel; f->SmTipp = o.smTipp;
    f->SperrGrund = o.gesperrt ? o.sperrgrund : NULL;
    f->Achtung = o.achtung;   /* NEU 1.9 */
    f->Ort = ort;
    /* NEU 1.0.6: USB-Stick nur einzeln, nie in der vollständigen Bereinigung. da_Chris86 30.10.2026 06:58: ausgenommen die interne
     * Kachel eines ShadowMount-Spiels, dessen Spieldatei auf dem Stick liegt - sie geht über "ganzen Bereich" und die vollständige
     * Bereinigung mit ("nur Kachel, Spiel bleibt"); die Spieldatei auf dem Stick nur, wenn ausdrücklich "Spiel + Kachel" gewählt wird. */
    if (k->MERKE_STICK || (ort == ORT_USB_LAUFWERK && !(o.quelle && o.quelle[0]))) f->NurEinzeln = true;
    pl_add(A, &k->bau, f);
}
#define MERKE(k, pf, kat, text, ...) merke_o((k), (pf), (kat), (text), (merke_opt){ __VA_ARGS__ })
/* NEU 1.0.6 (da_Chris86 28.10.2026): der zuletzt gemerkte Eintrag hat eine Kachel im PS5-Menü -> beim Löschen über Sonys
 * Deinstallation (dann bleibt keine Geisterkachel). Nur für die einzige Kopie - bei einer zweiten Kopie (M.2/USB) nie. */
static void kachel_merken(kern *k, const char *id, const char *ordner)
{
    if (!k->MERKE_OK || k->bau.n == 0) return;
    eintrag *f = k->bau.e[k->bau.n - 1];
    f->KachelId = id; f->KachelOrdner = ordner;
}
/* NEU 1.1: zuletzt gemerkten Eintrag sperren, wenn er zu einem Spiel auf einer gerade nicht erkannten M.2 gehören könnte */
static void merke_teil(kern *k, const sliste *pfade, int kat, const char *text, const char *gruppe, const char *teil)
{
    MERKE(k, pfade, kat, text, 0);
    if (!k->MERKE_OK) return;
    eintrag *f = k->bau.e[k->bau.n - 1];
    f->Gruppe = gruppe; f->Teil = teil;
}

/* Version eines Updates: PS5 aus param.json (contentVersion), PS4 aus param.sfo (APP_VER) */
static const char *patch_version(kern *k, const char *id, const char *basis)
{
    htreffer m = h_mt(A, s_text(k->S, VERB(A, basis, "/patch/", id, "/sce_sys/param.json")), "\"contentVersion\"\\s*:\\s*\"([^\"]+)\"");
    if (m.ok) return VERB(A, " (", T("Version ", "Version "), m.gr[1], ")");
    mtab h = sfo_von(k, VERB(A, basis, "/patch/", id, "/sce_sys/param.sfo"));
    if (mt_hat(&h, "APP_VER") && str_sfo(A, mt_hole(&h, "APP_VER"))[0]) return VERB(A, " (", T("Version ", "Version "), str_sfo(A, mt_hole(&h, "APP_VER")), ")");
    m = h_mt(A, s_text(k->S, VERB(A, SYS_META "/", id, "/param.json")), "\"contentVersion\"\\s*:\\s*\"([^\"]+)\"");
    if (m.ok) return VERB(A, " (", T("Version ", "Version "), m.gr[1], ")");
    const char *d2[2] = { VERB(A, SYS_META "/", id, "/param.sfo"), VERB(A, "/user/appmeta/", id, "/param.sfo") };
    for (int i = 0; i < 2; i++) {
        h = sfo_von(k, d2[i]);
        if (mt_hat(&h, "APP_VER") && str_sfo(A, mt_hole(&h, "APP_VER"))[0]) return VERB(A, " (", T("Version ", "Version "), str_sfo(A, mt_hole(&h, "APP_VER")), ")");
    }
    return "";
}
static const char *dlc_name(kern *k, const char *id, const char *dlc, const char *basis)
{
    const char *j[2] = { VERB(A, "/user/appmeta/addcont/", id, "/", dlc, "/param.json"), VERB(A, basis, "/addcont/", id, "/", dlc, "/sce_sys/param.json") };
    for (int i = 0; i < 2; i++) { const char *n = kern_json_titel(A, s_text(k->S, j[i])); if (n[0]) return n; }
    const char *s[2] = { VERB(A, "/user/appmeta/addcont/", id, "/", dlc, "/param.sfo"), VERB(A, basis, "/addcont/", id, "/", dlc, "/sce_sys/param.sfo") };
    for (int i = 0; i < 2; i++) { mtab h = sfo_von(k, s[i]); const char *n = kern_sfo_titel(A, &h); if (n[0]) return n; }
    return dlc;
}
/* NEU 1.5 (Rückmeldung Muxi, da_Chris86 04.12.2026: „ohne Wenn und Aber“): Update, Zusatzinhalte und ihre Infos eines ShadowMount-Spiels
 * gehören zu seiner Kachel - bis 1.4 standen sie als „Zusatzinhalt: … – nichts geht verloren“ unter Sonstiges/Reste, obwohl das Spiel
 * gemountet und damit installiert ist (Protokolle #57, #65, #70, #199, #224, #702: dort jeweils mit dem Spiel gelöscht). Hakte jemand nur
 * die Reste an, verlor das Spiel seine Zusatzinhalte (bei selbst installierten Spielen nicht neu ladbar). Sonys Deinstallation der Kachel
 * nimmt sie ohnehin mit („war schon weg“) - darum gehen sie mit dem Eintrag der Kachel und nie allein. Gilt für jede Kennung, keine Liste.
 * Nur für die einzige Kopie (kein Zwilling auf M.2/USB): dann gehören sie auch zu dieser Kopie und bleiben wie bisher dort. */
static void sm_spielteile(kern *k, sliste *p, const char *id, mtab *benutzt, const sliste *patches, const sliste *addconts, const sliste *dlcInfos,
                          const sliste *m2Patches, const sliste *m2Addconts, const sliste *usbPatches, const sliste *usbAddconts)
{
    const char *bu[3] = { "/user", M2 "/user", USB_ERW "/user" };
    const sliste *pa[3] = { patches, m2Patches, usbPatches }, *ad[3] = { addconts, m2Addconts, usbAddconts };
    /* Codex-Prüfung 600 (P1): Update/Zusatzinhalt auf M.2 oder USB-Erweiterung nur als "benutzt" merken (kein Rest mehr), aber nicht an die
     * interne Kachel hängen - sonst ginge er bei der vollständigen Bereinigung mit "M.2/USB behalten" mit. Dort bleibt er unangetastet. */
    for (int w = 0; w < 3; w++) {
        if (h_hat(pa[w], id)) { const char *u = VERB(A, bu[w], "/patch/", id); mt_setze(A, benutzt, u, (void *)1); if (w == 0) sl_add(A, p, u); }
        if (h_hat(ad[w], id)) { const char *u = VERB(A, bu[w], "/addcont/", id); mt_setze(A, benutzt, u, (void *)1); if (w == 0) sl_add(A, p, u); }
    }
    if (h_hat(dlcInfos, id)) { const char *u = VERB(A, "/user/appmeta/addcont/", id); mt_setze(A, benutzt, u, (void *)1); sl_add(A, p, u); }
    const char *e = VERB(A, "/user/appmeta/external/addcont/", id);
    if (s_existiert(k->S, e)) { mt_setze(A, benutzt, e, (void *)1); sl_add(A, p, e); }
}
/* NEU 1.7 (Punkt 4, offen seit 1.5): Update und Zusatzinhalte auf M.2 oder USB-Erweiterung zu einer internen ShadowMount-Kachel stehen als
 * eigene Einträge im Block der Kachel (ToolKachel), auf ihrem Speicher. Sie gehen nur mit dem Spiel (MitApp 2 wie die ps4mount-Daten): beim
 * Wählen der Kachel mit, nie allein, und bei "Alles bereinigen" nur, wenn ihr Speicher mit geleert wird (Codex-Prüfung 600: "M.2 behalten"
 * lässt sie stehen). Bis 1.6 galten sie nur als benutzt - nach dem Löschen des Spiels kamen sie beim nächsten Nachschauen als Rest.
 * kachel = der eben gemerkte Eintrag der Kachel (jeder Fall der ShadowMount-Kachel merkt genau einen). */
static void sm_aussenteile(kern *k, const char *id, const char *name, eintrag *kachel,
                           const sliste *m2Patches, const sliste *m2Addconts, const sliste *usbPatches, const sliste *usbAddconts)
{
    if (!kachel) return;
    const char *bu[2] = { M2 "/user", USB_ERW "/user" };
    const sliste *pa[2] = { m2Patches, usbPatches }, *ad[2] = { m2Addconts, usbAddconts };
    for (int w = 0; w < 2; w++) {
        for (int z = 0; z < 2; z++) {
            if (!h_hat(z ? ad[w] : pa[w], id)) continue;
            const char *pfad = VERB(A, bu[w], z ? "/addcont/" : "/patch/", id), *text;
            if (!z) text = VERB(A, name, " (", id, ")", T(" - Update", " - Update"), patch_version(k, id, bu[w]));
            else {
                sliste dl = s_namen(k->S, pfad, false); const char *nm = "";
                for (int i = 0; i < dl.n && i < 3; i++) nm = VERB(A, nm, i ? ", " : "", dlc_name(k, id, dl.e[i], bu[w]));
                if (dl.n > 3) nm = VERB(A, nm, a_fmt(A, " … (%d)", dl.n));
                text = VERB(A, name, " (", id, ")", T(" - Zusatzinhalt: ", " - add-on: "), nm[0] ? nm : id);
            }
            sliste l = L1(A, pfad);
            int vn = k->bau.n;
            MERKE(k, &l, 1, text, 0);
            if (!k->MERKE_OK || k->bau.n != vn + 1) continue;
            eintrag *f = k->bau.e[vn];
            f->Teil = z ? "DLC" : "Update"; f->ToolKachel = kachel; f->MitApp = 2;
        }
    }
}
/* Spiel, Update und Zusatzinhalte eines normal installierten Spiels als eigene Einträge */
static void merke_spielteile(kern *k, const sliste *spielPfade0, int kat, const char *name, const char *id, const char *basis,
                             bool hatUpdate, bool hatDlc, const sliste *dlcInfos, mtab *benutzt, bool zwilling)
{
    sliste spielPfade = sl_kopie(A, spielPfade0);
    if (h_hat(&k->SHARES, id) && !zwilling) sl_add(A, &spielPfade, VERB(A, "/user/system/share/", id));
    /* NEU 1.1 (Anforderungen 27.10.2026): der App-Datenspeicher /user/download/<ID> gehört zur App und geht mit ihr -
     * er wird nicht als Download-Rest angeboten (Schritt 1), bleibt aber auch nicht verwaist zurück. */
    const char *ad = zwilling ? NULL : kern_app_daten(k, id);
    /* NEU 1.0.6: das Spiel liegt selbst auf dem USB-Speicher (keine andere sichtbare Kopie) - seine App-Daten gehen mit */
    if (!zwilling && !ad && !strncmp(basis, USB_ERW "/", strlen(USB_ERW) + 1) && !h_like(id, "NPXS*") && s_existiert(k->S, VERB(A, "/user/download/", id))) ad = VERB(A, "/user/download/", id);
    if (ad) sl_add(A, &spielPfade, ad);
    const char *gruppe = VERB(A, basis, "|", id);
    merke_teil(k, &spielPfade, kat, VERB(A, name, " (", id, ")", T(" - Spiel", " - game")), gruppe, "Spiel");
    if (!zwilling) kachel_merken(k, id, VERB(A, basis, "/app/", id));
    if (hatUpdate) {
        mt_setze(A, benutzt, VERB(A, basis, "/patch/", id), (void *)1);
        sliste u = L1(A, VERB(A, basis, "/patch/", id));
        merke_teil(k, &u, kat, VERB(A, name, " (", id, ")", T(" - Update", " - Update"), patch_version(k, id, basis)), gruppe, "Update");
    }
    if (hatDlc) {
        mt_setze(A, benutzt, VERB(A, basis, "/addcont/", id), (void *)1);
        sliste *leer = a_hole(A, sizeof *leer); *leer = L1(A, VERB(A, basis, "/addcont/", id));
        sliste meta = {0};
        if (h_hat(dlcInfos, id)) {
            mt_setze(A, benutzt, VERB(A, "/user/appmeta/addcont/", id), (void *)1);
            if (!zwilling) { sl_add(A, leer, VERB(A, "/user/appmeta/addcont/", id)); meta = s_namen(k->S, VERB(A, "/user/appmeta/addcont/", id), false); }
        }
        mt_setze(A, &k->LEER_DANACH, gruppe, leer);
        sliste dl = s_namen(k->S, VERB(A, basis, "/addcont/", id), false);
        for (int i = 0; i < dl.n; i++) {
            const char *d = dl.e[i];
            sliste dp = L1(A, VERB(A, basis, "/addcont/", id, "/", d));
            if (h_hat(&meta, d)) sl_add(A, &dp, VERB(A, "/user/appmeta/addcont/", id, "/", d));
            merke_teil(k, &dp, kat, VERB(A, name, " (", id, ")", T(" - Zusatzinhalt: ", " - add-on: "), dlc_name(k, id, d, basis)), gruppe, "DLC");
        }
    }
}

/* Hakt man ein Spiel an, gehen sein Update und seine Zusatzinhalte automatisch mit. */
void kern_abhaengige_mitnehmen(kern *k)
{
    kern_bp_zuruck(k);   /* NEU 1.8: jedes Mal neu entscheiden, ob ein Backport mit seinem Spiel geht */
    mtab basis = mt_neu(true);
    for (int i = 0; i < k->Funde.n; i++) { eintrag *f = k->Funde.e[i]; if (f->Wahl && ist_teil(f, "Spiel")) mt_setze(A, &basis, f->Gruppe, (void *)1); }
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (f->Teil != NULL && strcmp(f->Teil, "Spiel") != 0 && f->Gruppe != NULL && mt_hat(&basis, f->Gruppe) && !f->Gesperrt) f->Wahl = true;
        /* NEU 1.3 (Christian 21.11.2026 16:02: "es soll alles weg, was mit irgendeinem Spiel oder App zu tun hat"): Daten je App im Block der
         * App (Web-Zwischenspeicher, ps4mount-Daten) gehen mit, sobald die App selbst gewählt ist - auch ohne den Haken am ganzen Block */
        /* Prüfung 639 (P1): nie auf einem Speicher, den die vollständige Bereinigung behält ("M.2 behalten") - wie bei Playden unten */
        if (f->MitApp && f->ToolKachel && f->ToolKachel->Wahl && !f->ToolKachel->Gesperrt && !f->Gesperrt
            && !(f->Ort >= 0 && f->Ort < 31 && (k->PL_BEHALTEN & (1 << f->Ort)))) f->Wahl = true;
        /* NEU 1.0.7: Zeile "Spieldatei" eines ShadowMount-Spiels gewählt -> die Kachel geht mit */
        if (f->SmDatei && f->Wahl && f->SmKachel && !f->SmKachel->Gesperrt) f->SmKachel->Wahl = true;
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12: "PS5 Cleanup starten, Spiel auswählen, löschen - fertig"): ein Teil eines Playden-Spiels gewählt
     * (Kachel, Starter oder Spieldateien) - das ganze Spiel geht mit, wie Playdens eigenes Uninstall. Die Spielstände nicht (eigene Zeile) */
    {
        mtab pl = mt_neu(false);
        /* Codex-Prüfung 163 (1): eine Entscheidung "M.2/USB behalten" bleibt - mitgewählt wird nur, was intern liegt oder auf demselben Speicher
         * wie ein gewählter Teil; nie Gesperrtes, nur einzeln Wählbares oder etwas auf einem USB-Stick. Abwählen: ablauf.c (das ganze Spiel) */
        for (int i = 0; i < k->Funde.n; i++) { eintrag *f = k->Funde.e[i]; if (f->Wahl && f->PlSpiel) mt_setze(A, &pl, f->PlSpiel, (void *)1); }
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            if (f->Wahl || !f->PlSpiel || f->Gesperrt || f->NurEinzeln || f->Ort == ORT_USB_LAUFWERK || !mt_hat(&pl, f->PlSpiel)) continue;
            if (f->Ort >= 0 && f->Ort < 31 && (k->PL_BEHALTEN & (1 << f->Ort))) continue;   /* die vollständige Bereinigung behält diesen Speicher */
            f->Wahl = true;
        }
    }
    kern_bp_freigeben(k);   /* NEU 1.8 (Trockenlauf 10.12.2026): ein Backport geht mit, wenn sein Spiel ganz weggeht */
    kern_ps4tr_mitnehmen(k);   /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026): PS4-Trophäen eines Kontos nur zusammen */
}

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
 * Geändert 05.11.2026 (Prüfung an Christians echten PKG-Dateien: 2 von 3 bekamen keinen Namen): Bei großen PKGs liegt param.sfo weit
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
static const char *pkg_zusatz_info(kern *k, const char *p, pkginfo *pi);
static const char *pkg_zusatz(kern *k, const char *p) { return pkg_zusatz_info(k, p, NULL); }
static const char *pkg_zusatz_info(kern *k, const char *p, pkginfo *pi)
{
    if (pi) *pi = (pkginfo){ NULL, "", "", PKG_KEINE, 0, {{0}}, 0, 0 };
    unsigned char kopf[PKG_KOPF], trp[PKG_TRP_MAX][96];
    unsigned char *volatile tab = NULL, *volatile sb = NULL;
    volatile size_t sn = 0, g = 0;
    volatile int trp_n = 0;
    volatile unsigned long long bild_ab = 0, basis = 0;   /* basis: NEU 1.0.10 (Christian 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild) */
    volatile uint32_t bild_len = 0;
    unsigned char *volatile jb = NULL; volatile size_t jn = 0;   /* param.json einer PS5-PKG */
    pkg_zuletzt = 0;
    VERSUCHE {
        size_t gl = 0;
        bool da = pkg_lies(k, p, 0, sizeof kopf, kopf, &gl);
        /* NEU 1.0.10 (Christian 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild): eine PS5-PKG beginnt mit "\x7F" "FIH"; ihr innerer Behälter "\x7F" "CNT" (gleicher Aufbau wie bei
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
        char f_ti[128], f_id[16], f_kat[8], f_ver[16];   /* Titel wie kern_sfo_titel: TITLE_04, TITLE_01, TITLE */
        const unsigned char *b = sb;
        if (!pkg_sfo_feld(b, sn, "TITLE_04", f_ti, sizeof f_ti) || !f_ti[0])
            if (!pkg_sfo_feld(b, sn, "TITLE_01", f_ti, sizeof f_ti) || !f_ti[0]) pkg_sfo_feld(b, sn, "TITLE", f_ti, sizeof f_ti);
        pkg_sfo_feld(b, sn, "TITLE_ID", f_id, sizeof f_id); pkg_sfo_feld(b, sn, "CATEGORY", f_kat, sizeof f_kat); pkg_sfo_feld(b, sn, "APP_VER", f_ver, sizeof f_ver);
        const char *ti = pkg_text(A, f_ti), *id = pkg_text(A, f_id), *kat = f_kat, *ver = pkg_text(A, f_ver);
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
    if (jn > 0 && !z[0]) {   /* NEU 1.0.10 (Christian 14.11.2026, Spider-Man 2 als PS5-PKG ohne Name und Bild): Kennung, Name und Version aus param.json - der Name in der Hauptsprache des Spiels */
        const char *js = (const char *)jb;
        /* Codex-Prüfung 257: mit dem JSON-Leser (Anführungszeichen und \\u-Zeichen im Namen); die Art steht nicht in param.json -
         * Update oder Zusatzinhalt sagt wie bisher nur der Dateiname */
        const char *id = "", *ti = "", *ve = "", *bl2 = h_blatt(A, p);
        cJSON *jo = cJSON_ParseWithOpts(h_ohne_bom(js), NULL, false);
        if (cJSON_IsObject(jo)) {
            const cJSON *e1 = cJSON_GetObjectItemCaseSensitive(jo, "titleId"), *e2 = cJSON_GetObjectItemCaseSensitive(jo, "contentVersion");
            const cJSON *lp = cJSON_GetObjectItemCaseSensitive(jo, "localizedParameters");
            const cJSON *dl = cJSON_IsObject(lp) ? cJSON_GetObjectItemCaseSensitive(lp, "defaultLanguage") : NULL;
            const cJSON *sp = cJSON_IsString(dl) && dl->valuestring ? cJSON_GetObjectItemCaseSensitive(lp, dl->valuestring) : NULL;
            const cJSON *tn = cJSON_IsObject(sp) ? cJSON_GetObjectItemCaseSensitive(sp, "titleName") : NULL;
            if (cJSON_IsString(e1) && e1->valuestring && h_m(e1->valuestring, "(?-i)^[A-Z]{4}\\d{5}$")) id = a_kopie(A, e1->valuestring);
            if (cJSON_IsString(e2) && e2->valuestring && h_m(e2->valuestring, "^[0-9.]{1,20}$")) ve = a_kopie(A, e2->valuestring);
            if (cJSON_IsString(tn) && tn->valuestring && strlen(tn->valuestring) <= 200) ti = h_trim(A, h_r(A, a_kopie(A, tn->valuestring), "[\\x00-\\x1f]+", " "));
        }
        cJSON_Delete(jo);
        if (ti[0] || id[0]) {
            z = ti[0] && id[0] ? VERB(A, "  [PKG: ", ti, " (", id, ")]") : VERB(A, "  [PKG: ", ti[0] ? ti : id, "]");
            if (pi) { pi->id = id[0] && h_m(id, "(?-i)^[A-Z]{4}\\d{5}$") ? id : NULL; pi->titel = ti; pi->ver = ve;
                       pi->art = h_m(bl2, "(?i)(^|[^a-z])(update|patch)([^a-z]|$)") ? PKG_UPDATE : h_m(bl2, "(?i)(^|[^a-z])(dlc|add-?ons?|zusatz\\w*)([^a-z]|$)") ? PKG_DLC : PKG_SPIEL; }
        }
    }
    pkg_zuletzt = g;
    free(tab); free(sb); free(jb);
    return z;
}
/* NEU 1.1 (Christian 15.11.2026 10:54, Bild des Payload Managers: "Warum haben die denn hier ein Bild?"): hat eine ELF-Datei kein eigenes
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
        unsigned char *d = kat_ganz(k, p, e->groesse, ELF_KAT_ICONS_MAX);
        if (!d) return 0;                                   /* Codex-Prüfung 334: eine Bilder-Datei fehlt - das Paar zählt nicht */
        int r = kat_bilder(ar, p, d, (size_t)e->groesse, &bilder, &zahl, text);
        free(d);
        if (r < 0) return 0;
    }
    if (bilder.n == 0) return 0;
    unsigned char *d = kat_ganz(k, a_fmt(ar, "%s/%s", o, ld->name), ld->groesse, ELF_KAT_CACHE_MAX);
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
/* NEU 1.0.10 (Christian 14.11.2026 13:13: "die bekommen doch, wenn sie entpackt werden, ein Symbol"): ein Programm, das sich selbst eine Kachel anlegt, trägt
 * deren Bild in seiner ELF-Datei - geprüft am 14.11.2026 an den Dateien auf Christians USB-Laufwerk (ShadowMountPlus, ps5upload, BFpilot, Web File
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
/* NEU 1.0.10 (Christian 14.11.2026 07:58, PS3-Spiele als ISO ohne Bild): Name und Bild eines PS3-Spiels aus seinem Abbild. Aufbau ISO 9660: der Hauptbeschreiber steht im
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
 * einer vollen Konsole sonst ab einem Punkt alle weiteren Ordner rot geworden (Christians Frage 21:19 "Sicher, dass alles fertig ist?"). */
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
            if (h_m(e->name, "(?i)\\.pkg$")) { sl_add(t, pk, cp); sl_add(t, gr, a_fmt(t, "%lld", e->groesse)); n++; } else sl_add(t, &r, cp);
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
 * oder auf den M.2-Speicher ballert?"): bis 5 PKG-Dateien gleicher Art eines Spiels auf einem Speicher stehen einzeln da, ab 6 als EINE
 * Zeile ("Zusatzinhalte (120 PKG-Dateien)"). Gelöscht wird dann jede Datei dieser Zeile. Gesperrtes bleibt einzeln. */
#define PKG_EINZELN_MAX 5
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
        if (f && n == ps.laenge && ((pkg_sfo_feld(f, n, "TITLE_04", t, sizeof t) && t[0]) || (pkg_sfo_feld(f, n, "TITLE_01", t, sizeof t) && t[0])
                                    || (pkg_sfo_feld(f, n, "TITLE", t, sizeof t) && t[0]))) {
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
        if (f && n == ps.laenge && ((pkg_sfo_feld(f, n, "TITLE_04", t, sizeof t) && t[0]) || (pkg_sfo_feld(f, n, "TITLE_01", t, sizeof t) && t[0])
                                    || (pkg_sfo_feld(f, n, "TITLE", t, sizeof t) && t[0]))) {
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
/* NEU 1.0.9 (08.11.2026, #144 - Christian: "außer Exfat auch noch andere Dateiformate"; .ffpfs und .ffpfsc von ShadowMountPlus): Name,
 * Kennung und Bild auch aus PFS-Abbildern. Aufbau nach quer3q/ps5-dump-forge (crates/ps5-dump-forge-pfs, GPL-3.0, nur gelesen; Hinweis
 * Christian 09:42) und an echten Dateien nachgeprüft (Orbit Store als .ffpfs und .ffpfsc, Pegasus DL+ als .ffpfsc): Kopf mit Kennung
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
        if (f && ((pkg_sfo_feld(f, n, "TITLE_04", t, sizeof t) && t[0]) || (pkg_sfo_feld(f, n, "TITLE_01", t, sizeof t) && t[0])
                  || (pkg_sfo_feld(f, n, "TITLE", t, sizeof t) && t[0]))) {   /* PS4-Spiel im Abbild */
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
 * wird der Leser an echten Abbildern geprüft (am PC, nicht im Projekt: Christians Testdateien). NULL = nicht da. */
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
/* NEU 1.0.9 (#145, Recherche doku/recherche_prosperostore_2026-11-08.md; Christian 08.11.2026 08:12: "schau mal wie viele apps es anbietet.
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
            if (!d->ist_ordner && h_m(d->name, "(?i)\\.pkg$")) { merke_pkg(k, q, an, d->groesse, NULL); continue; }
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
/* NEU 1.0.10 (Christian 12.11.2026 05:59: "TabShifter.elf ist kein offizieller von payloadmgr unterstützter Download"): was man selbst in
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
static bool herausloesen_kat(kern *k, const char *cp, const char *text, int kat_neu)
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
        pliste bleibt = {0};
        for (int j = 0; j < k->bau.n; j++) if (j != i) pl_add(A, &bleibt, k->bau.e[j]);
        k->bau = bleibt;
        return true;
    }
    /* Codex-Prüfung 175: erst planen, dann ändern. Was darin schon für sich steht (Gesperrtes, eine PKG-Datei, ein Spiel-Abbild - jeder
     * Eintrag aus einem anderen Bereich, dessen Pfade ALLE in cp liegen), bleibt ein eigener Eintrag mit eigener Auswahl und Warnung und kommt NICHT in den neuen
     * Eintrag: steht cp dort als Ganzes, wird es aufgeteilt (pfad_ausgliedern), bis diese Pfade draußen sind. Geht das nicht (Verknüpfung),
     * bleibt alles, wie es ist. War ein Quell-Eintrag nicht ganz nach PKG-Dateien durchsuchbar (PkgOffen), gilt das auch für den neuen. */
    int n = k->bau.n;
    sliste *neu_pf = a_hole(A, sizeof(sliste) * (size_t)(n > 0 ? n : 1));
    bool *quelle = a_hole(A, sizeof(bool) * (size_t)(n > 0 ? n : 1));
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
    pliste bleibt = {0};
    for (int i = 0; i < n; i++) {
        eintrag *f = k->bau.e[i];
        if (!quelle[i]) { pl_add(A, &bleibt, f); continue; }
        f->PfadeBasis = neu_pf[i]; f->Pfade = sl_kopie(A, &neu_pf[i]);
        if (neu_pf[i].n > 0) pl_add(A, &bleibt, f);   /* sonst entfällt der Eintrag */
    }
    k->bau = bleibt;
    sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    MERKE(k, &neu, kat_neu >= 0 ? kat_neu : kat, text, 0);
    if (k->MERKE_OK && offen && k->bau.n > 0) ((eintrag *)k->bau.e[k->bau.n - 1])->PkgOffen = true;
    return k->MERKE_OK;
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
            /* NEU 1.3 (PS5-Test Christian 21.11.2026 16:00: "pldmgr/payloads/local/wk_store" stand als Pfad mit zwei Buchstaben da): liegt in dem
             * hochgeladenen Ordner genau EINE Programmdatei, heißt die Zeile wie sie und zeigt ihr Bild (wie jede andere Programmdatei). Der
             * Text (Protokoll) behält den Pfad. */
            eintrag *hf = k->bau.e[k->bau.n - 1];
            const char *hp = VERB(A, lo, "/", nm);
            if (hf->PfadeBasis.n != 1 || strcmp(hf->PfadeBasis.e[0], hp) != 0) continue;
            if (!l->e[c].ist_ordner) { if (h_m(nm, "(?i)\\.(elf|bin)$")) { hf->HochName = a_kopie(A, nm); hf->BildDatei = hp; elf_bild_merken(k, hp, l->e[c].groesse); } continue; }
            dliste *volatile hl = NULL;
            VERSUCHE { hl = s_liste(k->S, hp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); hl = NULL; } ENDE_VERSUCHE;
            const datei *prog = NULL; int np = 0;
            for (int q = 0; hl && q < hl->n; q++) if (!hl->e[q].ist_ordner && !hl->e[q].ist_link && h_m(hl->e[q].name, "(?i)\\.(elf|bin)$")) { prog = &hl->e[q]; np++; }
            if (np != 1) continue;
            hf->HochName = a_kopie(A, prog->name); hf->BildDatei = VERB(A, hp, "/", prog->name);
            elf_bild_merken(k, hf->BildDatei, prog->groesse);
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
static const char *kr_quelle(kern *k, const char *cp)
{
    const char *volatile txt = NULL;
    VERSUCHE { txt = s_existiert(k->S, VERB(A, cp, "/.done")) ? s_text(k->S, VERB(A, cp, "/.done")) : NULL; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); txt = NULL; } ENDE_VERSUCHE;
    if (!txt || !txt[0] || strlen(txt) > 65536) return NULL;
    cJSON *j = cJSON_Parse(txt);
    cJSON *s = j ? cJSON_GetObjectItemCaseSensitive(j, "source") : NULL, *kd = j ? cJSON_GetObjectItemCaseSensitive(j, "kind") : NULL;
    const char *q = NULL;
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
    const char **q = a_hole(A, sizeof(char *) * (size_t)(l->n > 0 ? l->n : 1));
    bool kraken = false;
    for (int i = 0; i < l->n; i++) {
        q[i] = NULL;
        const char *x = l->e[i].name;
        if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_m(x, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
        q[i] = kr_quelle(k, VERB(A, wurzel, "/", x));
        if (q[i]) kraken = true;
    }
    if (!kraken) return;   /* kein einziger gültiger Stempel: fremder Ordner "caches", nichts ändern */
    for (int i = 0; i < l->n; i++) {
        const char *x = l->e[i].name;
        if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_m(x, "(?-i)^[A-Z]{4}\\d{5}$")) continue;
        const char *cp = VERB(A, wurzel, "/", x);
        if (q[i]) { sl_add(A, &KR_PFAD, q[i]); sl_add(A, &KR_ID, x); sl_add(A, &KR_WER, wer); }
        /* die Kachel dieses Spiels: genau ein Spiel-Eintrag mit dieser Kennung im internen App-Ordner, kein ShadowMount, nicht gesperrt */
        eintrag *kf = NULL; int nk = 0;
        for (int b = 0; b < k->bau.n; b++) {
            eintrag *g = k->bau.e[b];
            if (!g->KachelId || strcmp(g->KachelId, x) != 0 || (g->Teil && strcmp(g->Teil, "Spiel") != 0)) continue;   /* Update/Zusatzinhalt gehören zum Spiel */
            nk++;
            if (!g->Gesperrt && !(g->Quelle && g->Quelle[0]) && g->Teil && !strcmp(g->Teil, "Spiel") && g->KachelOrdner && !strcmp(g->KachelOrdner, VERB(A, "/user/app/", x))) kf = g;
        }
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
    k->PL_SPIELE = (sliste){0}; k->PL_SCHLUESSEL = (sliste){0}; k->PL_ORDNER = (sliste){0}; k->PL_DATEN = (sliste){0}; k->PL_BEHALTEN = 0; k->PS5TR_PAKET_BLEIBT = false;   /* Prüfung 714 P3-1 */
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
        {   /* Playdens Schlüssel in seiner Spieleliste (.playden-games): bei Steam-Spielen die App-Nummer; Spiele anderer Läden ("store") nicht */
            const cJSON *ap = cJSON_GetObjectItemCaseSensitive(e, "app_id"), *st = cJSON_GetObjectItemCaseSensitive(e, "store");
            const char *sch = "";
            if (!st && cJSON_IsNumber(ap) && ap->valuedouble >= 1 && ap->valuedouble <= 4294967295.0 && ap->valuedouble == (double)(unsigned long long)ap->valuedouble)
                sch = a_fmt(A, "%llu", (unsigned long long)ap->valuedouble);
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
            if (herausloesen(k, pf.e[i], VERB(A, name, T(" – Spieldateien (Playden)", " – game files (Playden)")))) ((eintrag *)k->bau.e[k->bau.n - 1])->PlSpiel = id;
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
     * doppelt vorkommt oder es kein Steam-Spiel ist (das kann nur Playden selbst). Für jedes Spiel gleich, ohne Namenslisten. */
    for (int q = 0; q < sid.n; q++) {
        const char *id = sid.e[q];
        if (h_hat(&k->PL_SPIELE, id) || !ssl.e[q][0] || !sru.e[q][0] || !sip.e[q][0]) continue;
        if (!pl_fehlt_sicher(k, VERB(A, "/user/app/", id)) || !pl_fehlt_sicher(k, sip.e[q])) continue;
        int na = 3; const char *nb = name_belegt(k, id, &na);
        const char *name = (na <= 2 && nb && nb[0]) ? nb : VERB(A, T("Steam-Spiel ", "Steam game "), ssl.e[q]);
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
        const char *bz = VERB(A, orte->e[o], "/backports/");
        size_t n = strlen(bz);
        if (strncasecmp(p, bz, n)) continue;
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
                   VERSUCHE { if (abbild) abbild_titel_mit(k, q, d->groesse, &tid, &bild); else ordner_titel(k, q, &tid, &bild); }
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
            sl_add(A, &sf->pf, q); sl_add(A, &sf->nm, VERB(A, spiel_zusatz(k, q, d->name, d->groesse, false), zw ? zw : T("  [ohne Kachel]", "  [no tile]")));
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
                    if (!d->ist_ordner && h_m(d->name, "(?i)\\.pkg$")) { merke_pkg(k, q, an, d->groesse, NULL); continue; }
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
            const char *nm = spiel_zusatz(k, p, x, e->groesse, false);   /* NEU 1.0.8 (Arbeitsplan 2.1, PS5-Test 07.11.2026 16:31): Spielname aus dem Abbild */
            sliste l = L1(A, p); MERKE(k, &l, 1, VERB(A, vorsatz, x, nm, zw ? zw : T("  [ohne Kachel]", "  [no tile]")), 0);
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.iso$") && h_m(x, "(?i)(^|[^a-z])[a-z]{4}[-_]?\\d{5}")) {
            /* NEU 1.0.6 (PS5-Test 28.10.2026): ISO mit Spielnummer im Namen (z. B. PS3 BLES01969, PS2 SLES-12345) = Spiel-Abbild;
             * ohne Spielnummer (z. B. Linux-ISO) bleibt sie ein normaler Eintrag */
            /* NEU 1.0.10 (Christian 14.11.2026 07:58, zwei PS3-ISOs zwischen den PS5- und PS4-Spielen): trägt der Name eine PS3-Kennung
             * (BLES/BLUS/BCES/NPEB ...), heißt der Block wie das Spiel - ohne Kennung, Klammern und Endung - und das Schild sagt "PS3-Spiel" */
            bool ps3 = h_m(x, "(?i)(^|[^a-z])(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?\\d{5}(?!\\d)");
            sliste l = L1(A, p); MERKE(k, &l, 1, VERB(A, vorsatz, x, ps3 ? T("  [PS3-Spiel, ISO]", "  [PS3 game, ISO]") : T("  [ISO]", "  [ISO]")), 0);
            if (ps3 && k->MERKE_OK && k->bau.n > 0) {
                const char *nm = h_r(A, x, "(?i)\\.iso$", "");
                nm = h_r(A, nm, "(?i)[\\[\\(]?(BL[EUJAK][SM]|BC[EUJAK]S|NP[EUJH][AB])[-_]?\\d{5}[\\]\\)]?", " ");
                nm = h_r(A, h_r(A, nm, "\\s{2,}", " "), "^[\\s_-]+|[\\s_-]+$", "");
                /* NEU 1.0.10 (Christian 14.11.2026 07:58, PS3-Spiele als ISO ohne Bild): steht der Name im Abbild, gilt er (statt des Dateinamens); das Bild merkt sich BILD_ORT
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
            elf_bild_merken(k, p, e->groesse);
        }
        else if (!e->ist_ordner && h_m(x, "(?i)\\.pkg$")) {   /* NEU 1.0.8 (Arbeitsplan 2.2): Spielname aus dem PKG */
            merke_pkg(k, p, VERB(A, vorsatz, x), e->groesse, NULL);   /* NEU 1.0.8 (Befund 12): mit Spielnummer und Art, zuerst unter "Sonstiges" */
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

/* ---------------------------------------------------------------
 * Die Suche
 * --------------------------------------------------------------- */
static bool abbruch_kern(void *c) { return ((kern *)c)->abbruch; }
/* NEU 1.4 (PS5-Prüfung 26.11.2026): schon für den Selbstschutz vor der Suche - "Abbrechen" wirkt ab dem ersten Augenblick */
void kern_abbruch_verbinden(kern *k) { if (k && k->S) { k->S->abbruch = abbruch_kern; k->S->abbruch_ctx = k; } }

/* NEU 1.0.6 (PS5-Test 28.10.2026, da_Chris86: "Benutzerfreundlichkeit"): die Daten eines Jailbreak-Tools stehen direkt unter
 * seiner Tool-Kachel (eingerückt mit "   – "), jeder Eintrag bleibt einzeln wählbar (nur Tool, nur Daten oder beides).
 * Zugeordnet wird nur, wenn genau EINE Kachel passt - sonst bleibt der Eintrag, wo er war. */
static const char *tool_schluessel(kern *k, const char *s)
{
    size_t n = strlen(s); char *o = a_hole(A, 4 * n + 1); size_t j = 0;
    for (size_t i = 0; i < n; i++) { char c = s[i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o[j++] = c;
                                     else if (c == '+') { memcpy(o + j, "plus", 4); j += 4; } }   /* NEU 1.0.7 (PS5-Test 03.11.2026): "Shadow Mount+" = ShadowMountPlus_1.7-beta7.elf */
    o[j] = 0; return o;
}
static const char *const TOOL_ALIAS[][2] = { { "PLDM00001", "pldmgr" }, { "PKGM00001", "pkgmgr" }, { "APDU00001", "ps5appdumper" },
                                             { "PSGC50001", "gamecompressor" }, { "LZGC50001", "amprstudio" }, { NULL, NULL } };
/* 1.8 (da_Chris86 09.12.2026 15:27/15:33: "ps5_autoloader gehört zu keinem JB"): die festen Zuordnungen WKAL00001 und LITE00001 ->
 * ps5_autoloader (seit 1.0.8 Befund 14 bzw. 1.7) sind entfernt. Den Ordner lesen alle Autoloader - ps5-unified-autoloader von itsPLK
 * (Y2JB, BD-JB, Lua; README: ohne autoload.txt startet er den mitgebrachten Payload Manager), der WebKit-Autoloader, PS5 LiteJB,
 * BD-UN-JB-Poops. Er steht immer für sich unter Sonstiges (kern_art.c autoload_liste). */
static const char *tool_alias(const char *id)
{
    /* NEU 1.0.7 (da_Chris86 01.11.2026 23:22): Game Compressor = PSGC50001 (/data/GameCompressor), LZ4-Game-Compressor = LZGC50001
     * (/data/AMPRStudio) - Belege doku/recherche_tools_B_2026-10-31.md */
    /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 14): WebKit Autoloader (itsPLK, WKAL00001) liest autoload.txt und die Payloads aus dem Ordner
     * ps5_autoloader (oben auf dem USB-Laufwerk, sonst /data/ps5_autoloader) - README github.com/itsPLK/ps5-webkit-autoloader */
    for (int i = 0; TOOL_ALIAS[i][0]; i++) if (!strcmp(TOOL_ALIAS[i][0], id)) return TOOL_ALIAS[i][1];
    return "";
}
/* NEU 1.4: rückwärts - zu welcher Kennung gehört der Daten-Ordner laut fester Liste? (z. B. /data/AMPRStudio -> LZGC50001) */
static const char *tool_alias_kennung(kern *k, const char *ordner)
{
    const char *s = tool_schluessel(k, ordner);
    for (int i = 0; TOOL_ALIAS[i][0]; i++) if (!strcmp(TOOL_ALIAS[i][1], s)) return TOOL_ALIAS[i][0];
    return NULL;
}
/* NEU 1.0.7 (Recherche 31.10.2026, Quellcode LZ4 Game Compressor ampr-ps5/standalone/library.h mountFolderView): Der LZ4 Game
 * Compressor blendet den gewählten Spielordner schreibgeschützt (nullfs) unter <Tool-Ordner>/folder-source ein. Das ist das ORIGINAL
 * des Spiels, keine Kopie (da_Chris86s PS5: /data/AMPRStudio/folder-source = F1 25 von der M.2, 86 GB). Damit es weder mitgezählt noch
 * mitgelöscht wird, steht so ein Tool-Ordner als sein Inhalt OHNE folder-source in den Pfaden (die Löschschicht lehnt eingehängte
 * Ordner zusätzlich ab). f->ToolOrdner merkt sich den Tool-Ordner für Name und Art der Zeile. Ist sonst nichts drin: kein Eintrag. */
static void ohne_eingeblendete_ordner(kern *k, pliste *liste)
{
    pliste neu = {0};
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        bool betroffen = false;
        sliste pf = {0};
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            dliste *dl = h_m(p, "^/user/data/(homebrew/)?[^/]+$") ? s_liste(k->S, p, false) : NULL;
            bool hat = false;
            for (int x = 0; dl && x < dl->n; x++) if (dl->e[x].ist_ordner && !strcmp(dl->e[x].name, "folder-source")) hat = true;
            /* 31.10.2026 (da_Chris86: "Du entscheidest"): LEERES folder-source = nichts eingeblendet (z. B. nach Neustart) - dann ist es
             * nur ein Rest-Ordner und geht mit dem Tool-Ordner mit. Nicht lesbar = wie eingeblendet behandeln. Wird inzwischen doch
             * eingeblendet, lehnt die Löschschicht ab (zugriff_datei.c baum_pruefen/baum_loeschen: einbindung). */
            if (hat) { dliste *fs = s_liste(k->S, VERB(A, p, "/folder-source"), false); if (fs && fs->n == 0) hat = false; }
            if (!hat) { sl_add(A, &pf, p); continue; }
            betroffen = true;
            if (!f->ToolOrdner) f->ToolOrdner = p;
            for (int x = 0; x < dl->n; x++) if (strcmp(dl->e[x].name, "folder-source")) sl_add(A, &pf, VERB(A, p, "/", dl->e[x].name));
        }
        if (betroffen) {
            if (pf.n == 0) continue;                         /* nur der eingeblendete Spielordner: nichts anzubieten */
            f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf);
        }
        pl_add(A, &neu, f);
    }
    *liste = neu;
}

/* NEU 1.0.7 (da_Chris86 31.10.2026): bekannte Homebrew-Tools - ihre Daten-Ordner unter /user/data stehen auch ohne Kachel unter "Apps".
 * Schlüssel wie tool_schluessel (klein, nur Buchstaben/Ziffern). Belegt durch die Ordner auf da_Chris86s PS5 (Exe-Protokoll 30.10.2026)
 * und die dazugehörigen Tools; die Liste wird mit der Repository-Liste von nexgen999 erweitert. Unbekannte Ordner -> "Sonstiges". */
static const char *const BEKANNTE_TOOLS[] = { "pldmgr", "pkgmgr", "bfpilot", "orbitstore", "shadowmount", "ps5upload", "gamecompressor",
                                              "homebrew", "nanodns", "etahen", "spectrumlibrary", "playden", "zftpd", "blackbox", "blackboxv2",
                                              "ps5autoloader",   /* bekannt (keine Zuordnung per Namensvergleich); seit 1.8 unter Sonstiges, nicht Apps (da_Chris86 09.12.2026) */
                                              /* NEU 1.0.7 (Recherche 31.10.2026, doku/recherche_tools_*.md, recherche_tooldaten_*.md): Daten-Ordner aus dem Quellcode der Tools */
                                              "cheatrunner", "garlic", "liveshell", "neoenabler", "neosettings", "onionhen", "ps4mount", "dumpforge", "ps5dumpforge",
                                              "wfm", "ps5save", "orbitstore", "amprstudio", "ps5appdumper", "elfarsenal", "goldhen", "psxs5", "exfat2ampr",
                                              "ps5suitefancfg", "user",
                                              "ps5library",   /* NEU 1.0.10: PS5 Library (ELF, /data/ps5-library: Kataloge, Einstellungen, Downloads - laut README) */
                                              "krakenmount",   /* NEU 1.4 (PS5-Test da_Chris86 28.11.2026 14:47: /data/krakenmount stand unter Sonstiges "Inhalt
                                                                * unklar" - die Programmdatei lag nicht mehr im Ordner, ShadowKraken nennt ihn als eigenen): der
                                                                * Datenordner von Kraken Mount, immer unter Apps. Die Zwischenspeicher der Spiele darin regelt
                                                                * weiter kraken_spiele (gehören zum Spiel) */
                                              NULL };   /* "user" = /data/user/patches von ps-patch-system (Patch Manager, APP_DATEN) */
/* NEU 1.0.9 (#146, Christian 08.11.2026 08:12 zum ProsperoStore: "die alle sauber zu löschen dann wieder"): Daten-Ordner unter /data der
 * meistgenutzten Apps aus dem Katalog von ProsperoStore (darkxex/ps5-homebrew-catalog @d22b744, die 50 mit den meisten Likes und
 * Kommentaren) - je App im Quellcode nachgesehen, nur gelesen; Belege in doku/recherche_prosperostore_2026-11-08.md. Nur der eigene Ordner
 * der App, keine gemeinsam benutzten Ablagen (games, roms, xbox360, evoplayer, downloads). Gebraucht für: die feste Zuordnung zur Kachel mit
 * dieser Kennung (kachel_bloecke, vor dem Namensvergleich - "prospero-win" heißt nicht wie "PC5"); "bekannt" (ohne die App unter Apps statt
 * unter Sonstiges, in der Zeile "gehört zu <App>"); und wo darin nachweislich eigene Dateien liegen, was das ist (rot, "endgültig weg"). Wo
 * das nur manchmal so ist (games, roms, saves, memcards ...), erkennt es wie bisher wichtiger_inhalt. */
typedef struct { const char *id, *app, *ordner, *w_de, *w_en; } app_daten;
static const app_daten APP_DATEN[] = {
    { "PPSA99008", "ProsperoEden", "prosperoeden", NULL, NULL },
    { "PPSA99874", "ProsperoCraft", "ProsperoCraft", NULL, NULL },
    { "PPSA99000", "ProsperoStore", "prosperostore", NULL, NULL },
    { "PPSA11018", "PC5 / Prospero Win", "prospero-win", TW("deine Windows-Spiele, Schlüssel und Spielstände", "your Windows games, keys and saves") },
    { "PPSA99203", "PS5SX2", "PCSX2", NULL, NULL },
    { "PPSA99764", "Porpoise", "porpoise", NULL, NULL },
    { "PPSA99810", "PSBox Cloud Gaming", "psbox", NULL, NULL },
    { "PPSA99360", "PS5-ECAM", "ps5cemu", NULL, NULL },
    { "PPSA99515", "Emby5", "Emby5", NULL, NULL },
    { "PPSA99474", "Twispero", "ps5twitch", NULL, NULL },
    { "PPSA99002", "ProsperoLight", "prosperolight", NULL, NULL },
    { "PPSA90212", "Breath of the Wild", "savagewind", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA90210", "Prospero Themes", "prospero-themes", NULL, NULL },
    { "PPSA74126", "Stremio Plus", "Stremio", TW("deine heruntergeladenen Filme und Serien", "your downloaded movies and shows") },
    { "PPSA92878", "Breeze", "breeze", NULL, NULL },
    { "PPSA97358", "XPSemu", "xpsemu", NULL, NULL },
    { "PPSA97358", "XPSemu", "xemu", NULL, NULL },
    { "PPSA99030", "Forever Launcher", "forever", NULL, NULL },
    { "PPSA99320", "Ship of Harkinian", "soh", TW("Spielstände und die Spieldaten aus deinem eigenen ROM", "saves and the game data made from your own ROM") },
    { "PPSA99350", "Steam Remote Play", "steamlink-ps5", NULL, NULL },
    { "PPSA99025", "reUndr (NFS: Underground)", "nfsu1", TW("Spieldateien aus deinem eigenen Disc-Abbild", "game files from your own disc image") },
    { "PPSA99062", "ORION Media Center", "orion", NULL, NULL },
    { "PPSA99170", "MihawkOS", "ps5proton", TW("deine Windows-Umgebung mit Steam-Anmeldung und Spielen", "your Windows environment with Steam sign-in and games") },
    { "PPSA85300", "VLC", "vlc", NULL, NULL },
    { "PPSA98510", "SwanStationPS5", "SwanStationPS5", NULL, NULL },
    { "PPSA99003", "ProsperoTV", "prosperotv", NULL, NULL },
    { "PPSA99842", "Trophy Manager", "trophy-manager", TW("Trophäen-Sicherungen", "trophy backups") },
    /* NEU 1.6 (PS5-Test da_Chris86 07.12.2026: /data/ProsperoMgr stand unter Sonstiges): darin liegt die Installationsdatei von Prospero Manager
     * (PMGR09999) selbst - der Ordner der App */
    { "PMGR09999", "Prospero Manager", "ProsperoMgr", NULL, NULL },
    /* NEU 1.6 (Rückmeldungen 1.3-1.5, 07.12.2026: unter Sonstiges bei 20-28 Konsolen) - je im Quellcode belegt:
     * Playtendoh (premohq/PlayTendoh site/guide/files.md, Kennung PPSA99360 wie ps5cemu): je System ein eigener Ordner mit Spielen, Schlüsseln
     * und Spielständen; EglantinePS5 (heydemoura/EglantinePS5 README, PPSA98515): /data/eglantineps5 (Spiele, Schlüssel, Firmware) - den
     * Ordner nutzt auch Playtendoh; Itemzflow (Kennung ITEM00001, Phoenixx1202/LegacyJB legacyjb/source/main.cpp prepare_itemzflow_filesystem) */
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "cemu", TW("deine Wii-U-Spiele, Schlüssel und Spielstände", "your Wii U games, keys and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "azahar", TW("deine 3DS-Spiele und Spielstände", "your 3DS games and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "melonds", TW("deine DS-Spiele, BIOS und Spielstände", "your DS games, BIOS and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "eden", TW("deine Switch-Spiele, Schlüssel und Firmware", "your Switch games, keys and firmware") },
    { "PPSA98515", "EglantinePS5", "eglantineps5", TW("deine Switch-2-Spiele, Schlüssel und Firmware", "your Switch 2 games, keys and firmware") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "eglantineps5", TW("deine Switch-2-Spiele, Schlüssel und Firmware", "your Switch 2 games, keys and firmware") },
    { "ITEM00001", "Itemzflow", "itemzflow", NULL, NULL },
    { "PPSA99773", "PShare", "pshare", TW("deine gespeicherten Dateien", "your saved files") },
    { "PPSA27360", "PS5NAS", "ps5share", TW("Anmeldungen, Schlüssel und gespeicherte Passwörter (Tresor)", "sign-ins, keys and saved passwords (vault)") },   /* NEU 1.9 (Wächter 10.12.2026): adriend1102/PS5NAS docs/GUIA.md - users.conf, master.key, sessions.conf, tls/, SSH-Schlüssel, vault/<Nutzer> */
    { "PPSA99991", "YouTube Max'd", "youtube-maxd", NULL, NULL },
    { "PPSA99001", "ProsperoRadio", "prosperoradio", NULL, NULL },
    { "PPSA96024", "Chiral-FTP", "chiral-ftp", NULL, NULL },
    { "PPSA99318", "Art Swap", "artswap", NULL, NULL },
    /* NEU 1.0.9 (PS5-Test 09.11.2026 18:58): Patch Manager = ps-patch-system von illusionyy (github.com/illusionyy/ps-patch-system, nur gelesen):
     * Kachel ILNY26228 mit deeplinkUri http://127.0.0.1:23900 (laut Anleitung seine Seite), Patches in /data/user/patches (xml_orbis,
     * xml_prospero), Zwischenspeicher /data/user/patch_backup; auf da_Chris86s PS5 Kachel und Ordner in derselben Minute angelegt */
    { "ILNY26228", "Patch Manager", "user", TW("deine Spiel-Patches und ihre Sicherungen", "your game patches and their backups") },
    /* NEU 1.0.10 (Christian 10.11.2026, Erkennungsliste; Belege in doku/recherche_beliebteste_2026-11-09.md, Quellcode nur gelesen):
     * Playden (leolobato/playden-ps5: README, tools/title-remover/main.c) - drei eigene Ordner; seine Spiel-Kacheln FAKE78xxx stehen
     * seit 1.0.10 in seinem Block (kachel_bloecke, playden_spiele - bis 1.0.9: geschützt, "nur in Playden entfernen") */
    { "FAKE77031", "Playden", "playden", NULL, NULL },   /* was darin liegt, sagt kern_art.c (Spielstände der PC-Spiele) */
    { "FAKE77031", "Playden", "playden-games", TW("deine PC-Spiele", "your PC games") },
    { "FAKE77031", "Playden", "playden-import", TW("PC-Spiele, die du zum Importieren abgelegt hast", "PC games you put there to import") },
    /* weitere Apps aus den Top 50 von ProsperoStore (Downloads) - je der eigene Ordner, Beleg Datei:Zeile in der Recherche */
    { "PPSA97510", "PSXS5", "PSXS5", TW("deine Spiele, Cover und BIOS-Dateien", "your games, covers and BIOS files") },
    { "PPSA92000", "RecompStore", "recompstore", NULL, NULL },
    { "PPSA99922", "Snes9x PS5", "snes9x", TW("deine ROMs", "your ROMs") },
    { "PPSA99064", "Mupen64Plus PS5", "mupen64plus", TW("deine ROMs und Cheats", "your ROMs and cheats") },
    { "PPSA99004", "ProsperoAI", "prosperoai", TW("heruntergeladene KI-Modelle (groß)", "downloaded AI models (large)") },
    { "PPSA98766", "DriftCheck", "driftcheck", NULL, NULL },
    { "PPSA99594", "Alembic", "alembic", NULL, NULL },
    { "PPSA76677", "RommPS", "romm-sync", NULL, NULL },
    { "PPSA99997", "Nuvio PS5", "nuvio", NULL, NULL },
    { "PPSA99930", "Forwarder Manager", "ps5fwdgen-dev", NULL, NULL },
    /* ein Ordner, zwei Kennungen (zwei Apps bzw. ein Spiegel): fest zu der Kachel, die wirklich installiert ist (kern_bekannte_app_ids) */
    { "PPSA99995", "PC5 / Prospero Win", "prospero-win", TW("deine Windows-Spiele, Schlüssel und Spielstände", "your Windows games, keys and saves") },
    { "PPSA99016", "ProsperoEden", "prosperoeden", NULL, NULL },
    /* NEU 1.9 (Auswertung der Rückmelde-Protokolle 18.12.2026: in 1.8 standen diese Ordner bei vielen Nutzern unter Sonstiges, ihr Besitzer
     * war in anderen Protokollen über die Programmdatei der App klar - "Home Screen Manager -> /data/homescreenmanager" 100x, ProsperoWeb 69x,
     * Parallax Browser 58x, FBNeo PS5 54x, Game Shop 41x, isShelf 16x, PS Play 3.0 7x; dazu Zuordnungs-Test .102 17.12.2026: die App aus dem
     * ProsperoStore-Katalog einmal gestartet, genau dieser Ordner entstand - Home Screen Manager, ProsperoWeb, PKG Folderizer, Parallax
     * Browser, isShelf, FBNeo, OGBox). Kennung laut Katalog (darkxex/ps5-homebrew-catalog apps/<Kennung>.json). PKG Folderizer nicht hier
 * (Prüfung 696 P2-1: PPSA99180 trägt laut namensliste/titel_homebrew.tsv auch "Port World") - steht ohne Kennung in PROG_DATEN. */
    { "PPSA97979", "Home Screen Manager", "homescreenmanager", NULL, NULL },
    { "PRWB00001", "ProsperoWeb", "prosperoweb", NULL, NULL },
    { "PPSA99207", "Parallax Browser", "ps5webkit", NULL, NULL },
    { "PPSA99541", "isShelf", "console-shelf", NULL, NULL },
    { "PPSA99924", "FBNeo PS5", "fbneo", NULL, NULL },
    { "PPSA99251", "OGBox", "ogbox", NULL, NULL },
    { "PPSA87500", "Game Shop", "gameshop", NULL, NULL },
    { "PSPL47000", "PS Play 3.0", "ps_play", NULL, NULL },
    /* NEU 1.9 (Wächter 18.12.2026, je Quelle gelesen; Zuordnungs-Test .102 18.12.2026: alle drei Ordner landeten schon über das Rezept bei
     * ihrer App, aber als "Einstellungen - neu einrichten"):
     * Super Odyssey (MooBooMaboo/super-odyssey-ps5 README): in /data/odyssey/import legt der Nutzer sein eigenes Spiel (NSP/XCI, Update) und
     * seine prod.keys von der eigenen Switch, /data/odyssey/extracted ist das entpackte Spiel - nicht wiederzubeschaffen, darum rot.
     * Ghost VR (theghostonline1/Ghost-VR MANUAL.md): /data/ghostvr mit Mods (mods), Nexus-Mods-Anmeldung (nexus), /data/tgovr vom
     * Hintergrundprogramm TGOVR (Firmware-Dateien) - Prüfung 697 (P2): Kennung PPSA99480 hat auch RadioPS5, darum ohne Kennung in PROG_DATEN.
     * PS5 Volume Bridge (HulkHogan420/ps5-volbridge README): /data/ps5vol = config.ini, eigene Ausgabe-Profile, Zugangsschlüssel der Geräte -
     * neu koppelbar, darum ohne roten Text. Die zweite Kachel VOLB00001 legt ihr Hintergrundprogramm an (nicht getestet). */
    { "PPSA90310", "Super Odyssey", "odyssey", TW("dein eigenes Spiel (NSP/XCI) und deine prod.keys von deiner Switch", "your own game (NSP/XCI) and your prod.keys from your Switch") },
    { "PPSA91085", "PS5 Volume Bridge", "ps5vol", NULL, NULL },
    /* NEU 1.9 (Wächter 05.-22.12.2026, Notiz areas/ps5-cleanup-ueberwachung; da_Chris86 22.12.2026 19:30 "die neuen Wächterfunde bauen wir
     * noch bitte mit ein"): Datenordner, deren Namen nicht zur App passen - je laut Quellcode bzw. README der App (Quelle in der Notiz) */
    { "PPSA99461", "Ghost Play", "ghostplay", NULL, NULL },                    /* theghostonline1/Ghost-Play README */
    { "PPSA99490", "Ghost Launcher", "ghostlauncher", NULL, NULL },            /* theghostonline1/Ghost-Launcher src/data/install.js */
    { "PPSA99460", "Ghost Stream", "ps5stream", NULL, NULL },                  /* Ghost-Launcher-Quellcode: Ghost Stream nutzt /data/ps5stream */
    { "PPSA91290", "WheelPad", "wheelprobe", NULL, NULL },                     /* Shadow1363/WheelSupport */
    { "PPSA96505", "SmashStation Ultimate", "opensmash", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },   /* geeohgeesus/SmashStation-Ultimate */
    { "PPSA96464", "BarrelRollPS64", "sar-ps5", TW("Spielstände und die Spieldaten aus deinem eigenen ROM", "saves and the game data made from your own ROM") },   /* geeohgeesus/BRPS64 */
    { "PPSA99021", "Mariachii", "mariachii", TW("deine ROMs", "your ROMs") },  /* mihawk-99/PS5_Mariachii */
    { "PPSA77450", "Disc Dumper", "disc dumps", TW("Spieldateien aus deinem eigenen Disc-Abbild", "game files from your own disc image") },   /* Spolaryzowany/Disc-Dumper-PS5 */
    { "PPSA99587", "PS5 PC Game Launcher", "ps5steam", TW("deine Windows-Umgebung mit Steam-Anmeldung und Spielen", "your Windows environment with Steam sign-in and games") },   /* alter Name vor der Umbenennung (sysophelper-droid/ps5pcgl) */
    { "PPSA99060", "EarthRitu", "nimbus", NULL, NULL },                        /* ProsperoStore-Katalog/Quellcode: /data/nimbus */
    { "PPSA99813", "Prospero Chain", "AstralChain", NULL, NULL },              /* FSKiller/Prospero-Chain */
    { "PPSA99732", "ChaosControl 2", "chaoscontrol-2", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },   /* BaZZtian/ChaosControl-2-Battle */
    { "PPSA99033", "Supermodel", "supermodel", TW("deine ROMs", "your ROMs") },
    { "PPSA99888", "MHGURecomp PS5", "mhgu", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA98720", "Breath of the Wild VR", "botwvr", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA88127", "ApazPlayer", "apazplayer", NULL, NULL },
    { "PPSA97350", "PS5VR", "ps5vr", NULL, NULL },
    { "PPSA98649", "OdinStation", "OdinStation", NULL, NULL },
    { NULL, NULL, NULL, NULL, NULL } };
/* NEU 1.0.10 (Christian 11.11.2026, universelle Erkennung): REZEPT der Programme ohne Kachel (ELF-Payloads, etaHEN-Plugins, lose eboot.bin).
 * Jedes Programm hat den Ordner, in den es schreibt, im Klartext in seiner Datei stehen ("/data/ps5upload/..."). rezept_payloads liest die
 * Programmdateien in den Homebrew-Zonen (/data, oben auf USB und M.2) und merkt sich je Programm seinen eigenen Ordner: den, den es am
 * häufigsten nennt (gemeinsame Ordner wie homebrew, etaHEN, games zählen nie). Ordner -> Programmname. Gilt nur für die laufende Suche. */
typedef struct { const char *name, *id; } rez_prog;   /* id: Kennung der Kachel, wenn das Programm zu einer gehört (sonst NULL) */
static mtab REZ;
static bool REZ_AN = false;
static kern *REZ_K = NULL;
static mtab REZ_ALLE;        /* NEU 1.3 (PS5-Test 21.11.2026): Ordner -> sliste* aller Programme, die ihn klar als eigenen haben ("Name\tKennung") - auch wenn es zwei sind */
/* NEU 1.8 (da_Chris86 12.12.2026 21:26, PS5 Center und PS5 Backup Center: "Universell bitte"): jede Programmdatei, die das Rezept ganz gelesen
 * hat, bekommt einen Schlüssel (Größe und Prüfwert über den ganzen Inhalt). Liegt dieselbe Datei im Ordner einer installierten App
 * (/data/homebrew/<Kennung>/...), bringt diese App sie mit - eine Kopie anderswo (Payload Manager, Stick) gehört dann zu dieser App
 * (bzw. zu allen Apps, die sie mitbringen). Keine Liste einzelner Apps, nur der Vergleich der Dateien. */
static mtab PROG_SCHL;       /* Pfad -> Schlüssel "Größe:Prüfwert" (nur ganz gelesene Programmdateien) */
static mtab PROG_APPS;       /* Schlüssel -> sliste* der Kennungen installierter Apps, in deren Ordner diese Datei liegt */
static mtab PROG_NENNT;      /* NEU 1.8: Pfad -> "|Ordner|Ordner|...|" - alle /data-Ordner, die diese ganz gelesene Programmdatei nennt */
static mtab PROG_ALLE;       /* jede gesammelte Programmdatei, gelesen oder nicht (Prüfung 667: eine nicht gelesene darf nicht übersehen werden) */
static mtab REZ_GENANNT;     /* Codex-Prüfung 156: jeder Ordner, den irgendein gelesenes Programm nennt (auch ohne klaren Gewinner) */
static bool REZ_UNVOLL = false; static char REZ_GRUND[240]; static int REZ_GRUENDE;   /* NEU 1.9 (Christian 23.12.2026): Protokoll nennt, warum nicht alles lesbar war */
static void rez_unvoll(const char *was, const char *pfad, const char *name)
{
    REZ_UNVOLL = true; REZ_GRUENDE++;
    if (!REZ_GRUND[0]) snprintf(REZ_GRUND, sizeof REZ_GRUND, "%s: %s%s%s", was, pfad ? pfad : "", name ? "/" : "", name ? name : "");
}   /* Codex-Prüfung 157: nicht alles Genannte erfasst - dann keine Aussage "von keinem Programm genannt" */   /* Codex-Prüfung 155: der Inhalt liegt im Speicher dieser Suche - mit ihr vergessen (kern_rezept_frei) */
static const rez_prog *rezept_eintrag(const char *ordner)
{
    if (!REZ_AN || !ordner || !ordner[0]) return NULL;
    return mt_hole(&REZ, ordner);
}
static const char *rezept_programm(const char *ordner) { const rez_prog *r = rezept_eintrag(ordner); return r ? r->name : NULL; }
bool kern_rezept_aktiv(void) { return REZ_AN; }
void kern_rezept_aus(void) { REZ_AN = false; REZ_UNVOLL = false; REZ = mt_neu(true); REZ_ALLE = mt_neu(true); REZ_GENANNT = mt_neu(true); REZ_K = NULL;
                             PROG_SCHL = mt_neu(false); PROG_APPS = mt_neu(true); PROG_ALLE = mt_neu(false); PROG_NENNT = mt_neu(false); }   /* NEU 1.8; Prüfung 668: Pfade mit Groß/Klein */
/* NEU 1.8 (Blindtest 12.12.2026): true = das Rezept hat diese Programmdatei ganz gelesen und sie nennt den Ordner /data/<ordner> NICHT */
static bool prog_nennt_nicht(const char *pfad, const char *ordner)
{
    if (getenv("TEST_OHNE_NENNT")) return false;   /* nur Test (Lauf 13): beweist, dass die große Datei wirklich nicht gelesen wurde */
    const char *s = pfad && ordner && ordner[0] && !strchr(ordner, '/') ? mt_hole(&PROG_NENNT, pfad) : NULL;
    if (!s) return false;
    size_t n = strlen(ordner);
    /* Prüfung 668 (P2): ohne Groß/Klein - das Rezept merkt sich je Name nur die zuerst gesehene Schreibweise; Prüfung 669: mit demselben
     * Vergleich wie seine Tabelle (txt_gleich_ci, auch Umlaute und andere Schriften) */
    (void)n;
    char w[260];
    for (const char *p = strchr(s, '|'); p && p[1]; p = strchr(p + 1, '|')) {
        const char *e = strchr(p + 1, '|'); size_t l = e ? (size_t)(e - p - 1) : strlen(p + 1);
        if (l >= sizeof w) return false;   /* zu lang: im Zweifel "nennt" */
        memcpy(w, p + 1, l); w[l] = 0;
        if (txt_gleich_ci(w, ordner)) return false;
    }
    return true;
}
/* NEU 1.9 (Zuordnungs-Test .102 17.12.2026: homebrew/kodi-psmc stand unter Sonstiges "neu herunterladen"): Daten-Ordner bekannter Apps IN
 * /data/homebrew (kein Kennungs-Ordner), je im Quellcode belegt - getrennt von APP_DATEN, dort zählt ein gleichnamiger Ordner in homebrew nie
 * (Codex-Prüfung 137). PS5MC (Kodi 22, Notedop/xbmc-ps5 xbmc/platform/ps5/main.cpp HOME_PATH "/data/homebrew/kodi-psmc", darin .kodi =
 * Kodis Benutzerordner mit Einstellungen, Add-ons und Mediathek). Gebraucht für: die feste Zuordnung zur Kachel mit dieser Kennung
 * (besitzer_teil), ohne die App unter Apps mit "gehört zu" (bereiche_107, kern_art.c), rot mit dem, was darin liegt (kern_art.c wichtig_was). */
static const app_daten HB_DATEN[] = {
    { "PPSA99420", "PS5MC (Kodi)", "kodi-psmc", TW("deine Add-ons und Mediathek", "your add-ons and media library") },
    /* NEU 1.9 (.102 20.12.2026: homebrew/dev.conf stand unter Sonstiges "neu herunterladen"): MihawkOS (PPSA99170) nennt die Datei in seiner
     * Programmdatei: "/data/homebrew/dev.conf is missing ... and the access daemon stops without it" (DEV_SERVER=127.0.0.1, DEV_PORT=8080) */
    { "PPSA99170", "MihawkOS", "dev.conf", NULL, NULL },
    { NULL, NULL, NULL, NULL, NULL }
};
const char *kern_hb_app(const char *ordner, const char **id, const char **wichtig)
{
    if (id) *id = NULL;
    if (wichtig) *wichtig = NULL;
    if (!ordner) return NULL;
    for (int i = 0; HB_DATEN[i].id; i++) if (h_gleich(ordner, HB_DATEN[i].ordner)) {
        if (id) *id = HB_DATEN[i].id;
        if (wichtig && HB_DATEN[i].w_de) *wichtig = T(HB_DATEN[i].w_de, HB_DATEN[i].w_en);
        return HB_DATEN[i].app;
    }
    return NULL;
}
/* NEU 1.8: Kennungen der installierten Apps, die genau diese Programmdatei mitbringen (NULL = keine bzw. nicht ganz gelesen) */
static const sliste *prog_apps(const char *pfad)
{
    const char *s = pfad ? mt_hole(&PROG_SCHL, pfad) : NULL;
    return s ? mt_hole(&PROG_APPS, s) : NULL;
}
bool kern_rezept_genannt(const char *ordner) { return !REZ_AN || REZ_UNVOLL || !ordner || mt_hat(&REZ_GENANNT, ordner); }   /* im Zweifel: genannt */
void kern_rezept_frei(kern *k) { if (k && k == REZ_K) kern_rezept_aus(); }
/* NEU 1.0.10: alle Kennungen, denen ein Ordner gehört (ein Ordner kann zu zwei Kacheln gehören, z. B. prospero-win). Anzahl, höchstens max */
int kern_bekannte_app_ids(const char *ordner, const char **ids, int max)
{
    int n = 0;
    if (!ordner) return 0;
    for (int i = 0; APP_DATEN[i].id && n < max; i++) if (h_gleich(ordner, APP_DATEN[i].ordner)) {
        bool schon = false;
        for (int j = 0; j < n; j++) if (!strcmp(ids[j], APP_DATEN[i].id)) schon = true;
        if (!schon) ids[n++] = APP_DATEN[i].id;
    }
    return n;   /* Codex-Prüfung 156: das Rezept macht nie eine feste Zuordnung zu einer Kachel - das bleibt beleg_aus_programmen */
}
/* NEU 1.6 (Rückmeldungen 1.3-1.5, 07.12.2026: in 219 Protokollen steht "Ordner unter Sonstiges", am häufigsten Dateien und Ordner von Payloads
 * ohne Kachel): Namen direkt in /user/data, die ein Payload anlegt - je im Quellcode bzw. in der Programmdatei belegt. Gilt wie APP_DATEN
 * (unter Apps statt Sonstiges, "gehört zu ..."), nur ohne Kennung: eine feste Zuordnung zu einer Kachel gibt es dafür nicht. */
typedef struct { const char *muster, *app, *w_de, *w_en; } prog_daten;
static const prog_daten PROG_DATEN[] = {
    /* VIVR / Frame Generation für GTA VI (thenayr/vivr native/vivr_migrate.inc VIVR_OURS: was ältere Fassungen direkt in /data legten; neu in
     * /data/vivr). Prüfung 628: die Dateien des Grafiktreibers (VIVR_DRIVER: ps5-lsfg-agc.txt, ps5-lsfg-dbg.txt, ps5-isa*, ps5-devmem.txt,
     * ps5-hang*) zählt VIVR selbst nicht zu sich - sie bleiben "Inhalt unklar" */
    /* Test auf der Testkonsole 16.12.2026: auto-mvfg120.elf (Swordpdf/ps5-mvfg 0.9) legt ps5-fg-auto.pid, ps5-fg-autoarm, ps5-fg-patch-noblur
     * und ps5-fg-preset-auto an - dieselben Namen wie ältere VIVR-Fassungen (vivr_migrate.inc). Beide möglich: beide nennen, nicht raten */
    { "(?i)^ps5-fg-.*$", "VIVR / ps5-mvfg (GTA VI)", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test .102 17.12.2026: /data/ps5-fg stand unter Sonstiges "Inhalt unklar"): auto-mvfg120.elf (ps5-mvfg) nennt
     * "/data/ps5-fg" und schreibt darin settings.txt, settings.applied, report.zip, report-prev.zip ("%s/settings.applied") - sein zweiter
     * Ordner neben ps5-framegen-logs (das Rezept nimmt je Programm nur den meistgenannten). Nur ps5-mvfg: VIVR legt seine Dateien in
     * /data/vivr (thenayr/vivr native/vivr_dir.h VIVR_DIR), die ps5-fg-* in /data selbst sind laut vivr_dirs.inc die von ps5-mvfg */
    { "(?i)^ps5-fg$", "ps5-mvfg (GTA VI)", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test .102 17.12.2026, Stufe C: Programmdateien aus dem Payload Manager genommen - diese Ordner standen dann unter
     * Sonstiges, obwohl ihre Programme sie im Klartext nennen; mit der Programmdatei ordnete sie bisher nur das Rezept zu):
     * ps5-framegen-logs (auto-mvfg120.elf, ps5-mvfg: ps5-fg-loader.txt, ps5-fg-sensors.txt ...), lpz (lpz_framegen.elf, 75x "/data/lpz"),
     * vi-patch (vi-patch.elf, 48x "/data/vi-patch"), fileden (fileden.elf, "/data/fileden"). Nur Einstellungen und Protokolle - gelb */
    { "(?i)^ps5-framegen-logs$", "ps5-mvfg (GTA VI)", NULL, NULL },
    { "(?i)^lpz$", "LPZ Framegen", NULL, NULL },
    { "(?i)^vi-patch$", "VI-Patch", NULL, NULL },
    { "(?i)^fileden$", "FileDen", NULL, NULL },
    /* NEU 1.9 (Rückmelde-Protokolle 18.12.2026, in 1.8 unter Sonstiges): /data/linuxdebug nennen die Linux-Lader als eigenen Ordner
     * (bazzite-bootc-loader 53x, ps5-linux-loader-all10 24x, ps5-linux-loader 9x); /data/patchdl nennt patchdl.elf (203x) */
    { "(?i)^linuxdebug$", "PS5 Linux Loader / Bazzite Loader", NULL, NULL },   /* Prüfung 696 (P3-3): beide nennen, nicht raten */
    { "(?i)^pkg-folderizer$", "PKG Folderizer", NULL, NULL },   /* Prüfung 696 (P2-1): ohne Kennung - mit Kachel über den Namen */
    /* NEU 1.9 (Wächter 18.12.2026, Prüfung 697 P2): Ghost VR (theghostonline1/Ghost-VR MANUAL.md) - Kennung PPSA99480 hat auch RadioPS5 */
    { "(?i)^ghostvr$", "Ghost VR", TW("deine Mods und deine Anmeldung bei Nexus Mods", "your mods and your Nexus Mods sign-in") },
    { "(?i)^tgovr$", "Ghost VR", NULL, NULL },
    /* ps5upload-13.1.38.elf schreibt "/data/ps5upload_startup.log" - in 1.8 bei 60 Konsolen unter Sonstiges (ohne den Ordner ps5upload daneben) */
    { "(?i)^ps5upload_startup\\.log$", "PS5Upload", NULL, NULL },
    { "(?i)^patchdl$", "PatchDL", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test 17.12.2026, je 12 Konsolen in den Protokollen von 1.8 unter Sonstiges): die Protokolldateien des
     * Grafiktreibers schreibt der Treiber, den VIVR und ps5-mvfg beide mitbringen (Swordpdf/ps5-mvfg driver/ps5vk_compute.c: ps5-lsfg-dbg.txt,
     * ps5-isa.txt, ps5-isa-all.txt; ps5vk_queue.c: ps5-lsfg-agc.txt, ps5-hang*; ps5vk_memory.c: ps5-devmem.txt; dieselben Namen in
     * thenayr/vivr native/tools). Prüfung 628 ließ sie "Inhalt unklar", weil VIVR sie nicht zu seinen eigenen zählt - der Treiber gehört
     * aber zu beiden Programmen; welches von beiden, ist nicht zu erkennen: beide nennen */
    { "(?i)^(ps5-lsfg-(agc|dbg)\\.txt|ps5-isa(-all)?\\.txt|ps5-devmem\\.txt|ps5-hang.*)$", "VIVR / ps5-mvfg (GTA VI)", NULL, NULL },
    { "(?i)^(?!ps5-lsfg-(agc|dbg)\\.txt)(vivr|ps5-lsfg.*|ps5-vr(-prev)?\\.txt|ps5-worker\\.txt|ps5-hotas\\.txt|ps5-(cal|cap|mv|up)-.*|ps5-chain\\.txt|ps5-dcb\\..*|ps5-fwprobe.*|ps5-golden\\.txt|ps5-heap\\.txt|ps5-m3b2b?-ran\\.txt|ps5-mod-ran\\.txt|ps5-peek\\.bin|ps5-probe.*|ps5-pssroff.*|ps5-replica\\.txt|ps5-timing\\.txt|ps5-vi-vr.*|ps5-vk-ok\\.txt)$",
      "VIVR (GTA VI)", NULL, NULL },   /* Prüfung 629: Name ohne deutsche Wörter - die Tabelle wird nicht übersetzt */
    { "(?i)^y2jb-installer$", "Y2JB Installer", NULL, NULL },                                 /* jamesst20/ps5-y2jb-installer src/paths.h */
    { "(?i)^\\.orbit-drive.*$", "Orbit Store", NULL, NULL },                                    /* orbit_store_v1.9.7.elf: ".orbit-drive", ".orbit-drive-%s.tmp" */
    { "(?i)^save_files$", "garlic-savemgr", TW("Spielstände, die garlic gerade bearbeitet", "saves garlic is working on") },   /* garlic-savemgr_v2.0.elf: /data/save_files */
    { "(?i)^garlic-savemgr\\.instance\\.lock$", "garlic-savemgr", NULL, NULL },                /* garlic-savemgr_v2.0.elf */
    { "(?i)^leonida_loader\\.log$", "Leonida Loader", NULL, NULL },                            /* bizkut/OpenLeonidaLoader LeonidaLoader/source/main.c */
    { "(?i)^leonida$", "Leonida Loader", NULL, NULL },                                         /* LeonidaLoader_v0.5b.elf: /data/leonida */
    { "(?i)^legacy_jb(\\.prev)?\\.log$", "LegacyJB", NULL, NULL },                             /* Phoenixx1202/LegacyJB legacyjb/source/main.cpp LEGACY_LOG_PATH */
    { "(?i)^PS5SXHelper\\..*$", "PS5SX2", NULL, NULL },                                         /* Swordpdf/PS5SX2 ps5/dischelper/helper-host/main.c: /data/PS5SXHelper.lock */
    { "(?i)^(gtavi-unlockfps(\\.pid)?|vicetuner)$", "ViceTuner (GTA VI FPS Unlocker)", NULL, NULL },   /* HSgod/ps5-fpsunlocker-gta6 README: /data/vicetuner, früher /data/gtavi-unlockfps */
    { "(?i)^ps5dm$", "PS5 Download Manager", NULL, NULL },                                      /* jpemendonca/PS5-Download-Manager README: /data/ps5dm/ps5dm.txt */
    /* NEU 1.9 (Zuordnungs-Test 17.12.2026, 54 Konsolen unter Sonstiges): garlic-worker (earthonion/garlic-worker src/ps5/savedata.c) hängt
     * beim Entschlüsseln/Neu-Signieren von Spielständen kurz einen Spielstand unter /data/garlic_mnt bzw. /data/garlic_mnt_w<N> ein
     * (sceFsMountSaveData; alte Reste hängt es beim Start selbst wieder aus). Leer ist der Einhängepunkt harmlos (gelb, wird neu
     * angelegt); liegt gerade ein Spielstand darin, gilt er über die Angabe als wichtig (rot, nur einzeln) - nichts darin wegwerfen. */
    { "(?i)^garlic_mnt(_w[0-9]+)?$", "garlic-worker", TW("Spielstände, die garlic gerade bearbeitet", "saves garlic is working on") },
    /* NEU 1.9 (da_Chris86 20.12.2026 21:30: "unter Sonstiges ist vieles durcheinander ... die Daten liegen ja schon auf der Hand, wir
     * müssen es nur richtig lesen"): Namen, die in den Rückmelde-Protokollen 1.3-1.8 am häufigsten unter "Ordner unter Sonstiges" standen
     * (1571 Protokolle, Zahl = Konsolen), je belegt: der Name steht im Klartext in der Programmdatei (626 Programme gelesen: .102, ProsperoStore-
     * Katalog, Payload-Liste itsPLK, JobeesLair, nexgen999-Liste) oder im Quellcode auf GitHub. Liste mit Belegen: Versionen/1.9/Tests/
     * zuordnung_sonstiges_2026-12-20.csv. Allgemeine Ablagen (downloads, logs, tmp, pkgs ...) bewusst nicht - sie gehören keinem Programm allein. */
    { "(?i)^download0$", "Y2JB Installer", NULL, NULL },                                         /* 262: jamesst20/ps5-y2jb-installer src/device/download0.c */
    { "(?i)^y2jb_update\\.zip$", "Y2JB Updater", NULL, NULL },                                  /* 21: itsPLK/y2jb-updater */
    { "(?i)^rpcs3(-ps5)?$", "RPCS3 PS5", NULL, NULL },                                          /* 96+25: lavavex/rpcs3-PS5; ps5directo: "PS3UPDAT.PUP a /data/rpcs3/" */
    { "(?i)^kstuff-.*\\.(log|lock)$", "kstuff", NULL, NULL },                                   /* 83+30+21: kstuff-startup.log, kstuff-loader.log, kstuff-backpork-monitor.lock (Soonniicc/kstuff-a53) */
    { "(?i)^nexHEN$", "nexHEN", NULL, NULL },                                                   /* 25: Datenordner laut ItsJokerZz/nexHEN README (kern_art.c) */
    { "(?i)^dkb-ps5$", "eow-ps5-recomp / orb-ps5-recomp", NULL, NULL },                       /* 83: Cloudiny/eow-ps5-recomp, Cloudiny/orb-ps5-recomp scripts/deploy_ftp.py */
    { "(?i)^poords4$", "PoorDS4", NULL, NULL },                                                 /* 75: PoorDS4 "/data/poords4/game-pad-bridge-last.txt" */
    { "(?i)^web-browser-fullscreen\\.ini$", "ps5-web-browser-fullscreen", NULL, NULL },        /* 72: ps5-web-browser-fullscreen (WFM und Disk Space Analyzer lesen sie nur) */
    { "(?i)^ps5browser(-native-startup\\.log)?$", "PS5 Browser", NULL, NULL },                 /* 69+51: PS5 Browser "/data/ps5browser-native-startup.log" */
    { "(?i)^trophies360$", "Grand Theft Auto IV (Xbox 360)", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5 */                     /* 69: "/data/trophies360" */
    { "(?i)^padrino-update$", "Padrino Store", NULL, NULL },                                    /* 65: B4ckd0orl/Padrino-Store app/state/install-location.js */
    { "(?i)^torbox-ps5$", "TorBox Downloader", NULL, NULL },                                    /* 60: "/data/torbox-ps5" */
    { "(?i)^prospero-disk$", "Prospero Disk", NULL, NULL },                                     /* 45 */
    { "(?i)^JobeesLair$", "JobeesLair", NULL, NULL },                                           /* 42: CONTROL_DIR "/data/JobeesLair/update" */
    { "(?i)^titan-core$", "TITAN CORE", NULL, NULL },                                           /* 41: TITAN-CORE-v1.0.elf "/data/titan-core/ampr/" */
    { "(?i)^forwarder-manager$", "Forwarder Manager", NULL, NULL },                             /* 40 */
    { "(?i)^pegasus-dl$", "Pegasus DL", NULL, NULL },                                           /* 39: pegasus-ps5/pegasus-dl */
    { "(?i)^nfs-blackbox$", "NFS Most Wanted (SpeedBreaker)", NULL, NULL },                    /* 38: "/data/nfs-blackbox" */
    { "(?i)^prefbar$", "PrefBar", NULL, NULL },                                                 /* 36 */
    { "(?i)^GTA6_TR$", "ViceLauncher", NULL, NULL },                                            /* 31: LuckyHead11/ViceLauncher Data/mod-rules.json */
    { "(?i)^PS5SX2-Installer$", "PS5SX2", NULL, NULL },                                         /* 31: "/data/PS5SX2-Installer" */
    { "(?i)^mpcps5$", "Media Player Classic PS5", NULL, NULL },                                 /* 31 */
    { "(?i)^davinci-core$", "Davinci Core", NULL, NULL },                                       /* 30: Davinci-Core-v1.0.1.elf "/data/davinci-core/ampr/" */
    { "(?i)^odyssey-ps5$", "Super Odyssey", NULL, NULL },                                       /* 30: ProsperoStore-Katalog apps/PPSA90310.json */
    { "(?i)^(machete\\.log|machete_pfs_helper\\.log|machete_pfs_ready|MacheteSVG)$", "Machete Save Manager", NULL, NULL },
    { "(?i)^save_staging$", "Machete Save Manager", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5: Spielstände in Arbeit */   /* 29+10+8+8+5 */
    { "(?i)^ps5mc$", "PS5MC (Kodi)", TW("deine Add-ons und Mediathek", "your add-ons and media library") },   /* Prüfung 713 P3-5: wie kodi-psmc */                                              /* 28: "/data/ps5mc/kodi21" */
    { "(?i)^GTA6Menu(Loader\\.log)?$", "GTA6 Menu", NULL, NULL },                               /* 28+15 */
    { "(?i)^jewelcase(-scan\\.txt|-index\\.txt)?$", "Jewel Case", NULL, NULL },                 /* 27 je: "/data/jewelcase-scan.txt" */
    { "(?i)^disk-space-analyzer$", "Disk Space Analyzer", NULL, NULL },                         /* 27: "Kept by the payload in /data/disk-space-analyzer/settings.json" */
    { "(?i)^anypad$", "any pad", NULL, NULL },                                                  /* 26 */
    { "(?i)^CommonFPS_.*\\.log$", "Common FPS for PS5", NULL, NULL },                           /* 25: porhe911/Common-FPS-for-PS5 */
    { "(?i)^arcade-startup\\.log$", "Arcade Gallery", NULL, NULL },                             /* 25 */
    { "(?i)^patch-radar$", "Patch Radar", NULL, NULL },                                         /* 25 */
    { "(?i)^ps5upload-play$", "PS5Upload Play", NULL, NULL },                                   /* 25 */
    { "(?i)^ps5lin_probe\\.log$", "PS5 Linux Loader", NULL, NULL },                             /* 24: PS5 Pro 12.xx Linux Loader */
    { "(?i)^fwprobe\\.txt$", "VIVR / ps5-vicefx (GTA VI)", NULL, NULL },                        /* 23: thenayr/vivr, windystrife/ps5-vicefx */
    { "(?i)^fsr4-results$", "ps5-fsr4", NULL, NULL },                                           /* 15: manoboi888/ps5-fsr4 */
    { "(?i)^nfsu2$", "reUndr 2", NULL, NULL },                                                  /* 23: reUndr 2 (NFS Underground 2) */
    { "(?i)^hearbridge$", "HearBridge", NULL, NULL },                                           /* 22: X-F1REBALL-X/HearBridge-PS5 */
    { "(?i)^(ps5_homebrew_launcher\\.log|launcher5)$", "Launcher5", NULL, NULL },               /* 22+16: launcher5_v2.5.14.elf */
    { "(?i)^ghostcontrol-app-service$", "GhostControl", NULL, NULL },                           /* 21: StonedModder/Ghostcontrol-PS5-USB-Controller-Patcher */
    { "(?i)^kinect-tracker.*$", "TrinityX360", NULL, NULL },                                    /* 20+19+19: TrinityX360 "/data/kinect-tracker.log" */
    { "(?i)^(pbc-backup-center|PBC Backup)$", "PS5 Backup Center", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5 */                /* 20+13: consolecenterstudio/ps5-backup-center */
    { "(?i)^ps5pcgamelauncher$", "PS5 PC Game Launcher", NULL, NULL },                          /* 20 */
    { "(?i)^genplus$", "Genesis Plus GX PS5", NULL, NULL },                                     /* 19 */
    { "(?i)^PS5-Cooling-Center$", "PS5 Cooling & System Center", NULL, NULL },                  /* 18: "/data/PS5-Cooling-Center/config.json" */
    { "(?i)^android-fast$", "Roblox / ProsperoBlox", NULL, NULL },                              /* 17: beide Programmdateien nennen /data/android-fast */
    { "(?i)^porpoise-move\\.txt$", "Porpoise", NULL, NULL },                                    /* 16: Porpoise "/data/porpoise-move.txt" */
    { "(?i)^mkw_trophies$", "Mario Kart World: Pit Stop", NULL, NULL },                         /* 16 */
    { "(?i)^ps5directo$", "ps5directo", NULL, NULL },                                           /* 15: jstrdev/ps5directo */
    { "(?i)^ps5screen-av3\\.txt$", "PlayBridge", NULL, NULL },                                  /* 15: ramalhoboss/PlayBridge */
    { "(?i)^ps5discord$", "PSCord", NULL, NULL },                                               /* 15 */
    { "(?i)^ps5-discord$", "ps5-discord-ng", NULL, NULL },                                      /* 14: geodox/ps5-discord-ng */
    { "(?i)^ZhiThemes$", "AniketosHEN", NULL, NULL },                                           /* 15: xS3Cx/AniketosHEN */
    { "(?i)^azimuth-ps5$", "Playmuth", NULL, NULL },                                            /* 15 */
    { "(?i)^ruffle$", "Ruffle Flash", NULL, NULL },                                             /* 14 */
    { "(?i)^prospero-hifi$", "Prospero Hi-Fi", NULL, NULL },                                    /* 13 */
    { "(?i)^jsrf-ps5$", "JSRF Unleashed", NULL, NULL },                                         /* 12 */
    { "(?i)^ps64$", "PS64", NULL, NULL },                                                       /* 12: "(/data/ps64/games)" */
    { "(?i)^droidstation5$", "Droid Station 5", NULL, NULL },                                   /* 12 */
    { "(?i)^getsu-raider$", "GETSU RAIDER", NULL, NULL },                                       /* 11 */
    /* NEU 1.9 (.102 20.12.2026, in 1.8 bei 246 Konsolen unter Sonstiges): VLC schreibt "added to /data/whitelist.txt", PSXS5 trägt sich
     * selbst ein ("desbloquea las apps de /data/whitelist.txt"); SwanStationPS5 und XPSemu nennen sie auch - eine gemeinsame Liste */
    { "(?i)^whitelist\\.txt$", "VLC / PSXS5 / SwanStationPS5 / XPSemu", NULL, NULL },
    /* NEU 1.9 (Wächter 15.12.2026, OdobGames/switch-store): Katalog-Speicher des Switch Store - über den Namen, die Kennung PPSA99420 hat auch Kodi */
    { "(?i)^switchstore$", "Switch Store", NULL, NULL },
    { NULL, NULL, NULL, NULL } };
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
    /* NEU 1.5 (#587): die Zusatzinhalt-Infos (Sony) eines Spiels gehören dem Spiel mit dieser Kennung */
    ms = h_mt(A, p, "^/user/appmeta/addcont/([A-Z]{4}\\d{5})$");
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
    /* NEU 1.0.10 (Christian 12.11.2026): selbst hochgeladenes Programm im Ordner eines Payload-Verwalters (ablage_ausgliedern) gehört dem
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
            if (gr) *gr = dl->e[i].groesse;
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
    for (int i = 0; i < dl->n; i++) if (!dl->e[i].ist_ordner && !dl->e[i].ist_link) beleg_datei(k, l, VERB(A, p, "/", dl->e[i].name), dl->e[i].groesse, kopf);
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
        if (l->e[i].ist_ordner || l->e[i].ist_link || l->e[i].groesse < 256) continue;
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
/* NEU 1.9 (Christian 16.12.2026: "die Zuordnung ist der wichtigste Punkt"; Zuordnungs-Test mit den häufigsten Tools ohne Kachel aus den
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
        if (e->ist_ordner || e->ist_link || e->name[0] == '.' || e->groesse <= 0 || e->groesse > (4LL << 20)) continue;
        if (name_ist_datei(e->name) && !h_m(e->name, "(?i)\\.(txt|log|conf|cfg|ini|json|toml|kv|md|xml|yaml|yml)$")) continue;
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
    volatile int ueber_grenze = 0;   /* NEU 1.9 (Prüfung 693 P3-1): wegen 4 GB bzw. Lesezeit nicht gelesen - steht im Protokoll */
    VERSUCHE {
        for (int i = 0; i < l.n; i++) {
            if (!l.e[i].zu_gross && (summe + l.e[i].gr > BELEG_GESAMT_MAX || st.zeit_um || beleg_jetzt() > beleg_bis)) { ueber_grenze++; offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }
            if (l.e[i].zu_gross) { offen[l.e[i].kopf]++; ungelesen[i] = true; continue; }
            summe += l.e[i].gr;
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
        if (sp->dateien >= 8 || x->groesse > (long long)SPUR_DATEI_MAX) { sp->voll = true; continue; }   /* ein Programm nicht gelesen: unvollständig */
        if (x->groesse <= 0) continue;
        sp->dateien++;
        /* stückweise (wie die Belege): nie die ganze Datei im Speicher; die letzten SPUR_REST Bytes eines Stücks kommen vor das nächste */
        spur_lesen st = { k, sp, malloc(BELEG_STUECK + SPUR_REST), 0, 0, false };
        if (!st.b) { sp->fehler = true; continue; }
        volatile int r = -1;
        VERSUCHE { r = s_stuecke(k->S, p, BELEG_STUECK, spur_weiter, &st); }
        FANGE { free(st.b); st.b = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
        if (st.abbruch) { free(st.b); wirf(AUSN_ABBRUCH, ""); }
        /* Codex-Prüfung 343 (4): nicht ganz gelesen - die Spur zählt nicht (auch nicht, was schon gefunden war) */
        if (r != 1 || st.gelesen != (unsigned long long)x->groesse) sp->fehler = true;
        else if (st.rn) spur_text(k, st.b, st.rn, sp, st.gelesen > st.rn ? 1 : 0, true);   /* das Ende der Datei */
        free(st.b);
    }
}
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
 * Apps und blieb beim Löschen der App liegen; Entscheidung Christian 01:21): nennt das Rezept für einen Daten-Ordner /user/data/<y>, der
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
    if (f->Begleit == h) { h->BlockName = "nexHEN"; kern_melde(k, "   nexHEN: Einstellungen und Symbole der Toolbox in einem Block"); }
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
/* NEU 1.3 (PS5-Test Christian 21.11.2026 16:00: "shadowmount – Einstellungen" ohne Bild - "warum nimmt es das nicht von der ELF?"; "gt7p" ohne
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
            }
        }
        /* 1c. NEU 1.9 (Zuordnungs-Test 2 auf .102, 18.12.2026): /data/etaHEN/games ist ein gemeinsamer Spiele-Ordner - mindestens zehn
         * Programme nennen ihn (ShadowMount+, Spectrum Library, Kraken Mount, PS5Upload, Game Compressor, Davinci Core, TITAN CORE ...);
         * auf der .102 entstand er beim Start von ELF-Tools, etaHEN lief gar nicht. Liegt darin nichts außer dem LEEREN games, sind es keine
         * Einstellungen von etaHEN: Anzeige "etaHEN – leerer Ordner" (kern_art.c). Ein Besitzer wird nicht geraten (kein eindeutiger). */
        if (f->PfadeBasis.n == 1 && h_m(f->PfadeBasis.e[0], "(?i)^/user/data/etaHEN$") && etahen_nur_leeres_games(k, f->PfadeBasis.e[0])) f->EtaLeer = true;
        /* 2. Name (kopf_fuer_besitzer_namen, auch "ps5-" vorne) */
        int t1 = kopf_fuer_besitzer_namen(k, liste, n, kid, ktk, ktt, oc, f->Kat);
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
            if (!eine || (!la && f->PfadeBasis.n != 1)) continue;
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
/* NEU 1.0.10 (Christian 14.11.2026 19:36, Spider-Man 2: die ps4mount-Daten standen unter Sonstiges, die PKG-Datei unter Spiele - "waere gut,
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
static const char *payload_stamm(kern *k, const eintrag *f)
{
    if (f->PfadeBasis.n != 1) return NULL;
    htreffer pm = h_mt(A, h_blatt(A, f->PfadeBasis.e[0]), "^(.+?)(?:[-_ ]v?\\d[\\w.\\-]*)?\\.(?i:elf|bin)$");
    return pm.ok ? pm.gr[1] : NULL;
}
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
        p->BlockName = NULL; p->PkgOhneSpiel = false;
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
    for (int i = 0; l && i < l->n; i++) if (!l->e[i].ist_ordner && !l->e[i].ist_link && !strcmp(l->e[i].name, bl)) gr = l->e[i].groesse;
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
static const char *ohne_ps5(kern *k, const char *s) { return h_r(A, h_r(A, s, "(?i)^ps5[-_ ]", ""), "(?i)[-_ ]ps5$", ""); }
static const char *repo_name(kern *k, const char *ordner) { const char *at = strchr(ordner, '@'); return at ? a_kopie_n(A, ordner, (size_t)(at - ordner)) : ordner; }
/* Steht g für das Programm mit dem Schlüssel rk? Kachel (Titel ohne Version oder feste Zuordnung), Programmdatei (Name ohne Version),
 * Daten-Ordner direkt unter /user/data. Nie: Geschütztes, Jailbreak-Einstiege, Spieldateien, PKG-Dateien, Teile eines Spiels, die Ablage
 * eines Verwalters selbst. */
static bool programm_passt(kern *k, const eintrag *g, const char *rk)
{
    if (g->RepoName || g->HochName || g->Gesperrt || g->Jailbreak || g->SmDatei || g->PkgArt || (g->Teil && strcmp(g->Teil, "Spiel") != 0)) return false;
    if (g->Kachel || (g->KachelId && g->KachelId[0])) {
        if (!g->KachelId || !g->KachelId[0] || !ist_block_kopf(g)) return false;
        const char *ak = tool_alias(g->KachelId);
        if (ak[0] && !strcmp(ak, rk)) return true;
        return !strcmp(tool_schluessel(k, ohne_ps5(k, titel_ohne_version(k, kopf_titel(k, g, g->KachelId)))), rk);
    }
    const char *p = g->ToolOrdner ? g->ToolOrdner : g->PfadeBasis.n == 1 ? g->PfadeBasis.e[0] : NULL;
    if (!p || h_m(p, "^/user/data/[^/]+/payloads/")) return false;
    const char *st = g->ToolOrdner ? NULL : payload_stamm(k, g);
    if (st) return !strcmp(tool_schluessel(k, ohne_ps5(k, st)), rk);
    htreffer m = h_mt(A, p, "^/user/data/([^/]+)$");
    if (m.ok && !name_ist_datei(m.gr[1]) && !h_gleich(m.gr[1], "homebrew")) return !strcmp(tool_schluessel(k, ohne_ps5(k, m.gr[1])), rk);
    return false;
}
/* NEU 1.1 (da_Chris86 16.11.2026 17:36: "die ps5 save kachel hat kein bild ... also findet cleanup schlicht keine bilder oder?"): ein
 * Download-Ordner zeigt das Bild seiner Programmdatei - das eigene Bild in der ELF-Datei, sonst das aus dem Katalog des Verwalters
 * (elf_bild_merken: Prüfsumme, dann Name). Nur bei genau EINER Programmdatei im Ordner; gemerkt unter dem Schlüssel des Ordners, wie die
 * Oberfläche es sucht (app.c bild_kennung: kern_elf_bildschluessel des einzigen Pfads). Für jeden Verwalter mit diesem Aufbau gleich. */
static void repo_bild(kern *k, const char *cp)
{
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, cp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    const datei *e = NULL; int n = 0;
    for (int i = 0; l && i < l->n; i++) if (!l->e[i].ist_ordner && !l->e[i].ist_link && h_m(l->e[i].name, "(?i)\\.(elf|bin)$")) { e = &l->e[i]; n++; }   /* NEU 1.4 (PS5-Test 25.11.2026: etaHEN_2.5B.bin ohne Katalogbild): auch .bin, wie bei hochgeladenen Programmen */
    if (n != 1) return;
    const char *p = VERB(A, cp, "/", e->name), *ke = kern_elf_bildschluessel(A, p), *ko = kern_elf_bildschluessel(A, cp);
    elf_bild_merken(k, p, e->groesse);
    /* Codex-Prüfung 343 (6): nur ein Bild, das wirklich zu genau dieser Datei gehört (gleicher Schlüssel bei anderem Pfad möglich) */
    const char *von = mt_hat(&k->ELF_BILD_VON, ke) ? (const char *)mt_hole(&k->ELF_BILD_VON, ke) : NULL;
    if (!mt_hat(&k->BILD_ORT, ke) || !von || strcmp(von, p) != 0 || mt_hat(&k->BILD_ORT, ko)) return;
    mt_setze(A, &k->BILD_ORT, ko, mt_hole(&k->BILD_ORT, ke));
    mt_setze(A, &k->ELF_BILD_VON, ko, (void *)a_kopie(A, cp));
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
                    bool drin = !strcmp(q, cp) || txt_beginnt(q, cz), drueber = txt_beginnt(cp, VERB(A, q, "/"));
                    if (f->Gesperrt && (drin || drueber)) geschuetzt = true;
                }
                if (f->PfadeBasis.n == 1 && !strcmp(f->PfadeBasis.e[0], cp)) schon = f;
                if (!passt && programm_passt(k, f, rk)) passt = true;
            }
            /* NEU 1.0.10 (Christian 14.11.2026, Konsolen-Durchsuchung): WelcomeHubActivator lag nur im Ordner des Verwalters und stand nirgends - ein heruntergeladenes Programm
             * bekommt jetzt immer seine eigene Zeile, auch wenn PS5 Cleanup dasselbe Programm sonst nirgends zeigt (es bleibt dann für sich) */
            (void)passt;
            if (geschuetzt) continue;
            if (schon) { if (!schon->Kachel && !(schon->Quelle && schon->Quelle[0])) { schon->RepoName = id; repo_bild(k, cp); } continue; }
            if (herausloesen(k, cp, VERB(A, dirs.e[d], "/payloads/repo/", id, T("  (heruntergeladen)", "  (downloaded)")))) {
                ((eintrag *)k->bau.e[k->bau.n - 1])->RepoName = id; repo_bild(k, cp);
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
        /* Codex-Prüfung 210 (2): ein Programm ohne Kachel, das schon Teile unter sich hat (kachel_bloecke), bleibt mit ihnen in seinem Bereich */
        bool hat_teile = false;
        for (int e = 0; e < n && !hat_teile; e++) if (((eintrag *)liste->e[e])->ToolKachel == kopf || (((eintrag *)liste->e[e])->Erkannt && ((eintrag *)liste->e[e])->Begleit == kopf)) hat_teile = true;   /* Codex-Prüfung 225 */
        if (!kopf->Kachel && !(kopf->KachelId && kopf->KachelId[0]) && !kopf->OhneKachel && !(hat_teile && kopf->Kat == 1 && !kopf->Teil)) {   /* einzelne Programmdatei bzw. Daten-Ordner wird Kopf (wie payload_dateien) */
            const char *st = payload_stamm(k, kopf);
            kopf->OhneKachel = true;
            if (st) kopf->BlockName = ohne_ps5(k, st);
            if (kopf->Kat != 6) { kopf->KatHer = kopf->Kat; kopf->Kat = 6; }
        }
        f->Begleit = kopf; zug[r] = true;
        /* Codex-Prüfung 585 (P2): wie ein erkannter Daten-Ordner - steht im Block, aber nur einzeln wählbar; der Block-Haken nimmt eine
         * Kopie, die nur ihre Spur zuordnet, nie mit (gleich, wie ein Weg in der Datei aussieht: Verknüpfungen, Sonderzeichen ...) */
        if (per_spur) f->Erkannt = true;
        f->Text = VERB(A, "   – ", f->Text); f->TextBasis = VERB(A, "   – ", f->TextBasis);
        if (f->Kat != kopf->Kat) { if (!f->KatHer) f->KatHer = f->Kat; f->Kat = kopf->Kat; }
        je = true;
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
/* NEU 1.0.10 (Christian 11.11.2026): Rezept lesen - siehe REZ oben. Grenzen: höchstens REZ_LISTEN Ordner angesehen, REZ_DATEIEN Programme
 * (nur Dateien, die wirklich Programme sind - Kopf geprüft), je Programm 128 MB, zusammen 1 GB; Verknüpfungen nie. Gezählt wird je Programm,
 * wie viele VERSCHIEDENE Wege unter /data/<Ordner> es nennt (so zählt ein Weg an der Grenze zweier Lese-Stücke nie doppelt, und der Mitschnitt
 * ergibt dasselbe). Eigener Ordner nur, wenn er klar vorn liegt: mindestens 2 Wege und mindestens doppelt so viele wie der nächste (Codex-
 * Prüfung 155: ein Programm nennt auch Ordner anderer, die es nur liest). Wählen zwei Programme denselben Ordner, gilt keins (nicht raten). */
#define REZ_LISTEN 3000
#define REZ_DATEI_MAX (512LL << 20)   /* je Programm (Christians PS5 11.11.2026: eine App-eboot.bin 300 MB, alle Apps zusammen 1,8 GB) */
#define REZ_GESAMT_MAX (16LL << 30)   /* zusammen - NEU 1.9 (Haertetest .102 19.12.2026, 100 Apps: 4 GB reichten nicht): 16 GB, kleinste zuerst;
                                       * die Zeitgrenze REZ_ZEIT_S schuetzt langsamen Speicher */
#define REZ_DATEIEN 400
/* NEU 1.8 (#1391: 65 Programmdateien, 3146 MB von einem langsamen USB-Stick - 18 Minuten nur für das Lesen der Programme): höchstens so viele
 * Sekunden für alle Programme zusammen. Auf der PS5-SSD reichen einige Sekunden für alles (REZ_GESAMT_MAX); auf einem langsamen Stick hört
 * das Lesen hier auf - was nicht gelesen ist, gilt als "nicht alles angesehen" (REZ_UNVOLL: keine Aussage "von keinem Programm genannt"),
 * und aus einer nur halb gelesenen Datei wird nichts zugeordnet. Nur Test: TEST_REZ_ZEIT_MS. */
#define REZ_ZEIT_S 60
static double REZ_BIS = 0;   /* Ende der Lesezeit (CLOCK_MONOTONIC, Sekunden); 0 = keine Grenze */
static bool REZ_ZEIT_AUS = false;
static double rez_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
#define REZ_WEGE 1000    /* je Programm höchstens so viele verschiedene Wege - mehr: das Programm zählt nicht (Speicher, Laufzeit) */
#define REZ_GENANNT_MAX 5000   /* so viele verschiedene genannte Ordner insgesamt - mehr: keine Aussage "von keinem Programm genannt" */
typedef struct { kern *k; arena *a; mtab wege, zahl, nur_genannt; unsigned char rest[300]; size_t rn; bool abbruch, voll, erst, unvoll; long long gelesen;
                 bool kng; char kngv[12]; unsigned long long pw; bool ende_offen; } rscan;   /* NEU 1.6 (#76b): Merkmal und Fassung von Kstuff-NG in dieser Programmdatei; NEU 1.8: pw = Prüfwert */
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
    if (st->k->abbruch) { st->abbruch = true; return false; }
    if (REZ_BIS > 0 && rez_jetzt() > REZ_BIS) { st->voll = true; REZ_ZEIT_AUS = true; return false; }   /* NEU 1.8 (#1391): Lesezeit um - diese Datei zählt nicht */
    if (!d) return true;
    {   /* NEU 1.8: Prüfwert über den ganzen Inhalt (8 Bytes je Schritt; die Stücke sind bei gleicher Größe immer gleich geschnitten) */
        unsigned long long h = st->pw; size_t i = 0;
        for (; i + 8 <= n; i += 8) { unsigned long long w; memcpy(&w, d + i, 8); h = (h ^ w) * 0x100000001b3ULL; h ^= h >> 29; }
        for (; i < n; i++) h = (h ^ d[i]) * 0x100000001b3ULL;
        st->pw = h;
    }
    st->gelesen += (long long)n;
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
    if (e->groesse < 256 || !h_m(e->name, "(?i)\\.(elf|self|bin|plugin)$") || strstr(o, "/sce_module")) return;
    if (dateien->n >= REZ_DATEIEN || (e->groesse > REZ_DATEI_MAX && !h_m(e->name, "(?i)\\.bin$"))) { rez_unvoll(dateien->n >= REZ_DATEIEN ? TP("zu viele Programmdateien, nicht gelesen", "too many program files, not read") : TP("zu groß, nicht gelesen", "too large, not read"), o, e->name); return; }   /* nicht gelesen */
    if (e->groesse > REZ_DATEI_MAX) return;   /* große .bin: Daten (ROM, Abbild) */
    /* .bin ist meist eine Daten-Datei (Zwischenspeicher, ROM, Spielstand): nur eboot.bin und .bin direkt oben in einer Zone sind Programme */
    if (h_m(e->name, "(?i)\\.bin$") && !h_gleich(e->name, "eboot.bin") && !h_m(o, "^(/user/data|/mnt/(ext|usb)\\d+)$")) return;
    const char *p = VERB(A, o, "/", e->name);
    if (!rez_programm(k, p)) return;
    sl_add(A, dateien, p); sl_add(A, groessen, a_fmt(A, "%lld", e->groesse));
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
static void rezept_payloads(kern *k)
{
    kern_rezept_aus(); REZ_K = k;
    REZ_UNVOLL = false; REZ_GRUND[0] = 0; REZ_GRUENDE = 0;
    k->MESS_REZ_DATEIEN = 0; k->MESS_REZ_BYTES = 0; k->MESS_REZ_VOLL = 0;   /* NEU 1.5 (#812) */
    sliste dateien = {0}, groessen = {0}; int listen = 0;
    rez_sammeln(k, "/user/data", 4, &listen, &dateien, &groessen);
    static const char *const SP[] = { "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", "/mnt/ext0", "/mnt/ext1", NULL };
    for (int s = 0; SP[s] && dateien.n < REZ_DATEIEN; s++) {
        dliste *dl = NULL;
        VERSUCHE { dl = s_liste(k->S, SP[s], false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        for (int i = 0; dl && i < dl->n && dateien.n < REZ_DATEIEN; i++) {   /* Sonys Ordner auf dem Speicher (user, system_data) nie */
            const datei *e = &dl->e[i];
            if (e->ist_link || h_m(e->name, "^(\\.|\\.\\.|user|system_data|lost\\+found|system)$") || rez_papierkorb(e->name)) continue;   /* NEU 1.6: kein Papierkorb */
            if (e->ist_ordner) rez_sammeln(k, VERB(A, SP[s], "/", e->name), 2, &listen, &dateien, &groessen);
            else rez_datei(k, SP[s], e, &dateien, &groessen);
        }
    }
    {   /* etaHEN-Plugin-Apps: Kachel mit eigenem Programm homebrew.elf im Systemordner (das eboot.bin daneben ist Sonys verschlüsselte Kopie) */
        dliste *dl = NULL;
        VERSUCHE { dl = s_liste(k->S, "/system_ex/app", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        for (int i = 0; dl && i < dl->n && dateien.n < REZ_DATEIEN; i++) {
            if (!dl->e[i].ist_ordner || dl->e[i].ist_link || !h_m(dl->e[i].name, "^[A-Z]{4}\\d{5}$") || h_like(dl->e[i].name, "NPXS*")) continue;
            const char *o = VERB(A, "/system_ex/app/", dl->e[i].name);
            dliste *dd = NULL;
            VERSUCHE { dd = s_liste(k->S, o, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dd = NULL; } ENDE_VERSUCHE;
            for (int j = 0; dd && j < dd->n; j++) if (!dd->e[j].ist_ordner && !dd->e[j].ist_link && h_gleich(dd->e[j].name, "homebrew.elf")) rez_datei(k, o, &dd->e[j], &dateien, &groessen);
        }
    }
    if (dateien.n >= REZ_DATEIEN || listen >= REZ_LISTEN) { REZ_UNVOLL = true; k->MESS_REZ_VOLL = 1; }   /* nicht alles angesehen */
    long long summe = 0, rez_gesamt = 0;
    for (int i = 0; i < groessen.n; i++) { rez_gesamt += atoll(groessen.e[i]); if (rez_gesamt > REZ_GESAMT_MAX) { rez_gesamt = REZ_GESAMT_MAX; break; } }
    k->SUCHE_TEIL = 0; k->SUCHE_SCHRITT = 10;   /* NEU 1.6: Fortschritt beim Lesen der Programme (nur Anzeige, kern_suche_prozent) */
    int rez_sek = REZ_ZEIT_S;   /* NEU 1.8 (#1391): Lesezeit für alle Programme zusammen */
    {   const char *tz = getenv("TEST_REZ_ZEIT_MS");
        double s = tz && *tz ? (double)atol(tz) / 1000.0 : (double)REZ_ZEIT_S;   /* Test: "0" = Zeit gleich um */
        if (tz && *tz) rez_sek = (int)(atol(tz) / 1000);
        REZ_ZEIT_AUS = false; REZ_BIS = rez_jetzt() + s;
    }
    mtab doppelt = mt_neu(true);   /* Ordner, die zwei Programme für sich wählen - gilt für keins */
    merk_laden(k); MERK_TREFFER = MERK_NEU = MERK_GELESEN = 0;   /* NEU 1.9 (21.12.2026): Merkliste */
    mtab merk_jetzt = mt_neu(true);
    uint64_t merk_t0 = 0; { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); merk_t0 = (uint64_t)ts.tv_sec * 1000 + (uint64_t)(ts.tv_nsec / 1000000); }
    sliste kstuff_z = {0};         /* NEU 1.6 (#76b) */
    /* NEU 1.9 (Haertetest 19.12.2026): kleinste Programmdatei zuerst - vorher in Fundreihenfolge, und die erste zu grosse beendete das
     * Lesen fuer alle folgenden, auch fuer kleine */
    int *rord = a_hole(A, sizeof(int) * (size_t)(dateien.n > 0 ? dateien.n : 1));
    long long *rgr = a_hole(A, sizeof(long long) * (size_t)(dateien.n > 0 ? dateien.n : 1));
    for (int i = 0; i < dateien.n; i++) { rgr[i] = atoll(groessen.e[i]); rord[i] = i; }
    for (int i = 1; i < dateien.n; i++) {   /* Einfuegen - hoechstens REZ_DATEIEN Eintraege */
        int v = rord[i], j = i - 1;
        while (j >= 0 && (rgr[rord[j]] > rgr[v] || (rgr[rord[j]] == rgr[v] && strcmp(dateien.e[rord[j]], dateien.e[v]) > 0))) { rord[j + 1] = rord[j]; j--; }
        rord[j + 1] = v;
    }
    for (int ri = 0; ri < dateien.n; ri++) {
        const int i = rord[ri];
        const char *p = dateien.e[i];
        basis_wo_setzen("Nachschauen, Programme lesen", "scan, reading programs", p);   /* NEU 1.8 */
        long long gr = atoll(groessen.e[i]);
        if (REZ_ZEIT_AUS || rez_jetzt() > REZ_BIS) { REZ_ZEIT_AUS = true; break; }   /* NEU 1.8 (#1391) */
        k->SUCHE_TEIL = rez_gesamt > 0 ? (int)(summe * KERN_SUCHE_TEILE / rez_gesamt) : KERN_SUCHE_TEILE;   /* NEU 1.6 */
        REZ_FORT_BASIS = summe; REZ_FORT_GESAMT = rez_gesamt;
        if (summe + gr > REZ_GESAMT_MAX) { REZ_UNVOLL = true; k->MESS_REZ_VOLL = 1; kern_melde(k, T("Programme lesen: Grenze erreicht – weitere werden nicht gelesen.", "Reading programs: limit reached – no more are read.")); break; }
        summe += gr;
        k->MESS_REZ_DATEIEN++; k->MESS_REZ_BYTES = summe;   /* NEU 1.5 (#812) */
        rscan st = { k, arena_neu(), mt_neu(true), mt_neu(true), mt_neu(true), {0}, 0, false, false, false, false };   /* eigener Speicher je Programm */
        st.pw = 0xcbf29ce484222325ULL;   /* NEU 1.8 */
        mt_setze(A, &PROG_ALLE, a_kopie(A, p), (void *)1);
        long long mzt = MERK_PFAD[0] ? merk_zeit(k, p) : -1;   /* NEU 1.9: Merkliste - gleiche Größe und Zeit: nicht noch einmal lesen */
        const char *mw = mzt >= 0 ? mt_hole(&MERK, p) : NULL;
        int r = -1; bool aus_merk = mw && merk_uebernehmen(mw, gr, mzt, &st, &r);
        if (aus_merk) MERK_TREFFER++;
        else {
            r = s_stuecke(k->S, p, BELEG_STUECK, rez_weiter, &st);
            MERK_GELESEN++;
            if (mzt >= 0 && !st.abbruch && !REZ_ZEIT_AUS && r >= 0) { mw = merk_wert(&st, gr, mzt, r); if (mw) MERK_NEU++; }   /* Lesezeit um oder nicht lesbar (z. B. Laufwerk antwortet nicht): nicht merken - beim nächsten Mal neu versuchen */
            else mw = NULL;
        }
        if (mw) mt_setze(A, &merk_jetzt, a_kopie(A, p), (void *)mw);
        if (r >= 0 && !st.voll && !st.abbruch && st.gelesen == gr)   /* NEU 1.8: nur ganz gelesene Dateien bekommen einen Schlüssel */
            mt_setze(A, &PROG_SCHL, a_kopie(A, p), (void *)a_fmt(A, "%lld:%016llx", gr, st.pw));
        if (r >= 0 && !st.voll && !st.unvoll && !st.ende_offen && !st.abbruch && st.gelesen == gr) {   /* NEU 1.8: welche Ordner sie nennt (vollständig) */
            size_t ln = 2;
            for (int j = 0; j < st.zahl.n; j++) ln += strlen(st.zahl.e[j].k) + 1;
            for (int j = 0; j < st.nur_genannt.n; j++) ln += strlen(st.nur_genannt.e[j].k) + 1;
            char *t = a_hole(A, ln), *w = t; *w++ = '|';
            for (int j = 0; j < st.zahl.n; j++) { size_t l2 = strlen(st.zahl.e[j].k); memcpy(w, st.zahl.e[j].k, l2); w += l2; *w++ = '|'; }
            for (int j = 0; j < st.nur_genannt.n; j++) { size_t l2 = strlen(st.nur_genannt.e[j].k); memcpy(w, st.nur_genannt.e[j].k, l2); w += l2; *w++ = '|'; }
            *w = 0;
            mt_setze(A, &PROG_NENNT, a_kopie(A, p), t);
        }
        if (st.kng || h_m(h_blatt(A, p), "(?i)kstuff"))   /* NEU 1.6 (#76b): jede kstuff-Datei mit ihrer Art ins Protokoll */
            sl_add(A, &kstuff_z, VERB(A, "   ", p, " – ", st.kng ? (st.kngv[0] ? VERB(A, "Kstuff-NG ", st.kngv) : "Kstuff-NG")
                                                           : r < 0 ? T("nicht lesbar", "not readable")
                                                           : st.voll ? T("nicht ganz gelesen – kein Kstuff-NG-Merkmal gefunden", "not read completely – no Kstuff-NG mark found")
                                                           : T("kein Kstuff-NG (älteres kstuff)", "not Kstuff-NG (older kstuff)")));
        const char *best = NULL; intptr_t max = 0, zweit = 0;
        if (r >= 0 && !st.abbruch)
            for (int j = 0; j < st.zahl.n; j++) {
                const char *n = st.zahl.e[j].k; intptr_t c = (intptr_t)st.zahl.e[j].v;
                if (!REZ_UNVOLL && !mt_hat(&REZ_GENANNT, n)) { if (REZ_GENANNT.n >= REZ_GENANNT_MAX) rez_unvoll(TP("zu viele genannte Ordner", "too many named folders"), p, NULL); else mt_setze(A, &REZ_GENANNT, a_kopie(A, n), (void *)1); }
                if (rez_gemeinsam(n)) continue;
                if (c > max) { zweit = max; max = c; best = n; } else if (c > zweit) zweit = c;
            }
        for (int j = 0; j < st.nur_genannt.n && !REZ_UNVOLL; j++) if (!mt_hat(&REZ_GENANNT, st.nur_genannt.e[j].k)) {
            if (REZ_GENANNT.n >= REZ_GENANNT_MAX) rez_unvoll(TP("zu viele genannte Ordner", "too many named folders"), p, NULL); else mt_setze(A, &REZ_GENANNT, a_kopie(A, st.nur_genannt.e[j].k), (void *)1); }
        if (st.voll || st.unvoll || r < 0) rez_unvoll(r < 0 ? TP("nicht lesbar", "not readable") : st.voll ? TP("nur teilweise gelesen (Grenze je Datei)", "only partly read (limit per file)") : TP("Inhalt nicht ganz auswertbar", "content not fully evaluated"), p, NULL);   /* nicht alles gelesen bzw. gezählt: keine Aussage "von keinem Programm genannt" */
        if (k->abbruch) st.abbruch = true;
        best = (best && !st.voll && max >= 2 && max >= 2 * zweit) ? a_kopie(A, best) : NULL;
        bool abbruch = st.abbruch;
        arena_frei(st.a);
        if (abbruch) wirf(AUSN_ABBRUCH, "");
        if (!best) continue;
        {   /* NEU 1.3: fürs Bild der Daten-Zeile - jedes Programm, das diesen Ordner als seinen eigenen nennt (bild_programme) */
            sliste *bp = mt_hole(&k->BILD_PROG, best);
            if (!bp) { bp = a_hole(A, sizeof *bp); memset(bp, 0, sizeof *bp); mt_setze(A, &k->BILD_PROG, best, bp); }
            if (bp->n < 8 && !sl_enthaelt(bp, p)) sl_add(A, bp, a_kopie(A, p));
        }
        /* bekannte Programme (Liste) behalten ihre Zuordnung - das Rezept ergänzt nur (REZ_AN ist hier noch aus: nur die Liste zählt).
         * Prüfung 692 (P3-1): ein Ordner aus PROG_DATEN (bekannt, aber ohne Kennung und ohne Kachel) bleibt für das Rezept offen - sonst
         * stand er nicht mehr im Block seiner Programmdatei (lpz bei lpz_framegen.elf), sobald er in der Liste steht */
        {   const char *bid = NULL;
            if (tool_bekannt(k, best) || (kern_bekannte_app(best, &bid, NULL) && bid) || h_m(best, "(?i)^ps5cleanup")) continue; }
        rez_prog *rp = a_hole(A, sizeof *rp); rp->name = rez_name(k, p, &rp->id);
        {   sliste *al = mt_hole(&REZ_ALLE, best);   /* NEU 1.3: jeder, der ihn als eigenen hat (beleg_fremder_ordner) */
            if (!al) { al = a_hole(A, sizeof *al); memset(al, 0, sizeof *al); mt_setze(A, &REZ_ALLE, best, al); }
            sl_add(A, al, VERB(A, rp->name ? rp->name : "", "\t", rp->id ? rp->id : "", "\t", p)); }   /* 1.3: dritter Teil = Pfad des Programms (rez_selbst) */
        if (mt_hat(&doppelt, best)) continue;
        rez_prog *alt = mt_hole(&REZ, best);
        if (alt && strcmp(alt->name, rp->name) != 0) {
            mt_setze(A, &doppelt, best, (void *)1);                 /* zwei verschiedene Programme: keins */
            mt_setze(A, &REZ, best, NULL);
            continue;
        }
        if (!alt) mt_setze(A, &REZ, best, rp);
    }
    REZ_BIS = 0;
    if (MERK_PFAD[0]) {   /* NEU 1.9: Merkliste schreiben (nur wenn sich etwas geändert hat) und im Protokoll sagen, was sie gebracht hat */
        if (!k->abbruch) {   /* Prüfung 715 P3-4c: auch bei "Lesezeit um" - was ganz gelesen ist, wird gemerkt, nicht Besuchtes bleibt wie es war */
            if (REZ_ZEIT_AUS) for (int i = 0; i < MERK.n; i++) if (!mt_hat(&merk_jetzt, MERK.e[i].k)) mt_setze(A, &merk_jetzt, MERK.e[i].k, MERK.e[i].v);
            merk_schreiben(k, &merk_jetzt);
        }
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t ms = (uint64_t)ts.tv_sec * 1000 + (uint64_t)(ts.tv_nsec / 1000000) - merk_t0;
        kern_melde(k, a_fmt(A, TP("Merkliste: %d Programmdateien wie beim letzten Mal (nicht gelesen), %d neu gelesen (%llu ms)",
                                  "Note list: %d program files as last time (not read), %d read anew (%llu ms)"), MERK_TREFFER, MERK_GELESEN, (unsigned long long)ms));
    }
    for (int j = 0; j < PROG_SCHL.n; j++) {   /* NEU 1.8: welche installierte App bringt welche Programmdatei mit */
        htreffer m = h_mt(A, PROG_SCHL.e[j].k, "^(?:/user/data/homebrew|/mnt/(?:ext|usb)\\d+/homebrew)/([A-Z]{4}\\d{5})/");
        if (!m.ok) continue;
        const char *t = app_titel(k, m.gr[1]);
        if (!t || !t[0]) continue;
        const char *s = PROG_SCHL.e[j].v;
        sliste *l = mt_hole(&PROG_APPS, s);
        if (!l) { l = a_hole(A, sizeof *l); memset(l, 0, sizeof *l); mt_setze(A, &PROG_APPS, s, l); }
        if (!sl_enthaelt(l, m.gr[1])) sl_add(A, l, a_kopie(A, m.gr[1]));
    }
    if (REZ_ZEIT_AUS) {   /* NEU 1.8 (#1391): nie still - im Protokoll steht, dass nicht alles gelesen wurde */
        REZ_UNVOLL = true; k->MESS_REZ_VOLL = 3;
        kern_melde(k, a_fmt(A, T("Programme lesen: nach %d s aufgehört (langsamer Speicher) – weitere werden nicht gelesen, aus ihnen wird nichts zugeordnet.",
                                 "Reading programs: stopped after %d s (slow storage) – no more are read, nothing is assigned from them."), rez_sek));
    }
    REZ_AN = true;
    /* NEU 1.6 (#76b): welche kstuff-Dateien auf der Konsole liegen und ob es Kstuff-NG ist - ob kstuff gerade läuft, steht in "Läuft im Hintergrund" */
    if (kstuff_z.n) {
        kern_melde(k, T("kstuff-Dateien (an der Programmdatei erkannt):", "kstuff files (recognized from the program file):"));
        for (int i = 0; i < kstuff_z.n; i++) kern_melde(k, kstuff_z.e[i]);
    }
    /* fürs Protokoll: was PS5 Cleanup aus den Programmen selbst erkannt hat - NEU 1.0.10 (PS5-Test 11.11.2026 19:41): nur Ordner, die es
     * wirklich gibt (bis hier auch nur genannte, z. B. "PICO-8 -> /data/pico8" ohne den Ordner), und je Ordner eine Zeile (eine lange Zeile
     * wurde nach 500 Zeichen abgeschnitten) */
    sliste zl = {0};
    for (int i = 0; i < REZ.n; i++) if (REZ.e[i].v && s_existiert(k->S, VERB(A, "/user/data/", REZ.e[i].k)))
        sl_add(A, &zl, VERB(A, "   ", ((const rez_prog *)REZ.e[i].v)->name, " -> /data/", REZ.e[i].k));
    if (zl.n) {
        kern_melde(k, VERB(A, T("Ordner von Programmen ohne Kachel, erkannt an ihrer Programmdatei (", "Folders of programs without a tile, recognized from their program file ("),
                           a_fmt(A, "%d", zl.n), "):"));
        for (int i = 0; i < zl.n; i++) kern_melde(k, zl.e[i]);
    }
}
static void bereiche_107(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        /* jeder Jailbreak-Einstieg unter "Jailbreak" - auch die, die schon beim Merken markiert wurden (z. B. gemeinsame Spieldatei, Codex-Prüfung 37) */
        if (f->Jailbreak) { f->Kat = 7; continue; }
        /* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: "PS5 Cleanup wird unter Spiele gelistet, nicht unter App"): auch eine GESPERRTE Kachel
         * (z. B. PS5 Cleanup selbst, eingetragen über mount.lnk -> /data/homebrew/<Kennung>) steht dort, wo ihre eigenen Angaben sie
         * hinstellen (Spiel oder App) - nur die Anzeige, die Sperre bleibt. Alles andere Gesperrte bleibt, wo es ist. */
        if (f->Gesperrt && !(f->Kat == 1 && f->Kachel)) continue;
        /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 zu Orbit Store: "Apps über ShadowMount unter Apps"): auch eine über ShadowMount
         * eingetragene Kachel (Quelle = Spieldatei), wenn ihre eigenen Angaben sagen, dass sie eine App ist - wie bei installierten Apps */
        if (f->Kat == 1 && (!(f->Quelle && f->Quelle[0]) || f->Kachel)) {
            for (int j = 0; j < f->PfadeBasis.n; j++) {
                htreffer m = h_mt(A, f->PfadeBasis.e[j], "/(app|patch|addcont)/([A-Z]{4}\\d{5})(/|$)");
                if (!m.ok) continue;
                app_titel(k, m.gr[2]);
                /* Codex-Prüfung 108 (P3): eine ShadowMount-Kachel bleibt, was sie ist (Art, Ampel, Hinweise wie unter Spiele) - Codex-Prüfung
                 * 109 (P3): auch ohne erreichbare Spieldatei (tote oder verschobene Kachel, Quelle leer); unter Spiele trägt nur sie .kachel */
                if (k->APP_ART == 2) { if (f->Kachel) f->KatHer = 1; f->Kat = 6; }
                break;
            }
        }
        /* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 17:35 zum Spielekompressor: "ist unter spiele drin nicht unter apps bitte prüfen",
         * 19:13 "entscheidest du"): eine Tool-Kachel, die sich bei Sony als Spiel meldet (param.json "applicationCategoryType": 0 - auf
         * da_Chris86s PS5 nur PSGC50001 "Spielekompressor", alle anderen Tools 65536), steht wie im PS5-Menü unter Spiele. Regel vom
         * 02.11.2026: "ob Spiel oder App, bleibt so, wie die PS5 es anzeigt" - bis hier galt sie für alle Kacheln außer Tool-Kacheln. Der
         * ganze Block geht mit (kachel_bloecke: Daten-Ordner und Programmdateien folgen ihrer Kachel). Sie bleibt eine Tool-Kachel (KatHer 6:
         * Art, Ampel, Hinweise und Löschen wie unter Apps). Ohne Angabe oder mit einem anderen Wert bleibt sie unter Apps. */
        else if (f->Kat == 6 && f->Kachel && !f->KatHer && txt_beginnt(f->TextBasis, T("Tool-Kachel: ", "Tool tile: "))) {
            for (int j = 0; j < f->PfadeBasis.n; j++) {
                htreffer m = h_mt(A, f->PfadeBasis.e[j], "^/user/(?:app|appmeta)/([A-Z]{4}\\d{5})$");
                if (!m.ok) continue;
                app_titel(k, m.gr[1]);
                if (k->APP_ART == 1) { f->KatHer = 6; f->Kat = 1; }
                break;
            }
        }
        else if (f->Kat == 6 && f->Ort == ORT_INTERN && !f->Kachel && f->PfadeBasis.n > 0) {
            /* Codex-Prüfung 83: der Rest eines Tool-Ordners ohne seine PKG-Dateien (merke_pkg_ordner) zählt wie der Ordner selbst */
            htreffer m = h_mt(A, f->ToolOrdner ? f->ToolOrdner : f->PfadeBasis.e[0], "^/user/data/(homebrew/)?([^/]+)$");
            if (!m.ok || h_m(m.gr[2], "(?i)\\.elf$")) continue;   /* ELF-Dateien bleiben unter Apps (Codex-Prüfung 39) */
            /* 02.11.2026: ob der Ordner zu einer Kachel gehört, entscheidet danach kachel_bloecke (gleiche Regeln für alle Kacheln) - er
             * kommt dann von hier aus unter seine Kachel; was zu keiner gehört, bleibt unter "Sonstiges" */
            /* 1.8 (da_Chris86 09.12.2026 15:33: "ich würde ihn unter Sonstiges legen"): die Startliste der Autoloader (ps5_autoloader,
             * ps5_autoloader_<App>) gehört zu keinem Programm und keinem Jailbreak - Sonstiges (kern_art.c autoload_liste) */
            if (!m.gr[1][0] && h_m(m.gr[2], "^ps5_autoloader(_[A-Za-z0-9]+)?$")) { f->Kat = 5; continue; }
            if (tool_bekannt(k, m.gr[2]) || (!m.gr[1][0] && kern_bekannte_app(m.gr[2], NULL, NULL))) continue;   /* 1.0.9 (#146): bekannte App-Ordner unter /data (nicht homebrew) */
            if (m.gr[1][0] && kern_hb_app(m.gr[2], NULL, NULL)) continue;   /* NEU 1.9: bekannte App-Ordner in /data/homebrew (HB_DATEN) */
            f->Kat = 5;
        }
    }
}

/* NEU 1.0.7 (da_Chris86 31.10.2026 12:49): ShadowMount-Kachel und Spieldatei als zwei Zeilen. Die Zeile "Spieldatei" steht direkt
 * hinter ihrer Kachel und wird nie selbst gelöscht - ist sie gewählt, nimmt die Kachel beim Löschen die Datei mit ("Spiel + Kachel",
 * kern_sm_nach_auswahl). Nur für eindeutig zugeordnete Spieldateien (f->Quelle gesetzt - mehrdeutige sind schon "nur Kachel"). */
/* NEU 1.0.10 (da_Chris86 12.11.2026 07:49, Codex-Prüfung 161 (1)): die Spieldatei-Zeile eines ShadowMount-Spiels ist der Starter eines Playden-
 * Spiels, wenn ihr Ordner /data/homebrew/FAKE78xxx die Bau-Angaben von Playdens Spiel-Kachel enthält (native-title-build.json mit Playdens
 * Kennzeichen "playden-publication-guard" und Regel-Ordner /data/playden/title-rule - Quellcode leolobato/playden-ps5 runtime/kit_manifest.cpp).
 * Nur dann gelb (kern_art.c) - ein fremdes Spiel, das zufällig so heißt, bleibt rot. Nur lesen, höchstens 16 KB. */
static void playden_starter_markieren(kern *k)
{
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->SmDatei || f->PfadeBasis.n != 1 || !h_m(f->PfadeBasis.e[0], "^/user/data/homebrew/FAKE78\\d{3}$") || !echter_ordner(k, f->PfadeBasis.e[0])) continue;
        const unsigned char *volatile d = NULL; volatile size_t n = 0; volatile bool ok = false;
        const char *j = VERB(A, f->PfadeBasis.e[0], "/native-title-build.json");
        VERSUCHE { const unsigned char *dd = NULL; size_t nn = 0; ok = s_kopf(k->S, j, 16384, &dd, &nn); d = dd; n = nn; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
        if (!ok || !d || n == 0) continue;
        const char *t = a_kopie_n(A, (const char *)d, n);
        /* Codex-Prüfung 162: dazu muss Playden das Spiel in seiner eigenen Liste führen (installs.json, playden_spiele) - ein fremdes
         * Spiel mit nachgemachten Angaben bleibt rot; ist die Liste nicht lesbar, bleibt der Starter rot wie jede Spieldatei */
        htreffer mi = h_mt(A, f->PfadeBasis.e[0], "(FAKE78\\d{3})$");
        if (mi.ok && h_hat(&PL_TITEL, mi.gr[1]) && strstr(t, "\"playden-publication-guard") && strstr(t, "/data/playden/title-rule")) f->PlaydenStarter = true;
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12): Kachel und Starter eines Playden-Spiels gehören zum Spiel (PlSpiel) - mit seinen Spieldateien
     * geht alles zusammen (kern_abhaengige_mitnehmen) und danach wird es aus Playdens Listen ausgetragen (kern_loeschen.c playden_austragen) */
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *g = k->bau.e[i];
        const char *id = NULL;
        if (g->KachelId && !g->SmDatei && h_hat(&k->PL_SPIELE, g->KachelId)) id = g->KachelId;
        else if (g->PfadeBasis.n == 1 && !g->Gesperrt) {   /* Codex-Prüfung 163 (7): Starter als ShadowMount-Spieldatei oder als gewöhnlicher Ordner */
            htreffer m = h_mt(A, g->PfadeBasis.e[0], "(?-i)^/user/data/homebrew/(FAKE78[0-9]{3})$");
            if (m.ok && h_hat(&k->PL_SPIELE, m.gr[1])) id = a_kopie(A, m.gr[1]);
        }
        if (id) { for (int q = 0; q < k->PL_SPIELE.n; q++) if (!strcmp(k->PL_SPIELE.e[q], id)) id = k->PL_SPIELE.e[q]; g->PlSpiel = id; }
    }
}
static void sm_spieldatei_zeilen(kern *k)
{
    pliste neu = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        pl_add(A, &neu, f);
        if (!f->Quelle || !f->Quelle[0] || f->SmDatei) continue;
        eintrag *d = a_hole(A, sizeof *d);
        d->Pfade = L1(A, f->Quelle); d->PfadeBasis = sl_kopie(A, &d->Pfade);
        d->Kat = f->Kat; d->KatHer = f->KatHer; d->Quelle = ""; d->Gesperrt = f->Gesperrt; d->SperrGrund = f->SperrGrund;   /* KatHer: NEU 1.0.8 (App über ShadowMount) */
        d->Ort = kern_pfad_ort(f->Quelle); d->Jailbreak = f->Jailbreak;
        d->NurEinzeln = f->NurEinzeln || d->Ort == ORT_USB_LAUFWERK;   /* Spieldatei auf dem USB-Stick: nur einzeln (wie bisher "Spiel + Kachel" nur ausdrücklich) */
        d->SmDatei = true; d->SmKachel = f;
        {   /* NEU 1.1 (Codex-Prüfung 345): App-Datenspeicher der Kachel - wie quelle_davor (kern_auswahl.c), für Größe und Vorschau */
            htreffer t = f->PfadeBasis.n > 0 ? h_mt(A, f->PfadeBasis.e[0], "^/user/app/([^/]+)$") : (htreffer){0};
            f->SmAppDaten = t.ok ? kern_app_daten(k, t.gr[1]) : NULL;
        }
        const char *v = kern_ort_vorsatz(f->Ort), *t = txt_beginnt(f->TextBasis, v) ? f->TextBasis + strlen(v) : f->TextBasis;
        int p = txt_index(t, ") - ");
        const char *name = p >= 0 ? a_kopie_n(A, t, (size_t)p + 1) : t;
        int sl = txt_letzter(f->Quelle, '/');
        d->Text = d->TextBasis = VERB(A, kern_ort_vorsatz(d->Ort), name, T(" - Spieldatei ", " - game file "), f->Quelle + (sl >= 0 ? sl + 1 : 0),
                                     f->Jailbreak ? kern_nur_einzeln_text() : "");
        pl_add(A, &neu, d);
    }
    k->bau = neu;
}

/* NEU 1.0.8 (PS5-Test 07.11.2026, L.A. Noire: Spielstand und Trophäen-Liste "unbekannt", obwohl die PKG-Datei des Spiels auf dem
 * USB-Laufwerk lag): die PKG-Dateien werden erst nach Spielständen und Trophäen gefunden. Darum trägt namen_nachtragen nach der Suche den
 * Namen aus dem Kopf einer PKG-Datei ein - nur bei Kennungen, die beim Anlegen ohne jeden Beleg "unbekannt" blieben (NAMEN_OFFEN,
 * NPWR_OFFEN), nie bei einem Widerspruch. Die Texte bekommen genau die Form, die sie mit einem Beleg von Anfang an gehabt hätten. Eine
 * Trophäen-Liste bekommt den Namen, wenn ihre TROPHY.TRP mit der Trophäen-Datei einer PKG-Datei übereinstimmt (Kopf mit Prüfsumme). */
static const char *ersetze_alle(kern *k, const char *t, const char *alt, const char *neu)
{
    if (!t || !strstr(t, alt)) return t;
    const char *aus = ""; size_t al = strlen(alt);
    for (const char *q = t; ; ) {
        const char *p = strstr(q, alt);
        if (!p) { aus = VERB(A, aus, q); break; }
        aus = VERB(A, aus, a_kopie_n(A, q, (size_t)(p - q)), neu);
        q = p + al;
    }
    return aus;
}
static bool kennung_zeichen(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; }
/* "<id...> (unbekannt)" -> "<id...> (<Name>, nicht mehr auf der Konsole)" (mit_name_art) bzw. "(<Name>)" in Texten, die selbst schon
 * "nicht mehr installiert" sagen (mit_name_kurz) - nur, wo die Kennung als eigenes Wort beginnt */
static const char *nachtrag_kennung(kern *k, const char *t, const char *id, const char *name)
{
    const char *mk = T("Spiel/App unbekannt", "game/app unknown");
    if (!strstr(t, mk) || !strstr(t, id)) return t;
    /* Aufnahmen (galerie_name): "<id> (Spiel nicht mehr auf der Konsole, unbekannt)" */
    t = ersetze_alle(k, t, VERB(A, id, T(" (Spiel nicht mehr auf der Konsole, ", " (game no longer on the console, "), mk, ")"),
                     VERB(A, name, " (", id, T(", Spiel nicht mehr auf der Konsole)", ", game no longer on the console)")));
    /* Fake-Lizenz: "Fake-Lizenz: EP...-<id>_00-... - unbekannt (Spiel nicht mehr installiert)". Codex-Prüfung 108 (P2): nur, wenn die Lizenz
     * selbst diese Kennung trägt - die erste Spielnummer nach "Fake-Lizenz: ", genau wie beim Anlegen (tm in kern_suche_funde) */
    const char *fl = strstr(t, T("Fake-Lizenz: ", "Fake license: "));
    if (fl) {
        htreffer lm = h_mt(A, fl, "([A-Z]{4}\\d{5})");
        if (lm.ok && !strcmp(lm.gr[1], id))
            t = ersetze_alle(k, t, VERB(A, " - ", mk, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")),
                             VERB(A, " - ", name, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")));
    }
    /* ohne "nicht mehr auf der Konsole": Texte, die selbst schon "nicht mehr installiert" sagen, und - Prüfer 110 - installierte Kennungen
     * ohne lesbaren Namen (wie name_belegt, Codex-Prüfung 45) */
    bool kurz = strstr(t, T(" (Spiel nicht mehr installiert)", " (game no longer installed)")) != NULL || mt_hat(&k->INSTALLIERT, id);
    const char *ende = VERB(A, " (", mk, ")"), *neu = VERB(A, " (", name, kurz ? "" : T(", nicht mehr auf der Konsole", ", no longer on the console"), ")");
    size_t il = strlen(id), el = strlen(ende);
    const char *aus = "", *q = t; bool geaendert = false;
    for (const char *p = strstr(q, id); p; p = strstr(p + il, id)) {
        if (p > t && kennung_zeichen(p[-1])) continue;
        const char *e = p + il;
        while (kennung_zeichen(*e)) e++;
        if (strncmp(e, ende, el) != 0) continue;
        aus = VERB(A, aus, a_kopie_n(A, q, (size_t)(e - q)), neu);
        q = e + el; geaendert = true;
        p = q - il;   /* weiter hinter dem ersetzten Stück */
    }
    return geaendert ? VERB(A, aus, q) : t;
}
static void namen_nachtragen(kern *k)
{
    if (k->PKG_NAMEN.n + k->PKG_TRP.n == 0) return;
    const char *mk = T("Spiel/App unbekannt", "game/app unknown");
    /* Trophäen-Listen (PS4): Kopf der TROPHY.TRP mit den Trophäen-Dateien der PKG-Dateien vergleichen - nur lesen, 96 Byte je Liste */
    k->NPWR_PKG = mt_neu(true);
    mtab nr = mt_neu(true);   /* NEU 1.0.8: Trophäen-Kennung -> Nummer der Liste im PKG (nur bei mehreren) */
    for (int i = 0; i < k->NPWR_OFFEN.n && k->PKG_TRP.n > 0; i++) {
        const char *np = k->NPWR_OFFEN.e[i].k;
        unsigned char b[96]; size_t len = 0;
        volatile bool ok = false;
        VERSUCHE { ok = s_lies_ab(k->S, VERB(A, "/user/trophy/conf/", np, "/TROPHY.TRP"), 0, sizeof b, b, &len) && len == sizeof b; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
        if (!ok) continue;
        char hex[sizeof b * 2 + 1];
        for (size_t j = 0; j < sizeof b; j++) snprintf(hex + 2 * j, 3, "%02x", b[j]);
        if (mt_hat(&k->PKG_TRP, hex)) mt_setze(A, &k->NPWR_PKG, np, mt_hole(&k->PKG_TRP, hex));
    }
    /* Codex-Prüfung 116 (P3): die Nummer für JEDE Liste ohne Nummer, deren Trophäen-Datei in einem PKG mit mehreren Listen steckt - auch wenn
     * ihr Name schon anders belegt ist (früheres Protokoll, Bilder). Nur lesen, 96 Byte je Liste. */
    for (int i = 0; i < k->bau.n && k->PKG_TRP_NR.n > 0; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat != 3 || f->ListeNr > 0) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            htreffer m = h_mt(A, f->PfadeBasis.e[j], "(?-i)^/user/trophy/conf/(NPWR\\d{5}_\\d{2})$");
            if (!m.ok || mt_hat(&nr, m.gr[1])) continue;
            unsigned char b[96]; size_t len = 0;
            volatile bool ok = false;
            VERSUCHE { ok = s_lies_ab(k->S, VERB(A, f->PfadeBasis.e[j], "/TROPHY.TRP"), 0, sizeof b, b, &len) && len == sizeof b; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (!ok) continue;
            char hex[sizeof b * 2 + 1];
            for (size_t q = 0; q < sizeof b; q++) snprintf(hex + 2 * q, 3, "%02x", b[q]);
            if (mt_hat(&k->PKG_TRP_NR, hex)) mt_setze(A, &nr, a_kopie(A, m.gr[1]), mt_hole(&k->PKG_TRP_NR, hex));
        }
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:32, DRIVECLUB und DRIVECLUB BIKES): mehrere Listen aus EINEM PKG tragen den Namen des Spiels -
     * ihre Nummer im PKG unterscheidet sie ("DRIVECLUB™ – Trophäen-Liste 2"), wie bei installierten Spielen (NPWR_NR). Für Liste,
     * Fortschritt und dessen Kopie (Ordnername ohne Endung) */
    for (int i = 0; i < k->bau.n && nr.n > 0; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat != 3 || f->ListeNr > 0) continue;
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *b = npwr_basis(k, h_blatt(A, f->PfadeBasis.e[j]));
            if (mt_hat(&nr, b)) { f->ListeNr = (int)(intptr_t)mt_hole(&nr, b); break; }
        }
    }
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->TextBasis || !strstr(f->TextBasis, mk)) continue;
        const char *tb = f->TextBasis, *tx = f->Text ? f->Text : "";
        for (int j = 0; j < k->NPWR_PKG.n; j++) {
            const char *np = k->NPWR_PKG.e[j].k, *nm = k->NPWR_PKG.e[j].v;
            const char *alt = VERB(A, np, " (", mk, ")"), *neu = VERB(A, nm, " (", np, ")");
            tb = ersetze_alle(k, tb, alt, neu); tx = ersetze_alle(k, tx, alt, neu);
        }
        for (int j = 0; j < k->NAMEN_OFFEN.n; j++) {
            const char *id = k->NAMEN_OFFEN.e[j].k;
            if ((intptr_t)k->NAMEN_OFFEN.e[j].v != 1 || !mt_hat(&k->PKG_NAMEN, id)) continue;   /* 2 = Widerspruch (offen_merken) */
            const char *nm = mt_hole(&k->PKG_NAMEN, id);
            tb = nachtrag_kennung(k, tb, id, nm); tx = nachtrag_kennung(k, tx, id, nm);
        }
        if (tb != f->TextBasis) { f->TextBasis = tb; f->Text = tx; }
    }
}

/* NEU 1.9 (da_Chris86 14.12.2026, PS5-Test PS5 PC Game Launcher: /data/ps5pcgamelauncher mit Steam-Anmeldung und drei Spielen stand als
 * EIN roter Eintrag "Einstellungen und vermutlich eigene Spiele ..." - ein Spiel ließ sich nicht einzeln löschen, nur alles samt Anmeldung;
 * "genau das, was bei PS5 Cleanup niemals passieren soll"): allgemeine Regel statt Sonderfall je App - PS5 Cleanup liest die Ordnung, die
 * eine App in ihrem Datenordner hinterlässt.
 * Stufe 1: Ein Datenordner /user/data/<X>, der einen nicht leeren Sammelordner (WICHTIG_ORDNER_RX: games, saves, roms, backups ...) enthält,
 * ist nicht mehr ein Stück - jedes Ding in so einem Sammelordner wird ein eigener Eintrag im selben Block.
 * Stufe 2: Trägt das Ding eine Kennung (steam-320, gog_1207, PPSA12345), kommt alles im selben Datenordner bis 3 Ebenen tief, das genau so
 * heißt (auch mit Endung, oder nur die Nummer ab 3 Stellen), in DENSELBEN Eintrag - Spielstände und Cloud-Abgleich gehen nie getrennt. Passt
 * etwas zu zwei Dingen, bleibt es beim Eintrag der App (lieber ein Rest bleibt, als dass zu viel gelöscht wird).
 * Prüfung 677 (P2): Eine reine Zahl (001, 2026, 20261214) ist keine Kennung - sie zählt nur mit einer Vorsilbe (steam-, gog_ ...); sonst
 * bekäme backups/2026 auch screenshots/2026. Mehrdeutig wird gegen die Gruppen VOR dem Streichen geprüft (vorher blieb ein Treffer beim
 * zweiten Ding stehen). Der Datenordner wird für alle Dinge nur einmal gelesen (vorher je Ding neu). Was nicht zerlegt wird, steht mit
 * Grund im Protokoll (kein stummer Abbruch).
 * Nur Aufteilen: der Schritt läuft nach der Zuordnung zu den Apps (Block, Bereich, Ort bleiben wie beim Eintrag), nimmt nichts dazu, was
 * vorher nicht im Eintrag war, und lässt alles, was sich nicht sauber herauslösen lässt (Verknüpfung, nicht lesbar), im Eintrag der App.
 * Art und Schutz wie der Datenordner (ToolOrdner): rot, nur einzeln. Für jede App gleich, ohne Namenslisten. */
static const char *dt_ohne_endung(kern *k, const char *n, bool datei)
{
    if (!datei) return n;
    const char *pkt = strrchr(n, '.');
    if (!pkt || pkt == n || !h_m(pkt + 1, "^[A-Za-z0-9]{1,8}$")) return n;
    return a_kopie_n(A, n, (size_t)(pkt - n));
}
/* Prüfung 677 (P3): einmal je Datenordner alles bis 3 Ebenen einsammeln (ohne die Sammelordner), statt je Ding neu zu lesen.
 * pf = Pfad, nm = Name, oe = Name ohne Endung, ord = 1 Ordner (in einen passenden Ordner wird nicht weiter hineingeschaut) */
typedef struct { sliste pf, nm, oe; int *ord; int n, platz; } dt_alles;
static void dt_lesen(kern *k, const char *basis, const sliste *ausser, int tiefe, dt_alles *al)
{
    if (tiefe > 3) return;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, basis, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l || l->n > 4000) return;
    for (int i = 0; i < l->n; i++) {
        const datei *d = &l->e[i];
        if (!strcmp(d->name, ".") || !strcmp(d->name, "..") || d->ist_link) continue;
        const char *q = VERB(A, basis, "/", d->name);
        if (h_hat(ausser, q)) continue;   /* die Sammelordner selbst: ihre Dinge sind eigene Einträge */
        if (al->n == al->platz) { int np = al->platz ? al->platz * 2 : 64; int *no = a_hole(A, sizeof(int) * (size_t)np); if (al->n) memcpy(no, al->ord, sizeof(int) * (size_t)al->n); al->ord = no; al->platz = np; }
        sl_add(A, &al->pf, q); sl_add(A, &al->nm, d->name); sl_add(A, &al->oe, dt_ohne_endung(k, d->name, !d->ist_ordner)); al->ord[al->n++] = d->ist_ordner ? 1 : 0;
        if (d->ist_ordner) dt_lesen(k, q, ausser, tiefe + 1, al);
    }
}
/* Prüfung 679 (A-1), Prüfung 681 (A-1a/b): die Nummer allein taugt nur bei Kennungen von Spiele-Läden (steam-205100, gog_1207658924,
 * appid_…). Zähler und Datum (slot_100, backup_14122026.zip, save_1765800000) nehmen über die Nummer nichts Fremdes mit - dort zählt nur
 * der ganze Name. Keine führende 0. */
static bool dt_num_tauglich(const char *pr, const char *n)
{
    if (!pr || !n || strlen(n) < 3 || n[0] == '0') return false;
    return h_m(pr, "(?i)^(steam|steamapp|steamid|gog|gogid|appid|itch|itchio)$");
}
/* was im Datenordner genau so heißt wie das Ding (stamm) oder wie seine Nummer (num); in einem passenden Ordner nicht weiter suchen */
static void dt_sammeln(kern *k, const dt_alles *al, const char *stamm, const char *num, sliste *fund)
{
    const char *drin = NULL; size_t dl = 0;
    for (int i = 0; i < al->n; i++) {
        const char *q = al->pf.e[i];
        if (drin && !strncmp(q, drin, dl) && q[dl] == '/') continue;   /* liegt in einem schon gefundenen Ordner - der geht als Ganzes mit */
        const char *n = al->nm.e[i], *o = al->oe.e[i];
        if (!strcmp(n, stamm) || !strcmp(o, stamm) || (num && (!strcmp(n, num) || !strcmp(o, num)))) {
            sl_add(A, fund, q);
            if (al->ord[i]) { drin = q; dl = strlen(q); }
        }
    }
}
static void dt_nicht(kern *k, const char *p, const char *de, const char *en)
{
    kern_melde(k, VERB(A, TP("Datenordner nicht in einzelne Einträge zerlegt (bleibt ein Eintrag): ", "Data folder not split into single entries (stays one entry): "), p, " – ", TP(de, en)));
}
static void datenordner_aufteilen(kern *k, pliste *liste)
{
    pliste neu = {0};
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        pl_add(A, &neu, f);
        if (f->Gesperrt || f->KachelId || f->Kachel || f->SmDatei || (f->Quelle && f->Quelle[0]) || f->PkgArt || f->Teil || f->Kat == 7 || f->Jailbreak
            || f->SammelName || f->RestVon || f->PlSpiel || f->PlSpst || f->KrakenId || f->PfadeBasis.n != 1) continue;
        const char *p = f->PfadeBasis.e[0];
        if (!h_m(p, "^/user/data/[^/]+$") || h_m(p, "(?i)^/user/data/homebrew$") || (f->ToolOrdner && strcmp(f->ToolOrdner, p) != 0)) continue;
        if (!echter_ordner(k, p) || kern_selbstschutz_enthaelt(k, p)) continue;
        if (h_m(p, "(?i)^/user/data/playden$")) continue;   /* Playden hat seine eigene Abstimmung mit seinen Listen (playden_spiele, kern_loeschen.c playden_austragen) */
        dliste *volatile l1 = NULL;
        VERSUCHE { l1 = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l1 = NULL; } ENDE_VERSUCHE;
        if (!l1) continue;
        sliste dinge = {0}, behaelter = {0}, nur_dateien = {0};   /* nur_dateien: Prüfung 678 P3-6 */
        for (int a = 0; a < l1->n; a++) {
            const datei *c = &l1->e[a];
            if (!c->ist_ordner || c->ist_link || !h_m(c->name, WICHTIG_ORDNER_RX)) continue;
            const char *cp = VERB(A, p, "/", c->name);
            dliste *volatile l2 = NULL;
            VERSUCHE { l2 = s_liste(k->S, cp, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l2 = NULL; } ENDE_VERSUCHE;
            if (!l2) { dt_nicht(k, cp, "Sammelordner nicht lesbar", "collection folder not readable"); continue; }
            if (l2->n > 600) { dt_nicht(k, cp, "mehr als 600 Dinge im Sammelordner", "more than 600 items in the collection folder"); continue; }
            sliste hier = {0}; bool sauber = true;
            for (int b = 0; b < l2->n; b++) {
                const datei *e = &l2->e[b];
                if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
                if (e->ist_link) { sauber = false; break; }   /* Verknüpfung im Sammelordner: der ganze Sammelordner bleibt beim Eintrag der App */
                sl_add(A, &hier, VERB(A, cp, "/", e->name));
                if (!e->ist_ordner) sl_add(A, &nur_dateien, VERB(A, cp, "/", e->name));
            }
            if (!sauber) { dt_nicht(k, cp, "Verknüpfung im Sammelordner", "link in the collection folder"); continue; }
            if (hier.n == 0) continue;
            sl_add_alle(A, &dinge, &hier); sl_add(A, &behaelter, cp);
        }
        if (dinge.n == 0) continue;
        if (dinge.n > 300) { dt_nicht(k, p, "mehr als 300 Dinge in den Sammelordnern", "more than 300 items in the collection folders"); continue; }
        /* Stufe 2: was dieselbe Kennung trägt */
        sliste *gr = a_hole(A, sizeof(sliste) * (size_t)dinge.n), *gr0 = a_hole(A, sizeof(sliste) * (size_t)dinge.n);
        dt_alles al = {0}; bool gelesen = false;
        for (int d = 0; d < dinge.n; d++) {
            gr[d] = L1(A, dinge.e[d]);
            const char *nm = dt_ohne_endung(k, h_blatt(A, dinge.e[d]), h_hat(&nur_dateien, dinge.e[d]));   /* Prüfung 678 P3-6: Datei ohne Endung */
            htreffer m = h_mt(A, nm, "^([A-Za-z]+)[-_]([0-9]{3,10})$");   /* Prüfung 677: reine Zahlen (2026, 001) sind keine Kennung */
            bool kennung = m.ok || h_m(nm, "^[A-Z]{4}[0-9]{5}$");
            if (!kennung) continue;
            if (!gelesen) { dt_lesen(k, p, &behaelter, 1, &al); gelesen = true; }
            sliste fund = {0};
            dt_sammeln(k, &al, nm, m.ok && dt_num_tauglich(m.gr[1], m.gr[2]) ? m.gr[2] : NULL, &fund);   /* Prüfung 679 (A-1), 681 */
            sl_add_alle(A, &gr[d], &fund);
        }
        for (int d = 0; d < dinge.n; d++) gr0[d] = sl_kopie(A, &gr[d]);   /* Prüfung 677 (P2): mehrdeutig gegen die Gruppen vor dem Streichen */
        bool mehrdeutig = false;   /* Prüfung 678 P3-5: blieb etwas beim Eintrag der App, bleibt der Rest rot */
        for (int d = 0; d < dinge.n; d++)   /* mehrdeutig (gehört zu zwei Dingen): bleibt beim Eintrag der App */
            for (int j = 1; j < gr[d].n; j++) {
                bool zwei = false;
                for (int e = 0; e < dinge.n && !zwei; e++) if (e != d && h_hat(&gr0[e], gr[d].e[j])) zwei = true;
                if (!zwei) continue;
                mehrdeutig = true;
                sliste rest = {0}; for (int q = 0; q < gr[d].n; q++) if (q != j) sl_add(A, &rest, gr[d].e[q]);
                gr[d] = rest; j--;
            }
        sliste pf = sl_kopie(A, &f->PfadeBasis), auf = {0}; int raus = 0; pliste kinder = {0};
        const char *vor = txt_beginnt(f->Text, "   – ") ? "   – " : "";
        for (int d = 0; d < dinge.n; d++) {
            sliste versuch = sl_kopie(A, &pf), auf_d = {0}; bool ok = true;
            for (int j = 0; j < gr[d].n && ok; j++) if (!pfad_ausgliedern(k, &versuch, gr[d].e[j], &auf_d, 0)) ok = false;
            if (!ok) { dt_nicht(k, dinge.e[d], "ließ sich nicht sauber herauslösen", "could not be separated cleanly"); continue; }
            pf = versuch; sl_add_alle(A, &auf, &auf_d); raus++;
            eintrag *g = a_hole(A, sizeof *g); *g = *f;
            g->PfadeBasis = sl_kopie(A, &gr[d]); g->Pfade = sl_kopie(A, &gr[d]); g->Wahl = false;
            g->ToolOrdner = p; g->SammelName = VERB(A, h_blatt(A, p), " – ", dinge.e[d] + strlen(p) + 1);
            g->Text = g->TextBasis = VERB(A, vor, g->SammelName);
            g->WichtigWas = g->WichtigFund = NULL; g->WichtigLeer = false; g->Privat = false; g->AusOrdner = true;
            g->Bytes = 0; g->Dateien = 0; g->Ordner = 0; g->HatGroesse = false; g->Doppelt = (pliste){0};
            g->OhneKachel = false; g->BlockName = NULL;            /* kein eigener Blockkopf */
            if (f->OhneKachel) g->Begleit = f;                     /* steht unter dem Datenordner, wenn der ein Block ohne Kachel ist */
            pl_add(A, &kinder, g);
        }
        if (raus == 0) continue;
        /* bleibt vom Datenordner nichts übrig (alles lag in Sammelordnern), entfällt sein Eintrag - außer er ist Kopf oder Bezug eines
         * anderen Eintrags: dann bleibt alles, wie es war (nichts zerlegen, statt einen Bezug ins Leere zeigen zu lassen) */
        if (pf.n == 0) {
            bool bezug = f->OhneKachel;
            for (int j = 0; j < liste->n && !bezug; j++) { const eintrag *h = liste->e[j]; if (h != f && (h->Begleit == f || h->ToolKachel == f || h->SmKachel == f)) bezug = true; }
            if (bezug) continue;
            neu.n--;   /* f war zuletzt angehängt */
            for (int j = 0; j < kinder.n; j++) pl_add(A, &neu, kinder.e[j]);
            sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
            continue;
        }
        for (int j = 0; j < kinder.n; j++) pl_add(A, &neu, kinder.e[j]);
        f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf); f->HatGroesse = false; f->Bytes = 0; f->Dateien = 0; f->Ordner = 0;
        if (!f->ToolOrdner) f->ToolOrdner = p;
        f->RestZerlegt = true;   /* Prüfung 681 (A-1a) */
        if (mehrdeutig) f->RestWichtig = true;   /* Prüfung 678 P3-5 */
        else if (raus == dinge.n) f->WichtigLeer = true;   /* alle Dinge stehen jetzt für sich - der Eintrag der App heißt nur noch "Einstellungen" */
        sl_add_alle(A, &k->AUFGEKLAPPT, &auf);
    }
    *liste = neu;
}
static void suche_funde_innen(kern *k)
{
    k->S->abbruch = abbruch_kern; k->S->abbruch_ctx = k;
    k->FUNDE_GUELTIG = false;                 /* erst gültig, wenn die Suche ganz durch ist */
    k->SUCHE_SCHRITT = 1; k->SUCHE_ORT = ORT_INTERN;   /* NEU 1.1: Fortschritt (nur Anzeige) */
    k->bau = (pliste){0};                     /* die neue Liste wird erst am Ende sichtbar */
    k->PKG_GELISTET = 0; k->PKG_GEFUNDEN = 0;   /* NEU 1.0.8 (Codex-Prüfungen 83, 96): Grenzen der PKG-Suche in Ordnern gelten je Suche */
    /* NEU 1.0.8 (PS5-Test 07.11.2026): Namen, die erst nach dem Anlegen belegt werden (namen_nachtragen) - je Suche neu */
    k->PKG_NAMEN = mt_neu(true); k->PKG_TRP = mt_neu(true); k->NAMEN_OFFEN = mt_neu(true); k->NPWR_OFFEN = mt_neu(true); k->NPWR_PKG = mt_neu(true);
    k->PKG_TRP_NR = mt_neu(true);   /* NEU 1.0.8 */
    k->NPWR_UCP = mt_neu(true); k->BILD_ORT = mt_neu(true);   /* NEU 1.0.8 (PS5-Test 07.11.2026 16:31) */
    k->BILD_UPD = mt_neu(true);   /* NEU 1.0.9 */
    k->BILD_PROG = mt_neu(true); k->ELF_BILD_VON = mt_neu(false); k->ELF_KAT_SUM = mt_neu(false); k->ELF_KAT_NAME = mt_neu(false);   /* Schlüssel schon klein (Codex-Prüfung 336) */ k->ELF_KAT_STAND = 0;   /* NEU 1.1 */
    if (!k->SCHUTZ.aktiv) kern_privat_neu(k);   /* NEU 1.0.9: ohne Selbstschutz beginnt die Suche hier (sonst kern_selbstschutz_ermitteln) */
    k->LEER_DANACH = mt_neu(true);
    kern_groessen_zuruecksetzen(k);
    /* NEU 1.1 (S3): konnte der Selbstschutz nicht sicher ermittelt werden, wird gar nichts angeboten */
    if (k->SCHUTZ.aktiv && k->SCHUTZ.fehler) wirf(AUSN_FEHLER, k->SCHUTZ.fehler);
    /* Diese Listen entscheiden, was als "nicht mehr installiert" gilt - darum
     * streng: scheitert eine, bricht die Suche ab, statt Falsches anzubieten. */
    k->SHARES = s_namen(k->S, "/user/system/share", true);
    sliste homes = s_namen(k->S, "/user/home", true);
    sliste appmeta = s_namen(k->S, "/user/appmeta", true);
    sliste apps = s_namen(k->S, "/user/app", true);
    /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026): Kraken Mount legt eine leere DATEI /user/app/KRKN00001 an - sie stand als "unbekannter Name – Spiel"
     * da. Angeboten werden in den Sony-Spielordnern nur Ordner mit Spielnummer (siehe unten) - eine Datei dort ist kein Spiel und bleibt unangetastet. */
    mtab app_dateien = mt_neu(true);
    {   dliste *al = s_liste(k->S, "/user/app", true);
        for (int i = 0; al && i < al->n; i++) if (!al->e[i].ist_ordner && !al->e[i].ist_link) mt_setze(A, &app_dateien, a_kopie(A, al->e[i].name), (void *)1); }
    sliste patches = s_namen(k->S, "/user/patch", true);
    sliste addconts = s_namen(k->S, "/user/addcont", true);
    sliste dlcInfos = s_namen(k->S, "/user/appmeta/addcont", true);
    dliste *m2Liste = s_liste(k->S, M2, true);
    k->m2Da = m2Liste != NULL;
    k->M2_OHNE_USER = false;
    if (k->m2Da) { bool user = false; for (int i = 0; i < m2Liste->n; i++) if (strcmp(m2Liste->e[i].name, "user") == 0) user = true; k->M2_OHNE_USER = !user; }
    /* NEU 1.1 (Sicherheitsprüfung Punkt 7, Entscheidung 26.10.2026): Ist die M.2 nicht (richtig) erkannt, ist unklar, ob ihre
     * Spiele noch da sind. Dann werden Kacheln, Lizenzen und andere Reste, die zu solchen Spielen gehören könnten, gesperrt. */
    /* NEU 27.10.2026 (Durchlauf 1, nur lesend auf da_Chris86s PS5): Die eingebaute M.2 erscheint als Gerät /dev/ssd1 (ssd1.user ist auf
     * /mnt/ext1 eingehängt). Fehlt das Gerät, ist keine M.2 eingebaut - dann ist nichts unklar. Ist /dev nicht lesbar: unbekannt = unklar. */
    {
        volatile int g = -1;
        VERSUCHE { dliste *dev = s_liste(k->S, "/dev", false); if (dev) { g = 0; for (int i = 0; i < dev->n; i++) if (strcmp(dev->e[i].name, "ssd1") == 0) g = 1; } }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); g = -1; } ENDE_VERSUCHE;
        k->M2_GERAET = g;
    }
    k->M2_UNKLAR = k->SCHUTZ.aktiv && (!k->m2Da || k->M2_OHNE_USER) && k->M2_GERAET != 0;
    /* NEU 1.1 (Codex-Prüfung 26.10.2026): M.2 nur teilweise sichtbar (user/ da, aber keine Spieleliste user/app)
     * gilt ebenfalls als unklar - sonst würden Reste ihrer Spiele als verwaist angeboten. */
    if (k->SCHUTZ.aktiv && k->m2Da && !k->M2_OHNE_USER && s_liste(k->S, M2 "/user/app", true) == NULL) k->M2_UNKLAR = true;
    k->USB_SPEICHER = false;
    {
        volatile bool usb = false;
        VERSUCHE { usb = s_liste(k->S, USB_ERW "/user", false) != NULL; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
        k->USB_SPEICHER = usb;
    }
    /* NEU 1.1 (U17): Spiele auf der USB-Erweiterung gelten als installiert (1.0.5 kannte sie nicht und bot
     * ihre Kacheln, Lizenzen und Einstellungen als Reste an). Streng gelesen: Fehler = Abbruch. */
    sliste usbApps = {0}, usbPatches = {0}, usbAddconts = {0};
    if (k->USB_SPEICHER) {   /* 27.10.2026: auch ohne Selbstschutz, gleich wie Windows 1.0.6; NEU 1.0.6: USB wie M.2 (Updates, Zusatzinhalte) */
        usbApps = s_namen(k->S, USB_ERW "/user/app", true);
        usbPatches = s_namen(k->S, USB_ERW "/user/patch", false); usbAddconts = s_namen(k->S, USB_ERW "/user/addcont", false);
    }
    sliste m2Apps = {0}, m2Patches = {0}, m2Addconts = {0};
    if (k->m2Da) { m2Apps = s_namen(k->S, M2 "/user/app", true); m2Patches = s_namen(k->S, M2 "/user/patch", true); m2Addconts = s_namen(k->S, M2 "/user/addcont", true); }
    mtab benutzt = mt_neu(true);
    sliste sysmeta = s_namen(k->S, SYS_META, true);
    /* Namen aller Kacheln zuerst lesen - dabei wird Astro unter jeder
     * Länderkennung erkannt, bevor irgendetwas anderes gelistet wird. */
    k->NAMEN_CACHE = mt_neu(true); k->TITEL_CACHE = mt_neu(true);
    k->GALERIE_NAMEN = mt_neu(true); k->NPWR_GALERIE = mt_neu(true);
    sliste alle = {0};
    const sliste *quellen[4] = { &apps, &m2Apps, &appmeta, &sysmeta };
    for (int q = 0; q < 4; q++) for (int i = 0; i < quellen[q]->n; i++) if (!sl_enthaelt(&alle, quellen[q]->e[i])) sl_add(A, &alle, quellen[q]->e[i]);
    for (int i = 0; i < alle.n; i++) {
        const char *id = alle.e[i];
        if (!h_m(id, "^[A-Z]{4}\\d{5}$") || h_like(id, "NPXS*")) continue;
    }
    {   /* NEU 1.0.7 (PS5-Test 02.11.2026): Zuordnungen und kaputte Zusatzinhalt-Angaben aus Metadaten der installierten Spiele und Apps */
        const sliste *inst[3] = { &apps, &m2Apps, &usbApps };
        verknuepfungen_ermitteln(k, inst, 3);
    }
    /* Zuordnung Trophäen-Kennung (NPWR...) -> Spielname über die Kachel-Infos */
    k->NPWR_NAMEN = mt_neu(true);
    k->NPWR_KACHEL = mt_neu(true);
    k->NPWR_NR = mt_neu(true);
    for (int i = 0; i < sysmeta.n; i++) {
        const char *id = sysmeta.e[i];
        if (!h_m(id, "^[A-Z]{4}\\d{5}$")) continue;
        /* NEU 1.0.7 (PS5-Test 01.11.2026: die Trophäen von Red Dead Redemption 2 und L.A. Noire galten als "Spiel nicht mehr auf der
         * Konsole"): bei PS4-Spielen liegt npbind.dat direkt im Kachel-Info-Ordner (/system_data/priv/appmeta/CUSA08519/npbind.dat) */
        const char *subs[3] = { "trophy2/", "trophy/", "" };
        for (int s = 0; s < (3); s++) {
            const char *nb = s_text(k->S, VERB(A, SYS_META "/", id, "/", subs[s], "npbind.dat"));
            sliste ms = r_alle(A, nb, "NPWR\\d{5}_\\d{2}");
            if (ms.n == 0) continue;
            if (!mt_hat(&k->NAMEN_CACHE, id)) { mt_setze(A, &k->NAMEN_CACHE, id, (void *)app_titel(k, id)); }
            for (int j = 0; j < ms.n; j++) if (!mt_hat(&k->NPWR_NAMEN, ms.e[j])) mt_setze(A, &k->NPWR_NAMEN, ms.e[j], mt_hole(&k->NAMEN_CACHE, id));
            for (int j = 0; j < ms.n; j++) if (!mt_hat(&k->NPWR_KACHEL, ms.e[j])) mt_setze(A, &k->NPWR_KACHEL, ms.e[j], (void *)a_kopie(A, id));
            /* NEU 1.0.7 (PS5-Test 02.11.2026: DRIVECLUB brachte zwei Listen mit - die zweite ist "DRIVECLUB BIKES"): hat ein Spiel mehrere
             * Trophäen-Listen, bekommen sie Nummern in der Reihenfolge, in der das Spiel sie nennt (npbind.dat) */
            {
                sliste u = {0}; for (int j = 0; j < ms.n; j++) if (!h_hat(&u, ms.e[j])) sl_add(A, &u, ms.e[j]);
                if (u.n > 1) for (int j = 0; j < u.n; j++) if (!mt_hat(&k->NPWR_NR, u.e[j])) mt_setze(A, &k->NPWR_NR, u.e[j], (void *)(intptr_t)(j + 1));
            }
            break;
        }
    }
    /* 1.9 (Konsolentest .102 21.12.2026, da_Chris86: DRIVECLUB auf dem erweiterten Speicher): die Trophäen eines Spiels dort standen als
     * "Spiel nicht mehr da, kann weg". Seine npbind.dat steckt im app.pkg auf dem Laufwerk, unter SYS_META liegt (nach "Alles bereinigen")
     * nichts. Zuordnen wie bei losen PKG-Dateien (namen_nachtragen): PS4 - Kopf der TROPHY.TRP (96 Byte) gleich einer Trophäen-Datei im
     * app.pkg; PS5 - Name der Liste (TROPHY.UCP) gleich dem Titel. Nur lesen, nur die Köpfe. */
    if (usbApps.n > 0) {
        sliste c4 = s_namen(k->S, "/user/trophy/conf", false), c5 = s_namen(k->S, "/user/trophy2/nobackup/conf", false);
        for (int i = 0; i < usbApps.n; i++) {
            const char *id = usbApps.e[i];
            if (!h_m(id, "^[A-Z]{4}\\d{5}$")) continue;
            const char *t = app_titel(k, id);
            if (t && (!t[0] || !strcmp(t, id))) t = NULL;   /* ohne param.sfo auf der SSD kennt app_titel es nicht - dann der Name aus der PKG */
            for (int q = 0; q < 2; q++) {   /* die Trophäen-Datei kann aus dem Spiel oder aus dem Update kommen (DRIVECLUB: Update 1.28) */
            pkginfo pi; pkg_zusatz_info(k, q == 0 ? VERB(A, USB_ERW "/user/app/", id, "/app.pkg") : VERB(A, USB_ERW "/user/patch/", id, "/patch.pkg"), &pi);
            if (!t && pi.titel && pi.titel[0]) t = a_kopie(A, pi.titel);
            for (int c = 0; c < c4.n && pi.trp_n > 0 && t; c++) {
                const char *np = c4.e[c];
                if (!h_m(np, "^NPWR\\d{5}_\\d{2}$") || mt_hat(&k->NPWR_NAMEN, np)) continue;
                unsigned char kb[96]; size_t len = 0; volatile bool ok = false;
                VERSUCHE { ok = s_lies_ab(k->S, VERB(A, "/user/trophy/conf/", np, "/TROPHY.TRP"), 0, sizeof kb, kb, &len) && len == sizeof kb; }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
                if (!ok) continue;
                for (int j = 0; j < pi.trp_n; j++) if (!memcmp(kb, pi.trp[j], sizeof kb)) {
                    mt_setze(A, &k->NPWR_NAMEN, a_kopie(A, np), (void *)t);
                    if (!mt_hat(&k->NPWR_KACHEL, np)) mt_setze(A, &k->NPWR_KACHEL, a_kopie(A, np), (void *)a_kopie(A, id));
                    if (pi.trp_n > 1 && !mt_hat(&k->NPWR_NR, np)) mt_setze(A, &k->NPWR_NR, a_kopie(A, np), (void *)(intptr_t)(j + 1));
                    kern_melde(k, VERB(A, TP("Trophäen-Liste ", "Trophy list "), np, TP(" gehört zu ", " belongs to "), t, " (", id, TP(", erweiterter Speicher)", ", extended storage)")));
                    break;
                }
            }
            }
            for (int c = 0; c < c5.n && t; c++) {
                const char *np = c5.e[c];
                if (!h_m(np, "^NPWR\\d{5}_\\d{2}$") || mt_hat(&k->NPWR_NAMEN, np)) continue;
                const char *u = ucp_titel(k, np);
                if (!u[0] || !titel_gleich(u, t)) continue;
                mt_setze(A, &k->NPWR_NAMEN, a_kopie(A, np), (void *)t);
                if (!mt_hat(&k->NPWR_KACHEL, np)) mt_setze(A, &k->NPWR_KACHEL, a_kopie(A, np), (void *)a_kopie(A, id));
                kern_melde(k, VERB(A, TP("Trophäen-Liste ", "Trophy list "), np, TP(" gehört über den Namen zu ", " belongs by name to "), t, " (", id, TP(", erweiterter Speicher)", ", extended storage)")));
            }
        }
    }
    k->KOMPRIMIERUNG = (sliste){0};
    k->AUFGEKLAPPT = (sliste){0};

    /* ---- ShadowMount ------------------------------------------------ */
    k->SpielQuellen = (sliste){0};
    k->JB_QUELLEN = (sliste){0};
    k->QuelleInfo = mt_neu(false);
    k->ORDNER_CACHE = mt_neu(true);
    k->LINK_CACHE = mt_neu(false);   /* NEU 1.1 (Codex-Prüfung 299): die Suche prüft Spieldateien auf Verknüpfungen - je Suche frisch ("Nochmal nachschauen") */

    k->SUCHE_SCHRITT = 2; k->SUCHE_ORT = ORT_INTERN;   /* NEU 1.1: Fortschritt (nur Anzeige) */
    /* ---- 1 Spiele & Apps (und Tool-Kacheln -> 6) -------------------- */
    /* NEU 1.0.6 (Codex-Prüfung 31, Anlass push_resource): angeboten werden in den Sony-Spielordnern (app, patch, addcont,
     * appmeta/addcont, appmeta/external/addcont - intern, M.2, USB) nur Ordner mit Spielnummer; alles andere bleibt unangetastet */
    for (int i = 0; i < apps.n; i++) {
        const char *x = apps.e[i];
        if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
        if (mt_hat(&app_dateien, x)) continue;   /* NEU 1.3: eine Datei, kein Spiel-Ordner (siehe app_dateien) */
        const char *t = app_titel(k, x);
        const char *roh = k->APP_ROH;
        if (t[0] == 0) { t = kern_titel_liste(A, x); if (!t[0]) t = T("unbekannter Name", "unknown name"); }   /* NEU 1.8: Namensliste */
        sliste p = L1(A, VERB(A, "/user/app/", x));
        bool zwilling = h_hat(&m2Apps, x);
        /* NEU 1.1 (Codex-Prüfung 26.10.2026): auch eine Kopie auf der USB-Erweiterung oder eine gerade nicht erkannte
         * M.2 zählt als möglicher Zwilling - gemeinsame Kachel-Infos bleiben dann stehen. */
        if (h_hat(&usbApps, x)) zwilling = true;   /* nur eine SICHTBARE Kopie (da_Chris86 27.10.2026 21:39) */
        if (h_hat(&appmeta, x)) { mt_setze(A, &benutzt, VERB(A, "/user/appmeta/", x), (void *)1); if (!zwilling) sl_add(A, &p, VERB(A, "/user/appmeta/", x)); }
        if (!zwilling) p = mit_kachel(k, &p, x, &sysmeta);
        /* NEU 1.6 (#899, FW 13.60 - "über den Regeln der PS5"): verweigert die PS5 das Lesen EINES Kachel-Ordners, bricht das nicht mehr
         * das ganze Nachschauen ab. Die Kachel steht gesperrt in der Liste (was darin ist, weiß niemand - nichts davon wird gelöscht). */
        sliste inhalt = {0}; volatile bool inhalt_ok = true;
        VERSUCHE { inhalt = s_namen(k->S, VERB(A, "/user/app/", x), true); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); inhalt_ok = false; } ENDE_VERSUCHE;
        if (!inhalt_ok) {
            /* sein Update und seine Zusatzinhalte gelten als benutzt - sie erscheinen nicht als "ohne Spiel" (bleiben unangetastet) */
            mt_setze(A, &benutzt, VERB(A, "/user/patch/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/addcont/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/appmeta/addcont/", x), (void *)1);
            mt_setze(A, &benutzt, VERB(A, "/user/appmeta/external/addcont/", x), (void *)1);
            /* Codex 612 (P1): auch die auf M.2 und USB-Erweiterung (sonst dort "ohne Spiel" und löschbar, während das Spiel gesperrt bleibt) */
            {   const char *ew[2] = { M2, USB_ERW };
                for (int w = 0; w < 2; w++) {
                    mt_setze(A, &benutzt, VERB(A, ew[w], "/user/patch/", x), (void *)1);
                    mt_setze(A, &benutzt, VERB(A, ew[w], "/user/addcont/", x), (void *)1);
                } }
            MERKE(k, &p, 1, VERB(A, t, " (", x, ")"), .gesperrt = true, .kachel = true,
                  .sperrtext = T("  [GESPERRT: Kachel-Ordner gerade nicht lesbar]", "  [LOCKED: tile folder not readable right now]"),
                  .sperrgrund = T("Gesperrt – die PS5 lässt den Kachel-Ordner gerade nicht lesen. Nochmal nachschauen; bleibt es so, die PS5 neu starten.",
                                  "Locked – the PS5 does not let the tile folder be read right now. Scan again; if it stays like this, restart the PS5."));
            continue;
        }
        if (h_m(roh, "\"deeplinkUri\"\\s*:\\s*\"https?://(127\\.0\\.0\\.1|localhost)")) {
            const char *ad = zwilling ? NULL : kern_app_daten(k, x);   /* NEU 1.1: App-Daten gehen mit der Kachel */
            if (ad) sl_add(A, &p, ad);
            MERKE(k, &p, 6, VERB(A, T("Tool-Kachel: ", "Tool tile: "), t, " (", x, ")"), .kachel = true);
            if (!zwilling) kachel_merken(k, x, VERB(A, "/user/app/", x));
        }
        else if (h_hat(&inhalt, "mount.lnk") || h_hat(&inhalt, "mount_img.lnk")) {
            if (!zwilling) sm_spielteile(k, &p, x, &benutzt, &patches, &addconts, &dlcInfos, &m2Patches, &m2Addconts, &usbPatches, &usbAddconts);   /* NEU 1.5 (Muxi) */
            int sm_vn = k->bau.n;   /* NEU 1.7: der Eintrag der Kachel (für sm_aussenteile) */
            /* NEU 27.10.2026 (da_Chris86 19:50 und 21:39): "Nur Kachel" entfernt die Kachel samt Kachel-Infos - auch wenn M.2 oder USB fehlen
             * oder nicht erkannt werden. Gesperrt wird nur eine Spieldatei, deren Zuordnung nicht sicher ist (vermutet/mehrfach/fremd). */
            const char *q = sm_quelle(k, x);
            const char *ort = quelle_ort(k, q);
            volatile bool da = false, q_gesperrt = false;
            /* NEU 1.0.10: ist schon der gemerkte Ort gesperrt, kann niemand sagen, ob das Spiel dort liegt - kein Abbruch der Suche,
             * keine "tote Kachel" (siehe sm_neue_orte) */
            if (ort[0]) {
                VERSUCHE { da = s_existiert(k->S, q); }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; q_gesperrt = true; } ENDE_VERSUCHE;
            }
            /* NEU 27.10.2026 (Codex-Prüfung 14): trägt die Datei am gemerkten Ort eine ANDERE Kennung im Namen, ist es nicht dieses Spiel */
            bool fremd = false;                        /* dann: unklar - Datei sperren, Kachel nur Kachel */
            if (da) { int sl = txt_letzter(q, '/'); htreffer m = h_mt(A, q + (sl >= 0 ? sl + 1 : 0), "([A-Z]{4}\\d{5})"); if (m.ok && !txt_gleich_ci(m.gr[1], x)) { da = false; fremd = true; } }
            const char *kand = NULL; sliste kands = {0}, gesperrt = {0};
            if (ort[0] && !da) {                       /* NEU 27.10.2026: verschobene Spieldatei suchen - nur als Hinweis */
                sliste andere = {0};
                if (fremd) sl_add(A, &kands, q);
                sm_neue_orte(k, q, x, &andere, &gesperrt);
                if (q_gesperrt) { int sl = txt_letzter(q, '/'); const char *qo = sl > 0 ? a_kopie_n(A, q, (size_t)sl) : q; if (!h_hat(&gesperrt, qo)) sl_add(A, &gesperrt, qo); }
                sl_add_alle(A, &kands, &andere);
                if (kands.n > 0) kand = kands.e[0];
            }
            if (ort[0] && da) {
                bool g = wird_komprimiert(k, q, x);
                qinfo *alt = mt_hole(&k->QuelleInfo, q);
                bool schon = sl_enthaelt(&k->SpielQuellen, q);   /* NEU 1.1: zeigt schon eine andere Kachel hierher (auch nur vermutet) -> mehrdeutig */
                if (!schon) sl_add(A, &k->SpielQuellen, q);
                qinfo *qi = a_hole(A, sizeof *qi); qi->Links = p; qi->Name = VERB(A, t, " (", x, ")"); qi->Gesperrt = g;
                qi->Jb = kern_jb_einstieg(x) || (alt && alt->Jb);
                qi->JbName = kern_jb_einstieg(x) ? qi->Name : (alt ? alt->JbName : NULL);
                if (kern_jb_einstieg(x) && !sl_enthaelt(&k->JB_QUELLEN, q)) sl_add(A, &k->JB_QUELLEN, q);
                if (schon) { if (alt) alt->Mehrfach = true; qi->Mehrfach = true; }
                mt_setze(A, &k->QuelleInfo, q, qi);
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount-Spiel", " - ShadowMount game"), strcmp(ort, "intern") == 0 ? T(" auf der internen SSD", " on the internal SSD") : ""),
                      .quelle = q, .gesperrt = g, .kachel = true);
            }
            /* da_Chris86 27.10.2026 19:38: Die Kachel (interne SSD) bleibt immer löschbar - "nur Kachel", nie die Spieldatei.
             * Gesperrt wird nur, was eine nicht erreichbare oder nicht sicher zugeordnete SPIELDATEI betrifft. */
            else if (ort[0] && kand) {                /* NEU 27.10.2026: vermutlich verschoben - Kachel: nur Kachel; vermutete Datei: gesperrt */
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spiel vermutlich verschoben nach ", " - ShadowMount: game probably moved to "), kand,
                                     T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
                for (int c = 0; c < kands.n; c++) {      /* alle Kandidaten sperren (Codex-Prüfung 14) */
                    qinfo *alt = mt_hole(&k->QuelleInfo, kands.e[c]);
                    if (kern_jb_einstieg(x) && !sl_enthaelt(&k->JB_QUELLEN, kands.e[c])) sl_add(A, &k->JB_QUELLEN, kands.e[c]);
                    if (alt) { alt->Mehrfach = true; if (kern_jb_einstieg(x)) { alt->Jb = true; alt->JbName = VERB(A, t, " (", x, ")"); } continue; }   /* schon echte Quelle einer anderen Kachel -> mehrdeutig, gesperrt */
                    sl_add(A, &k->SpielQuellen, kands.e[c]);
                    qinfo *qi = a_hole(A, sizeof *qi); qi->Name = VERB(A, t, " (", x, ")"); qi->Gesperrt = true; qi->Vermutet = true; qi->Jb = kern_jb_einstieg(x); qi->JbName = qi->Jb ? qi->Name : NULL;
                    mt_setze(A, &k->QuelleInfo, kands.e[c], qi);
                }
            }
            else if (ort[0]) {
                /* NEU 1.0.6: USB-Speicher/USB-Stick gerade nicht angesteckt -> nicht "tote Kachel", sondern Datenträger fehlt (wie bis 1.0.5 für /mnt/usb) */
                const char *wurzel = NULL;
                if (strcmp(ort, "M.2") != 0) { htreffer w = h_mt(A, q, "^(/mnt/[^/]+)/"); if (w.ok) wurzel = w.gr[1]; }
                if (wurzel && !s_existiert(k->S, wurzel))
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: ", " - ShadowMount: "), T("Datenträger mit dem Spiel nicht gefunden (", "drive with the game not found ("), q, ")", T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
                else if (gesperrt.n > 0)   /* NEU 1.0.10: nicht überall nachsehbar - nicht "tot"; die Kachel bleibt löschbar (nur Kachel), die Datei unberührt */
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spieldatei nicht gefunden, aber nicht jeder Ordner ließ sich ansehen (gesperrt: ", " - ShadowMount: game file not found, but not every folder could be checked (locked: "),
                                         sl_join(A, &gesperrt, ", "), T(") – es liegt vielleicht dort, nur die Kachel wird gelöscht", ") – it may be there, only the tile is deleted")), .kachel = true);
                else if (strcmp(ort, "M.2") == 0 && k->M2_UNKLAR)   /* M.2 nicht erkannt: Spiel nicht erreichbar - die Kachel bleibt löschbar (nur Kachel) */
                    MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: M.2 nicht erkannt, Spiel gerade nicht erreichbar", " - ShadowMount: M.2 not detected, game not reachable right now")), .kachel = true);
                else
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: Spiel nicht mehr da, tote Kachel", " - ShadowMount: game gone, dead tile")), .kachel = true, .smTipp = true);
            }
            else {
                const char *wo = q[0] == 0 ? T("Speicherort unbekannt", "location unknown") : VERB(A, T("Spiel liegt auf ", "game is at "), q);
                /* NEU 27.10.2026 (Codex-Prüfung 11): Spiel auf einem Wechseldatenträger, der gerade fehlt -> Text sagt das; die Kachel bleibt löschbar (nur Kachel) */
                volatile bool q_fehlt = false;   /* NEU 1.0.10: ein gesperrter Ordner bricht die Suche nicht ab (siehe sm_neue_orte) */
                if (q[0] == '/' && h_like(q, "/mnt/*")) {
                    VERSUCHE { q_fehlt = !s_existiert(k->S, q); }
                    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); q_fehlt = false; } ENDE_VERSUCHE;
                }
                if (q_fehlt)
                    wo = VERB(A, T("Datenträger mit dem Spiel nicht gefunden (", "drive with the game not found ("), q, ")");
                MERKE(k, &p, 1, VERB(A, t, " (", x, ")", T(" - ShadowMount: ", " - ShadowMount: "), wo, T(", nur die Kachel wird gelöscht", ", only the tile is deleted")), .kachel = true);
            }
            if (!zwilling) kachel_merken(k, x, VERB(A, "/user/app/", x));   /* NEU 1.0.6: ShadowMount-Kachel (jeder Fall oben merkt genau einen Eintrag) */
            if (!zwilling && k->bau.n == sm_vn + 1) sm_aussenteile(k, x, t, k->bau.e[sm_vn], &m2Patches, &m2Addconts, &usbPatches, &usbAddconts);   /* NEU 1.7 (Punkt 4) */
        }
        else {
            merke_spielteile(k, &p, 1, t, x, "/user", h_hat(&patches, x), h_hat(&addconts, x), &dlcInfos, &benutzt, zwilling);
        }
    }

    k->SUCHE_SCHRITT = 3;
    /* ---- 2 Spielstände -------------------------------------------- */
    for (int i = 0; i < homes.n; i++) {
        const char *sds[2] = { "savedata", "savedata_prospero" };
        for (int s = 0; s < 2; s++) {
            sliste xs = s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/", sds[s]), false);
            for (int j = 0; j < xs.n; j++) {
                const char *x = xs.e[j];
                if (h_like(x, "sce_*") || h_like(x, "NPXS*")) continue;
                sliste l = L1(A, VERB(A, "/user/home/", homes.e[i], "/", sds[s], "/", x));
                /* NEU 1.0.7 (Recherche 31.10.2026, recherche_sony_ordner_B: MacheteSVG, PS5-Suite, Save-Mounter): Zu jedem Spielstand
                 * gehören Bild und Beschreibung in <savedata>_meta(/user)/<Kennung>. Sie gehen mit dem Spielstand, nie allein - bis 1.0.6
                 * blieben sie als Rest liegen. Nur was es wirklich gibt. */
                if (h_m(x, "^[A-Z]{4}\\d{5}$")) {
                    const char *m[2] = { VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_meta/user/", x), VERB(A, "/user/home/", homes.e[i], "/", sds[s], "_meta/", x) };
                    for (int q = 0; q < 2; q++) if (s_existiert(k->S, m[q])) sl_add(A, &l, m[q]);
                }
                MERKE(k, &l, 2, VERB(A, T("Spielstand ", "Saved data "), mit_name_spst(k, x)), 0);
            }
        }
    }

    k->SUCHE_SCHRITT = 4;
    /* ---- 4 Bilder & Videos ----------------------------------------- */
    sliste galerieReihe = {0};
    mtab gPfade = mt_neu(true), gBilder = mt_neu(true), gVideos = mt_neu(true);
    const char *arten[2] = { "photo", "video" };
    for (int a1 = 0; a1 < 2; a1++) {
        sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/", arten[a1]), false);
        for (int i = 0; i < appsg.n; i++) {
            sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/", arten[a1], "/", appsg.e[i]), false);
            for (int j = 0; j < ids.n; j++) {
                const char *id = ids.e[j];
                if (!mt_hat(&gPfade, id)) {
                    sl_add(A, &galerieReihe, id);
                    sliste *np = a_hole(A, sizeof *np); mt_setze(A, &gPfade, id, np);
                    mt_setze(A, &gBilder, id, (void *)(intptr_t)0); mt_setze(A, &gVideos, id, (void *)(intptr_t)0);
                }
                const char *pf = VERB(A, "/user/av_contents/", arten[a1], "/", appsg.e[i], "/", id);
                sl_add(A, (sliste *)mt_hole(&gPfade, id), pf);
                int n = zaehle_medien(k, pf);
                mtab *ziel = a1 == 0 ? &gBilder : &gVideos;
                mt_setze(A, ziel, id, (void *)(intptr_t)((intptr_t)mt_hole(ziel, id) + n));
            }
        }
    }
    sliste vorschauReste = {0};
    {
        sliste arts = s_namen(k->S, "/user/av_contents/thumbnails", false);
        for (int a1 = 0; a1 < arts.n; a1++) {
            sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/thumbnails/", arts.e[a1]), false);
            for (int i = 0; i < appsg.n; i++) {
                sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/thumbnails/", arts.e[a1], "/", appsg.e[i]), false);
                for (int j = 0; j < ids.n; j++) {
                    const char *pf = VERB(A, "/user/av_contents/thumbnails/", arts.e[a1], "/", appsg.e[i], "/", ids.e[j]);
                    if (mt_hat(&gPfade, ids.e[j])) sl_add(A, (sliste *)mt_hole(&gPfade, ids.e[j]), pf); else sl_add(A, &vorschauReste, pf);
                }
            }
        }
    }
    /* NEU 1.0.7 (PS5-Test 02.11.2026): /user/av_contents/sdr/<photo|video>/<App>/<Spiel> ist eine zweite Fassung der Aufnahmen - auf
     * da_Chris86s PS5 dieselben Ordner, zur selben Minute angelegt wie die Red-Dead-Aufnahmen (vermutlich die PS5-eigene SDR-Fassung von
     * HDR-Screenshots). Sie gehört zu "Aufnahmen von <Spiel>" und geht mit ihnen; gezählt werden die Originale (keine Doppelzählung).
     * Bis hier stand der ganze Ordner als "Weitere Galerie-Daten: sdr/photo - Inhalt unklar, lieber stehen lassen". */
    mtab sdrDrin = mt_neu(true);
    {
        sliste arts = s_namen(k->S, "/user/av_contents/sdr", false);
        for (int a1 = 0; a1 < arts.n; a1++) {
            if (!h_m(arts.e[a1], "^(photo|video)$")) continue;
            bool foto = h_gleich(arts.e[a1], "photo");
            sliste appsg = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", arts.e[a1]), false);
            for (int i = 0; i < appsg.n; i++) {
                sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", arts.e[a1], "/", appsg.e[i]), false);
                for (int j = 0; j < ids.n; j++) {
                    const char *id = ids.e[j];
                    if (!r_m(id, "^[A-Z]{4}\\d{5}$")) continue;
                    const char *pf = VERB(A, "/user/av_contents/sdr/", arts.e[a1], "/", appsg.e[i], "/", id);
                    /* Codex-Prüfung 40 (3/4): nur zusammen mit echten Original-Aufnahmen - die löscht Sony, die zweite Fassung geht danach mit.
                     * Gibt es zu dieser Kennung keine Original-Aufnahme, bleibt sie wie bisher "Weitere Galerie-Daten" (Inhalt unklar) - ohne
                     * Original wäre nicht belegt, dass das Löschen der Datei allein keine Leiche in der Mediengalerie hinterlässt. */
                    (void)foto;
                    if (!mt_hat(&gPfade, id) || (intptr_t)mt_hole(&gBilder, id) + (intptr_t)mt_hole(&gVideos, id) <= 0) continue;
                    /* Codex-Prüfung 41 (3): JEDE Aufnahme der zweiten Fassung (Unterordner, z. B. 16a) braucht ihr Original im selben
                     * Unterordner unter photo|video/<App>/<Spiel> - sonst bleibt die ganze zweite Fassung "Weitere Galerie-Daten" */
                    {
                        sliste su = s_namen(k->S, pf, false), ou = s_namen(k->S, VERB(A, "/user/av_contents/", arts.e[a1], "/", appsg.e[i], "/", id), false);
                        bool alle = su.n > 0;
                        for (int q = 0; q < su.n && alle; q++) if (!h_hat(&ou, su.e[q])) alle = false;
                        if (!alle) continue;
                    }
                    sl_add(A, (sliste *)mt_hole(&gPfade, id), pf);
                    mt_setze(A, &sdrDrin, pf, (void *)1);
                }
            }
        }
    }
    for (int i = 0; i < galerieReihe.n; i++) {
        const char *id = galerieReihe.e[i];
        sliste teile = {0};
        long b = (long)(intptr_t)mt_hole(&gBilder, id), v = (long)(intptr_t)mt_hole(&gVideos, id);
        if (b > 0) sl_add(A, &teile, VERB(A, zahl(A, b), T(" Screenshot", " screenshot"), b != 1 ? "s" : ""));
        if (v > 0) sl_add(A, &teile, VERB(A, zahl(A, v), T(" Video", " video"), v != 1 ? "s" : "")   /* 1.1: englisch klein mitten im Satz */);
        const char *was = teile.n > 0 ? sl_join(A, &teile, ", ") : T("leerer Ordner", "empty folder");
        sliste *gp = mt_hole(&gPfade, id);
        MERKE(k, gp, 4, VERB(A, T("Aufnahmen von ", "Captures of "), galerie_name(k, id, gp), ": ", was), 0);
    }
    if (vorschauReste.n > 0) MERKE(k, &vorschauReste, 4, VERB(A, T("Vorschaubilder ohne Aufnahme (", "Thumbnails without capture ("), zahl(A, vorschauReste.n), T(") – Reste", ") – leftovers")), 0);
    sliste leere = {0};
    {
        sliste ids = s_namen(k->S, "/user/av_contents/content_tmp", false);
        for (int i = 0; i < ids.n; i++) {
            const char *pf = VERB(A, "/user/av_contents/content_tmp/", ids.e[i]);
            int n = s_namen(k->S, pf, false).n;
            /* NEU 1.1 (U12): Sammel-Eintrag - ein geschützter leerer Ordner (Homebrew Launcher) fällt nur
             * selbst heraus, die übrigen Reste bleiben wählbar (sonst verschwände der ganze Eintrag) */
            if (n == 0 && kern_laufende_aufnahme(pf)) continue;      /* NEU 1.1 (U16): laufende Aufnahme der PS5 - nie anbieten */
            /* NEU 1.0.9 (Christian 08.11.2026 10:10, Bild aus 1.0.8: "Leere Aufnahme-Zwischenordner (2)" mit content_tmp/PPSA01650 und
             * content_tmp/PSCL00002 unter dem Bild von Y2JB; an der PS5 nachgesehen): diesen Ordner legt die PS5 beim Start einer App selbst
             * an - beide waren an diesem Morgen beim Start von Y2JB (YouTube-App) bzw. PS5 Cleanup neu da. Leer und die App noch da
             * (installiert oder mit Kachel) = kein Rest, wie bei PlayGo und den ShadowMount-Ordnern; geht die App, nimmt das Löschen ihn
             * mit (kern_loeschen.c zwischenordner_weg). Der von PS5 Cleanup geht nur mit der Selbstentfernung (kern_loeschen.c 2b), der
             * von Systemprogrammen (NPXS) nie. */
            if (h_m(ids.e[i], "^PSCL0000[12]$")) continue;   /* Codex-Prüfung 127: der eigene auch nicht leer (kern_schutz.c sperrt ihn) */
            if (n == 0 && (h_like(ids.e[i], "NPXS*") || h_hat(&apps, ids.e[i]) || h_hat(&m2Apps, ids.e[i])
                                                   || h_hat(&usbApps, ids.e[i]) || h_hat(&appmeta, ids.e[i]) || h_hat(&sysmeta, ids.e[i]))) continue;
            if (n == 0 && k->SCHUTZ.aktiv) {          /* NEU 1.1 (S3): "leer" nur, wenn das Lesen wirklich klappt */
                volatile bool ok = false;
                VERSUCHE { dliste *pl = s_liste(k->S, pf, true); ok = pl == NULL || pl->n == 0; }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
                if (!ok) continue;
            }
            if (n == 0) { if (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, pf)) sl_add(A, &leere, pf); }
            else { sliste l = L1(A, pf); MERKE(k, &l, 4, VERB(A, T("Unfertige Aufnahme von ", "Unfinished capture of "), galerie_name(k, ids.e[i], NULL), " (", zahl(A, n), n != 1 ? T(" Dateien", " files") : T(" Datei", " file"), ")"), 0); }
        }
    }
    if (leere.n > 0) MERKE(k, &leere, 4, VERB(A, T("Leere Aufnahme-Zwischenordner (", "Empty capture temp folders ("), zahl(A, leere.n), T(") – Reste", ") – leftovers")), 0);
    /* NEU 1.0.10 (PS5-Test 13.11.2026 22:18, /user/temp/share/FAKE77031 und PPSA99000 nach der vollständigen Bereinigung): auch diesen Ordner
     * legt die PS5 je App selbst an (belegt an PSCL00002, kern_loeschen.c 2b). Leer und die App nicht mehr da = Rest; nie der eigene, nie der
     * eines Systemprogramms. Geht die App in diesem Lauf, nimmt das Löschen ihn mit (zwischenordner_weg). */
    /* NEU 1.3 (da_Chris86 22.11.2026 09:10, "wir gehen den sicheren Weg und bieten ihn unter Sonstiges an"): eine LEERE Datei direkt im
     * Kachel-Ordner /user/app mit einer Spielnummer als Namen. Sony legt dort nur Ordner an - eine leere Datei ist ein Rest, es geht nichts
     * verloren. Auf seiner PS5: KRKN00001 (PS5-Test 22.11.2026 09:07: Cooling Center legt sie beim Start an, bevor es Kraken Mount startet;
     * Kraken Mount findet sie vor und legt dann keine eigene Kachel an). Die Nummer nennen mehrere Programme (Kraken Mount, TITAN CORE,
     * Cooling Center) - darum ohne Programmnamen unter "Sonstiges", nicht geraten. Bis hier blieb sie unangetastet (Entscheidung 21.11.2026:
     * sie stand fälschlich als "unbekannter Name – Spiel" da, siehe app_dateien). Nie Sony (NPXS), nie PS5 Cleanup selbst, nie eine Datei
     * mit Inhalt (die bleibt unangetastet - was sie ist, weiß nur ihr Tool). */
    {
        sliste ad = {0};
        dliste *al = s_liste(k->S, "/user/app", true);
        for (int i = 0; al && i < al->n; i++) {
            const datei *d = &al->e[i];
            if (d->ist_ordner || d->ist_link || d->groesse != 0) continue;
            if (!h_m(d->name, "^[A-Z]{4}\\d{5}$") || h_like(d->name, "NPXS*") || h_m(d->name, "^PSCL0000[12]$")) continue;
            const char *pf = VERB(A, "/user/app/", d->name);
            if (k->SCHUTZ.aktiv && !kern_selbstschutz_anbieten(k, pf)) continue;
            sl_add(A, &ad, pf);
        }
        if (ad.n == 1) MERKE(k, &ad, 5, VERB(A, T("Reste: leere Datei im Kachel-Ordner (", "Leftovers: empty file in the tile folder ("), ad.e[0] + 10, ")"), 0);
        else if (ad.n > 1) MERKE(k, &ad, 5, VERB(A, T("Reste: leere Dateien im Kachel-Ordner (", "Leftovers: empty files in the tile folder ("), zahl(A, ad.n), ")"), 0);
    }
    /* NEU 1.9 (Testkonsole .102 19.12.2026 nach "Alles bereinigen": /user/homebrew/var/cache/fontconfig blieb liegen): Homebrew-Programme
     * mit dem Präfix /user/homebrew legen dort Zwischenspeicher an (Schriften-Liste von fontconfig). Er gehört keinem einzelnen Programm und
     * kommt von selbst wieder - ein Eintrag unter Sonstiges. Nur var/cache, nie der Rest von /user/homebrew. */
    if (s_existiert(k->S, "/user/homebrew/var/cache")) {
        volatile bool voll = false;
        VERSUCHE { dliste *hc = s_liste(k->S, "/user/homebrew/var/cache", true); voll = hc && hc->n > 0; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); voll = false; } ENDE_VERSUCHE;
        if (voll && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, "/user/homebrew/var/cache"))) {
            sliste hl = L1(A, "/user/homebrew/var/cache");
            MERKE(k, &hl, 5, T("Zwischenspeicher von Homebrew-Programmen (/user/homebrew/var/cache)", "cache of homebrew programs (/user/homebrew/var/cache)"), 0);
        }
    }
    /* NEU 1.9 (Testkonsole .102 19.12.2026): Symbole der nexHEN-Toolbox im Systembereich (kern_schutz.c kern_nexhen_symbol). Die Namen h1..h5.png
     * sind allgemein - sie zählen nur, wenn das nexHEN-Logo im selben Ordner liegt. Ist nexHEN noch in Gebrauch, legt es sie beim Start neu an. */
    /* NEU 1.9: der ganze /system_ex-Teil (nexHEN-Symbole + Datums-Spur) ist nur Auskunft/Beiwerk. Lässt die PS5 /system_ex gerade nicht
     * lesen (550), darf das NIE die ganze Suche abbrechen (S3) - anders als bei echten Datenbereichen. Darum tolerant: jeder Lesefehler hier
     * wird verschluckt, nur der Nutzer-Abbruch und die Speicherbremse (beide AUSN_ABBRUCH) werfen weiter. */
    VERSUCHE {
        static const char *const NX_LOGO = "/system_ex/vsh_asset/nexHENic.png";
        static const char *const NX_START = "/system_ex/rnps/apps/NPXS40008/assets/src/modules/categoriesList/assets/texture/nexhen_sicon.png";
        sliste nl = {0};
        /* zweites Schloss: nur mit echtem Datum - Sonys Dateien dort tragen den 01.01.1980 (sys_zeit) */
        if (s_existiert(k->S, NX_LOGO) && sys_zeit(k, NX_LOGO) == 1) {
            for (int i = 1; i <= 5; i++) { const char *q = VERB(A, "/system_ex/vsh_asset/h", zahl(A, i), ".png"); if (s_existiert(k->S, q) && sys_zeit(k, q) == 1) sl_add(A, &nl, q); }
            sl_add(A, &nl, NX_LOGO);
        }
        if (s_existiert(k->S, NX_START) && sys_zeit(k, NX_START) == 1) sl_add(A, &nl, NX_START);
        if (nl.n > 0 && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, nl.e[0])))
            /* 1.9 (da_Chris86 22.12.2026, .23: "nexHEN wieder doppelt - bei Apps und bei Sonstiges"): unter Apps wie nexHENs Einstellungen (/data/nexHEN) */
            MERKE(k, &nl, 6, T("nexHEN – Symbole der Toolbox im Systembereich (/system_ex)", "nexHEN – toolbox icons in the system area (/system_ex)"), 0);
        if (s_existiert(k->S, "/system_ex")) sys_datiert_suchen(k, "/system_ex", 0);   /* nur Auskunft fürs Protokoll */
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
    {
        sliste ts = s_namen(k->S, "/user/temp/share", false), tl = {0};
        for (int i = 0; i < ts.n; i++) {
            const char *x = ts.e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_m(x, "^(PSCL0000[12]|NPXS\\d{5})$")) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x)) continue;
            const char *pf = VERB(A, "/user/temp/share/", x);
            volatile bool ok = false;
            VERSUCHE { dliste *pl = s_liste(k->S, pf, true); ok = pl != NULL && pl->n == 0; }
            FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ok = false; } ENDE_VERSUCHE;
            if (ok && (!k->SCHUTZ.aktiv || kern_selbstschutz_anbieten(k, pf))) sl_add(A, &tl, pf);
        }
        if (tl.n > 0) {   /* Codex-Prüfung 213: wie die leeren Einhängeordner - "Reste: " (grün, ART_REST) und nur leer (nur RMD, nie mit Inhalt) */
            MERKE(k, &tl, 5, VERB(A, T("Reste: leere Zwischenordner gelöschter Apps (", "Leftovers: empty temp folders of removed apps ("), zahl(A, tl.n), ")"), 0);
            if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
        }
    }
    {
        sliste ss = s_namen(k->S, "/user/av_contents", false);
        sliste fest = {0}; sl_add(A, &fest, "photo"); sl_add(A, &fest, "video"); sl_add(A, &fest, "thumbnails"); sl_add(A, &fest, "content_tmp");
        for (int i = 0; i < ss.n; i++) {
            const char *s = ss.e[i];
            if (h_hat(&fest, s)) continue;
            if (h_gleich(s, "sdr")) {   /* NEU 1.0.7: was nicht zu "Aufnahmen von …" gehört, einzeln wie bisher */
                sliste xs = s_namen(k->S, "/user/av_contents/sdr", false);
                for (int j = 0; j < xs.n; j++) {
                    if (!h_m(xs.e[j], "^(photo|video)$")) { sliste l = L1(A, VERB(A, "/user/av_contents/sdr/", xs.e[j])); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), "sdr/", xs.e[j]), 0); continue; }
                    sliste ag = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", xs.e[j]), false);
                    for (int g = 0; g < ag.n; g++) {
                        sliste ids = s_namen(k->S, VERB(A, "/user/av_contents/sdr/", xs.e[j], "/", ag.e[g]), false);
                        for (int q = 0; q < ids.n; q++) {
                            const char *pf = VERB(A, "/user/av_contents/sdr/", xs.e[j], "/", ag.e[g], "/", ids.e[q]);
                            if (mt_hat(&sdrDrin, pf)) continue;
                            sliste l = L1(A, pf); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), "sdr/", xs.e[j], "/", ag.e[g], "/", mit_name(k, ids.e[q])), 0);
                        }
                    }
                }
                continue;
            }
            sliste xs = s_namen(k->S, VERB(A, "/user/av_contents/", s), false);
            for (int j = 0; j < xs.n; j++) { sliste l = L1(A, VERB(A, "/user/av_contents/", s, "/", xs.e[j])); MERKE(k, &l, 4, VERB(A, T("Weitere Galerie-Daten: ", "Other gallery data: "), s, "/", mit_name(k, xs.e[j])), 0); }
        }
    }

    k->SUCHE_SCHRITT = 5;
    /* ---- 3 Trophäen ------------------------------------------------ */
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, Testkonsole .102): der Gesamtzähler sce_trop führt die PS4-Spiele des Kontos (verschlüsselt).
     * Fortschritt, Gesamtzähler und Listen der PS4-Spiele müssen zusammenpassen - einzeln gelöscht zeigt die PS5 "Laden nicht möglich", und
     * ein PS4-Spiel kann beim Start hängen. Darum gehen sie je Konto nur zusammen (kern_ps4tr_mitnehmen). Hier: wer hat Fortschritt für
     * welches PS4-Spiel - Listen-Nummer -> Konten. */
    mtab ps4tr = mt_neu(true);
    mtab ps5tr = mt_neu(true);   /* NEU 1.9 (.102 20.12.2026): Listen-Nummern, für die ein Konto Fortschritt eines PS5-Spiels hat */
    /* NEU 1.9 (16.12.2026, Test auf der .102): PS5 Cleanup kann ein PS4-Spiel selbst aus der Spiele-Liste im Gesamtzähler austragen (SITE PS4TR,
     * app/plattform_ps5.c) - dann geht der Fortschritt eines Spiels einzeln. Seit 16.12.2026 auch mit erspielten Trophäen (Test Driveclub
     * auf der .102): die Zugriffsschicht zieht sie in der Liste und in trpsummary.dat ab. Nur zusammen bleibt es, wenn die Zusammenfassung
     * (trpsummary.dat) fehlt oder einen unbekannten Aufbau hat. */
    mtab ps4einz = mt_neu(true);
    {
        volatile bool einz = false;
        VERSUCHE { einz = s_befehl(k->S, BEF_PS4TR_FRAGE, NULL).code == 200; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); einz = false; } ENDE_VERSUCHE;
        k->PS4TR_EINZELN = einz;
        for (int i = 0; einz && i < homes.n; i++) {
            volatile int leer = -1;
            VERSUCHE {
                const unsigned char *dd = NULL; size_t nn = 0;
                if (s_kopf(k->S, VERB(A, "/user/home/", homes.e[i], "/trophy/data/sce_trop/trpsummary.dat"), 4096, &dd, &nn)) leer = kern_trpsummary_leer(dd, nn);
            } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); leer = -1; } ENDE_VERSUCHE;
            if (leer >= 0) mt_setze(A, &ps4einz, homes.e[i], (void *)1);
        }
    }
    for (int i = 0; i < homes.n; i++) {
        sliste xs = s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/trophy/data"), false);
        for (int j = 0; j < xs.n; j++) {
            if (!h_m(xs.e[j], "^NPWR")) continue;
            const char *xb = npwr_basis(k, xs.e[j]);
            if (!mt_hat(&ps4tr, xb)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &ps4tr, xb, n); }
            sliste *ko = mt_hole(&ps4tr, xb);
            bool schon = false; for (int q = 0; q < ko->n; q++) if (!strcmp(ko->e[q], homes.e[i])) schon = true;
            if (!schon) sl_add(A, ko, a_kopie(A, homes.e[i]));
        }
    }
    for (int i = 0; i < homes.n; i++) {
        const char *u = homes.e[i];
        sliste xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy/data"), false);
        int ps4sp = 0;   /* NEU 1.9: PS4-Spiele mit Fortschritt in diesem Konto (eine Kopie "<Liste>_BK" zählt mit ihrer Liste) */
        { mtab ges = mt_neu(true); for (int j = 0; j < xs.n; j++) if (h_m(xs.e[j], "^NPWR") && !mt_hat(&ges, npwr_basis(k, xs.e[j]))) { mt_setze(A, &ges, npwr_basis(k, xs.e[j]), (void *)1); ps4sp++; } }
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            const char *t;
            bool zaehler = h_gleich(x, "sce_trop"), ps4 = h_m(x, "^NPWR");
            if (zaehler) t = T("Trophäen-Gesamtzähler (Level, Bronze/Silber/Gold und die Liste deiner PS4-Spiele)", "Trophy totals (level, bronze/silver/gold and the list of your PS4 games)");
            else if (ps4) { const char *xb = npwr_basis(k, x);   /* NEU 1.0.8: Kopie "<Liste>_BK" */
                t = VERB(A, T("Trophäen-Fortschritt: ", "Trophy progress: "), trophaen_name(k, xb), T(" (PS4-Spiel)", " (PS4 game)"), trophaen_weg(k, xb), npwr_kopie(k, x, xb)); }
            else t = VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy/data/", x);
            sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy/data/", x));
            MERKE(k, &l, 3, t, 0);
            if (k->MERKE_OK && (zaehler || ps4)) {   /* NEU 1.9: gehört zu den PS4-Trophäen dieses Kontos */
                eintrag *f = k->bau.e[k->bau.n - 1];
                f->Ps4TrKonto = a_kopie(A, u);
                if (zaehler) f->Ps4TrSpiele = ps4sp;
                else if (mt_hat(&ps4einz, u) && h_m(x, "^NPWR\\d{5}_\\d{2}$")) f->Ps4TrSpiel = a_kopie(A, x);   /* NEU 1.9: einzeln (Kopien "_BK" nicht) */
            }
            const char *xn = npwr_basis(k, x);
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, xn)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, xn);
        }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy"), false);
        for (int j = 0; j < xs.n; j++)
            if (!h_gleich(xs.e[j], "data")) { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy/", xs.e[j])); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy/", xs.e[j]), 0); }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2/nobackup/data"), false);
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            const char *xb = npwr_basis(k, x);   /* NEU 1.0.8: Kopie "<Liste>_BK" */
            const char *t = h_m(x, "^NPWR") ? VERB(A, T("Trophäen-Fortschritt: ", "Trophy progress: "), trophaen_name(k, xb), trophaen_weg(k, xb), npwr_kopie(k, x, xb))
                                             : VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/nobackup/data/", x);
            sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/nobackup/data/", x));
            MERKE(k, &l, 3, t, 0);
            if (h_m(x, "^NPWR") && !mt_hat(&ps5tr, xb)) mt_setze(A, &ps5tr, xb, (void *)1);
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, xb)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, xb);
        }
        xs = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2"), false);
        for (int j = 0; j < xs.n; j++) {
            const char *x = xs.e[j];
            if (h_gleich(x, "nobackup")) {
                sliste ys = s_namen(k->S, VERB(A, "/user/home/", u, "/trophy2/nobackup"), false);
                for (int y = 0; y < ys.n; y++)
                    if (!h_gleich(ys.e[y], "data")) { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/nobackup/", ys.e[y])); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/nobackup/", ys.e[y]), 0); }
            }
            else { sliste l = L1(A, VERB(A, "/user/home/", u, "/trophy2/", x)); MERKE(k, &l, 3, VERB(A, T("Trophäen-Daten ", "Trophy data "), "trophy2/", x), 0); }
        }
    }
    mtab pakete = mt_neu(true);
    {
        const char *os[3] = { "/user/trophy2/nobackup/conf", "/user/trophy/conf", "/user/np_uds/nobackup/conf" };
        for (int o = 0; o < 3; o++) {
            sliste xs = s_namen(k->S, os[o], false);
            for (int j = 0; j < xs.n; j++) {
                const char *x = xs.e[j];
                if (!h_m(x, "^NPWR\\d{5}_\\d{2}$")) continue;
                if (!mt_hat(&pakete, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &pakete, x, n); }
                sl_add(A, (sliste *)mt_hole(&pakete, x), VERB(A, os[o], "/", x));
            }
        }
    }
    {
        sliste schl = {0}; for (int i = 0; i < pakete.n; i++) sl_add(A, &schl, pakete.e[i].k);
        if (schl.n > 1) qsort(schl.e, (size_t)schl.n, sizeof(char *), vergleich_ci_kultur);
        for (int i = 0; i < schl.n; i++) {
            const char *kk = schl.e[i];
            sliste *pk = mt_hole(&pakete, kk);
            if (mt_hat(&k->NPWR_NAMEN, kk)) {
                MERKE(k, pk, 3, VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel noch da, nur mit dem Spiel löschen (Namen/Bilder, nicht dein Fortschritt)", " - game still installed, delete only with the game (names/images, not your progress)")), .quelle = "", .gesperrt = false);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->Paket = true;
            }
            else { MERKE(k, pk, 3, VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel nicht mehr da, kann weg (Namen/Bilder, nicht dein Fortschritt)", " - game removed, can go (names/images, not your progress)")), 0); }
            if (k->MERKE_OK && mt_hat(&k->NPWR_NR, kk)) ((eintrag *)k->bau.e[k->bau.n - 1])->ListeNr = (int)(intptr_t)mt_hole(&k->NPWR_NR, kk);   /* NEU 1.0.7 (02.11.2026) */
            /* NEU 1.9 (.102 20.12.2026): Fortschritt von PS5-Spielen ohne ihre Liste -> "Laden nicht möglich" für ALLE Trophäen, mit der Liste
             * lädt es sofort wieder. Die Liste geht nur mit dem ganzen Fortschritt dafür (kern_auswahl ps4tr_mit); Listen installierter Spiele
             * (Paket) seit 20.12. abends ebenso; "Alles bereinigen" nimmt sie wie bisher nur, wenn kein Spiel bleibt (kern_komplett_pakete). */
            if (k->MERKE_OK && mt_hat(&ps5tr, kk) && h_hat(pk, VERB(A, "/user/trophy2/nobackup/conf/", kk))) {
                eintrag *f = k->bau.e[k->bau.n - 1];
                if (!f->Gesperrt) {   /* 1.9 (20.12.2026 abends): auch die Liste eines installierten Spiels (Paket) - allein weg, zeigt die PS5 ebenso gar keine Trophäen mehr */
                    f->Ps5TrListe = a_kopie(A, kk); f->Gesperrt = true;
                    if (f->Paket) f->Text = f->TextBasis = VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel noch da, geht nur mit deinem Fortschritt (Namen/Bilder)", " - game still installed, goes only with your progress (names/images)"));
                    else f->Text = f->TextBasis = VERB(A, T("Trophäen-Liste: ", "Trophy list: "), trophaen_name(k, kk), T(" - Spiel nicht mehr da, geht nur mit deinem Fortschritt (Namen/Bilder)", " - game removed, goes only with your progress (names/images)"));
                    f->SperrGrund = T("Gehört zu deinem Trophäen-Fortschritt – geht mit, wenn du den Fortschritt dieses Spiels löschst. Allein gelöscht kann die PS5 gar keine Trophäen mehr anzeigen.",
                                      "Belongs to your trophy progress – goes with it when you delete this game's progress. Deleted on its own, the PS5 can no longer show any trophies.");
                }
            }
            /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, Test T4): die Liste eines PS4-Spiels, für das ein Konto Fortschritt hat, allein gelöscht -
             * die Trophäen-Übersicht lädt nicht mehr, bis das Spiel wieder gestartet wird (ohne das Spiel nie mehr). Gesperrt; sie geht mit, wenn
             * die PS4-Trophäen aller Konten mit Fortschritt dafür ganz weggehen (kern_ps4tr_mitnehmen). */
            if (k->MERKE_OK && mt_hat(&ps4tr, kk) && h_hat(pk, VERB(A, "/user/trophy/conf/", kk))) {
                eintrag *f = k->bau.e[k->bau.n - 1];
                const sliste *wer = mt_hole(&ps4tr, kk);
                f->Ps4TrListe = true; f->Gesperrt = true;
                f->Ps4TrKonten = sl_kopie(A, wer);
                bool alle_einz = true; for (int q = 0; q < wer->n; q++) if (!mt_hat(&ps4einz, wer->e[q])) alle_einz = false;
                if (alle_einz)   /* NEU 1.9 (16.12.2026): Fortschritt geht einzeln - die Liste geht mit ihm */
                    f->SperrGrund = wer->n == 1 ? T("Gehört zu den PS4-Trophäen dieses Spiels – geht mit, wenn du den Trophäen-Fortschritt des Spiels löschst. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                                   "Belongs to this game's PS4 trophies – goes with it when you delete the game's trophy progress. Deleted on its own, the PS5 can no longer show the trophies.")
                                               : T("Mehrere Konten haben Fortschritt für dieses PS4-Spiel – die Liste geht mit, wenn der Fortschritt aller dieser Konten für das Spiel weggeht. Allein gelöscht kann die PS5 ihre Trophäen nicht mehr anzeigen.",
                                                   "Several accounts have progress for this PS4 game – the list goes when the progress of all these accounts for the game goes. Deleted on its own, the PS5 can no longer show their trophies.");
                else f->SperrGrund = wer->n == 1 ? T("Gehört zu deinen PS4-Trophäen – geht nur zusammen mit dem Fortschritt aller PS4-Spiele und dem Trophäen-Gesamtzähler dieses Kontos. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                           "Belongs to your PS4 trophies – goes only together with the progress of all PS4 games and the trophy totals of this account. Deleted on its own, the PS5 can no longer show the trophies.")
                                       : T("Mehrere Konten haben Fortschritt für dieses PS4-Spiel – die Liste geht nur mit, wenn die PS4-Trophäen aller dieser Konten weggehen. Allein gelöscht kann die PS5 ihre Trophäen nicht mehr anzeigen.",
                                           "Several accounts have progress for this PS4 game – the list goes only when the PS4 trophies of all these accounts go. Deleted on its own, the PS5 can no longer show their trophies.");
                /* NEU 1.9 (Konsolentest 16.12.2026, Driveclub): die Liste eines noch installierten Spiels geht beim Löschen des Fortschritts NICHT
                 * mit (ps4tr_mit: Paket-Listen nur in der vollständigen Bereinigung, wenn kein Spiel bleibt) - die PS5 braucht sie für das Spiel.
                 * Der Hinweis oben ("geht mit ...") stimmte dafür nicht. */
                if (f->Paket)
                    f->SperrGrund = T("Gehört zu den PS4-Trophäen dieses Spiels und bleibt, solange das Spiel installiert ist – die PS5 braucht sie dafür. Allein gelöscht kann die PS5 die Trophäen nicht mehr anzeigen.",
                                      "Belongs to this game's PS4 trophies and stays while the game is installed – the PS5 needs it for the game. Deleted on its own, the PS5 can no longer show the trophies.");
            }
        }
    }

    k->SUCHE_SCHRITT = 6;
    /* ---- 5 Downloads, Zusatzinhalte & Reste ------------------------- */
    {
        /* NEU 1.0.6/1.1 (27.10.2026): /user/download/<ID>/download0.dat ist der dauerhafte App-Datenspeicher (/download0)
         * einer App (UFS2-Abbild, Größe aus downloadDataSize) - kein Download-Rest. Er wird NIE allein wegen seines
         * Speicherorts angeboten: nur wenn zu der Kennung keine Installation und keine Registrierung mehr zu finden ist
         * (interne SSD, M.2, USB-Erweiterung, /system_ex, Kachel-Infos, externe Kachel-Infos). Die Daten einer installierten
         * App gehen mit der App (merke_spielteile). Ist die M.2 nicht (richtig) erkannt: gesperrt.
         * Jailbreak-Einstiege (YouTube/Y2JB, Netflix): nur einzeln, die vollständige Bereinigung fragt (Anforderungen 27.10.2026).
         * Gleich wie Windows 1.0.6 (Quellcode/Suche.cs) - unabhängig vom Selbstschutz. */
        sliste dlUsb = {0};
        if (k->USB_SPEICHER) dlUsb = s_namen(k->S, USB_ERW "/user/app", true);
        /* NEU 1.6 (Rückmeldung #234, 1.3 FW 13.60: "Ordner /system_ex/app konnte nicht vollständig gelesen werden" - das ganze Nachschauen
         * brach dreimal ab): ist /system_ex/app nicht lesbar, gilt jede Kennung als "dort vielleicht noch eingehängt" - ihre Daten werden
         * dann nicht als Reste angeboten (vorsichtig), aber das Nachschauen läuft weiter. */
        sliste dlSysEx = {0}; volatile bool sysex_unklar = false;
        VERSUCHE { dlSysEx = s_namen(k->S, "/system_ex/app", true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sysex_unklar = true; } ENDE_VERSUCHE;
        sliste dlExtern = s_namen(k->S, SYS_META "/external", true);
        sliste xs = s_namen(k->S, "/user/download", false);
        for (int i = 0; i < xs.n; i++) {
            const char *x = xs.e[i];
            if (h_like(x, "NPXS*")) continue;
            if (!h_m(x, "^[A-Z]{4}\\d{5}$")) continue;   /* NEU 1.0.6: nur Ordner mit Spielnummer (wie Kachel-Reste) */
            if (sysex_unklar || h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&dlUsb, x) || h_hat(&dlSysEx, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || h_hat(&dlExtern, x)) continue;   /* App noch da - ihre Daten werden gebraucht */
            sliste l = L1(A, VERB(A, "/user/download/", x));
            /* NEU 1.0.7 (PS5-Test 02.11.2026, GTA V): ein installiertes Spiel nennt diese Kennung als dasselbe Spiel (Zusatzinhalt-
             * Kennung) - seine Daten können gebraucht werden, wie bei der App selbst: nicht als Rest anbieten (Codex-Prüfung 42 (1)) */
            if (verk_belegt(k, x)) continue;
            const char *dt = kern_jb_einstieg(x) ? VERB(A, T("App-Daten eines Jailbreak-Einstiegs: ", "App data of a jailbreak entry: "), mit_name(k, x))
                                                 : VERB(A, T("App-Daten ohne installierte App: ", "App data without installed app: "), mit_name(k, x));
            /* da_Chris86 27.10.2026 21:39: keine pauschale Sperre bei fehlender/nicht lesbarer M.2 oder USB-Erweiterung */
            MERKE(k, &l, 5, dt, 0);
        }
        /* NEU 1.0.10 (Christian 12.11.2026, Durchsicht seiner ganzen PS5 per FTP): auch außerhalb der festen Zonen legen Sony und Tools Daten je
         * App ab - immer unter der Kennung der App: der Web-Zwischenspeicher einer App (/system_data/httpcache/nobackup/<Kennung>, Sony) und die
         * Verwaltung von ps4mount (/system_data/ps4mount/{app,patch,stage}/<Kennung>: Verknüpfung auf die PKG, Ladezustand, Kachelbilder). Ein
         * Eintrag je Kennung. Ist die App da, steht er unter ihrer Kachel (kachel_bloecke, besitzer_teil = Kennung) und geht mit ihr; sonst ist
         * er ein Rest (bei Christian: 7 Zwischenspeicher gelöschter Apps, ps4mount-Rest von CUSA02356). Nie NPXS. */
        {
            /* NEU 1.9 (Testkonsole .102 19.12.2026 nach "Alles bereinigen": /system_data/krakenmount/app/<Kennung> blieb liegen): Kraken Mount
             * führt seine PS4-Spiele dort wie ps4mount (app.json, app.pkg-Verweis, app.pbm, app.xml) */
            static const char *const ORTE[] = { "/system_data/httpcache/nobackup", "/system_data/ps4mount/app", "/system_data/ps4mount/patch", "/system_data/ps4mount/stage",
                                                "/system_data/ps4mount/addcont", "/system_data/krakenmount/app" };
            mtab je = mt_neu(true); sliste ids = {0};
            for (int o = 0; o < 6; o++) {
                sliste ys = s_namen(k->S, ORTE[o], false);
                for (int j = 0; j < ys.n; j++) {
                    const char *x = ys.e[j];
                    if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
                    if (!mt_hat(&je, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, x, n); sl_add(A, &ids, x); }
                    sl_add(A, (sliste *)mt_hole(&je, x), VERB(A, ORTE[o], "/", x));
                }
            }
            /* NEU 1.3 (PS5-Test Christian 21.11.2026 15:59, DRIVECLUB über den PS4Mount des Cooling Centers gelöscht: /user/data/ps4mount/CUSA00003.src
             * blieb liegen; "es soll alles weg, was mit irgendeinem Spiel oder App zu tun hat"): ps4mount führt je Spiel auch Dateien in seinem
             * Datenordner (Quellcode gasb07/ps4mount src/main.c, STATE_DIR): <Kennung>.src/.dlcoff/.upd und je Zusatzinhalt
             * <Inhalts-ID>.accopy/.acpg/.acpend/.removed; dazu /system_data/ps4mount/addcont/<Kennung> (HOLD_DIR). Sie gehören zu den ps4mount-Daten
             * dieser Kennung und gehen mit dem Spiel; ohne Spiel sind sie ein Rest. Nur echte Dateien mit genau diesem Namensaufbau. */
            {
                dliste *volatile pd = NULL;
                VERSUCHE { pd = s_liste(k->S, "/user/data/ps4mount", false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); pd = NULL; } ENDE_VERSUCHE;
                for (int j = 0; pd && j < pd->n; j++) {
                    if (pd->e[j].ist_ordner || pd->e[j].ist_link) continue;
                    htreffer m = h_mt(A, pd->e[j].name, "(?-i)^(?:([A-Z]{4}\\d{5})\\.(?:src|dlcoff|upd)|[A-Z]{2}\\d{4}-([A-Z]{4}\\d{5})_\\d{2}-[A-Z0-9]{16}\\.(?:accopy|acpg|acpend|removed))$");
                    if (!m.ok) continue;
                    const char *x = m.gr[1] && m.gr[1][0] ? m.gr[1] : m.gr[2];
                    if (!x || !x[0] || h_like(x, "NPXS*")) continue;
                    if (!mt_hat(&je, x)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, x, n); sl_add(A, &ids, x); }
                    sl_add(A, (sliste *)mt_hole(&je, x), VERB(A, "/user/data/ps4mount/", pd->e[j].name));
                }
            }
            for (int j = 0; j < ids.n; j++) {
                const char *x = ids.e[j];
                sliste *l = mt_hole(&je, x), web = {0}, pm = {0}, km = {0};
                /* da_Chris86 12.11.2026 06:48 (Liste auf der PS5): Zwischenspeicher und ps4mount-Daten getrennt - der Zwischenspeicher kommt von
                 * selbst wieder ("nichts geht verloren", kern_art.c), die ps4mount-Daten einer installierten App nicht */
                for (int q = 0; q < l->n; q++) sl_add(A, strstr(l->e[q], "/httpcache/") ? &web : strstr(l->e[q], "/krakenmount/") ? &km : &pm, l->e[q]);
                bool da = sysex_unklar || h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&dlUsb, x) || h_hat(&dlSysEx, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x)
                       || h_hat(&dlExtern, x) || verk_belegt(k, x)
                       || !strcmp(x, "PSCL00002");   /* NEU 1.9 (19.12.2026): die Oberfläche von PS5 Cleanup selbst - läuft gerade, ist also da */
                const char *wo = da ? ": " : T(" einer nicht mehr installierten App: ", " of an app that is no longer installed: ");
                if (web.n) { int vn = k->bau.n; MERKE(k, &web, 5, VERB(A, T("Web-Zwischenspeicher", "web cache"), wo, mit_name(k, x)), 0); if (da && k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1; }
                /* NEU 1.3 (da_Chris86 22.11.2026 09:49/09:51: "das vom PS4 Mount ist doch eindeutig - das kann ruhig da rein, wo es zugeordnet war"):
                 * ps4mount-Daten einer nicht mehr installierten App stehen unter Apps bei "ps4mount" (wie die Reste anderer Programme), nicht
                 * unter Sonstiges; die einer installierten App gehen weiter mit ihrem Spiel (MitApp) */
                if (pm.n && da) { int vn = k->bau.n; MERKE(k, &pm, 5, VERB(A, T("ps4mount-Daten", "ps4mount data"), wo, mit_name(k, x)), 0); if (k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 2; }
                else if (pm.n) MERKE(k, &pm, 6, VERB(A, T("ps4mount – Daten einer nicht mehr installierten App: ", "ps4mount – data of an app that is no longer installed: "), mit_name(k, x)), 0);
                if (km.n && da) { int vn = k->bau.n; MERKE(k, &km, 5, VERB(A, T("Kraken-Mount-Daten", "Kraken Mount data"), wo, mit_name(k, x)), 0); if (k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 2; }
                else if (km.n) MERKE(k, &km, 6, VERB(A, T("Kraken Mount – Daten einer nicht mehr installierten App: ", "Kraken Mount – data of an app that is no longer installed: "), mit_name(k, x)), 0);
            }
        }
        /* NEU 1.0.10 (PS5-Test Christian 13.11.2026 22:16, "/system_data - da sind noch Reste"): ist ps4mount nicht mehr da (keine Kachel
         * PMNT00001, kein /user/data/ps4mount), bleibt sein leeres Gerüst /system_data/ps4mount/{app,patch,stage} zurück. Nur wenn dort
         * nichts anderes liegt und alle drei leer sind: ein Eintrag, gelöscht nur leer (nur RMD), erst die Unterordner, dann der Ordner. */
        /* Codex-Prüfung 214: "nicht mehr da" wie bei den ps4mount-Daten je App - auch keine Kachel bei Sony, keine Infos, kein Download */
        static const char PM[] = "PMNT00001";
        if (!sysex_unklar && !h_hat(&apps, PM) && !h_hat(&m2Apps, PM) && !h_hat(&dlUsb, PM) && !h_hat(&dlSysEx, PM) && !h_hat(&appmeta, PM)
            && !h_hat(&sysmeta, PM) && !h_hat(&dlExtern, PM) && !verk_belegt(k, PM) && !s_existiert(k->S, "/user/data/ps4mount")) {
            dliste *g = s_liste(k->S, "/system_data/ps4mount", false);
            sliste l = {0}; bool nur = g != NULL;
            for (int i = 0; nur && i < g->n; i++) {
                const char *p = VERB(A, "/system_data/ps4mount/", g->e[i].name);
                if (!g->e[i].ist_ordner || g->e[i].ist_link || !h_m(g->e[i].name, "^(app|patch|stage|addcont)$")) { nur = false; break; }
                dliste *in = s_liste(k->S, p, false);
                if (!in || in->n > 0) { nur = false; break; }
                sl_add(A, &l, p);
            }
            if (nur) {
                sl_add(A, &l, "/system_data/ps4mount");
                /* GEÄNDERT 1.3 (da_Chris86 22.11.2026 09:49/09:51): eindeutig von ps4mount - unter Apps bei "ps4mount", nicht unter Sonstiges */
                MERKE(k, &l, 6, VERB(A, T("ps4mount – leere Ordner (", "ps4mount – empty folders ("), zahl(A, l.n), ")"), 0);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
            }
        }
        /* NEU 1.0.10 (Christian 11.11.2026, TabShifter): Sicherungen von Sonys App-Datenbank, die ein Tool neben das Original legt
         * (/system_data/priv/mms/app.db.tabshifter.bak) - Sony liest sie nie, sie gehören dem Tool im Namen (besitzer_teil = Name) und stehen
         * unter seiner Kachel; ist es nicht (mehr) da, sind sie ein Rest. Nur genau "app.db.<Name>.bak"/"appinfo.db.<Name>.bak" - Sonys eigene
         * Dateien (app.db, app.bckdb, addcont_backup.db ...) und ein namenloses "app.db.bak" (Herkunft unklar) nie. */
        {
            sliste ys = s_namen(k->S, "/system_data/priv/mms", false);
            mtab je = mt_neu(true); sliste namen = {0};
            for (int j = 0; j < ys.n; j++) {
                htreffer m = h_mt(A, ys.e[j], "^(?:app|appinfo)\\.db\\.([A-Za-z0-9_-]+)\\.bak$");
                if (!m.ok || h_gleich(m.gr[1], "bak")) continue;
                const char *nk = m.gr[1];   /* mt_neu(true): Groß/klein egal */
                if (!mt_hat(&je, nk)) { sliste *n = a_hole(A, sizeof *n); mt_setze(A, &je, nk, n); sl_add(A, &namen, m.gr[1]); }
                sl_add(A, (sliste *)mt_hole(&je, nk), VERB(A, "/system_data/priv/mms/", ys.e[j]));
            }
            for (int j = 0; j < namen.n; j++)
                MERKE(k, (sliste *)mt_hole(&je, namen.e[j]), 5, VERB(A, T("Sicherung von Sonys App-Datenbank, angelegt von ", "Backup of Sony's app database, made by "), namen.e[j]), 0);
        }
    }
    for (int i = 0; i < patches.n; i++) { const char *x = patches.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/patch/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/patch/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Update ohne Spiel: ", "Update without game: "), mit_name(k, x)), 0); } }
    for (int i = 0; i < addconts.n; i++) { const char *x = addconts.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/addcont/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt: ", "Add-on: "), mit_name(k, x)), 0); } }
    {
        sliste xs = s_namen(k->S, "/user/appmeta/external/addcont", false);
        for (int i = 0; i < xs.n; i++) if (!mt_hat(&benutzt, VERB(A, "/user/appmeta/external/addcont/", xs.e[i])) && !h_like(xs.e[i], "NPXS*") && h_m(xs.e[i], "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, "/user/appmeta/external/addcont/", xs.e[i]));   /* benutzt: NEU 1.5 (Muxi) */ if (!verk_belegt(k, xs.e[i])) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt-Infos: ", "Add-on info: "), mit_name(k, xs.e[i])), 0); }
        xs = s_namen(k->S, "/user", false);
        for (int i = 0; i < xs.n; i++) if (h_like(xs.e[i], "_zu_loeschen_*")) { sliste l = L1(A, VERB(A, "/user/", xs.e[i])); MERKE(k, &l, 5, VERB(A, T("Rest einer früheren Aufräumaktion: ", "Leftover from an earlier cleanup: "), "/user/", xs.e[i]), 0); }
    }
    k->SUCHE_SCHRITT = 7; k->SUCHE_ORT = ORT_M2;
    /* ---- M.2 und USB-Speicher (bis 1.0.5: eigener Bereich 7 "Inhalt der M.2-SSD") ------------------------------
     * NEU 1.0.6 (da_Chris86 28.10.2026): Spiele -> Bereich 1, Updates/Zusatzinhalte ohne Spiel und übrige Dateien -> Bereich 5,
     * ELF-Dateien -> Bereich 6, jeweils mit Ort vorne. Der USB-Speicher (erweiterter Speicher) wird genauso behandelt wie die M.2. */
    {
        dliste *usbListe = NULL;
        if (k->USB_SPEICHER) usbListe = s_liste(k->S, USB_ERW, true);
        const char *wurzel[2] = { M2, USB_ERW };
        bool da[2] = { k->m2Da, k->USB_SPEICHER && usbListe != NULL };
        dliste *liste[2] = { m2Liste, usbListe };
        sliste *eApps[2] = { &m2Apps, &usbApps }, *ePatches[2] = { &m2Patches, &usbPatches }, *eAddconts[2] = { &m2Addconts, &usbAddconts };
        for (int w = 0; w < 2; w++) {
            if (!da[w]) continue;
            const char *b = wurzel[w], *bu = VERB(A, b, "/user");
            for (int i = 0; i < liste[w]->n; i++)
                if (h_like(liste[w]->e[i].name, "_zu_loeschen_*")) { sliste l = L1(A, VERB(A, b, "/", liste[w]->e[i].name)); MERKE(k, &l, 5, VERB(A, T("Rest einer früheren Aufräumaktion: ", "Leftover from an earlier cleanup: "), b, "/", liste[w]->e[i].name), 0); }
            for (int i = 0; i < eApps[w]->n; i++) {
                const char *x = eApps[w]->e[i];
                if (h_like(x, "NPXS*") || !h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
                const char *t = app_titel(k, x);
                if (t[0] == 0) { t = kern_titel_liste(A, x); if (!t[0]) t = T("unbekannter Name", "unknown name"); }   /* NEU 1.8: Namensliste */
                sliste p = L1(A, VERB(A, bu, "/app/", x));
                /* eine weitere SICHTBARE Kopie (intern, M.2, USB) braucht dieselbe Kachel - dann bleiben die Kachel-Infos */
                bool zwilling = h_hat(&apps, x) || h_hat(eApps[1 - w], x);
                if (!zwilling) {
                    if (h_hat(&appmeta, x)) { sl_add(A, &p, VERB(A, "/user/appmeta/", x)); mt_setze(A, &benutzt, VERB(A, "/user/appmeta/", x), (void *)1); }
                    p = mit_kachel(k, &p, x, &sysmeta);
                }
                merke_spielteile(k, &p, 1, t, x, bu, h_hat(ePatches[w], x), h_hat(eAddconts[w], x), &dlcInfos, &benutzt, zwilling);
            }
            for (int i = 0; i < ePatches[w]->n; i++) { const char *x = ePatches[w]->e[i]; if (!mt_hat(&benutzt, VERB(A, bu, "/patch/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, bu, "/patch/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Update ohne Spiel: ", "Update without game: "), mit_name(k, x)), 0); } }
            for (int i = 0; i < eAddconts[w]->n; i++) { const char *x = eAddconts[w]->e[i]; if (!mt_hat(&benutzt, VERB(A, bu, "/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) { sliste l = L1(A, VERB(A, bu, "/addcont/", x)); if (!verk_belegt(k, x)) MERKE(k, &l, 5, VERB(A, T("Zusatzinhalte ohne Spiel: ", "Add-ons without game: "), mit_name(k, x)), 0); } }
            for (int i = 0; i < liste[w]->n; i++) {
                const char *x = liste[w]->e[i].name;
                if (h_gleich(x, "lost+found") || h_gleich(x, "system_data") || h_gleich(x, "user") || h_like(x, "_zu_loeschen_*")) continue;
                /* NEU 1.9 (.102 20.12.2026, SanDisk als erweiterter Speicher formatiert): media_event_listener/stamps legt die PS5 selbst
                 * neben user und system_data an - Sonys Datei, wie diese nie angeboten */
                if (h_gleich(x, "media_event_listener")) continue;
                merke_ext_ordner(k, b, &liste[w]->e[i]);
            }
        }
    }
    k->SUCHE_SCHRITT = 8; k->SUCHE_ORT = ORT_USB_LAUFWERK;
    /* ---- normale USB-Sticks (NEU 1.0.6, da_Chris86 28.10.2026): anzeigen, nur einzeln löschbar ---------------------
     * Nur die oberste Ebene (Ordner als Ganzes); Ordner mit ShadowMount-Spielen oder PS5 Cleanup werden aufgeklappt.
     * Nie in der vollständigen Bereinigung und nie über "ganzen Bereich wählen". */
    k->STICK_DA = false;
    for (int u = 0; u < 8; u++) {
        const char *b = a_fmt(A, "/mnt/usb%d", u);
        dliste *l = NULL;
        VERSUCHE { l = s_liste(k->S, b, false); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
        if (!l) continue;
        /* 1.4 (da_Chris86 25.11.2026: Rückmeldung "USB-Laufwerk ja" ohne Stick): die PS5 hat /mnt/usb0 bis usb7 immer - leer, auch ohne
         * Stick. Ein Stick zählt nur, wenn darin etwas liegt (auch nur ein Verwaltungsordner von Windows/macOS) */
        if (l->n > 0) k->STICK_DA = true;
        /* Verwaltungsordner von Windows/macOS auf dem Stick nicht anbieten (FOUND.000 schon - usb_kopie_markieren) */
        int nn = 0; datei *ee = a_hole(A, sizeof(datei) * (size_t)(l->n > 0 ? l->n : 1));
        for (int i = 0; i < l->n; i++) if (!h_m(l->e[i].name, "(?i)^(System Volume Information|\\$RECYCLE\\.BIN|\\.Trashes|\\.Spotlight-V100|\\.fseventsd)$")) ee[nn++] = l->e[i];
        /* NEU 1.0.6 (Codex-Prüfung 27): ein Lesefehler auf dem Stick bricht nicht die ganze Suche ab - dieser Stick
         * wird dann gar nicht angezeigt (nichts davon angeboten), die übrige Suche läuft weiter. */
        k->MERKE_STICK = true;
        int vorher = k->bau.n;
        volatile bool kaputt = false;
        VERSUCHE { for (int i = 0; i < nn; i++) { int vor = k->bau.n; merke_ordner(k, b, &ee[i], 1, ext_kat(ee[i].name), ""); usb_kopie_markieren(k, b, &ee[i], vor); } }
        FANGE { k->MERKE_STICK = false; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); kaputt = true; } ENDE_VERSUCHE;
        k->MERKE_STICK = false;
        if (kaputt) k->bau.n = vorher;
    }
    for (int i = 0; i < appmeta.n; i++) {
        const char *x = appmeta.e[i];
        if (h_gleich(x, "external") || h_gleich(x, "addcont") || h_like(x, "NPXS*")) continue;
        /* NEU 1.0.6 (Protokoll eines Nutzers 28.10.2026, FW 13.60): nur Ordner mit Spielnummer (z. B. CUSA06014) - Sony-Ordner
         * wie "push_resource" sind kein Spiel (1.0.5 bot sie an, der Sicherheitsstopp verhinderte das Löschen) */
        if (!h_m(x, "^[A-Z]{4}\\d{5}$")) continue;
        if (h_hat(&apps, x) || mt_hat(&benutzt, VERB(A, "/user/appmeta/", x)) || h_hat(&usbApps, x)) continue;
        const char *t = app_titel(k, x);
        const char *roh = k->APP_ROH;
        if (t[0] == 0) t = T("entferntes Spiel", "removed game");
        sliste l = L1(A, VERB(A, "/user/appmeta/", x));
        sliste mk = mit_kachel(k, &l, x, &sysmeta);
        /* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86: "bei Spectrum Library wird gar nichts zum Löschen angeboten"): eine Kachel ohne
         * App-Ordner, deren Beschreibung auf ein Programm auf der Konsole verlinkt (deeplinkUri http://127.0.0.1 bzw. localhost - wie
         * die Tool-Kacheln oben), ist kein Rest, sondern die Kachel eines Tools: Sony führt sie in app.db (da_Chris86s PS5: SLIB00001
         * "Spectrum Library", /user/appmeta/SLIB00001), das Programm (ELF) legt sie bei jedem Start wieder an. Sie steht darum als
         * "Spectrum Library – Kachel" unter Apps, Einstellungen und ELF darunter. Gelöscht wird wie bisher (über Sony austragen). */
        if (h_m(roh, "\"deeplinkUri\"\\s*:\\s*\"https?://(127\\.0\\.0\\.1|localhost)"))
            MERKE(k, &mk, 6, VERB(A, T("Tool-Kachel: ", "Tool tile: "), t, " (", x, ")"), .kachel = true);
        else
        MERKE(k, &mk, 5, VERB(A, T("Reste: ", "Leftovers: "), t, " (", x, ")"), 0);
        /* NEU 1.0.6 (PS5-Test da_Chris86 29.10.2026 19:07, Spectrum Library SLIB00001): Kachel-Bilder ohne App-Ordner gehören
         * fast immer zu einer Kachel, die noch im Menü steht (z. B. Homebrew, das sein Programm woanders ablegt). Sony kann sie
         * ohne App-Ordner nicht austragen - darum wie "Leere Kachel": TEILWEISE melden und am Ende "Datenbank neu aufbauen" mit Namen */
        kachel_merken(k, x, NULL);
    }
    {
        sliste shareIds = {0};
        sliste xs = s_namen(k->S, "/user/system/share", false);
        for (int i = 0; i < xs.n; i++) {
            const char *x = xs.e[i];
            if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
            sl_add(A, &shareIds, x);
        }
        if (shareIds.n > 0) {
            sliste l = {0}; for (int i = 0; i < shareIds.n; i++) sl_add(A, &l, VERB(A, "/user/system/share/", shareIds.e[i]));
            MERKE(k, &l, 5, VERB(A, T("Share-Einstellungen alter Spiele (", "Share settings of old games ("), zahl(A, shareIds.n), ")"), 0);
        }
    }
    {
        sliste cache = {0};
        const char *us[2] = { "conceptmeta", "appmeta" };
        for (int u = 0; u < 2; u++) { sliste xs = s_namen(k->S, VERB(A, "/user/catalog_downloader/", us[u]), false); for (int i = 0; i < xs.n; i++) sl_add(A, &cache, VERB(A, "/user/catalog_downloader/", us[u], "/", xs.e[i])); }
        if (cache.n > 0) {
            MERKE(k, &cache, 5, VERB(A, T("Store-Bildercache (", "Store image cache ("), zahl(A, cache.n), ")"), 0,   /* 1.9 (20.12.2026): "lädt die PS5 neu" gestrichen - stimmt ohne PSN nicht (Achtung) */
                  .achtung = T("Darin können auch Kachelbilder installierter Spiele liegen. Ohne PSN lädt die PS5 sie womöglich nicht neu, die Kachel bliebe dann ohne Bild.",
                               "This may also contain tile images of installed games. Without PSN the PS5 may not download them again – the tile would then have no image."));
            /* NEU 1.9 (da_Chris86 20.12.2026 10:51): fürs Protokoll - zu welchen installierten Spielen gehören die Bilder? Sony legt sie unter
             * conceptmeta/<Nummer> ab, dieselbe Nummer steht als conceptId in der param.json des Spiels. Nur lesen, nur wenn es den Cache gibt. */
            sliste cm = s_namen(k->S, "/user/catalog_downloader/conceptmeta", false), apps = s_namen(k->S, "/user/app", false);
            const char *treffer = ""; int tn = 0;
            for (int i = 0; i < apps.n && cm.n > 0; i++) {
                if (!h_m(apps.e[i], "^[A-Z]{4}\\d{5}$")) continue;
                htreffer m = h_mt(A, s_text(k->S, VERB(A, "/user/app/", apps.e[i], "/sce_sys/param.json")), "\"conceptId\"\\s*:\\s*\"?(\\d+)");
                if (!m.ok) continue;
                for (int j = 0; j < cm.n; j++) if (!strcmp(cm.e[j], m.gr[1])) { if (tn < 30) treffer = VERB(A, treffer, tn ? ", " : "", apps.e[i]); tn++; break; }
            }
            kern_melde(k, VERB(A, a_fmt(A, TP("Store-Bildercache: %d Ordner, davon passen %d zu installierten Spielen", "Store image cache: %d folders, %d of them match installed games"), cm.n, tn),
                                  tn ? ": " : "", treffer, tn > 30 ? " …" : ""));
        }
    }
    {
        sliste tmp = {0};
        const char *os[5] = { "/user/bgft/trash", "/user/savedata/temp", "/user/temp/gls/screenshot", "/user/temp/video_recording", "/user/temp/common_temp/telemetry" };
        for (int o = 0; o < 5; o++) { sliste xs = s_namen(k->S, os[o], false); for (int i = 0; i < xs.n; i++) sl_add(A, &tmp, VERB(A, os[o], "/", xs.e[i])); }
        if (tmp.n > 0) MERKE(k, &tmp, 5, VERB(A, T("Temporäre Dateien (", "Temporary files ("), zahl(A, tmp.n), ")"), 0);
    }
    {
        sliste fehler = {0};
        sliste xs = s_namen(k->S, "/system_data/priv/error/history", false);
        for (int i = 0; i < xs.n; i++) if (h_like(xs.e[i], "*.json")) sl_add(A, &fehler, VERB(A, "/system_data/priv/error/history/", xs.e[i]));
        if (fehler.n > 0) MERKE(k, &fehler, 5, VERB(A, T("Fehlerberichte (", "Error reports ("), zahl(A, fehler.n), ")"), 0);
    }
    {
        sliste ext = {0};
        sliste xs = s_namen(k->S, SYS_META "/external", false);
        /* 1.9 (.102 21.12.2026, DRIVECLUB): die Kachelbilder eines Spiels auf dem erweiterten Speicher liegen in /user/appmeta/external/<id>
         * (icon0, pic0 …) - bisher nirgends angezeigt, darum blieben sie auch bei "Alles bereinigen". Nur wenn das Laufwerk da ist - sonst
         * lässt sich nicht sagen, ob das Spiel noch darauf liegt */
        sliste ux = k->USB_SPEICHER ? s_namen(k->S, "/user/appmeta/external", false) : (sliste){0};
        for (int i = 0; i < ux.n; i++) if (h_m(ux.e[i], "^[A-Z]{4}\\d{5}$") && !h_hat(&xs, ux.e[i])) sl_add(A, &xs, ux.e[i]);
        for (int i = 0; i < xs.n; i++) {
            if (!h_m(xs.e[i], "^[A-Z]{4}\\d{5}$") || h_like(xs.e[i], "NPXS*")) continue;
            /* NEU 1.9 (.102 20.12.2026, DRIVECLUB auf den erweiterten Speicher verschoben; da_Chris86 21:23-22:35): liegt das Spiel noch auf
             * dem erweiterten Speicher, gehören Sonys Angaben dazu (param.sfo, npbind.dat, nptitle.dat) in seinen Block - "Selbst auswählen":
             * nur mit dem Spiel; "Alles bereinigen": intern geht alles weg, auch diese (AussenSpiel, kern_auswahl.c) */
            const char *sx = VERB(A, SYS_META "/external/", xs.e[i]), *ue = VERB(A, "/user/appmeta/external/", xs.e[i]);
            bool hat_sx = s_existiert(k->S, sx), hat_ue = h_hat(&ux, xs.e[i]);
            if (h_hat(&usbApps, xs.e[i])) {
                sliste l1 = {0}; if (hat_sx) sl_add(A, &l1, sx); if (hat_ue) sl_add(A, &l1, ue);
                int vn = k->bau.n;
                MERKE(k, &l1, 5, VERB(A, T("Kachel-Infos der PS5", "PS5 tile info"), ": ", mit_name(k, xs.e[i])), 0);
                if (k->bau.n == vn + 1) { ((eintrag *)k->bau.e[vn])->MitApp = 2; ((eintrag *)k->bau.e[vn])->AussenSpiel = true; }
                continue;
            }
            if (hat_sx) sl_add(A, &ext, sx);
            if (hat_ue) sl_add(A, &ext, ue);   /* Spiel nicht mehr auf dem angeschlossenen Laufwerk: Bilder als Rest */
        }
        if (ext.n > 0) MERKE(k, &ext, 5, VERB(A, T("Infos zu Spielen auf USB-Platten (", "Info on games on USB drives ("), zahl(A, ext.n), ")"), 0,   /* 1.9 (20.12.2026): "legt die PS5 neu an" gestrichen - stimmt ohne PSN nicht (Achtung) */
                             .achtung = T("Darin können auch Kachelbilder von Spielen auf deiner USB-Platte liegen. Ohne PSN legt die PS5 sie womöglich nicht neu an, die Kachel bliebe dann ohne Bild.",
                                          "This may also contain tile images of games on your USB drive. Without PSN the PS5 may not create them again – the tile would then have no image."));
    }
    for (int i = 0; i < sysmeta.n; i++) {
        const char *x = sysmeta.e[i];
        if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
        if (h_hat(&apps, x) || h_hat(&appmeta, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
        const char *t = app_titel(k, x);
        if (t[0] == 0) { t = kern_titel_liste(A, x); if (!t[0]) t = T("unbekannter Name", "unknown name"); }   /* NEU 1.8: Namensliste */
        sliste l = L1(A, VERB(A, SYS_META "/", x));
        MERKE(k, &l, 5, VERB(A, T("Leere Kachel (Schloss): ", "Empty tile (lock icon): "), t, " (", x, ")"), .kachel = true);
        kachel_merken(k, x, NULL);   /* Codex-Prüfung 32: Kachel ohne App-Ordner - bleibt im Menü, wird als TEILWEISE gemeldet */
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, TabShifter TBSH00001: Kachel im Menü, PS5 Cleanup bot nichts an): Kachel ohne jede Datei -
     * Sony führt den Titel, app.db sagt "installiert, interne SSD", aber es gibt weder App-Ordner noch Kachel-Bilder noch Kachel-Infos (die
     * Schleifen davor finden nur Kacheln, von denen ein Ordner übrig ist). Homebrew, das sich ohne Sonys Installation direkt in Sonys Liste
     * eingetragen hat, bleibt so zurück, wenn seine Dateien weg sind. Angeboten wird sie nur mit Belegen (kachel_ohne_dateien) - dass sie
     * nicht startet oder kein Bild hat, reicht allein nicht. Entfernt wird zuerst über Sonys Deinstallation; lehnt Sony ab, gezielt aus Sonys
     * Datenbank (kern_loeschen.c kachel_db_weg - nur ohne Sony-Paket, nur ihre Zeilen, alles oder nichts). Nie ein Neuaufbau. */
    for (int i = 0; i < k->APPDB_KACHEL.n; i++) {
        const char *x = k->APPDB_KACHEL.e[i].k;
        if (!h_m(x, "^[A-Z]{4}\\d{5}$") || h_like(x, "NPXS*")) continue;
        if (h_hat(&apps, x) || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;
        if (!kachel_ohne_dateien(k, x)) continue;
        const char *w = mt_hole(&k->APPDB, x), *n = w ? strstr(w, ";n=") : NULL;
        const char *t = n && net_laenge(n + 3) >= 1 && net_laenge(n + 3) <= 100 && !h_steuerzeichen(n + 3) ? n + 3 : app_titel(k, x);
        if (!t || !t[0]) { t = kern_titel_liste(A, x); if (!t[0]) t = T("unbekannter Name", "unknown name"); }   /* NEU 1.8: Namensliste */
        /* 23:43: unter Apps (6) wie jede Kachel eines Programms, nicht unter Sonstiges - dort ist sie Kopf ihres Blocks (ist_block_kopf) */
        eintrag *f = merke_ohne_datei(k, 6, VERB(A, T("Kachel ohne Dateien: ", "Tile without files: "), t, " (", x, ")",
                                                 T(" – nur noch Sonys Eintrag, keine Dateien", " – only Sony's entry is left, no files")));
        f->Kachel = true; f->KachelId = x; f->KachelOrdner = NULL;
    }
    for (int i = 0; i < dlcInfos.n; i++) { const char *x = dlcInfos.e[i]; if (!mt_hat(&benutzt, VERB(A, "/user/appmeta/addcont/", x)) && !h_like(x, "NPXS*") && h_m(x, "^[A-Z]{4}\\d{5}$")) {   /* NPXS: Sony (Anforderungen 27.10.2026) */ sliste l = L1(A, VERB(A, "/user/appmeta/addcont/", x)); if (!verk_belegt(k, x)) { int vn = k->bau.n; MERKE(k, &l, 5, VERB(A, T("Zusatzinhalt-Infos: ", "Add-on info: "), mit_name(k, x)), 0);
        /* NEU 1.5 (#587, da_Chris86 02.12.2026: "Warum lag es dann unter Sonstiges, wenn es doch eindeutig zu einem Spiel dazugehört?"): die
         * Zusatzinhalt-Infos eines installierten Spiels stehen in SEINEM Block (wie sein Web-Zwischenspeicher) - einzeln wählbar, gehen mit dem Spiel mit */
        if ((h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) && k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1; } } }

    k->SUCHE_SCHRITT = 9; k->SUCHE_ORT = ORT_INTERN;
    /* ---- 6 Jailbreak-Tools & Homebrew-Daten ------------------------- */
    {
        dliste *dl = s_liste(k->S, "/user/data", true);
        merke_ordner(k, "/user/data", dl ? dl->e : NULL, dl ? dl->n : 0, 6, "");
    }
    /* NEU 1.7 (da_Chris86 08.12.2026, Weg B "nutzerfreundlich"): nach einer Auswahl bleiben die älteren Protokolle auf der Konsole liegen
     * (man soll auf sie zurückgreifen können) - darum stehen sie einzeln in der Liste, wie die auf dem USB-Laufwerk, und gehen nur, wenn man
     * sie wählt. Das laufende Protokoll steht nie da (kern_altes_protokoll), "Alles bereinigen" nimmt sie wie bisher mit. */
    {
        sliste ap = kern_alte_protokolle_pfade(k);
        for (int i = 0; i < ap.n; i++) { sliste l = L1(A, ap.e[i]); MERKE(k, &l, 6, h_r(A, ap.e[i], "^(/user/data|/mnt/ext1)/", ""), .protokoll = true); }
    }
    ps4mount_ausgliedern(k); /* NEU 1.3 (Codex-Prüfung 525 (1)): Dateien je Spiel gehören dem Spiel, nicht dem Ordner */
    ablage_ausgliedern(k);   /* NEU 1.0.10 (Christian 12.11.2026): selbst Hochgeladenes beim Payload Manager gehört dem Programm */
    repo_ausgliedern(k);     /* NEU 1.0.10 (da_Chris86 13.11.2026): Heruntergeladenes eines Payload-Verwalters beim selben Programm */
    {
        sliste fakeLiz = {0};
        /* NEU 1.0.6 (Codex-Prüfung 31): nur Dateien, keine Ordner */
        dliste *ll = s_liste(k->S, "/user/license", true);
        for (int i = 0; ll && i < ll->n; i++) if (!ll->e[i].ist_ordner && h_m(ll->e[i].name, "^fake.+\\.(rif|idx)$")) sl_add(A, &fakeLiz, ll->e[i].name);
        sliste gruppen = {0};
        for (int i = 0; i < fakeLiz.n; i++) { const char *g = h_r(A, fakeLiz.e[i], "\\.(rif|idx)$", ""); if (!h_hat(&gruppen, g)) sl_add(A, &gruppen, g); }
        for (int gi = 0; gi < gruppen.n; gi++) {
            const char *g = gruppen.e[gi];
            sliste pf = {0};
            for (int i = 0; i < fakeLiz.n; i++) if (h_gleich(fakeLiz.e[i], VERB(A, g, ".rif")) || h_gleich(fakeLiz.e[i], VERB(A, g, ".idx"))) sl_add(A, &pf, VERB(A, "/user/license/", fakeLiz.e[i]));
            htreffer tm = h_mt(A, g, "([A-Z]{4}\\d{5})");
            bool weiter = false;
            if (tm.ok) {
                const char *tid = tm.gr[1];
                pliste spiele = {0};
                for (int i = 0; i < k->bau.n; i++) { eintrag *f = k->bau.e[i]; if (ist_teil(f, "Spiel") && h_like(f->Gruppe, VERB(A, "*|", tid))) pl_add(A, &spiele, f); }
                /* NEU 1.1 (Codex-Prüfung 26.10.2026): Die Lizenz geht nur mit, wenn es keine weitere Kopie des Spiels gibt
                 * (intern, M.2, USB-Erweiterung) - und bei nicht erkannter M.2 nicht mit einem internen Spiel. */
                bool extern_kopie = false;
                if (spiele.n == 1) {   /* 27.10.2026: auch ohne Selbstschutz, gleich wie Windows 1.0.6 */
                    int kopien = (h_hat(&apps, tid) ? 1 : 0) + (h_hat(&m2Apps, tid) ? 1 : 0) + (h_hat(&usbApps, tid) ? 1 : 0);
                    extern_kopie = kopien > 1;   /* nur eine SICHTBARE Kopie (da_Chris86 27.10.2026 21:39) */
                }
                if (spiele.n == 1 && extern_kopie) weiter = true;   /* Lizenz bleibt - eine andere Kopie braucht sie evtl. */
                else if (spiele.n == 1) {
                    eintrag *f = spiele.e[0];
                    sliste neu = sl_kopie(A, &f->Pfade); sl_add_alle(A, &neu, &pf);
                    f->Pfade = neu; f->PfadeBasis = sl_kopie(A, &f->Pfade);
                    weiter = true;
                }
                else if (spiele.n == 0 && h_hat(&apps, tid) && !h_hat(&m2Apps, tid) && !h_hat(&usbApps, tid)) {
                    /* NEU 1.9 (Konsolentest .102 21.12.2026, "Alles bereinigen": die Fake-Lizenz von GTA IV PPSA94004 blieb liegen): Spiel ohne
                     * Teil "Spiel" (ShadowMount/PKG) - die Lizenz geht mit seiner Spieldatei, wenn diese auf der internen SSD liegt; sonst bleibt
                     * sie wie bisher (Spiel bleibt auf USB-Laufwerk/M.2/erweitertem Speicher) */
                    /* Prüfung 719 P2-2: die Zeile "Spieldatei" gibt es hier noch nicht (sm_spieldatei_zeilen) - gesucht wird die ShadowMount-Kachel
                     * dieser Kennung mit ihrer Spieldatei (Quelle); die Lizenz geht mit, wenn die Spieldatei mitgeht (quelle_davor, kern_auswahl.c) */
                    eintrag *sd = NULL; int nsd = 0;
                    for (int i = 0; i < k->bau.n; i++) { eintrag *f = k->bau.e[i];
                        if (f->Quelle && f->Quelle[0] == '/' && !f->SmDatei && f->KachelId && txt_gleich_ci(f->KachelId, tid)) { sd = f; nsd++; } }
                    if (nsd == 1 && kern_pfad_ort(sd->Quelle) == ORT_INTERN) sl_add_alle(A, &sd->QuelleMit, &pf);
                    weiter = true;
                }
                else if (spiele.n > 1 || h_hat(&apps, tid) || h_hat(&m2Apps, tid) || h_hat(&usbApps, tid)) weiter = true;
            }
            /* NEU 1.0.7 (Codex-Prüfung 42 (1)): Lizenz einer Kennung, die ein installiertes Spiel als dasselbe Spiel nennt - kann gebraucht werden */
            if (!weiter && tm.ok && verk_belegt(k, tm.gr[1])) weiter = true;
            if (weiter) continue;
            const char *n = h_r(A, g, "^fake", "");
            if (tm.ok) { int art = 3; const char *nm = name_belegt(k, tm.gr[1], &art); if (!nm[0]) offen_merken(k, tm.gr[1]); n = VERB(A, n, " - ", nm[0] ? nm : T("Spiel/App unbekannt", "game/app unknown")); }
            MERKE(k, &pf, 5, VERB(A, T("Fake-Lizenz: ", "Fake license: "), n,   /* 1.0.7: Rest eines gelöschten Spiels -> Sonstiges */ T(" (Spiel nicht mehr installiert)", " (game no longer installed)")), 0);
        }
    }
    /* NEU 1.0.7 (Recherche 31.10.2026: ps4mount README/build.h, ps5upload cleanup_rules.h Kategorie F; selbst gelesen: d0.pdb nennt
     * Spiel, Version und Quelle der Installation): /user/playgo/{app,patch,addcont}/<Content-ID> sind die Installationsdaten (PlayGo)
     * eines Spiels. Angeboten werden sie NUR, wenn das Spiel nirgends mehr installiert ist (intern, M.2, USB) - wie ps5upload; ist
     * eine Liste nicht lesbar, bricht die Suche ohnehin ab. /system_data/playgo bleibt unangetastet (fasst kein Tool an). */
    {
        const char *arten[3] = { "app", "patch", "addcont" };
        sliste ids = {0};
        mtab grp = mt_neu(true);
        for (int a1 = 0; a1 < 3; a1++) {
            sliste cs = s_namen(k->S, VERB(A, "/user/playgo/", arten[a1]), false);
            for (int j = 0; j < cs.n; j++) {
                htreffer m = h_mt(A, cs.e[j], "^[A-Z]{2}\\d{4}-([A-Z]{4}\\d{5})_\\d{2}-[A-Z0-9]{16}$");
                if (!m.ok || h_like(m.gr[1], "NPXS*")) continue;
                const char *tid = m.gr[1];
                if (h_hat(&apps, tid) || h_hat(&m2Apps, tid) || h_hat(&usbApps, tid)) continue;     /* Spiel noch da */
                if (verk_belegt(k, tid)) continue;   /* NEU 1.0.7: dasselbe Spiel unter anderer Kennung ist installiert (Codex-Prüfung 42 (1)) */
                if (!mt_hat(&grp, tid)) { sl_add(A, &ids, tid); sliste *np = a_hole(A, sizeof *np); mt_setze(A, &grp, tid, np); }
                sl_add(A, (sliste *)mt_hole(&grp, tid), VERB(A, "/user/playgo/", arten[a1], "/", cs.e[j]));
            }
        }
        for (int i = 0; i < ids.n; i++) {
            sliste *pf = mt_hole(&grp, ids.e[i]);
            MERKE(k, pf, 5, VERB(A, T("Reste: Installationsdaten (PlayGo) von ", "Leftovers: install data (PlayGo) of "), mit_name_kurz(k, ids.e[i]),
                                 T(" (Spiel nicht mehr installiert)", " (game no longer installed)")), 0);
        }
    }
    /* NEU 1.0.7 (da_Chris86 31.10.2026 17:00, Ausnahme zu "/system_ex nie anfassen"; belegt: ShadowMountPlus legt /system_ex/app/<Kennung>
     * als Einhängeordner an und löscht ihn nie, auf da_Chris86s PS5 41 Stück): leere Einhängeordner ohne Spiel. Nur ganz leere Ordner
     * (eingehängte sind nie leer), nur ohne /user/app/<Kennung> (intern, M.2, USB), nie Sony/PS5 Cleanup/Launcher/Playden-Spiele
     * (kern_schutz.c). Ein Eintrag für alle, gelöscht nur mit rmdir. */
    {
        dliste *sx = s_liste(k->S, "/system_ex/app", false);
        sliste leer = {0};
        for (int i = 0; sx && i < sx->n; i++) {
            const char *x = sx->e[i].name;
            const char *p = VERB(A, "/system_ex/app/", x);
            if (!sx->e[i].ist_ordner || sx->e[i].ist_link || !kern_erlaubt(k, p)) continue;
            if (h_hat(&apps, x) || h_hat(&m2Apps, x) || h_hat(&usbApps, x)) continue;          /* Spiel/App noch da */
            dliste *in = s_liste(k->S, p, false);
            if (!in) continue;                                                                /* nicht lesbar */
            if (in->n > 0) {
                /* NEU 1.1 (Christian 15.11.2026 09:01): Startordner einer App, deren Kachel weg ist (z. B. LNCH00005 von Launcher5) -
                 * ohne Installation und Registrierung irgendwo, nie ein Jailbreak-Einstieg (kern_art.c kern_app_startordner) */
                /* Codex-Prüfung 326 (1): führt Sony die Kennung noch (app.db), ist es kein Rest - die Kachel braucht ihren Startordner.
                 * Codex-Prüfung 327: nur mit gelesener Titel-Liste - sie ist auf jeder PS5 voll (Sonys System-Apps); leer heißt
                 * "nicht gelesen", dann ist nicht belegt, dass Sony die Kennung nicht mehr führt */
                if (k->APPDB.n == 0 || h_hat(&appmeta, x) || h_hat(&sysmeta, x) || mt_hat(&k->APPDB, x) || kern_jb_einstieg(x) || kern_app_startordner(k, p, x) != 1) continue;
                const char *t = kern_json_titel(A, s_text(k->S, VERB(A, p, "/sce_sys/param.json")));
                sliste l = L1(A, p);
                MERKE(k, &l, 5, VERB(A, T("Reste: Startordner von ", "Leftovers: start folder of "), t[0] ? t : x, " (", x, T(") – ohne Kachel", ") – without tile")), 0);
                if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->StartRest = true;
                continue;
            }
            sl_add(A, &leer, p);
        }
        if (leer.n > 0) {
            MERKE(k, &leer, 5, VERB(A, T("Reste: leere Einhängeordner von ShadowMount (", "Leftovers: empty ShadowMount mount folders ("), zahl(A, leer.n), ")"), 0);
            if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
        }
    }
    for (int i = 0; i < homes.n; i++)
        if (s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/webkit/shell/local"), false).n > 0) {
            sliste l = L1(A, VERB(A, "/user/home/", homes.e[i], "/webkit/shell/local"));
            const char *bt = T("Browserspeicher (Jailbreak-Seiten, evtl. mit offline gespeichertem Jailbreak)", "Browser storage (jailbreak pages, may contain an offline-saved jailbreak page)");
            MERKE(k, &l, 6, bt, 0);
            /* da_Chris86 29.10.2026: kann einen offline gespeicherten WebKit-Jailbreak enthalten - Jailbreak-Einstieg (nur einzeln,
             * die vollständige Bereinigung fragt; bis 29.10.2026 wie 1.0.5 auch in der vollständigen Bereinigung) */
            eintrag *b = (k->MERKE_OK && k->bau.n > 0) ? k->bau.e[k->bau.n - 1] : NULL;
            if (b && !b->Gesperrt) {
                b->Jailbreak = true; b->NurEinzeln = true; b->Kat = 7;   /* 1.0.7: Bereich Jailbreak */
                b->Text = b->TextBasis = VERB(A, b->Text, kern_nur_einzeln_text());
            }
        }
    /* NEU 1.0.6 (da_Chris86 29.10.2026 19:12): Blu-ray-Jailbreak-Disc im Laufwerk - nur lesen. Eine Jailbreak-Disc hat neben
     * BDMV eigene .jar/.elf-Dateien im obersten Ordner (BD-JB-Autoloader: poops.jar, autoloader.jar, ps5-unified-autoloader.elf) */
    {
        volatile bool bd = false;
        VERSUCHE {
            sliste d = s_namen(k->S, "/mnt/disc", false); bool bdmv = false, eig = false;
            for (int i = 0; i < d.n; i++) { if (h_gleich(d.e[i], "BDMV")) bdmv = true; else if (h_m(d.e[i], "(?i)\\.(jar|elf)$")) eig = true; }
            bd = bdmv && eig;
        } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); bd = false; } ENDE_VERSUCHE;
        k->BD_DISC = bd;
    }

    spiele_herausloesen(k);   /* NEU 1.6 (07.12.2026) - Codex 624 (P2): vor der Jailbreak-Markierung, damit ein herausgelöstes Jailbreak-Spiel markiert wird */
    /* NEU 1.0.6/1.1: Jailbreak-Einstiege (App, Update, Zusatzinhalt, Kachel-Infos, App-Daten) - Anforderungen 27.10.2026:
     * einzeln löschbar (nicht über "ganzen Bereich wählen"), die vollständige Bereinigung fragt, ob sie bleiben. */
    /* da_Chris86 28.10.2026 13:41: Spiel-Abbilder sind als eigene Spiele löschbar (die Sperrliste SperrQuellen blieb seitdem leer - NEU 1.1 entfernt) */
    /* NEU 27.10.2026 (Codex-Prüfung 11): zeigen mehrere Kacheln auf dieselbe Spieldatei, geht bei "Spiel + Kachel" nur die Kachel */
    /* NEU 1.1 (15.11.2026, Probe der Vergleichstests ohne den Vergleichsmodus 1.0.6, Fall "symlink"): liegt die Spieldatei hinter einer
     * Verknüpfung, endete "Spiel + Kachel" beim Löschen mit SICHERHEITSSTOPP (hinter Verknüpfungen löscht PS5 Cleanup nie) - die Spieldatei
     * stand trotzdem als wählbare Zeile da. Jetzt wie bei mehreren Kacheln: nur die Kachel. Lässt sich der Weg nicht prüfen, ebenso. */
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (!f->Quelle || !f->Quelle[0]) continue;
        qinfo *qi = mt_hole(&k->QuelleInfo, f->Quelle);
        bool mehrfach = qi && qi->Mehrfach, hinter = false;
        if (!mehrfach && f->Quelle[0] == '/') {
            volatile bool frei = false;
            VERSUCHE { frei = kern_ohne_verknuepfung(k, f->Quelle); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;
            hinter = !frei;
        }
        if (!mehrfach && !hinter) continue;
        f->Quelle = "";
        /* NEU 1.0.6 (Codex-Prüfung 27): ohne Spieldatei zählt der Ort der übrigen Pfade (meist intern) - nicht der Ort des Abbilds */
        int alt = f->Ort, neu = ORT_INTERN;
        for (int j = 0; j < f->Pfade.n && neu == ORT_INTERN; j++) neu = kern_pfad_ort(f->Pfade.e[j]);
        if (neu != alt) {
            const char *v = kern_ort_vorsatz(alt);
            const char *rest = txt_beginnt(f->Text, v) ? f->Text + strlen(v) : f->Text;
            f->Text = VERB(A, kern_ort_vorsatz(neu), rest);
            f->Ort = neu;
            if (alt == ORT_USB_LAUFWERK && neu != ORT_USB_LAUFWERK) f->NurEinzeln = false;
        }
        f->Text = f->TextBasis = VERB(A, f->Text, mehrfach ? T(" - die Spieldatei gehört zu mehreren Kacheln, nur die Kachel wird gelöscht", " - the game file belongs to several tiles, only the tile is deleted")
                                                       : T(" - die Spieldatei liegt hinter einer Verknüpfung, nur die Kachel wird gelöscht", " - the game file is behind a symlink, only the tile is deleted"));
    }
    pliste jbNeu = {0};
    for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Gesperrt) continue;
        bool jb = false;
        for (int j = 0; j < f->Pfade.n && !jb; j++) if (jb_pfad(f->Pfade.e[j])) jb = true;
        /* Codex-Prüfung 203 (3): Abbild eines Einstiegs ohne Kennung im Dateinamen (z. B. "backup.exfat") - die aus dem Abbild gelesene
         * Kennung (spiel_zusatz: "[Spiel: Name (CUSA16074)]") zählt genauso */
        if (!jb && f->Pfade.n == 1 && ist_abbild(f->Pfade.e[0]) && f->Text
            && h_m(f->Text, VERB(A, "\\[", kern_spiel_marke_rx(A), ": .*\\((" JB_IDS ")\\)\\]"))) jb = true;   /* Prüfung 643: auch übersetzt (es/pt seit 1.5) */
        if (!jb) continue;
        /* Sammeleinträge (mehrere Titel): nur die Pfade des Einstiegs herausnehmen, der Rest bleibt wählbar */
        sliste rest = {0}, ids = {0}, jbp = {0}, jbids = {0};
        for (int j = 0; j < f->Pfade.n; j++) {
            if (!jb_pfad(f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
            else { sl_add(A, &jbp, f->Pfade.e[j]); htreffer tj = h_mt(A, f->Pfade.e[j], "([A-Z]{4}\\d{5})"); if (tj.ok && !sl_enthaelt(&jbids, tj.gr[1])) sl_add(A, &jbids, tj.gr[1]); }
            htreffer t = h_mt(A, f->Pfade.e[j], "([A-Z]{4}\\d{5})");
            const char *id = t.ok ? t.gr[1] : "";
            if (!sl_enthaelt(&ids, id)) sl_add(A, &ids, id);
        }
        if (rest.n > 0 && ids.n > 1) {
            f->Pfade = rest; f->PfadeBasis = sl_kopie(A, &rest);
            /* Anforderungen 27.10.2026 (Codex-Prüfung 9): der herausgenommene Teil bleibt sichtbar - als eigener Jailbreak-Eintrag */
            eintrag *n = a_hole(A, sizeof *n);
            n->Pfade = jbp; n->PfadeBasis = sl_kopie(A, &jbp); n->Kat = 7; n->Quelle = ""; n->Kachel = f->Kachel;
            n->Jailbreak = true; n->NurEinzeln = true; n->Ort = f->Ort;
            n->Text = n->TextBasis = VERB(A, T("Jailbreak-Einstieg ", "Jailbreak entry "), sl_join(A, &jbids, ", "), " (", h_r(A, f->TextBasis, "\\s*\\(.*$", ""), ")", kern_nur_einzeln_text());
            pl_add(A, &jbNeu, n);
            continue;
        }
        f->Jailbreak = true; f->NurEinzeln = true;
        /* da_Chris86 28.10.2026 22:55: Jailbreak-Einstiege stehen unter "Jailbreak & Homebrew". da_Chris86 29.10.2026: ein ShadowMount-Spiel
         * (mit Spieldatei) bleibt unter "Spiele" - dort ist das Löschen von Spieldatei und Kachel geregelt; geschützt und gewarnt wird es trotzdem */
        /* NEU 1.0.7 (da_Chris86 31.10.2026 "nutzerfreundlich - wo der Nutzer ihn sucht"): alle Einstiege unter "Jailbreak", auch ein
         * Jailbreak-Spiel als Spiel-Abbild (bis 1.0.6 unter "Spiele"). Spieldatei/Kachel-Regeln hängen an Quelle, nicht am Bereich. */
        f->Kat = 7;
        f->Text = f->TextBasis = VERB(A, f->Text, kern_nur_einzeln_text());
    }
    for (int i = 0; i < jbNeu.n; i++) pl_add(A, &k->bau, jbNeu.e[i]);
    playden_spiele(k);     /* NEU 1.0.10 (da_Chris86 12.11.2026): Spieldateien und Spielstände der Playden-Spiele bei ihrer Kachel */
    kraken_spiele(k);      /* NEU 1.3 (Wächter 18.11.2026): Kraken Mount - Zwischenspeicher bei seiner Kachel, Spieldatei gehört zum Spiel */
    kennung_unterordner(k);   /* NEU 1.3 (PS5-Test 19.11.2026): /data/<Baukasten>/<Kennung> gehört der Kachel mit dieser Kennung */
    namen_nachtragen(k);   /* NEU 1.0.8 (PS5-Test 07.11.2026): Namen aus PKG-Dateien für "unbekannt" angelegte Einträge */
    { struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);   /* NEU 1.5 (#812): Dauer ins Protokoll */
      rezept_payloads(k);
      clock_gettime(CLOCK_MONOTONIC, &t1); k->MESS_REZ_MS = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6; k->MESS_REZ_VOLL = k->MESS_REZ_VOLL ? k->MESS_REZ_VOLL : REZ_UNVOLL ? 2 : 0; snprintf(k->MESS_REZ_GRUND, sizeof k->MESS_REZ_GRUND, "%s", REZ_GRUND); k->MESS_REZ_GRUENDE = REZ_GRUENDE; }   /* NEU 1.8: 3 = Lesezeit um (#1391) */   /* NEU 1.0.10 (Christian 11.11.2026): Rezept der Programme ohne Kachel - vor der Einordnung in Bereiche */
    backports_aus_suchorten(k);   /* NEU 1.6 (Prüfung 627): Backports in /data/etaHEN/games und eigenen Suchordnern */
    prog_daten_zusammen(k);       /* NEU 1.6: Dateien eines Payloads ohne Kachel als ein Eintrag */
    bereiche_107(k);
    alte_sicherungen_zusammen(k);
    sm_spieldatei_zeilen(k);
    playden_starter_markieren(k);   /* NEU 1.0.10 */
    { pkg_zusammenfassen(k); pkg_doppelt(k); }   /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12) */
    kraken_markieren(k);   /* NEU 1.3: Spieldatei/Spielordner eines Kraken-Spiels */
    backports_sperren(k);  /* NEU 1.6 (Codex 616) */
    downloads_benennen(k); /* NEU 1.6 */
    k->SUCHE_SCHRITT = 11; k->SUCHE_ORT = -1;
    /* fest nach Bereich ordnen, darin nach Ort (intern, M.2, USB, USB-Stick - NEU 1.0.6); sonst bleibt die Fundreihenfolge */
    pliste sortiert = {0};
    for (int ki = 0; ki < KAT_ANZ; ki++) for (int o = ORT_INTERN; o <= ORT_USB_LAUFWERK; o++) for (int i = 0; i < k->bau.n; i++) {
        eintrag *f = k->bau.e[i];
        if (f->Kat == ALLE_KAT[ki] && f->Ort == o) pl_add(A, &sortiert, f);
    }
    kachel_bloecke(k, &sortiert);   /* NEU 1.0.7 (02.11.2026): ein Block pro Kachel - ersetzt tool_daten_ordnen */
    ohne_eingeblendete_ordner(k, &sortiert);
    tools_ohne_kachel(k, &sortiert);   /* NEU 1.0.8 (Arbeitsplan 2.3) */
    pkg_ohne_spiel(k, &sortiert);      /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 12) */
    payload_gruppen(k, &sortiert);     /* NEU 1.0.8 (PS5-Test 06.11.2026, da_Chris86 17:47) */
    pkg_zum_programm(k, &sortiert);    /* NEU 1.4 (PS5-Test 29.11.2026, Spectrum Library) */
    reste_ohne_kachel(k, &sortiert);   /* NEU 1.4 (PS5-Test 29.11.2026 18:16, AMPR Studio und ps4mount) */
    payload_dateien(k, &sortiert);     /* NEU 1.0.10 (da_Chris86 12.11.2026 06:48) */
    repo_kopien_ordnen(k, &sortiert);  /* NEU 1.0.10 (da_Chris86 13.11.2026) */
    erkannt_anzeigen(k, &sortiert);    /* NEU 1.0.10 (Christian 14.11.2026 01:21): nur Anzeige - immer der LETZTE Schritt */
    kennung_erkannt(k, &sortiert);     /* 1.3 (20.11.2026 17:47): Kennungs-Unterordner nur erkannt, eigener Haken */
    kennung_ohne_kachel(k, &sortiert); /* 1.3 (21.11.2026): Ordner mit Daten einer App ohne Kachel - Name der App in der Zeile */
    letzter_durchgang(k, &sortiert);   /* NEU 1.3 (da_Chris86 21.11.2026 21:28): zweite Chance für alles, was noch allein steht - nur Anzeige */
    nexhen_block(k, &sortiert);        /* NEU 1.9 (22.12.2026): nexHEN-Einstellungen + Symbole ein Block - nur Anzeige */
    besitzer_schluss(k, &sortiert);    /* NEU 1.8 (da_Chris86 12.12.2026 21:26): Besitzer über die Programme, auch gemeinsame Daten mehrerer Apps - nur Anzeige */   /* NEU 1.3 (da_Chris86 21.11.2026 21:28): zweite Chance für alles, was noch allein steht - nur Anzeige */
    bild_programme(k, &sortiert);      /* NEU 1.3 (21.11.2026 16:00): Daten-Ordner ohne eigenes Bild zeigen das Bild ihres Programms - nur Anzeige */
    kennung_schluss(k, &sortiert);     /* NEU 1.3 (21.11.2026 11:29): Schlussprüfung - Daten einer App stehen in ihrem Block oder sind gesperrt */
    datenordner_aufteilen(k, &sortiert);   /* NEU 1.9 (da_Chris86 14.12.2026): Datenordner mit Sammelordner (games, saves ...) in seine Dinge zerlegen - nur aufteilen */
    k->Funde = sortiert;
    /* NEU 1.0.7 (PS5-Test 02.11.2026, Red Dead Redemption 2): kaputte Zusatzinhalt-Angaben deutlich an der Kachel des Spiels */
    if (k->SID_KAPUTT.n > 0)
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            const char *id = kopf_kennung(f);
            if (id && (f->KachelId || ist_teil(f, "Spiel")) && mt_hat(&k->SID_KAPUTT, id)) f->SidKaputt = (int)(intptr_t)mt_hole(&k->SID_KAPUTT, id);
        }
    kern_arten_setzen(k);   /* NEU 1.0.7: Art, Ampel, Rot */
    doppelte_spiele(k);   /* NEU 1.0.8 (Arbeitsplan 2.4): braucht die Art (Spieldatei ohne Kachel) */
    {   /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): installierte PS4-Spiele - nur lesen */
        k->PS4_UNKLAR = false;
        VERSUCHE { kern_ps4_erfassen(k); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); k->PS4 = (pliste){0}; k->PS4_UNKLAR = true;
                kern_melde(k, VERB(A, T("PS4-Spiele ließen sich nicht vollständig erfassen (", "PS4 games could not be listed completely ("), ausn_text,
                              T(") – alles, was zu einem PS4-Spiel gehören könnte, bleibt geschützt.", ") – everything that might belong to a PS4 game stays protected."))); } ENDE_VERSUCHE;
    }
    kern_privat_markieren(k);   /* NEU 1.0.9 (Christian 08.11.2026): Einträge mit privaten Daten von Programmen - Zeile, Kasten, Protokoll */
    usb_app_teile(k);           /* NEU 1.4: Teile einer App auf dem USB-Stick ohne Sammlung darin (Block-Haken) */
    k->FUNDE_GUELTIG = true;
    k->SUCHE_SCHRITT = KERN_SUCHE_SCHRITTE; k->SUCHE_ORT = -1;   /* NEU 1.1 */
    k->funde_verbindung_nr = k->verbindung_nr;  /* FUNDE_IP = S.Ftp.Ip + ":" + S.Ftp.Port (Suche.cs:765) - fehlte bis 25.10.2026, siehe ABWEICHUNGEN A10 */
}

/* NEU 1.4 (da_Chris86 28.11.2026, Codex-Prüfung 567): ein Teil einer App auf dem USB-Stick geht nur dann mit dem Block-Haken der App mit
 * (ablauf.c usb_app_teil), wenn er keine Sammlung des Nutzers enthält - kein Spiel, keine Spieldatei, kein Abbild, keine PKG/ISO-, Programm-
 * oder Archivdatei, auch nicht in Unterordnern. Geprüft wird nur, was sicher geht: Ordner, ganz lesbar, ohne Verknüpfungen, höchstens 16
 * Ebenen und 3000 Einträge, kein ausgelassener Name - sonst bleibt der Teil "nur einzeln" wie bisher. Nur lesen. */
#define USB_SAMMLUNG "(?i)\\.(pkg|iso|elf|bin|self|sprx|lua|jar|zip|rar|7z|tar|gz|tgz|tbz|tbz2|txz|tlz|bz2|xz|lzma|zst|lz4|cab|arj|lzh|r\\d\\d|\\d{3}|" ABBILD_ENDUNGEN ")$"   /* Codex-Prüfung 568 (2), 569: auch .tar.gz, .tbz2, .txz & Co., Teilarchive - im eigenen Ordner einer App sonst wie intern */
static bool usb_ordner_sauber(kern *k, const char *p, int tiefe, int *n)
{
    if (tiefe > 16 || *n > 3000) return false;
    dliste *volatile l = NULL;
    const int ausgelassen = k->S->ausgelassen;
    VERSUCHE { l = s_liste(k->S, p, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (!l || k->S->ausgelassen != ausgelassen) return false;   /* Codex-Prüfung 568 (3): Name mit Steuerzeichen ausgelassen = nicht ganz geprüft */
    for (int i = 0; i < l->n; i++) {
        const datei *e = &l->e[i];
        if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        if (++*n > 3000 || e->ist_link || h_m(e->name, USB_SAMMLUNG)) return false;
        if (e->ist_ordner && !usb_ordner_sauber(k, VERB(A, p, "/", e->name), tiefe + 1, n)) return false;
    }
    return true;
}
/* Codex-Prüfung 568 (1): ohne eigenen Speicher (die Ordnerlisten merkt sich die Sitzung) - die Grenze von 3000 Einträgen hält ihn klein */
static bool usb_teil_sauber(kern *k, const char *p)
{
    if (h_m(p, USB_SAMMLUNG)) return false;
    int n = 0;
    return usb_ordner_sauber(k, p, 0, &n);
}
static void usb_app_teile(kern *k)
{
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        f->UsbAppTeil = false;
        if (f->Ort != ORT_USB_LAUFWERK || !f->NurEinzeln || !f->ToolKachel || f->Jailbreak || f->Kat == 1 || f->PkgArt || f->SmDatei || f->Paket || f->Rot || f->PfadeBasis.n == 0) continue;
        bool ok = true;
        for (int j = 0; j < f->PfadeBasis.n && ok; j++) ok = usb_teil_sauber(k, f->PfadeBasis.e[j]);
        f->UsbAppTeil = ok;
    }
}

/* NEU 1.2 (RAM bei wiederholtem Nachschauen): alles, was die Suche neu anlegt, leeren - bevor der Speicher früherer Suchen frei wird,
 * darf keine dieser Tabellen mehr darauf zeigen. Die Suche legt jede davon ohnehin neu an (suche_funde_innen, kern_appdb.c). */
static void such_daten_leeren(kern *k)
{
    k->bau = (pliste){0}; k->SHARES = (sliste){0}; k->KOMPRIMIERUNG = (sliste){0}; k->AUFGEKLAPPT = (sliste){0}; k->SID_WARNUNG = (sliste){0};
    k->SpielQuellen = (sliste){0}; k->JB_QUELLEN = (sliste){0}; k->APPDB_ZEILEN = (sliste){0};
    /* k->PS4 bleibt: die Suche liest es schon vor dem neuen Erfassen (kern_suche.c pl_fehlt_sicher, kern_appdb.c); es liegt immer im
     * Speicher des Kerns (vor dem Löschen erfasst) oder in dem der gültigen Liste (am Ende der Suche erfasst) - beide bleiben */
    k->PL_SPIELE = (sliste){0}; k->PL_SCHLUESSEL = (sliste){0}; k->PL_ORDNER = (sliste){0}; k->PL_DATEN = (sliste){0};
    k->LINK_CACHE = mt_neu(false); k->LEER_DANACH = mt_neu(true); k->TITEL_CACHE = mt_neu(true); k->NAMEN_CACHE = mt_neu(true);
    k->NPWR_NAMEN = mt_neu(true); k->NPWR_KACHEL = mt_neu(true); k->NPWR_NR = mt_neu(true); k->NPWR_GALERIE = mt_neu(true); k->GALERIE_NAMEN = mt_neu(true);
    k->VERKNUEPFT = mt_neu(true); k->VERK_SPST = mt_neu(true); k->VERK_BELEG = mt_neu(true); k->INSTALLIERT = mt_neu(true); k->SPIEL_DA = mt_neu(true);
    k->SID_KAPUTT = mt_neu(true); k->SID_GEZAEHLT = mt_neu(true); k->REST_NAMEN = mt_neu(true); k->PROT_NAMEN = mt_neu(true); k->PROT_NPWR = mt_neu(true);
    k->SPST_TITEL = mt_neu(true); k->PKG_NAMEN = mt_neu(true); k->PKG_TRP = mt_neu(true); k->NAMEN_OFFEN = mt_neu(true); k->NPWR_OFFEN = mt_neu(true);
    k->NPWR_PKG = mt_neu(true); k->PKG_TRP_NR = mt_neu(true); k->NPWR_UCP = mt_neu(true); k->BILD_ORT = mt_neu(true); k->BILD_UPD = mt_neu(true);
    k->BILD_PROG = mt_neu(true); k->ELF_BILD_VON = mt_neu(false); k->ELF_KAT_SUM = mt_neu(false); k->ELF_KAT_NAME = mt_neu(false); k->ELF_KAT_STAND = 0;
    k->QuelleInfo = mt_neu(false); k->ORDNER_CACHE = mt_neu(true); k->APPDB = mt_neu(true); k->APPDB_KACHEL = mt_neu(true);
    kern_groessen_zuruecksetzen(k);   /* Pfad -> Größe (Schlüssel zeigen auf Pfade der Einträge) */
}
/* NEU 1.2 (RAM bei wiederholtem Nachschauen, PS5-Protokoll 16.11.2026: 21 -> 42 -> 63 -> 84 -> 105 MB bei jeweils 196 Einträgen): jede Suche
 * in eigenem Speicher. Bis 1.1 kam alles in den Speicher des Kerns und blieb bis zum Beenden liegen, obwohl jede Suche alles neu anlegt.
 * Frei wird hier der Speicher früherer Suchen - nie der der Suche, aus der die gültige Liste (Funde) stammt: mit ihr arbeiten die
 * Oberfläche, ein laufender Löschlauf (Nachschauen nach dem Löschen) und diese Suche selbst. Außerhalb der Suche (Löschen, Oberfläche,
 * Protokoll) bleibt alles im Speicher des Kerns wie bisher. */
void kern_suche_funde(kern *k)
{
    arena *const basis = k->a, *const s_alt = k->S->a;
    const char *const lf = k->S->letzter_fehler;
    void *const fe = k->Funde.e;
    such_daten_leeren(k);
    int m = 0;
    for (int i = 0; i < k->SUCH_N; i++) { if (k->SUCH_A[i] == k->FUNDE_A) k->SUCH_A[m++] = k->SUCH_A[i]; else arena_frei(k->SUCH_A[i]); }
    k->SUCH_N = m;
    arena *const neu = arena_neu();
    k->SUCH_A[k->SUCH_N++] = neu;
    k->a = neu; k->S->a = neu;
    s_merken(k->S, true);   /* NEU 1.2 (Leistung): jede Ordnerliste während dieser Suche nur einmal lesen (Speicher der Suche) */
    basis_wo_setzen("Nachschauen", "scan", NULL);   /* NEU 1.8 */
    VERSUCHE { suche_funde_innen(k); }
    FANGE {
        s_merken(k->S, false);
        k->a = basis; k->S->a = s_alt;
        if (k->S->letzter_fehler != lf) k->S->letzter_fehler = a_kopie(basis, k->S->letzter_fehler ? k->S->letzter_fehler : "");
        if (k->Funde.e != fe) k->FUNDE_A = neu;   /* die Liste stammt schon aus dieser Suche */
        k->FUNDE_NR++;
        WEITERWERFEN();
    } ENDE_VERSUCHE;
    s_merken(k->S, false);
    k->a = basis; k->S->a = s_alt;
    if (k->S->letzter_fehler != lf) k->S->letzter_fehler = a_kopie(basis, k->S->letzter_fehler ? k->S->letzter_fehler : "");
    k->FUNDE_A = neu; k->FUNDE_NR++;
}

