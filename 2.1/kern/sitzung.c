/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * sitzung.c - 1:1 nach der Klasse Sitzung (Sitzung.cs, 1.0.5).
 * Jede Funktion trägt den Namen der C#-Methode, aus der sie stammt.
 */
#include "sitzung.h"
#include "hilfen.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>   /* NEU 1.9: strncasecmp */
static bool steuer_datei(const kdatei *e);   /* NEU 1.9 (#2308), unten bei zerlege */
#include <stdio.h>

bool (*zugriff_speicher_knapp)(const char **grund) = NULL;   /* NEU 1.0.7: Sicherheitsbremse (zugriff.h) */
volatile int zugriff_speicher_gebremst = 0;
_Thread_local int zugriff_bremse_hier = 0;
_Thread_local bool (*zugriff_abbruch_fn)(void *) = NULL;   /* NEU 1.5 (zugriff.h) */
_Thread_local void *zugriff_abbruch_ctx = NULL;
const char *volatile zugriff_speicher_grund = "";
char zugriff_speicher_wo[320] = "";   /* NEU 1.6 (#866): wobei die Bremse auslöste (Art und Pfad) - fürs Protokoll */
static void bremse_ausloesen(const char *g, const char *was, const char *pfad) __attribute__((noreturn));
static void bremse_ausloesen(const char *g, const char *was, const char *pfad)
{
    zugriff_speicher_grund = g ? g : "";
    snprintf(zugriff_speicher_wo, sizeof zugriff_speicher_wo, "%s %s", was, pfad ? pfad : "");
    zugriff_speicher_gebremst = 1;
    wirf(AUSN_ABBRUCH, "");
}

sitzung *sitzung_neu(zugriff *z, arena *a)
{
    sitzung *s = a_hole(a, sizeof *s);
    s->z = z; s->a = a; s->letzter_fehler = ""; s->ausgelassen = 0; s->ausgelassen_datei = 0;
    return s;
}

/* Ftp.Befehl: Steuerzeichen im Befehl -> IOException, nie senden.
 * Abgerissene Verbindung (Code -1) -> IOException "FTP-Verbindung unterbrochen". */
static void pruefe_zeile(sitzung *s, const char *zeile)
{
    if (h_steuerzeichen(zeile)) {
        const char *ersetzt = r_r(s->a, zeile, "[\\x00-\\x1f\\x7f]", "?");
        wirf(AUSN_IO, VERB(s->a, T("Ungültiges Zeichen im FTP-Befehl: ", "Invalid character in FTP command: "), ersetzt));
    }
}
/* NEU 1.2 (RAM bei wiederholtem Nachschauen): dieselbe Prüfung, aber ohne für jeden Befehl erst den ganzen Text "CWD <pfad>" in den
 * Speicher des Kerns zu kopieren (er blieb bis zum Programmende liegen) - der Text entsteht nur noch, wenn ein Steuerzeichen drin ist */
static void pruefe_teile(sitzung *s, const char *vorn, const char *pfad)
{
    if (h_steuerzeichen(vorn) || (pfad && h_steuerzeichen(pfad))) pruefe_zeile(s, pfad ? VERB(s->a, vorn, pfad) : vorn);
}
static antwort verbindung(antwort a)
{
    if (a.code < 0) wirf(AUSN_IO, T("FTP-Verbindung unterbrochen", "FTP connection interrupted"));
    return a;
}

antwort s_befehl(sitzung *s, const char *befehl, const char *pfad)
{
    if (pfad) { if (h_steuerzeichen(befehl) || h_steuerzeichen(pfad)) pruefe_zeile(s, VERB(s->a, befehl, " ", pfad)); } else pruefe_zeile(s, befehl);
    antwort a = verbindung(s->z->befehl(s->z, s->a, befehl, pfad));
    sitzung_ablehnung_merken(befehl, pfad, a);   /* NEU 2.1 */
    return a;
}
/* NEU 1.9 (Prüfung 732 C1.1, da_Chris86 23.12.2026: jeder Fehler muss sich aus dem Protokoll nachstellen lassen): was beim Lesen nicht
 * ging - außer "550 no" (gibt es nicht, gewöhnlich). Bis 1.8 stand das nur in letzter_fehler, den niemand ausgab. Höchstens 40 Zeilen. */
