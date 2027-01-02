/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Einträge merken.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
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
#define JB_WEBKIT "WKAL00001|WKAG00001|GGAU00001|LITE00001|HOST00014|ELNA00001"   /* 1.0.6 Fix (Recherche 30.10.2026): + WKAG00001 = Yahballon JB_AUTOLOADER, Kachel "JAILBREAK ME" */
/* NEU 2.0 (Werkszustand .102 14.23, 26.12.2026): ELNA00001 "ElNino eymenhuda's Fork v1.0.5" - ebenfalls Web-Kachel (deeplinkUri
 * http://127.0.0.1:18183/app/index.html, /user/app/ELNA00001 nur sce_sys), Daten in /data/elnino_autoloader (autoload.elf) - TOOL_ALIAS. */
/* NEU 2.0 (B14, .24 25.12.2026): HOST00014 "PS5 14.xx JB" = ElNino-Host von Edigax (github.com/Edigax/ps5-14xx-host), Web-Kachel
 * (deeplinkUri 127.0.0.1:18184) wie LiteJB; seine Daten liegen in /data/elnino_autoloader (autoload.elf) - TOOL_ALIAS. kstuff ist nicht dabei. */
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
/* NEU 1.3 (da_Chris86 21.11.2026: "als JB einstieg berücksichtigen?", "der JB-Einstieg ist immer noch nicht da"): WK Store (X-F1REBALL-X/wk-store,
 * Quellcode gelesen, auf da_Chris86s PS5 nachgesehen) macht aus der PS-Store-Kachel den Jailbreak-Start. Die Kachel selbst und Sonys Datenbank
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
    if (f->JbName) return f->JbName;   /* NEU 2.0 (Punkt 9 c): Name aus der Kachel (ElNino) */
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
            const char *nm = f->JbName ? f->JbName : kern_jb_weg(p);   /* NEU 2.0 (Punkt 9 c) */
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
    /* NEU 1.0.8 (F7, da_Chris86s Bilder vom 04.11.2026): die Karte passt zur Liste - der Browserspeicher steht unter "Jailbreak", also auch
     * hier (als "möglich", sicher erkennen lässt es sich nicht); die Disc hat keinen Eintrag, darum "nichts zu löschen" */
    if (browser && !k->JB_ELNINO) sl_add(a, &namen, T("WebKit im Browser (möglich)", "WebKit in the browser (possible)"));   /* NEU 2.0: mit ElNino-Kachel steht dort ElNino */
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
/* NEU 2.0 (Prüfung 741 P2-2): hat das Spiel genau einen nicht gesperrten Eintrag mit seiner Kachel (Block-Kopf)? Nur dann gehören ihm die Store-Bilder */
static bool store_kopf_eindeutig(kern *k, const char *x)
{
    int n = 0;
    /* Prüfung 742 (P2-1): nur Köpfe in Spiele/Apps (wie ist_block_kopf) - "Reste: <Spiel>" (Kachel-Infos ohne App-Ordner) trägt auch eine KachelId */
    for (int i = 0; i < k->bau.n; i++) { const eintrag *f = k->bau.e[i]; if (f->KachelId && !strcmp(f->KachelId, x) && !f->Gesperrt && (f->Kat == 1 || f->Kat == 6)) n++; }
    return n == 1;
}
static bool ordner_leer(kern *k, const char *p)
{
    volatile bool leer = false; const int ausgelassen = k->S->ausgelassen;
    VERSUCHE { const dliste *d = s_liste(k->S, p, true); leer = d && d->n == 0 && k->S->ausgelassen == ausgelassen; }   /* 2.1 (Prüfung 812): NULL = gerade nicht da (Laufwerk ausgehängt), das ist nicht leer */
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); leer = false; } ENDE_VERSUCHE;
    return leer;
}
/* E-2912-07: ist von einem Titel noch etwas da? 2 = installiert (App-Ordner und Kachel-Infos), 1 = nur noch Aufnahmen, 0 = nichts (dann bleiben seine
 * kleinen Reste zusammen in einer Zeile unter Sonstiges). app: steht er in einer der Listen der App-Ordner */
static bool da_ruhig(kern *k, const char *p);
static int titel_spur(kern *k, const char *x, bool app)
{
    if (app && (da_ruhig(k, VERB(A, "/user/appmeta/", x)) || da_ruhig(k, VERB(A, SYS_META "/", x)) || mt_hat(&k->APPDB, x))) return 2;
    const char *o[2] = { "/user/av_contents/photo/NPXS40087/", "/user/av_contents/video/NPXS40087/" };
    for (int i = 0; i < 2; i++) if (da_ruhig(k, VERB(A, o[i], x))) return 1;
    return 0;
}
/* ein kleiner Rest eines Titels als eigener Eintrag: bei einem installierten geht er mit ihm mit (MitApp 1 wie der Web-Zwischenspeicher), sonst steht er
 * unter "Reste" in seiner Kachel (kern_reiter.c rz_rest_titel) */
static void merke_titel_rest(kern *k, const sliste *l, const char *was, const char *x, int spur, const char *achtung)
{
    int vn = k->bau.n;
    MERKE(k, l, 5, VERB(A, was, ": ", mit_name(k, x)), 0, .achtung = achtung);
    if (spur == 2 && k->bau.n == vn + 1) ((eintrag *)k->bau.e[vn])->MitApp = 1;
}
/* NEU 2.0 (Arbeitsplan Punkt 9 f), 2.1 (F-081): leerer Spielordner, den Sony beim Deinstallieren stehen ließ. Sonys Titel-Liste muss ganz gelesen sein und ihn
 * nicht führen (auch nicht mit laufender Installation), und die Bibliothek darf ihn nicht als installiert nennen. Der Aufrufer prüft: keine Kachel-Infos, der
 * Ordner überall leer. Was sonst noch von dem Titel daliegt, ändert daran nichts (bis 2.0 schon). */
