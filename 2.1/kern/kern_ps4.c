/* PS5 Cleanup - Schutz installierter PS4-Spiele (siehe kern.h "NEU 1.0.7 ... kern_ps4.c")
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * Auftrag da_Chris86 31.10.2026 19:56: "Installierte PS4-Spiele dürfen durch PS5 Cleanup oder unnötig empfohlene
 * Datenbank-Neuaufbauten nicht mehr unbeabsichtigt verloren gehen."
 *  - Inventar (nur lesen): /user/app, /mnt/ext1/user/app (M.2), /mnt/ext0/user/app (USB-Speicher), Ordner CUSA<5 Ziffern>.
 *    Installiert = app.pkg mit mehr als 0 Byte (wie elf-arsenal src/fpkg_db.c detect_storage: ein leerer Ordner nach einem
 *    Neuaufbau zählt als "tot"). Ordner nicht lesbar = unklar = wie installiert (geschützt).
 *  - Schutz: Ein Pfad, der zur Installation eines installierten PS4-Spiels gehört, darf nur weg, wenn genau dieses Spiel in
 *    diesem Lauf gewählt ist. Gemeinsame Pfade (Lizenz, Kachel-Infos, PlayGo, App-Daten) nur, wenn ALLE installierten Kopien
 *    dieser Kennung gewählt sind. Spielstände, Trophäen, Aufnahmen gehören nicht dazu (eigene Bereiche, eigene Wahl).
 *  - Keine Schreibzugriffe, keine Datenbank-Zugriffe (Sonys Eintrag nur über die Statusabfrage der PS5-Fassung).
 */
#include "kern.h"
#include <string.h>

#define A (k->a)

int (*kern_ps4_sony_eingetragen)(const char *id) = NULL;

static const char *const BASEN[3] = { "/user", M2 "/user", USB_ERW "/user" };
static const int ORTE[3] = { ORT_INTERN, ORT_M2, ORT_ERW };

bool kern_ps4_installiert(const ps4_spiel *s) { return s->unklar || s->app_da; }

const char *kern_ps4_ort_text(int ort)
{
    switch (ort) { case ORT_M2: return T("M.2-SSD", "M.2 SSD"); case ORT_ERW: return T("erweiterter Speicher", "extended storage"); default: return T("intern", "internal"); }
}

/* Größe einer Datei aus der Liste ihres Ordners (0 = nicht da). unklar != NULL (App-Ordner): Ordner nicht lesbar, oder die Datei
 * fehlt, der Ordner ist aber nicht leer (z. B. Installation läuft oder andere Form) -> *unklar = true (gilt als installiert). */
static long long datei_groesse(kern *k, const char *ordner, const char *name, bool *unklar)
{
    dliste *l = s_liste(k->S, ordner, false);
    if (!l) { if (unklar && s_existiert(k->S, ordner)) *unklar = true; return 0; }
    int andere = 0;
    for (int i = 0; i < l->n; i++) {
        if (!strcmp(l->e[i].name, name) && !l->e[i].ist_ordner && !l->e[i].ist_link) { long long g = S_GR(k->S, VERB(k->a, ordner, "/", name), &l->e[i]); if (g > 0) return g; }
        else andere++;
    }
    if (unklar && andere > 0) *unklar = true;
    return 0;
}
static const char *sfo_feld(kern *k, const char *pfad, const char *feld)
{
    const unsigned char *d; size_t n;
    if (!s_bytes(k->S, pfad, &d, &n)) return "";
    mtab h = kern_sfo_lesen(A, d, n);
    return feld ? kern_sfo_wert(A, &h, feld) : kern_sfo_titel(A, &h);
}