#define LF_MAX 40
static char LF[LF_MAX][400]; static int LF_N = 0, LF_GES = 0, LF_GLEICH = 0;
static void lesefehler_merken(const char *was, const char *pfad, antwort a)
{
    if (a.code < 400 || !a.text) return;
    size_t l = strlen(a.text);
    if (a.code == 550 && l >= 6 && !strcmp(a.text + l - 3, " no")) return;
    if (strstr(a.text, "No such file or directory") || strstr(a.text, "Not a directory")) return;   /* Prüfung 733 P3-5: auch das heißt "gibt es nicht" */
    /* NEU 2.1: ab dem ersten \x1f stehen Angaben (Prüfsummen, Zeilen für Sonys Listen) - nur der Pfad davor; auf einem USB-Laufwerk ohne eigene Ordnernamen */
    char p[260], z[sizeof LF[0]]; memset(z, 0, sizeof z); snprintf(p, sizeof p, "%.*s", (int)strcspn(pfad ? pfad : "", "\x1f\n"), pfad ? pfad : ""); char k[260]; zugriff_pfad_kurz(p, k, sizeof k);
    if (strlen(p) == 8 && strspn(p, "0123456789abcdefABCDEF") == 8) snprintf(k, sizeof k, "Konto %s", p);   /* nur eine Kontonummer: mit "Konto " davor erkennt sie der Filter des Protokolls immer (kern_ohne_identitaet) */
    size_t tl = strcspn(a.text, "\n"); char mehr[60] = "";
    if (strcmp(p, k) && !strncmp(p, "/mnt/usb", 8)) {   /* Prüfung 799/800 P3: Schritt und Aufruf nennen Namen vom Laufwerk - dort steht nur, bei welchem Schritt es war */
        const char *sz = strstr(a.text, " [Schritt: "), *az = strstr(a.text, " [Aufruf: "), *ab = sz && (!az || sz < az) ? sz : az;
        static const char *const WAS[] = { "Löschen", "Prüfen", "Rechte als Besitzer", "als Besitzer", "Weg zum Ziel", "Ziel", NULL };
        if (ab && (size_t)(ab - a.text) < tl) { tl = (size_t)(ab - a.text); snprintf(mehr, sizeof mehr, " […]");
            if (ab == sz) { const char *w = sz + strlen(" [Schritt: "); if (!strncmp(w, "zuerst ", 7)) w += 7; for (int q = 0; WAS[q]; q++) if (!strncmp(w, WAS[q], strlen(WAS[q]))) { snprintf(mehr, sizeof mehr, " [Schritt: %s …]", WAS[q]); break; } } }
    }
    snprintf(z, sizeof z, "%s%s%s -> %.*s%s", was, k[0] ? " " : "", k, (int)tl, a.text, mehr);
    int da = __atomic_load_n(&LF_N, __ATOMIC_RELAXED); for (int i = 0; i < da && i < LF_MAX; i++) if (!strcmp(LF[i], z)) { __atomic_fetch_add(&LF_GLEICH, 1, __ATOMIC_RELAXED); return; }   /* dieselbe Zeile nur einmal */
    int i = __atomic_fetch_add(&LF_GES, 1, __ATOMIC_RELAXED);   /* auch aus dem Faden, der Größen zählt */
    if (i < LF_MAX) { memcpy(LF[i], z, sizeof z); __atomic_fetch_add(&LF_N, 1, __ATOMIC_RELAXED); }
}
/* NEU 2.1 (da_Chris86 31.12.2026 20:25: "sowas muss vorher passieren, nicht erst, wenn wir das Problem gesehen haben"): jeder Schritt, den die PS5 oder eine
 * eigene Prüfung ablehnt - auch beim Löschen, Sichern und Zurückholen, auch wenn die Stelle selbst nur "ging nicht" sagt. Ohne gewöhnliche Antworten: gibt es
 * nicht, in dieser Fassung nicht eingebaut, keine TV-App offen. */
