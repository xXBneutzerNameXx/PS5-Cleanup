/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_sicherung.c - NEU 1.9 (16.12.2026, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md, Bauplan Schritt A): Sichern und
 * Wiederherstellen - nur Rechnen auf Daten im Speicher, kein Dateizugriff (den machen Zugriffsschicht und Ablauf).
 *
 *   - welche Einträge der Suche gesichert werden können (kern_sicherung_sicherbar)
 *   - woran ein Eintrag in Sicherung und auf der Konsole wiedererkannt wird (kern_sicherung_schluessel)
 *   - die Inhaltsliste der Sicherung inhalt.json schreiben und lesen (kern_sicherung_json / kern_sicherung_lesen)
 *   - Abgleich je Eintrag: fehlt auf der Konsole / gleich / auf der Konsole neuer / anders (kern_sicherung_zustand)
 *
 * da_Chris86s Vorgaben (16.12.2026): gesichert wird alles außer Spielen und Jailbreak - Jailbreak nur, wenn der Nutzer ihn anhakt
 * (dann auch das Spiel eines Jailbreak-Einstiegs, es steht im Bereich Jailbreak). Eine Sicherung je Konsole und Konto, die mitwächst;
 * je Eintrag bleiben der neueste Stand und der davor. Neueres auf der Konsole wird nie still überschrieben.
 */
#include "kern.h"
#include "cJSON.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define SI_FORMAT 2   /* 1.9 (19.12.2026): 2 = Dateien je Stand als Zeilen-Text ("dateien_z"); 1 wird weiter gelesen */
/* FESTE REGEL (da_Chris86 23.12.2026: "jede Version ab 1.9 kompatibel"): jede spätere Version liest ALLE bisherigen Formate (1, 2, ...) und holt
 * daraus zurück - Prüfstein ist die echte 1.9-Sicherung in test/echt/vorlage_sicherung_1.9 (test_sicherung.c, lauf_sicherung.sh). Was eine
 * ältere Version nicht verstehen würde (neuer Bereich, neues Pflichtfeld, anderer Aufbau), bekommt eine NEUE Formatnummer - die ältere Version
 * sagt dann "bitte aktualisieren" und fasst die Sicherung nicht an (überschreibt sie auch beim Sichern nicht). */

/* Bereich 1 (Spiele) nie; 2 Spielstände, 3 Trophäen, 4 Bilder & Videos, 5 Sonstiges, 6 Apps immer; 7 Jailbreak nur auf Wunsch.
 * Was schon auf einem USB-Laufwerk oder dem erweiterten Speicher liegt, muss nicht gesichert werden ("Alles bereinigen" löscht dort nie etwas -
 * seit da_Chris86 20.12.2026 19:16 auch auf dem erweiterten Speicher nicht; nur die M.2 kann mit geleert werden).
 * Was PS5 Cleanup nie löschen darf (Selbstschutz), wird auch nicht gesichert - es bleibt ja. */
/* NEU 1.9 (da_Chris86 19.12.2026 07:42: "das Spiele nicht gespeichert werden, aber dort Apps oder Homebrews sind, ist ein Problem"): die PS5
 * führt viele Homebrew-Apps unter Spiele (Kategorie Spiel). Gesichert wird dort, was zu Homebrew gehört: ihre Daten-Ordner (Einstellungen,
 * Spielstände der App) und ihr Programm-Ordner in /data/homebrew (ShadowMount trägt die Kachel danach selbst wieder ein). Spiele selbst
 * (installiert, Abbild, PKG, Update, Zusatzinhalt) und was nur mit ihnen kommt und geht (ps4mount-Daten, Web-Zwischenspeicher) bleiben draußen.
 * Ein Spiel-Abzug in /data/homebrew (Ordner wie bei Homebrew) hat Sonys NP-Bindung sce_sys/npbind.dat (Trophäen, Konto) - Homebrew nicht;
 * Lässt sich das nicht sicher feststellen (Lesefehler), wird nicht geraten: nicht sichern. Keine Größengrenze (da_Chris86 19.12.2026 18:47:
 * "auch wenn eine App 5 Gigabyte groß ist, dann tun wir sie halt eben sichern" - die 4-GB-Grenze vom Morgen war eine eigene Annahme von
 * Claude); was nicht passt, merkt das Sichern selbst (Platz auf dem Ziel, Fehler je Datei im Protokoll). */
