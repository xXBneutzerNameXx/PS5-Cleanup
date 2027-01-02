/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_ps4tr.c - NEU 1.9 (16.12.2026): Aufbau der Trophäen-Dateien von PS4-Spielen auf der PS5 - nur Rechnen auf Daten im Speicher,
 * kein Dateizugriff (den macht app/plattform_ps5.c). Belegt auf der Testkonsole .102 (FW 13.60, doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md):
 *
 *   TRPUSER.DAT  - liegt verschlüsselt im Gesamtzähler /user/home/<Konto>/trophy/data/sce_trop/trophy.img und führt die PS4-Spiele des
 *                  Kontos. Big-endian: Kopf (u32 0xB4D2A85F, u32 0x00010000, u32 Anzahl Verzeichnis-Einträge), ab 0x30 das Verzeichnis
 *                  (je 0x20: u32 Art, u32 Größe, u32 Fassung, u32 Anzahl, u64 Stelle). Art 0x300 = ein Eintrag je Spiel (0x10 Kopf + 0x100,
 *                  ab +0x10 die Listen-Nummer NPWRxxxxx_xx, ab +0xB0 die erspielten Trophäen je Stufe: u32 Platin, Gold, Silber, Bronze),
 *                  Art 0x200 hält zweimal die Anzahl der Spiele (+0x30 und +0x50 ab Blockanfang) und dazwischen (+0x40..+0x4F) die
 *                  Summe der erspielten Trophäen aller PS4-Spiele je Stufe.
 *                  Die PS5 hängte nach dem Austragen eines Spiels (Eintrag weg, beide Zähler -1) ein neu gestartetes Spiel sauber hinten an
 *                  und erhöhte beide Zähler wieder (Test 16.12.2026: Heavy Rain ausgetragen, danach Driveclub gestartet). Beim Erspielen
 *                  (Driveclub 16.12.2026, 1x Silber + 3x Bronze) zählte sie den Eintrag des Spiels (+0xB0) und die Summe (Art 0x200 +0x40)
 *                  gleich hoch und schrieb dieselben Zahlen in trpsummary.dat.
 *   TRPTITLE.DAT - Fortschritt eines PS4-Spiels (trophy/data/<NPWR>/trophy.img). Kopf 0x8D1F8D08, Verzeichnis wie oben; Art 0x500 = je
 *                  Trophäe (+0x10 Nummer, +0x14 Stufe 1 Platin .. 4 Bronze), Art 0x800 = je Trophäe (+0x10 Nummer, +0x14 Zustand
 *                  1 = erspielt, dazu +0x18 0x2000 und zwei Zeitstempel; 0 = offen) - Aufbau nach Zubastic/PS5-Trophy-Info docs/PS4_IMPORT.md,
 *                  den Zustand an Driveclub vorher/nachher (.102, 16.12.2026) nachgesehen (die Doku nannte 0x100 - so stand es nie da).
 *   trpsummary.dat - unverschlüsselt neben dem Gesamtzähler: {"format":1,"earnedTrophies":{"platinum":0,"gold":0,"silver":0,"bronze":0}}
 *                  = die Summe der PS4-Trophäen (die PS5-Trophäen zählen nicht mit - am 16.12.2026 standen dort 0, obwohl drei PS5-Spiele
 *                  je eine Bronze-Trophäe hatten).
 */
#include "kern.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const unsigned char *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static void setze32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }

typedef struct { uint32_t art, groesse, anzahl; uint64_t stelle; } vz_eintrag;
/* Verzeichnis lesen; false = Aufbau unbekannt */
static bool verzeichnis(const unsigned char *d, size_t n, uint32_t kopf, vz_eintrag *vz, int max, int *anz)
{
    if (n < 0x30 || be32(d) != kopf || be32(d + 4) != 0x00010000u) return false;
    uint32_t z = be32(d + 8);
    if (z == 0 || z > (uint32_t)max || 0x30 + (size_t)z * 0x20 > n) return false;
    for (uint32_t i = 0; i < z; i++) {
        const unsigned char *e = d + 0x30 + i * 0x20;
        vz[i].art = be32(e); vz[i].groesse = be32(e + 4); vz[i].anzahl = be32(e + 12); vz[i].stelle = be64(e + 16);
        if (vz[i].groesse == 0 || vz[i].groesse > 0x10000 || vz[i].anzahl > 100000) return false;
        if (vz[i].stelle > n || (uint64_t)vz[i].anzahl * (0x10 + vz[i].groesse) > n - vz[i].stelle) return false;
    }
    *anz = (int)z;
    return true;
}
static int finde_art(const vz_eintrag *vz, int anz, uint32_t art) { for (int i = 0; i < anz; i++) if (vz[i].art == art) return i; return -1; }

/* gemeinsame Prüfung der Spiele-Liste (TRPUSER.DAT) für Aus- und Eintragen: Verzeichnis, Spiele am Ende, Kennungen. Ob die Zähler zur Liste passen, spielt
 * keine Rolle (F-094, siehe unten). npwr (darf NULL sein): Stelle seines Eintrags in li->treffer (-1 = nicht in der Liste). 0 = in Ordnung, -1 = Aufbau unbekannt (grund). */
typedef struct { size_t a3, a2, schritt; uint32_t spiele; int i3, treffer; uint32_t z1, z2, ges[4]; } liste_info;   /* z1, z2, ges: die Zähler, wie die PS5 sie geschrieben hat */
/* NEU 2.1 (C1; #3431, #3590/#3591, #3647: auf drei Konsolen "Zähler passen nicht", ohne zu sagen, welcher): die Abweichung dazu. Nie eine Zahl - die
 * Trophäen stehen öffentlich im PSN-Profil und würden den Nutzer verraten, und schon ein Unterschied kann die Zahl selbst sein (leerer Gesamtzähler, Prüfung
 * 797 P3-4). Nur gleich, höher oder niedriger, und ob der Unterschied genau einem oder zwei Spielen der Liste entspricht. */
