/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * hilfen.c - Klasse H aus Sitzung.cs (1.0.5) und direkte Regex-Aufrufe,
 * ausgewertet mit PCRE2.
 */
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "hilfen.h"

/* ------------------------------------------------------------ Muster-Speicher */
#define OPT_H    (PCRE2_CASELESS | PCRE2_UTF | PCRE2_UCP)
#define OPT_LIKE (PCRE2_CASELESS | PCRE2_UTF | PCRE2_UCP | PCRE2_DOTALL)
#define OPT_ROH  (PCRE2_UTF | PCRE2_UCP)

typedef struct muster { struct muster *nach; uint32_t opt; char *text; pcre2_code *code; } muster;
#define FAECHER 1024
static muster *fach[FAECHER];
static pthread_mutex_t sperre = PTHREAD_MUTEX_INITIALIZER;
static char musterfehler[512];

static unsigned streu(const char *s, uint32_t opt)
{
    unsigned h = 2166136261u ^ opt;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h % FAECHER;
}

static pcre2_code *hole(const char *text, uint32_t opt)
{
    unsigned i = streu(text, opt);
    pthread_mutex_lock(&sperre);
    for (muster *m = fach[i]; m; m = m->nach)
        if (m->opt == opt && strcmp(m->text, text) == 0) { pthread_mutex_unlock(&sperre); return m->code; }
    int fe; PCRE2_SIZE fo;
    pcre2_code *c = pcre2_compile((PCRE2_SPTR)text, PCRE2_ZERO_TERMINATED, opt, &fe, &fo, NULL);
    if (!c) {
        PCRE2_UCHAR b[256]; pcre2_get_error_message(fe, b, sizeof b);
        snprintf(musterfehler, sizeof musterfehler, "Muster '%s' bei %d: %s", text, (int)fo, (char *)b);
        pthread_mutex_unlock(&sperre);
        wirf(AUSN_FEHLER, musterfehler);             /* wie ArgumentException in .NET */
    }
    muster *m = calloc(1, sizeof *m);
    m->opt = opt; m->text = strdup(text); m->code = c; m->nach = fach[i]; fach[i] = m;
    pthread_mutex_unlock(&sperre);
    return c;
}

/* ------------------------------------------------------------ .NET-Text */
static bool gueltig_utf8(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        const unsigned char *v = p;
        uint32_t c = utf8_naechstes(&p);
        if (c == 0xFFFD && !(p - v == 3 && v[0] == 0xEF && v[1] == 0xBF && v[2] == 0xBD)) return false;
    }
    return true;
}
/* malloc'te Kopie mit U+FFFD statt ungültiger Bytes, oder NULL wenn alles gültig ist */
static char *net_kopie(const char *s)
{
    if (gueltig_utf8(s)) return NULL;
    size_t n = strlen(s);
    char *d = malloc(n * 3 + 1), *o = d;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        const unsigned char *v = p;
        uint32_t c = utf8_naechstes(&p);
        if (c == 0xFFFD) { *o++ = (char)0xEF; *o++ = (char)0xBF; *o++ = (char)0xBD; }
        else { memcpy(o, v, (size_t)(p - v)); o += p - v; }
    }
    *o = 0;
    return d;
}
const char *h_net_text(arena *a, const char *s)
{
    char *k = net_kopie(s ? s : "");
    if (!k) return s ? s : "";
    const char *r = a_kopie(a, k); free(k); return r;
}

/* ------------------------------------------------------------ Grundfunktionen */
static bool passt(const char *s, const char *text, uint32_t opt)
{
    pcre2_code *c = hole(text, opt);
    char *k = net_kopie(s ? s : "");
    const char *t = k ? k : (s ? s : "");
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(c, NULL);
    int rc = pcre2_match(c, (PCRE2_SPTR)t, strlen(t), 0, 0, md, NULL);
    pcre2_match_data_free(md);
    free(k);
    return rc >= 0;
}

static htreffer treffer(arena *a, const char *s, const char *text, uint32_t opt)
{
    htreffer r = { false, "", 0, NULL };
    pcre2_code *c = hole(text, opt);
    uint32_t ngr = 0; pcre2_pattern_info(c, PCRE2_INFO_CAPTURECOUNT, &ngr);
    r.ngr = (int)ngr + 1;
    r.gr = a_hole(a, sizeof(char *) * (size_t)r.ngr);
    for (int i = 0; i < r.ngr; i++) r.gr[i] = "";
    char *k = net_kopie(s ? s : "");
    const char *t = k ? k : (s ? s : "");
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(c, NULL);
    int rc = pcre2_match(c, (PCRE2_SPTR)t, strlen(t), 0, 0, md, NULL);
    if (rc >= 0) {
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        r.ok = true;
        for (int i = 0; i < r.ngr && i < rc; i++)
            if (ov[2 * i] != PCRE2_UNSET) r.gr[i] = a_kopie_n(a, t + ov[2 * i], ov[2 * i + 1] - ov[2 * i]);
        r.wert = r.gr[0];
    }
    pcre2_match_data_free(md);
    free(k);
    return r;
}