/* NEU 1.9 (Härtetest .102 19.12.2026: 91 Spiel-Homebrews wurden beim Sichern still nicht angeboten): warum nicht - fürs Protokoll */
static const char *SI_GRUND = NULL;
static bool si_nein(const char *g) { SI_GRUND = g; return false; }
const char *kern_sicherung_grund(void) { return SI_GRUND ? SI_GRUND : ""; }
static bool spiele_teil_sicherbar(kern *k, const eintrag *f)
{
    for (int i = 0; i < f->PfadeBasis.n; i++) {
        const char *p = f->PfadeBasis.e[i];
        if (!strncmp(p, "/system_data/", 13) || !strcmp(p, "/user/data/ps4mount") || !strncmp(p, "/user/data/ps4mount/", 20)) return si_nein(TP("Systembereich oder ps4mount", "system area or ps4mount"));
    }
    if (f->Art == ART_TOOL_DATEN || f->Art == ART_TOOL_DATEN_WICHTIG || f->Art == ART_APP_DATEN) return true;
    if (f->Art != ART_SM_DATEI || f->PfadeBasis.n != 1) return si_nein(TP("keine Spieldatei mit genau einem Ordner", "not a game file with exactly one folder"));
    /* 1.9 (da_Chris86 20.12.2026 19:28: "was nützt es, wenn wir die Spielekacheln sichern, aber das eigentliche Spiel liegen bleibt"): der Starter
     * eines Playden-Spiels gehört zum Spiel (Beleg aus dem Ordner, kern_suche.c) - Spiele und was nur ihretwegen da ist, werden nicht gesichert;
     * Playden legt Starter und Kachel beim neuen Herunterladen selbst wieder an */
    if (f->PlaydenStarter) return si_nein(TP("Starter eines Playden-Spiels - kommt mit dem Spiel über Playden wieder", "launcher of a Playden game - comes back with the game via Playden"));
    const char *p = f->PfadeBasis.e[0];
    /* Prüfung 699 P3-9: die Orte, an denen ShadowMount Homebrew-Ordner sucht - nur intern (zurückgeholt wird nur dorthin) */
    if (!h_m(p, "^/user/data/(?:homebrew/(?:backports/)?|etaHEN/games/)[^/]+$") || h_m(p, "^/user/data/homebrew/backports$"))
        return si_nein(TP("nicht unter /user/data/homebrew bzw. etaHEN/games", "not under /user/data/homebrew or etaHEN/games"));
    if (!k || !k->S || !k->S->z) return si_nein(TP("keine Zugriffsschicht", "no access layer"));
    antwort r = k->S->z->befehl(k->S->z, k->a, BEF_STAT_FRAGE, p);
    char art = 0;
    if (!(r.code == 200 && r.text && sscanf(r.text, "200 %c", &art) == 1 && art == 'd'))   /* ein Ordner, kein Abbild */
        return si_nein(r.code == 200 ? TP("kein Ordner (Abbild)", "not a folder (image)") : TP("Ordner nicht abfragbar", "folder cannot be queried"));
    /* Prüfung 699 P2-6: NP-Bindung von PS4 (sce_sys/npbind.dat) UND PS5 (sce_sys/trophy2/npbind.dat, sce_sys/uds/npbind.dat) - jede muss
     * sicher fehlen (550); jede andere Antwort (Lesefehler) heißt: nicht raten, nicht sichern */
    static const char *const nb[3] = { "/sce_sys/npbind.dat", "/sce_sys/trophy2/npbind.dat", "/sce_sys/uds/npbind.dat" };
    for (int i = 0; i < 3; i++) {
        int c = k->S->z->befehl(k->S->z, k->a, BEF_STAT_FRAGE, VERB(k->a, p, nb[i])).code;
        if (c != 550) return si_nein(c == 200 ? TP("Spiel mit Sony-Kontobindung (npbind.dat)", "game bound to a Sony account (npbind.dat)") : TP("npbind.dat nicht sicher abfragbar", "npbind.dat cannot be checked reliably"));
    }
    return true;                                                                                  /* keine NP-Bindung: Homebrew */
}

/* NEU 1.9 (da_Chris86 22.12.2026 18:32: "glaubst du es ist sinnvoll cleanup zu sichern? eher nicht"): PS5 Cleanup selbst wird nicht gesichert -
 * zum Zurückholen läuft es ja schon, und eine gesicherte ältere Fassung würde nur eine neuere überschreiben. Erkannt am Block der eigenen
 * Kachel (PSCL0000x) bzw. an der Programmdatei ps5cleanup*.elf - auch für Teile im Block (Begleit/ToolKachel). */