static const char *vergl(long long u) { return u > 0 ? TP("höher", "higher") : u < 0 ? TP("niedriger", "lower") : TP("gleich", "equal"); }
/* entspricht der Unterschied genau den Trophäen eines Spiels der Liste (1) oder zweier zusammen (2)? Dann fehlen sie im Gesamtzähler oder zählen doppelt. 0 = nein */
static int spiele_mit(const unsigned char *d, size_t a3, size_t schritt, uint32_t spiele, const long long u[4], int vz)
{
    for (uint32_t j = 0; j < spiele; j++) { bool g = true; for (int s = 0; s < 4; s++) if ((long long)be32(d + a3 + j * schritt + 0xB0 + 4 * s) != vz * u[s]) g = false; if (g) return 1; }
    for (uint32_t j = 0; j < spiele && spiele <= 3000; j++) for (uint32_t i = j + 1; i < spiele; i++) {
        bool g = true;
        for (int s = 0; s < 4 && g; s++) g = (long long)be32(d + a3 + j * schritt + 0xB0 + 4 * s) + (long long)be32(d + a3 + i * schritt + 0xB0 + 4 * s) == vz * u[s];
        if (g) return 2;
    }
    return 0;
}
/* NEU 2.1 (da_Chris86 31.12.2026 20:25: "sowas muss vorher passieren"): die ganze Lage der Spiele-Liste in einer Zeile fürs Protokoll - damit schon die erste
 * Meldung die Ursache zeigt. Aufbau, jeder Zähler gegenüber der Liste, die Zusammenfassung (trpsummary.dat, sw, NULL = nicht lesbar) und welche Eigenschaft im
 * Eintrag der Spiele einen abweichenden Zähler genau erklärt (z. B. "Feld 70 Bit 4": er zählt nur Spiele mit dieser Markierung). Keine Trophäen-Zahl, keine
 * Zahl der Spiele, keine Kennung - nur Stellen im Aufbau und gleich/höher/niedriger. *gut = alles wie bekannt. */
static void eigenschaft_suchen(const unsigned char *d, size_t a3, size_t schritt, uint32_t spiele, bool nach_zahl, uint32_t zahl, const uint64_t ges[4], char *aus, size_t gl)
{
    int k = 0; size_t l = 0; aus[0] = 0;
    for (size_t o = 0x20; o + 4 <= schritt && k < 4; o += 4) {
        if ((o >= 0x50 && o < 0x64) || (o >= 0xB0 && o < 0xC0)) continue;        /* Schlüssel des Spiels, seine Trophäen */
        for (int bit = -1; bit < 32 && k < 4; bit++) {
            if (o >= 0x80 && o < 0xE0 && bit >= 0) break;                       /* Zeitstempel: nur leer oder gefüllt */
            uint32_t z[2] = { 0, 0 }; uint64_t s[2][4] = { { 0 } };
            for (uint32_t j = 0; j < spiele; j++) {
                const unsigned char *e = d + a3 + j * schritt; uint32_t v = be32(e + o); int ja = bit < 0 ? v != 0 : (int)(v >> bit & 1u);
                z[ja]++; for (int q = 0; q < 4; q++) s[ja][q] += be32(e + 0xB0 + 4 * q);
            }
            if (!z[0] || !z[1]) continue;                                       /* bei allen gleich: erklärt nichts */
            for (int ja = 1; ja >= 0 && k < 4; ja--) {
                if (nach_zahl ? z[ja] != zahl : memcmp(s[ja], ges, sizeof s[ja]) != 0) continue;
                char f[40]; if (bit < 0) snprintf(f, sizeof f, "%zX %s", o, ja ? TP("gefüllt", "filled") : TP("leer", "empty")); else snprintf(f, sizeof f, "%zX Bit %d%s", o, bit, ja ? "" : TP(" nicht gesetzt", " not set"));
                if (l < gl) l += (size_t)snprintf(aus + l, gl - l, "%s%s", k ? ", " : "", f);
                k++;
            }
        }
    }
}
const char *kern_trpuser_lage(arena *a, const unsigned char *d, size_t n, const int *sw, bool *gut)
{
    *gut = false;
    vz_eintrag vz[16]; int anz = 0;
    if (!d || n < 0x30) return TP("nicht lesbar oder zu kurz", "not readable or too short");
    if (!verzeichnis(d, n, 0xB4D2A85Fu, vz, 16, &anz)) return a_fmt(a, TP("Kopf %08X, Fassung %08X, Arten %u - unbekannt", "header %08X, version %08X, types %u - unknown"), be32(d), be32(d + 4), be32(d + 8));
    const char *t = TP("Arten", "types");
    for (int i = 0; i < anz; i++) t = a_fmt(a, "%s %X:%X", t, vz[i].art, vz[i].groesse);
    int i3 = finde_art(vz, anz, 0x300), i2 = finde_art(vz, anz, 0x200);
    if (i3 < 0 || i2 < 0 || vz[i3].groesse != 0x100 || vz[i2].groesse < 0x60 || vz[i2].anzahl != 1) return a_fmt(a, TP("%s - unbekannt", "%s - unknown"), t);
    size_t schritt = 0x10 + vz[i3].groesse, a3 = (size_t)vz[i3].stelle, a2 = (size_t)vz[i2].stelle; uint32_t spiele = vz[i3].anzahl;
    bool ende = a3 + spiele * schritt == n, ok = ende && be32(d + a2) == 0x200; for (int i = 0; i < anz; i++) if (i != i3 && vz[i].stelle >= a3) ok = false;
    if (!ok) t = a_fmt(a, TP("%s; Reihenfolge anders (Spiele %s)", "%s; different order (games %s)"), t, ende ? TP("am Ende", "at the end") : TP("nicht am Ende", "not at the end"));
    char f[200];
    for (int q = 0; q < 2; q++) {
        uint32_t w = be32(d + a2 + (q ? 0x50 : 0x30)); if (w == spiele) continue;
        ok = false; eigenschaft_suchen(d, a3, schritt, spiele, true, w, NULL, f, sizeof f);
        t = a_fmt(a, TP("%s; %s Spiele-Zähler %s als die Liste%s%s", "%s; %s game counter %s than the list%s%s"), t, q ? TP("zweiter", "second") : TP("erster", "first"), w == 0 ? TP("leer, also niedriger", "empty, so lower") : vergl((long long)w - spiele),
                  f[0] ? TP(", er zählt genau die Spiele mit Feld ", ", it counts exactly the games with field ") : TP(", keine Markierung der Spiele erklärt ihn", ", no marker of the games explains it"), f);
    }
    uint64_t summe[4] = { 0 }, ges[4]; bool gleich = true, leer = true;
    for (uint32_t j = 0; j < spiele; j++) for (int s = 0; s < 4; s++) summe[s] += be32(d + a3 + j * schritt + 0xB0 + 4 * s);
    for (int s = 0; s < 4; s++) { ges[s] = be32(d + a2 + 0x40 + 4 * s); if (ges[s] != summe[s]) gleich = false; if (ges[s]) leer = false; }
    if (!gleich) {
        ok = false; eigenschaft_suchen(d, a3, schritt, spiele, false, 0, ges, f, sizeof f);
        long long u[4]; for (int s = 0; s < 4; s++) u[s] = (long long)ges[s] - (long long)summe[s];
        int m = leer ? 0 : spiele_mit(d, a3, schritt, spiele, u, u[0] + u[1] + u[2] + u[3] < 0 ? -1 : 1);
        t = a_fmt(a, TP("%s; Trophäen-Summe: Platin %s, Gold %s, Silber %s, Bronze %s%s%s%s", "%s; trophy total: platinum %s, gold %s, silver %s, bronze %s%s%s%s"), t, vergl(u[0]), vergl(u[1]), vergl(u[2]), vergl(u[3]), leer ? TP(", ganz leer", ", completely empty") : "",
                  f[0] ? TP(", sie zählt genau die Spiele mit Feld ", ", it counts exactly the games with field ") : m == 1 ? TP(", genau ein Spiel", ", exactly one game") : m == 2 ? TP(", genau zwei Spiele", ", exactly two games") : TP(", keine Markierung der Spiele erklärt sie", ", no marker of the games explains it"), f);
    }
    if (!sw) t = VERB(a, t, TP("; Zusammenfassung nicht lesbar", "; summary not readable"));
    else {
        bool wg = true, ws = true; for (int s = 0; s < 4; s++) { if ((uint64_t)sw[s] != ges[s]) wg = false; if ((uint64_t)sw[s] != summe[s]) ws = false; }
        if (!wg || !ws) { ok = false; t = VERB(a, t, wg ? TP("; Zusammenfassung wie die Trophäen-Summe", "; summary equals the trophy total") : ws ? TP("; Zusammenfassung wie die Spiele zusammen", "; summary equals the games together")
                                                                 : TP("; Zusammenfassung anders als beide", "; summary differs from both")); }
    }
    const char *r = ""; for (size_t o = 0x10; o + 4 <= 0x10u + vz[i2].groesse; o += 4) if (o != 0x30 && o != 0x50 && !(o >= 0x40 && o < 0x50) && be32(d + a2 + o)) r = a_fmt(a, "%s%s%zX", r, r[0] ? ", " : "", o);
    if (r[0]) t = a_fmt(a, TP("%s; im Zählerblock auch gefüllt: %s", "%s; also filled in the counter block: %s"), t, r);
    *gut = ok;
    return t;
}
/* NEU 2.1 (F-094; da_Chris86 1.1.2027 09:33: "wenn es Abweichungen gibt, dann soll PS5 Cleanup trotzdem löschen, speichern, wiederherstellen"): die Zähler der
 * PS5 passen auf manchen Konsolen nicht zu ihrer eigenen Liste (#3431, #3590, #3647, #3794, #3862). Gerechnet wird trotzdem: nur die Werte des einen Spiels
 * ab bzw. dazu, die Abweichung bleibt stehen, wie die PS5 sie geschrieben hat. So macht es die PS5 selbst: an der .44 (14.42) mit absichtlich verstellten
 * Zählern trug sie beim Spielstart ein Spiel wieder ein und ließ die Abweichung genau gleich (1.1.2027 09:29). Abgelehnt wird nur ein Aufbau, den wir nicht
 * kennen - dort schriebe Cleanup blind hinein. */