void kern_ps4_erfassen(kern *k)
{
    k->PS4 = (pliste){0};
    sliste lizenzen = s_namen(k->S, "/user/license", false);
    /* NEU 2.0 (Arbeitsplan Punkt 9 g, Original-.24 FW 14.42): gekaufte Spiele haben ihre Lizenz im Benutzerkonto
     * (/user/home/<Konto>/license/EP9000-CUSA24705_00.rif) - das Protokoll sagte "keine Lizenzdatei". Nur für die Anzeige. */
    sliste konto_liz = {0};
    { sliste homes = s_namen(k->S, "/user/home", false);
      for (int i = 0; i < homes.n; i++) { sliste l = s_namen(k->S, VERB(A, "/user/home/", homes.e[i], "/license"), false); sl_add_alle(A, &konto_liz, &l); } }
    sliste p4m_dat = s_namen(k->S, "/user/data/ps4mount", false);   /* NEU 1.4 (#120): ps4mounts Dateien je Spiel (CUSAxxxxx.src, ...-...acpg ...) - zeigt, welche PS4-Spiele ps4mount einbindet */
    for (int b = 0; b < 3; b++) {
        const char *app = VERB(A, BASEN[b], "/app");
        /* streng: fehlt der Ordner (z. B. keine M.2), ist das kein Fehler; ist er da, aber nicht lesbar, bricht das Inventar ab
         * (der Aufrufer setzt dann PS4_UNKLAR - eine leere Liste dürfte NIE als "keine PS4-Spiele" gelten) */
        sliste ids = s_namen(k->S, app, true);
        for (int i = 0; i < ids.n; i++) {
            if (!h_m(ids.e[i], "^CUSA\\d{5}$")) continue;
            ps4_spiel *s = a_hole(A, sizeof *s);
            memset(s, 0, sizeof *s);
            s->id = ids.e[i]; s->basis = BASEN[b]; s->ort = ORTE[b]; s->eingetragen = -1;
            s->app_bytes = datei_groesse(k, VERB(A, app, "/", s->id), "app.pkg", &s->unklar);
            s->app_da = s->app_bytes > 0;
            for (int j = 0; j < p4m_dat.n; j++) if (strstr(p4m_dat.e[j], s->id)) { s->p4m = true; break; }   /* NEU 1.4 (#120): von ps4mount eingebunden */
            if (s->p4m && !s->app_da) { dliste *l = s_liste(k->S, VERB(A, app, "/", s->id), false); for (int j = 0; l && j < l->n; j++) if (!strcmp(l->e[j].name, "app.pkg") && l->e[j].ist_link) s->app_link = true; }   /* NEU 2.1 (F-133) */
            s->patch_bytes = datei_groesse(k, VERB(A, BASEN[b], "/patch/", s->id), "patch.pkg", NULL);
            s->patch_da = s->patch_bytes > 0;
            s->dlc = s_namen(k->S, VERB(A, BASEN[b], "/addcont/", s->id), false).n;
            /* Name und Version wie die Suche (Kachel-Infos der PS5, sonst appmeta) */
            const char *sfo[3] = { VERB(A, SYS_META "/", s->id, "/param.sfo"), VERB(A, "/user/appmeta/", s->id, "/param.sfo"), VERB(A, app, "/", s->id, "/sce_sys/param.sfo") };
            const char *name = "";
            for (int j = 0; j < 3 && !name[0]; j++) name = sfo_feld(k, sfo[j], NULL);
            if (!name[0]) name = kern_appdb_name(k, s->id);   /* NEU 1.3 (21.11.2026): zuletzt der Name aus Sonys Titel-Liste (app.db) */
            if (!name[0]) name = kern_bibliothek_name(k, s->id);   /* NEU 2.1: Sonys Bibliothek - auch deinstallierte */
            if (!name[0]) name = kern_titel_liste(A, s->id);   /* NEU 2.0 (Punkt 9 g, .24: leere PS4-Ordner standen nur mit Kennung im Protokoll): eingebaute Namensliste wie die Suche */
            s->name = name[0] ? name : s->id;
            const char *v = s->patch_da ? sfo_feld(k, VERB(A, BASEN[b], "/patch/", s->id, "/sce_sys/param.sfo"), "APP_VER") : "";
            for (int j = 0; j < 3 && !v[0]; j++) v = sfo_feld(k, sfo[j], "APP_VER");
            s->version = v;
            for (int j = 0; j < lizenzen.n; j++) if (strstr(lizenzen.e[j], s->id)) {
                sl_add(A, &s->lizenzen, lizenzen.e[j]);
                if (!strncmp(lizenzen.e[j], "fake", 4)) s->fake = true;
            }
            for (int j = 0; j < konto_liz.n; j++) if (strstr(konto_liz.e[j], s->id) && h_like(konto_liz.e[j], "*.rif")) s->konto_lizenzen++;
            if (kern_ps4_sony_eingetragen && kern_ps4_installiert(s)) s->eingetragen = kern_ps4_sony_eingetragen(s->id);
            pl_add(A, &k->PS4, s);
        }
    }
}

