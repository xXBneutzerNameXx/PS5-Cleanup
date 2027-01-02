/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_titel.c - NEU 1.8 (da_Chris86 09.12.2026: "ich möchte eine möglichst genaue Zuteilung"): Name aus der Namensliste für Reste, zu
 * denen auf der Konsole kein Name mehr zu finden ist (Kachel-Infos, Spielinfos, Sonys App-Datenbank, Spielstände, PKG-Dateien zuerst -
 * kern_suche.c). Nur Anzeige - Einordnung und Löschen ändern sich dadurch nicht.
 *
 * Zwei Teile:
 *  1. eingebaut (kern/titel_liste.h, erzeugt von kern/namensliste/titelliste_bauen.py, Stand des Releases):
 *     offizielle Nummern (andshrew/PlayStation-Titles, MIT), Homebrew aus dem ProsperoStore-Katalog, JobeesLair (nur eindeutig) und den
 *     Rückmeldungen
 *  2. vom Rückmelde-Server (da_Chris86 09.12.2026 21:11 "dass Cloudflare sich einmal am Tag die aktuelle Liste holt"): nur Homebrew,
 *     täglich neu aus ProsperoStore und JobeesLair (rueckmeldung/src/index.js, GET /namen). Die Konsole schickt dabei nichts mit. Ohne
 *     Internet bleibt es bei Teil 1.
 * Regeln: offizielle Nummer -> offizieller Name; Homebrew auf offizieller Nummer -> beide ("A oder B"); zwei Programme mit derselben
 * Nummer -> beide; JobeesLair (Nummer nur aus dem Dateinamen abgelesen) nie auf einer offiziellen Nummer; Playden (FAKE78xxx) nie -
 * Playden zählt auf jeder Konsole neu.
 */
#include "kern.h"
#include "titel_liste.h"
#include <stdlib.h>
#include <string.h>

static int tl_vgl(const void *s, const void *e)
{
    unsigned int a = *(const unsigned int *)s, b = TL_SCHLUESSEL(*(const tl_eintrag *)e);
    return a < b ? -1 : a > b ? 1 : 0;
}
/* Kennung "ABCD12345" -> Schlüssel wie in der Liste; false bei unbekanntem Präfix oder falscher Form */
static bool tl_schluessel(const char *id, unsigned int *k)
{
    if (!id || strlen(id) < 9) return false;
    int p = -1;
    for (int i = 0; i < TL_PRE_N; i++) if (!strncmp(id, TL_PRE[i], 4)) { p = i; break; }
    unsigned int nr = 0;
    for (int i = 4; i < 9; i++) { if (id[i] < '0' || id[i] > '9') return false; nr = nr * 10 + (unsigned)(id[i] - '0'); }
    if (id[9] && ((id[9] >= '0' && id[9] <= '9') || (id[9] >= 'A' && id[9] <= 'Z'))) return false;   /* nur genau die Kennung */
    for (int i = 0; i < 4; i++) if (id[i] < 'A' || id[i] > 'Z') return false;
    if (p < 0) p = 0x7F;                                    /* Präfix nicht in der eingebauten Liste: nur die Server-Liste kann ihn kennen */
    *k = nr | (unsigned int)p << 17;
    return true;
}

/* ---- Teil 2: Liste vom Rückmelde-Server ---------------------------------------------------------------------------------------- */
typedef struct { char id[10]; char quelle; char n1[96], n2[96]; } tl_online;
typedef struct { int n; tl_online e[]; } tl_online_liste;
static tl_online_liste *g_online;                          /* einmal gesetzt, nie freigegeben (wenige KB; Suchen kann parallel lesen) */

static int ton_vgl(const void *a, const void *b) { return strcmp(((const tl_online *)a)->id, ((const tl_online *)b)->id); }
/* ein Name aus der Server-Antwort: ohne Steuerzeichen, höchstens 95 Byte, nicht mitten in einem UTF-8-Zeichen abgeschnitten */
static bool ton_name(const char *s, size_t l, char *o)
{
    while (l && (unsigned char)s[0] == ' ') { s++; l--; }
    while (l && (unsigned char)s[l - 1] == ' ') l--;
    if (!l) return false;
    if (l > 95) { l = 95; while (l && ((unsigned char)s[l] & 0xC0) == 0x80) l--; }
    for (size_t i = 0; i < l; i++) if ((unsigned char)s[i] < 0x20 || s[i] == 0x7f) return false;
    memcpy(o, s, l); o[l] = 0;
    return true;
}
/* Antwort von GET /namen übernehmen: je Zeile "KENNUNG<TAB>P|J<TAB>Name[<TAB>Name2]" (P = ProsperoStore, J = JobeesLair).
 * Zeilen, die nicht genau so aussehen, werden übergangen. Gibt die Zahl der übernommenen Einträge zurück; nur der erste Aufruf zählt. */