/* .NET-Ersetzung: $1..$99, ${n}, $$, $0/$& (mehr wird im Kern nicht benutzt) */
static const char *ersetze(arena *a, const char *s, const char *text, const char *ersatz, uint32_t opt)
{
    pcre2_code *c = hole(text, opt);
    char *k = net_kopie(s ? s : "");
    const char *t = k ? k : (s ? s : "");
    size_t n = strlen(t);
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(c, NULL);
    size_t cap = n + 64, len = 0; char *aus = malloc(cap);
#define DAZU(p, l) do { size_t _l = (l); while (len + _l + 1 > cap) { cap *= 2; aus = realloc(aus, cap); } memcpy(aus + len, (p), _l); len += _l; } while (0)
    size_t pos = 0, letzt = 0;
    while (pos <= n) {
        int rc = pcre2_match(c, (PCRE2_SPTR)t, n, pos, 0, md, NULL);
        if (rc < 0) break;
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        DAZU(t + letzt, ov[0] - letzt);
        for (const char *e = ersatz; *e; e++) {
            if (*e == '$' && e[1] == '$') { DAZU("$", 1); e++; continue; }
            if (*e == '$' && (e[1] == '0' || e[1] == '&')) { DAZU(t + ov[0], ov[1] - ov[0]); e++; continue; }
            if (*e == '$' && e[1] >= '1' && e[1] <= '9') {
                int g = e[1] - '0'; const char *z = e + 2;
                if (*z >= '0' && *z <= '9' && g * 10 + (*z - '0') < rc) { g = g * 10 + (*z - '0'); z++; }
                if (g < rc && ov[2 * g] != PCRE2_UNSET) DAZU(t + ov[2 * g], ov[2 * g + 1] - ov[2 * g]);
                e = z - 1; continue;
            }
            if (*e == '$' && e[1] == '{') {
                const char *z = strchr(e, '}');
                if (z) { int g = atoi(e + 2); if (g < rc && ov[2 * g] != PCRE2_UNSET) DAZU(t + ov[2 * g], ov[2 * g + 1] - ov[2 * g]); e = z; continue; }
            }
            DAZU(e, 1);
        }
        letzt = ov[1];
        if (ov[1] == ov[0]) {                        /* leerer Treffer: ein Zeichen weiter */
            if (ov[1] >= n) { pos = n + 1; break; }
            const unsigned char *q = (const unsigned char *)t + ov[1]; utf8_naechstes(&q);
            DAZU(t + ov[1], (size_t)((const char *)q - (t + ov[1])));
            letzt = pos = (size_t)((const char *)q - t);
        } else pos = ov[1];
    }
    if (letzt < n) DAZU(t + letzt, n - letzt);
    aus[len] = 0;
#undef DAZU
    const char *r = a_kopie(a, aus);
    free(aus); free(k); pcre2_match_data_free(md);
    return r;
}

static sliste alle(arena *a, const char *s, const char *text, uint32_t opt, bool teile)
{
    sliste l = {0};
    pcre2_code *c = hole(text, opt);
    char *k = net_kopie(s ? s : "");
    const char *t = k ? k : (s ? s : "");
    size_t n = strlen(t), pos = 0, letzt = 0;
    pcre2_match_data *md = pcre2_match_data_create_from_pattern(c, NULL);
    while (pos <= n) {
        int rc = pcre2_match(c, (PCRE2_SPTR)t, n, pos, 0, md, NULL);
        if (rc < 0) break;
        PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        if (teile) { sl_add(a, &l, a_kopie_n(a, t + letzt, ov[0] - letzt)); letzt = ov[1]; }
        else sl_add(a, &l, a_kopie_n(a, t + ov[0], ov[1] - ov[0]));
        if (ov[1] == ov[0]) {
            if (ov[1] >= n) break;
            const unsigned char *q = (const unsigned char *)t + ov[1]; utf8_naechstes(&q);
            pos = (size_t)((const char *)q - t);
        } else pos = ov[1];
    }
    if (teile) sl_add(a, &l, a_kopie_n(a, t + letzt, n - letzt));
    pcre2_match_data_free(md); free(k);
    return l;
}