static int liste_pruefen(const unsigned char *d, size_t n, const char *npwr, liste_info *li, const char **grund)
{
    vz_eintrag vz[16]; int anz = 0;
    if (!verzeichnis(d, n, 0xB4D2A85Fu, vz, 16, &anz)) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    int i3 = finde_art(vz, anz, 0x300), i2 = finde_art(vz, anz, 0x200);
    if (i3 < 0 || i2 < 0 || vz[i3].groesse != 0x100 || vz[i2].groesse < 0x60 || vz[i2].anzahl != 1) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    size_t schritt = 0x10 + vz[i3].groesse, a3 = (size_t)vz[i3].stelle, a2 = (size_t)vz[i2].stelle;
    uint32_t spiele = vz[i3].anzahl;
    /* die Spiele stehen ganz hinten, alles andere davor - sonst müssten Stellen verschoben werden */
    if (a3 + spiele * schritt != n) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Spiele nicht am Ende)", "layout of the game list unknown (games not at the end)"); return -1; }
    for (int i = 0; i < anz; i++) if (i != i3 && vz[i].stelle >= a3) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Reihenfolge)", "layout of the game list unknown (order)"); return -1; }
    if (be32(d + a2) != 0x200) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    int treffer = -1;
    for (uint32_t j = 0; j < spiele; j++) {
        const unsigned char *e = d + a3 + j * schritt;
        if (be32(e) != 0x300 || be32(e + 4) != 0x100) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Eintrag)", "layout of the game list unknown (entry)"); return -1; }
        if (memcmp(e + 0x10, "NPWR", 4) != 0 || e[0x10 + 12] != 0) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Name)", "layout of the game list unknown (name)"); return -1; }   /* Prüfung 807 P3-4 */
        if (npwr && memcmp(e + 0x10, npwr, 12) == 0) { if (treffer >= 0) { *grund = TP("Spiel steht doppelt in der Liste", "game is listed twice"); return -1; } treffer = (int)j; }
    }
    li->z1 = be32(d + a2 + 0x30); li->z2 = be32(d + a2 + 0x50); for (int s = 0; s < 4; s++) li->ges[s] = be32(d + a2 + 0x40 + 4 * s);
    li->a3 = a3; li->a2 = a2; li->schritt = schritt; li->spiele = spiele; li->i3 = i3; li->treffer = treffer;
    return 0;
}
/* Prüfung 801 P3: unsinnig hohe Werte - dann stehen an den Stellen keine Zähler, und gerechnet wird nicht (zum Lesen und unveränderten Zurücklegen egal) */
static bool rechenbar(const unsigned char *d, const liste_info *li, const char **grund)
{
    bool ja = li->z1 <= 100000 && li->z2 <= 100000; for (int s = 0; s < 4; s++) if (li->ges[s] > 100000) ja = false;
    for (uint32_t j = 0; ja && j < li->spiele; j++) for (int s = 0; s < 4; s++) if (be32(d + li->a3 + j * li->schritt + 0xB0 + 4 * s) > 100000) ja = false;
    if (!ja) *grund = TP("Aufbau der Spiele-Liste unbekannt (unsinnig hohe Zähler)", "layout of the game list unknown (absurdly high counters)");
    return ja;
}
/* nie unter 0: ein Zähler, der das Spiel gar nicht mitzählt (z. B. ein leerer Gesamtzähler), bleibt bei 0 stehen */
static uint32_t weniger(uint32_t z, uint32_t ab) { return z > ab ? z - ab : 0; }