void sitzung_ablehnung_merken(const char *befehl, const char *pfad, antwort a)
{
    if (a.code < 400 || a.code == 502 || a.code == 409 || !befehl || (a.art & ANTW_FALSCHE_ART)) return;
    if (a.code == 550 && (!strcmp(befehl, BEF_STAT_FRAGE) || !strcmp(befehl, BEF_FREI_FRAGE) || !strcmp(befehl, BEF_ORT_FRAGE))) return;   /* nur nachgesehen: ist nicht da */
    lesefehler_merken(befehl, pfad, a);
}
void sitzung_lesefehler_leeren(void) { LF_N = 0; LF_GES = 0; LF_GLEICH = 0; }
int sitzung_lesefehler_gleich(void) { return LF_GLEICH; }
int sitzung_lesefehler_gesamt(void) { return LF_GES; }
int sitzung_lesefehler_zahl(void) { return LF_N; }
const char *sitzung_lesefehler_zeile(int i) { return i >= 0 && i < LF_N ? LF[i] : ""; }
static antwort cwd(sitzung *s, const char *pfad)
{
    pruefe_teile(s, "CWD ", pfad);
    const abfall m = abfall_an();   /* F-111: bei "gibt es" bleibt nichts liegen */
    antwort a = s->z->cwd(s->z, m.a, pfad);
    a.text = abfall_aus(m, s->a, a.code == 250 ? NULL : a.text); if (a.code == 250) a.text = "250 OK";
    return verbindung(a);
}
/* Ftp.Daten("LIST") nach CWD pfad: NULL wie null */
static kdliste *daten_liste(sitzung *s, const char *pfad)
{
    kdliste *l = a_hole(s->a, sizeof *l);
    antwort a = verbindung(s->z->liste(s->z, s->a, pfad, l));
    if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "LIST: ", a.text); lesefehler_merken("LIST", pfad, a); return NULL; }
    return l;
}

/* NEU 1.2 (RAM bei wiederholtem Nachschauen, PS5-Protokoll 16.11.2026: 21 -> 42 -> ... -> 105 MB): steht name im Ordner eltern?
 * Die Ordnerliste kommt in eigenen Speicher, der gleich danach wieder frei wird - bis 1.1 blieb sie bis zum Programmende im Speicher
 * des Kerns (bei jedem Nachschauen erneut). Rückgabe 1 = da (*ordner: ist ein Ordner), 0 = nicht da, -1 = Ordner nicht lesbar
 * (letzter_fehler wie bisher). zerlegt: wie zerlege() - ".", ".." und Namen mit Steuerzeichen zählen nicht (diese werden wie dort
 * in ausgelassen mitgezählt); sonst alle Zeilen (wie bisher in s_existiert). */
static kdliste *daten_liste(sitzung *s, const char *pfad);
static int liste_hat(sitzung *s, const char *eltern, const char *name, bool zerlegt, bool *ordner)
{
    arena *const alt = s->a, *const t = arena_neu();
    const char *const vorher = s->letzter_fehler;
    volatile int r = -1;
    s->a = t;
    VERSUCHE {
        kdliste *l = daten_liste(s, eltern);
        if (l) {
            r = 0;
            for (int i = 0; i < l->n; i++) {
                const char *n = l->e[i].name;
                if (zerlegt) {
                    if (strcmp(n, ".") == 0 || strcmp(n, "..") == 0) continue;
                    if (h_steuerzeichen(n)) { s->ausgelassen++; if (steuer_datei(&l->e[i])) s->ausgelassen_datei++; continue; }
                }
                if (r == 0 && strcmp(n, name) == 0) { r = 1; if (ordner) *ordner = l->e[i].ordner; if (!zerlegt) break; }
            }
        }
    } FANGE { s->a = alt; if (s->letzter_fehler != vorher) s->letzter_fehler = a_kopie(alt, s->letzter_fehler ? s->letzter_fehler : ""); WEITERWERFEN(); } ENDE_VERSUCHE;
    s->a = alt;   /* (bei einem Abbruch oben bleibt t liegen - die Fehlermeldung könnte darauf zeigen) */
    if (s->letzter_fehler != vorher) s->letzter_fehler = a_kopie(alt, s->letzter_fehler ? s->letzter_fehler : "");
    arena_frei(t);
    return r;
}
/* NEU 1.9 (Rückmeldung #2308): ein ausgelassener Name ist eine gewöhnliche Datei - kein Ordner, keine Verknüpfung, kein Spiel-Abbild
 * (Endung wie ABBILD_ENDUNGEN). Nur solche darf das Löschen in einem App-Ordner unter /user/data mitnehmen (kern_loeschen.c) */