/* ------------------------------------------------------------ Klasse H */
bool h_m(const char *s, const char *m) { return passt(s, m, OPT_H); }
htreffer h_mt(arena *a, const char *s, const char *m) { return treffer(a, s, m, OPT_H); }
const char *h_r(arena *a, const char *s, const char *m, const char *e) { return ersetze(a, s, m, e, OPT_H); }

const char *h_escape(arena *a, const char *s)
{
    size_t n = strlen(s ? s : "");
    char *d = a_hole(a, n * 2 + 1), *o = d;
    for (const char *p = s ? s : ""; *p; p++) {
        switch (*p) {
        case '\\': case '*': case '+': case '?': case '|': case '{': case '[':
        case '(': case ')': case '^': case '$': case '.': case '#': case ' ':
            *o++ = '\\'; *o++ = *p; break;
        case '\t': *o++ = '\\'; *o++ = 't'; break;
        case '\n': *o++ = '\\'; *o++ = 'n'; break;
        case '\r': *o++ = '\\'; *o++ = 'r'; break;
        case '\f': *o++ = '\\'; *o++ = 'f'; break;
        default: *o++ = *p;
        }
    }
    *o = 0;
    return d;
}

bool h_like(const char *s, const char *wild)
{
    arena *a = arena_neu();
    const char *e = h_escape(a, wild);
    /* "^" + Escape(wild).Replace("\\*", ".*").Replace("\\?", ".") + "$" */
    size_t n = strlen(e);
    char *re = a_hole(a, n * 2 + 3), *o = re;
    *o++ = '^';
    for (const char *p = e; *p; p++) {
        if (p[0] == '\\' && p[1] == '*') { *o++ = '.'; *o++ = '*'; p++; }
        else if (p[0] == '\\' && p[1] == '?') { *o++ = '.'; p++; }
        else if (p[0] == '\\' && p[1]) { *o++ = p[0]; *o++ = p[1]; p++; }
        else *o++ = *p;
    }
    *o++ = '$'; *o = 0;
    char kopie[4096];
    snprintf(kopie, sizeof kopie, "%s", re);
    arena_frei(a);
    return passt(s, kopie, OPT_LIKE);
}

bool h_hat(const sliste *l, const char *s)
{
    if (!l) return false;
    for (int i = 0; i < l->n; i++) if (txt_gleich_ci(l->e[i], s)) return true;
    return false;
}
bool h_gleich(const char *a, const char *b) { return txt_gleich_ci(a, b); }
bool h_steuerzeichen(const char *s)
{
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) if (*p < 0x20 || *p == 0x7F) return true;
    return false;
}
const char *h_eltern(arena *a, const char *p)
{
    int i = txt_letzter(p, '/');
    if (i < 0) wirf(AUSN_FEHLER, "Die Länge darf nicht kleiner als 0 sein.");   /* Substring(0, -1) */
    if (i == 0) return "/";
    return a_kopie_n(a, p, (size_t)i);
}
const char *h_blatt(arena *a, const char *p) { int i = txt_letzter(p, '/'); return a_kopie(a, p + i + 1); }

/* ------------------------------------------------------------ direkte Regex-Aufrufe */
bool r_m(const char *s, const char *m) { return passt(s, m, OPT_ROH); }
int r_anzahl(const char *s, const char *m) { arena *a = arena_neu(); int n = alle(a, s, m, OPT_ROH, false).n; arena_frei(a); return n; }
sliste r_alle(arena *a, const char *s, const char *m) { return alle(a, s, m, OPT_ROH, false); }
const char *r_r(arena *a, const char *s, const char *m, const char *e) { return ersetze(a, s, m, e, OPT_ROH); }
sliste r_split(arena *a, const char *s, const char *m) { return alle(a, s, m, OPT_ROH, true); }

/* ------------------------------------------------------------ Trim */
static bool weiss(uint32_t c)
{
    return c == ' ' || (c >= 0x09 && c <= 0x0D) || c == 0x85 || c == 0xA0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}
const char *h_trim(arena *a, const char *s)
{
    const char *t = h_net_text(a, s);
    const unsigned char *p = (const unsigned char *)t, *anf = NULL, *ende = p;
    while (*p) {
        const unsigned char *v = p;
        uint32_t c = utf8_naechstes(&p);
        if (!weiss(c)) { if (!anf) anf = v; ende = p; }
    }
    if (!anf) return "";
    return a_kopie_n(a, (const char *)anf, (size_t)(ende - anf));
}
const char *h_ohne_bom(const char *s)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    while (p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) p += 3;
    return (const char *)p;
}

