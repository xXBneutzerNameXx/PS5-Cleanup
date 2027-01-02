/* PS5 Cleanup - Test: Trophäen in jeder Reihenfolge und Zusammenstellung löschen, sichern und zurückholen. NEU 2.1 (F-113, 01.01.2027)
 * da_Chris86 1.1.2027 13:32/13:35: fünf PS5- und fünf PS4-Spiele, je Spiel entscheidet der Nutzer; "dann sollen diese Trophäen auch zurückkommen, in welcher
 * Reihenfolge auch immer oder in welcher Konstellation". Echte Abläufe (ablauf_sichern.c) und echte Listen-Rechnung (kern_ps4tr.c) an nachgebauten Dateien im
 * Aufbau der PS5, und der echte Code der PS5-App dazwischen (app/ps4tr_konsole.h): trophy.img ist hier nur unverschlüsselt, sonst ist alles wie auf der Konsole.
 * Geprüft wird nach jedem Schritt das, woran die Trophäen-Übersicht der PS5 sonst scheitert (doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE   /* memmem */
#endif
#include "../../kern/ablauf.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int FEHLER = 0; static char LETZT[4000]; static const char *W; static arena *TT; static ablauf A; static kern *K;
static void pruefe(bool ok, const char *was) { if (ok) printf("OK   %s\n", was); else { FEHLER++; printf("FAIL %s\n", was); } }
static char FRAGE[600], FRAGE_T[1200]; static bool WAHL_NEIN; static bool u_wahl(void *c, const char *t, const char *ti, const char *s, const char *g) { (void)c; (void)s; snprintf(FRAGE, sizeof FRAGE, "%s", ti ? ti : ""); snprintf(FRAGE_T, sizeof FRAGE_T, "%s", t ? t : ""); return !WAHL_NEIN && !(g && strstr(g, "neu starten")); }
static const char *u_text(void *c, const char *t, const char *ti) { (void)c; (void)t; (void)ti; return NULL; }
static bool LAUT; static void u_log(void *c, const char *z) { (void)c; if (LAUT) printf("  | %s\n", z); }
static void u_stand(void *c, const char *t, double p) { (void)c; (void)t; (void)p; }
static void u_fertig(void *c, const char *k, bool ok, const char *t, const char *s) { (void)c; (void)ok; (void)s; snprintf(LETZT, sizeof LETZT, "%s: %s", k, t ? t : ""); }
static void u_fehler(void *c, const char *t) { (void)c; printf("FEHLER %s\n", t); }
static bool u_rueck(void *c, void *z, int n) { (void)c; (void)z; (void)n; return true; }
#define K1 "1a1a1a1a"
#define K2 "2b2b2b2b"
static void s32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static uint32_t l32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static const char *R(const char *p) { return strncmp(p, W, strlen(W)) ? VERB(TT, W, p) : p; }
static bool da(const char *p) { struct stat st; return lstat(R(p), &st) == 0; }
static void schreib(const char *p, const void *d, size_t n) { FILE *f = fopen(R(p), "wb"); if (f) { fwrite(d, 1, n, f); fclose(f); } }
static unsigned char *lies(const char *p, size_t *n) { static unsigned char b[1 << 18]; FILE *f = fopen(R(p), "rb"); if (!f) return NULL; *n = fread(b, 1, sizeof b, f); fclose(f); return b; }
static void bef(const char *c) { if (system(c)) {} }
static const char *np4(int i) { return a_fmt(TT, "NPWR0%04d_00", 1000 + i); }   /* PS4-Spiel i */
static const char *np5(int i) { return a_fmt(TT, "NPWR2%04d_00", 1000 + i); }   /* PS5-Spiel i */
static void grade(int i, int g[4]) { g[0] = i == 3; g[1] = i % 3; g[2] = i * 2 % 5; g[3] = i * 3; }   /* erspielte Trophäen von PS4-Spiel i; Spiel 0 hat keine */
/* TRPTITLE.DAT eines PS4-Spiels: Art 2 (Konto), 0x100 (Prüfsumme der Liste), 0x300 (Nummer, Zeit), 0x600 (Zeiten), 0x500 (je Trophäe Nummer und Stufe), 0x800
 * (Zustand) - Größen wie auf der PS5 (.102, .44). kopf = 16 Byte vor jedem Block */
#define TRANS 0x2D0   /* NEU 2.1 (F-122): TRPTRANS.DAT liegt im selben Abbild, hier gekürzt (ohne Art 0x200) und gleich hinter TRPTITLE.DAT */
#define TRANS_ZEIT 0x108   /* wann die PS5 dieses Spiel zuletzt schrieb - dieselbe Uhrzeit steht in seinem Eintrag in Sonys Liste (+0xD8), sonst lädt die Übersicht nicht (.44, 2.1.2027) */
static uint64_t zeit4(const char *np, int n) { return 0x00e3241000000000ull + (uint64_t)atoi(np + 4) * 61000003u + (uint64_t)n * 1000003u; }   /* je Spiel und Stand eine andere */
static void s64(unsigned char *p, uint64_t v) { s32(p, (uint32_t)(v >> 32)); s32(p + 4, (uint32_t)v); }
static size_t titel(unsigned char *d, const char *konto, const char *np, const int g[4])   /* Rückgabe: beide Dateien zusammen */
{
    int n = g[0] + g[1] + g[2] + g[3] + 2; static const uint32_t gr[6][2] = { { 2, 0x60 }, { 0x100, 0x40 }, { 0x300, 0x140 }, { 0x600, 0xA0 }, { 0x500, 0x60 }, { 0x800, 0x50 } };
    size_t wo[6], e = 0x30 + 6 * 0x20; for (int i = 0; i < 6; i++) { wo[i] = e; e += (size_t)(i < 4 ? 1 : n) * (gr[i][1] + 0x10); } memset(d, 0, e);
    s32(d, 0x8D1F8D08u); s32(d + 4, 0x00010000u); s32(d + 8, 6);
    for (int i = 0; i < 6; i++) { unsigned char *q = d + 0x30 + i * 0x20; s32(q, gr[i][0]); s32(q + 4, gr[i][1]); s32(q + 8, 1); s32(q + 12, i < 4 ? 1 : (uint32_t)n); s32(q + 20, (uint32_t)wo[i]); if (i < 4) { s32(d + wo[i], gr[i][0]); s32(d + wo[i] + 4, gr[i][1]); } }
    memcpy(d + wo[0] + 0x38, konto, 8); memcpy(d + wo[0] + 0x18, "ZEIT-A", 6); memcpy(d + wo[1] + 0x10, np, 12); memcpy(d + wo[2] + 0x10, np, 12); s32(d + wo[2] + 0x54, (uint32_t)n); s64(d + wo[3] + 0x10, zeit4(np, n));
    for (int i = 0, s = 0, r = 0; i < n; i++) {
        while (s < 4 && r >= g[s]) { s++; r = 0; }
        unsigned char *t = d + wo[4] + (size_t)i * 0x70, *z = d + wo[5] + (size_t)i * 0x60; s32(t, 0x500); s32(t + 4, 0x60); s32(t + 0x10, (uint32_t)i); s32(t + 0x14, s < 4 ? (uint32_t)s + 1 : 4);
        s32(z, 0x800); s32(z + 4, 0x50); s32(z + 0x10, (uint32_t)i); s32(z + 0x14, s < 4); r++;
    }
    { unsigned char *q = d + e; static const uint32_t v[3][3] = { { 1, 0x30, 0xB0 }, { 2, 0x60, 0xF0 }, { 0x100, 0x160, 0x160 } }; memset(q, 0, TRANS); s32(q, 0x2A2181D0u); s32(q + 4, 0x00010000u); s32(q + 8, 3);
      for (int i = 0; i < 3; i++) { unsigned char *x = q + 0x30 + i * 0x20; s32(x, v[i][0]); s32(x + 4, v[i][1]); s32(x + 8, 1); s32(x + 12, 1); s32(x + 20, v[i][2]); s32(q + v[i][2], v[i][0]); s32(q + v[i][2] + 4, v[i][1]); }
      s64(q + TRANS_ZEIT, zeit4(np, n) + 8000 + (uint64_t)n); memcpy(q + 0x170, np, 12); }
    return e + TRANS;
}
static const char *ord4(const char *k, const char *np) { return a_fmt(TT, "/user/home/%s/trophy/data/%s", k, np); }
static const char *zo(const char *k) { return a_fmt(TT, "/user/home/%s/trophy/data/sce_trop", k); }
static void zusammen(const char *k, const int g[4]) { char t[200]; int l = kern_trpsummary_text(g, t, sizeof t); schreib(VERB(TT, zo(k), "/trpsummary.dat"), t, (size_t)l); }

/* ---- der echte Code der PS5-App (app/ps4tr_konsole.h) an diesem Baum. Ersetzt ist nur, was die Konsole selbst tut: ein Abbild öffnen und schließen. Hier ist
 * trophy.img der Kopf eines echten Abbilds (16 Byte) und dahinter unverschlüsselt die eine Datei, die darin liegt (TRPUSER.DAT oder TRPTITLE.DAT) */