bool kern_sicherung_cleanup_pfad(const char *p)   /* Prüfung 723 (P3): auch fürs Zurückholen älterer Sicherungen */
{
    if (!p) return false;
    if (h_m(p, "^/(?:user/app|user/appmeta|system_data/priv/appmeta|system_data/httpcache/nobackup)/PSCL0000[12](?:/|$)")) return true;
    if (h_m(p, "(?i)/ps5cleanup[^/]*\\.elf$")) return true;
    /* Prüfung 724 (P2): die Kopie im Payload Manager ist ein Ordner (repo/ps5cleanup@<Quelle>, local/ps5cleanup) - samt Inhalt */
    if (h_m(p, "(?i)^/user/data/pldmgr/payloads/(?:repo|local)/ps5cleanup(?:@[^/]*)?(?:/|$)")) return true;
    return h_m(p, "^/user/data/homebrew/LIESMICH\\.txt$");   /* die Anleitung aus dem App-Paket (app_zip.py legt sie neben PSCL00001) */
}
static bool ist_cleanup(const eintrag *f)
{
    for (int s = 0; f && s < 8; s++) {
        for (int i = 0; i < f->PfadeBasis.n; i++) if (kern_sicherung_cleanup_pfad(f->PfadeBasis.e[i])) return true;
        f = f->ToolKachel ? f->ToolKachel : f->Begleit;
    }
    return false;
}
bool kern_sicherung_sicherbar(kern *k, const eintrag *f, bool mit_jailbreak)
{
    SI_GRUND = NULL;   /* Prüfung 704 P3-1: vor jedem frühen Ausstieg - sonst stand der Grund des vorigen Eintrags da */
    if (!f || f->PfadeBasis.n == 0) return false;
    if (f->Kat < 1 || f->Kat > KAT_ANZ) return false;
    if (f->Kat == 7 && !mit_jailbreak) return false;
    if (f->Ort == ORT_ERW || f->Ort == ORT_USB_LAUFWERK) return false;
    if (f->PlNurListe) return false;   /* nur ein Eintrag in Playdens Liste, keine Datei */
    if (ist_cleanup(f)) return si_nein(TP("PS5 Cleanup selbst", "PS5 Cleanup itself"));   /* NEU 1.9 (22.12.2026) */
    /* NEU 1.9 (da_Chris86 22.12.2026 19:06, .102: "Zwischenspeicher von Homebrew-Programmen" stand vorangehakt beim Sichern): was ohne Verlust
     * weggehen kann (grüne Ampel: Zwischenspeicher, Fehlerberichte), legt die PS5 bzw. das Programm selbst neu an - nichts zu sichern */
    /* Prüfung 723 (P1): nicht die Trophäen - eine Trophäen-Liste ist grün (kommt beim Spielstart wieder), gehört aber zum Fortschritt und
     * muss mit ihm zurückkommen (ablauf_sichern.c: "fehlt die Liste, kommt sie mit") */
    if (f->Kat != 3 && kern_ampel(f) == AMPEL_GRUEN) return si_nein(TP("geht ohne Verlust weg (Zwischenspeicher)", "nothing is lost (cache)"));
    /* NEU 1.9 (da_Chris86 22.12.2026 19:00, .102: "PS5SXHelper.lock" zum Sichern angeboten): Sperr- und Prozessdateien gibt es nur, solange
     * ein Programm läuft - zurückgeholt würde das Programm glauben, es liefe schon */
    {
        bool sperr = f->PfadeBasis.n > 0;
        for (int i = 0; i < f->PfadeBasis.n && sperr; i++) sperr = h_m(f->PfadeBasis.e[i], "(?i)\\.(lock|pid)$");
        if (sperr) return si_nein(TP("Sperrdatei eines laufenden Programms", "lock file of a running program"));
    }
    /* NEU 1.9 (Prüfung 701 P3-9): reine Reste in Sonys Systembereichen (/system_ex: nexHEN-Symbole; /system_data: Kraken-/ps4mount-Reste,
     * Web-Zwischenspeicher) lassen sich nie zurückholen (zugriff_sicherung_zurueck_ok) - sie dürfen nicht als "gesichert" zählen. Echte Apps
     * haben immer auch /user/app-Pfade und fallen damit nicht hierunter. */
    {
        bool nur_system = f->PfadeBasis.n > 0;
        for (int i = 0; i < f->PfadeBasis.n && nur_system; i++)
            nur_system = !strncmp(f->PfadeBasis.e[i], "/system_ex/", 11) || !strncmp(f->PfadeBasis.e[i], "/system_data/", 13);
        if (nur_system) return false;
    }
    /* E-2912-02 (da_Chris86 29.12.2026 16:35: "Der soll sichern und sich nach der Sicherung nicht fragen: Ey, wieso geht das nicht?"): was beim
     * Zurückholen nie angeboten wird (ablauf_sichern.c kommt_zurueck, zaehler_ohne_spiel), wird auch nicht gesichert - im Durchlauf mit der echten
     * .44 zählten 33 von 117 Einträgen als "gesichert", die nie zurückkommen: leere Aufnahmen-Ordner, Store-Bildercache, Gesamtzähler ohne PS4-Spiel */
    if (f->OhneDatei || f->NurLeer) return si_nein(TP("leerer Ordner", "empty folder"));
    {
        /* Spiele: spiele_teil_sicherbar. Prüfung 776 P3-1: eigene Ordner auf der M.2 wie in 1.9 - die Kopie in der Sicherung ist vor "M.2 leeren"
         * die einzige; zurück bringt PS5 Cleanup sie bisher nicht (Entscheidung D-11) */
        bool nie = f->Kat != 1 && f->Ort != ORT_M2;
        for (int i = 0; i < f->PfadeBasis.n && nie; i++) nie = !zugriff_sicherung_zurueck_ok(f->PfadeBasis.e[i]) && strncmp(f->PfadeBasis.e[i], "/user/app/", 10) != 0;
        if (nie) return si_nein(TP("legt die PS5 selbst an oder lässt sich nicht zurückholen", "the PS5 creates it itself or it cannot be restored"));
        const char *z = f->PfadeBasis.n == 1 ? strstr(f->PfadeBasis.e[0], "/trophy/data/sce_trop") : NULL;
        if (z && z - f->PfadeBasis.e[0] == 19 && k) {   /* /user/home/<8> */
            bool spiel = false;
            for (int i = 0; i < k->Funde.n && !spiel; i++) { const eintrag *g = k->Funde.e[i]; for (int j = 0; j < g->PfadeBasis.n && !spiel; j++) spiel = !strncmp(g->PfadeBasis.e[j], f->PfadeBasis.e[0], 19) && !strncmp(g->PfadeBasis.e[j] + 19, "/trophy/data/NPWR", 17); }
            if (!spiel) return si_nein(TP("Gesamtzähler ohne PS4-Spiel", "trophy totals without a PS4 game"));
        }
    }
    for (int i = 0; i < f->PfadeBasis.n; i++)
        if (k && kern_selbstschutz_gesperrt(k, f->PfadeBasis.e[i])) return false;
    if (f->Kat == 1 && !spiele_teil_sicherbar(k, f)) return false;
    /* 1.9 (Konsolentest .102 19.12.2026: "FPS-Monitor-Panel - Kachel" stand als zurückgeholt da, kam aber nicht wieder): eine Kachel, die nur
     * aus /user/app/<Kennung> und den appmeta-Ordnern besteht und keine app.pkg hat (Tool- und ShadowMount-Kacheln), trägt das Programm
     * selbst bei Sony ein - Dateien zurückzukopieren bringt sie nicht wieder. Gesichert wird, was sie zurückbringt (Daten, Programmdatei, Spieldatei). */
    bool nur_kachel = f->PfadeBasis.n > 0;
    for (int i = 0; i < f->PfadeBasis.n && nur_kachel; i++)
        nur_kachel = !strncmp(f->PfadeBasis.e[i], "/user/app/", 10) || !strncmp(f->PfadeBasis.e[i], "/user/appmeta/", 14)
                  || !strncmp(f->PfadeBasis.e[i], "/system_data/priv/appmeta/", 26);   /* Sonys zweite Kopie der Kachel-Daten */
    if (nur_kachel) {
        if (f->Art == ART_SM_KACHEL) return false;
        bool pkg = false;
        for (int i = 0; i < f->PfadeBasis.n && !pkg && k && k->S && k->S->z; i++) {   /* Prüfung 698 (P1): Frage an die Zugriffsschicht - wirft nie (s_liste warf bei Abbruch im Hauptfaden) */
            const char *p = f->PfadeBasis.e[i];
            if (strncmp(p, "/user/app/", 10) || strchr(p + 10, '/')) continue;
            antwort r = k->S->z->befehl(k->S->z, k->a, BEF_STAT_FRAGE, VERB(k->a, p, "/app.pkg"));
            char art = 0;
            pkg = r.code == 200 && r.text && sscanf(r.text, "200 %c", &art) == 1 && art == 'f';
        }
        /* da_Chris86 20.12.2026: fehlende Kacheln wirken wie ein misslungenes Zurückholen - Tool-Kacheln kommen mit und werden beim
         * Zurückholen bei Sony eingetragen (BEF_KACHEL_EINTRAGEN); ShadowMount-Kacheln trägt ShadowMount selbst ein (oben) */
        if (!pkg && f->Art != ART_TOOL_KACHEL) return false;
    }
    return true;
}

