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
#include <string.h>
#include <stdio.h>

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

/* gemeinsame Prüfung der Spiele-Liste (TRPUSER.DAT) für Aus- und Eintragen: Verzeichnis, Spiele am Ende, Zähler, Summen je Stufe.
 * npwr (darf NULL sein): Stelle seines Eintrags in li->treffer (-1 = nicht in der Liste). 0 = in Ordnung, -1 = Aufbau unbekannt (grund). */
typedef struct { size_t a3, a2, schritt; uint32_t spiele; int i3, treffer; int summe[4]; } liste_info;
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
    if (be32(d + a2) != 0x200 || be32(d + a2 + 0x30) != spiele || be32(d + a2 + 0x50) != spiele) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Zähler passen nicht)", "layout of the game list unknown (counters do not match)"); return -1; }
    int treffer = -1;
    uint64_t summe[4] = { 0, 0, 0, 0 };
    for (uint32_t j = 0; j < spiele; j++) {
        const unsigned char *e = d + a3 + j * schritt;
        if (be32(e) != 0x300 || be32(e + 4) != 0x100) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Eintrag)", "layout of the game list unknown (entry)"); return -1; }
        for (int s = 0; s < 4; s++) summe[s] += be32(e + 0xB0 + 4 * s);
        if (npwr && memcmp(e + 0x10, npwr, 12) == 0 && e[0x10 + 12] == 0) { if (treffer >= 0) { *grund = TP("Spiel steht doppelt in der Liste", "game is listed twice"); return -1; } treffer = (int)j; }
    }
    /* NEU 16.12.2026: die Summe je Stufe muss die Summe der Spiele sein - sonst kennen wir den Aufbau nicht genau genug zum Rechnen */
    for (int s = 0; s < 4; s++) {
        uint32_t ges = be32(d + a2 + 0x40 + 4 * s);
        if (summe[s] != ges || ges > 100000) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Zähler passen nicht)", "layout of the game list unknown (counters do not match)"); return -1; }
        li->summe[s] = (int)ges;
    }
    li->a3 = a3; li->a2 = a2; li->schritt = schritt; li->spiele = spiele; li->i3 = i3; li->treffer = treffer;
    return 0;
}

/* abzug = erspielte Trophäen des Spiels je Stufe laut seinem Fortschritt (kern_trptitle_erspielt) - der Eintrag in der Liste muss
 * genau so viele führen, sonst wird nichts geändert; summe_alt (darf NULL sein) = Summe aller PS4-Spiele vor dem Austragen (zum
 * Abgleich mit trpsummary.dat). */
int kern_trpuser_austragen(unsigned char *d, size_t n, const char *npwr, const int abzug[4], int summe_alt[4], size_t *neu_n, const char **grund)
{
    *neu_n = n; *grund = NULL;
    liste_info li;
    if (!npwr || strlen(npwr) != 12) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    if (liste_pruefen(d, n, npwr, &li, grund) < 0) return -1;
    if (summe_alt) for (int s = 0; s < 4; s++) summe_alt[s] = li.summe[s];
    if (li.treffer < 0) return 0;
    if (li.spiele < 2) { *grund = TP("das letzte PS4-Spiel des Kontos – es geht nur zusammen mit dem Trophäen-Gesamtzähler", "the account's last PS4 game – it goes only together with the trophy totals"); return -1; }
    size_t von = li.a3 + (size_t)li.treffer * li.schritt;
    for (int s = 0; s < 4; s++)
        if (!abzug || abzug[s] < 0 || be32(d + von + 0xB0 + 4 * s) != (uint32_t)abzug[s]) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Zähler passen nicht)", "layout of the game list unknown (counters do not match)"); return -1; }
    for (int s = 0; s < 4; s++) setze32(d + li.a2 + 0x40 + 4 * s, (uint32_t)li.summe[s] - (uint32_t)abzug[s]);
    memmove(d + von, d + von + li.schritt, n - von - li.schritt);
    setze32(d + 0x30 + (size_t)li.i3 * 0x20 + 12, li.spiele - 1);
    setze32(d + li.a2 + 0x30, li.spiele - 1); setze32(d + li.a2 + 0x50, li.spiele - 1);
    *neu_n = n - li.schritt;
    return 1;
}