static bool sony_fuehrt_nicht(kern *k, const char *x)
{
    return k->APPDB.n > 0 && !k->APPDB_FEHLER && !mt_hat(&k->APPDB, x) && kern_bibliothek_stand(k, x) != 1;
}
/* der leere Ordner als Rest (b: "" intern, M2, USB_ERW), dazu, was daneben ebenso leer ist */
static void merke_leeren_spielordner(kern *k, const char *b, const char *x, const sliste *patches, const sliste *addconts, const sliste *dlcInfos, mtab *benutzt)
{
    const char *t = app_titel(k, x);
    if (t[0] == 0) t = titel_sonst(k, x);
    sliste l = L1(A, VERB(A, b, "/user/app/", x));
    const char *mit[3] = { h_hat(patches, x) ? VERB(A, b, "/user/patch/", x) : NULL, h_hat(addconts, x) ? VERB(A, b, "/user/addcont/", x) : NULL, h_hat(dlcInfos, x) ? VERB(A, "/user/appmeta/addcont/", x) : NULL };
    for (int q = 0; q < 3; q++) if (mit[q] && !mt_hat(benutzt, mit[q]) && ordner_leer(k, mit[q])) { mt_setze(A, benutzt, mit[q], (void *)1); sl_add(A, &l, mit[q]); }
    {   /* E-2912-07 (.44: Horizon Forbidden West CUSA24705): sein leerer Ordner bei den Infos zu USB-Platten ist derselbe Rest */
        const char *u = VERB(A, SYS_META "/external/", x), *w = VERB(A, "/user/appmeta/external/", x);
        if (!mt_hat(benutzt, u) && da_ruhig(k, u) && ordner_leer(k, u) && !da_ruhig(k, w)) { mt_setze(A, benutzt, u, (void *)1); sl_add(A, &l, u); }
    }
    MERKE(k, &l, 5, VERB(A, T("Reste: leerer Spielordner von ", "Leftovers: empty game folder of "), t, " (", x,
                         T(") – Sony hat ihn beim Deinstallieren stehen lassen", ") – Sony left it behind when uninstalling")), 0);
    if (k->MERKE_OK) ((eintrag *)k->bau.e[k->bau.n - 1])->NurLeer = true;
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

/* NEU 2.1 (Prüfung 817 P2-2): der Ordner, den der Nutzer selbst auf die PS5 kopiert hat und aus dem Playden das Spiel spielt ("Play from the drop folder"). Er geht mit dem Spiel
 * weg, lässt sich aber einzeln behalten: Playden lässt ihn beim eigenen "Remove" auch liegen (import_store.h), und neu herunterladen kann man ihn nicht */
bool kern_pl_eigener_ordner(const eintrag *f)
{
    return f->PlSpiel && f->PlImport && f->Pfade.n > 0 && (strstr(f->Pfade.e[0], "/playden-import/") != NULL || strstr(f->Pfade.e[0], "/playden/import/") != NULL);
}
/* gehört f zu einem selbst importierten Playden-Spiel (F-135)? */
bool kern_pl_importiert(kern *k, const eintrag *f)
{
    if (f->PlSpiel) for (int i = 0; i < k->Funde.n; i++) { const eintrag *x = k->Funde.e[i]; if (x->PlImport && x->PlSpiel && !strcmp(x->PlSpiel, f->PlSpiel)) return true; }
    return false;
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
        /* NEU 1.3 (da_Chris86 21.11.2026 16:02: "es soll alles weg, was mit irgendeinem Spiel oder App zu tun hat"): Daten je App im Block der
         * App (Web-Zwischenspeicher, ps4mount-Daten) gehen mit, sobald die App selbst gewählt ist - auch ohne den Haken am ganzen Block */
        /* Prüfung 639 (P1): nie auf einem Speicher, den die vollständige Bereinigung behält ("M.2 behalten") - wie bei Playden unten */
        if (f->MitApp && f->PlBleibt && !f->PlSpiel && (f->Wahl || !f->ToolKachel || !f->ToolKachel->Wahl)) f->PlBleibt = false;   /* NEU 2.1: behalten gilt nur, solange die App gewählt ist und diese Zeile nicht */
        if (f->MitApp && !f->PlBleibt && f->ToolKachel && f->ToolKachel->Wahl && !f->ToolKachel->Gesperrt && !f->Gesperrt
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
        /* Prüfung 817 P2-2: "Ordner behalten" gilt nur, solange der Rest des Spiels gewählt ist und der Ordner nicht */
        for (int i = 0; i < k->Funde.n; i++) { eintrag *f = k->Funde.e[i]; if (f->PlBleibt && f->PlSpiel && (f->Wahl || !mt_hat(&pl, f->PlSpiel))) f->PlBleibt = false; }
        for (int i = 0; i < k->Funde.n; i++) {
            eintrag *f = k->Funde.e[i];
            if (f->Wahl || !f->PlSpiel || f->PlBleibt || f->Gesperrt || f->NurEinzeln || f->Ort == ORT_USB_LAUFWERK || !mt_hat(&pl, f->PlSpiel)) continue;
            if (f->Ort >= 0 && f->Ort < 31 && (k->PL_BEHALTEN & (1 << f->Ort))) continue;   /* die vollständige Bereinigung behält diesen Speicher */
            f->Wahl = true;
        }
    }
    kern_bp_freigeben(k);   /* NEU 1.8 (Trockenlauf 10.12.2026): ein Backport geht mit, wenn sein Spiel ganz weggeht */
    kern_ps4tr_mitnehmen(k);   /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026): PS4-Trophäen eines Kontos nur zusammen */
}

