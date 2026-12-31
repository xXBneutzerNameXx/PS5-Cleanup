/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_konsole.c - Modell und Laufwerks-Kopplung, 1:1 aus Kern.cs (1.0.5):
 * ModellTyp, ModellDigital, ModellReihe, LaufwerkText, KopplungsStufe,
 * KopplungsText (bis 1.0.10 auch SCHLUSS_TEXT, die Anleitung "Datenbank neu aufbauen" - seit 1.0.7 nie gezeigt). Nur Anzeige - die Kopplung wird nie angefasst.
 */
#include "kern.h"
#include <stdlib.h>

const char *kern_modell_typ(arena *a, const char *m)
{
    const char *x = a_gross(a, r_r(a, m ? m : "", "\\s", ""));
    if (r_m(x, "^CFI-1[012]")) return "fat";
    /* 1.5 (da_Chris86 01.12.2026): auch neuere Baureihen - Slim CFI-22xx (Japan) fehlte und hieß "unbekannt". Slim/Pro dürfen breit
     * erkannt werden (ihre Kopplung wird immer gelesen); die große PS5 bleibt bei 10/11/12, dort wird die Kopplung nicht gelesen. */
    if (r_m(x, "^CFI-2\\d")) return "slim";
    if (r_m(x, "^CFI-7\\d")) return "pro";   /* 1.0.6: auch die zweite Pro-Baureihe CFI-71xx (Sep. 2025, PS5 Dev Wiki) */
    return "";
}
bool kern_modell_digital(arena *a, const char *m) { return r_m(a_gross(a, r_r(a, m ? m : "", "\\s", "")), "^CFI-\\d{4}B"); }
const char *kern_modell_reihe(const char *typ, bool digital)
{
        if (!strcmp(typ, "fat")) return digital ? "PS5 Digital Edition" : "PS5";
    if (!strcmp(typ, "slim")) return digital ? "PS5 Slim Digital Edition" : "PS5 Slim";
    if (!strcmp(typ, "pro")) return "PS5 Pro";
    return T("unbekannt", "unknown");
}

/* NEU 1.5 (da_Chris86 01.12.2026, Bild "PS5 (erstes Modell)" bei einer CFI-1216A: "es soll schon eindeutig angezeigt werden, welche
 * Konsole es ist"): genauer Name mit Baureihe. Quelle: PS5 Dev Wiki (SKU Models) und Presse - große PS5 CFI-10xx (2020), 11xx (2021),
 * 12xx (2022); Slim CFI-20xx (2023), 21xx (Sep. 2025), 22xx (nur Japan); Pro CFI-70xx (Nov. 2024), 71xx (Sep. 2025). */
static int modell_baureihe(arena *a, const char *m)
{
    htreffer t = h_mt(a, a_gross(a, m ? m : ""), "^\\s*CFI-(\\d\\d)\\d\\d");
    return t.ok ? atoi(t.gr[1]) : -1;
}
static bool modell_zdd(arena *a, const char *m) { return h_m(a_gross(a, m ? m : ""), "^\\s*CFI-ZDD"); }
static const char *modell_name(kern *k, arena *a, const char *sonst);
/* F-046: wird für jeden Stand der Browser-Seite gerufen (mehrmals je Sekunde) - die wenigen möglichen Namen einmal merken statt jedes Mal im Speicher des Kerns */
const char *kern_modell_name(kern *k, const char *sonst)
{
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static char tab[24][96]; static int n;
    arena *a = arena_neu(); const char *s = modell_name(k, a, sonst), *r = NULL;
    if (s == sonst || !s) { arena_frei(a); return s; }
    pthread_mutex_lock(&m);
    for (int i = 0; i < n && !r; i++) if (!strcmp(tab[i], s)) r = tab[i];
    if (!r && n < 24 && strlen(s) < sizeof tab[0]) { strcpy(tab[n], s); r = tab[n++]; }
    pthread_mutex_unlock(&m);
    if (!r) r = a_kopie(k->a, s);
    arena_frei(a); return r;
}
static const char *modell_name(kern *k, arena *a, const char *sonst)
{
    const char *typ = k->MODELL_TYP ? k->MODELL_TYP : "", *m = k->MODELL_NR ? k->MODELL_NR : "";
    /* CFI-ZDD1 ist das abnehmbare Laufwerk (nur Slim und Pro) - meldet Sony diese Nummer, ist es eine Slim oder Pro (#316, #318) */
    if (!typ[0]) return modell_zdd(a, m) ? T("PS5 Slim oder Pro", "PS5 Slim or Pro") : sonst;
    const char *basis = kern_modell_reihe(typ, k->MODELL_DIGITAL);
    int r = modell_baureihe(a, m), erst = !strcmp(typ, "fat") ? 10 : !strcmp(typ, "slim") ? 20 : 70, bekannt = !strcmp(typ, "fat") ? 3 : 2;
    if (r < 0) return basis;
    if (!strcmp(typ, "slim") && r == 22) return VERB(a, basis, T(" (Japan-Modell)", " (Japan model)"));
    int n = r - erst + 1;
    if (n == 1) return VERB(a, basis, T(" (erstes Modell)", " (first model)"));
    if (n == 2 && bekannt >= 2) return VERB(a, basis, T(" (2. Modell)", " (2nd model)"));
    if (n == 3 && bekannt >= 3) return VERB(a, basis, T(" (3. Modell)", " (3rd model)"));
    return VERB(a, basis, T(" (neueres Modell)", " (newer model)"));
}
const char *kern_modell_nr(arena *a, const char *m)
{
    if (!m || !m[0]) return T("Modell nicht erkannt", "Model not detected");
    if (modell_zdd(a, m)) return T("Modellnummer nicht lesbar", "Model number not readable");
    return a_kopie_n(a, m, strcspn(m, " "));
}