/* NEU 1.9 (Schritt C3): die Sicherung selbst - nie löschen, nie sichern (auch nicht bei "Alles bereinigen" mit "M.2 leeren") */
bool kern_sicherung_pfad(const char *p)
{
    if (!p || strncmp(p, "/mnt/", 5) != 0) return false;
    const char *r = p + 5;
    if (!strncmp(r, "usb", 3) || !strncmp(r, "ext", 3)) r += 3; else return false;
    if (*r < '0' || *r > '9') return false;
    while (*r >= '0' && *r <= '9') r++;
    static const char w[] = "/PS5-Cleanup-Sicherung";
    if (strncmp(r, w, sizeof w - 1) != 0) return false;
    r += sizeof w - 1;
    return *r == 0 || *r == '/';
}
static int pfad_vgl(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

/* Bereich + die Pfade des Eintrags (sortiert) - auf derselben Konsole und demselben Konto stabil, unabhängig von Sprache und Namen */
const char *kern_sicherung_schluessel(arena *a, const eintrag *f)
{
    sliste l = sl_kopie(a, &f->PfadeBasis);
    if (l.n > 1) qsort(l.e, (size_t)l.n, sizeof(char *), pfad_vgl);
    char kz[8]; snprintf(kz, sizeof kz, "%d:", f->Kat);
    return VERB(a, kz, sl_join(a, &l, "|"));
}

/* ---- inhalt.json ---------------------------------------------------------------------------------------------------- */

static bool sha_ok(const char *s);
/* Prüfung 710 P2-3: nur ein ganzer Pfadteil ".." oder "." ist verboten - "..name" oder "...And Justice" sind gewöhnliche Namen */
static bool segmente_ok(const char *p)
{
    for (const char *s = p; *s; ) {
        if (*s == '/') { s++; continue; }
        const char *e = strchr(s, '/'); size_t l = e ? (size_t)(e - s) : strlen(s);
        if ((l == 2 && s[0] == '.' && s[1] == '.') || (l == 1 && s[0] == '.')) return false;
        s += l;
    }
    return true;
}
/* NEU 1.9 (19.12.2026): kompakte Dateiliste - eine Zeile je Datei:
 *   pfad \t d|f \t groesse \t sha256 \t versatz \t modus \t uid \t gid \t zeit      (Ordner: groesse/sha256/versatz = "-")
 * Im Pfad werden \ Tab Zeilenumbruch und Wagenrücklauf als \\ \t \n \r geschrieben (ein Dateiname darf sie enthalten). */
typedef struct { char *p; size_t n, cap; bool kaputt; } zpuf;
static void zp_dazu(zpuf *z, const char *t, size_t l)
{
    if (z->kaputt) return;
    if (z->n + l + 1 > z->cap) { size_t c = z->cap ? z->cap * 2 : 65536; while (c < z->n + l + 1) c *= 2; char *x = realloc(z->p, c); if (!x) { z->kaputt = true; return; } z->p = x; z->cap = c; }
    memcpy(z->p + z->n, t, l); z->n += l; z->p[z->n] = 0;
}
static void zp_pfad(zpuf *z, const char *p)
{
    for (const char *s = p; *s; s++) {
        const char *e = *s == '\\' ? "\\\\" : *s == '\t' ? "\\t" : *s == '\n' ? "\\n" : *s == '\r' ? "\\r" : NULL;
        if (e) zp_dazu(z, e, 2); else zp_dazu(z, s, 1);
    }
}
static char *dateien_text(const si_stand *s)   /* malloc - NULL = kein Speicher */
{
    zpuf z = {0}; char b[200];
    for (int i = 0; i < s->dn; i++) {
        const si_datei *d = &s->d[i];
        zp_pfad(&z, d->pfad ? d->pfad : "");
        int l = d->ordner ? snprintf(b, sizeof b, "\td\t-\t-\t-\t%u\t%u\t%u\t%lld\n", d->modus, d->uid, d->gid, d->zeit)
                          : snprintf(b, sizeof b, "\tf\t%lld\t%s\t%lld\t%u\t%u\t%u\t%lld\n", d->groesse, d->sha256, d->versatz, d->modus, d->uid, d->gid, d->zeit);
        zp_dazu(&z, b, (size_t)l);
    }
    if (!z.p && !z.kaputt) zp_dazu(&z, "", 0);
    if (z.kaputt) { free(z.p); return NULL; }
    return z.p;
}
static bool zahl_feld(const char **p, long long *w)   /* Feld bis Tab/Zeilenende; "-" = 0 */
{
    const char *s = *p; bool neg = false; long long v = 0; int n = 0;
    if (*s == '-' && (s[1] == '\t' || s[1] == '\n' || !s[1])) { s++; *w = 0; *p = s; return true; }
    if (*s == '-') { neg = true; s++; }
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; if (++n > 19) return false; }
    if (!n) return false;
    *w = neg ? -v : v; *p = s; return true;
}
static bool dateien_lesen(arena *a, const char *t, si_stand *s)
{
    int n = 0; for (const char *q = t; *q; q++) if (*q == '\n') n++;
    s->d = a_hole(a, sizeof(si_datei) * (size_t)(n > 0 ? n : 1)); s->dn = 0;
    const char *p = t;
    while (*p) {
        si_datei *d = &s->d[s->dn]; memset(d, 0, sizeof *d);
        const char *e = p; size_t l = 0;
        while (*e && *e != '\t' && *e != '\n') { if (*e == '\\' && e[1]) e++; e++; l++; }
        if (*e != '\t') return false;
        char *pf = a_hole(a, l + 1); size_t k = 0;
        for (const char *x = p; x < e; x++) {
            if (*x == '\\') { x++; pf[k++] = *x == 't' ? '\t' : *x == 'n' ? '\n' : *x == 'r' ? '\r' : *x; }
            else pf[k++] = *x;
        }
        pf[k] = 0; d->pfad = pf; p = e + 1;
        if ((*p != 'd' && *p != 'f') || p[1] != '\t') return false;
        d->ordner = *p == 'd'; p += 2;
        long long g = 0, v = 0, mo = 0, u = 0, gi = 0, z = 0;
        if (!zahl_feld(&p, &g) || *p++ != '\t') return false;
        if (d->ordner) { if (*p != '-' || p[1] != '\t') return false; p += 2; }
        else { if (memchr(p, 0, 65) || p[64] != '\t') return false;   /* Prüfung 710 P3-2: nicht strlen (lief je Datei bis zum Textende) */ memcpy(d->sha256, p, 64); d->sha256[64] = 0; p += 65; }
        if (!zahl_feld(&p, &v) || *p++ != '\t') return false;
        if (!zahl_feld(&p, &mo) || *p++ != '\t' || !zahl_feld(&p, &u) || *p++ != '\t' || !zahl_feld(&p, &gi) || *p++ != '\t' || !zahl_feld(&p, &z)) return false;
        if (*p != '\n') return false;
        p++;
        d->groesse = g; d->versatz = v > 0 ? v : 0; d->modus = (unsigned)mo; d->uid = (unsigned)u; d->gid = (unsigned)gi; d->zeit = z;
        if (!d->ordner && !sha_ok(d->sha256)) return false;
        if (!d->pfad[0] || d->pfad[0] != '/' || !segmente_ok(d->pfad) || d->groesse < 0) return false;
        s->dn++;
    }
    return true;
}
static cJSON *stand_json(const si_stand *s)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "zeit", (double)s->zeit);
    cJSON_AddStringToObject(o, "ablage", s->ablage ? s->ablage : "");
    { char *t = dateien_text(s); if (!t) { cJSON_Delete(o); return NULL; } cJSON_AddStringToObject(o, "dateien_z", t); free(t); }
    if (s->zeilen) cJSON_AddStringToObject(o, "zeilen", s->zeilen);
    return o;
}