int kern_titel_online_setzen(const char *t, size_t len)
{
    if (!t || __atomic_load_n(&g_online, __ATOMIC_ACQUIRE)) return 0;
    int max = 0;
    for (size_t i = 0; i < len; i++) if (t[i] == '\n') max++;
    if (max > 20000) max = 20000;
    tl_online_liste *l = calloc(1, sizeof *l + (size_t)(max + 1) * sizeof(tl_online));
    if (!l) return 0;
    const char *z = t, *ende = t + len;
    while (z < ende && l->n <= max) {
        const char *nl = memchr(z, '\n', (size_t)(ende - z)); if (!nl) nl = ende;
        const char *f[5]; size_t fl[5]; int nf = 0; const char *p = z;
        while (nf < 5) { const char *tab = memchr(p, '\t', (size_t)(nl - p)); f[nf] = p; fl[nf] = (size_t)((tab ? tab : nl) - p); nf++; if (!tab) break; p = tab + 1; }
        if (fl[nf - 1] && f[nf - 1][fl[nf - 1] - 1] == '\r') fl[nf - 1]--;
        tl_online e; memset(&e, 0, sizeof e);
        bool ok = (nf == 3 || nf == 4) && fl[0] == 9 && fl[1] == 1 && (f[1][0] == 'P' || f[1][0] == 'J');
        if (ok) { memcpy(e.id, f[0], 9); unsigned int k; ok = tl_schluessel(e.id, &k) && strncmp(e.id, "FAKE78", 6) != 0; }
        if (ok) { e.quelle = f[1][0]; ok = ton_name(f[2], fl[2], e.n1); }
        if (ok && nf == 4 && !ton_name(f[3], fl[3], e.n2)) e.n2[0] = 0;
        if (ok) l->e[l->n++] = e;
        z = nl + 1;
    }
    if (!l->n) { free(l); return 0; }
    qsort(l->e, (size_t)l->n, sizeof l->e[0], ton_vgl);
    tl_online_liste *alt = NULL;
    if (!__atomic_compare_exchange_n(&g_online, &alt, l, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) { free(l); return 0; }
    return l->n;
}
static const tl_online *ton_hole(const char *id)
{
    tl_online_liste *l = __atomic_load_n(&g_online, __ATOMIC_ACQUIRE);
    if (!l) return NULL;
    tl_online s; memset(&s, 0, sizeof s); memcpy(s.id, id, 9);
    return bsearch(&s, l->e, (size_t)l->n, sizeof l->e[0], ton_vgl);
}

/* ---- zusammenführen --------------------------------------------------------------------------------------------------------------- */
/* gleiche Namen erkennen ("Ship of Harkinian" / "Ship of Harkinian (Ocarina of Time)"): nur Buchstaben und Ziffern, klein; einer im anderen */
static void tl_norm(const char *s, char *o, size_t on)
{
    size_t j = 0;
    for (; *s && j + 1 < on; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 'A' && c <= 'Z') o[j++] = (char)(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80) o[j++] = (char)c;
    }
    o[j] = 0;
}
static bool tl_gleich(const char *a, const char *b)
{
    char x[200], y[200]; tl_norm(a, x, sizeof x); tl_norm(b, y, sizeof y);
    if (!x[0] || !y[0]) return false;
    return !strcmp(x, y) || strstr(x, y) || strstr(y, x);
}
static void tl_dazu(const char **n, int *k, const char *s)
{
    if (!s || !s[0] || *k >= 2) return;
    for (int i = 0; i < *k; i++) if (tl_gleich(n[i], s)) return;
    n[(*k)++] = s;
}
bool kern_titel_homebrew(const char *id)
{
    unsigned int such; if (!id || getenv("PS5C_TITELLISTE_AUS") || !tl_schluessel(id, &such)) return false;
    const tl_eintrag *e = (such >> 17) == 0x7F ? NULL : bsearch(&such, TL, TL_N, sizeof TL[0], tl_vgl);
    return e && TL_ART(*e) == 2;   /* nur die eingebaute Liste (Prüfung 825 P3-2): die Farbe darf nicht davon abhängen, ob der Server schon geantwortet hat */
}
const char *kern_titel_liste(arena *a, const char *id)
{
    if (!id || getenv("PS5C_TITELLISTE_AUS")) return "";   /* Tests: ohne Liste wie bis 1.7 */
    if (!strncmp(id, "FAKE78", 6)) return "";
    unsigned int such;
    if (!tl_schluessel(id, &such)) return "";
    const tl_eintrag *e = (such >> 17) == 0x7F ? NULL : bsearch(&such, TL, TL_N, sizeof TL[0], tl_vgl);
    const tl_eintrag *e2 = e ? bsearch(&such, TL2, TL2_N, sizeof TL2[0], tl_vgl) : NULL;   /* Zweitname ("A oder B") */
    const tl_online *o = ton_hole(id);
    const char *ein1 = e && TL_N1(*e) ? TL_NAMEN + TL_N1(*e) : "", *ein2 = e2 && e2->b ? TL_NAMEN + e2->b : "";
    bool offiziell = e && TL_ART(*e) != 2;                  /* 1 offiziell, 3 Homebrew auf offizieller Nummer (ein1 = offizieller Name) */
    const char *n[2]; int k = 0;
    if (offiziell) {
        tl_dazu(n, &k, ein1);
        if (o && o->quelle == 'P') { tl_dazu(n, &k, o->n1); tl_dazu(n, &k, o->n2); }   /* JobeesLair nie auf offiziellen Nummern */
        tl_dazu(n, &k, ein2);
    } else {
        if (o) { tl_dazu(n, &k, o->n1); tl_dazu(n, &k, o->n2); }   /* der aktuelle Katalog zuerst */
        tl_dazu(n, &k, ein1); tl_dazu(n, &k, ein2);
    }
    if (!k) return "";
    return k == 2 ? VERB(a, n[0], T(" oder ", " or "), n[1]) : a_kopie(a, n[0]);
}