static void leer_zaehlen(unsigned char *d, size_t a2) { setze32(d + a2 + 0x30, 0); setze32(d + a2 + 0x50, 0); for (int s = 0; s < 4; s++) setze32(d + a2 + 0x40 + 4 * s, 0); }

/* abzug (darf NULL sein) = die erspielten Trophäen des Spiels je Stufe laut seinem Eintrag in der Liste - um so viel sinken der Gesamtzähler hier und
 * trpsummary.dat. Der Fortschritt des Spiels selbst wird dafür nicht gebraucht. */
int kern_trpuser_austragen(unsigned char *d, size_t n, const char *npwr, int abzug[4], size_t *neu_n, const char **grund)
{
    *neu_n = n; *grund = NULL; if (abzug) for (int s = 0; s < 4; s++) abzug[s] = 0;
    liste_info li;
    if (!npwr || strlen(npwr) != 12) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    if (liste_pruefen(d, n, npwr, &li, grund) < 0) return -1;
    if (li.treffer < 0) return 0;
    if (!rechenbar(d, &li, grund)) return -1;
    size_t von = li.a3 + (size_t)li.treffer * li.schritt;
    for (int s = 0; s < 4; s++) { uint32_t w = be32(d + von + 0xB0 + 4 * s); if (abzug) abzug[s] = (int)w; setze32(d + li.a2 + 0x40 + 4 * s, weniger(li.ges[s], w)); }
    memmove(d + von, d + von + li.schritt, n - von - li.schritt);
    setze32(d + 0x30 + (size_t)li.i3 * 0x20 + 12, li.spiele - 1);
    setze32(d + li.a2 + 0x30, weniger(li.z1, 1)); setze32(d + li.a2 + 0x50, weniger(li.z2, 1));
    if (li.spiele == 1) leer_zaehlen(d, li.a2);   /* NEU 2.1 (F-116): war es das letzte, ist die Liste genau so leer wie nach dem Anmelden eines Kontos */
    *neu_n = n - li.schritt;
    return 1;
}

/* NEU 1.9 (16.12.2026, Sichern & Wiederherstellen): das Gegenstück - den gesicherten Eintrag eines Spiels (0x110 Byte aus der
 * Spiele-Liste der Sicherung) hinten an die HEUTIGE Liste hängen, beide Zähler +1, Summen je Stufe um seine erspielten Trophäen
 * erhöhen (wie die PS5 es beim Anhängen eines neu gestarteten Spiels macht). Nie die alte Liste über die heutige kopieren - sonst
 * fehlen Spiele, die seit der Sicherung dazugekommen sind. platz = Größe des Puffers d (muss n + 0x110 fassen).
 * NEU 2.1 (F-100): steht das Spiel schon in der Liste (es wurde seitdem gestartet), ersetzt der gesicherte Eintrag den heutigen an seiner Stelle.
 * zuschlag (darf NULL sein) = um so viel ändern sich die Summen je Stufe (für trpsummary.dat; beim Ersetzen auch negativ).
 * 1 = eingetragen oder ersetzt, 0 = genau dieser Eintrag steht schon da (nichts geändert), -1 = Aufbau unbekannt (grund). */
int kern_trpuser_eintragen(unsigned char *d, size_t n, size_t platz, const unsigned char *eintrag, size_t eintrag_n,
                           int zuschlag[4], size_t *neu_n, const char **grund)
{
    *neu_n = n; *grund = NULL;
    if (!eintrag || eintrag_n != 0x110 || be32(eintrag) != 0x300 || be32(eintrag + 4) != 0x100
        || memcmp(eintrag + 0x10, "NPWR", 4) != 0 || eintrag[0x10 + 12] != 0) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    char npwr[13]; memcpy(npwr, eintrag + 0x10, 12); npwr[12] = 0;
    for (int i = 4; i < 12; i++) if (!((npwr[i] >= '0' && npwr[i] <= '9') || (i == 9 && npwr[i] == '_'))) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    liste_info li;
    if (liste_pruefen(d, n, npwr, &li, grund) < 0) return -1;
    unsigned char *alt = li.treffer >= 0 ? d + li.a3 + (size_t)li.treffer * li.schritt : NULL;
    if (li.schritt != eintrag_n || (!alt && platz < n + li.schritt)) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    if (alt && memcmp(alt, eintrag, eintrag_n) == 0) return 0;   /* Prüfung 801 P2: steht schon genau so drin - nichts zu rechnen */
    if (!rechenbar(d, &li, grund)) return -1;
    uint32_t neu[4]; int plus[4];
    for (int s = 0; s < 4; s++) {
        const uint32_t w = be32(eintrag + 0xB0 + 4 * s), war = alt ? be32(alt + 0xB0 + 4 * s) : 0;
        neu[s] = w > 100000 ? w : weniger(li.ges[s], war) + w; plus[s] = (int)w - (int)war;
        if (w > 100000 || neu[s] > 100000) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    }
    for (int s = 0; s < 4; s++) setze32(d + li.a2 + 0x40 + 4 * s, neu[s]);
    if (zuschlag) for (int s = 0; s < 4; s++) zuschlag[s] = plus[s];
    memcpy(alt ? alt : d + n, eintrag, eintrag_n);
    if (alt) return 1;
    setze32(d + 0x30 + (size_t)li.i3 * 0x20 + 12, li.spiele + 1);
    setze32(d + li.a2 + 0x30, li.z1 + 1); setze32(d + li.a2 + 0x50, li.z2 + 1);
    *neu_n = n + eintrag_n;
    return 1;
}

