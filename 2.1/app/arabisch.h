/* NEU 1.9 (Arabisch, da_Chris86 13.12.2026): arabische Schrift am Fernseher.
 * Der Fernseher zeichnet Zeichen für Zeichen (stb_truetype) - das kann weder die Buchstaben verbinden noch von rechts nach links setzen.
 * ar_anzeige() macht aus einem Text in Lesereihenfolge (wie er im Programm steht) die Zeichenfolge, die von links nach rechts gezeichnet
 * genau richtig aussieht:
 *   1. Formen: jeder arabische Buchstabe bekommt seine Form je nach Stellung (allein / am Anfang / in der Mitte / am Ende) aus dem
 *      Unicode-Block "Arabic Presentation Forms" (FB50-FDFF, FE70-FEFF) - DejaVu Sans hat sie alle (geprüft 13.12.2026: 141 von 141 in
 *      FE70-FEFC). Lam + Alif wird zur Pflicht-Ligatur (لا).
 *   2. Richtung (vereinfacht nach dem Unicode-Bidi-Verfahren): arabische Stücke von rechts nach links, lateinische Wörter, Zahlen, Pfade
 *      und Spielnamen bleiben von links nach rechts. Satz- und Leerzeichen zwischen zwei Stücken gleicher Richtung gehören dazu, sonst zur
 *      Richtung des Absatzes (von rechts nach links, sobald Arabisch vorkommt). Klammern werden in arabischen Stücken gespiegelt.
 * Texte ohne arabisches Zeichen kommen unverändert zurück (kein Aufwand für die anderen Sprachen).
 * Grenzen (bewusst): keine eingebetteten Richtungs-Steuerzeichen, keine arabisch-indischen Ziffern-Regeln (die Übersetzung nutzt 0-9).
 * Eigene Datei, damit test/kern/test_arabisch.c genau diesen Code am PC prüft. */
#ifndef ARABISCH_H
#define ARABISCH_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define AR_MAX 512   /* höchstens so viele Zeichen je Text - längere bleiben unverändert (kommen am Fernseher nicht vor) */