/* NEU 1.0.9 (Update-Hinweis beim Start): siehe hilfen.h */
static int version_teile(const char *v, long t[4])
{
    if (!v) return 0;
    if (*v == 'v' || *v == 'V') v++;
    int n = 0;
    for (;;) {
        if (*v < '0' || *v > '9') return 0;
        long z = 0; int s = 0;
        while (*v >= '0' && *v <= '9') { if (++s > 5) return 0; z = z * 10 + (*v++ - '0'); }
        if (n >= 4) return 0;
        t[n++] = z;
        if (!*v) return n;
        if (*v != '.') return 0;
        v++;
    }
}
bool kern_version_gueltig(const char *v) { long t[4]; return version_teile(v, t) > 0; }
bool kern_version_neuer(const char *neu, const char *alt)
{
    long a[4] = { 0 }, b[4] = { 0 };
    int na = version_teile(neu, a), nb = version_teile(alt, b);
    if (!na || !nb) return false;
    for (int i = 0; i < 4; i++) { long x = i < na ? a[i] : 0, y = i < nb ? b[i] : 0; if (x != y) return x > y; }
    return false;
}

/* NEU 1.2 (aus app.c text_geschwaerzt, Codex-Prüfung 357/359/361/367): der Freitext der Rückmeldung ohne E-Mail-, IP- und MAC-Adressen,
 * Seriennummern und lange Nummern (Telefon, Konto). Datum und Uhrzeit bleiben. */
const char *h_text_schwaerzen(arena *a, const char *x)
{
    x = r_r(a, x, "[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)+", "[entfernt]");
    /* Codex-Prüfung 361: IPv6 vor MAC - sonst hielt die MAC-Regel die letzten sechs Gruppen einer IPv6-Adresse für eine MAC */
    x = r_r(a, x, "(?<![0-9A-Za-z.])(?=[0-9A-Fa-f:]*[0-9A-Fa-f])(?:(?:[0-9A-Fa-f]{1,4}:){7}[0-9A-Fa-f]{1,4}|(?:[0-9A-Fa-f]{0,4}:){1,7}:(?:[0-9A-Fa-f]{0,4}:){0,6}[0-9A-Fa-f]{0,4})(?![0-9A-Za-z:])", "[entfernt]");
    x = r_r(a, x, "(?<![0-9A-Fa-f-])[0-9A-Fa-f]{2}([:-])(?:[0-9A-Fa-f]{2}\\1){4}[0-9A-Fa-f]{2}(?![0-9A-Fa-f:-])", "[entfernt]");   /* Codex-Prüfung 359: auch direkt hinter ":" */
    x = r_r(a, x, "(?<![0-9.])(?:[0-9]{1,3}\\.){3}[0-9]{1,3}(?![0-9]|\\.[0-9])", "[entfernt]");
    x = r_r(a, x, "(?i)(seriennummer|serien-nr\\.?|serial(?: number)?|s/n)(\\s*[:=]?\\s*)[A-Z0-9-]{6,}", "$1$2[entfernt]");
    x = r_r(a, x, "(?<![0-9A-Za-z])(PS5-)[0-9A-Fa-f]{12}(?![0-9A-Za-z])", "$1[entfernt]");   /* NEU 1.9 (Prüfung 719 P2-5): Ordner der Sicherung */
    x = r_r(a, x, "(?<![0-9])(?<![0-9]:)(?<![0-9][-./])(?![0-9]{1,2}[-./][0-9]{1,2}[-./][0-9]{2,4}(?![0-9]))(?![0-9]{4}-[0-9]{2}-[0-9]{2}(?![0-9]))[0-9](?:[ /-]?[0-9]){8,}(?![0-9])(?!:[0-9])", "[entfernt]");   /* 9 und mehr Ziffern (Telefon, Konto), auch hinter ":" - Datum und Uhrzeit bleiben (Codex-Prüfung 361);
                                     * NEU 1.2 (Codex-Prüfung 367): auch "17-11-2026 12 Uhr", "17/11/2026 13 Uhr", "2026-11-17 12 Uhr" */
    return x;
}