/* NEU 1.9 (Sichern & Wiederherstellen): den Eintrag eines Spiels aus einer (gesicherten) Spiele-Liste holen - 1 = gefunden
 * (0x110 Byte nach aus), 0 = nicht in der Liste, -1 = Aufbau unbekannt */
int kern_trpuser_eintrag(const unsigned char *d, size_t n, const char *npwr, unsigned char *aus, size_t aus_n, const char **grund)
{
    *grund = NULL;
    liste_info li;
    if (!npwr || strlen(npwr) != 12) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    if (liste_pruefen(d, n, npwr, &li, grund) < 0) return -1;
    if (li.treffer < 0) return 0;
    if (aus_n < li.schritt) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    memcpy(aus, d + li.a3 + (size_t)li.treffer * li.schritt, li.schritt);
    return 1;
}

/* NEU 1.9 (22.12.2026): wie viele PS4-Spiele stehen in der Liste? -1 = Aufbau unbekannt */
int kern_trpuser_anzahl(const unsigned char *d, size_t n)
{
    liste_info li; const char *g = NULL;
    if (!d || liste_pruefen(d, n, NULL, &li, &g) < 0) return -1;
    if (li.spiele == 0 && (li.z1 | li.z2 | li.ges[0] | li.ges[1] | li.ges[2] | li.ges[3])) return -1;   /* F-094: keine Spiele, aber Zähler gefüllt - nie als leer behandeln (ein leerer Gesamtzähler wird ersetzt) */
    return (int)li.spiele;
}

/* NEU 2.1 (F-113; da_Chris86 1.1.2027 13:35: "dann sollen diese Trophäen auch zurückkommen", egal in welcher Reihenfolge und Zusammenstellung): eine leere
 * Spiele-Liste, wie die PS5 sie führt - für ein Konto, dessen Sicherung keinen Gesamtzähler hat (alte Sicherungen, nur einzeln angehakte Spiele). Der feste
 * Teil (0x240 Byte) ist auf allen Proben gleich (.102 mit 13.60, .44 mit 14.42), nur der Block Art 2 gehört zum Konto; er steht genauso im Fortschritt jedes
 * seiner PS4-Spiele (TRPTITLE.DAT) und kommt von dort. Zähler 0, keine Spiele. Rückgabe TRPUSER_FEST oder -1 (grund) */
int kern_trpuser_neu(const unsigned char *titel, size_t tn, unsigned char *aus, size_t platz, const char **grund)
{
    static const uint32_t v[5][4] = { { 1, 0x30, 1, 0xD0 }, { 2, 0x60, 1, 0x110 }, { 0x200, 0x70, 1, 0x180 }, { 0x100, 0x30, 1, 0x200 }, { 0x300, 0x100, 0, 0x240 } };
    *grund = NULL;
    vz_eintrag vz[16]; int anz = 0, i2 = -1;
    if (titel && verzeichnis(titel, tn, 0x8D1F8D08u, vz, 16, &anz)) i2 = finde_art(vz, anz, 2);
    if (platz < TRPUSER_FEST || i2 < 0 || vz[i2].groesse != 0x60 || vz[i2].anzahl != 1 || be32(titel + vz[i2].stelle) != 2 || be32(titel + vz[i2].stelle + 4) != 0x60) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    memset(aus, 0, TRPUSER_FEST);
    setze32(aus, 0xB4D2A85Fu); setze32(aus + 4, 0x00010000u); setze32(aus + 8, 5);
    for (int i = 0; i < 5; i++) {
        unsigned char *e = aus + 0x30 + i * 0x20;
        setze32(e, v[i][0]); setze32(e + 4, v[i][1]); setze32(e + 8, 1); setze32(e + 12, v[i][2]); setze32(e + 20, v[i][3]);
        if (v[i][2]) { setze32(aus + v[i][3], v[i][0]); setze32(aus + v[i][3] + 4, v[i][1]); }
    }
    setze32(aus + 0xD0 + 0x10, 0x00010001u); setze32(aus + 0xD0 + 0x14, 0x00010000u);
    memcpy(aus + 0x110, titel + vz[i2].stelle, 0x70);
    return TRPUSER_FEST;
}
/* NEU 2.1 (F-116; da_Chris86 1.1.2027 16:05: "eine langfristige Lösung, dass wir dieses Problem jetzt endlich mal in den Griff bekommen und eliminieren"):
 * der Eintrag eines PS4-Spiels in Sonys Spiele-Liste, allein aus seinem Fortschritt: TRPTITLE.DAT und TRPTRANS.DAT aus seinem Abbild. Damit braucht Cleanup
 * weder einen gesicherten Gesamtzähler noch einen gesicherten Eintrag - die Trophäen selbst sind das Original.
 * F-122 (.44, 2.1.2027): auch die Uhrzeit bei 0xD8 steht beim Spiel, in TRPTRANS.DAT (Art 2, +0x18). Die PS5 vergleicht beide; sind sie verschieden, heißt
 * es in der Trophäen-Übersicht "Laden nicht möglich". Bis dahin stand hier "jetzt" - der Eintrag ist Byte für Byte der der PS5 (echte Paare von drei
 * Konsolenständen, 13.60 und 14.42: test_trophaeen.c "echte Paare").
 * stufen (darf NULL sein) = erspielte Trophäen je Stufe. 0 = gebaut, -1 = Aufbau unbekannt (grund) */