static bool steuer_datei(const kdatei *e)
{
    static const char *const END[] = { ".exfat", ".ffpfs", ".ffpfsc", ".ffpkg", ".pfs", ".img", ".ufs", NULL };
    if (e->ordner || e->link) return false;
    size_t n = strlen(e->name);
    for (int i = 0; END[i]; i++) {
        size_t m = strlen(END[i]);
        if (n >= m && !strncasecmp(e->name + n - m, END[i], m)) return false;
    }
    return true;
}
/* Zerlege: ".", "..", Namen mit Steuerzeichen fallen weg */
static dliste *zerlege(sitzung *s, const kdliste *l)
{
    dliste *d = a_hole(s->a, sizeof *d);
    d->e = a_hole(s->a, sizeof(datei) * (size_t)(l->n + 1));
    for (int i = 0; i < l->n; i++) {
        const char *name = l->e[i].name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        if (h_steuerzeichen(name)) { s->ausgelassen++; if (steuer_datei(&l->e[i])) s->ausgelassen_datei++; continue; }   /* Steuerzeichen im Namen: nie anfassen (mitgezählt, Codex-Prüfung 324) */
        datei *e = &d->e[d->n++];
        e->name = name; e->ist_ordner = l->e[i].ordner; e->ist_link = l->e[i].link; e->gr_ = l->e[i].groesse;
    }
    return d;
}

long long s_groesse_holen(sitzung *s, const char *pfad, datei *e)
{
    arena *t = arena_neu(); long long g = -1;
    antwort a = s->z->befehl(s->z, t, BEF_STAT_FRAGE, pfad);
    if (a.code != 200 || !a.text || sscanf(a.text, "200 f %lld", &g) != 1 || g < 0) { sitzung_ablehnung_merken(BEF_STAT_FRAGE, pfad, a); g = -1; } else e->gr_ = g;
    arena_frei(t);
    return g;
}
/* KeinOrdner: true = es gibt hier wirklich keinen Ordner */
/* F-147: nur hier räumt Sonys Löschdienst nach seiner Antwort noch weg. Überall sonst bleibt "eben da, jetzt nicht lesbar" ein Fehler - auf einem Laufwerk, das gerade
 * abgezogen oder ausgehängt wird, hieße es sonst "gelöscht", obwohl alles noch darauf liegt (Code-Prüfung 830 Nr. 1) */
static bool sony_raeumt(const char *pfad) { return strncmp(pfad, "/user/av_contents/", 18) == 0; }
static bool kein_ordner(sitzung *s, const char *pfad)
{
    if (strcmp(pfad, "/") == 0 || pfad[0] == 0) return false;
    const char *eltern = h_eltern(s->a, pfad), *name = h_blatt(s->a, pfad);
    antwort a = cwd(s, eltern);
    if (a.code >= 400) return a.code == 550 && kein_ordner(s, eltern);
    bool ordner = false; int r = liste_hat(s, eltern, name, true, &ordner);   /* NEU 1.2: Liste in eigenem Speicher */
    /* nicht lesbar: nicht "gibt es nicht" annehmen - außer der Ordner darüber ist zwischen den beiden Blicken selbst verschwunden (F-147) */
    if (r < 0) { if (!sony_raeumt(pfad)) return false; a = cwd(s, eltern); return a.code == 550 && kein_ordner(s, eltern); }
    return r == 1 ? !ordner : true;
}