/* ---- E-2912-09: nichts, was auf den Nutzer hinweist, ins Protokoll (hilfen.h) ---- */
static pthread_mutex_t id_m = PTHREAD_MUTEX_INITIALIZER;
static char id_konto[16][9], id_dez[16][12], id_fremd[26][9]; static int id_kn, id_fn;   /* Konten dieser PS5 (sortiert) und andere (z. B. aus der Sicherung einer anderen PS5) */
static struct { char wert[72], ersatz[24]; } id_g[48]; static int id_gn;
static bool id_hex(const char *p, size_t n) { for (size_t i = 0; i < n; i++) if (!((p[i] >= '0' && p[i] <= '9') || (p[i] >= 'a' && p[i] <= 'f'))) return false; return true; }
static bool id_asc(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }   /* Grenze einer Nummer; ein Umlaut oder „ davor gehört nie dazu (Prüfung 781 P3-3) */
static bool id_wort(unsigned char c) { return id_asc(c) || (c >= 0x80 && c != 0xC2 && c != 0xE2); }   /* erstes Byte des Zeichens; C2 und E2 sind Satzzeichen wie « · „ “ – … (Prüfung 782 P3-4) */
static bool id_wort_vor(const char *t, const char *p) { if (p == t) return false; do p--; while (p > t && ((unsigned char)*p & 0xC0) == 0x80); return id_wort((unsigned char)*p); }
void kern_id_konten(const char *const *nr, int n)
{
    pthread_mutex_lock(&id_m);
    id_kn = 0; for (int i = 0; i < n && id_kn < 16; i++) if (nr[i] && strlen(nr[i]) == 8) { snprintf(id_dez[id_kn], sizeof id_dez[0], "%lu", strtoul(nr[i], NULL, 16)); memcpy(id_konto[id_kn++], nr[i], 9); }
    pthread_mutex_unlock(&id_m);
}
void kern_id_geheim(const char *wert, const char *ersatz)
{
    if (!wert || strlen(wert) < 3 || strlen(wert) >= sizeof id_g[0].wert) return;
    pthread_mutex_lock(&id_m);
    bool da = false; for (int i = 0; i < id_gn && !da; i++) da = !strcmp(id_g[i].wert, wert);
    if (!da && id_gn < 48) { snprintf(id_g[id_gn].wert, sizeof id_g[0].wert, "%s", wert); snprintf(id_g[id_gn].ersatz, sizeof id_g[0].ersatz, "%s", ersatz); id_gn++; }
    pthread_mutex_unlock(&id_m);
}
static void id_nummer(const char *nr, char aus[8])   /* "1" .. "16", "A" .. "Z"; mit id_m */
{
    for (int i = 0; i < id_kn; i++) if (!strncmp(id_konto[i], nr, 8)) { snprintf(aus, 8, "%d", i + 1); return; }
    int i = 0; while (i < id_fn && strncmp(id_fremd[i], nr, 8)) i++;
    if (i == id_fn) { if (id_fn < 26) { memcpy(id_fremd[id_fn], nr, 8); id_fremd[id_fn++][8] = 0; } else i = 25; }
    snprintf(aus, 8, "%c", 'A' + i);
}
/* p zeigt auf "/": heißt der Ordner davor "home" oder "savedata…", ist das nächste Stück eine Kontonummer - auch bevor nachgeschaut wurde (Zurückholen) */
static bool id_ordner(const char *t, const char *p)
{
    const char *q = p; while (q > t && q[-1] != '/') q--;
    size_t l = (size_t)(p - q); return (l == 4 && !strncmp(q, "home", 4)) || (l >= 8 && !strncmp(q, "savedata", 8));
}
/* F-079 (da_Chris86 31.12.2026 11:05): wann jemand etwas aufgenommen hat, gehört nicht ins Protokoll. Länge des Zeitstempels ab p, 0 = keiner:
 * im Dateinamen von Sony ("20261130_184448_00387497", PS4 "..._20201121100918") und im Namen der Aufnahme ("Screenshot vom 30.11.2026, 18:44",
 * alle Sprachen). Der Zähler hinter dem Stempel bleibt, damit Zeilen zur selben Datei zusammenpassen. Andere Zeiten (Sicherungen, Protokolle) bleiben */
static bool id_zif(const char *p, int n) { for (int i = 0; i < n; i++) if (p[i] < '0' || p[i] > '9') return false; return true; }
static int id_zahl2(const char *p) { return (p[0] - '0') * 10 + p[1] - '0'; }
/* Prüfung 795: geht es an der Stelle p um eine Aufnahme? Pfad unter av_contents/ (kein neuer Pfad dazwischen) oder der Name hinter
 * "Aufnahmen von <Spiel> – " (selbst benannte Datei: "Screenshot (IMG_20261130_184448.jpg)"). Sonst bleibt ein Zeitstempel stehen */