/* NEU 1.0.6 (da_Chris86 28.10.2026): Modellzeile "CFI-7021 · Europa · seit Nov. 2024" statt "CFI-7021 B01Y".
 * Region aus den letzten beiden Ziffern, Datum aus der Baureihe - Quelle: PS5 Dev Wiki (SKU Models).
 * Unbekannte Nummern: nur die Nummer. Das Anhängsel nach dem Leerzeichen (z. B. "B01Y") sagt dem Nutzer nichts. */
const char *kern_modell_zeile(arena *a, const char *m)
{
    const char *x = a_gross(a, m ? m : "");
    htreffer t = h_mt(a, x, "^\\s*(CFI-(\\d)(\\d)(\\d\\d)[A-Z]*)");
    if (modell_zdd(a, x)) return T("Modellnummer nicht lesbar", "Model number not readable");   /* NEU 1.5 (#316, #318) */
    if (!t.ok) return m && m[0] ? m : "";
    const char *nr = t.gr[1];
    int reihe = (t.gr[2][0] - '0') * 10 + (t.gr[3][0] - '0'), reg = atoi(t.gr[4]);
    const char *region = NULL, *seit = NULL;
    if (reihe == 70 || reihe == 71) {   /* PS5 Pro: eigene Regionsnummern; 71 = zweite Baureihe */
        switch (reg) { case 0: region = "Japan"; break; case 2: region = T("Australien", "Australia"); break; case 14: region = T("Süd-/Mittelamerika", "South/Central America"); break;
                       case 19: region = T("USA/Kanada", "US/Canada"); break; case 20: region = T("Mexiko", "Mexico"); break; case 21: region = T("Europa", "Europe"); break;
                       case 22: region = T("Südostasien/Korea", "Southeast Asia/Korea"); break; }
        seit = reihe == 70 ? T("Nov. 2024", "Nov 2024") : T("Sep. 2025", "Sep 2025");
    } else {
        switch (reg) { case 0: region = "Japan"; break; case 2: region = T("Australien", "Australia"); break; case 8: region = T("Osteuropa/Indien", "Eastern Europe/India"); break;
                       case 9: region = "China"; break; case 14: region = T("Süd-/Mittelamerika", "South/Central America"); break; case 15: region = T("USA/Kanada", "US/Canada"); break;
                       case 16: region = T("Europa", "Europe"); break; case 18: region = T("Südostasien/Korea", "Southeast Asia/Korea"); break; }
        if (reihe == 10) seit = T("Nov. 2020", "Nov 2020");
        else if (reihe == 11) seit = "2021";
        else if (reihe == 12) seit = "2022";
        else if (reihe == 20) seit = T("Nov. 2023", "Nov 2023");
        else if (reihe == 21) seit = T("Sep. 2025", "Sep 2025");   /* NEU 1.5 */
    }
    const char *z = nr;
    if (region) z = VERB(a, z, " · ", region);
    if (seit) z = VERB(a, z, T(" · seit ", " · since "), seit);
    /* Sonderedition 30 Jahre PlayStation (Slim und Pro): Endung B30 statt B01 (PS5 Dev Wiki, da_Chris86 28.10.2026) */
    if (h_m(x, "^\\s*CFI-\\d{4}[A-Z]*\\s*B30")) z = VERB(a, z, " · 30th Anniversary Edition");
    return z;
}