const char *s_verweigert_text(sitzung *s, const char *pfad, antwort a)
{
    return VERB(s->a, T("PS5 verweigert den Zugriff auf ", "PS5 denies access to "), pfad, " (", a.text, ")",
                T(" – zur Sicherheit wird abgebrochen.", " – stopping to be safe."));
}

/* NEU 1.2 (Leistung beim Nachschauen): Ordnerlisten einer Suche merken - offene Adressierung, Speicher der Sitzung (= der Suche) */
typedef struct liste_merk { const char *pfad; dliste *d; int ausgelassen, ausgelassen_datei; } liste_merk;
static unsigned merk_hash(const char *p) { unsigned h = 2166136261u; for (; *p; p++) { h ^= (unsigned char)*p; h *= 16777619u; } return h; }
void s_merken(sitzung *s, bool an) { s->merken = an; s->merk = NULL; s->merk_n = 0; s->merk_cap = 0; }
static liste_merk *merk_finden(sitzung *s, const char *pfad)
{
    if (!s->merk_cap) return NULL;
    for (unsigned i = merk_hash(pfad) & (unsigned)(s->merk_cap - 1); s->merk[i].pfad; i = (i + 1) & (unsigned)(s->merk_cap - 1))
        if (strcmp(s->merk[i].pfad, pfad) == 0) return &s->merk[i];
    return NULL;
}
static void merk_setzen(sitzung *s, const char *pfad, dliste *d, int ausgelassen, int ausgelassen_datei)
{
    if ((s->merk_n + 1) * 2 > s->merk_cap) {                 /* höchstens halb voll */
        int alt_cap = s->merk_cap; liste_merk *alt = s->merk;
        s->merk_cap = alt_cap ? alt_cap * 2 : 1024;
        s->merk = a_hole(s->a, sizeof(liste_merk) * (size_t)s->merk_cap);
        for (int j = 0; j < alt_cap; j++) if (alt[j].pfad) {
            unsigned i = merk_hash(alt[j].pfad) & (unsigned)(s->merk_cap - 1);
            while (s->merk[i].pfad) i = (i + 1) & (unsigned)(s->merk_cap - 1);
            s->merk[i] = alt[j];
        }
    }
    unsigned i = merk_hash(pfad) & (unsigned)(s->merk_cap - 1);
    while (s->merk[i].pfad) i = (i + 1) & (unsigned)(s->merk_cap - 1);
    s->merk[i].pfad = a_kopie(s->a, pfad); s->merk[i].d = d; s->merk[i].ausgelassen = ausgelassen; s->merk[i].ausgelassen_datei = ausgelassen_datei; s->merk_n++;
}
/* Liste: Ordnerinhalt; NULL wenn es den Ordner nicht gibt.
 * streng: nur ein wirklich fehlender Ordner liefert NULL - ein vorhandener, aber
 * nicht lesbarer Ordner und jeder andere Fehler brechen ab. */