static uint32_t ar_lesen(const unsigned char **p)
{
    const unsigned char *s = *p; uint32_t c = s[0];
    int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    if (n == 1) { *p = s + 1; return c < 0x80 ? c : 0xFFFD; }
    c &= (n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07);
    for (int i = 1; i < n; i++) { if ((s[i] & 0xC0) != 0x80) { *p = s + i; return 0xFFFD; } c = (c << 6) | (s[i] & 0x3F); }
    *p = s + n; return c;
}
static size_t ar_schreiben(char *o, uint32_t c)
{
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | (c >> 6)); o[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | (c >> 12)); o[1] = (char)(0x80 | ((c >> 6) & 0x3F)); o[2] = (char)(0x80 | (c & 0x3F)); return 3; }
    o[0] = (char)(0xF0 | (c >> 18)); o[1] = (char)(0x80 | ((c >> 12) & 0x3F)); o[2] = (char)(0x80 | ((c >> 6) & 0x3F)); o[3] = (char)(0x80 | (c & 0x3F)); return 4;
}
static bool ar_rtl(uint32_t c)   /* von rechts nach links: Arabisch samt Formen, Hebräisch */
{
    return (c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFC);   /* Prüfung 676: ohne U+FEFF (unsichtbar) */
}
static bool ar_ltr(uint32_t c)   /* starke Zeichen von links nach rechts: Buchstaben und Ziffern anderer Schriften */
{
    if (c >= '0' && c <= '9') return true;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    if (c < 0xC0 || c == 0xD7 || c == 0xF7) return false;                       /* ASCII-/Latin-1-Satzzeichen und Symbole: neutral */
    if (c >= 0x2000 && c <= 0x2BFF) return false;                                /* Satzzeichen, Pfeile, Symbole: neutral */
    if (c >= 0x3000 && c <= 0x303F) return false;
    if (c >= 0xE000 && c <= 0xF8FF) return false;                                /* eigene Symbole (Tasten) */
    if (c >= 0xFE00 && c <= 0xFE6F) return false;
    return !ar_rtl(c);
}
static bool ar_durchsichtig(uint32_t c)   /* Vokalzeichen: zählen beim Verbinden nicht */
{
    return (c >= 0x064B && c <= 0x065F) || c == 0x0670 || (c >= 0x06D6 && c <= 0x06DC) || (c >= 0x06DF && c <= 0x06E4) ||
           c == 0x06E7 || c == 0x06E8 || (c >= 0x06EA && c <= 0x06ED);
}
/* Formen: [0] allein, [1] am Ende, [2] am Anfang, [3] in der Mitte; art 'D' verbindet nach beiden Seiten, 'R' nur zum vorigen Buchstaben */
typedef struct { uint16_t cp; char art; uint16_t f[4]; } ar_form;
static const ar_form AR_FORMEN[] = {
    { 0x0621, 'U', { 0xFE80, 0, 0, 0 } },
    { 0x0622, 'R', { 0xFE81, 0xFE82, 0, 0 } }, { 0x0623, 'R', { 0xFE83, 0xFE84, 0, 0 } }, { 0x0624, 'R', { 0xFE85, 0xFE86, 0, 0 } },
    { 0x0625, 'R', { 0xFE87, 0xFE88, 0, 0 } }, { 0x0626, 'D', { 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C } }, { 0x0627, 'R', { 0xFE8D, 0xFE8E, 0, 0 } },
    { 0x0628, 'D', { 0xFE8F, 0xFE90, 0xFE91, 0xFE92 } }, { 0x0629, 'R', { 0xFE93, 0xFE94, 0, 0 } }, { 0x062A, 'D', { 0xFE95, 0xFE96, 0xFE97, 0xFE98 } },
    { 0x062B, 'D', { 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C } }, { 0x062C, 'D', { 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0 } }, { 0x062D, 'D', { 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4 } },
    { 0x062E, 'D', { 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8 } }, { 0x062F, 'R', { 0xFEA9, 0xFEAA, 0, 0 } }, { 0x0630, 'R', { 0xFEAB, 0xFEAC, 0, 0 } },
    { 0x0631, 'R', { 0xFEAD, 0xFEAE, 0, 0 } }, { 0x0632, 'R', { 0xFEAF, 0xFEB0, 0, 0 } }, { 0x0633, 'D', { 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4 } },
    { 0x0634, 'D', { 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8 } }, { 0x0635, 'D', { 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC } }, { 0x0636, 'D', { 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0 } },
    { 0x0637, 'D', { 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4 } }, { 0x0638, 'D', { 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8 } }, { 0x0639, 'D', { 0xFEC9, 0xFECA, 0xFECB, 0xFECC } },
    { 0x063A, 'D', { 0xFECD, 0xFECE, 0xFECF, 0xFED0 } }, { 0x0640, 'D', { 0x0640, 0x0640, 0x0640, 0x0640 } },
    { 0x0641, 'D', { 0xFED1, 0xFED2, 0xFED3, 0xFED4 } }, { 0x0642, 'D', { 0xFED5, 0xFED6, 0xFED7, 0xFED8 } }, { 0x0643, 'D', { 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC } },
    { 0x0644, 'D', { 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0 } }, { 0x0645, 'D', { 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4 } }, { 0x0646, 'D', { 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8 } },
    { 0x0647, 'D', { 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC } }, { 0x0648, 'R', { 0xFEED, 0xFEEE, 0, 0 } }, { 0x0649, 'D', { 0xFEEF, 0xFEF0, 0xFBE8, 0xFBE9 } },
    { 0x064A, 'D', { 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4 } },
    /* persische Zusatzbuchstaben (kommen in Spielnamen vor) */
    { 0x067E, 'D', { 0xFB56, 0xFB57, 0xFB58, 0xFB59 } }, { 0x0686, 'D', { 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D } }, { 0x0698, 'R', { 0xFB8A, 0xFB8B, 0, 0 } },
    { 0x06A9, 'D', { 0xFB8E, 0xFB8F, 0xFB90, 0xFB91 } }, { 0x06AF, 'D', { 0xFB92, 0xFB93, 0xFB94, 0xFB95 } }, { 0x06CC, 'D', { 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF } },
};
static const ar_form *ar_form_von(uint32_t c)
{
    for (size_t i = 0; i < sizeof AR_FORMEN / sizeof AR_FORMEN[0]; i++) if (AR_FORMEN[i].cp == c) return &AR_FORMEN[i];
    return NULL;
}
static uint32_t ar_lamalif(uint32_t alif, bool ende)   /* Lam + Alif-Art -> Ligatur; 0 = keine */
{
    switch (alif) {
        case 0x0622: return ende ? 0xFEF6 : 0xFEF5;
        case 0x0623: return ende ? 0xFEF8 : 0xFEF7;
        case 0x0625: return ende ? 0xFEFA : 0xFEF9;
        case 0x0627: return ende ? 0xFEFC : 0xFEFB;
    }
    return 0;
}
static bool ar_in(uint32_t c, const char *menge) { return c > 0 && c < 128 && strchr(menge, (int)c) != NULL; }
static uint32_t ar_spiegel(uint32_t c)
{
    switch (c) { case '(': return ')'; case ')': return '('; case '[': return ']'; case ']': return '['; case '{': return '}'; case '}': return '{';
                 case '<': return '>'; case '>': return '<'; case 0xAB: return 0xBB; case 0xBB: return 0xAB; }
    return c;
}