/* Zu welcher PS4-Installation gehört ein Pfad? Kennung oder NULL. *basis: Speicher der Kopie oder NULL = gemeinsam (mehrdeutig). */
const char *kern_ps4_zuordnung(arena *a, const char *p, const char **basis)
{
    *basis = NULL;
    htreffer t = h_mt(a, p, "^(/user|/mnt/ext[01]/user)/(app|patch|addcont)/(CUSA\\d{5})(/|$)");
    if (t.ok) { *basis = t.gr[1]; return t.gr[3]; }
    t = h_mt(a, p, "^(/mnt/ext[01]/user)/(appmeta|playgo/(app|patch|addcont))/(?:[A-Z]{2}\\d{4}-)?(CUSA\\d{5})(/|$|_)");
    if (t.ok) { *basis = t.gr[1]; return t.gr[4]; }
    static const char *const GEMEINSAM[] = {
        /* 1.5 (da_Chris86 02.12.2026, Rückmeldung #587: „nur Sonys Systemdaten sind geschützt, alles andere muss sich löschen lassen“):
         * die Zusatzinhalt-Info /user/appmeta/addcont/<Kennung> gehört nicht mehr dazu. Hat das Spiel Zusatzinhalte, geht sie ohnehin mit
         * dem Spiel (kern_suche.c merke_spielteile); hat es keine, ist sie ein Rest gelöschter Zusatzinhalte - das Spiel braucht sie nicht. */
        "^/user/appmeta/(CUSA\\d{5})(/|$)",
        "^" SYS_META "/(CUSA\\d{5})(/|$)",
        "^/user/license/[^/]*(CUSA\\d{5})[^/]*$",
        "^/user/playgo/(?:app|patch|addcont)/[A-Z]{2}\\d{4}-(CUSA\\d{5})_",
        "^/system_data/playgo/(CUSA\\d{5})(/|$)",
        /* 1.5 (02.12.2026, #268 #312 #541 #587): der Web-Zwischenspeicher /system_data/httpcache/nobackup/<Kennung> gehört nicht mehr dazu -
         * die PS5 legt ihn von selbst neu an, das Spiel braucht ihn nicht (bei PS5-Spielen war er nie geschützt). Bis 1.4 bot die Suche ihn an
         * und das Löschen hielt ihn dann zurück ("konnte nicht ganz entfernt werden"). */
        "^/system_data/ps4mount/(?:app|patch|stage|addcont)/(CUSA\\d{5})(/|$)",   /* NEU 1.0.10: ps4mount */
        "^/user/download/(CUSA\\d{5})(/|$)",
        "^/user/data/ps4mount/(CUSA\\d{5})\\.(?:src|dlcoff|upd)$",   /* NEU 1.3 (Codex-Prüfung 525 (2)): ps4mounts Dateien je Spiel */
        "^/user/data/ps4mount/[A-Z]{2}\\d{4}-(CUSA\\d{5})_\\d{2}-[A-Z0-9]{16}\\.(?:accopy|acpg|acpend|removed)$",
        "^/user/system/share/(CUSA\\d{5})(/|$)",
        NULL };
    for (int i = 0; GEMEINSAM[i]; i++) { t = h_mt(a, p, GEMEINSAM[i]); if (t.ok) return t.gr[1]; }
    return NULL;
}

/* Gewählt ("darf weg") ist eine PS4-Installation, wenn ein gewählter Eintrag ihr Spiel ist (Teil "Spiel", Gruppe "Basis|CUSA")
 * oder genau ihren App-Ordner <Basis>/app/CUSAxxxxx löscht (z. B. Kachel eines ShadowMount- oder Jailbreak-Spiels). */