dliste *s_liste(sitzung *s, const char *pfad, bool streng)
{
    if (s->abbruch && s->abbruch(s->abbruch_ctx)) wirf(AUSN_ABBRUCH, "");
    if (zugriff_speicher_knapp && zugriff_bremse_hier) {   /* NEU 1.0.7: Sicherheitsbremse - Speicher knapp -> sauber anhalten wie beim Abbrechen */
        const char *g = "";
        if (zugriff_speicher_knapp(&g)) bremse_ausloesen(g, "Ordnerliste", pfad);
    }
    /* NEU 1.2 (Leistung): während einer Suche dieselbe Liste nur einmal lesen (Abbruch und Speicherbremse sind oben schon geprüft) */
    if (s->merken) { liste_merk *m = merk_finden(s, pfad); if (m) { s->ausgelassen += m->ausgelassen; s->ausgelassen_datei += m->ausgelassen_datei; return m->d; } }
    antwort a = cwd(s, pfad);
    if (a.code >= 400) {
        s->letzter_fehler = VERB(s->a, "CWD ", pfad, ": ", a.text); lesefehler_merken("CWD", pfad, a);
        if (streng && a.code != 550)
            wirf(AUSN_FEHLER, VERB(s->a, T("PS5 meldet beim Lesen von ", "PS5 reports when reading "), pfad, " : ", a.text));
        if (streng && !kein_ordner(s, pfad)) wirf(AUSN_FEHLER, s_verweigert_text(s, pfad, a));
        return NULL;
    }
    kdliste *l = daten_liste(s, pfad);
    if (!l) {
        if (streng && sony_raeumt(pfad) && (a = cwd(s, pfad)).code == 550 && kein_ordner(s, pfad)) return NULL;   /* F-147: zwischen den beiden Blicken verschwunden */
        if (streng) wirf(AUSN_IO, VERB(s->a, T("Ordner ", "Folder "), pfad,
                     T(" konnte nicht vollständig gelesen werden – bitte nochmal verbinden.", " could not be read completely – please connect again.")));
        return NULL;
    }
    if (!s->merken) return zerlege(s, l);
    int vorher = s->ausgelassen, vorher_datei = s->ausgelassen_datei;
    dliste *d = zerlege(s, l);
    merk_setzen(s, pfad, d, s->ausgelassen - vorher, s->ausgelassen_datei - vorher_datei);   /* NEU 1.2: nur erfolgreich gelesene Listen */
    return d;
}

sliste s_namen(sitzung *s, const char *pfad, bool streng)
{
    sliste n = {0};
    dliste *l = s_liste(s, pfad, streng);
    if (!l) return n;
    for (int i = 0; i < l->n; i++) sl_add(s->a, &n, l->e[i].name);
    return n;
}

/* Existiert: nur ein klares "gibt es nicht" zählt als nein -
 * jeder andere Fehler bricht ab, statt fälschlich "schon weg" zu melden. */
bool s_existiert(sitzung *s, const char *pfad)
{
    const char *eltern = h_eltern(s->a, pfad), *name = h_blatt(s->a, pfad);
    antwort a = cwd(s, eltern);
    if (a.code == 550) {
        if (kein_ordner(s, eltern)) return false;     /* der Ordner darüber fehlt wirklich */
        wirf(AUSN_FEHLER, s_verweigert_text(s, eltern, a));
    }
    if (a.code >= 400) wirf(AUSN_FEHLER, VERB(s->a, T("PS5 meldet beim Prüfen von ", "PS5 reports when checking "), pfad, " : ", a.text));
    int r = liste_hat(s, eltern, name, false, NULL);   /* NEU 1.2: Liste in eigenem Speicher; alle Zeilen, auch "." und Steuerzeichen */
    if (r < 0) {
        /* F-147 (.44, 02.01.2027, 3 von 1.775 Aufnahmen): eben war der Ordner noch da, beim Lesen nicht mehr - Sonys Löschdienst räumt ihn kurz nach seiner Antwort weg.
         * Das ist ein klares "gibt es nicht" und kein Fehler. Ist er noch da und nur nicht lesbar, bleibt es beim Abbruch */
        if (sony_raeumt(pfad)) { a = cwd(s, eltern); if (a.code == 550 && kein_ordner(s, eltern)) return false; }
        wirf(AUSN_FEHLER, VERB(s->a, T("Ordner ", "Folder "), eltern, T(" konnte nicht gelesen werden", " could not be read")));
    }
    return r == 1;
}

bool s_bytes(sitzung *s, const char *pfad, const unsigned char **d, size_t *n)
{
    pruefe_teile(s, "RETR ", pfad);
    antwort a = verbindung(s->z->lies(s->z, s->a, pfad, d, n));
    if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "RETR ", pfad, ": ", a.text); lesefehler_merken("RETR", pfad, a); *d = NULL; *n = 0; return false; }
    return true;
}