int kern_trpuser_eintrag_aus(const unsigned char *titel, size_t tn, const unsigned char *trans, size_t rn, unsigned char aus[TRPUSER_EINTRAG], int stufen[4], const char **grund)
{
    static const struct { uint32_t art, groesse; } V[4] = { { 2, 0x60 }, { 0x100, 0x40 }, { 0x300, 0x140 }, { 0x600, 0xA0 } };
    const unsigned char *q[4]; vz_eintrag vz[16]; int anz = 0, st[4];
    *grund = NULL;
    if (!titel || !verzeichnis(titel, tn, 0x8D1F8D08u, vz, 16, &anz)) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    for (int i = 0; i < 4; i++) {
        const int w = finde_art(vz, anz, V[i].art);
        if (w < 0 || vz[w].groesse != V[i].groesse || vz[w].anzahl != 1) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
        q[i] = titel + vz[w].stelle;
        if (be32(q[i]) != V[i].art || be32(q[i] + 4) != V[i].groesse) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    }
    if (kern_trptitle_erspielt(titel, tn, st, grund) < 0) { if (!*grund) *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    if (memcmp(q[2] + 0x10, "NPWR", 4) != 0 || q[2][0x10 + 12] != 0) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    const unsigned char *uhr = NULL;
    if (trans && verzeichnis(trans, rn, 0x2A2181D0u, vz, 16, &anz)) {
        const int w = finde_art(vz, anz, 2), s = finde_art(vz, anz, 0x100);
        if (w >= 0 && s >= 0 && vz[w].groesse == 0x60 && vz[w].anzahl == 1 && vz[s].groesse >= 0x10 && vz[s].anzahl == 1 && be32(trans + vz[w].stelle) == 2 && be32(trans + vz[s].stelle) == 0x100
            && !memcmp(trans + vz[s].stelle + 0x10, q[2] + 0x10, 12)) uhr = trans + vz[w].stelle + 0x18;
    }
    if (!uhr || !be64(uhr)) { *grund = TP("Aufbau von TRPTRANS.DAT unbekannt", "layout of TRPTRANS.DAT unknown"); return -1; }
    memset(aus, 0, TRPUSER_EINTRAG);
    setze32(aus, 0x300); setze32(aus + 4, 0x100);
    memcpy(aus + 0x10, q[2] + 0x10, 16);              /* Nummer der Trophäen-Liste */
    setze32(aus + 0x40, 1);
    memcpy(aus + 0x50, q[1] + 0x10, 20);              /* Prüfsumme der Trophäen-Liste */
    memcpy(aus + 0x70, q[2] + 0x54, 4);               /* ändert sich mit dem Fortschritt (Bedeutung nicht belegt) */
    memcpy(aus + 0x80, q[2] + 0x40, 8);               /* fünf Zeiten, im Fortschritt an diesen Stellen */
    memcpy(aus + 0x98, q[0] + 0x18, 8); memcpy(aus + 0xA0, q[3] + 0x10, 8);
    for (int s = 0; s < 4; s++) setze32(aus + 0xB0 + 4 * s, (uint32_t)st[s]);
    memcpy(aus + 0xC0, q[0] + 0x20, 16);
    memcpy(aus + 0xD8, uhr, 8);
    setze32(aus + 0xE0, 1u + (uint32_t)(st[0] + st[1] + st[2] + st[3]));
    if (stufen) memcpy(stufen, st, sizeof st);
    return 0;
}
/* F-122: die PS5 schreibt den Eintrag 7 bis 12 Tausendstelsekunden nach der Uhrzeit bei 0xA0 (elf echte Einträge, 13.60 und 14.42). Liegt mehr dazwischen, lohnt
 * das Nachsehen beim Spiel - so muss beim Nachschauen nicht jedes Spiel geöffnet werden */
bool kern_trpuser_zeit_fremd(const unsigned char eintrag[TRPUSER_EINTRAG])
{
    const uint64_t a = be64(eintrag + 0xA0), z = be64(eintrag + 0xD8);
    return z < a || z - a > 10000000u;
}
/* Name des i-ten Spiels der Liste (npwr: 13 Byte); false = so viele stehen nicht darin oder Aufbau unbekannt */
bool kern_trpuser_name(const unsigned char *d, size_t n, int i, char npwr[13])
{
    liste_info li; const char *g = NULL;
    if (!d || i < 0 || liste_pruefen(d, n, NULL, &li, &g) < 0 || (uint32_t)i >= li.spiele) return false;
    memcpy(npwr, d + li.a3 + (size_t)i * li.schritt + 0x10, 12); npwr[12] = 0;
    return true;
}
/* NEU 2.1 (F-116): DIE Stelle, an der Sonys Spiele-Liste geändert wird - beim Löschen, beim Zurückholen und beim Reparieren. Danach stehen die genannten
 * Spiele genau dann darin, wenn ihr Fortschritt da ist (s.da):
 *   nicht da              -> der Eintrag geht heraus (auch der letzte; die Liste ist dann leer wie nach dem Anmelden eines Kontos)
 *   da, steht nicht drin  -> der Eintrag kommt aus dem Fortschritt (s.eintrag, kern_trpuser_eintrag_aus)
 *   da, steht schon drin  -> bleibt, wie die PS5 ihn geschrieben hat; nur ein eben zurückgeholtes Spiel (s.neu) bekommt den Eintrag zu seinem Fortschritt
 * Ungenannte Spiele bleiben unberührt. ganz (Reparieren): s nennt alle Spiele mit Fortschritt - alles andere geht heraus, jeder Eintrag kommt aus dem
 * Fortschritt, und die Zähler werden aus den Einträgen neu gerechnet. Ohne ganz bleibt eine Abweichung in den Zählern der PS5 stehen (F-094).
 * s.drin = das Spiel steht danach mit dem richtigen Eintrag in der Liste. d wird verändert, platz >= n + sn * TRPUSER_EINTRAG. aend = um so viel ändert sich
 * die Summe je Stufe. Rückgabe: geänderte Einträge, -1 = Aufbau unbekannt (grund) - dann d nicht verwenden */
int kern_trpuser_abgleich(unsigned char *d, size_t n, size_t platz, ps4tr_spiel *s, int sn, bool ganz, int aend[4], size_t *neu_n, const char **grund)
{
    int anders = 0, ab[4]; size_t m = n; liste_info li;
    *neu_n = n; *grund = NULL; memset(aend, 0, 4 * sizeof aend[0]);
    for (int i = 0; i < sn; i++) s[i].drin = false;
    if (ganz) {   /* was keinen Fortschritt mehr hat, geht heraus */
        for (int i = 0; ; ) {
            char np[13]; if (!kern_trpuser_name(d, m, i, np)) break;
            bool da = false; for (int q = 0; q < sn && !da; q++) da = s[q].da && !strcmp(s[q].npwr, np);
            if (da) { i++; continue; }
            if (kern_trpuser_austragen(d, m, np, ab, &m, grund) <= 0) { if (!*grund) *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }   /* nie ohne Fortschritt weiterdrehen (Prüfung 807 P3-4) */
            anders++; for (int q = 0; q < 4; q++) aend[q] -= ab[q];
        }
    }
    for (int i = 0; i < sn; i++) {
        unsigned char x[TRPUSER_EINTRAG];
        if (!s[i].da) {
            const int r = kern_trpuser_austragen(d, m, s[i].npwr, ab, &m, grund);
            if (r < 0) return -1;
            if (r) { anders++; for (int q = 0; q < 4; q++) aend[q] -= ab[q]; }
            continue;
        }
        const int da = kern_trpuser_eintrag(d, m, s[i].npwr, x, sizeof x, grund);
        if (da < 0) return -1;
        if (da && !s[i].neu && !ganz) { s[i].drin = true; continue; }
        if (!s[i].eintrag) { s[i].drin = da && !s[i].neu; continue; }   /* Fortschritt nicht lesbar: ein vorhandener Eintrag bleibt, ein neuer entsteht nicht */
        if (da && !memcmp(x, s[i].eintrag, TRPUSER_EINTRAG)) { s[i].drin = true; continue; }
        size_t nn = m; const char *g = NULL;
        const int r = kern_trpuser_eintragen(d, m, platz, s[i].eintrag, TRPUSER_EINTRAG, ab, &nn, &g);
        if (r < 0) { *grund = g; return -1; }
        m = nn; s[i].drin = true; anders++; for (int q = 0; q < 4; q++) aend[q] += ab[q];
    }
    if (ganz) {   /* Zähler genau aus den Einträgen */
        if (liste_pruefen(d, m, NULL, &li, grund) < 0) return -1;
        uint32_t w[6] = { li.spiele, 0, 0, 0, 0, li.spiele }; const size_t wo[6] = { 0x30, 0x40, 0x44, 0x48, 0x4C, 0x50 };
        for (uint32_t j = 0; j < li.spiele; j++) for (int q = 0; q < 4; q++) w[1 + q] += be32(d + li.a3 + j * li.schritt + 0xB0 + 4 * q);
        bool z = false; for (int q = 0; q < 6; q++) if (be32(d + li.a2 + wo[q]) != w[q]) { setze32(d + li.a2 + wo[q], w[q]); z = true; }
        if (z && !anders) anders = 1;
    }
    *neu_n = m;
    return anders;
}
/* alles zusammen für einen Abgleich: aus Sonys Liste (d, NULL = es gibt keine oder sie ist leer), der Zusammenfassung (sw; sok 1 = gelesen, keine = es gibt
 * sie nicht) und den Spielen wird, was geschrieben werden muss. titel = TRPTITLE.DAT eines der Spiele (für eine neue Liste), darf NULL sein. Die Dateien fasst
 * nur app/plattform_ps5.c an - so lässt sich die ganze Rechnung am PC prüfen (test_trophaeen.c). aus->b gibt der Aufrufer frei; aus->r < 0 = nichts schreiben */
void kern_ps4tr_rechnen(const unsigned char *d, size_t n, const unsigned char *titel, size_t tn, ps4tr_spiel *sp, int bn, bool ganz, int sok, bool keine, const int sw[4], ps4tr_neu *aus)
{
    const size_t platz = (d && n > TRPUSER_FEST ? n : TRPUSER_FEST) + (size_t)bn * TRPUSER_EINTRAG; int aend[4] = { 0, 0, 0, 0 }; bool frisch = false, irgend = false;
    memset(aus, 0, sizeof *aus); aus->r = -1; aus->b = calloc(1, platz);
    for (int i = 0; i < bn; i++) { sp[i].drin = false; irgend = irgend || sp[i].da; }
    if (!aus->b) { aus->grund = TP("kein Arbeitsspeicher", "out of memory"); return; }
    if (d) { memcpy(aus->b, d, n); aus->r = kern_trpuser_abgleich(aus->b, n, platz, sp, bn, ganz, aend, &aus->n, &aus->grund); aus->unbekannt = aus->r < 0 && !ganz; }
    if (titel && (!d || (aus->r < 0 && ganz))) {   /* keine Liste, beim Reparieren auch eine unbrauchbare: ganz neu */
        memset(aus->b, 0, platz); frisch = true; aus->grund = NULL;
        const int l = kern_trpuser_neu(titel, tn, aus->b, platz, &aus->grund);
        aus->r = l < 0 ? -1 : kern_trpuser_abgleich(aus->b, (size_t)l, platz, sp, bn, ganz, aend, &aus->n, &aus->grund);
    } else if (!d && !irgend) { aus->r = 0; return; }   /* leer, und es kommt nichts hinein */
    else if (!d) { aus->grund = TP("von keinem der PS4-Spiele ist der Fortschritt lesbar", "none of the PS4 games has readable progress"); return; }
    if (aus->r < 0) { if (!aus->grund) aus->grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return; }
    /* die Zusammenfassung daneben: um das Geänderte mitführen - zählt sie anders als die Liste, bleibt dieser Unterschied stehen (F-094), nie unter 0; fehlt
     * sie oder wird repariert, aus der Liste. Ohne Spiele ist alles 0 */
    if (kern_trpuser_anzahl(aus->b, aus->n) != 0) {
        if (sok == 1 && !ganz && !frisch) { for (int s = 0; s < 4; s++) { aus->nw[s] = sw[s] + aend[s]; if (aus->nw[s] < 0) aus->nw[s] = 0; } }
        else if (!kern_trpuser_summe(aus->b, aus->n, aus->nw)) { aus->r = -1; aus->grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return; }
    }
    if (sok != 1 && !keine && (ganz || frisch || aend[0] || aend[1] || aend[2] || aend[3])) {   /* unbekannter Aufbau: auch beim Reparieren nie überschreiben (Prüfung 807 P3-5) */
        aus->r = -1; aus->grund = TP("Zusammenfassung der PS4-Trophäen (trpsummary.dat) nicht lesbar", "summary of the PS4 trophies (trpsummary.dat) not readable"); return; }
    aus->summe = keine || (sok == 1 && memcmp(sw, aus->nw, sizeof aus->nw) != 0);
    aus->schreiben = !d || aus->n != n || memcmp(aus->b, d, n) != 0;
}
/* die Summe der Trophäen je Stufe laut Liste - für eine Zusammenfassung, die es noch nicht gibt. false = Aufbau unbekannt */
bool kern_trpuser_summe(const unsigned char *d, size_t n, int werte[4])
{
    liste_info li; const char *g = NULL;
    if (!d || liste_pruefen(d, n, NULL, &li, &g) < 0 || !rechenbar(d, &li, &g)) return false;
    for (int s = 0; s < 4; s++) werte[s] = (int)li.ges[s];
    return true;
}

int kern_trptitle_erspielt(const unsigned char *d, size_t n, int stufen[4], const char **grund)
{
    *grund = NULL; for (int i = 0; i < 4; i++) stufen[i] = 0;
    vz_eintrag vz[16]; int anz = 0;
    if (!verzeichnis(d, n, 0x8D1F8D08u, vz, 16, &anz)) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    int i5 = finde_art(vz, anz, 0x500), i8 = finde_art(vz, anz, 0x800);
    if (i5 < 0 || i8 < 0 || vz[i5].groesse < 0x08 || vz[i8].groesse < 0x08) { *grund = TP("Aufbau des Fortschritts unbekannt", "layout of the progress unknown"); return -1; }
    int erspielt = 0;
    for (uint32_t j = 0; j < vz[i8].anzahl; j++) {
        const unsigned char *e = d + vz[i8].stelle + j * (0x10 + vz[i8].groesse);
        if (be32(e) != 0x800) { *grund = TP("Aufbau des Fortschritts unbekannt (Eintrag)", "layout of the progress unknown (entry)"); return -1; }
        uint32_t nr = be32(e + 0x10), zustand = be32(e + 0x14);
        if (zustand == 0) continue;
        if (zustand != 1) { static __thread char b[120]; snprintf(b, sizeof b, TP("Aufbau des Fortschritts unbekannt (Zustand %X)", "layout of the progress unknown (state %X)"), zustand); *grund = b; return -1; }
        int stufe = 0;
        for (uint32_t q = 0; q < vz[i5].anzahl && !stufe; q++) {
            const unsigned char *t = d + vz[i5].stelle + q * (0x10 + vz[i5].groesse);
            if (be32(t) == 0x500 && be32(t + 0x10) == nr) stufe = (int)be32(t + 0x14);
        }
        if (stufe < 1 || stufe > 4) { static __thread char b[120]; snprintf(b, sizeof b, TP("Aufbau des Fortschritts unbekannt (Stufe %d)", "layout of the progress unknown (grade %d)"), stufe); *grund = b; return -1; }
        stufen[stufe - 1]++; erspielt++;
    }
    return erspielt;
}

/* trpsummary.dat: {"format":1,"earnedTrophies":{"platinum":0,"gold":0,"silver":0,"bronze":0}} - die vier Zahlen lesen.
 * 1 = genau dieser Aufbau, -1 = anderer Aufbau (dann gilt: unklar) */
static const char *const trps_vorlage = "{\"format\":1,\"earnedTrophies\":{\"platinum\":#,\"gold\":#,\"silver\":#,\"bronze\":#}}";
int kern_trpsummary_werte(const unsigned char *d, size_t n, int werte[4])
{
    size_t i = 0; const char *v = trps_vorlage; int z = 0;
    while (*v) {
        if (*v == '#') {
            size_t st = i; int w = 0;
            while (i < n && d[i] >= '0' && d[i] <= '9') { w = w * 10 + (d[i] - '0'); i++; }
            if (i == st || i - st > 6 || (i - st > 1 && d[st] == '0') || z >= 4) return -1;
            werte[z++] = w; v++; continue;
        }
        if (i >= n || d[i] != (unsigned char)*v) return -1;
        i++; v++;
    }
    while (i < n && (d[i] == '\n' || d[i] == '\r' || d[i] == ' ' || d[i] == 0)) i++;
    if (i != n || z != 4) return -1;
    return 1;
}
/* 1 = genau dieser Aufbau, alle Zahlen 0; 0 = dieser Aufbau, aber erspielte Trophäen; -1 = anderer Aufbau */
int kern_trpsummary_leer(const unsigned char *d, size_t n)
{
    int w[4];
    if (kern_trpsummary_werte(d, n, w) != 1) return -1;
    return (w[0] | w[1] | w[2] | w[3]) == 0 ? 1 : 0;
}
/* neuer Inhalt im selben Aufbau; Länge oder -1 (Platz zu klein / negative Zahl) */
int kern_trpsummary_text(const int werte[4], char *aus, size_t max)
{
    for (int s = 0; s < 4; s++) if (werte[s] < 0) return -1;
    int l = snprintf(aus, max, "{\"format\":1,\"earnedTrophies\":{\"platinum\":%d,\"gold\":%d,\"silver\":%d,\"bronze\":%d}}", werte[0], werte[1], werte[2], werte[3]);
    return l < 0 || (size_t)l >= max ? -1 : l;
}
/* NEU 2.1 (Prüfungen 810 und 811): ist ein eingehängtes Abbild nach dem Aushängen zu? r = Antwort der PS5 (< 0 Fehler), noch = steht es noch in der Liste der
 * eingehängten Laufwerke (1 ja, 0 nein, -1 nicht lesbar). Trotz Fehler gilt es nur als zu, wenn es nach dem Einhängen unter genau diesem Namen in der Liste
 * stand (verzeichnet) und jetzt nicht mehr - sonst könnte ein anderer Name ein noch eingehängtes Abbild als geschlossen ausgeben. */
bool kern_ps4tr_zu(int r, bool verzeichnet, int noch) { return r >= 0 || (verzeichnet && noch == 0); }