void kern_ps4_weg_setzen(kern *k)
{
    k->PS4_WEG = mt_neu(true);
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        if (!f->Wahl) continue;
        if (ist_teil(f, "Spiel") && f->Gruppe) {
            htreffer t = h_mt(A, f->Gruppe, "^(.+)\\|(CUSA\\d{5})$");
            if (t.ok) mt_setze(A, &k->PS4_WEG, VERB(A, t.gr[1], "|", t.gr[2]), (void *)1);
        }
        for (int j = 0; j <= f->Pfade.n; j++) {
            const char *p = j < f->Pfade.n ? f->Pfade.e[j] : f->KachelOrdner;
            if (!p) continue;
            htreffer t = h_mt(A, p, "^(/user|/mnt/ext[01]/user)/app/(CUSA\\d{5})$");
            if (t.ok) mt_setze(A, &k->PS4_WEG, VERB(A, t.gr[1], "|", t.gr[2]), (void *)1);
        }
    }
}

bool kern_ps4_geschuetzt(kern *k, const char *p, const char **grund)
{
    *grund = NULL;
    const char *basis;
    const char *id = kern_ps4_zuordnung(A, p, &basis);
    if (!id) {
        /* Ordner, in dem Teile installierter PS4-Spiele liegen (z. B. /mnt/ext1/user, /user/license): nur, wenn alle diese Spiele gewählt sind */
        size_t l = strlen(p);
        const char *vor = (l && p[l - 1] == '/') ? p : VERB(A, p, "/");
        for (int i = 0; i < k->PS4.n; i++) {
            const ps4_spiel *s = k->PS4.e[i];
            if (!kern_ps4_installiert(s) || mt_hat(&k->PS4_WEG, VERB(A, s->basis, "|", s->id))) continue;
            const char *teile[5] = { VERB(A, s->basis, "/app/", s->id), VERB(A, s->basis, "/patch/", s->id), VERB(A, s->basis, "/addcont/", s->id),
                                     VERB(A, "/user/appmeta/", s->id), VERB(A, SYS_META "/", s->id) };
            bool drin = false;
            for (int j = 0; j < 5 && !drin; j++) if (txt_beginnt(teile[j], vor)) drin = true;
            for (int j = 0; j < s->lizenzen.n && !drin; j++) if (txt_beginnt(VERB(A, "/user/license/", s->lizenzen.e[j]), vor)) drin = true;
            if (drin) {
                *grund = VERB(A, T("enthält das installierte PS4-Spiel ", "contains the installed PS4 game "), s->name, " (", s->id, ", ", kern_ps4_ort_text(s->ort),
                              T(") – das Spiel selbst ist nicht gewählt", ") – the game itself is not selected"));
                return true;
            }
        }
        if (k->PS4_UNKLAR) {
            static const char *const ORTE_PS4[] = { "/user/app/", "/user/patch/", "/user/addcont/", "/user/license/", "/user/appmeta/", M2 "/user/app/", USB_ERW "/user/app/", NULL };
            for (int j = 0; ORTE_PS4[j]; j++) if (txt_beginnt(ORTE_PS4[j], vor)) {
                *grund = T("enthält Ordner der PS4-Spiele – die PS4-Spiele ließen sich nicht erfassen, darum bleibt es", "contains folders of the PS4 games – the PS4 games could not be listed, so it stays");
                return true;
            }
        }
        return false;
    }
    bool installiert = false, alle_weg = true;
    const ps4_spiel *wer = NULL;
    for (int i = 0; i < k->PS4.n; i++) {
        const ps4_spiel *s = k->PS4.e[i];
        if (strcmp(s->id, id) || !kern_ps4_installiert(s)) continue;
        if (basis && strcmp(basis, s->basis)) continue;            /* andere Kopie - für diesen Pfad nicht maßgeblich */
        installiert = true; if (!wer) wer = s;
        if (!mt_hat(&k->PS4_WEG, VERB(A, s->basis, "|", s->id))) { alle_weg = false; wer = s; }
    }
    if (k->PS4_UNKLAR) {   /* Inventar fehlt: im Zweifel nicht löschen - außer das Spiel dieser Kennung ist gewählt */
        bool gewaehlt = false;
        for (int i = 0; i < k->PS4_WEG.n; i++) { htreffer t = h_mt(A, k->PS4_WEG.e[i].k, "\\|(CUSA\\d{5})$"); if (t.ok && !strcmp(t.gr[1], id) && (!basis || txt_beginnt(k->PS4_WEG.e[i].k, VERB(A, basis, "|")))) gewaehlt = true; }
        if (gewaehlt) return false;
        *grund = VERB(A, T("könnte zu einem installierten PS4-Spiel gehören (", "might belong to an installed PS4 game ("), id,
                      T(") – die PS4-Spiele ließen sich nicht erfassen, darum bleibt es", ") – the PS4 games could not be listed, so it stays"));
        return true;
    }
    if (!installiert || alle_weg) return false;
    *grund = VERB(A, T("gehört zum installierten PS4-Spiel ", "belongs to the installed PS4 game "), wer->name, " (", wer->id, ", ", kern_ps4_ort_text(wer->ort),
                  T(") – das Spiel selbst ist nicht gewählt", ") – the game itself is not selected"));
    return true;
}