static bool ABSTURZ, NEIN;      /* das Programm endet mitten im Zurückholen bzw. Sonys Liste lässt sich nicht ändern */
static int NICHT_LESBAR = -1;   /* dieses PS4-Spiels Fortschritt lässt sich nicht lesen (99 = keines lässt sich lesen) */
static const char *NEIN_STAND;  /* für dieses Konto lässt sich nichts wieder eintragen */
static int LEER_ART;            /* was die PS5 nach dem Löschen selbst anlegt: 0 = nichts, 1 = Liste ohne Spiele, 2 = Abbild ohne TRPUSER.DAT */
static int ABGLEICHE;           /* so oft wurde Sonys Liste geschrieben */
static bool KEIN_ABBILD;        /* gerade lässt sich gar kein Abbild öffnen, auch kein heiles (Rechte, Dienst der PS5) */
static const char *BELEGT;      /* dieses Kontos Trophäen sind gerade geöffnet */
static int KLEMMT_SPIEL;        /* dasselbe, nur beim Abbild eines Spiels */
static int KLEMMT;              /* so oft lässt sich ein Abbild nicht wieder schließen */
static const char *BLEIBT;      /* diese Datei lässt sich nicht entfernen */
static const char *MERKER;      /* beim Einhängen muss dieser Merker daliegen (geht die PS5 dabei aus, zählt er) */
static const unsigned char KOPF[16] = { 1, 0, 0, 0, 0, 0, 0, 0, 0x0b, 0x2a, 0x33, 1, 0, 0, 0, 0 };
static void abbild(const char *p, const void *d, size_t n) { unsigned char *b = malloc(n + 16); memcpy(b, KOPF, 16); if (n) memcpy(b + 16, d, n); schreib(p, b, n + 16); free(b); }
static unsigned char *inhalt(const char *p, size_t *n) { unsigned char *b = lies(p, n); if (!b || *n < 16) return NULL; *n -= 16; return b + 16; }   /* NULL = gibt es nicht */
static void schluessel(const char *ordner_, char art) { unsigned char k[0x60]; memset(k, art, sizeof k); memcpy(k, "pfsSKKey", 8); schreib(VERB(TT, ordner_, "/sealedkey"), k, sizeof k); }   /* art 'X': das Abbild geht damit nicht auf */
static const char *w_(const char *p) { static char b[16][700]; static int i; i = (i + 1) % 16; snprintf(b[i], sizeof b[i], "%s%s", strncmp(p, W, strlen(W)) ? W : "", p); return b[i]; }
static char g_technik[6000];
static void technik(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void technik(const char *f, ...) { int e = errno; size_t l = strlen(g_technik); va_list v; va_start(v, f); if (l + 400 < sizeof g_technik) { vsnprintf(g_technik + l, 400, f, v); strcat(g_technik, "; "); } va_end(v); errno = e; }
static char SONY_LOG[1600]; static void sony_log(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void sony_log(const char *f, ...) { va_list v; va_start(v, f); vsnprintf(SONY_LOG, sizeof SONY_LOG, f, v); va_end(v); if (LAUT) printf("  # %s\n", SONY_LOG); }
static antwort sony_antwort(arena *a, int c, const char *t) { antwort r = { 0 }; r.code = c; r.text = a_kopie(a, t); if (LAUT && c >= 400) printf("  # %s (%s)\n", t, g_technik); g_technik[0] = 0; return r; }
static antwort sony_antwort_art(arena *a, int c, const char *t, unsigned art) { antwort r = sony_antwort(a, c, t); r.art = art; return r; }
#define SA(de, en) (SP_EN ? (en) : (de))
#define P4_ARBEIT "/user/data/ps5cleanup_ps4tr"
#define P4_MP "/mnt/pfs/ps5cleanup_ps4tr"
static int p4_kaputt; static char OFFEN[700]; static int SPIELE_AUF;   /* so viele Spiel-Abbilder wurden geöffnet */
static bool p4_bereit(void) { return true; }
static int p4_belegt(const char *k) { return BELEGT && !strcmp(BELEGT, k); }
typedef int p4_rechte; static void p4_rechte_holen(p4_rechte *r) { *r = 1; } static void p4_rechte_zurueck(const p4_rechte *r) { (void)r; }
static bool p4_oeffnen(const char *z, const unsigned char *sk, char *grund, size_t gl)
{
    size_t n = 0; unsigned char *b = lies(w_(z), &n); const bool titel_ = b && n > 20 && l32(b + 16) == 0x8D1F8D08u;
    snprintf(grund, gl, "Test: Abbild geht nicht auf"); if (KEIN_ABBILD) { p4_kaputt = 1; return false; }
    if (sk[0x20] == 'X' || (titel_ && NICHT_LESBAR == 99) || (titel_ && NICHT_LESBAR >= 0 && memmem(b, n, np4(NICHT_LESBAR), 12))) { p4_kaputt = 1; return false; }
    if (OFFEN[0]) { FEHLER++; printf("FAIL ein Abbild ist noch eingehängt: %s\n", OFFEN); }
    if (MERKER && !da(w_(MERKER))) { FEHLER++; printf("FAIL eingehängt ohne Merker: %s\n", z); }
    bef(a_fmt(TT, "mkdir -p '%s'", w_(P4_MP))); snprintf(OFFEN, sizeof OFFEN, "%s", w_(z));
    SPIELE_AUF += titel_;
    if (titel_) { const size_t tr = n > 16 + TRANS && l32(b + n - TRANS) == 0x2A2181D0u ? TRANS : 0; schreib(w_(P4_MP "/TRPTITLE.DAT"), b + 16, n - 16 - tr); if (tr) schreib(w_(P4_MP "/TRPTRANS.DAT"), b + n - tr, tr); }
    else if (n > 16) schreib(w_(P4_MP "/TRPUSER.DAT"), b + 16, n - 16);
    return true;
}
static bool p4_aushaengen(void)
{
    if (KLEMMT > 0) { KLEMMT--; return false; }
    if (KLEMMT_SPIEL > 0 && da(w_(P4_MP "/TRPTITLE.DAT"))) { KLEMMT_SPIEL--; return false; }
    if (da(w_(P4_MP "/TRPUSER.DAT")) && (da(w_(P4_MP "/TRPTITLE.DAT")) || da(w_(P4_MP "/TRPTRANS.DAT")))) { FEHLER++; printf("FAIL im Abbild der Liste liegt noch der Fortschritt des Spiels, aus dem es entstand\n"); }
    size_t n = 0; unsigned char *b = lies(w_(P4_MP "/TRPUSER.DAT"), &n); static unsigned char beide[1 << 18];
    if (!b && (b = lies(w_(P4_MP "/TRPTITLE.DAT"), &n)) != NULL) { size_t m = 0; memcpy(beide, b, n); b = lies(w_(P4_MP "/TRPTRANS.DAT"), &m); if (b) memcpy(beide + n, b, m); b = beide; n += m; }
    if (b) abbild(OFFEN, b, n); else abbild(OFFEN, "", 0);
    unlink(w_(P4_MP "/TRPUSER.DAT")); unlink(w_(P4_MP "/TRPTITLE.DAT")); unlink(w_(P4_MP "/TRPTRANS.DAT")); OFFEN[0] = 0;
    if (rmdir(w_(P4_MP)) != 0) { FEHLER++; printf("FAIL im Abbild blieb etwas liegen\n"); }
    return true;
}
static int t_unlink(const char *p) { if (OFFEN[0] && !strcmp(p, OFFEN)) { FEHLER++; printf("FAIL entfernt, obwohl noch eingehängt: %s\n", p); } if (BLEIBT && strstr(p, BLEIBT)) { errno = EPERM; return -1; } return unlink(p); }
#define open(p, ...) (open)(w_(p), __VA_ARGS__)
#define stat(p, s) (stat)(w_(p), s)
#define lstat(p, s) (lstat)(w_(p), s)
#define unlink(p) t_unlink(w_(p))
#define rename(a, b) (rename)(w_(a), w_(b))
#define mkdir(p, m) (mkdir)(w_(p), m)
#define rmdir(p) (rmdir)(w_(p))
#define opendir(p) (opendir)(w_(p))
#define chown(p, u, g) (chown)(w_(p), u, g)
#define chmod(p, m) (chmod)(w_(p), m)
#include "../../app/ps4tr_konsole.h"
#undef open
#undef stat
#undef lstat
#undef unlink
#undef rename
#undef mkdir
#undef rmdir
#undef opendir
#undef chown
#undef chmod
static antwort t_abgleich(arena *a, const char *k, const char *modus, const char *csv)
{
    if (ABSTURZ) _exit(9);
    if (NEIN || (NEIN_STAND && !strcmp(k, NEIN_STAND) && !strcmp(modus, "stand"))) return sony_antwort(a, 550, "550 Liste der PS4-Spiele nicht lesbar - nichts geändert");
    struct stat v, n; const char *p = R(VERB(TT, zo(k), "/trophy.img")); const bool da1 = stat(p, &v) == 0; const antwort r = ps4tr_abgleich(a, k, modus, csv); const bool da2 = stat(p, &n) == 0;
    ABGLEICHE += da1 != da2 || (da1 && v.st_ino != n.st_ino);
    return r;
}

/* ---- die Konsole */
static void ordner(const char *p) { bef(a_fmt(TT, "mkdir -p '%s'", R(p))); }
static void liste4(int i) { const char *p = VERB(TT, "/user/trophy/conf/", np4(i)); ordner(p); schreib(VERB(TT, p, "/TROPHY.TRP"), np4(i), 12); }
static void spiel4(const char *k, int i) { static unsigned char d[1 << 14]; int g[4]; grade(i, g); ordner(ord4(k, np4(i))); abbild(VERB(TT, ord4(k, np4(i)), "/trophy.img"), d, titel(d, k, np4(i), g)); schluessel(ord4(k, np4(i)), 'S'); liste4(i); }
static void zaehler(const char *k, const int *sp, int n)   /* Gesamtzähler, wie ihn die PS5 zu diesen Spielen führt */
{
    static unsigned char t[1 << 14], d[0x240 + 64 * 0x110]; int g[4] = { 0 }, sum[4] = { 0 }; const char *w; size_t tn = titel(t, k, "NPWR00000_00", g); size_t m = (size_t)kern_trpuser_neu(t, tn, d, sizeof d, &w);
    for (int i = 0; i < n; i++) { unsigned char e[0x110]; grade(sp[i], g); tn = titel(t, k, np4(sp[i]), g); kern_trpuser_eintrag_aus(t, tn - TRANS, t + tn - TRANS, TRANS, e, NULL, &w); memcpy(e + 0xD8, t + tn - TRANS + TRANS_ZEIT, 8); kern_trpuser_eintragen(d, m, sizeof d, e, sizeof e, NULL, &m, &w); for (int s = 0; s < 4; s++) sum[s] += g[s]; }
    ordner(zo(k)); abbild(VERB(TT, zo(k), "/trophy.img"), d, m); schluessel(zo(k), 'K'); zusammen(k, sum);
}
static const char *ord5(const char *k, int i) { return a_fmt(TT, "/user/home/%s/trophy2/nobackup/data/%s", k, np5(i)); }
static void spiel5(const char *k, int i) { ordner(ord5(k, i)); schreib(VERB(TT, ord5(k, i), "/TRPTITLE.DAT"), np5(i), 12); const char *c = VERB(TT, "/user/trophy2/nobackup/conf/", np5(i)); ordner(c); schreib(VERB(TT, c, "/TROPHY.UCP"), np5(i), 12); }
static void alles_weg(const char *k)   /* wie "Alles bereinigen": alle Trophäen des Kontos und die Listen; danach legt die PS5 selbst etwas Leeres an */
{
    bef(a_fmt(TT, "rm -rf '%s/user/home/%s/trophy' '%s/user/home/%s/trophy2' '%s/user/trophy/conf'/* '%s/user/trophy2/nobackup/conf'/*", W, k, W, k, W, W)); ordner(a_fmt(TT, "/user/home/%s/trophy/data", k));
    if (!LEER_ART) return;
    ordner(zo(k)); if (LEER_ART == 1) { zaehler(k, NULL, 0); unlink(R(VERB(TT, zo(k), "/trpsummary.dat"))); } else { abbild(VERB(TT, zo(k), "/trophy.img"), "", 0); schluessel(zo(k), 'K'); }
}
/* die Übersicht der PS5: lädt sie, und welche Spiele zeigt sie? NULL = lädt; sonst der Grund. maske: Bit i = PS4-Spiel i, Bit 16+i = PS5-Spiel i */
static const char *uebersicht(const char *k, unsigned *maske)
{
    *maske = 0; size_t n = 0; { unsigned char *s = lies(VERB(TT, zo(k), "/sealedkey"), &n); if (da(VERB(TT, zo(k), "/trophy.img")) && (!s || n != 0x60 || s[0x20] == 'X')) return "Sonys Liste lässt sich nicht öffnen"; } n = 0;
    unsigned char *q = inhalt(VERB(TT, zo(k), "/trophy.img"), &n), *d = a_hole(TT, n + 1); if (q) memcpy(d, q, n); int sum[4] = { 0 }, zahl = 0;
    for (int i = 0; i < 16; i++) {
        unsigned char e[0x110]; const char *g; int gr[4]; const bool f = da(ord4(k, np4(i))), voll = da(VERB(TT, ord4(k, np4(i)), "/trophy.img")), in = q && n && kern_trpuser_eintrag(d, n, np4(i), e, sizeof e, &g) == 1;
        if (f != voll) return a_fmt(TT, "leerer Fortschritt-Ordner von PS4-Spiel %d", i);
        if (f && !in) return a_fmt(TT, "PS4-Spiel %d hat Fortschritt, steht aber nicht in Sonys Liste", i);
        if (!f && in) return a_fmt(TT, "PS4-Spiel %d steht in Sonys Liste ohne Fortschritt", i);
        if (!f) continue;
        if (!da(a_fmt(TT, "/user/trophy/conf/%s/TROPHY.TRP", np4(i)))) return a_fmt(TT, "Trophäen-Liste von PS4-Spiel %d fehlt", i);
        size_t tn = 0; unsigned char *t = inhalt(VERB(TT, ord4(k, np4(i)), "/trophy.img"), &tn); if (kern_trptitle_erspielt(t, tn, gr, &g) < 0) return "Fortschritt unlesbar";
        { unsigned char x[0x110]; if (kern_trpuser_eintrag_aus(t, tn - TRANS, t + tn - TRANS, TRANS, x, NULL, &g) || memcmp(x, e, 0xD8) || memcmp(x + 0xE0, e + 0xE0, 0x30)) return a_fmt(TT, "PS4-Spiel %d: Eintrag passt nicht zum Fortschritt", i); }
        if (tn < TRANS || memcmp(t + tn - TRANS + TRANS_ZEIT, e + 0xD8, 8)) return a_fmt(TT, "PS4-Spiel %d: die Uhrzeit in Sonys Liste ist nicht die des Spiels (F-122)", i);
        for (int s = 0; s < 4; s++) { if ((int)l32(e + 0xB0 + 4 * s) != gr[s]) return a_fmt(TT, "PS4-Spiel %d: Eintrag zählt anders als der Fortschritt", i); sum[s] += gr[s]; }
        if (da(a_fmt(TT, "%s/trophy.img.ps5c_alt", ord4(k, np4(i))))) return "aufgehobener alter Stand blieb liegen";
        *maske |= 1u << i; zahl++;
    }
    if (q && n && kern_trpuser_anzahl(d, n) != zahl) return "Sonys Liste führt andere Spiele";
    if (zahl) { int sw[4], ges[4]; size_t sn; unsigned char *sd = lies(VERB(TT, zo(k), "/trpsummary.dat"), &sn); if (!sd || kern_trpsummary_werte(sd, sn, sw) != 1) return "Zusammenfassung fehlt";
                if (memcmp(sw, sum, sizeof sw) || !kern_trpuser_summe(d, n, ges) || memcmp(ges, sum, sizeof ges)) return "Summe der Trophäen stimmt nicht"; }
    for (int i = 0; i < 15; i++) { if (!da(ord5(k, i))) continue; if (!da(a_fmt(TT, "/user/trophy2/nobackup/conf/%s/TROPHY.UCP", np5(i)))) return a_fmt(TT, "Trophäen-Liste von PS5-Spiel %d fehlt", i); *maske |= 1u << (16 + i); }
    return NULL;
}
static void soll(const char *k, unsigned m, const char *was) { unsigned ist; const char *g = uebersicht(k, &ist); pruefe(!g && ist == m, a_fmt(TT, "%s%s%s%s", was, g ? " - " : ist != m ? a_fmt(TT, " - zeigt %08x statt %08x", ist, m) : "", g ? g : "", g || ist != m ? VERB(TT, " (", LETZT, ")") : "")); }
static bool gemeint(const char *schl, const char *k, unsigned m)   /* angehakt wird nur der Fortschritt selbst - alles andere muss Cleanup mitnehmen */
{
    for (int i = 0; i < 16; i++) if ((m >> i & 1) && strstr(schl, ord4(k, np4(i)))) return true;
    for (int i = 0; i < 15; i++) if ((m >> (16 + i) & 1) && strstr(schl, ord5(k, i))) return true;
    return false;
}
static time_t LETZTE;   /* die Ablagen heißen nach der Sekunde des Laufs - zwei Sicherungen in derselben gibt es an der Konsole nicht */
static int sichern(const char *k, unsigned m) { while (time(NULL) == LETZTE) usleep(20000); LETZTE = time(NULL); VERSUCHE { kern_suche_funde(K); } FANGE { printf("FAIL Suche %s\n", ausn_text); FEHLER++; } ENDE_VERSUCHE; int n = 0; for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->SiWahl = f->PfadeBasis.n && gemeint(f->PfadeBasis.e[0], k, m); n += f->SiWahl; } LETZT[0] = 0; ablauf_sichern(&A, false, true); return n; }
static int holen(const char *k, unsigned m) { ablauf_rueck *z = NULL; const char *g = NULL; int n = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g), w = 0; for (int i = 0; i < n; i++) { z[i].wahl = gemeint(z[i].e->schluessel, k, m); w += z[i].wahl; } LETZT[0] = 0; ablauf_wiederherstellen(&A, z, n); return w; }
/* löschen mit dem echten Kern: nachschauen, den Fortschritt anhaken, löschen */
static ergebnis loeschen(const char *k, unsigned m)
{
    ergebnis e; memset(&e, 0, sizeof e);
    VERSUCHE { kern_suche_funde(K); for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f->PfadeBasis.n && !f->Gesperrt && gemeint(f->PfadeBasis.e[0], k, m); } kern_abhaengige_mitnehmen(K); e = kern_fuehre_loeschung(K, NULL, NULL); }
    FANGE { printf("FAIL Löschen %s\n", ausn_text); FEHLER++; } ENDE_VERSUCHE;
    return e;
}
static int angeboten(const char *teil) { int n = 0; VERSUCHE { kern_suche_funde(K); } FANGE { n = -1; } ENDE_VERSUCHE; for (int i = 0; n >= 0 && i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) n += strstr(f->PfadeBasis.e[j], teil) != NULL; } return n; }
static void neue_sicherung(void) { bef(a_fmt(TT, "rm -rf '%s/mnt/usb0'/*", W)); }
#define P4(i) (1u << (i))
#define P5(i) (1u << (16 + (i)))
#define ALLE4 0x1Fu
#define ALLE5 (0x1Fu << 16)
static unsigned ZUF = 4711; static unsigned zufall(unsigned n) { ZUF = ZUF * 1103515245u + 12345u; return (ZUF >> 16) % n; }