/* NEU 1.1 (Selbstschutz S2): nur den Anfang einer Datei lesen - false bei Fehler oder wenn es das nicht gibt */
/* NEU 1.0.8 (Arbeitsplan 2.1): n Bytes ab Stelle ab nach ziel lesen; false = nicht lesbar (oder nicht möglich) */
bool s_lies_ab(sitzung *s, const char *pfad, long long ab, size_t n, unsigned char *ziel, size_t *len)
{
    *len = 0;
    if (s->abbruch && s->abbruch(s->abbruch_ctx)) wirf(AUSN_ABBRUCH, "");
    if (!s->z->lies_ab) return false;
    antwort a = verbindung(s->z->lies_ab(s->z, s->a, pfad, ab, n, ziel, len));
    if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "RETR ", pfad, ": ", a.text); lesefehler_merken("RETR", pfad, a); *len = 0; return false; }
    return true;
}
/* NEU 1.0.8 (Codex-Prüfung 77): Sicherheitsbremse auch beim Dateikopf und bei der Inhaltsprüfung - so greift sie in der
 * Selbstschutz-Suche bei jeder geprüften Datei, nicht nur bei Ordnerlisten */
static void bremse_pruefen(const char *pfad)
{
    if (zugriff_speicher_knapp && zugriff_bremse_hier) {
        const char *g = "";
        if (zugriff_speicher_knapp(&g)) bremse_ausloesen(g, "Dateiprüfung", pfad);
    }
}
bool s_kopf(sitzung *s, const char *pfad, size_t n, const unsigned char **d, size_t *len)
{
    bremse_pruefen(pfad);
    *d = NULL; *len = 0;
    if (!s->z->kopf) return false;
    antwort a = verbindung(s->z->kopf(s->z, s->a, pfad, n, d, len));
    if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "KOPF ", pfad, ": ", a.text); lesefehler_merken("KOPF", pfad, a); *d = NULL; *len = 0; return false; }
    return true;
}

/* NEU 2.0 (28.12.2026): für gleichzeitiges Lesen (kern/suche/lesen_parallel.c). s_stuecke_vorab prüft im Hauptablauf, was werfen kann, s_stuecke_ergebnis
 * wertet die Antwort eines Leser-Fadens dort genauso aus wie s_stuecke. s_speicher_halt: die Speicherbremse würde jetzt greifen */