bool kern_ps4_ueber_mount(const ps4_spiel *s) { return s->p4m && s->app_link && !s->app_da; }   /* Prüfung 816 P2-2: app.pkg ist wirklich eine Verknüpfung */
const char *kern_ps4_zeile(arena *a, const ps4_spiel *s)
{
    const char *z = VERB(a, s->name, " (", s->id, ") – ", kern_ps4_ort_text(s->ort), " – ");
    /* NEU 2.1 (F-133, .24 2.1.2027): PS4Mount hängt das Spiel von seiner PKG-Datei ein - app.pkg ist dort eine Verknüpfung, darum stand hier "Inhalt nicht eindeutig" */
    if (kern_ps4_ueber_mount(s)) z = VERB(a, z, T("über PS4Mount eingehängt", "mounted via PS4Mount"));
    else if (s->unklar) z = VERB(a, z, T("Inhalt nicht eindeutig (gilt als installiert)", "contents unclear (treated as installed)"));
    else if (s->app_da) z = VERB(a, z, kern_groesse_text(a, s->app_bytes));
    else if (s->p4m) z = VERB(a, z, T("nur leerer Ordner – über ps4mount eingebunden, aber nicht eingehängt (die Daten sind nicht verloren)",
                                     "empty folder only – set up via ps4mount but not mounted (the data is not lost)"));
    else z = VERB(a, z, T("Installationsdaten FEHLEN (nur leerer Ordner)", "installation data MISSING (empty folder only)"));
    if (s->patch_da) z = VERB(a, z, " – Update ", s->version[0] ? s->version : "", " ", kern_groesse_text(a, s->patch_bytes));
    else if (s->version[0]) z = VERB(a, z, " – Version ", s->version);
    if (s->dlc > 0) z = VERB(a, z, " – ", a_fmt(a, "%d", s->dlc), T(" Zusatzinhalt(e)", " add-on(s)"));
    z = VERB(a, z, " – ", s->lizenzen.n == 0 ? (s->konto_lizenzen > 0 ? T("Lizenz im Benutzerkonto", "license in the user account") : T("keine Lizenzdatei", "no license file"))
                          : s->fake ? T("Fake-Lizenz", "fake license") : T("Lizenz", "license"));
    if (s->eingetragen == 1) z = VERB(a, z, T(" – im Menü", " – in the menu"));
    else if (s->eingetragen == 0) z = VERB(a, z, T(" – NICHT im Menü eingetragen", " – NOT registered in the menu"));
    return z;
}

/* NEU 1.0.7 (da_Chris86 31.10.2026 19:56, Punkt 4): Ende ohne Empfehlung zum Datenbank-Neuaufbau. Was im Menü stehen bleibt, wird
 * benannt und bleibt unverändert, dazu die Bitte ums Protokoll (seit 02.11.2026 kein Wort mehr zum Neuaufbau). "" = nichts zu sagen. */