/* NEU 1.9 (16.12.2026, Sichern & Wiederherstellen): das Gegenstück - den gesicherten Eintrag eines Spiels (0x110 Byte aus der
 * Spiele-Liste der Sicherung) hinten an die HEUTIGE Liste hängen, beide Zähler +1, Summen je Stufe um seine erspielten Trophäen
 * erhöhen (wie die PS5 es beim Anhängen eines neu gestarteten Spiels macht). Nie die alte Liste über die heutige kopieren - sonst
 * fehlen Spiele, die seit der Sicherung dazugekommen sind. platz = Größe des Puffers d (muss n + 0x110 fassen).
 * zuschlag (darf NULL sein) = die erspielten Trophäen des Eintrags je Stufe (für trpsummary.dat), summe_alt wie beim Austragen.
 * 1 = eingetragen, 0 = Spiel steht schon in der Liste (nichts geändert), -1 = Aufbau unbekannt (grund). */
int kern_trpuser_eintragen(unsigned char *d, size_t n, size_t platz, const unsigned char *eintrag, size_t eintrag_n,
                           int zuschlag[4], int summe_alt[4], size_t *neu_n, const char **grund)
{
    *neu_n = n; *grund = NULL;
    if (!eintrag || eintrag_n != 0x110 || be32(eintrag) != 0x300 || be32(eintrag + 4) != 0x100
        || memcmp(eintrag + 0x10, "NPWR", 4) != 0 || eintrag[0x10 + 12] != 0) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    char npwr[13]; memcpy(npwr, eintrag + 0x10, 12); npwr[12] = 0;
    for (int i = 4; i < 12; i++) if (!((npwr[i] >= '0' && npwr[i] <= '9') || (i == 9 && npwr[i] == '_'))) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    liste_info li;
    if (liste_pruefen(d, n, npwr, &li, grund) < 0) return -1;
    if (summe_alt) for (int s = 0; s < 4; s++) summe_alt[s] = li.summe[s];
    if (li.treffer >= 0) return 0;
    if (li.schritt != eintrag_n || platz < n + li.schritt) { *grund = TP("Aufbau der Spiele-Liste unbekannt", "layout of the game list unknown"); return -1; }
    int plus[4];
    for (int s = 0; s < 4; s++) {
        plus[s] = (int)be32(eintrag + 0xB0 + 4 * s);
        if (plus[s] < 0 || plus[s] > 100000 || li.summe[s] + plus[s] > 100000) { *grund = TP("gesicherter Eintrag hat einen unbekannten Aufbau", "saved entry has an unknown layout"); return -1; }
    }
    memcpy(d + n, eintrag, eintrag_n);
    for (int s = 0; s < 4; s++) setze32(d + li.a2 + 0x40 + 4 * s, (uint32_t)(li.summe[s] + plus[s]));
    setze32(d + 0x30 + (size_t)li.i3 * 0x20 + 12, li.spiele + 1);
    setze32(d + li.a2 + 0x30, li.spiele + 1); setze32(d + li.a2 + 0x50, li.spiele + 1);
    if (zuschlag) for (int s = 0; s < 4; s++) zuschlag[s] = plus[s];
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

/* NEU 1.9 (da_Chris86 19.12.2026: Zurückholen muss ergänzen, nicht ersetzen): nach "Alles bereinigen" fehlt der Gesamtzähler. Er kommt
 * aus der Sicherung zurück - dort stehen aber ALLE damals gesicherten PS4-Spiele. Die Liste wird darum sofort auf die Spiele gekürzt,
 * deren Fortschritt wirklich auf der PS5 ist (behalten); die Summen je Stufe sinken um die erspielten Trophäen der gestrichenen
 * Einträge (aus dem Eintrag selbst - ihr Fortschritt ist ja nicht da). Mindestens ein Spiel bleibt (eine leere Liste kennen wir nicht).
 * Rückgabe: Zahl der gestrichenen Spiele (0 = nichts zu tun), -1 = Aufbau unbekannt bzw. nichts bliebe (grund, d unverändert).
 * summe_neu = Summen danach (für trpsummary.dat), summe_alt = vorher (Abgleich mit trpsummary.dat); beide dürfen NULL sein. */
/* NEU 1.9 (22.12.2026): wie viele PS4-Spiele stehen in der Liste? -1 = Aufbau unbekannt */
int kern_trpuser_anzahl(const unsigned char *d, size_t n)
{
    liste_info li; const char *g = NULL;
    if (!d || liste_pruefen(d, n, NULL, &li, &g) < 0) return -1;
    return (int)li.spiele;
}
int kern_trpuser_nur(unsigned char *d, size_t n, const char *const *behalten, int bn, int summe_neu[4], int summe_alt[4], size_t *neu_n, const char **grund, int *fehlen)
{
    *neu_n = n; *grund = NULL; if (fehlen) *fehlen = 0;
    liste_info li;
    if (liste_pruefen(d, n, NULL, &li, grund) < 0) return -1;
    if (summe_alt) for (int s = 0; s < 4; s++) summe_alt[s] = li.summe[s];
    if (summe_neu) for (int s = 0; s < 4; s++) summe_neu[s] = li.summe[s];
    int summe[4], weg = 0; uint32_t bleiben = 0;
    for (int s = 0; s < 4; s++) summe[s] = li.summe[s];
    for (uint32_t j = 0; j < li.spiele; j++) {   /* erst zählen - d bleibt unverändert, bis feststeht, dass es geht */
        const unsigned char *e = d + li.a3 + j * li.schritt;
        bool b = false;
        for (int k = 0; k < bn && !b; k++) b = behalten && behalten[k] && strlen(behalten[k]) == 12 && memcmp(e + 0x10, behalten[k], 12) == 0 && e[0x10 + 12] == 0;
        if (b) { bleiben++; continue; }
        weg++;
        for (int s = 0; s < 4; s++) summe[s] -= (int)be32(e + 0xB0 + 4 * s);
    }
    if (fehlen) {   /* P2-1: behaltene Namen, die gar nicht in der Liste stehen - ihr Fortschritt laege ohne Zaehler-Eintrag vor */
        int fehlt = 0;
        for (int k = 0; k < bn; k++) {
            bool gef = false;
            for (uint32_t j = 0; j < li.spiele && !gef; j++) {
                const unsigned char *e = d + li.a3 + j * li.schritt;
                gef = behalten && behalten[k] && strlen(behalten[k]) == 12 && memcmp(e + 0x10, behalten[k], 12) == 0 && e[0x10 + 12] == 0;
            }
            if (!gef) fehlt++;
        }
        *fehlen = fehlt;
    }
    if (weg == 0) return 0;
    if (bleiben == 0) { *grund = TP("kein zurückgeholtes PS4-Spiel in der Liste – sie bliebe leer", "no restored PS4 game in the list – it would be empty"); return -1; }
    for (int s = 0; s < 4; s++) if (summe[s] < 0) { *grund = TP("Aufbau der Spiele-Liste unbekannt (Zähler passen nicht)", "layout of the game list unknown (counters do not match)"); return -1; }
    size_t schreiben = li.a3;
    for (uint32_t j = 0; j < li.spiele; j++) {
        const unsigned char *e = d + li.a3 + j * li.schritt;
        bool b = false;
        for (int k = 0; k < bn && !b; k++) b = behalten && behalten[k] && strlen(behalten[k]) == 12 && memcmp(e + 0x10, behalten[k], 12) == 0 && e[0x10 + 12] == 0;
        if (!b) continue;
        if (d + schreiben != e) memmove(d + schreiben, e, li.schritt);
        schreiben += li.schritt;
    }
    for (int s = 0; s < 4; s++) setze32(d + li.a2 + 0x40 + 4 * s, (uint32_t)summe[s]);
    setze32(d + 0x30 + (size_t)li.i3 * 0x20 + 12, bleiben);
    setze32(d + li.a2 + 0x30, bleiben); setze32(d + li.a2 + 0x50, bleiben);
    if (summe_neu) for (int s = 0; s < 4; s++) summe_neu[s] = summe[s];
    *neu_n = schreiben;
    return weg;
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
        if (zustand != 1) { *grund = TP("Aufbau des Fortschritts unbekannt (Zustand)", "layout of the progress unknown (state)"); return -1; }
        int stufe = 0;
        for (uint32_t q = 0; q < vz[i5].anzahl && !stufe; q++) {
            const unsigned char *t = d + vz[i5].stelle + q * (0x10 + vz[i5].groesse);
            if (be32(t) == 0x500 && be32(t + 0x10) == nr) stufe = (int)be32(t + 0x14);
        }
        if (stufe < 1 || stufe > 4) { *grund = TP("Aufbau des Fortschritts unbekannt (Stufe)", "layout of the progress unknown (grade)"); return -1; }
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