static bool id_in_aufnahme(const char *t, const char *p)
{
    const char *av = NULL; for (const char *q = t; (q = strstr(q, "av_contents/")) && q < p; q++) av = q;
    if (av) { const char *neu = strstr(av, " /"); if (!neu || neu > p) return true; }
    const char *f[SP_ALLE_MAX]; int n = sp_alle("Aufnahmen von ", "Captures of ", f);
    for (int j = 0; j < n; j++) { const char *v = f[j][0] ? strstr(t, f[j]) : NULL; if (v && v < p && (v = strstr(v, " – ")) && v < p) return true; }
    return false;
}
static size_t id_aufnahmezeit(const char *t, const char *p)
{
    if (!id_zif(p, 1) || (p > t && id_zif(p - 1, 1))) return 0;
    if (id_zif(p, 8) && p[0] == '2' && p[1] == '0' && id_zahl2(p + 4) >= 1 && id_zahl2(p + 4) <= 12 && id_zahl2(p + 6) >= 1 && id_zahl2(p + 6) <= 31) {
        const char *u = p[8] == '_' ? p + 9 : p + 8;
        if (id_zif(u, 6) && !id_zif(u + 6, 1) && id_zahl2(u) < 24 && id_zahl2(u + 2) < 60) {
            if ((u == p + 9 && u[6] == '_' && id_zif(u + 7, 8)) || id_in_aufnahme(t, p)) return (size_t)(u + 6 - p);
        }
    }
    size_t l = id_zif(p, 2) && p[2] == '.' && id_zif(p + 3, 2) && p[5] == '.' && id_zif(p + 6, 4) && p[10] == ',' && p[11] == ' ' && id_zif(p + 12, 2) && p[14] == ':' && id_zif(p + 15, 2) ? 17
             : id_zif(p, 4) && p[4] == '-' && id_zif(p + 5, 2) && p[7] == '-' && id_zif(p + 8, 2) && p[10] == ' ' && id_zif(p + 11, 2) && p[13] == ':' && id_zif(p + 14, 2) ? 16 : 0;
    if (!l) return 0;
    static const char *const V[4][2] = { { "Screenshot vom ", "Screenshot from " }, { "Video vom ", "Video from " },
                                         { "Trophäen-Screenshot vom ", "Trophy screenshot from " }, { "Trophäen-Video vom ", "Trophy video from " } };   /* wie aufnahmen_einzeln (suche/lauf.c) */
    for (int i = 0; i < 4; i++) {
        const char *f[SP_ALLE_MAX]; int n = sp_alle(V[i][0], V[i][1], f);
        for (int j = 0; j < n; j++) { size_t lf = strlen(f[j]); if (lf && (size_t)(p - t) >= lf && !memcmp(p - lf, f[j], lf)) return l; }
    }
    return 0;
}
/* NEU 2.1 (#3586): eine fertige Protokollzeile fürs englische Protokoll - technische Antworten der Zugriffsschicht sind deutsch (technik_en.h). Nur ab der
 * Antwort ("550 ...", "[Schritt: "), davor stehen übersetzte Sätze, Pfade und Namen. NULL = nichts zu übersetzen; sonst eigener Speicher (free) */
#include "technik_en.h"
static char *te_dazu(char *aus, const char *s, size_t n) { size_t l = aus ? strlen(aus) : 0; char *r = realloc(aus, l + n + 1); if (!r) { free(aus); return NULL; } memcpy(r + l, s, n); r[l + n] = 0; return r; }
/* wie weit ein Pfad oder Name reicht: bis zur nächsten Angabe. Danach kommt immer ": <Grund>" (davor höchstens "(Tiefe ...", "(Besitzer ..." usw.); ohne ": "
 * dahinter bis zur letzten "]" (Prüfung 800: in Namen stehen auch Klammern und Kommas) */