void s_stuecke_vorab(sitzung *s, const char *pfad) { pruefe_teile(s, "RETR ", pfad); }
int s_stuecke_ergebnis(sitzung *s, const char *pfad, antwort a)
{
    a = verbindung(a);
    if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "RETR ", pfad, ": ", a.text); lesefehler_merken("RETR", pfad, a); return -1; }
    return 1;
}
bool s_speicher_halt(void) { const char *g = ""; return zugriff_speicher_knapp && zugriff_bremse_hier && zugriff_speicher_knapp(&g); }
void s_speicher_pruefen(const char *pfad) { bremse_pruefen(pfad); }
/* NEU 1.0.7 (03.11.2026): Datei stückweise an weiter() geben (siehe zugriff.h stuecke); 1 gelesen, -1 nicht lesbar */
int s_stuecke(sitzung *s, const char *pfad, size_t stueck, bool (*weiter)(void *c, const unsigned char *d, size_t n), void *c)
{
    if (s->abbruch && s->abbruch(s->abbruch_ctx)) wirf(AUSN_ABBRUCH, "");
    if (zugriff_speicher_knapp && zugriff_bremse_hier) {
        const char *g = "";
        if (zugriff_speicher_knapp(&g)) bremse_ausloesen(g, "Datei lesen", pfad);
    }
    pruefe_teile(s, "RETR ", pfad);
    if (s->z->stuecke) {
        antwort a = verbindung(s->z->stuecke(s->z, s->a, pfad, stueck, weiter, c));
        if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "RETR ", pfad, ": ", a.text); lesefehler_merken("RETR", pfad, a); return -1; }
        return 1;
    }
    arena *alt = s->a;
    arena *volatile t = arena_neu();
    s->a = t;
    volatile int r = -1;
    VERSUCHE { const unsigned char *d; size_t n; if (s_bytes(s, pfad, &d, &n)) {   /* Codex-Prüfung 60: auch hier höchstens stueck je Aufruf */
        r = 1; bool los = true; for (size_t o = 0; los && o < n; o += stueck) los = weiter(c, d + o, n - o < stueck ? n - o : stueck); if (los) weiter(c, NULL, 0); } }
    FANGE { s->a = alt; arena_frei(t); WEITERWERFEN(); } ENDE_VERSUCHE;
    s->a = alt; arena_frei(t);
    return r;
}
/* NEU 1.0.6 Fix (30.10.2026): enthält die Datei die Byte-Folge m? Ohne eigene Suche im Zugriff: ganz lesen, Speicher sofort frei */
int s_enthaelt(sitzung *s, const char *pfad, const void *m, size_t ml)
{
    bremse_pruefen(pfad);   /* NEU 1.0.8 (Codex-Prüfung 76/77) */
    if (s->z->enthaelt) {
        bool ja = false;
        pruefe_teile(s, "RETR ", pfad);
        antwort a = verbindung(s->z->enthaelt(s->z, s->a, pfad, m, ml, &ja));
        if (a.code >= 400) { s->letzter_fehler = VERB(s->a, "RETR ", pfad, ": ", a.text); lesefehler_merken("RETR", pfad, a); return -1; }
        return ja ? 1 : 0;
    }
    arena *alt = s->a;
    arena *volatile t = arena_neu();
    s->a = t;
    volatile int r = -1;
    VERSUCHE { const unsigned char *d; size_t n; if (s_bytes(s, pfad, &d, &n)) r = (n >= ml && basis_suche(d, n, m, ml)) ? 1 : 0; }
    FANGE { s->a = alt; s->letzter_fehler = ""; arena_frei(t); WEITERWERFEN(); } ENDE_VERSUCHE;
    s->a = alt; s->letzter_fehler = r < 0 ? VERB(alt, "RETR ", pfad) : ""; arena_frei(t);
    return r;
}
static const char *als_text(sitzung *s, const unsigned char *d, size_t n);
const char *s_text(sitzung *s, const char *pfad)
{
    const unsigned char *d; size_t n;
    if (!s_bytes(s, pfad, &d, &n)) return "";
    return als_text(s, d, n);
}
static const char *als_text(sitzung *s, const unsigned char *d, size_t n)
{
    /* UTF8.GetString liest bis zum Ende, auch über Nullbytes hinweg (z. B. in npbind.dat).
     * Ein C-Text endet am Nullbyte - darum wird jedes Nullbyte durch \x01 ersetzt: für alle
     * Muster des Kerns verhält sich \x01 wie \0 (kein Leerraum, keine Ziffer, ein
     * Steuerzeichen, passt auf "." und [^"]). */
    char *k = a_kopie_n(s->a, (const char *)d, n);
    for (size_t i = 0; i < n; i++) if (k[i] == 0) k[i] = 1;
    return h_net_text(s->a, k);
}


bool s_schreiben(sitzung *s, const char *pfad, const void *d, size_t n)
{
    pruefe_teile(s, "STOR ", pfad);
    antwort a = verbindung(s->z->schreibe(s->z, s->a, pfad, d, n));
    sitzung_ablehnung_merken("STOR", pfad, a);   /* NEU 2.1 */
    return a.code == 226 || a.code == 250;
}

/* Gesund: antwortet die Zugriffsschicht sauber? */
bool s_gesund(sitzung *s)
{
    volatile bool ok = false;
    VERSUCHE {
        if (s_befehl(s, BEF_NOOP, NULL).code == 200) ok = s_liste(s, "/user", false) != NULL;
    } FANGE {
        if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
        ok = false;
    } ENDE_VERSUCHE;
    return ok;
}