/* Text in Lesereihenfolge -> Zeichenfolge zum Zeichnen von links nach rechts. Ohne arabisches Zeichen (oder zu lang / Puffer zu klein):
 * t selbst. Sonst puf (mit Nullbyte). */
static const char *ar_anzeige(const char *t, char *puf, size_t n)
{
    if (!t) return t;
    bool hat = false;
    for (const unsigned char *p = (const unsigned char *)t; *p; p++) if (*p == 0xD8 || *p == 0xD9 || *p == 0xDA || *p == 0xDB || *p == 0xEF) { hat = true; break; }
    if (!hat) return t;
    uint32_t c[AR_MAX], s[AR_MAX]; int m = 0;
    const unsigned char *p = (const unsigned char *)t;
    while (*p) { if (m == AR_MAX) return t; c[m++] = ar_lesen(&p); }
    bool rtl_da = false; for (int i = 0; i < m; i++) if (ar_rtl(c[i])) { rtl_da = true; break; }
    if (!rtl_da) return t;
    /* 1. Formen */
    int k = 0;
    for (int i = 0; i < m; i++) {
        const ar_form *f = ar_form_von(c[i]);
        if (!f) { s[k++] = c[i]; continue; }
        int v = i - 1; while (v >= 0 && ar_durchsichtig(c[v])) v--;
        const ar_form *fv = v >= 0 ? ar_form_von(c[v]) : NULL;
        bool vorne = fv && fv->art == 'D';   /* der vorige Buchstabe verbindet zum nächsten (nur beidseitig verbindende) */
        int h = i + 1; while (h < m && ar_durchsichtig(c[h])) h++;
        if (c[i] == 0x0644 && h < m && ar_lamalif(c[h], false)) {   /* Lam + Alif: eine Ligatur, verbindet nur nach rechts */
            s[k++] = ar_lamalif(c[h], vorne);
            for (int j = i + 1; j < h; j++) s[k++] = c[j];             /* Vokalzeichen dazwischen bleiben erhalten */
            i = h; continue;
        }
        const ar_form *fh = h < m ? ar_form_von(c[h]) : NULL;
        bool hinten = f->art == 'D' && fh && fh->art != 'U';
        if (vorne && f->art == 'U') vorne = false;
        int form = f->art == 'U' ? 0 : f->art == 'R' ? (vorne ? 1 : 0) : (vorne && hinten ? 3 : vorne ? 1 : hinten ? 2 : 0);
        s[k++] = f->f[form] ? f->f[form] : f->f[0];
    }
    /* 1.9 (Vorschau 13.12.2026: "تم تحريرها" stieß an "2 KB"): Leerzeichen am Rand bleiben an ihrer Seite - Textstücke werden am
     * Fernseher aneinandergesetzt (Zahl + " تم تحريرها"), der Abstand gehört zwischen die Stücke, nicht ans andere Ende */
    int rand_v = 0, rand_h = 0;
    while (rand_v < k && s[rand_v] == ' ') rand_v++;
    while (rand_h < k - rand_v && s[k - 1 - rand_h] == ' ') rand_h++;
    if (rand_v) memmove(s, s + rand_v, sizeof s[0] * (size_t)(k - rand_v));
    k -= rand_v + rand_h;
    /* 2. Richtung: 1 = rechts nach links, 0 = links nach rechts, 2 = Zahl im arabischen Text, -1 = neutral.
     * 1.9 (Browser-Vergleich 13.12.2026): Absatz immer von rechts nach links, sobald ein arabischer Buchstabe vorkommt (wie der Browser mit
     * direction:rtl) - auch wenn die Zeile mit "PS5" anfängt (umbrochene Zeilen). Zahlen nach dem Unicode-Verfahren: steht davor (über
     * Neutrale hinweg) ein lateinisches Wort, gehören sie dazu; sonst sind sie eine eigene Zahl (links nach rechts gelesen), die für die
     * Zeichen dazwischen wie Arabisch zählt - "181 bytes" im arabischen Satz steht dann wie im Browser als zwei Stücke. */
    signed char d[AR_MAX];
    const int absatz = 1;
    for (int i = 0; i < k; i++) d[i] = ar_rtl(s[i]) ? 1 : ar_ltr(s[i]) ? 0 : -1;
    { int stark = absatz;
      for (int i = 0; i < k; i++) {
          bool ziffer = s[i] >= '0' && s[i] <= '9';
          if (ziffer) { d[i] = stark == 0 ? 0 : 2; continue; }
          if (d[i] >= 0) stark = d[i];
      } }
    for (int i = 0; i < k; ) {   /* NEU 1.9 (Konsolentest 14.12.2026: "00000000PREORDER" stand als "PREORDER00000000"): Ziffern, die ohne
                                  * Leerzeichen vor einem lateinischen Buchstaben stehen, gehören zu diesem Wort */
        if (d[i] != 2) { i++; continue; }
        int j = i; while (j < k && d[j] == 2) j++;
        if (j < k && d[j] == 0) for (int q = i; q < j; q++) d[q] = 0;
        i = j;
    }
    for (int i = 1; i + 1 < k; i++)   /* 1,5 / 290,6 / 1.9: ein Trennzeichen zwischen zwei Ziffern gehört zur Zahl */
        if (d[i] < 0 && (s[i] == ',' || s[i] == '.' || s[i] == ':') && d[i - 1] == 2 && d[i + 1] == 2) d[i] = 2;
    for (int i = 0; i < k; i++) if (s[i] == '%' && i > 0 && d[i - 1] == 2) d[i] = 2;   /* 50% */
    { int stk[64], sn = 0;   /* NEU 1.9 (Sichtprüfung 22.12.2026: "(M.2 – L.A. Noire (CUSA09172" - die schließende Klammer sprang ans andere
                              * Ende): Klammerpaare wie Unicode-Bidi N0 - steht darin Arabisch oder eine Zahl im arabischen Text, laufen beide
                              * Klammern von rechts nach links; steht darin nur Lateinisches und davor ebenfalls, gehören beide zum lateinischen Stück */
      for (int i = 0; i < k; i++) {
          if (s[i] == '(' || s[i] == '[') { if (sn < 64) stk[sn++] = i; continue; }
          if ((s[i] != ')' && s[i] != ']') || sn == 0) continue;
          int a = stk[--sn]; if ((s[a] == '(') != (s[i] == ')')) continue;
          bool r_in = false, l_in = false;
          for (int q = a + 1; q < i; q++) { if (d[q] == 1 || d[q] == 2) r_in = true; else if (d[q] == 0) l_in = true; }
          int r = -1;
          if (r_in) r = 1;
          else if (l_in) { int v = a - 1; while (v >= 0 && d[v] < 0) v--; r = (v >= 0 ? (d[v] == 2 ? 1 : d[v]) : absatz) == 0 ? 0 : 1; }
          if (r >= 0) { d[a] = (signed char)r; d[i] = (signed char)r; }
      } }
    for (int i = 0; i < k; ) {   /* neutrale Folgen auflösen */
        if (d[i] >= 0) { i++; continue; }
        int j = i; while (j < k && d[j] < 0) j++;
        int links = i > 0 ? (d[i - 1] == 2 ? 1 : d[i - 1]) : absatz, rechts = j < k ? (d[j] == 2 ? 1 : d[j]) : absatz;
        int r = (links == rechts) ? links : absatz;
        for (int q = i; q < j; q++) d[q] = (signed char)r;
        /* Zeichen, die ohne Leerzeichen an einem lateinischen Wort/Pfad/Zahl kleben, gehören dazu: vorne / \ . - + # ~ _ ("/data",
         * ".ffpkg", "-5"), hinten / \ % ("homebrew/", "50%") - ein Satzpunkt am Ende bleibt beim Absatz */
        if (r != 0 && j < k && d[j] == 0) for (int q = j - 1; q >= i && ar_in(s[q], "/\\.-+#~_"); q--) d[q] = 0;
        if (r != 0 && i > 0 && d[i - 1] == 0)   /* 1.9 (Konsolentest 14.12.2026: "™DRIVECLUB"): auch ™ ® © hinten am Namen */
            for (int q = i; q < j && (ar_in(s[q], "/\\%") || s[q] == 0x2122 || s[q] == 0xAE || s[q] == 0xA9); q++) d[q] = 0;
        i = j;
    }
    /* Stücke gleicher Richtung; im Absatz von rechts nach links die Reihenfolge der Stücke umdrehen, in jedem RTL-Stück die Zeichen */
    int st[AR_MAX], en[AR_MAX], ns = 0;
    for (int i = 0; i < k; ) { int j = i; while (j < k && d[j] == d[i]) j++; st[ns] = i; en[ns] = j; ns++; i = j; }
    size_t o = 0;
    for (int q = 0; q < rand_v; q++) { if (o + 2 > n) return t; puf[o++] = ' '; }
    for (int a = 0; a < ns; a++) {
        int x = absatz == 1 ? ns - 1 - a : a;
        if (d[st[x]] == 1) { for (int q = en[x] - 1; q >= st[x]; q--) { if (o + 5 > n) return t; o += ar_schreiben(puf + o, ar_spiegel(s[q])); } }
        else { for (int q = st[x]; q < en[x]; q++) { if (o + 5 > n) return t; o += ar_schreiben(puf + o, s[q]); } }
    }
    for (int q = 0; q < rand_h; q++) { if (o + 2 > n) return t; puf[o++] = ' '; }
    puf[o] = 0;
    return puf;
}
#endif