/* Klartext zum ausgelesenen Laufwerks-Status (nur lesend ermittelt)
 * NEU 1.0.6 (da_Chris86 28.10.2026): ohne Statuswerte - Titel vor dem Doppelpunkt, danach ein kurzer Satz
 * NEU 1.0.8 (da_Chris86 06.11.2026: "Der User soll feststellen können, ist mein Laufwerk gekoppelt, ist mein Laufwerk nicht gekoppelt"):
 * alle Werte 0..6 in Worten statt "Nicht sicher bestimmbar". Die Namen sind Sonys eigene: 0 PAIRED, 1 PAIRED_TO_ANOTHER, 2 NOT_PAIRED,
 * 3 REGISTER_INCOMPLETE, 4 DELETE_INCOMPLETE, 5 FACTORY_PAIRED, 6 FACTORY_PAIRED_TO_ANOTHER (earthonion/ddd_status). Gefragt wird ohne
 * die Kennung des Laufwerks - dann meldet eine online gekoppelte Slim/Pro 1 und eine ab Werk gekoppelte Slim 6 (ddd_status, README);
 * mit der Kennung meldet dieselbe Konsole 5 statt 6 (bc160201983/Troubleshoot-PS5-disc-drive-pairing, 09.10.2026). "TO_ANOTHER" heißt
 * also nicht "mit einer anderen Konsole" - ob ein Laufwerk schon woanders gekoppelt war, sagt keiner der Werte. */
const char *kern_laufwerk_text(kern *k)
{
    const char *typ = k->MODELL_TYP ? k->MODELL_TYP : "";
    /* NEU 1.5 (da_Chris86 01.12.2026, Vorschlag mit Bild abgestimmt): Titel vor dem Doppelpunkt ist die Überschrift der Laufwerks-Karte */
    if (!strcmp(typ, "fat")) {
        if (k->MODELL_DIGITAL) return T("Digital Edition: Kein Laufwerk, keine Kopplung.", "Digital Edition: no disc drive, no pairing.");
        return T("Laufwerk fest eingebaut: Keine Kopplung nötig.", "Built-in disc drive: no pairing needed.");
    }
    if (!k->DDD_BEKANNT) return T("Kopplung nicht lesbar: Konnte nicht gelesen werden.", "Pairing not readable: could not be read.");
    int s = k->DDD_STATUS;
    switch (s) {
    case 0: return T("Laufwerk gekoppelt: Diese Konsole ist mit einem Laufwerk gekoppelt.", "Disc drive paired: this console is paired with a disc drive.");
    case 1: return T("Laufwerk gekoppelt (online): Ein Laufwerk wurde online mit dieser Konsole gekoppelt.", "Disc drive paired (online): a disc drive was paired online with this console.");
    case 2: return T("Kein Laufwerk gekoppelt: Mit dieser Konsole ist kein Laufwerk gekoppelt.", "No disc drive paired: no disc drive is paired with this console.");
    case 3: return T("Koppeln nicht abgeschlossen: Das Koppeln wurde begonnen, aber nicht abgeschlossen.", "Pairing not finished: pairing was started but not completed.");
    case 4: return T("Entkoppeln nicht abgeschlossen: Das Entkoppeln wurde begonnen, aber nicht abgeschlossen.", "Unpairing not finished: unpairing was started but not completed.");
    case 5: case 6: return T("Laufwerk gekoppelt (ab Werk): Die Konsole kam mit gekoppeltem Laufwerk aus dem Werk.", "Disc drive paired (factory): the console left the factory with its disc drive paired.");
    }
    return T("Kopplung nicht lesbar: Konnte nicht gelesen werden.", "Pairing not readable: could not be read.");
}
const char *kern_laufwerk_unter(kern *k)
{
    const char *typ = k->MODELL_TYP ? k->MODELL_TYP : "";
    if (!strcmp(typ, "fat")) return k->MODELL_DIGITAL ? T("kein Laufwerk, keine Kopplung", "no disc drive, no pairing") : T("keine Kopplung nötig", "no pairing needed");
    return T("PS5 Cleanup verändert die Kopplung nie", "PS5 Cleanup never changes the pairing");
}
int kern_laufwerk_art(kern *k)
{
    const char *typ = k->MODELL_TYP ? k->MODELL_TYP : "";
    if (!strcmp(typ, "fat")) return k->MODELL_DIGITAL ? 0 : 1;
    kopplungsart ks = kern_kopplungs_stufe(k);
    return ks == KOPPLUNG_BESTAETIGT ? 1 : ks == KOPPLUNG_KEINE ? 0 : 3;
}
kopplungsart kern_kopplungs_stufe(kern *k)
{
    if (k->MODELL_TYP && !strcmp(k->MODELL_TYP, "fat")) return KOPPLUNG_KEINE;
    if (!k->DDD_BEKANNT) return KOPPLUNG_NICHT_AUSLESBAR;
    switch (k->DDD_STATUS) {
    case 0: case 1: case 5: case 6: return KOPPLUNG_BESTAETIGT;
    case 2: return KOPPLUNG_KEINE;
    case 3: case 4: return KOPPLUNG_UNKLAR;   /* 1.0.8: begonnen, aber nicht fertig (gelb) */
    }
    return KOPPLUNG_NICHT_AUSLESBAR;
}
const char *kern_kopplungs_text(kern *k) { return VERB(k->a, kern_laufwerk_text(k), T(" Das Programm fasst die Kopplung nie an.", " The program never touches the pairing.")); }