static void nicht_warten(void *c, int ms) { (void)c; (void)ms; }
static antwort frei_(arena *a, const char *k) { (void)k; return sony_antwort(a, 200, "200 frei"); }
static bool STOPP; static void fortschritt_cb(void *c, int nr, int von, const eintrag *f) { (void)c; (void)von; (void)f; if (STOPP && nr == 1) K->anhalten = true; }
static void liste_kaputt_name(unsigned char *d, size_t n) { for (size_t i = 0x30; i + 16 < n; i++) if (!memcmp(d + i, np4(0), 12)) { unsigned char *c = a_hole(TT, n); memcpy(c, d, n); c[i + 12] = 'X'; abbild(VERB(TT, zo(K1), "/trophy.img"), c, n); return; } }
static void kaputt_liste(const char *k, const int *sp, int n, const int *da_, int dn)   /* Sonys Liste nennt sp, auf der PS5 liegen die Trophäen von da_ */
{
    bef(a_fmt(TT, "rm -rf '%s/user/home/%s/trophy/data'/* '%s/user/trophy/conf'/*", W, k, W)); for (int i = 0; i < dn; i++) spiel4(k, da_[i]); zaehler(k, sp, n);
}
/* dieses Spiel lässt sich nicht löschen (in keinem Konto) */
static const char *FEST; static antwort (*befehl_frei)(zugriff *, arena *, const char *, const char *);
static antwort befehl_fest(zugriff *z, arena *a, const char *b, const char *p) { if (FEST && p && strstr(p, "/trophy/data/") && strstr(p, FEST) && (!strcmp(b, BEF_DELE) || !strcmp(b, BEF_RMD) || !strcmp(b, BEF_RMDA))) return sony_antwort(a, 550, "550 Test: nicht löschbar"); return befehl_frei(z, a, b, p); }
static bool BREMSE; static bool knapp(const char **g) { int n = 0; for (int i = 0; i < 5; i++) n += da(ord4(K1, np4(i))); if (g) *g = "Test"; return BREMSE && n < 5; }
static void abbild_kaputt(const char *k) { schluessel(zo(k), 'X'); }
static void reparieren(const char *k, unsigned m, const char *was)
{
    size_t n0[16] = { 0 }; static unsigned char alt[16][1 << 14]; for (int i = 0; i < 16; i++) { unsigned char *q = lies(VERB(TT, ord4(k, np4(i)), "/trophy.img"), &n0[i]); if (q) memcpy(alt[i], q, n0[i]); else n0[i] = 0; }
    kern_suche_funde(K); A.tr_gefragt = false; LETZT[0] = 0; FRAGE[0] = 0; ablauf_trophaeen_pruefen(&A); soll(k, m, was);
    bool gleich = true; for (int i = 0; i < 16; i++) { size_t n = 0; unsigned char *q = lies(VERB(TT, ord4(k, np4(i)), "/trophy.img"), &n); if (!q) n = 0; if (n != n0[i] || (q && memcmp(q, alt[i], n))) gleich = false; }
    pruefe(gleich && strstr(FRAGE, "reparieren?") && strstr(LETZT, "repariert:"), a_fmt(TT, "   gefragt, repariert, die Trophäen selbst sind unverändert (%s | %s)", FRAGE, LETZT));
}
int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0); TT = arena_neu(); const char *home = getenv("HOME"); W = VERB(TT, home ? home : ".", "/ps5c-test/trophaeen/w"); LAUT = getenv("LAUT") != NULL;
    bef(a_fmt(TT, "chmod -R u+w '%s' 2>/dev/null; rm -rf '%s'; mkdir -p '%s/mnt/usb0' '%s/system' '%s/user/app' '%s/data' '%s/user/data' '%s/user/trophy/conf' '%s/user/trophy2/nobackup/conf'", W, W, W, W, W, W, W, W, W));
    setenv("SICH_OHNE_BESITZER", "1", 1); zugriff_ps4tr_eintrag = ps4tr_eintrag; zugriff_ps4tr_pruefen = ps4tr_pruefen; zugriff_ps4tr_abgleich = t_abgleich; zugriff_ps4tr_lage = ps4tr_lage; zugriff_ps4tr_frei = frei_;
    datei_optionen op; memset(&op, 0, sizeof op); op.wurzel = W; op.sortiert = true; op.test_einspielungen = true; K = kern_neu(zugriff_datei(&op));
    ablauf_ui ui = { u_wahl, u_text, u_log, u_stand, u_fertig, u_fehler, NULL, NULL, NULL, u_rueck }; ablauf_init(&A, K, &ui); K->Fortschritt = fortschritt_cb; K->warte = nicht_warten;
    static const int fuenf[5] = { 0, 1, 2, 3, 4 };
    #define FRISCH(k) do { alles_weg(k); for (int i_ = 0; i_ < 5; i_++) { spiel4(k, i_); spiel5(k, i_); } zaehler(k, fuenf, 5); } while (0)

    /* 1. da_Chris86s Beispiel 13:32: je fünf Spiele; fünf PS4 löschen -> nur die PS5; drei PS5 und vier PS4 löschen -> genau der Rest; alles wieder zurück */
    FRISCH(K1); soll(K1, ALLE4 | ALLE5, "Ausgangslage: je fünf PS4- und PS5-Spiele");
    {   /* NEU 2.1 (F-122): der Eintrag, den Cleanup baut, gegen den der PS5 - echte Dateien von da_Chris86s Konsolen (13.60, 14.42), jedes Byte, ohne Ausnahme */
        const char *el = getenv("ECHT_LOKAL"); char o[600]; snprintf(o, sizeof o, "%s/../ps4_paare", el ? el : "/gibt es nicht"); DIR *v = opendir(o); struct dirent *e; int paare = 0;
        while (v && (e = readdir(v)) != NULL) {
            if (e->d_name[0] == '.') continue;
            static unsigned char b[3][1 << 18]; size_t n[3] = { 0 }; static const char *const N[3] = { "TRPTITLE.DAT", "TRPTRANS.DAT", "TRPUSER.DAT" }; char q[1000];
            for (int i = 0; i < 3; i++) { snprintf(q, sizeof q, "%s/%s/%s", o, e->d_name, N[i]); FILE *f = fopen(q, "rb"); if (f) { n[i] = fread(b[i], 1, sizeof b[i], f); fclose(f); } }
            if (!n[0]) continue;
            unsigned char x[0x110], y[0x110]; const char *g = NULL; const int r = kern_trpuser_eintrag_aus(b[0], n[0], b[1], n[1], x, NULL, &g); int ab = -1; paare++;
            if (!r && kern_trpuser_eintrag(b[2], n[2], (const char *)x + 0x10, y, sizeof y, &g) == 1) { ab = 0; for (int i = 0; i < 0x110; i++) ab += x[i] != y[i]; }
            pruefe(ab == 0 && !kern_trpuser_zeit_fremd(y), a_fmt(TT, "echtes Paar %s: der gebaute Eintrag ist Byte für Byte der der PS5 (%d anders%s%s)", e->d_name, ab, g ? ", " : "", g ? g : ""));
        }
        if (v) closedir(v);
        if (!el) printf("--   echte Dateien der PS5 nicht geprüft (ECHT_LOKAL nicht gesetzt)\n"); else pruefe(paare >= 10, a_fmt(TT, "echte Paare gefunden: %d", paare));
        /* so sah die Liste der .44 am 2.1.2027 nach dem Zurückholen aus: alles richtig, nur die Uhrzeit eines Spiels ist die von Cleanup */
        SPIELE_AUF = 0; antwort l = ps4tr_lage(TT, K1); pruefe(l.code == 200 && !strcmp(l.text, "200 0 0 0 0 0") && SPIELE_AUF == 0, a_fmt(TT, "heile Liste: nichts zu melden, kein Spiel dafür geöffnet (%s, %d)", l.text, SPIELE_AUF));
        for (int art = 0; art < 2; art++) {
            FRISCH(K1); size_t m = 0; unsigned char *d = inhalt(VERB(TT, zo(K1), "/trophy.img"), &m), *c = a_hole(TT, m); memcpy(c, d, m);
            for (size_t i = 0x240; i + 0x110 <= m; i += 0x110) if (!memcmp(c + i + 0x10, np4(2), 12)) { if (art) c[i + 0x70] ^= 1; s64(c + i + 0xD8, 0x00e32410c60aeb80ull); }
            sleep(1); abbild(VERB(TT, zo(K1), "/trophy.img"), c, m); unsigned ist; const char *g = uebersicht(K1, &ist); pruefe(g && strstr(g, art ? "passt nicht zum Fortschritt" : "F-122"), "falscher Eintrag in Sonys Liste: die Übersicht lädt nicht");
            SPIELE_AUF = 0; l = ps4tr_lage(TT, K1); pruefe(l.code == 200 && !strcmp(l.text, "200 0 0 0 1 0") && SPIELE_AUF == 1 && strstr(SONY_LOG, np4(2)) && strstr(SONY_LOG, "Uhrzeit"), a_fmt(TT, "   das Nachschauen erkennt es und nennt das Spiel (%s; %s)", l.text, SONY_LOG));
            A.tr_gefragt = false; FRAGE[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); pruefe(FRAGE[0], "   Cleanup fragt, ob es reparieren soll"); soll(K1, ALLE4 | ALLE5, "   repariert");
        }
        /* Prüfung 813 P3-1: auffällige Uhrzeit, aber das Spiel lässt sich nicht öffnen bzw. sein Abbild nicht mehr schließen - nie "in Ordnung", nie "repariert" */
        for (int art = 0; art < 4; art++) {
            FRISCH(K1); size_t m = 0; unsigned char *d = inhalt(VERB(TT, zo(K1), "/trophy.img"), &m), *c = a_hole(TT, m); memcpy(c, d, m);
            for (size_t i = 0x240; i + 0x110 <= m; i += 0x110) {
                if (!memcmp(c + i + 0x10, np4(2), 12)) { if (art == 3) s64(c + i + 0xA0, 0x00e32410c60aeb80ull); else s64(c + i + 0xD8, 0x00e32410c60aeb80ull); }
                if (art == 2 && !memcmp(c + i + 0x10, np4(1), 12)) memcpy(c + i + 0x10, "NPWR77777_00", 12);   /* dazu ein verwaister Eintrag: der allein lässt sich reparieren */
            }
            sleep(1); abbild(VERB(TT, zo(K1), "/trophy.img"), c, m); SONY_LOG[0] = 0;
            if (art == 3) {   /* Uhrzeit richtig, etwas anderes im Eintrag nicht: eigene Zeile */
                l = ps4tr_lage(TT, K1); pruefe(!strcmp(l.text, "200 0 0 0 1 0") && strstr(SONY_LOG, np4(2)) && strstr(SONY_LOG, "passt nicht zum Spiel") && !strstr(SONY_LOG, "Uhrzeit"), a_fmt(TT, "Eintrag falsch, Uhrzeit richtig: eigene Meldung (%s; %s)", l.text, SONY_LOG));
                A.tr_gefragt = false; FRAGE[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); pruefe(FRAGE[0], "   Cleanup fragt"); soll(K1, ALLE4 | ALLE5, "   repariert"); continue;
            }
            if (art == 1) KLEMMT_SPIEL = 1; else NICHT_LESBAR = 2;
            l = ps4tr_lage(TT, K1); const int orph = art == 2; pruefe(!strcmp(l.text, orph ? "200 1 1 0 0 1" : "200 0 0 0 0 1"), a_fmt(TT, "auffällige Uhrzeit, Spiel %s: als nicht geprüft gemeldet (%s)", art == 1 ? "klemmt beim Schließen" : "nicht lesbar", l.text));
            if (art == 1) {   /* lässt sich das Abbild der Liste selbst nicht gleich wieder schließen, ist sie deshalb nicht kaputt: keine Frage nach einer Reparatur */
                pruefe(KLEMMT_SPIEL == 0 && (!p4_haengt || p4_schliessen()), "   das Abbild des Spiels geht danach wieder zu"); FRISCH(K1); sleep(1); { size_t q = 0; unsigned char *y = inhalt(VERB(TT, zo(K1), "/trophy.img"), &q); abbild(VERB(TT, zo(K1), "/trophy.img"), y, q); }
                KLEMMT = 1; l = ps4tr_lage(TT, K1); pruefe(l.code == 550 && strstr(l.text, "schließen") && KLEMMT == 0, a_fmt(TT, "Abbild der Liste klemmt einmal beim Schließen: nicht als kaputt gemeldet (%d %s)", l.code, l.text)); KLEMMT = 0; pruefe(!p4_haengt || p4_schliessen(), "   danach wieder zu"); continue;
            }
            A.tr_gefragt = false; FRAGE[0] = 0; LETZT[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); NICHT_LESBAR = -1;
            if (!orph) pruefe(!FRAGE[0], "   nichts, was Cleanup reparieren könnte: keine Frage");
            else pruefe(FRAGE[0] && strstr(LETZT, "nicht repariert"), a_fmt(TT, "   dazu ein verwaister Eintrag: gefragt, danach nicht als repariert gemeldet (%s)", LETZT));
        }
        /* Prüfung 813 P3-2: TRPTRANS.DAT fehlt, ist abgeschnitten, fremd oder nennt ein anderes Spiel - dann gibt es keinen Eintrag, nie einen halben */
        {   static unsigned char b[1 << 16], r[TRANS]; const int st[4] = { 1, 0, 2, 3 }; const size_t n = titel(b, K1, np4(0), st) - TRANS; unsigned char x[0x110]; const char *g = NULL;
            pruefe(kern_trpuser_eintrag_aus(b, n, b + n, TRANS, x, NULL, &g) == 0 && !memcmp(x + 0xD8, b + n + TRANS_ZEIT, 8), "TRPTRANS.DAT heil: Eintrag mit ihrer Uhrzeit");
            static const char *const WAS[] = { "fehlt", "ist leer", "ist abgeschnitten (nur der Kopf)", "ist abgeschnitten (ohne das letzte Stück)", "hat einen fremden Kopf", "hat keinen Block Art 2", "hat keinen Block Art 0x100", "nennt ein anderes Spiel", "hat die Uhrzeit 0" };
            for (int i = 0; i < 9; i++) {
                memcpy(r, b + n, TRANS); size_t rn = TRANS; const unsigned char *q = r;
                switch (i) { case 0: q = NULL; break; case 1: rn = 0; break; case 2: rn = 0x30; break; case 3: rn = 0x160; break; case 4: r[0] ^= 1; break;
                             case 5: s32(r + 0x50, 7); break; case 6: s32(r + 0x70, 7); break; case 7: r[0x174] ^= 1; break; default: memset(r + TRANS_ZEIT, 0, 8); }
                g = NULL; const int e2 = kern_trpuser_eintrag_aus(b, n, q, rn, x, NULL, &g); pruefe(e2 == -1 && g && strstr(g, "TRPTRANS.DAT"), a_fmt(TT, "TRPTRANS.DAT %s: kein Eintrag (%d, %s)", WAS[i], e2, g ? g : ""));
            }
        }
        FRISCH(K1);
    }
    pruefe(angeboten("sce_trop") == 0 && angeboten("/trophy/data/NPWR") == 5, "der Gesamtzähler steht nicht in der Liste, die fünf PS4-Spiele schon (F-116)");
    pruefe(sichern(K1, ALLE4 | ALLE5) == 10 && strstr(LETZT, "Sicherung fertig"), a_fmt(TT, "zehn Spiele angehakt und gesichert (%s)", LETZT));
    { ablauf_rueck *z = NULL; const char *g = NULL; int n = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g), zt = 0; for (int i = 0; i < n; i++) zt += strstr(z[i].e->schluessel, "sce_trop") != NULL; pruefe(n > 0 && zt == 0, "der Gesamtzähler liegt auch nicht in der Sicherung"); }
    ABGLEICHE = 0; ergebnis e = loeschen(K1, P4(0) | P4(1) | P4(2) | P4(3) | P5(0) | P5(1) | P5(2)); soll(K1, P4(4) | P5(3) | P5(4), a_fmt(TT, "vier PS4- und drei PS5-Spiele gelöscht: genau der Rest (Fehler %d, unverändert %d)", e.Fehler, e.Unveraendert));
    pruefe(ABGLEICHE == 1, a_fmt(TT, "Sonys Liste dafür nur einmal geschrieben (%d)", ABGLEICHE));
    holen(K1, P4(2) | P5(0)); soll(K1, P4(4) | P4(2) | P5(3) | P5(4) | P5(0), "ein PS4- und ein PS5-Spiel zurück, gemischt");
    holen(K1, P4(0) | P4(1) | P4(3) | P5(1) | P5(2)); soll(K1, ALLE4 | ALLE5, "der Rest zurück: alles wieder da");
    for (int i = 0; i < 5; i++) { loeschen(K1, P4(i)); soll(K1, (ALLE4 & ~((2u << i) - 1)) | ALLE5, a_fmt(TT, "PS4-Spiele einzeln nacheinander löschen: %d%s", i + 1, i == 4 ? " - auch das letzte (bis 2.0 ging es nicht allein)" : "")); }
    holen(K1, ALLE4); soll(K1, ALLE4 | ALLE5, "danach alle fünf zurück"); loeschen(K1, ALLE4); soll(K1, ALLE5, "alle fünf PS4-Spiele auf einmal gelöscht: nur die PS5-Spiele"); holen(K1, P4(1)); soll(K1, ALLE5 | P4(1), "eines davon zurück");

    /* 2. nach kompletter Säuberung, mit jeder Art, wie die PS5 den Gesamtzähler danach selbst anlegt */
    for (LEER_ART = 0; LEER_ART < 3; LEER_ART++) {
        static const char *const art[3] = { "PS5 legte nichts an", "PS5 legte eine leere Liste an", "PS5 legte ein Abbild ohne Liste an" };
        alles_weg(K1); soll(K1, 0, a_fmt(TT, "alles gelöscht (%s)", art[LEER_ART]));
        holen(K1, P4(3)); soll(K1, P4(3), a_fmt(TT, "nur ein PS4-Spiel zurück (%s)", art[LEER_ART]));
        holen(K1, P5(4)); soll(K1, P4(3) | P5(4), "danach nur ein PS5-Spiel dazu");
        holen(K1, P4(0) | P4(4) | P5(1)); soll(K1, P4(3) | P5(4) | P4(0) | P4(4) | P5(1), "danach zwei PS4- und ein PS5-Spiel dazu");
        holen(K1, ALLE4 | ALLE5); soll(K1, ALLE4 | ALLE5, "zuletzt alles angehakt: alles da");
    }
    /* 3. Sicherungen von 1.9 und 2.0: der Gesamtzähler liegt darin (er wird nicht mehr gebraucht und nicht angeboten), oder den Spielen fehlt ihr Eintrag */
    for (int alt = 0; alt < 3; alt++) {
        LEER_ART = alt; FRISCH(K1); neue_sicherung(); sichern(K1, ALLE4 | ALLE5);
        bef(a_fmt(TT, "f=$(ls '%s'/mnt/usb0/PS5-Cleanup-Sicherung/*/inhalt.json); python3 - \"$f\" %d <<'E'\nimport json,sys,copy\nj=json.load(open(sys.argv[1],encoding='utf-8')); a=int(sys.argv[2])\n"
                      "if a!=1:\n  e=copy.deepcopy([x for x in j['eintraege'] if '/trophy/data/NPWR' in x['schluessel']][0]); t=json.dumps(e).replace(e['schluessel'].split('/')[-1],'sce_trop'); e=json.loads(t); j['eintraege'].append(e)\n"
                      "if a:\n  t=json.dumps(j); j=json.loads(t.replace('ps4tr','ps4xx'))\njson.dump(j,open(sys.argv[1],'w',encoding='utf-8'))\nE", W, alt));
        ablauf_rueck *z = NULL; const char *g = NULL; int n = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &g), zt = 0; for (int i = 0; i < n; i++) zt += strstr(z[i].e->schluessel, "sce_trop") != NULL;
        pruefe(n >= 20 && zt == 0, a_fmt(TT, "ältere Sicherung (%s): %d Einträge, der Gesamtzähler ist nicht dabei", alt == 1 ? "ohne Einträge aus Sonys Liste" : alt ? "mit Gesamtzähler, ohne Einträge" : "mit Gesamtzähler", n));
        alles_weg(K1); holen(K1, P4(1) | P5(2)); soll(K1, P4(1) | P5(2), "nach kompletter Säuberung ein PS4- und ein PS5-Spiel zurück"); pruefe(strstr(LETZT, "Zurückgeholt: ") != NULL, a_fmt(TT, "und ohne Fehler (%s)", LETZT));
        holen(K1, P4(3) | P4(4)); soll(K1, P4(1) | P5(2) | P4(3) | P4(4), "zwei weitere PS4-Spiele dazu"); holen(K1, ALLE4); soll(K1, ALLE4 | P5(2), "der Rest dazu");
    }
    /* 4. ein Spiel lässt sich nicht lesen: nur dieses bleibt in der Sicherung, die anderen kommen zurück, und es wird gesagt */
    LEER_ART = 1; FRISCH(K1); neue_sicherung(); sichern(K1, ALLE4 | ALLE5);
    alles_weg(K1); NICHT_LESBAR = 2; holen(K1, P4(1) | P4(2) | P4(4)); NICHT_LESBAR = -1; soll(K1, P4(1) | P4(4), "Fortschritt eines Spiels unlesbar: die anderen zwei kommen zurück");
    pruefe(strstr(LETZT, "mit Fehlern") && strstr(LETZT, "1 nicht") && strstr(LETZT, "nicht in Sonys Liste eintragbar"), a_fmt(TT, "und die Meldung nennt das eine (%s)", LETZT));
    LEER_ART = 0; alles_weg(K1); NICHT_LESBAR = 1; holen(K1, P4(1) | P4(2) | P4(4)); NICHT_LESBAR = -1; soll(K1, P4(2) | P4(4), "das erste Spiel ist unlesbar: die anderen kommen trotzdem (Prüfung 806 P3-1)");
    /* Prüfung 806 P2-1: der Fortschritt liegt schon auf der PS5 ("war schon da"), Sonys Liste fehlt und lässt sich nicht anlegen - nie als gelungen melden */
    bef(a_fmt(TT, "rm -rf '%s'", R(zo(K1)))); NEIN = true; holen(K1, P4(2) | P4(4)); NEIN = false;
    pruefe(strstr(LETZT, "mit Fehlern") && strstr(LETZT, "2 nicht") && !strstr(LETZT, "schon da"), a_fmt(TT, "Liste geht nicht, Spiele waren schon da: als Fehler gemeldet (%s)", LETZT));
    NICHT_LESBAR = 4; holen(K1, P4(2) | P4(4)); NICHT_LESBAR = -1; pruefe(strstr(LETZT, "mit Fehlern") && strstr(LETZT, "1 nicht") && strstr(LETZT, np4(4)), a_fmt(TT, "eines davon kommt nicht in die Liste: genannt (%s)", LETZT));
    alles_weg(K1); NEIN = true; holen(K1, P4(0) | P4(3) | P5(1)); NEIN = false; soll(K1, P5(1), a_fmt(TT, "Sonys Liste lässt sich nicht schreiben: kein PS4-Spiel bleibt halb liegen, das PS5-Spiel kommt"));
    LEER_ART = 1;
    /* 5. Prüfung 805 Nr. 4: der Fortschritt war da und wird ersetzt, aber Sonys Liste nimmt das Spiel nicht - der vorherige Stand kommt zurück */
    FRISCH(K1); neue_sicherung(); sichern(K1, ALLE4);
    {   static unsigned char d[1 << 14]; int g[4] = { 0, 2, 2, 9 }; size_t n = titel(d, K1, np4(1), g); sleep(1); abbild(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), d, n);
        NICHT_LESBAR = 1; holen(K1, P4(1)); NICHT_LESBAR = -1; size_t m; unsigned char *q = inhalt(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), &m);
        pruefe(q && m == n && !memcmp(q, d, n) && !da(a_fmt(TT, "%s/trophy.img.ps5c_alt", ord4(K1, np4(1)))) && strstr(LETZT, "mit Fehlern"), a_fmt(TT, "ersetzter Fortschritt: Eintrag ging nicht, der vorherige Stand liegt wieder da (%s)", LETZT)); }
    FRISCH(K1); holen(K1, ALLE4); soll(K1, ALLE4 | ALLE5, "danach wieder alles in Ordnung");
    /* ein älterer oder neuerer Stand ersetzt den auf der PS5: danach zählt die Liste wie der zurückgeholte Fortschritt */
    {   static unsigned char d[1 << 14]; int g[4] = { 1, 2, 2, 9 }; size_t n = titel(d, K1, np4(1), g); sleep(1); abbild(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), d, n); holen(K1, P4(1));
        size_t m; unsigned char *q = inhalt(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), &m); pruefe(q && (m != n || memcmp(q, d, n)), "anderer Stand auf der PS5: der gesicherte liegt da"); soll(K1, ALLE4 | ALLE5, "und Sonys Liste zählt wie er"); }
    /* Prüfung 806 P2-2: das Programm endet, nachdem der Fortschritt ersetzt ist, aber bevor sein Eintrag steht - mit Gesamtzähler auf der PS5 und ohne */
    for (int ohne = 0; ohne < 2; ohne++) {
        static unsigned char d[1 << 14]; int g[4] = { 0, 2, 2, 9 }; size_t n = titel(d, K1, np4(1), g); FRISCH(K1); sleep(1); abbild(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), d, n);
        if (ohne) bef(a_fmt(TT, "rm -rf '%s'", R(zo(K1))));
        fflush(stdout); pid_t kind = fork(); if (!kind) { ABSTURZ = true; holen(K1, P4(1)); _exit(0); }
        int st = 0; waitpid(kind, &st, 0); const bool lag = da(a_fmt(TT, "%s/trophy.img.ps5c_alt", ord4(K1, np4(1))));
        ablauf_rueck *z = NULL; const char *gr = NULL; int nz = ablauf_rueck_liste(&A, "/mnt/usb0", &z, &gr), erneut = 0; for (int i = 0; i < nz; i++) if (z[i].erneut && strstr(z[i].e->schluessel, ord4(K1, np4(1)))) erneut++;
        size_t m; unsigned char *q = inhalt(VERB(TT, ord4(K1, np4(1)), "/trophy.img"), &m);
        pruefe(WEXITSTATUS(st) == 9 && lag && erneut == 1 && q && m == n && !memcmp(q, d, n) && !da(a_fmt(TT, "%s/trophy.img.ps5c_alt", ord4(K1, np4(1)))), a_fmt(TT, "mitten im Zurückholen beendet (%s Gesamtzähler): beim nächsten Mal liegt der vorherige Stand wieder da und der Eintrag ist vorgemerkt (%d %d %d)", ohne ? "ohne" : "mit", WEXITSTATUS(st), lag, erneut));
        holen(K1, ohne ? ALLE4 : P4(1)); soll(K1, ALLE4 | ALLE5, "danach zurückgeholt: alles in Ordnung");
        bef(a_fmt(TT, "rm -f '%s'/mnt/usb0/PS5-Cleanup-Sicherung/*/staende/laeuft_zurueck", W));
    }
    /* 6. zwei Konten mit denselben Spielen: das andere bleibt unberührt, die gemeinsame Trophäen-Liste auch */
    LEER_ART = 1; FRISCH(K1); for (int i = 0; i < 3; i++) spiel4(K2, i); { static const int d3[3] = { 0, 1, 2 }; zaehler(K2, d3, 3); } neue_sicherung(); sichern(K1, ALLE4 | ALLE5);
    loeschen(K1, ALLE4); soll(K1, ALLE5, "zwei Konten: Konto 1 hat kein PS4-Spiel mehr"); soll(K2, P4(0) | P4(1) | P4(2), "zweites Konto: unverändert, seine Trophäen-Listen sind noch da");
    holen(K1, P4(1) | P4(4)); soll(K1, ALLE5 | P4(1) | P4(4), "Konto 1 bekommt genau seine zwei Spiele"); soll(K2, P4(0) | P4(1) | P4(2), "zweites Konto: unverändert");
    bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2));
    /* 7. Löschen geht nicht oder nur halb: was liegen bleibt, steht danach wieder in Sonys Liste */
    FRISCH(K1); NEIN = true; e = loeschen(K1, P4(0) | P4(1) | P5(0)); NEIN = false; soll(K1, ALLE4 | (ALLE5 & ~P5(0)), "Sonys Liste nicht änderbar: die PS4-Spiele bleiben unverändert, das PS5-Spiel geht"); pruefe(e.Unveraendert == 4, a_fmt(TT, "und sie zählen mit ihren Trophäen-Listen als unverändert (%d)", e.Unveraendert));
    FRISCH(K1); STOPP = true; e = loeschen(K1, ALLE4); STOPP = false; K->anhalten = false; { unsigned ist; const char *g = uebersicht(K1, &ist); int zahl = 0; for (int i = 0; i < 5; i++) zahl += ist >> i & 1; pruefe(!g && zahl == 4 && e.Angehalten, a_fmt(TT, "nach dem ersten Spiel angehalten: vier bleiben und stehen in Sonys Liste (%s, %d)", g ? g : "lädt", zahl)); }
    befehl_frei = K->S->z->befehl; K->S->z->befehl = befehl_fest;
    FRISCH(K1); FEST = np4(2); e = loeschen(K1, P4(1) | P4(2) | P4(3)); FEST = NULL; soll(K1, P4(0) | P4(2) | P4(4) | ALLE5, a_fmt(TT, "ein Spiel ließ sich nicht löschen (Fehler %d): es steht wieder in Sonys Liste", e.Fehler)); pruefe(e.Fehler > 0, "   und zählt als Fehler");
    /* Prüfung 807 P2-1: die Speicherbremse beendet den Lauf mittendrin - was noch liegt, steht danach trotzdem in Sonys Liste */
    FRISCH(K1); { volatile bool geworfen = false; kern_suche_funde(K); for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f->PfadeBasis.n && gemeint(f->PfadeBasis.e[0], K1, ALLE4); } kern_abhaengige_mitnehmen(K);
      zugriff_speicher_knapp = knapp; zugriff_bremse_hier = 1; BREMSE = true; VERSUCHE { kern_fuehre_loeschung(K, NULL, NULL); } FANGE { geworfen = ausn_art == AUSN_ABBRUCH; } ENDE_VERSUCHE; BREMSE = false; zugriff_bremse_hier = 0; zugriff_speicher_knapp = NULL;
      unsigned ist; const char *g = uebersicht(K1, &ist); int zahl = 0; for (int i = 0; i < 5; i++) zahl += ist >> i & 1; pruefe(geworfen && !g && zahl > 0 && zahl < 5, a_fmt(TT, "Speicherbremse mitten im Löschen: der Lauf endet, die übrigen Spiele stehen in Sonys Liste (%d, %s, %d)", geworfen, g ? g : "lädt", zahl)); }
    /* Prüfung 807 P3-2: zwei Konten mit je einem nicht löschbaren Spiel; das Wiedereintragen scheitert beim ersten - das zweite kommt trotzdem dran */
    for (int kt = 0; kt < 2; kt++) {
        FRISCH(K1); for (int i = 0; i < 3; i++) spiel4(K2, i); { static const int d3[3] = { 0, 1, 2 }; zaehler(K2, d3, 3); } const char *ok_ = kt ? K1 : K2; NEIN_STAND = kt ? K2 : K1;
        FEST = np4(1); kern_suche_funde(K); for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f->PfadeBasis.n && (gemeint(f->PfadeBasis.e[0], K1, P4(0) | P4(1)) || gemeint(f->PfadeBasis.e[0], K2, P4(0) | P4(1))); }
        kern_abhaengige_mitnehmen(K); kern_fuehre_loeschung(K, NULL, NULL); NEIN_STAND = FEST = NULL;
        unsigned ist; const char *g = uebersicht(ok_, &ist); pruefe(!g && !(ist & P4(0)) && (ist & P4(1)) && (ist & P4(2)) && uebersicht(kt ? K2 : K1, &ist), a_fmt(TT, "zwei Konten, beim %s scheitert das Wiedereintragen: das andere lädt (%s, %08x)", kt ? "zweiten" : "ersten", g ? g : "lädt", ist));
    }
    bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2));
    /* Prüfung 807 P3-3: vom ersten gewählten Spiel liegt nur noch der leere Ordner da - es hält die anderen nicht auf und geht selbst mit */
    FRISCH(K1); unlink(R(VERB(TT, ord4(K1, np4(0)), "/trophy.img"))); e = loeschen(K1, P4(0) | P4(1)); soll(K1, (ALLE4 | ALLE5) & ~(P4(0) | P4(1)), a_fmt(TT, "Spiel-Ordner ohne Abbild: beide gewählten gehen (Fehler %d, unverändert %d)", e.Fehler, e.Unveraendert));
    /* eine Kopie "<Liste>_BK" neben dem Fortschritt: sie geht für sich und zieht nichts mit */
    FRISCH(K1); ordner(VERB(TT, ord4(K1, np4(1)), "_BK")); schreib(VERB(TT, ord4(K1, np4(1)), "_BK/trophy.img"), "x", 1);
    { kern_suche_funde(K); for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; f->Wahl = f->PfadeBasis.n && strstr(f->PfadeBasis.e[0], "_BK"); } kern_abhaengige_mitnehmen(K); int n = 0; for (int i = 0; i < K->Funde.n; i++) n += ((eintrag *)K->Funde.e[i])->Wahl; e = kern_fuehre_loeschung(K, NULL, NULL);
      pruefe(n == 1 && !da(VERB(TT, ord4(K1, np4(1)), "_BK")), a_fmt(TT, "Kopie _BK angehakt: nur sie geht (%d angehakt)", n)); soll(K1, ALLE4 | ALLE5, "die Spiele bleiben alle"); }
    /* 8. Reparieren (da_Chris86 1.1.2027 16:06/16:07): die Übersicht ist kaputt, die Trophäen sind da - oder umgekehrt */
    {   static const int a5[5] = { 0, 1, 2, 3, 4 }, a3[3] = { 1, 2, 4 }, a1[1] = { 3 }; LEER_ART = 0; alles_weg(K1); neue_sicherung();
        kaputt_liste(K1, a5, 5, a3, 3); reparieren(K1, P4(1) | P4(2) | P4(4), "Liste nennt zwei Spiele ohne Trophäen (bis 1.8 gelöscht): repariert");
        kaputt_liste(K1, a1, 1, a5, 5); reparieren(K1, ALLE4, "vier Spiele mit Trophäen fehlen in der Liste: repariert");
        kaputt_liste(K1, a1, 1, a3, 3); reparieren(K1, P4(1) | P4(2) | P4(4), "beides zugleich: repariert");
        kaputt_liste(K1, NULL, 0, a5, 5); reparieren(K1, ALLE4, "Gesamtzähler gelöscht, die PS5 legte einen leeren an: repariert");
        kaputt_liste(K1, a5, 5, a5, 5); bef(a_fmt(TT, "rm -rf '%s'", R(zo(K1)))); reparieren(K1, ALLE4, "gar kein Gesamtzähler: repariert");
        kaputt_liste(K1, a5, 5, a5, 0); reparieren(K1, 0, "alle Trophäen weg, die Liste nennt noch fünf Spiele: repariert");
        kaputt_liste(K1, a1, 1, a5, 5); bef(a_fmt(TT, "rm -f '%s/trpsummary.dat'", R(zo(K1)))); reparieren(K1, ALLE4, "Zusammenfassung fehlt auch: repariert");
        kaputt_liste(K1, a1, 1, a5, 5); WAHL_NEIN = true; A.tr_gefragt = false; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); WAHL_NEIN = false; { unsigned ist; pruefe(uebersicht(K1, &ist) != NULL, "\"So lassen\" gewählt: nichts geändert"); }
        FRAGE[0] = 0; ablauf_trophaeen_pruefen(&A); pruefe(!FRAGE[0], "und in diesem Start nicht noch einmal gefragt");
        NICHT_LESBAR = 2; A.tr_gefragt = false; LETZT[0] = 0; ablauf_trophaeen_pruefen(&A); NICHT_LESBAR = -1; pruefe(strstr(LETZT, "nicht repariert") && strstr(LETZT, "nicht verändert"), a_fmt(TT, "Trophäen eines Spiels unlesbar: ehrlich gemeldet (%s)", LETZT));
        {   /* Prüfung 820 P3-2: zwei Konten, bei einem klappt es */
            static const int a2[2] = { 1, 4 }; kaputt_liste(K1, a1, 1, a5, 5); kaputt_liste(K2, a5, 5, a2, 2); NICHT_LESBAR = 2; A.tr_gefragt = false; LETZT[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); NICHT_LESBAR = -1;
            pruefe(strstr(LETZT, "teilweise repariert") && strstr(LETZT, "1 von 2"), a_fmt(TT, "zwei Konten, eines repariert: als teilweise gemeldet (%s)", LETZT)); alles_weg(K2); }
        /* Zahlen weichen ab, die Spiele stimmen: das ist keine kaputte Übersicht - nie fragen, nie anfassen (F-094) */
        kaputt_liste(K1, a5, 5, a5, 5); { int w[4] = { 0, 1, 1, 1 }; zusammen(K1, w); } A.tr_gefragt = false; FRAGE[0] = 0; ABGLEICHE = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); pruefe(!FRAGE[0] && !ABGLEICHE, "nur die Zahlen weichen ab: nicht gefragt, nichts angefasst");
        /* Prüfung 807: ihr Abbild lässt sich gar nicht öffnen */
        kaputt_liste(K1, a5, 5, a5, 5); abbild_kaputt(K1); reparieren(K1, ALLE4, "Abbild der Liste kaputt: neu aus den Trophäen");
        kaputt_liste(K1, a5, 5, a5, 5); abbild_kaputt(K1); loeschen(K1, P4(0) | P4(3)); soll(K1, P4(1) | P4(2) | P4(4), "Abbild kaputt, nicht repariert, zwei Spiele gelöscht: die Liste nennt genau den Rest");
        kaputt_liste(K1, a5, 5, a5, 5); abbild_kaputt(K1); loeschen(K1, ALLE4); soll(K1, 0, "Abbild kaputt, alle Spiele gelöscht: die Übersicht lädt"); pruefe(!da(zo(K1)), "   die kaputte Liste ist mit weg");
        kaputt_liste(K1, a5, 5, a5, 5); abbild_kaputt(K1); NICHT_LESBAR = 99; loeschen(K1, ALLE4); pruefe(da(ord4(K1, np4(1))) && da(VERB(TT, zo(K1), "/trophy.img")), "Abbild und alle Trophäen gehen nicht auf, kein anderes zum Vergleich: nichts angefasst");
        zaehler(K2, NULL, 0); A.tr_gefragt = false; FRAGE[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); pruefe(!FRAGE[0], "   das zweite Konto hat eines, das aufgeht: nichts zu reparieren, nicht gefragt"); loeschen(K1, ALLE4); NICHT_LESBAR = -1; soll(K1, 0, "   löschen geht jetzt, danach lädt die Übersicht"); soll(K2, 0, "   zweites Konto unberührt");
        kaputt_liste(K1, a5, 5, a5, 0); abbild_kaputt(K1); reparieren(K1, 0, "Abbild kaputt, keine PS4-Trophäen da: repariert"); pruefe(!strstr(FRAGE_T, "sind noch da"), "   und die Frage behauptet nicht, es seien Trophäen da");
        bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2)); kaputt_liste(K1, a5, 5, a5, 0); unlink(R(VERB(TT, zo(K1), "/sealedkey"))); reparieren(K1, 0, "Schlüssel fehlt, kein zweites Konto: sicher kaputt, repariert");
        kaputt_liste(K1, a5, 5, a3, 3); schreib(VERB(TT, zo(K1), "/trophy.img"), "abc", 3); reparieren(K1, P4(1) | P4(2) | P4(4), "Abbild nur noch drei Byte groß: neu aus den Trophäen");
        kaputt_liste(K1, a5, 5, a3, 3); schreib(VERB(TT, zo(K1), "/trophy.img"), "ganz etwas anderes als ein Abbild", 33); reparieren(K1, P4(1) | P4(2) | P4(4), "statt des Abbilds liegt etwas anderes da: neu aus den Trophäen");
        /* Prüfung 808 P3-1: gerade geht gar kein Abbild auf, auch kein heiles - dann ist die Liste nicht kaputt, und nichts wird angefasst */
        FRISCH(K1); zaehler(K2, NULL, 0); KEIN_ABBILD = true; A.tr_gefragt = false; FRAGE[0] = 0; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); e = loeschen(K1, ALLE4); KEIN_ABBILD = false; soll(K1, ALLE4 | ALLE5, a_fmt(TT, "gerade geht kein Abbild auf: beim Löschen bleibt alles, wie es ist (unverändert %d)", e.Unveraendert)); pruefe(!FRAGE[0], "   und es wird nichts von einer kaputten Übersicht behauptet");
        alles_weg(K1); zaehler(K1, a1, 1); KEIN_ABBILD = true; A.tr_gefragt = false; ablauf_trophaeen_pruefen(&A); pruefe(!FRAGE[0] && t_abgleich(TT, K1, "alles", "-").code == 550 && da(VERB(TT, zo(K1), "/trophy.img")), "   auch ohne PS4-Trophäen: nicht gefragt, die Liste bleibt"); KEIN_ABBILD = false;
        bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2)); FRISCH(K1); BELEGT = K1; e = loeschen(K1, ALLE4); BELEGT = NULL; soll(K1, ALLE4 | ALLE5, a_fmt(TT, "Trophäen gerade geöffnet: nichts angefasst (unverändert %d)", e.Unveraendert));
        FRISCH(K1); neue_sicherung(); sichern(K1, ALLE4); alles_weg(K1); zaehler(K1, a5, 5); abbild_kaputt(K1); holen(K1, P4(1) | P4(2)); soll(K1, P4(1) | P4(2), "Abbild kaputt, zwei Spiele zurückgeholt: die Liste nennt genau sie"); alles_weg(K1); neue_sicherung();
        /* Prüfung 809: ein Abbild lässt sich nicht wieder schließen (einmal bzw. gar nicht) - nie eines über das andere, nichts geändert, danach geht es wieder */
        for (int kl = 1; kl <= 99; kl += 98) {
            FRISCH(K1); KLEMMT = kl; e = loeschen(K1, P4(0)); KLEMMT = 0; if (kl == 99) soll(K1, ALLE4 | ALLE5, a_fmt(TT, "Abbild lässt sich nicht schließen: beim Löschen bleibt alles (unverändert %d)", e.Unveraendert));
            e = loeschen(K1, P4(0)); soll(K1, (ALLE4 | ALLE5) & ~P4(0), a_fmt(TT, "   %s: danach geht das Löschen wieder", kl == 1 ? "klemmt einmal" : "klemmt immer"));
            alles_weg(K1); kaputt_liste(K1, a5, 5, a5, 0); abbild_kaputt(K1); zaehler(K2, NULL, 0); KLEMMT = kl; A.tr_gefragt = false; FRAGE[0] = 0; WAHL_NEIN = true; kern_suche_funde(K); ablauf_trophaeen_pruefen(&A); WAHL_NEIN = false; KLEMMT = 0;
            pruefe(!FRAGE[0], a_fmt(TT, "   %s bei der Gegenprobe: nichts behauptet", kl == 1 ? "klemmt einmal" : "klemmt immer")); reparieren(K1, 0, "   danach: repariert"); bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2));
        }
        /* geht die PS5 in der Gegenprobe aus, muss der Merker noch daliegen */
        kaputt_liste(K1, a5, 5, a5, 0); abbild_kaputt(K1); zaehler(K2, NULL, 0); MERKER = a_fmt(TT, P4_ARBEIT "/lage_%s", K1); { antwort r = ps4tr_lage(TT, K1); pruefe(r.code == 200 && !strcmp(r.text, "200 0 0 2") && !da(w_(MERKER)), a_fmt(TT, "Gegenprobe läuft unter dem Merker (%s)", r.text)); } MERKER = NULL;
        /* ein Rest der kaputten Liste bleibt liegen: das Protokoll nennt ihn */
        BLEIBT = "sce_trop/sealedkey"; SONY_LOG[0] = 0; { antwort r = t_abgleich(TT, K1, "alles", "-"); pruefe(r.code == 200 && strstr(SONY_LOG, "ließ sich nicht entfernen: sealedkey") && !da(VERB(TT, zo(K1), "/trophy.img")), a_fmt(TT, "Schlüssel der kaputten Liste bleibt liegen: genannt (%s)", SONY_LOG)); } BLEIBT = NULL;
        bef(a_fmt(TT, "rm -rf '%s/user/home/%s'", W, K2)); bef(a_fmt(TT, "rm -rf '%s'", R(zo(K1))));
        /* Prüfung 807 P3-4: ein Name mit einem 13. Zeichen - früher drehte das Reparieren endlos */
        kaputt_liste(K1, a5, 5, a3, 3); { size_t n = 0; unsigned char *q = inhalt(VERB(TT, zo(K1), "/trophy.img"), &n); liste_kaputt_name(q, n); } A.tr_gefragt = false; FRAGE[0] = 0; alarm(60); ablauf_trophaeen_pruefen(&A); pruefe(!FRAGE[0], "fremder Aufbau (Name mit 13. Zeichen): nicht gefragt, nichts angefasst"); { antwort r = t_abgleich(TT, K1, "alles", "-"); alarm(0); pruefe(r.code == 200, "   und das Reparieren endet"); }
        /* Prüfung 807 P3-5: Zusammenfassung leer -> neu; unbekannter Aufbau -> nie fragen, nie überschreiben, dann wieder "alles zusammen" */
        kaputt_liste(K1, a1, 1, a5, 5); schreib(VERB(TT, zo(K1), "/trpsummary.dat"), "", 0); reparieren(K1, ALLE4, "Zusammenfassung ist eine leere Datei: repariert");
        kaputt_liste(K1, a1, 1, a5, 5); schreib(VERB(TT, zo(K1), "/trpsummary.dat"), "{\"format\":2}", 12); A.tr_gefragt = false; FRAGE[0] = 0; ABGLEICHE = 0; pruefe(angeboten("sce_trop") == 1, "Zusammenfassung mit unbekanntem Aufbau: wie bisher alles zusammen"); ablauf_trophaeen_pruefen(&A);
        { antwort r = t_abgleich(TT, K1, "alles", "-"); size_t n = 0; unsigned char *q = lies(VERB(TT, zo(K1), "/trpsummary.dat"), &n); pruefe(!FRAGE[0] && !ABGLEICHE && r.code == 550 && q && n == 12, "   nicht gefragt, nicht überschrieben"); }
        /* Prüfung 808 P3-2: dasselbe ohne Liste - auch beim Eintragen eines Spiels ohne erspielte Trophäen nie überschreiben */
        unlink(R(VERB(TT, zo(K1), "/trophy.img"))); A.tr_gefragt = false; ablauf_trophaeen_pruefen(&A); { antwort r = t_abgleich(TT, K1, "stand", np4(0)); size_t n = 0; unsigned char *q = lies(VERB(TT, zo(K1), "/trpsummary.dat"), &n); pruefe(!FRAGE[0] && r.code == 550 && q && n == 12, "   auch ohne Liste: nicht gefragt, nicht überschrieben"); }
        alles_weg(K1);
        /* kaputt, nicht repariert - Löschen und Zurückholen gehen trotzdem und machen es nicht schlimmer; repariert wird danach */
        FRISCH(K1); sichern(K1, ALLE4); kaputt_liste(K1, a1, 1, a3, 3); holen(K1, ALLE4); soll(K1, ALLE4 | ALLE5, "kaputte Übersicht, alle Trophäen aus der Sicherung zurückgeholt: wieder heil, auch ohne Reparieren");
    }
    /* 9. 400 zufällige Schritte: löschen, alles löschen, zurückholen, neu sichern - nach jedem Schritt muss die Übersicht laden und genau das Erwartete zeigen */
    LEER_ART = 0; FRISCH(K1); neue_sicherung(); sichern(K1, ALLE4 | ALLE5); unsigned jetzt = ALLE4 | ALLE5; int schlecht = 0, schritte = 0;
    for (int t = 0; t < 400 && schlecht < 3; t++) {
        unsigned m = (zufall(32) | zufall(32) << 16); const int was = (int)zufall(10); const char *name = "";
        if (was < 4) { if (!(m & jetzt)) m = jetzt; if (m & jetzt) loeschen(K1, m & jetzt); jetzt &= ~m; name = "gelöscht"; }
        else if (was == 4) { LEER_ART = (int)zufall(3); alles_weg(K1); jetzt = 0; name = "alles gelöscht"; }
        else if (was == 5 && jetzt) { sichern(K1, jetzt & m ? jetzt & m : jetzt); name = "gesichert"; }
        else { if (!m) m = P4(2); holen(K1, m); jetzt |= m; name = "zurückgeholt"; }
        unsigned ist; const char *g = uebersicht(K1, &ist); schritte++;
        if (g || ist != jetzt) { schlecht++; pruefe(false, a_fmt(TT, "Zufall %d, %s %08x: %s, zeigt %08x statt %08x (%s)", t, name, m, g ? g : "", ist, jetzt, LETZT)); jetzt = ist; }
    }
    pruefe(!schlecht && schritte == 400, a_fmt(TT, "%d zufällige Schritte (löschen, säubern, sichern, zurückholen): die Übersicht lädt immer und zeigt genau das Erwartete", schritte));
    /* Prüfung 811 P3-2: die PS5 meldet beim Schließen einen Fehler - zu ist das Abbild nur, wenn es vorher in der Liste stand und jetzt nicht mehr */
    pruefe(kern_ps4tr_zu(0, false, 1) && kern_ps4tr_zu(0, true, -1) && kern_ps4tr_zu(-1, true, 0) && !kern_ps4tr_zu(-1, false, 0) && !kern_ps4tr_zu(-1, true, 1) && !kern_ps4tr_zu(-1, true, -1) && !kern_ps4tr_zu(-1, false, -1),
           "Abbild geschlossen: ohne Fehler immer, mit Fehler nur, wenn es aus der Liste der eingehängten verschwunden ist");
    printf("FEHLERZAHL %d\n", FEHLER); return FEHLER ? 1 : 0;
}