static size_t te_pfad(const char *p)
{
    static const char *const ENDE[] = { ": ", " -> ", " (Tiefe ", " (Besitzer ", " (gelöscht ", " ist eingehängt", " - als Besitzer", " [Aufruf: ", NULL };
    size_t l = strlen(p); bool da = false;
    for (int i = 0; ENDE[i]; i++) { const char *e = strstr(p, ENDE[i]); if (e && (size_t)(e - p) < l) { l = (size_t)(e - p); da = true; } }
    if (!da) { const char *k = strrchr(p, ']'); if (k) l = (size_t)(k - p); }
    return l;
}
/* steht p hinter einem Schritt, der einen bloßen Namen nennt ("ansehen <Name>: ...")? Auch der bleibt, wie er ist */
static bool te_name(const char *ab, const char *p)
{
    static const char *const VOR[] = { " ansehen ", " öffnen ", " entfernen ", " lesen ", " setzen ", NULL };
    if (*p == '(' || !strncmp(p, "privater Ordner", 15) || !strncmp(p, "privatem Ordner", 15) || !strstr(p, ": ")) return false;
    for (int i = 0; VOR[i]; i++) { size_t l = strlen(VOR[i]); if ((size_t)(p - ab) >= l && !memcmp(p - l, VOR[i], l)) return true; }
    return false;
}
/* steht p direkt hinter "[Aufruf: name("? Der Ordner dort bleibt bis zum Grund, wie er ist (Prüfung 801) */
static bool te_aufruf(const char *ab, const char *p)
{
    if (p - ab < 2 || p[-1] != '(') return false;
    const char *q = p - 1; while (q > ab && ((q[-1] >= 'a' && q[-1] <= 'z') || (q[-1] >= '0' && q[-1] <= '9') || q[-1] == '_')) q--;
    return q - ab >= 9 && !memcmp(q - 9, "[Aufruf: ", 9);
}
char *kern_technik_en(const char *t)
{
    if (!t) return NULL;
    const char *ab = strstr(t, "[Schritt: ");
    for (const char *p = t; *p; p++)   /* eine Antwort: "550 ..." am Anfang, in Klammern oder hinter "-> " bzw. ": " - nie eine Zahl mitten in einem Namen */
        if ((*p == '4' || *p == '5') && p[1] >= '0' && p[1] <= '9' && p[2] >= '0' && p[2] <= '9' && p[3] == ' '
            && (p == t || p[-1] == '(' || (p - t > 2 && p[-1] == ' ' && (p[-2] == ':' || (p[-2] == '>' && p[-3] == '-'))))) { if (!ab || p < ab) ab = p; break; }
    if (!ab) return NULL;
    char *aus = te_dazu(NULL, t, (size_t)(ab - t)); bool anders = false;
    for (const char *p = ab; *p && aus; ) {
        #define TE_FEST(q) ((*(q) == '/' && ((q)[-1] == ' ' || te_aufruf(ab, q))) || ((q) > ab && te_name(ab, q)))
        if (p > ab && TE_FEST(p)) { size_t l = te_pfad(p); if (!l) l = 1; aus = te_dazu(aus, p, l); p += l; continue; }
        size_t l = 1; while (p[l] && !TE_FEST(p + l)) l++;   /* bis zum nächsten Pfad oder Namen */
        #undef TE_FEST
        char *s = te_dazu(NULL, p, l); p += l;
        for (size_t i = 0; s && i < sizeof TECHNIK_EN / sizeof TECHNIK_EN[0]; i++) {
            const bool ziffer = TECHNIK_EN[i][0][0] == '#'; const char *de = TECHNIK_EN[i][0] + ziffer, *en = TECHNIK_EN[i][1]; const size_t ld = strlen(de), le = strlen(en);
            for (char *f = strstr(s, de); f; ) {
                const size_t vor = (size_t)(f - s);
                if (ziffer && !(vor && f[-1] >= '0' && f[-1] <= '9')) { f = strstr(f + 1, de); continue; }
                char *n = te_dazu(NULL, s, vor); if (n) n = te_dazu(n, en, le); if (n) n = te_dazu(n, f + ld, strlen(f + ld));
                free(s); s = n; anders = true; f = s ? strstr(s + vor + le, de) : NULL;
            }
        }
        if (!s) { free(aus); return NULL; }
        aus = te_dazu(aus, s, strlen(s)); free(s);
    }
    if (!anders) { free(aus); return NULL; }
    return aus;
}
char *kern_ohne_identitaet(const char *t)
{
    static const char *const KW[] = { "Konto ", "konto ", "account ", "Account ", NULL };
    if (!t || !*t) return NULL;
    pthread_mutex_lock(&id_m);
    size_t cap = strlen(t) + 256, o = 0; char *aus = NULL;
    #define ID_DAZU(s, l) do { size_t l_ = (l); if (o + l_ + 1 > cap) { cap = (o + l_) * 2 + 64; char *n_ = realloc(aus, cap); if (!n_) { free(aus); pthread_mutex_unlock(&id_m); return strdup("[...]"); } aus = n_; } memcpy(aus + o, (s), l_); o += l_; } while (0)
    aus = malloc(cap); if (!aus) { pthread_mutex_unlock(&id_m); return strdup("[...]"); }   /* lieber keine Zeile als eine mit Kontodaten */
    bool anders = false;
    for (const char *p = t; *p; ) {
        size_t weg = 0; char neu[40] = "", nr[8];
        if (*p == '/' && strnlen(p + 1, 8) == 8 && id_hex(p + 1, 8) && !id_asc((unsigned char)p[9]) && id_ordner(t, p)) {
            id_nummer(p + 1, nr); snprintf(neu, sizeof neu, "/[Konto %s]", nr); weg = 9;
        } else if (p == t || !id_asc((unsigned char)p[-1])) {
            if (!strncmp(p, "PS5-", 4) && strnlen(p + 4, 12) == 12 && id_hex(p + 4, 12) && !id_asc((unsigned char)p[16])) { snprintf(neu, sizeof neu, "PS5-[Kennung]"); weg = 16; }
            for (int i = 0; KW[i] && !weg; i++) { size_t l = strlen(KW[i]);
                if (!strncmp(p, KW[i], l) && strnlen(p + l, 8) == 8 && id_hex(p + l, 8) && !id_asc((unsigned char)p[l + 8])) { id_nummer(p + l, nr); snprintf(neu, sizeof neu, "%s%s", KW[i], nr); weg = l + 8; } }
            for (int i = 0; i < id_kn && !weg; i++) if (!strncmp(p, id_konto[i], 8) && !id_asc((unsigned char)p[8])) { snprintf(neu, sizeof neu, "[Konto %d]", i + 1); weg = 8; }
            for (int i = 0; i < id_gn && !weg && !id_wort_vor(t, p); i++) { size_t l = strlen(id_g[i].wert); if (!strncmp(p, id_g[i].wert, l) && !id_wort((unsigned char)p[l])) { snprintf(neu, sizeof neu, "%s", id_g[i].ersatz); weg = l; } }
        }
        /* 30.12.2026 (Prüfung 784): dieselbe Nummer als Dezimalzahl - Sony nennt so Tabellen in app.db (tbl_info_0123456789), ein Ordner nennt so seinen Besitzer */
        if (!weg && *p >= '0' && *p <= '9' && (p == t || p[-1] == '_' || !id_asc((unsigned char)p[-1]))) {
            const char *q = p; while (*q == '0') q++;
            for (int i = 0; i < id_kn && !weg; i++) { size_t l = strlen(id_dez[i]); if (l >= 8 && !strncmp(q, id_dez[i], l) && !id_asc((unsigned char)q[l])) { snprintf(neu, sizeof neu, "[Konto %d]", i + 1); weg = (size_t)(q - p) + l; } }
        }
        if (!weg && *p >= '0' && *p <= '9' && (weg = id_aufnahmezeit(t, p)) > 0) snprintf(neu, sizeof neu, "[Zeit]");   /* F-079 */
        if (weg) { ID_DAZU(neu, strlen(neu)); p += weg; anders = true; }
        else { ID_DAZU(p, 1); p++; }
    }
    #undef ID_DAZU
    aus[o] = 0;
    pthread_mutex_unlock(&id_m);
    if (!anders) { free(aus); return NULL; }
    return aus;
}
const char *kern_ohne_identitaet_a(arena *a, const char *t)
{
    char *o = kern_ohne_identitaet(t); if (!o) return t;
    const char *r = a_kopie(a, o); free(o); return r;
}
/* F-080: Protokoll der Rückmeldung auf höchstens max Byte. Erst wird die Fundliste hinten kürzer (sie steht seit 1.5 am Ende); der Anfang (Fassung, Firmware,
 * Ablauf) bleibt - bis 1.9 fiel er zuerst weg. NEU 2.1 (Prüfung 796 P3): ist schon der Ablauf allein zu lang, bleiben sein Beginn (ein Drittel) und seine
 * neuesten Zeilen, gekürzt wird in der Mitte - bis 2.0 blieb vom Beginn nur die erste Zeile, und passte er knapp noch, stand sie doppelt da */
const char *h_protokoll_kuerzen(arena *a, const char *x, size_t max)
{
    static const char MARKE[] = "\n  … [gekürzt/shortened]\n";
    size_t l = strlen(x), m = sizeof MARKE - 1; if (l <= max) return x;
    if (max < 2 * m) return "";
    const char *li = strstr(x, "\n===== Funde ("); if (!li) li = strstr(x, "\n===== Found entries (");
    size_t kopf = li ? (size_t)(li - x) : l;
    if (kopf + 4 * m <= max) {
        size_t e = max - m; while (e > kopf && x[e] != '\n') e--;
        return VERB(a, a_kopie_n(a, x, e), MARKE);
    }
    if (kopf + m <= max) return VERB(a, a_kopie_n(a, x, kopf), MARKE);   /* der Ablauf passt ganz, nur die Fundliste fällt weg */
    size_t n1 = (max - m) / 3; while (n1 > 0 && x[n1] != '\n') n1--;
    const char *p = x + (kopf - (max - m - n1)); while (p < x + kopf && p[-1] != '\n') p++;
    return VERB(a, a_kopie_n(a, x, n1), MARKE, a_kopie_n(a, p, (size_t)(x + kopf - p)));
}