const char *kern_rest_text(kern *k, arena *a)
{
    const char *t = "";
    if (k->GEISTER.n > 0)
        t = VERB(a, T("Diese Einträge bleiben im PS5-Menü sichtbar: ", "These entries stay visible in the PS5 menu: "), sl_join(a, &k->GEISTER, ", "),
                 T(". PS5 Cleanup lässt sie unverändert.", ". PS5 Cleanup leaves them unchanged."));
    else if (!k->SONY)
        t = T("Kacheln gelöschter Einträge können im PS5-Menü sichtbar bleiben. PS5 Cleanup lässt sie unverändert.",
              "Tiles of deleted entries can stay visible in the PS5 menu. PS5 Cleanup leaves them unchanged.");
    /* NEU 1.0.8 (PS5-Test 07.11.2026 15:55: Sony lehnte drei PS4-Spiele ab, hier stand trotzdem "Einbindung ... nicht eindeutig"): in
     * UNVERAENDERT landet alles, was unverändert blieb, aus jedem Grund (Sony lehnt ab, unklare Einbindung, Spielstand, Kachel bleibt) -
     * den Grund nennt die Zeile des Eintrags im Protokoll */
    if (k->UNVERAENDERT.n > 0)
        t = VERB(a, t, t[0] ? " " : "", T("Nicht gelöscht (den Grund siehst du jeweils beim Eintrag): ", "Not deleted (the reason is shown at each entry): "),
                 sl_join(a, &k->UNVERAENDERT, ", "), ".");
    /* NEU 1.9 (#2409, 1.7: Need for Speed Heat - Sony löschte nach 5 Minuten noch, "teilweise" + Bitte ums Protokoll): ging nur etwas
     * nicht ganz weg (auch ohne unveränderte Einträge - darum vor dem "return \"\""), weil Sony ein großes Spiel noch im Hintergrund löscht, und blieb sonst nur, was an diesem Spiel hängt - kein Fehler */
    if (k->GEISTER.n == 0 && k->TEIL_SONY > 0 && k->LETZT_FT == k->TEIL_SONY && k->UNV_FOLGE + k->UNV_ABH == k->UNVERAENDERT.n && k->UNV_P4M == 0)
        return VERB(a, t, t[0] ? " " : "", T("Das ist kein Fehler: Sony löscht große Spiele noch im Hintergrund weiter. In ein paar Minuten noch einmal nachschauen und löschen, was dann noch übrig ist.",
                                         "This is not an error: Sony is still deleting large games in the background. Scan again in a few minutes and delete whatever is still left."));
    if (!t[0]) return "";
    /* NEU 1.8 (#1637, PS5-Test 12.12.2026): blieb alles nur, weil ps4mount sich wegen der laufenden App weigert - kein Fehler, den Weg nennen */
    /* Prüfung 678 (P3-1): "kein Fehler" nur, wenn im Lauf nichts anderes scheiterte (Fehler, Teilweise) - sonst bleibt die Bitte ums Protokoll */
    if (k->GEISTER.n == 0 && k->LETZT_FT == 0 && k->UNV_P4M > 0 && k->UNV_P4M + k->UNV_FOLGE == k->UNVERAENDERT.n)
        return VERB(a, t, T(" Das ist kein Fehler: ps4mount hält PS5 Cleanup als App für ein offenes Spiel und lässt sich darum nicht anhalten. So geht es: PS5 Cleanup schließen, ps4mount auf seiner Webseite (Kachel PS4Mount oder Browser, Port 8770) mit „Stop (before rest mode)“ anhalten, PS5 Cleanup wieder öffnen und noch einmal löschen.",
                            " This is not an error: ps4mount takes PS5 Cleanup running as an app for an open game and therefore won't stop. How to do it: close PS5 Cleanup, stop ps4mount on its web page (PS4Mount tile or browser, port 8770) with “Stop (before rest mode)”, open PS5 Cleanup again and delete once more."));
    /* NEU 1.9 (PS5-Test 15.12.2026): blieben nur Bilder und Videos, weil die App nicht offen war - kein Fehler, den Weg nennen */
    /* NEU 1.9 (#2018): dasselbe für Spielstände, deren Spiel noch offen war - beides zusammen: beide Sätze */
    /* NEU 2.1 (E-0101-02): dazu, was anders ist, als die PS5 es anlegt - samt dem, was nur daran hängt (UNV_ABH) */
    const int kein = k->UNV_MED + k->UNV_SSO + k->UNV_ANDERS;
    if (k->GEISTER.n == 0 && k->LETZT_FT == 0 && kein > 0 && kein + k->UNV_FOLGE + (k->UNV_ANDERS > 0 ? k->UNV_ABH : 0) == k->UNVERAENDERT.n) {
        if (k->UNV_SSO > 0)
            t = VERB(a, t, T(" Das ist kein Fehler: Ein Spielstand lässt sich nicht löschen, solange sein Spiel offen ist (auch im Hintergrund). So geht es: das Spiel schließen und noch einmal löschen.",
                             " This is not an error: saved data cannot be deleted while its game is open (even in the background). How to do it: close the game and delete once more."));
        if (k->UNV_MED > 0)
            t = VERB(a, t, T(" Das ist kein Fehler: Bilder und Videos löscht Sonys Dienst nur, solange die PS5-Cleanup-App offen ist. So geht es: PS5 Cleanup über die Kachel öffnen und noch einmal löschen.",
                             " This is not an error: Sony's service deletes pictures and videos only while the PS5 Cleanup app is open. How to do it: open PS5 Cleanup from its tile and delete once more."));
        if (k->UNV_ANDERS > 0)
            t = VERB(a, t, T(" Das ist kein Fehler: Hier ist etwas anders, als PS5 Cleanup es von der PS5 kennt – zum Beispiel, weil ein anderes Programm etwas verändert hat. PS5 Cleanup lässt es bewusst in Ruhe, damit nichts kaputtgeht.",
                             " This is not an error: something here differs from what PS5 Cleanup knows from the PS5 – for example because another program changed it. PS5 Cleanup deliberately leaves it alone so that nothing breaks."));
        return t;
    }
    /* NEU 1.8 (#1468): blieb alles nur wegen ShadowMount unverändert, ist das kein Fehler - sagen, was zu tun ist, statt ums Protokoll zu bitten */
    if (k->GEISTER.n == 0 && k->LETZT_FT == 0 && k->UNV_SM > 0 && k->UNV_SM + k->UNV_FOLGE == k->UNVERAENDERT.n)
        return VERB(a, t, k->SM_SICHER_AUS
            ? T(" Das ist kein Fehler: Diese Einträge könnten gerade eingebunden sein, darum hat PS5 Cleanup sie zur Sicherheit nicht angefasst. PS5 neu starten, ShadowMount und Kraken Mount nicht laden, dann noch einmal löschen.",
                " This is not an error: these entries could be mounted right now, so PS5 Cleanup left them alone to be safe. Restart the PS5, don't load ShadowMount or Kraken Mount, then delete again.")
            : T(" Das ist kein Fehler: ShadowMount hat nicht rechtzeitig bestätigt, dass es angehalten ist, darum hat PS5 Cleanup alles, was ShadowMount betrifft, zur Sicherheit nicht angefasst. PS5 neu starten, ShadowMount nicht laden, dann noch einmal löschen.",
                " This is not an error: ShadowMount did not confirm in time that it had stopped, so PS5 Cleanup left everything that concerns ShadowMount alone to be safe. Restart the PS5, don't load ShadowMount, then delete again."));
    /* NEU 2.1 (F-125, #3735, #4044): blieb alles nur, weil Sonys Dienst nicht geantwortet hat - sagen, woran es oft liegt und was zu tun ist, statt ums Protokoll zu bitten */
    if (k->GEISTER.n == 0 && k->LETZT_FT == 0 && k->UNV_ANGEN == 0 && k->UNV_STILL > 0 && k->UNV_STILL + k->UNV_FOLGE + k->UNV_ABH == k->UNVERAENDERT.n)
        return VERB(a, t, T(" Sonys Dienst hat nicht geantwortet, darum ist hier nichts gelöscht. Oft ist er nur beschäftigt, zum Beispiel während Kraken Mount Spiele anmeldet. Warte ein paar Minuten und lösche noch einmal. Hilft das nicht, starte die PS5 neu.",
                            " Sony's service did not answer, so nothing was deleted here. Often it is just busy, for example while Kraken Mount is registering games. Wait a few minutes and delete again. If that doesn't help, restart the PS5."));
    /* da_Chris86 02.11.2026 15:54: "Den Risikoweg mit der Datenbank gehen wir nie wieder" - kein Wort mehr zum Neuaufbau (er löscht
     * installierte PS4-Spiele); statt dessen das Protokoll an uns schicken. */
    t = VERB(a, t, T(" Bitte schick mir das Protokoll (Rückmeldung in der App oder GitHub), damit ich das beheben kann.", " Please send me the log (feedback in the app or GitHub) so I can fix this."));   /* da_Chris86 21.11.2026: kein psxtools.de - nur GitHub oder Rückmeldung */
    return t;
}