/* E-2912-09: Konten der Inhaltsliste. Die Liste kommt von einem Laufwerk und könnte verändert sein - nur genau geprüfte Werte übernehmen */
const char *(*kern_konto_kennung)(arena *a, const char *konto) = NULL;
static bool hex_genau(const char *s, size_t l) { return s && strlen(s) == l && strspn(s, "0123456789abcdef") == l; }
static bool konto_id_ok(const char *s) { return hex_genau(s, 16) && strcmp(s, "0000000000000000"); }
static bool konto_name_ok(const char *s)
{
    if (!s || !*s || strlen(s) > 64) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) if (*p < 0x20 || *p == 0x7F) return false;
    return true;
}
const si_konto *kern_sicherung_konto_daten(const si_inhalt *in, const char *nr)
{
    for (int i = 0; nr && i < in->kn; i++) if (!strcmp(in->k[i].nr, nr)) return &in->k[i];
    return NULL;
}
bool kern_sicherung_konten_merken(arena *a, si_inhalt *in)
{
    if (!kern_konto_name) return false;
    sliste nr = {0}; bool neu = false;
    for (int i = 0; i < in->n; i++) { const char *k = kern_sicherung_konto(a, &in->e[i]); if (k && !h_hat(&nr, k)) sl_add(a, &nr, k); }
    if (!nr.n) return false;
    si_konto *k = a_hole(a, sizeof(si_konto) * (size_t)(in->kn + nr.n)); int n = in->kn;
    if (n) memcpy(k, in->k, sizeof(si_konto) * (size_t)n);
    for (int i = 0; i < nr.n; i++) {
        const char *na = kern_konto_name(nr.e[i]), *id = kern_konto_kennung ? kern_konto_kennung(a, nr.e[i]) : NULL;
        if (!konto_name_ok(na)) na = NULL;
        if (!konto_id_ok(id)) id = NULL;
        if (!na && !id) continue;   /* nicht (mehr) auf dieser PS5: was in der Liste steht, bleibt */
        int x = 0; while (x < n && strcmp(k[x].nr, nr.e[i])) x++;
        if (x == n) { k[n++] = (si_konto){ nr.e[i], NULL, NULL }; }
        if (na && (!k[x].name || strcmp(k[x].name, na))) { k[x].name = a_kopie(a, na); neu = true; }
        if (id && (!k[x].id || strcmp(k[x].id, id))) { k[x].id = a_kopie(a, id); neu = true; }
    }
    in->k = k; in->kn = n;
    return neu;
}
const char *kern_konto_fernspiel(arena *a, const char *id)
{
    static const char Z[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (!konto_id_ok(id)) return NULL;
    unsigned long long v = strtoull(id, NULL, 16); unsigned char b[9] = {0}; char t[13];
    for (int i = 0; i < 8; i++) b[i] = (unsigned char)(v >> (8 * i));   /* niedrigstes Byte zuerst */
    for (int i = 0, o = 0; i < 9; i += 3) {
        unsigned x = (unsigned)b[i] << 16 | (unsigned)b[i + 1] << 8 | b[i + 2];
        for (int j = 18; j >= 0; j -= 6) t[o++] = Z[x >> j & 63];
    }
    t[11] = '='; t[12] = 0;
    return a_kopie(a, t);
}

/* Inhaltsliste als Text (cJSON, eingerückt - die Datei soll auch am PC lesbar sein). NULL = kein Speicher. */
const char *kern_sicherung_json(arena *a, const si_inhalt *in)
{
    cJSON *w = cJSON_CreateObject();
    cJSON_AddNumberToObject(w, "format", SI_FORMAT);
    cJSON_AddStringToObject(w, "programm", "PS5 Cleanup");
    cJSON_AddStringToObject(w, "version", in->version ? in->version : "");
    cJSON_AddStringToObject(w, "konsole", in->konsole ? in->konsole : "");
    cJSON_AddStringToObject(w, "konto", in->konto ? in->konto : "");
    cJSON_AddStringToObject(w, "firmware", in->firmware ? in->firmware : "");
    if (in->modell && in->modell[0]) cJSON_AddStringToObject(w, "modell", in->modell);
    if (in->kn > 0) {   /* E-2912-09: ältere Fassungen überlesen das; das Format bleibt 2 */
        cJSON *ka = cJSON_AddArrayToObject(w, "konten");
        for (int i = 0; i < in->kn; i++) {
            cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "nr", in->k[i].nr);
            if (in->k[i].name) cJSON_AddStringToObject(o, "name", in->k[i].name);
            if (in->k[i].id) cJSON_AddStringToObject(o, "account_id", in->k[i].id);
            cJSON_AddItemToArray(ka, o);
        }
    }
    cJSON *ea = cJSON_AddArrayToObject(w, "eintraege");
    for (int i = 0; i < in->n; i++) {
        const si_eintrag *e = &in->e[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "schluessel", e->schluessel ? e->schluessel : "");
        cJSON_AddNumberToObject(o, "bereich", e->kat);
        cJSON_AddStringToObject(o, "block", e->block ? e->block : "");
        cJSON_AddStringToObject(o, "text", e->text ? e->text : "");
        if (e->jailbreak) cJSON_AddTrueToObject(o, "jailbreak");
        if (e->ps4tr) cJSON_AddStringToObject(o, "ps4_trophaeen", e->ps4tr);
        cJSON *st = cJSON_AddArrayToObject(o, "staende");
        for (int s = 0; s < e->sn && s < 2; s++) { cJSON *x = stand_json(&e->s[s]); if (!x) { cJSON_Delete(o); cJSON_Delete(w); return NULL; } cJSON_AddItemToArray(st, x); }
        cJSON_AddItemToArray(ea, o);
    }
    char *t = cJSON_Print(w);
    cJSON_Delete(w);
    if (!t) return NULL;
    const char *r = a_kopie(a, t);
    cJSON_free(t);
    return r;
}

static const char *js(arena *a, const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsString(v) && v->valuestring ? a_kopie(a, v->valuestring) : NULL;
}
static double jz(const cJSON *o, const char *k, bool *ok)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    if (!cJSON_IsNumber(v)) { *ok = false; return 0; }
    return v->valuedouble;
}
static bool sha_ok(const char *s) { if (!s || strlen(s) != 64) return false; for (int i = 0; i < 64; i++) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return false; return true; }

/* Inhaltsliste lesen. true = gelesen; false = kaputt oder fremdes Format (grund). Nur Pfade, die mit "/" beginnen und kein ".."
 * enthalten - die Liste kommt von einem Laufwerk und könnte verändert sein. */
bool kern_sicherung_lesen(arena *a, const char *text, si_inhalt *in, const char **grund) { return kern_sicherung_lesen_n(a, text, text ? strlen(text) : 0, in, grund); }
bool kern_sicherung_lesen_n(arena *a, const char *text, size_t laenge, si_inhalt *in, const char **grund)
{
    memset(in, 0, sizeof *in); *grund = NULL;
    cJSON *w = text ? cJSON_ParseWithLength(text, laenge) : NULL;   /* 1.9: ohne zweite Kopie des Textes */
    bool ok = w != NULL;
    bool neuer = false;   /* 23.12.2026: Sicherung einer neueren Version */
    if (ok) { bool zo = true; int f = (int)jz(w, "format", &zo); if ((f != 1 && f != SI_FORMAT) || !zo) ok = false; if (zo && f > SI_FORMAT) neuer = true; }
    const cJSON *ea = ok ? cJSON_GetObjectItemCaseSensitive(w, "eintraege") : NULL;
    if (ok && !cJSON_IsArray(ea)) ok = false;
    if (ok) {
        in->version = js(a, w, "version"); in->konsole = js(a, w, "konsole"); in->konto = js(a, w, "konto"); in->firmware = js(a, w, "firmware"); in->modell = js(a, w, "modell");
        {   const cJSON *ka = cJSON_GetObjectItemCaseSensitive(w, "konten"), *x; int kn = cJSON_IsArray(ka) ? cJSON_GetArraySize(ka) : 0;
            if (kn > 0) in->k = a_hole(a, sizeof(si_konto) * (size_t)(kn < 64 ? kn : 64));
            if (kn > 0) cJSON_ArrayForEach(x, ka) {
                const char *nr = js(a, x, "nr"), *na = js(a, x, "name"), *id = js(a, x, "account_id");
                if (in->kn >= 64 || !hex_genau(nr, 8) || kern_sicherung_konto_daten(in, nr)) continue;
                in->k[in->kn++] = (si_konto){ nr, konto_name_ok(na) ? na : NULL, konto_id_ok(id) ? id : NULL };
            } }
        int n = cJSON_GetArraySize(ea);
        in->e = a_hole(a, sizeof(si_eintrag) * (size_t)(n > 0 ? n : 1));
        const cJSON *o;
        cJSON_ArrayForEach(o, ea) {
            si_eintrag *e = &in->e[in->n];
            bool zo = true;
            e->schluessel = js(a, o, "schluessel"); e->block = js(a, o, "block"); e->text = js(a, o, "text"); e->ps4tr = js(a, o, "ps4_trophaeen");
            e->kat = (int)jz(o, "bereich", &zo);
            e->jailbreak = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "jailbreak"));
            if (!zo || !e->schluessel || !*e->schluessel || e->kat < 1 || e->kat > KAT_ANZ) { ok = false; break; }   /* Prüfung 703 P1: 1 = Homebrew unter Spiele (vorher < 2: eine Zeile verwarf die ganze Liste) */
            const cJSON *st = cJSON_GetObjectItemCaseSensitive(o, "staende");
            if (!cJSON_IsArray(st) || cJSON_GetArraySize(st) < 1 || cJSON_GetArraySize(st) > 2) { ok = false; break; }
            const cJSON *so;
            cJSON_ArrayForEach(so, st) {
                si_stand *s = &e->s[e->sn];
                s->zeit = (long long)jz(so, "zeit", &zo); s->ablage = js(a, so, "ablage"); s->zeilen = js(a, so, "zeilen");
                const cJSON *da = cJSON_GetObjectItemCaseSensitive(so, "dateien"), *dz = cJSON_GetObjectItemCaseSensitive(so, "dateien_z");
                if (!zo || !s->ablage || !*s->ablage || strstr(s->ablage, "..") || (!cJSON_IsArray(da) && !cJSON_IsString(dz))) { ok = false; break; }
                if (cJSON_IsString(dz)) {   /* 1.9 Format 2 */
                    if (!dz->valuestring || !dateien_lesen(a, dz->valuestring, s)) { ok = false; break; }
                    e->sn++; continue;
                }
                int dn = cJSON_GetArraySize(da);
                s->d = a_hole(a, sizeof(si_datei) * (size_t)(dn > 0 ? dn : 1));
                const cJSON *dob;
                cJSON_ArrayForEach(dob, da) {
                    si_datei *d = &s->d[s->dn];
                    d->pfad = js(a, dob, "pfad");
                    d->ordner = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(dob, "ordner"));
                    d->modus = (unsigned)jz(dob, "modus", &zo); d->uid = (unsigned)jz(dob, "uid", &zo); d->gid = (unsigned)jz(dob, "gid", &zo);
                    d->zeit = (long long)jz(dob, "zeit", &zo);
                    if (!d->ordner) {
                        d->groesse = (long long)jz(dob, "groesse", &zo);
                        { const cJSON *vs = cJSON_GetObjectItemCaseSensitive(dob, "versatz"); d->versatz = cJSON_IsNumber(vs) && vs->valuedouble > 0 ? (long long)vs->valuedouble : 0; }
                        const char *sh = js(a, dob, "sha256");
                        if (!sha_ok(sh)) { ok = false; break; }
                        memcpy(d->sha256, sh, 65);
                    }
                    if (!zo || !d->pfad || d->pfad[0] != '/' || !segmente_ok(d->pfad) || d->groesse < 0) { ok = false; break; }
                    s->dn++;
                }
                if (!ok) break;
                e->sn++;
            }
            if (!ok) break;
            in->n++;
        }
    }
    if (w) cJSON_Delete(w);
    if (!ok) { memset(in, 0, sizeof *in); in->neuer_format = neuer;
        *grund = neuer ? T("Diese Sicherung stammt von einer neueren Version von PS5 Cleanup – bitte PS5 Cleanup aktualisieren. Es wurde nichts verändert.",
                           "This backup was made by a newer version of PS5 Cleanup – please update PS5 Cleanup. Nothing was changed.")
                       : TP("Inhaltsliste der Sicherung ist beschädigt oder von einer anderen Version", "backup content list is damaged or from another version"); }
    return ok;
}

/* ---- Abgleich ------------------------------------------------------------------------------------------------------- */

/* gesichert = der Stand aus der Sicherung, jetzt = was dazu gerade auf der Konsole liegt (Dateien mit Prüfsumme; jn = 0: nichts da).
 * SI_FEHLT    - nichts davon auf der Konsole -> kommt zurück
 * SI_GLEICH   - alle Dateien gleich (Größe + Prüfsumme) -> nichts zu tun
 * SI_NEUER    - auf der Konsole ist etwas jünger als in der Sicherung -> bleibt, wie es ist (nur bewusst anhakbar)
 * SI_ANDERS   - abweichend, aber nichts jünger (z. B. teilweise gelöscht) -> darf zurück */
static bool konto_hex(const char *p) { return p && strspn(p, "0123456789abcdef") >= 8; }
const char *kern_sicherung_konto(arena *a, const si_eintrag *e)
{
    const char *id = NULL, *s = e ? e->schluessel : NULL;
    if (!s) return NULL;
    for (const char *p = strstr(s, "/user/home/"); p; p = strstr(p + 1, "/user/home/")) {
        const char *x = p + strlen("/user/home/"); if (!konto_hex(x) || x[8] != '/') continue;
        if (id && strncmp(id, x, 8)) return NULL;
        id = x;
    }
    if (!id && e->sn > 0 && e->s[0].zeilen) {   /* Aufnahme: {"art":"konto","id":"..."} (seit 26.12.2026) */
        const char *k = strstr(e->s[0].zeilen, "\"art\":\"konto\""), *i = k ? strstr(k, "\"id\":\"") : NULL, *z = k ? strchr(k, '}') : NULL;
        if (i && (!z || i < z) && konto_hex(i + 6) && i[14] == '"') id = i + 6;
    }
    return id ? a_kopie_n(a, id, 8) : NULL;
}
int kern_sicherung_zustand(const si_stand *gesichert, const si_datei *jetzt, int jn)
{
    int da = 0, gesich_dateien = 0;
    for (int j = 0; j < jn; j++) if (!jetzt[j].ordner) da++;
    for (int i = 0; i < gesichert->dn; i++) if (!gesichert->d[i].ordner) gesich_dateien++;
    if (jn == 0) return SI_FEHLT;                          /* nichts davon da */
    if (da == 0 && gesich_dateien > 0) return SI_FEHLT;    /* nur leere Ordner übrig */
    long long neueste_sich = 0;
    for (int i = 0; i < gesichert->dn; i++) if (gesichert->d[i].zeit > neueste_sich) neueste_sich = gesichert->d[i].zeit;
    bool gleich = true, juenger = false;
    for (int j = 0; j < jn; j++) {
        if (jetzt[j].ordner) continue;
        if (jetzt[j].zeit > neueste_sich) juenger = true;
        const si_datei *g = NULL;
        for (int i = 0; i < gesichert->dn; i++) if (!gesichert->d[i].ordner && gesichert->d[i].pfad && jetzt[j].pfad && !strcmp(gesichert->d[i].pfad, jetzt[j].pfad)) { g = &gesichert->d[i]; break; }
        if (!g || g->groesse != jetzt[j].groesse || strcmp(g->sha256, jetzt[j].sha256) != 0) gleich = false;
    }
    for (int i = 0; i < gesichert->dn && gleich; i++) {
        if (gesichert->d[i].ordner) continue;
        bool gef = false;
        for (int j = 0; j < jn; j++) if (!jetzt[j].ordner && jetzt[j].pfad && gesichert->d[i].pfad && !strcmp(gesichert->d[i].pfad, jetzt[j].pfad)) { gef = true; break; }
        if (!gef) gleich = false;
    }
    if (gleich) return SI_GLEICH;
    return juenger ? SI_NEUER : SI_ANDERS;
}

/* einen neuen Stand vorne einreihen; der bisher neueste wird der davor, der älteste fällt weg. Rückgabe: der weggefallene Stand
 * (seine Ablage darf auf dem Ziel gelöscht werden, wenn kein anderer Stand sie nutzt) oder NULL. */
const si_stand *kern_sicherung_stand_dazu(si_eintrag *e, const si_stand *neu, si_stand *weg_puffer)
{
    const si_stand *weg = NULL;
    if (e->sn == 2) { *weg_puffer = e->s[1]; weg = weg_puffer; }
    if (e->sn >= 1) e->s[1] = e->s[0];
    e->s[0] = *neu;
    if (e->sn < 2) e->sn++;
    return weg;
}

/* NEU 1.9 (da_Chris86 19.12.2026 20:11 "wie viele Sicherungen erlauben wir?" - Entscheidung: eine Sicherung, die ergänzt wird; zwei Stände nur bei
 * Spielständen (ein kaputter Spielstand wurde schon mitgesichert -> der davor), sonst einer: Apps/Spieldateien sind groß (PS5LM 17,6 GB - ein
 * zweiter Stand verdoppelt den Platz), Trophäen sollen nie auf einen älteren Stand zurück, Bilder/Videos ändern sich nicht) */
int kern_sicherung_staende(int kat) { return kat == 2 ? 2 : 1; }
int kern_sicherung_stand_dazu2(si_eintrag *e, const si_stand *neu, int max, si_stand weg[2])
{
    int w = 0;
    if (max < 1) max = 1;
    if (max > 2) max = 2;
    for (int i = e->sn - 1; i >= max - 1 && i >= 0; i--) weg[w++] = e->s[i];   /* was nicht mehr hineinpasst */
    if (max == 2 && e->sn >= 1) e->s[1] = e->s[0];
    e->s[0] = *neu;
    e->sn = max == 2 && e->sn >= 1 ? 2 : 1;
    return w;
}

/* Eintrag einer Inhaltsliste zu einem Schlüssel (NULL = nicht drin) */
si_eintrag *kern_sicherung_finde(si_inhalt *in, const char *schluessel)
{
    for (int i = 0; i < in->n; i++) if (in->e[i].schluessel && !strcmp(in->e[i].schluessel, schluessel)) return &in->e[i];
    return NULL;
}
