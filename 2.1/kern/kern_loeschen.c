/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_loeschen.c - Löschen, ShadowMount, Größen und der Löschablauf,
 * 1:1 aus Kern.cs und Ausfuehren.cs (1.0.5):
 *   Freigeben, LoescheBaum, Loeschen, LeerenOrdnerLoeschen, LeerenOrdnerEntfernen,
 *   KeineSpieleEingebunden, ShadowMountAnhalten, BaumGroesse, EintragGroesse,
 *   GroessenImHintergrund, ErmittleGroessen, GroesseText, GroesseSatz,
 *   FreigeraeumtText, FuehreLoeschung, SmSchlusstext.
 *
 * Was es nur bei FTP gibt (Zeitlimits, Verbindung erneuern), ist hier eine
 * Stelle ohne Wirkung - die Abfolge der Prüfungen bleibt dieselbe.
 */
#include "kern.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define A (k->a)
static bool sl_enthaelt(const sliste *l, const char *s) { for (int i = 0; i < l->n; i++) if (strcmp(l->e[i], s) == 0) return true; return false; }  /* NEU 1.0.6: wie in kern_suche.c */
/* NEU 1.0.7 (03.11.2026): freiwillige QR-Rückmeldung - aus einer Protokollzeile nur den Fehlercode (0x8XXXXXXX bzw. den errno-Namen
 * zur Systemmeldung) und den Schritt als Kürzel merken. Der Text selbst wird nie übernommen (er kann Namen und Pfade enthalten). */
static void rm_zeile_mit(kern *k, const char *t, const char *hinweis);
void kern_rm_zeile(kern *k, const char *t) { rm_zeile_mit(k, t, NULL); }
/* Systemmeldung -> errno-Kürzel (NEU 1.0.10 als eigene Funktion, auch für nicht lesbare Ordner) */
static const struct { const char *text, *name; } SYS_FEHLER[] = {
    { "ermission denied", "EACCES" }, { "peration not permitted", "EPERM" }, { "o such file or directory", "ENOENT" },
    { "busy", "EBUSY" }, { "ead-only file system", "EROFS" }, { "o space left on device", "ENOSPC" },
    { "nput/output error", "EIO" }, { "irectory not empty", "ENOTEMPTY" }, { "evels of symbolic links", "ELOOP" },
    { "ross-device link", "EXDEV" }, { "timed out", "ETIMEDOUT" }, { "Not a directory", "ENOTDIR" }, { "Is a directory", "EISDIR" },
    { "ile name too long", "ENAMETOOLONG" }, { "nvalid argument", "EINVAL" }, { "llocate memory", "ENOMEM" },
    { "lready in progress", "EALREADY" }, { "emporarily unavailable", "EAGAIN" },
};
const char *kern_fehler_kurz(const char *t)
{
    for (size_t i = 0; t && i < sizeof SYS_FEHLER / sizeof SYS_FEHLER[0]; i++) if (strstr(t, SYS_FEHLER[i].text)) return SYS_FEHLER[i].name;
    return NULL;
}
/* NEU 1.0.10 (da_Chris86 10.11.2026: "wie wir das Feedback so gestalten, dass wir endlich die Daten kriegen"; Meldung 10:27 kam nur mit
 * "ohne Code"): Antworten ohne Fehlercode bekommen ein festes Grund-Kürzel "g-..." - nur aus dieser Liste, nie Text aus der Antwort.
 * Reihenfolge wichtig (das Erste, was passt). */
static const struct { const char *text, *kz, *schritt; } GRUENDE[] = {
    /* NEU 1.3 (20.11.2026): die PS5-Schicht antwortet jetzt in der Sprache der Oberfläche (plattform_ps5.c SA) - je Grund auch der englische
     * Wortlaut, direkt hinter dem deutschen, damit dieselbe Reihenfolge gilt und die Kürzel in beiden Sprachen gleich bleiben */
    { "steht aber in app.db", "g-appdb", "sony" },              /* nicht im PS5-Menü, aber in app.db - nichts gelöscht (halb gelöschte Spiele) */
    { "but it is in app.db", "g-appdb", "sony" },
    { "app.db ließ sich nicht prüfen", "g-appdbx", "sony" },
    { "app.db could not be checked", "g-appdbx", "sony" },
    { "noch eingetragen", "g-bleibt", "sony" },                 /* Sony nahm an, die Kachel blieb */
    { "the tile is still listed", "g-bleibt", "sony" },   /* Codex-Prüfung 373 (2): ganzer Satzteil, nie ein Name in %s */
    { "ließ sich vorher nicht prüfen", "g-pruef", "sony" },
    { "could not be checked beforehand", "g-pruef", "sony" },
    { "antwortet nicht", "g-still", "sony" },
    { "does not respond", "g-still", "sony" },
    { "schon einmal nicht geantwortet", "g-still", "sony" },
    { "already failed to respond", "g-still", "sony" },
    { "Kennung ungültig", "g-id", "sony" },
    { "invalid ID", "g-id", "sony" },
    { "PS5 Cleanup läuft", "g-selbst", "sony" },
    { "PS5 Cleanup is running", "g-selbst", "sony" },
    { "Zusatzinhalt", "g-dlc", "appinfo" },
    { " add-on", "g-dlc", "appinfo" },          /* mit Leerzeichen davor: nie ein Pfad wie .../add-on/... */
    { "Einbindung", "g-mount", "sm" },
    { "the mount of the tile", "g-mount", "sm" },   /* nie ein Pfad wie /data/shadowmount/... */
};
static void rm_zeile_mit(kern *k, const char *t, const char *hinweis)
{
    if (!t || k->RM_CODE[0]) return;             /* je Eintrag zählt der erste Fehlercode */
    /* Codex-Prüfung 69: nur die Antwort der Zugriffsschicht bzw. Sonys ansehen - in Protokollzeilen stehen Namen und Pfade, die selbst
     * wie ein Code aussehen können (z. B. /user/data/0x81234567.pkg) */
    /* nur Antworttexte: sie beginnen mit dem Code ("550 ..."); Protokollzeilen mit Namen werden nie gelesen (Gegenprüfung 03.11.2026) */
    if (!((t[0] == '4' || t[0] == '5') && t[1] >= '0' && t[1] <= '9' && t[2] >= '0' && t[2] <= '9' && t[3] == ' ')) return;
    const char *ant = t + 4;
    /* Codex-Prüfung 177 (P3): der Zusatz "[Schritt: ...]" (zugriff_datei.c) nennt Namen - nie darin nach einem Code suchen */
    const char *sz = strstr(ant, " [Schritt: ");
    char ohne[1024];
    if (sz) { size_t l = (size_t)(sz - ant); if (l >= sizeof ohne) l = sizeof ohne - 1; memcpy(ohne, ant, l); ohne[l] = 0; ant = ohne; }
    char code[20] = "";
    for (const char *h = strstr(ant, "0x"); h && !code[0]; h = strstr(h + 2, "0x")) {
        int n = 0; while (n < 9 && ((h[2 + n] >= '0' && h[2 + n] <= '9') || (h[2 + n] >= 'a' && h[2 + n] <= 'f') || (h[2 + n] >= 'A' && h[2 + n] <= 'F'))) n++;
        if (n == 8 && h[2] == '8') {             /* Fehlercodes von Sony und vom System beginnen mit 0x8 */
            code[0] = '0'; code[1] = 'x';
            for (int i = 0; i < 8; i++) { char c = h[2 + i]; code[2 + i] = (c >= 'A' && c <= 'F') ? (char)(c - 'A' + 'a') : c; }
            code[10] = 0;
        }
    }
    if (!code[0]) { const char *s = kern_fehler_kurz(ant); if (s) snprintf(code, sizeof code, "%s", s); }
    const char *gs = NULL;                       /* NEU 1.0.10: Schritt aus der Grund-Liste */
    for (size_t i = 0; !code[0] && i < sizeof GRUENDE / sizeof GRUENDE[0]; i++) if (strstr(ant, GRUENDE[i].text)) { snprintf(code, sizeof code, "%s", GRUENDE[i].kz); gs = GRUENDE[i].schritt; }
    if (!code[0]) snprintf(code, sizeof code, "g-%c%c%c", t[0], t[1], t[2]);   /* NEU 1.0.10: wenigstens die Antwortnummer (550, 451 ...) */
    t = ant;   /* Codex-Prüfung 178: auch der Schritt nur aus der Antwort ohne den Zusatz "[Schritt: ...]" (Namen wie "add-on") */
    const char *s = strstr(t, "Zusatzinhalt") || strstr(t, "add-on") ? "appinfo"
                  : hinweis ? hinweis
                  : gs ? gs
                  : strstr(t, "Spielstand-Liste") || strstr(t, "saved data list") ? "ss"
                  : strstr(t, "Mediengalerie") || strstr(t, "Löschdienst") || strstr(t, "Media Gallery") || strstr(t, "delete service") ? "med"
                  : strstr(t, "Einbindung") || strstr(t, "ShadowMount") || strstr(t, "mount") ? "sm"
                  : strstr(t, "Sony") ? "sony"
                  : strstr(t, "Selbstentfernung") ? "selbst" : "datei";
    snprintf(k->RM_SCHRITT, sizeof k->RM_SCHRITT, "%s", s);
    snprintf(k->RM_CODE, sizeof k->RM_CODE, "%s", code);
}
/* NEU 1.0.10: Grund ohne Antworttext (Ablauf-Entscheidung) - nur, wenn für diesen Eintrag noch kein Code gemerkt ist */
static void rm_grund(kern *k, const char *schritt, const char *kz)
{
    if (k->RM_CODE[0]) return;
    snprintf(k->RM_SCHRITT, sizeof k->RM_SCHRITT, "%s", schritt);
    snprintf(k->RM_CODE, sizeof k->RM_CODE, "%s", kz);
}
/* NEU 1.0.10: gleiche Kürzel zusammenfassen (bis 1.0.9: die ersten 5 Fehler einzeln) */
static void rm_merken(kern *k, const char *e)
{
    if (k->RM_FEHLER_N < 0) k->RM_FEHLER_N = 0;
    for (int i = 0; i < k->RM_FEHLER_N; i++) if (!strcmp(k->RM_FEHLER[i], e)) { k->RM_ANZ[i]++; return; }
    if (k->RM_FEHLER_N >= RM_MAX) return;
    snprintf(k->RM_FEHLER[k->RM_FEHLER_N], sizeof k->RM_FEHLER[0], "%s", e);
    k->RM_ANZ[k->RM_FEHLER_N] = 1;
    k->RM_FEHLER_N++;
}
/* NEU 1.0.7 (Codex-Prüfung 69): Fehler außerhalb eines Eintrags (Selbstentfernung, alte Protokolle) - Schritt und Art fest */
void kern_rm_fehler_dazu(kern *k, const char *schritt, const char *art)
{
    char e[48]; snprintf(e, sizeof e, "%s.%s.i.%s", schritt, art, k->RM_CODE[0] ? k->RM_CODE : "-");
    rm_merken(k, e);
}
/* NEU 1.0.10: Kürzel mit Anzahl (Programme der Fehler, erfolgreiche Wege) */
void kern_rm_zaehle(rm_zaehler *z, const char *kz)
{
    if (!kz || !kz[0]) return;
    if (z->z < 0 || z->z > RM_MAX) z->z = 0;
    for (int i = 0; i < z->z; i++) if (!strcmp(z->k[i], kz)) { z->n[i]++; return; }
    if (z->z >= RM_MAX) return;
    snprintf(z->k[z->z], sizeof z->k[0], "%s", kz); z->n[z->z] = 1; z->z++;
}
int kern_rm_zaehler_text(const rm_zaehler *z, char *aus, size_t n)
{
    if (!aus || !n) return 0;
    aus[0] = 0;
    int r[RM_MAX], m = z->z < 0 ? 0 : z->z > RM_MAX ? RM_MAX : z->z;
    for (int i = 0; i < m; i++) r[i] = i;
    for (int i = 0; i < m; i++) for (int j = i + 1; j < m; j++) if (z->n[r[j]] > z->n[r[i]]) { int t = r[i]; r[i] = r[j]; r[j] = t; }
    size_t l = 0;
    for (int i = 0; i < m; i++) {
        int w = snprintf(aus + l, n - l, "%s%s*%d", l ? "~" : "", z->k[r[i]], z->n[r[i]]);
        if (w < 0 || (size_t)w >= n - l) { aus[l] = 0; break; }
        l += (size_t)w;
    }
    return m;
}
/* NEU 1.0.10 (da_Chris86 10.11.2026 18:15, Punkt 5): zu welchem Programm ein Eintrag gehört - nur feste Kürzel, nie Namen:
 * playden, pstore (ProsperoStore), sm (ShadowMount), ps5upload, pldmgr (Payload Manager), tabshifter, pkgmgr, patchmgr, etahen,
 * selbst (PS5 Cleanup), bekannt (andere App aus der Liste bekannter Apps), hb (Homebrew/App, nicht in der Liste), spiel, sonst */
/* NEU 1.5 (Codex-Prüfung 595): liegt der Eintrag im Payload-Ordner des Payload Managers? */
static bool pldm_payload(const eintrag *f)
{
    for (int j = 0; j < f->Pfade.n; j++) if (!strncmp(f->Pfade.e[j], "/user/data/pldmgr/payloads/", 27)) return true;
    return false;
}
const char *kern_rm_programm(kern *k, const eintrag *f)
{
    (void)k;
    if (!f) return "sonst";
    static const char *const KENNUNG[][2] = { { "FAKE77031", "playden" }, { "FAKE78", "playden" }, { "PPSA99000", "pstore" }, { "PLDM00001", "pldmgr" },
        { "PSUP00001", "ps5upload" }, { "TBSH00001", "tabshifter" }, { "FAKE10101", "sm" }, { "PKGM00001", "pkgmgr" }, { "ILNY26228", "patchmgr" },
        { "PSCL0000", "selbst" }, { NULL, NULL } };
    static const char *const ORDNER[][2] = { { "/playden", "playden" }, { "/prosperostore/", "pstore" }, { "/shadowmount", "sm" }, { "/ps5upload", "ps5upload" },
        { "/pldmgr", "pldmgr" }, { "/etahen", "etahen" }, { "/pkgmgr", "pkgmgr" }, { "/PS5Cleanup", "selbst" }, { NULL, NULL } };
    const eintrag *kz = f->ToolKachel ? f->ToolKachel : f;
    const char *id = kz->KachelId ? kz->KachelId : f->KachelId ? f->KachelId : "";
    for (int i = 0; KENNUNG[i][0]; i++) if (!strncmp(id, KENNUNG[i][0], strlen(KENNUNG[i][0]))) return KENNUNG[i][1];
    if (f->StoreTeil) return "pstore";
    if (f->Art == ART_SM_KACHEL || f->Art == ART_SM_DATEI || f->Art == ART_SM_TOT) return "sm";
    for (int j = 0; j < f->Pfade.n; j++) for (int i = 0; ORDNER[i][0]; i++) if (strstr(f->Pfade.e[j], ORDNER[i][0])) return ORDNER[i][1];
    for (int j = 0; j < f->Pfade.n; j++) {   /* Daten-Ordner einer bekannten App: /data/<Name> bzw. /user/data/<Name> */
        const char *p = f->Pfade.e[j], *q = !strncmp(p, "/user/data/", 11) ? p + 11 : !strncmp(p, "/data/", 6) ? p + 6 : NULL;
        if (!q) continue;
        char o[64]; size_t l = strcspn(q, "/"); if (l == 0 || l >= sizeof o) continue;
        memcpy(o, q, l); o[l] = 0;
        if (kern_bekannte_app(o, NULL, NULL)) return "bekannt";
    }
    switch (f->Art) {
    case ART_APP: case ART_APP_DATEN: case ART_TOOL_KACHEL: case ART_TOOL_DATEN: case ART_TOOL_DATEN_WICHTIG: return "hb";
    case ART_SPIEL: case ART_UPDATE: case ART_DLC: case ART_ABBILD: case ART_SPIEL_SICHERUNG: return "spiel";
    default: return "sonst";
    }
}
/* Art und Ort eines Eintrags als Kürzel (Rückmeldung) */
static const char *rm_art(const eintrag *f)
{
    const char *id = f->KachelId ? f->KachelId : f->Gruppe ? f->Gruppe : "";
    bool ps4 = !strncmp(id, "CUSA", 4) || (!id[0] && f->Text && strstr(f->Text, "(CUSA"));
    switch (f->Art) {
    case ART_SPIEL: case ART_UPDATE: case ART_DLC: case ART_ABBILD: case ART_SM_KACHEL: case ART_SM_DATEI: case ART_SM_TOT: case ART_SPIEL_SICHERUNG:
        return ps4 ? "ps4" : "ps5";
    case ART_APP: case ART_APP_DATEN: return "app";
    case ART_TOOL_KACHEL: case ART_TOOL_DATEN: case ART_TOOL_DATEN_WICHTIG: return "tool";
    case ART_SPIELSTAND: return "ss";
    case ART_TR_FORTSCHRITT: case ART_TR_ZAEHLER: case ART_TR_LISTE: case ART_TR_LISTE_REST: case ART_TR_DATEN: return "tr";
    case ART_AUFNAHMEN: case ART_AUFNAHME_UNFERTIG: case ART_GALERIE_REST: case ART_GALERIE_SONST: return "med";
    case ART_JAILBREAK: return "jb";
    /* NEU 1.0.10: bei Resten sagen, ob sie zu einem PS4-Spiel gehören (Meldung 10.11.2026: Reste halb gelöschter PS4-Spiele) */
    case ART_REST: case ART_FAKE_LIZENZ: case ART_UNBEKANNT: case ART_DATEI: case ART_PAKET_DATEI: case ART_ALTE_SICHERUNG: return ps4 ? "rest4" : "rest";
    default: return f->Kat == 2 ? "ss" : f->Kat == 3 ? "tr" : f->Kat == 4 ? "med" : f->Kat == 7 ? "jb" : f->Kat == 6 ? "app" : "sonst";
    }
}
/* NEU 1.0.7: einen Fehler für die QR-Rückmeldung festhalten - Art und Ort nur als Kürzel */
static void rm_fehler_z(kern *k, const eintrag *f, bool zaehlt)
{
    if (!strcmp(k->RM_CODE, "g-still")) k->UNV_STILL++;   /* NEU 2.1 (F-125): das Ende sagt dann, was zu tun ist (kern_rest_text) */
    if (zaehlt) k->FEHLER_ZAHL++;   /* NEU 1.0.8 (Codex-Prüfung 76): ohne Grenze, für die Anzeige; 2.1: bekannte Nicht-Fehler zählen nicht */
    const char *ort = f->Ort == ORT_M2 ? "m2" : f->Ort == ORT_ERW ? "ext" : f->Ort == ORT_USB_LAUFWERK ? "usb" : "i";
    char e[48]; snprintf(e, sizeof e, "%s.%s.%s.%s", k->RM_SCHRITT[0] ? k->RM_SCHRITT : "sonst", rm_art(f), ort, k->RM_CODE[0] ? k->RM_CODE : "-");
    rm_merken(k, e);
    if (k->RM_ERFASSEN) kern_rm_zaehle(&k->RM_PROG, kern_rm_programm(k, f));   /* NEU 1.0.10 */
}
static void rm_fehler(kern *k, const eintrag *f) { rm_fehler_z(k, f, true); }
/* NEU 1.0.10 (da_Chris86 10.11.2026 18:15, Punkt 7): auch was geklappt hat - Weg (sony, datei, med, ss, reste, weg) und Art */
static void rm_ok(kern *k, const eintrag *f, const char *weg)
{
    if (k->GELOESCHT && strcmp(weg, "weg") != 0) pl_add(A, k->GELOESCHT, (void *)f);   /* NEU 1.0.10 (Codex-Prüfung 172): wirklich gelöscht, nicht "war schon weg" */
    if (!k->RM_ERFASSEN) return;
    char e[32]; snprintf(e, sizeof e, "%s.%s", weg, rm_art(f));
    kern_rm_zaehle(&k->RM_OK, e);
}
/* NEU 1.0.10: mit festem Grund, wenn keine Antwort einen geliefert hat */
static void rm_fehler_g(kern *k, const eintrag *f, const char *schritt, const char *kz) { rm_grund(k, schritt, kz); rm_fehler(k, f); }
/* NEU 2.1: bekannter Nicht-Fehler (g-spoffen, g-appzu, g-smstopp, g-anders) - seine Kennung geht dem Code aus Sonys Antwort vor, und in der Liste steht er als
 * "unverändert". Bis 2.0 stand dort "Fehler" bzw. "nicht gelöscht", am Ende aber "Das ist kein Fehler" */
static void rm_kein_fehler(kern *k, const eintrag *f, const char *schritt, const char *kz) { k->RM_CODE[0] = 0; rm_grund(k, schritt, kz); rm_fehler_z(k, f, false); }
/* NEU 2.1 (E-0101-02): blieb der Eintrag, weil bei Sony etwas anders ist als bekannt (ANTW_ANDERS)? Dann zählt er als bewusst in Ruhe gelassen.
 * false = anderer Grund, der Aufrufer meldet wie bisher */
static bool anders_bleibt(kern *k, const eintrag *f, const char *schritt)
{
    if (!k->ANDERS) return false;
    k->UNV_ANDERS++; rm_kein_fehler(k, f, schritt, "g-anders");
    return true;
}
/* NEU 1.0.10: ein echter Fehlercode (Sony 0x8..., Systemmeldung) - "unverändert" zählt nur dann als Fehler (wie bis 1.0.9) */
static bool rm_echt(kern *k) { return k->RM_CODE[0] && strncmp(k->RM_CODE, "g-", 2) != 0; }
static void melde(kern *k, const char *t) { k->melde(k->melde_ctx, t); if (k->SELBST_DIAG && zugriff_diagnose) zugriff_diagnose(VERB(A, "Selbstentfernung: ", t ? t : "")); }   /* NEU 1.0.6: Diagnose */
static void warte(kern *k, int ms) { k->warte(k->warte_ctx, ms); }
static double jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static void sperren(kern *k) { pthread_mutex_lock((pthread_mutex_t *)k->groessen_sperre); }
static void entsperren(kern *k) { pthread_mutex_unlock((pthread_mutex_t *)k->groessen_sperre); }

void kern_verbinden(kern *k, zugriff *z)
{
    k->S = sitzung_neu(z, A);
    k->verbindung_nr++;
}

/* NEU 1.0.7 (Hänger 31.10.2026 auf der PS5 Pro, FW 12.00): Jede Ordnerliste beim Durchgehen eines Ordnerbaums (Zählen,
 * Schutzprüfung, Freigeben, Löschen) bekommt eigenen Speicher, der gleich danach wieder frei wird. Bis 1.0.6 Fix blieben alle
 * Listen bis zum Programmende liegen (51.676 Dateien: 281 MB) - beim zweiten Lauf ohne Neustart war der Speicher der Konsole
 * voll und sie fror ein. letzter_fehler wird bei Bedarf in den Speicher darüber kopiert (sonst zeigte er ins Leere). */
static void liste_zu(sitzung *s, arena *alt, arena *t, const char *vorher)
{
    if (s->letzter_fehler != vorher) s->letzter_fehler = a_kopie(alt, s->letzter_fehler ? s->letzter_fehler : "");
    s->a = alt; arena_frei(t);
}
#define LISTE_AUF(sz) sitzung *const li_s = (sz); arena *const li_alt = li_s->a; const char *const li_vorher = li_s->letzter_fehler; \
                      arena *const li_t = arena_neu(); li_s->a = li_t
#define LISTE_ZU() liste_zu(li_s, li_alt, li_t, li_vorher)

/* -------------------------------------------------------------
 * Löschen (Kern.cs)
 * ------------------------------------------------------------- */
static void freigeben(kern *k, const char *d);
static void freigeben_ebene(kern *k, const char *d)
{
    s_befehl(k->S, BEF_CHMOD_777, d);
    dliste *l = s_liste(k->S, d, false);
    if (!l) return;
    for (int i = 0; i < l->n; i++) if (l->e[i].ist_ordner) freigeben(k, VERB(k->S->a, d, "/", l->e[i].name));
}
static void freigeben(kern *k, const char *d)   /* 1.0.7: je Ordner eigener Speicher */
{
    LISTE_AUF(k->S);
    VERSUCHE { freigeben_ebene(k, d); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
}

static void loesche_baum(kern *k, const char *d);
static void loesche_baum_ebene(kern *k, const char *d)
{
    dliste *l = s_liste(k->S, d, false);
    if (l) {
        for (int i = 0; i < l->n; i++) {
            datei *e = &l->e[i];
            const char *p = VERB(k->S->a, d, "/", e->name);
            if (e->ist_ordner) loesche_baum(k, p);
            else if (e->ist_link) s_befehl(k->S, BEF_DELE, p);         /* nur die Verknüpfung, kein CHMOD (würde dem Ziel gelten) */
            else { s_befehl(k->S, BEF_CHMOD_777, p); s_befehl(k->S, BEF_DELE, p); }
        }
    }
    s_befehl(k->S, BEF_RMD, d);
}
static void loesche_baum(kern *k, const char *d)   /* 1.0.7: je Ordner eigener Speicher */
{
    LISTE_AUF(k->S);
    VERSUCHE { loesche_baum_ebene(k, d); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
}

static const char *stopp_text(void) { return T("  SICHERHEITSSTOPP: ", "  SAFETY STOP: "); }
/* NEU 1.4 (Rückmeldung #276, da_Chris86 27.11.2026): ein Sicherheitsstopp der Schutzprüfung (gesperrt, geschützter Inhalt, Verknüpfung,
 * PS5 Cleanup selbst ...) wird gezählt - steht beim Eintrag schon so ein Grund, ist der Hinweis "Läuft dieses Tool gerade?" falsch und entfällt.
 * (Lehnt die Löschung selbst ab - z. B. Einbindung im Ordner -, kann ein laufendes Tool der Grund sein: dort bleibt der Hinweis.) */
static int g_schutzstopps = 0;
/* NEU 1.5.1 (#843): die Löschung selbst scheiterte an verweigertem Zugriff (EACCES/EPERM) - dann ist "Läuft dieses Tool gerade?" nicht
 * der Grund (bei #843 lief nichts) und der Hinweis schickt den Nutzer in die falsche Richtung. Gezählt wie g_schutzstopps. */
static int g_rechte_stopps = 0;
static const char *schutz_stopp_text(void) { g_schutzstopps++; return stopp_text(); }
/* NEU 1.5 (Rückmeldung #751, da_Chris86 04.12.2026): welcher Pfad die Schutzprüfung aus welchem Grund nicht bestanden hat - auch wenn sie
 * still läuft (schutz_vorab vor Sonys Deinstallation). Bis 1.4 stand dann nur "die Schutzprüfung lässt Sonys Deinstallation hier nicht zu"
 * im Protokoll, ohne Pfad und Grund. Nur Text, an der Entscheidung ändert sich nichts. */
static const char *g_vorab_grund = NULL;
/* NEU 1.1, Selbstschutz: zusätzliche Sperre VOR der Schutzliste aus 1.0.5 */
static bool selbst_gesperrt(kern *k, const char *p, bool melden)
{
    if (!kern_selbstschutz_gesperrt(k, p)) return false;
    if (melden) melde(k, VERB(A, schutz_stopp_text(), p, (TP(" gehört zu PS5 Cleanup selbst – jetzt nichts gelöscht (PS5 Cleanup selbst kommt erst ganz am Ende dran).", " belongs to PS5 Cleanup itself – nothing deleted now (PS5 Cleanup itself only comes at the very end)."))));   /* NEU 1.0.8 (F1) */
    return true;
}

/* NEU 1.1 (Entscheidung da_Chris86 25.10.2026, A1/A2): Namen mit beschädigten Zeichen (ungültiges
 * UTF-8) oder mit Leerzeichen am Anfang konnte 1.0.5 über FTP nicht löschen. 1.1 bleibt dabei:
 * nie automatisch löschen, sondern Sicherheitsstopp mit Eintrag im Protokoll. */
static bool beschaedigt(kern *k, const char *p, bool melden)
{
    bool b = strcmp(h_net_text(A, p), p) != 0;
    for (const char *c = p; *c && !b; c++) if (c[0] == '/' && c[1] == ' ') b = true;
    if (b && melden) melde(k, VERB(A, schutz_stopp_text(), h_net_text(A, p), TP(" hat beschädigte Zeichen im Namen – nichts gelöscht.", " has damaged characters in its name – nothing deleted.")));
    return b;
}

/* NEU 1.1 (Anforderungen 27.10.2026, Codex-Prüfung 7): Liegt in einem Ordner irgendetwas Geschütztes
 * (Sony-System, Konten, Lizenzen, Sony-Apps, Astro, PS5 Cleanup/Launcher, laufende Aufnahme), wird der
 * Ordner gar nicht angefasst - auch kein CHMOD. Nicht lesbar = geschützt. Verknüpfungen werden nicht verfolgt. */
/* Was als Nachkomme eines erlaubten Ordners geschützt ist. (kern_nie_anfassen gilt nur für den gewählten Pfad
 * selbst - seine Ausnahmen sind genau gewählte Pfade, deren Inhalt dann mitgeht.) */
/* NEU 1.4 (Rückmeldung #276, da_Chris86 27.11.2026 08:30: "einfach nachschauen, wo Sony allgemein seine Ordner hinlegt, und alles, was davon
 * abweicht, wird gelöscht"): unter /data (/user/data, der Bereich für Homebrew) legt Sony keine NPXS-Ordner an - ein solcher Ordner dort ist die
 * Kopie eines Programms (z. B. /user/data/orion/system-apps/NPXS...). Er zählt nur dann als geschützt, wenn er gerade eingebunden ist (oder das
 * nicht feststellbar ist): ein Programm, das damit eine Sony-App ersetzt, ginge sonst mitten im Betrieb kaputt. Verknüpfungen werden wie
 * immer nicht verfolgt. Sonys eigene Bereiche (download, appmeta, System ...) bleiben unverändert gesperrt (doku/GRUNDREGEL_TABU.md). */
/* NEU 1.7 (da_Chris86 08.12.2026 11:51: "Diese Ordner verlassen doch unter normalen Ständen niemals die interne SSD"): auf M.2 und USB gilt
 * dasselbe - ein NPXS-Ordner dort ist immer eine Kopie (in 1.218 Rückmeldungen kein einziger Fall außer dem eigenen Testordner). Die Regel
 * vom 27.11. (NPXS auf M.2/USB nach G1 geschützt) ist damit aufgehoben; Sonys eigene Bereiche auf der M.2 (/mnt/extN/user/...) bleiben. */
static size_t npxs_kopie_bereich(const char *c)   /* Länge des Bereichs-Anfangs, 0 = kein Bereich, in dem NPXS eine Kopie ist */
{
    if (!strncmp(c, "/user/data/", 11)) return 10;
    if (strncmp(c, "/mnt/ext", 8) && strncmp(c, "/mnt/usb", 8)) return 0;
    size_t i = 8;
    while (c[i] >= '0' && c[i] <= '9') i++;
    if (i == 8 || c[i] != '/' || h_m(c, "^/mnt/ext\\d+/(user|system|sce_)")) return 0;
    return i;
}
static bool npxs_in_data_frei(kern *k, const char *c)
{
    (void)k;
    size_t lb = npxs_kopie_bereich(c);
    if (!lb || zugriff_quelle_eingebunden == NULL) return false;
    /* der Pfad bis einschließlich des ersten NPXS-Ordners - ist er (oder etwas darin) eingebunden? */
    for (const char *s = strstr(c + lb, "/NPXS"); s; s = strstr(s + 1, "/NPXS")) {
        bool z = true;
        for (int i = 5; i < 10; i++) if (s[i] < '0' || s[i] > '9') { z = false; break; }
        if (!z || (s[10] != '/' && s[10] != 0)) continue;
        const char *pre = a_fmt(A, "%.*s", (int)(s + 10 - c), c);
        const char *wo = NULL;
        volatile int r = -1;
        VERSUCHE { r = zugriff_quelle_eingebunden(A, pre, &wo); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
        return r == 0;
    }
    return false;
}
static bool nachkomme_geschuetzt(kern *k, const char *c)
{
    /* Sony-App-Ordner NPXS<5 Ziffern> irgendwo im Pfad (auch im gewählten Ordner selbst) - nicht in der Galerie,
     * dort heißen auch normale Aufnahmen von Sony-Apps so (Codex-Prüfung 9) */
    /* NEU 1.9 (.102 19.12.2026, da_Chris86 "wir riskieren das"): einzige Ausnahme - das eine Symbol, das nexHEN in Sonys Startbildschirm-App
     * legt (kern_nexhen_symbol, genau dieser Dateipfad; Sonys eigene Dateien dort bleiben gesperrt) */
    if (kern_nexhen_symbol(c)) return kern_laufende_aufnahme(c) || kern_selbstschutz_gesperrt(k, c);
    return (!h_m(c, "^/user/av_contents/") && h_m(c, "/NPXS\\d{5}(/|$)") && !npxs_in_data_frei(k, c)) || h_m(c, "^/user/home/[^/]+/savedata[^/]*/sce_") || h_m(c, "^/user/license/(act\\.dat|nobackup)")
        || kern_laufende_aufnahme(c) || kern_selbstschutz_gesperrt(k, c);
}
static bool baum_hat_geschuetztes(kern *k, const char *d, const char **fund, int tiefe);
/* NEU 1.4 (#211, #274/#280, #312, #320 - da_Chris86 28.11.2026: "was bringt es, wenn der Ordner gesperrt ist?"): der Bereich, in dem Sony
 * nichts ablegt, was geschützt bleiben muss - die Homebrew-Daten intern (/user/data). M.2 und USB gehören nicht dazu (Codex-Prüfung 565 (1)):
 * dort bleiben NPXS-Kopien nach G1 geschützt (Entscheidung 27.11.), ein nicht lesbarer Ordner könnte eine enthalten. Lässt sich dort ein Ordner nicht lesen (ein privater Ordner eines Programms, z. B. Playden, BrowserPS5 "web", PS5X360
 * "phone-camera"), kann darin nichts liegen, was diese Prüfung schützt: Sony-Ordner (NPXS gilt dort seit 27.11. nicht mehr), Spielstände,
 * Lizenzen liegen anderswo, Eingebundenes erkennt die Löschschicht über die Einhängeliste, Verknüpfungen werden nie verfolgt. Bis hier
 * sperrte ein solcher Ordner seine ganze App ("enthält Geschütztes - nichts gelöscht"). Jetzt entscheidet die Löschschicht: sie prüft
 * privaten Inhalt als sein Besitzer und löscht nur, wenn der ganze Ordner sicher geht - sonst bleibt er mit dem Grund im Protokoll. */
static bool nutzer_bereich(const char *d)
{
    /* NEU 1.7 (08.12.2026): M.2 und USB wie /user/data - der einzige Grund für die Ausnahme waren NPXS-Kopien (siehe npxs_kopie_bereich);
     * Sonys eigene Bereiche auf der M.2 (/mnt/extN/user/..., system, sce_) bleiben draußen */
    return h_m(d, "^/user/data/") || (h_m(d, "^/mnt/(ext|usb)\\d+/") && !h_m(d, "^/mnt/ext\\d+/(user|system|sce_)"));
}
/* NEU 1.5 (#744/#751): der letzte Fund von baum_hat_geschuetztes ist ein Ordner, der sich nicht lesen ließ (sonst: Geschütztes, Name mit
 * Steuerzeichen, zu tief) - nur dann kann pruefung_ort ihn von seinem Besitzer freigeben lassen und noch einmal prüfen */
static bool g_fund_unlesbar = false;
static bool g_fund_steuer = false;   /* NEU 1.9 (#2308): der Fund ist ein Ordner mit einem Namen mit Steuerzeichen, den die Prüfung nicht sieht */
static const char *g_fund_grund = NULL;   /* NEU 1.7 (#1189, F7): warum sich der Fund nicht lesen ließ (Antwort der Zugriffsschicht) */
static bool baum_geschuetzt_ebene(kern *k, const char *d, const char **fund, int tiefe)
{
    dliste *volatile l = NULL;
    volatile bool fehl = false;
    const int ausgelassen = k->S->ausgelassen, ausgelassen_datei = k->S->ausgelassen_datei;
    VERSUCHE { l = s_liste(k->S, d, true); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehl = true; g_fund_grund = a_kopie(A, ausn_text); } ENDE_VERSUCHE;
    if (fehl || l == NULL) {
        if (!fehl) g_fund_grund = T("Ordnerliste leer zurückgegeben", "folder listing came back empty");
        if (nutzer_bereich(d)) return false;   /* NEU 1.4 (#312): nicht lesbar - die Löschschicht entscheidet (siehe nutzer_bereich) */
        g_fund_unlesbar = true;   /* NEU 1.5 (#744/#751) */
        *fund = a_kopie(A, d); return true;   /* 1.0.7: Fund in den bleibenden Speicher */
    }
    /* NEU 1.1 (Codex-Prüfung 324): ein Name mit Steuerzeichen fehlt in der Liste (sitzung.c zerlege: "nie anfassen") - was er enthält,
     * ist nicht geprüft. Darum zählt der Ordner als geschützt, wie die Löschschicht ihn auch stehen ließe (zugriff_datei.c baum_pruefen) -
     * vor allem vor Sonys Aufträgen, die den ganzen Ordner entfernen. */
    /* NEU 1.9 (Rückmeldung #2308, Sandro Store: ImageCache/covers mit einem Bild, dessen Name ein Steuerzeichen enthält - der ganze Ordner
     * blieb mit "enthält Geschütztes" stehen; auf der .102 nachgestellt): in einem App-Ordner unter /user/data dürfen ausgelassene Namen
     * mitgehen, wenn es nur gewöhnliche Dateien sind - eine Datei enthält nichts, was diese Prüfung schützt, und unter /user/data legt Sony
     * nichts Geschütztes ab (nutzer_bereich). Ordner, Verknüpfungen und Spiel-Abbilder mit Steuerzeichen bleiben wie bisher (Codex-Prüfung
     * 202/203/324): darin könnte Ungeprüftes liegen. Die Löschschicht hält dieselbe Grenze (zugriff_datei.c baum_pruefen). */
    if (k->S->ausgelassen != ausgelassen) {
        bool nur_dateien = k->S->ausgelassen - ausgelassen == k->S->ausgelassen_datei - ausgelassen_datei;
        if (!nur_dateien || !h_m(d, "^/user/data/[^/]+(/|$)")) { g_fund_steuer = true; *fund = a_kopie(A, d); return true; }
    }
    for (int i = 0; i < l->n; i++) {
        const char *c = VERB(k->S->a, d, "/", l->e[i].name);
        /* Codex-Prüfung 37: ein Spiel-Abbild eines Jailbreak-Einstiegs IN einem gewählten Ordner - nur einzeln löschbar */
        if (nachkomme_geschuetzt(k, c) || kern_jb_abbild(c)) { *fund = a_kopie(A, c); return true; }
        if (l->e[i].ist_ordner && !l->e[i].ist_link && baum_hat_geschuetztes(k, c, fund, tiefe + 1)) return true;
    }
    return false;
}
static bool baum_hat_geschuetztes(kern *k, const char *d, const char **fund, int tiefe)   /* 1.0.7: je Ordner eigener Speicher */
{
    if (tiefe > 64) { *fund = a_kopie(A, d); return true; }
    volatile bool r = false;
    LISTE_AUF(k->S);
    VERSUCHE { r = baum_geschuetzt_ebene(k, d, fund, tiefe); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return r;
}

/* Codex-Prüfung 37: nicht gewählter Eintrag eines Jailbreak-Einstiegs (auch gesperrt), dessen Pfad oder Spieldatei in d liegt */
static const char *funde_jb(kern *k, const char *d)
{
    size_t ld = strlen(d);
    /* Codex-Prüfung 38: Spieldatei einer Kachel eines Einstiegs (auch gemeinsam genutzt, gesperrt oder ohne Kennung im Namen) */
    for (int x = 0; x < k->JB_QUELLEN.n; x++) {
        const char *q = k->JB_QUELLEN.e[x];
        if ((strcmp(q, d) == 0 || (strncmp(q, d, ld) == 0 && q[ld] == '/')) && s_existiert(k->S, q)) return T("Spieldatei eines Jailbreak-Einstiegs", "game file of a jailbreak entry");
    }
    for (int x = 0; x < k->Funde.n; x++) {
        eintrag *f = k->Funde.e[x];
        if (f->Wahl) continue;
        bool jb = f->Jailbreak;
        for (int j = 0; j < f->PfadeBasis.n && !jb; j++) if (kern_jb_weg(f->PfadeBasis.e[j])) jb = true;
        if (!jb) continue;
        for (int j = -1; j < f->PfadeBasis.n; j++) {
            const char *q = j < 0 ? f->Quelle : f->PfadeBasis.e[j];
            if (q && q[0] && (strcmp(q, d) == 0 || (strncmp(q, d, ld) == 0 && q[ld] == '/'))) return kern_jb_weg_eintrag(f);
        }
    }
    return NULL;
}
/* Codex-Prüfung 36: Name des Jailbreaks, wenn in d (oder d selbst) etwas von einem Jailbreak-Einstieg liegt - sonst NULL */
static const char *baum_jb(kern *k, const char *d, int tiefe);
static const char *baum_jb_ebene(kern *k, const char *d, int tiefe)
{
    const char *w;
    dliste *volatile l = NULL;
    VERSUCHE { l = s_liste(k->S, d, true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); l = NULL; } ENDE_VERSUCHE;
    if (l == NULL) return NULL;
    for (int i = 0; i < l->n; i++) {
        const char *c = VERB(k->S->a, d, "/", l->e[i].name);
        if ((w = kern_jb_weg(c)) != NULL) return w;        /* feste Texte - bleiben gültig */
        if (l->e[i].ist_ordner && !l->e[i].ist_link && (w = baum_jb(k, c, tiefe + 1)) != NULL) return w;
    }
    return NULL;
}
static const char *baum_jb(kern *k, const char *d, int tiefe)   /* 1.0.7: je Ordner eigener Speicher */
{
    if (tiefe == 0) { const char *f = funde_jb(k, d); if (f) return f; }
    const char *w = kern_jb_weg(d);
    if (w || tiefe > 64) return w;
    const char *volatile r = NULL;
    LISTE_AUF(k->S);
    VERSUCHE { r = baum_jb_ebene(k, d, tiefe); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return r;
}

/* NEU 1.1 (Schritt 4, Bestandsaufnahme 14.11.2026): die Schutzprüfungen vor dem Löschen stehen an EINER Stelle. loeschen() ruft sie mit
 * Meldung auf, schutz_vorab() (vor Sonys Deinstallation, die den ganzen App-Ordner löscht) ohne - bis 1.0.10 standen sie doppelt da und
 * mussten von Hand gleich gehalten werden. Teil 1 ohne Ordnerlisten, Teil 2 mit (in eigenem Speicher, siehe loeschen). */
static bool pruefung_vorab(kern *k, const char *p, bool melden)
{
    g_vorab_grund = NULL;   /* NEU 1.5 (#751): Grund, wenn eine Prüfung nicht besteht */
    if (selbst_gesperrt(k, p, melden)) { g_vorab_grund = VERB(A, p, T(" gehört zu PS5 Cleanup selbst", " belongs to PS5 Cleanup itself")); return false; }
    if (beschaedigt(k, p, melden)) { g_vorab_grund = VERB(A, h_net_text(A, p), T(" hat beschädigte Zeichen im Namen", " has damaged characters in its name")); return false; }
    if (!kern_erlaubt(k, p)) { if (melden) melde(k, VERB(A, schutz_stopp_text(), p, TP(" ist gesperrt – nichts gelöscht.", " is protected – nothing deleted."))); g_vorab_grund = VERB(A, p, T(" ist gesperrt", " is locked")); return false; }
    if (!kern_ohne_verknuepfung(k, p)) { if (melden) melde(k, VERB(A, schutz_stopp_text(), p, TP(" liegt hinter einer Verknüpfung – nichts gelöscht.", " is behind a symlink – nothing deleted."))); g_vorab_grund = VERB(A, p, T(" liegt hinter einer Verknüpfung", " is behind a symlink")); return false; }
    return true;
}
/* NEU 1.5 (Codex-Prüfungen 601 (3), 603 (2)): von pruefung_ort nur zum Prüfen freigegebene Ordner - danach immer die alten Rechte zurück
 * (rückwärts, innen zuerst). Gelöscht wird später über den Besitzer-Weg der Löschschicht (privat_weg_tu gibt dort selbst frei); bleibt der
 * Eintrag (Geschütztes darin, Sony lehnt ab, Abbruch), ist nichts verändert. Ließe sich ein Ordner nicht zurückstellen, steht das im
 * Protokoll. Auch nach einer Ausnahme: jeder Auftrag einzeln abgesichert. */
static sliste g_freigegeben;
static void rechte_zurueck(kern *k)
{
    for (int i = g_freigegeben.n - 1; i >= 0; i--) {
        const char *q = g_freigegeben.e[i];
        volatile antwort r = { 550, "", 0 };
        VERSUCHE { r = s_befehl(k->S, BEF_RECHTE_BESITZER_ZURUECK, q); } FANGE { r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        bool usb = txt_beginnt(q, USB_ERW "/") || txt_beginnt(q, "/mnt/usb");
        if (r.code != 200) melde(k, VERB(A, TP("  Rechte NICHT zurückgestellt: ", "  Rights NOT restored: "), usb ? TP("Ordner auf dem USB-Laufwerk (Name ausgeblendet)", "folder on the USB drive (name hidden)") : q, "   (", r.text ? r.text : "", ")"));
    }
    g_freigegeben = (sliste){0};
}
enum { PR_NEIN = 0, PR_JA = 1, PR_WEG = 2, PR_LINK = 3 };   /* PR_WEG: gibt es nicht (mehr), PR_LINK: ist selbst eine Verknüpfung - nur sie löschen */
static int pruefung_ort(kern *k, const char *p, bool melden)
{
    if (!s_existiert(k->S, p)) return PR_WEG;
    /* Ist der Eintrag selbst eine Verknüpfung: nur sie entfernen, nie ihr Ziel */
    dliste *el = s_liste(k->S, h_eltern(A, p), true);
    datei *selbst = NULL;
    if (el) { const char *b = h_blatt(A, p); for (int i = 0; i < el->n; i++) if (strcmp(el->e[i].name, b) == 0) { selbst = &el->e[i]; break; } }
    if (selbst != NULL && selbst->ist_link) return PR_LINK;
    if (selbst == NULL && txt_beginnt(p, "/user/av_contents/") && !s_existiert(k->S, p)) return PR_WEG;   /* F-147: zwischen den beiden Blicken verschwunden (Sonys Löschdienst) - ein Name, den die Liste nur auslässt, ist weiter da und bleibt ein Stopp */
    if (selbst == NULL) { if (melden) melde(k, VERB(A, schutz_stopp_text(), p, TP(" steht nicht in der Ordnerliste – nichts gelöscht.", " is not in the folder listing – nothing deleted."))); g_vorab_grund = VERB(A, p, T(" steht nicht in der Ordnerliste", " is not in the folder listing")); return PR_NEIN; }
    /* 27.10.2026 (Codex-Prüfung 24): auch für einzeln gewählte Dateien und unabhängig vom Selbstschutz (gleich wie Windows 1.0.6) */
    const char *fund = NULL;
    if (nachkomme_geschuetzt(k, p)) fund = p;
    bool gesch = fund != NULL;
    /* NEU 1.5 (Rückmeldungen #744/#751, PS5-Test 04.12.2026 mit Testordnern; da_Chris86 04.12.2026: „Beides jetzt in 1.5“): ein privater
     * Ordner eines Programms, den nicht einmal sein Besitzer öffnen darf (Rechte 000), ließ sich nicht prüfen und galt als geschützt - auf
     * M.2 und USB blieb das ganze Spiel stehen (#751: „die Schutzprüfung lässt Sonys Deinstallation hier nicht zu“). Jetzt gibt sein
     * Besitzer die eigenen Rechte daran frei (zugriff_datei.c d_rechte_besitzer, nur Ordner bekannter Programme, nie root, nie über eine
     * Verknüpfung), dann wird noch einmal geprüft - was darin geschützt ist (Sony-Kopien nach G1), bleibt es. Nur beim echten Löschen
     * (pruefung_ort läuft nur dort; im Testmodus nichts verändern), höchstens 16 solche Ordner je Eintrag. Wie #454: der Ordner liegt in
     * dem, was gelöscht wird. */
    g_freigegeben = (sliste){0};
    g_fund_steuer = false;   /* Prüfung 697 (P3): auch wenn die Schleife unten nicht läuft */
    volatile bool vg = gesch; const char *volatile vf = fund;
    const char *volatile vlese = NULL, *volatile vfrei = NULL;   /* NEU 1.7 (#1189, F7): Grund des Nicht-Lesens, Antwort der Freigabe */
    VERSUCHE {
        for (int runde = 0; !vg && selbst->ist_ordner; runde++) {
            g_fund_unlesbar = false; g_fund_grund = NULL; g_fund_steuer = false;
            const char *f2 = NULL;
            if (!baum_hat_geschuetztes(k, p, &f2, 0)) break;
            vg = true; vf = f2; vlese = g_fund_unlesbar ? g_fund_grund : NULL; vfrei = NULL;
            if (!g_fund_unlesbar || !f2) break;
            if (runde >= 16) { vfrei = T("mehr als 16 private Ordner in diesem Eintrag – nicht weiter freigegeben", "more than 16 private folders in this entry – not released further"); break; }
            if (k->simulation) { vfrei = T("Testmodus – Rechte werden nicht verändert", "test mode – rights are not changed"); break; }
            antwort r = s_befehl(k->S, BEF_RECHTE_BESITZER, f2);
            if (r.code != 200 || !r.text || !strstr(r.text, "freigegeben")) { vfrei = a_kopie(A, r.text && r.text[0] ? r.text : "-"); break; }
            sl_add(A, &g_freigegeben, a_kopie(A, f2));
            bool usb = txt_beginnt(f2, USB_ERW "/") || txt_beginnt(f2, "/mnt/usb");
            if (melden) melde(k, VERB(A, TP("  Rechte zum Prüfen freigegeben (privater Ordner eines Programms, als sein Besitzer): ", "  Rights released for checking (private folder of a program, as its owner): "),
                                      usb ? TP("Ordner auf dem USB-Laufwerk (Name ausgeblendet)", "folder on the USB drive (name hidden)") : f2));
            vg = false; vf = NULL;
        }
    } FANGE {
        rechte_zurueck(k);   /* Codex-Prüfung 603 (2): auch bei einem Abbruch (Speicherbremse, Abbrechen) die alten Rechte zurück */
        WEITERWERFEN();
    } ENDE_VERSUCHE;
    gesch = vg; fund = vf;
    rechte_zurueck(k);
    if (gesch) {
        if (melden) melde(k, VERB(A, schutz_stopp_text(), p, TP(" enthält Geschütztes (", " contains something protected ("), fund, TP(") – nichts gelöscht.", ") – nothing deleted.")));
        if (melden && g_fund_steuer) melde(k, TP("    Grund: darin ein Name mit unsichtbarem Steuerzeichen, den PS5 Cleanup hier nicht sicher prüfen kann",
                                                 "    Reason: it contains a name with an invisible control character that PS5 Cleanup cannot check safely here"));   /* NEU 1.9 (#2308) */
        /* NEU 1.7 (#1189, Arbeitsweise F7): WARUM - bis 1.6 brach die Prüfung hier stumm ab (Ablehnung der Freigabe stand nirgends) */
        const char *wl = vlese, *wf = vfrei;
        bool usb_f = fund && (txt_beginnt(fund, USB_ERW "/") || txt_beginnt(fund, "/mnt/usb"));
        if (usb_f) { if (wl && strchr(wl, '/')) wl = T("(Grund nennt Ordnernamen auf dem USB-Laufwerk – ausgeblendet)", "(reason names folders on the USB drive – hidden)");
                     if (wf && strchr(wf, '/')) wf = T("(Antwort nennt Ordnernamen auf dem USB-Laufwerk – ausgeblendet)", "(answer names folders on the USB drive – hidden)"); }
        if (melden && wl) melde(k, VERB(A, TP("    nicht lesbar: ", "    not readable: "), wl));
        if (melden && wf) melde(k, VERB(A, TP("    Freigabe als Besitzer: ", "    Release as owner: "), wf));
        /* NEU 1.5 (#751). Codex-Prüfung 599 P2: liegt der Fund tiefer auf einem USB-Laufwerk, bleibt sein Name weg - eigene Ordnernamen
         * dort gehen nicht mit dem Protokoll in die Rückmeldung (wie in der Fundliste) */
        bool usb = fund && strcmp(fund, p) != 0 && (txt_beginnt(fund, USB_ERW "/") || txt_beginnt(fund, "/mnt/usb"));
        g_vorab_grund = usb ? VERB(A, p, T(" enthält Geschütztes oder nicht Lesbares (Name auf dem USB-Laufwerk ausgeblendet)", " contains something protected or unreadable (name on the USB drive hidden)"))
                            : VERB(A, p, T(" enthält Geschütztes oder nicht Lesbares (", " contains something protected or unreadable ("), fund ? fund : p, ")");
        if (wl) g_vorab_grund = VERB(A, g_vorab_grund, T("; nicht lesbar: ", "; not readable: "), wl);   /* NEU 1.7 (#1189) */
        if (wf) g_vorab_grund = VERB(A, g_vorab_grund, T("; Freigabe als Besitzer: ", "; release as owner: "), wf);
        return PR_NEIN;
    }
    return PR_JA;
}
/* NEU 1.5 (Arbeitsplan Punkt 24c, #452/#454): zu einem Fehler eine kurze Zeile in Alltagssprache, damit das Protokoll und die Übersicht
 * auch ohne Fachwissen lesbar sind; dazu, wenn das Freigeben der Rechte (CHMOD) vorher schon abgelehnt wurde, dessen Antwort. Nur Text. */
static void fehler_klartext(kern *k, const char *t, antwort rc)
{
    const char *e = kern_fehler_kurz(t), *s = NULL;
    if (!e) s = NULL;
    else if (!strcmp(e, "EACCES") || !strcmp(e, "EPERM")) s = T("Zugriff verweigert – der Ordner gehört einem anderen Programm oder ist gesperrt. PS5 Cleanup lässt ihn deshalb stehen.",
                                                               "Access denied – the folder belongs to another program or is locked. PS5 Cleanup therefore leaves it alone.");
    else if (!strcmp(e, "EBUSY")) s = T("Wird gerade benutzt – erst das Programm oder Spiel schließen.", "In use right now – close the program or game first.");
    else if (!strcmp(e, "EROFS")) s = T("Nur lesbar eingebunden – lässt sich so nicht löschen.", "Mounted read-only – cannot be deleted like this.");
    else if (!strcmp(e, "EXDEV")) s = T("Gerade von einem anderen Programm eingebunden, meist ShadowMount oder Kraken Mount – bleibt stehen.", "Mounted by another program right now, usually ShadowMount or Kraken Mount – stays.");
    else if (!strcmp(e, "ENOTEMPTY")) s = T("Inzwischen nicht mehr leer.", "No longer empty by now.");
    else if (!strcmp(e, "EIO")) s = T("Lese- oder Schreibfehler des Speichers.", "Read or write error of the storage.");
    else if (!strcmp(e, "ELOOP")) s = T("Eine Verknüpfung liegt im Weg – aus Sicherheitsgründen nichts gelöscht.", "A link is in the way – nothing deleted for safety.");
    else if (!strcmp(e, "EAGAIN")) s = T("Inzwischen verändert oder kurz gesperrt – nochmal versuchen.", "Changed or briefly locked in the meantime – try again.");
    if (s) melde(k, VERB(A, TP("    Klartext: ", "    In plain words: "), s));
    if (rc.code >= 400 && rc.code != 502 && rc.text && rc.text[0]) melde(k, VERB(A, TP("    Rechte freigeben vorher: ", "    Releasing rights before: "), rc.text));
}
static bool loeschen_ausfuehren(kern *k, const char *p);
/* NEU 2.0 (#3005): das letzte loeschen() hat alles gelöscht bis auf einen Ordner, den die PS5 nicht lesen kann (sein Pfad, sonst NULL);
 * g_unlesbar_weg: wie viel dabei gelöscht wurde (0 = es war nur noch er übrig) */
static const char *g_unlesbar_rest = NULL; static int g_unlesbar_weg = 0;
static bool g_rest_datei = false;   /* NEU 2.1 (F-128): übrig ist eine Datei, deren Löschen die PS5 ablehnt (sonst ein unlesbarer Ordner) */
static bool loeschen(kern *k, const char *p)
{
    g_unlesbar_rest = NULL; g_unlesbar_weg = 0; g_rest_datei = false;
    if (!pruefung_vorab(k, p, true)) return false;
    /* Codex-Prüfung 98/100 (P2): ab hier jede Ordnerliste (Existenzprüfungen, Liste des Ordners darüber) in eigenem Speicher, der gleich
     * danach wieder frei wird - bisher blieben sie je Datei im Speicher des Kerns liegen; beim Löschen tausender Dateien aus EINEM Ordner
     * wuchs er quadratisch, bis die Speicherbremse den Lauf anhielt. Erst NACH kern_ohne_verknuepfung: dessen LINK_CACHE muss im
     * bleibenden Speicher liegen. Meldungen gehen weiter über VERB(A, ...) in den bleibenden Speicher. */
    volatile bool r = false;
    LISTE_AUF(k->S);
    VERSUCHE { r = loeschen_ausfuehren(k, p); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return r;
}
static bool loeschen_ausfuehren(kern *k, const char *p)
{
    int z = pruefung_ort(k, p, true);
    if (z == PR_WEG) { k->WAR_SCHON_WEG++; return true; }
    if (z == PR_LINK) {
        s_befehl(k->S, BEF_DELE, p);
        return !s_existiert(k->S, p);
    }
    if (z != PR_JA) return false;
    antwort rc = s_befehl(k->S, BEF_CHMOD_777, p);   /* 1.5 (Punkt 24a): Ergebnis gemerkt - steht bei einem Fehler im Protokoll */
    antwort rd = s_befehl(k->S, BEF_DELE, p);              /* falls Datei */
    if (!s_existiert(k->S, p)) return true;
    freigeben(k, p);                                      /* Ordner */
    antwort ra = s_befehl(k->S, BEF_RMDA, p);
    if (s_existiert(k->S, p)) {
        /* NEU 1.1 (Codex-Prüfung 26.10.2026): Hat die abgesicherte Löschung abgelehnt (Einbindung, Verknüpfung
         * im Weg, Lesefehler ...), wird NICHT über den Ausweichweg Datei für Datei weitergelöscht. Der
         * Ausweichweg bleibt nur, wenn RMDA gar nicht vorhanden ist (502), wie in 1.0.5. */
        /* 30.10.2026: Windows erkennt zusätzlich "500 Unknown command" (zftpd). Hier nicht nötig - die PS5-App löscht direkt, nicht
         * über FTP (RMDA kommt aus zugriff_datei.c, nie 500). Bewusst unverändert, damit die freigegebene ELF genau diesem Quelltext entspricht. */
        if (ra.code != 502) {   /* seit 27.10.2026 auch ohne Selbstschutz, gleich wie Windows 1.0.6 (Codex-Prüfung 24) */
            /* NEU 18.11.2026 (Rückmeldung #22, FW 13.60): ist das Ziel eine Datei, sagt RMDA nur "kein Ordner" - der eigentliche Grund steht in
             * der Antwort des Datei-Löschens (DELE), die bisher verworfen wurde. Dann diese melden. Bei Ordnern bleibt alles wie bisher. */
            if (ra.text && strstr(ra.text, PS5C_ZIEL_KEIN_ORDNER) && rd.code >= 400 && rd.text && rd.text[0]) ra = rd;
            if (k->RM_ERFASSEN && ra.code >= 400) rm_zeile_mit(k, ra.text, "datei");   /* NEU 1.0.7: QR-Rückmeldung */
            /* NEU 1.0.10 (PS5-Löschtest 12.11.2026, Playden-Spielstände): die Antwort des Löschens mit ins Protokoll - sonst bleibt der Grund unbekannt */
            /* NEU 1.6 (#969, FW 5.50): der Inhalt ist gelöscht, nur das Entfernen des dann LEEREN Ordners lehnte die PS5 ab - kein
             * "Rest bleibt stehen" (es steht kein Inhalt mehr), sondern genau das sagen. Es bleibt ein Fehler (der Ordner ist noch da). */
            {   /* NEU 2.1 (F-128, #4089): eine Datei (oder mehrere), deren Löschen die PS5 ablehnt - alles andere ist weg */
                const char *dr = ra.text ? strstr(ra.text, PS5C_DATEI_REST " (gelöscht ") : NULL, *dd = dr ? strstr(dr, "): ") : NULL, *fe = dr ? strstr(dr, ", Fehler ") : NULL;
                int weg = 0, rest = 0;
                if (dd && fe && fe < dd && sscanf(dr + strlen(PS5C_DATEI_REST), " (gelöscht %d, übrig %d", &weg, &rest) == 2) {
                    char *w = a_kopie(A, dd + 3); size_t wl = strlen(w); if (wl && w[wl - 1] == ']') w[wl - 1] = 0;
                    const char *grund = a_kopie_n(A, fe + strlen(", Fehler "), (size_t)(dd - fe) - strlen(", Fehler "));
                    g_unlesbar_weg = weg; g_rest_datei = true;
                    g_unlesbar_rest = txt_beginnt(p, USB_ERW "/") || txt_beginnt(p, "/mnt/usb") ? TP("eine Datei auf dem USB-Laufwerk (Name ausgeblendet)", "a file on the USB drive (name hidden)") : w;
                    if (rest > 1) g_unlesbar_rest = a_fmt(A, TP("%s und %d weitere", "%s and %d more"), g_unlesbar_rest, rest - 1);
                    melde(k, VERB(A, weg > 0 ? TP("    gelöscht bis auf: ", "    deleted except for: ") : TP("    bleibt: ", "    stays: "), g_unlesbar_rest,
                                  TP(" – die PS5 lehnt das Löschen ab (", " – the PS5 refuses to delete it ("), grund, ")"));
                    fehler_klartext(k, ra.text, rc);
                    return false;
                }
            }
            {   /* NEU 2.0 (#3005): kein Sicherheitsstopp - der Aufrufer meldet TEILWEISE bzw. unverändert mit dem Ordner */
                const char *ur = ra.text ? strstr(ra.text, PS5C_UNLESBAR_REST " (gelöscht ") : NULL, *ud = ur ? strstr(ur, "): ") : NULL;
                if (ud) {
                    char *w = a_kopie(A, ud + 3); size_t wl = strlen(w); if (wl && w[wl - 1] == ']') w[wl - 1] = 0;
                    g_unlesbar_weg = atoi(ur + strlen(PS5C_UNLESBAR_REST " (gelöscht "));
                    g_unlesbar_rest = txt_beginnt(p, USB_ERW "/") || txt_beginnt(p, "/mnt/usb") ? TP("ein Unterordner auf dem USB-Laufwerk (Name ausgeblendet)", "a subfolder on the USB drive (name hidden)") : w;
                    /* Prüfung 756: der Grund steht immer da, auch wenn der Eintrag aus einem anderen Grund teilweise bleibt */
                    melde(k, VERB(A, g_unlesbar_weg > 0 ? TP("    gelöscht bis auf: ", "    deleted except for: ") : TP("    bleibt: ", "    stays: "), g_unlesbar_rest,
                                  TP(" – die PS5 kann diesen Ordner selbst nicht lesen, sein Inhalt ist unbekannt", " – the PS5 itself cannot read this folder, its content is unknown")));
                    return false;
                }
                if (ra.text && strstr(ra.text, PS5C_UNLESBAR_SELBST)) {
                    melde(k, VERB(A, TP("  nicht gelöscht: ", "  not deleted: "), p, TP(" – die PS5 kann diesen Ordner nicht lesen; was darin liegt, ist unbekannt. Darin wurde nichts gelöscht.", " – the PS5 cannot read this folder; its content is unknown. Nothing in it was deleted.")));
                    return false;
                }
            }
            volatile bool leer_geblieben = false;
            if (ra.text && strstr(ra.text, "geleertes Ziel selbst entfernen")) {
                VERSUCHE { dliste *l = s_liste(k->S, p, false); leer_geblieben = l && l->n == 0; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
            }
            if (leer_geblieben)
                melde(k, VERB(A, TP("  Inhalt gelöscht – nur der leere Ordner ", "  Content deleted – only the empty folder "), p,
                              TP(" ließ sich nicht entfernen (", " could not be removed ("), ra.text,
                              TP("). Er belegt keinen Platz; nach einem Neustart der PS5 nochmal versuchen.", "). It takes no space; try again after restarting the PS5.")));
            else
            melde(k, VERB(A, stopp_text(), p, TP(" ließ sich nicht sicher als Ganzes löschen – der Rest bleibt stehen (", " could not be deleted safely as a whole – the rest is kept ("),
                          ra.text && ra.text[0] ? ra.text : "?", ")."));
            if (!leer_geblieben) fehler_klartext(k, ra.text, rc);   /* NEU 1.5 (Punkt 24a/c) */
            { const char *fk = kern_fehler_kurz(ra.text); if (fk && (!strcmp(fk, "EACCES") || !strcmp(fk, "EPERM"))) g_rechte_stopps++; }   /* NEU 1.5.1 (#843) */
            return false;
        }
        loesche_baum(k, p);
    }
    return !s_existiert(k->S, p);
}

/* Leeren Ordner entfernen, der als eigener Eintrag gewählt wurde: nur RMD -
 * RMD löscht nie Inhalt mit. Ist inzwischen etwas drin, schlägt es fehl. */
/* NEU 1.0.7: /system_ex für diese Sitzung beschreibbar machen (PS5: nur einmal pro Einschalten; zurückgestellt wird am Ende).
 * k->SYSEX: 1 = geht, -1 = geht nicht (Grund in k->SYSEX_GRUND). Ausgelagert am 03.11.2026 (auch für Einhängeordner gelöschter Spiele). */
static bool sysex_bereit(kern *k)
{
    if (k->SYSEX == 0) {
        const char *t = NULL;
        /* ohne Haken (Windows über FTP, PC-Tests): einfach versuchen - ist /system_ex schreibgeschützt, scheitert rmdir mit Meldung */
        int r = zugriff_system_ex_oeffnen ? zugriff_system_ex_oeffnen(A, &t) : 1;
        k->SYSEX = r == 1 ? 1 : -1;
        k->SYSEX_GRUND = r == 1 ? NULL : (r == -2 ? T("/system_ex lässt sich in dieser Sitzung nicht mehr beschreibbar machen – nach einem Neustart der PS5 nochmal versuchen",
                                                       "/system_ex cannot be made writable again in this session – try again after restarting the PS5")
                                                  : (t && t[0] ? t : (zugriff_system_ex_oeffnen ? T("/system_ex ließ sich nicht beschreibbar machen", "/system_ex could not be made writable")
                                                                                                : T("auf diesem Gerät nicht möglich", "not possible on this device"))));
        if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "/system_ex öffnen -> %d %s", r, t ? t : ""));
    }
    return k->SYSEX > 0;
}
/* NEU 1.0.7 (PS5-Test 03.11.2026, ProsperoStore/Playden): ShadowMount-Spiel samt Spieldatei gelöscht - sein Einhängeordner
 * /system_ex/app/<Kennung> war beim Nachschauen noch belegt und stand darum nicht bei "leere Einhängeordner". Jetzt ist er leer:
 * mitnehmen, nur wenn erlaubt (kern_schutz.c sm_leerer_ordner), nur ganz leer, nur mit rmdir. Geht das nicht, bleibt er still
 * (unsichtbar, ohne Kachel) - beim nächsten Nachschauen steht er bei "leere Einhängeordner". */
static bool leeren_ordner_loeschen(kern *k, const char *p);
/* kachel_weg: die Kachel wurde in diesem Lauf nachweislich ausgetragen (über Sony bzw. stand gar nicht im Menü). NEU 03.11.2026 (da_Chris86
 * 17:50, PS5-Test: nach der vollständigen Bereinigung blieben 9 leere Einhängeordner von Spielen, bei denen nur die Kachel ging): dann geht
 * auch der leere Einhängeordner - ShadowMount legt ihn beim nächsten Einbinden der Spieldatei selbst wieder an. Nur leer, nur rmdir. */
/* da_Chris86 14.11.2026 16:36: kein stiller Abbruch mehr - bleibt der leere Ordner liegen, steht das mit Grund im Protokoll und
 * der Aufrufer zaehlt TEILWEISE (Rueckgabe true). Bis dahin (03.11.2026): "bleibt er still", das verdeckte die Ursache.
 * F-144 (da_Chris86 02.01.2027 19:02, #4365: alles weg, nur der leere Ordner nicht - "1 Eintrag nur teilweise entfernt", Bewertung schlecht): ein LEERER Ordner, den die
 * PS5 bis zum Neustart nicht hergibt, ist kein Fehler mehr. Er steht weiter mit Grund im Protokoll, zählt aber nicht (Rückgabe false). */
static bool sm_einhaengeordner_weg(kern *k, const eintrag *f, const sliste *geloescht, bool kachel_weg)
{
    /* NEU 1.0.10 (PS5-Test 14.11.2026 14:20, Kraken Mount): ist die Kachel nachweislich weg, geht ihr leerer Ordner auch ohne bekannte
     * Spielquelle mit (nur leer, nur rmdir, nur wenn erlaubt) - sonst meldete das Ende "nichts übrig", obwohl der Ordner noch da war */
    if (k->simulation || !f->KachelId) return false;
    if (!kachel_weg && (!f->Quelle || !f->Quelle[0] || !sl_enthaelt(geloescht, f->Quelle))) return false;
    const char *p = VERB(A, "/system_ex/app/", f->KachelId);
    volatile bool leer = false, unlesbar = false;   /* Codex-Pruefung 280 (1): auch ein Lesefehler bleibt nicht still */
    VERSUCHE { bool da = kern_erlaubt(k, p) && s_existiert(k->S, p); dliste *in = da ? s_liste(k->S, p, false) : NULL; leer = in && in->n == 0; unlesbar = da && !in; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); leer = false; unlesbar = true; } ENDE_VERSUCHE;
    if (unlesbar) {
        melde(k, VERB(A, TP("  bleibt      – Einhängeordner ", "  stays      – mount folder "), p, TP(" (ließ sich nicht lesen)", " (could not be read)")));
        return true;
    }
    /* NEU 1.1 (da_Chris86 15.11.2026 09:01, Launcher5): ist die Kachel weg und liegt ihr Startordner (eboot.bin, param.json mit derselben
     * Kennung, keine Einbindung) in /system_ex/app, geht er mit - mit denselben Schutzprüfungen wie jedes Löschen */
    if (!leer && kachel_weg) {
        volatile int start = 0;
        VERSUCHE { start = kern_app_startordner(k, p, f->KachelId); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); start = -1; } ENDE_VERSUCHE;
        if (start == 0 || start == 2) return false;   /* kein Startordner / eingehängtes Spiel: gehört nicht der Kachel */
        if (start < 0) {   /* Codex-Prüfung 326 (2): bleibt er, steht das da */
            melde(k, VERB(A, TP("  bleibt      – Startordner ", "  stays      – start folder "), p, TP(" (ließ sich nicht sicher prüfen)", " (could not be checked safely)")));
            return true;
        }
        if (!sysex_bereit(k)) {
            melde(k, VERB(A, TP("  bleibt      – Startordner ", "  stays      – start folder "), p, " (", k->SYSEX_GRUND ? k->SYSEX_GRUND : "?", ")"));
            return true;
        }
        volatile bool weg = false;
        VERSUCHE { weg = loeschen(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); weg = false; } ENDE_VERSUCHE;
        if (weg) { melde(k, VERB(A, TP("  gelöscht      – Startordner ", "  deleted      – start folder "), p)); return false; }
        melde(k, VERB(A, TP("  bleibt      – Startordner ", "  stays      – start folder "), p, TP(" (ließ sich nicht löschen)", " (could not be deleted)")));
        return true;
    }
    if (!leer) return false;
    if (!sysex_bereit(k)) {
        melde(k, VERB(A, TP("  bleibt      – leerer Einhängeordner ", "  stays      – empty mount folder "), p, " (", k->SYSEX_GRUND ? k->SYSEX_GRUND : "?", ")"));
        return false;   /* F-144 */
    }
    volatile bool weg = false;
    VERSUCHE { weg = leeren_ordner_loeschen(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); weg = false; } ENDE_VERSUCHE;
    if (weg) melde(k, VERB(A, TP("  gelöscht      – leerer Einhängeordner ", "  deleted      – empty mount folder "), p));
    else {
        if (zugriff_diagnose) zugriff_diagnose(VERB(A, "Einhängeordner bleibt: ", p));
        melde(k, VERB(A, TP("  bleibt      – leerer Einhängeordner ", "  stays      – empty mount folder "), p, TP(" (ließ sich nicht löschen)", " (could not be deleted)")));
        /* Prüfung 827 Nr. 2: still bleibt nur ein Ordner, der nachweislich noch leer ist */
        volatile bool noch_leer = false;
        VERSUCHE { dliste *in = s_liste(k->S, p, true); noch_leer = in && in->n == 0; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
        return !noch_leer;
    }
    return false;
}
static bool leeren_ordner_loeschen(kern *k, const char *p)
{
    if (!pruefung_vorab(k, p, true)) return false;   /* NEU 1.1 (Schritt 4): dieselben Prüfungen wie loeschen() */
    if (!s_existiert(k->S, p)) { k->WAR_SCHON_WEG++; return true; }
    dliste *l = s_liste(k->S, p, true);
    if (l == NULL && !s_existiert(k->S, p)) { k->WAR_SCHON_WEG++; return true; }   /* F-147: eben noch da, jetzt von Sony weggeräumt (an der .44 31-mal "ließ sich nicht lesen – bleibt stehen") */
    if (l == NULL || l->n != 0) { melde(k, VERB(A, "  ", p, l == NULL ? TP(" ließ sich nicht lesen – bleibt stehen.", " could not be read – kept.") : TP(" ist nicht mehr leer – bleibt stehen.", " is no longer empty – kept."))); return false; }
    antwort ra = s_befehl(k->S, BEF_RMD, p);
    if (!s_existiert(k->S, p)) return true;
    /* NEU 1.5 (Arbeitsplan Punkt 25, #482): bleibt der Ordner, steht er mit der Antwort im Protokoll - bis 1.4 blieb das still */
    const char *t = ra.text && strlen(ra.text) > 4 ? ra.text + 4 : ra.text ? ra.text : "";
    melde(k, VERB(A, "  ", p, TP(" ließ sich nicht entfernen (", " could not be removed ("), t[0] ? t : a_fmt(A, "%d", ra.code), TP(") – bleibt stehen.", ") – kept.")));
    return false;
}

/* NEU 2.0 (B5/B10): eine einzelne Aufnahme nimmt keinen Ordner mit (im selben Unterordner liegen oft weitere Aufnahmen). Ist danach ihr
 * Unterordner bzw. der Ordner des Spiels leer, gehen sie mit - nur leer, nur rmdir (leeren_ordner_loeschen), nur unterhalb von
 * /user/av_contents/<photo|video|sdr/..|thumbnails/..>/<App>/<Kennung>. Bis 1.9 nahm der Eintrag des Spiels seine Ordner selbst mit. */
/* Abgleich 1.9 (L3, feste Bauvorgabe "kein stummer Abbruch"): gelöscht steht im Protokoll und zählt beim Freigeräumten mit (erg); ein Fehler beim
 * Lesen steht mit Pfad und Grund im Protokoll (Pfade unter av_contents - nie ein Kontoname). Ein Ordner mit weiteren Aufnahmen bleibt wie gewollt. */
static void aufn_leere_ordner(kern *k, const eintrag *f, ergebnis *erg)
{
    for (int i = 0; i < f->Pfade.n; i++) {
        char *d = a_kopie(A, f->Pfade.e[i]);
        for (int stufe = 0; stufe < 2; stufe++) {
            char *s = strrchr(d, '/'); if (!s || s == d) break; *s = 0;
            if (!h_m(d, "^/user/av_contents/(photo|video|sdr/photo|sdr/video|thumbnails/photo|thumbnails/video|thumbnails/sdr/photo|thumbnails/sdr/video)/[^/]+/[^/]+(/[^/]+)?$")) break;   /* .43 26.12.: auch Vorschaubilder der SDR-Fassung */
            volatile bool weiter = false, schon_weg = false;   /* schon_weg (F-147): Sony hat den Ordner selbst weggeräumt - der darüber kann jetzt leer sein */
            const char *volatile grund = NULL;
            VERSUCHE {
                if (!s_existiert(k->S, d)) schon_weg = true;
                else {
                    dliste *l = s_liste(k->S, d, true);
                    if (!l && !s_existiert(k->S, d)) schon_weg = true;
                    else if (!l) grund = TP("ließ sich nicht lesen", "could not be read");
                    else if (l->n == 0) weiter = leeren_ordner_loeschen(k, d);   /* meldet selbst, wenn er bleibt */
                }
            } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); grund = a_fmt(A, "%s%s", TP("Fehler beim Zugriff: ", "access error: "), ausn_text); weiter = false; schon_weg = false; } ENDE_VERSUCHE;
            if (schon_weg) continue;
            if (grund) melde(k, VERB(A, TP("  bleibt        – Ordner ", "  kept         – folder "), d, " (", grund, ")"));
            else if (weiter) { melde(k, VERB(A, TP("  gelöscht   leerer Ordner ", "  deleted   empty folder "), d)); erg->Frei.Ordner++; }   /* derselbe Wortlaut wie die anderen leeren Ordner */
            if (!weiter) break;
        }
    }
}

/* NEU 1.0.9 (da_Chris86 08.11.2026, Bild aus 1.0.8): den Aufnahme-Zwischenordner /user/av_contents/content_tmp/<Kennung> legt die PS5 beim
 * Start einer App selbst an. Solange die App da ist, bietet die Suche ihn nicht an (kern_suche.c) - ist ihre Kachel in diesem Lauf
 * gelöscht worden, geht er hier mit, nur wenn er leer ist. Nie der von PS5 Cleanup (Selbstentfernung 2b), nie der eines Systemprogramms. */
/* Codex-Prüfung 127: bleibt er (inzwischen nicht leer, abgelehnt), steht das im Protokoll; der Ordner zählt beim Freigeräumten mit;
 * true = die Verbindung ist weg (wie im Löschlauf mit NOOP geprüft) - der Aufrufer setzt dann "verloren". */
/* NEU 1.0.10 (PS5-Test 13.11.2026 22:18, Reste /user/temp/share/FAKE77031 und PPSA99000): derselbe Ablauf für beide Ordner, die die PS5 je
 * App selbst anlegt - vor: Ordner darüber mit / am Ende, was_de/was_en: wie er im Protokoll heißt */
static bool zwischenordner_weg_in(kern *k, const eintrag *f, ergebnis *erg, const char *vor, const char *was_de, const char *was_en)
{
    if (!f->KachelId || !h_m(f->KachelId, "^[A-Z]{4}\\d{5}$") || h_m(f->KachelId, "^(PSCL0000[12]|NPXS\\d{5})$")) return false;
    const char *p = VERB(A, vor, f->KachelId);
    if (h_hat(&f->Pfade, p)) return false;
    /* 0 nicht da (nichts zu tun), 1 entfernt, 2 bleibt (Grund), 3 Fehler beim Zugriff - Codex-Prüfung 128: ist er da und bleibt, steht
     * das immer im Protokoll (geschützt, nicht leer, nicht lesbar, abgelehnt) */
    volatile int was = 0;
    const char *volatile grund = "";
    VERSUCHE {
        if (s_existiert(k->S, p)) {
            if (!pruefung_vorab(k, p, false)) { was = 2; grund = T("geschützt", "protected"); }   /* NEU 1.1 (Schritt 4): dieselben Prüfungen wie loeschen() */
            else {
                dliste *in = s_liste(k->S, p, false);
                if (!in) was = 3;
                else if (in->n > 0) { was = 2; grund = T("nicht leer", "not empty"); }
                else {   /* nur RMD: nie mit Inhalt */
                    s_befehl(k->S, BEF_RMD, p);
                    if (s_existiert(k->S, p)) { was = 2; grund = T("ließ sich nicht entfernen", "could not be removed"); } else was = 1;
                }
            }
        }
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); was = 3; } ENDE_VERSUCHE;
    if (was == 3) grund = T("nicht lesbar", "not readable");
    if (was == 1) {
        melde(k, VERB(A, k->simulation ? TP("  würde gelöscht – leerer ", "  would be deleted – empty ") : TP("  gelöscht      – leerer ", "  deleted      – empty "),
                      TP(was_de, was_en), " ", p));
        erg->Frei.Ordner++;
    }
    else if (was >= 2) melde(k, VERB(A, TP("  bleibt        – ", "  kept         – "), TP(was_de, was_en), " ", p, " (", grund, ")"));
    if (was != 3) return false;
    volatile bool da = false;
    VERSUCHE { da = s_befehl(k->S, BEF_NOOP, NULL).code == 200; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = false; } ENDE_VERSUCHE;
    return !da;
}
/* NEU 2.0 (Test .24 25.12.2026 "Alles bereinigen", da_Chris86: "die dürften doch gar nicht mehr in Reste dastehen"): Sonys Deinstallation
 * lässt leere PlayGo-Ordner (/user/playgo/{app,patch,addcont}/<Content-ID>, darin höchstens leere Unterordner wie "00") liegen - beim
 * nächsten Nachschauen stünden sie als Reste da. Ist die Kachel in diesem Lauf gelöscht worden, gehen sie hier mit: nur ganz leere (RMD,
 * nie Inhalt), nie die eines Systemprogramms oder von PS5 Cleanup. Was bleibt (nicht leer), steht im Protokoll. */
static void playgo_leer_weg(kern *k, const eintrag *f, ergebnis *erg)
{
    if (!f->KachelId || !h_m(f->KachelId, "^[A-Z]{4}[0-9]{5}$") || h_m(f->KachelId, "^(PSCL0000[12]|NPXS[0-9]{5})$")) return;
    const char *arten[3] = { "app", "patch", "addcont" };
    const char *muster = VERB(A, "^[A-Z]{2}[0-9]{4}-", f->KachelId, "_[0-9]{2}-[A-Z0-9]{16}$");
    for (int a1 = 0; a1 < 3; a1++) {
        const char *o = VERB(A, "/user/playgo/", arten[a1]);
        const char *volatile p_jetzt = o;   /* Abgleich 1.9 (L3): fürs Protokoll, wenn ein Zugriff scheitert */
        VERSUCHE {
            bool ist = s_existiert(k->S, o);
            dliste *l = ist ? s_liste(k->S, o, false) : NULL;
            if (ist && !l) melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), o, TP(" (ließ sich nicht lesen)", " (could not be read)")));
            for (int i = 0; l && i < l->n; i++) {
                if (!l->e[i].ist_ordner || l->e[i].ist_link || !h_m(l->e[i].name, muster)) continue;
                const char *p = VERB(A, o, "/", l->e[i].name);
                p_jetzt = p;
                if (!pruefung_vorab(k, p, false)) {   /* Abgleich 1.9 (L3): nicht mehr still */
                    melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), p, " (", g_vorab_grund ? g_vorab_grund : TP("geschützt", "protected"), ")"));
                    continue;
                }
                dliste *in = s_liste(k->S, p, false);
                if (!in) { melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), p, TP(" (ließ sich nicht lesen)", " (could not be read)"))); continue; }
                bool leer = true, lesbar = true;
                for (int j = 0; j < in->n && leer; j++) {
                    if (!in->e[j].ist_ordner || in->e[j].ist_link) { leer = false; break; }
                    dliste *u = s_liste(k->S, VERB(A, p, "/", in->e[j].name), false);
                    if (!u) lesbar = false;
                    if (!u || u->n > 0) leer = false;
                }
                if (!leer) { melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), p, lesbar ? TP(" (nicht leer)", " (not empty)") : TP(" (ließ sich nicht lesen)", " (could not be read)"))); continue; }
                int n = in->n;
                for (int j = 0; j < n; j++) s_befehl(k->S, BEF_RMD, VERB(A, p, "/", in->e[j].name));
                s_befehl(k->S, BEF_RMD, p);
                if (!s_existiert(k->S, p)) {
                    melde(k, VERB(A, k->simulation ? TP("  würde gelöscht – leerer ", "  would be deleted – empty ") : TP("  gelöscht      – leerer ", "  deleted      – empty "),
                                  TP("PlayGo-Ordner ", "PlayGo folder "), p));
                    erg->Frei.Ordner += 1 + n;
                }
                else melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), p, TP(" (ließ sich nicht entfernen)", " (could not be removed)")));
            }
        } FANGE {
            if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
            melde(k, VERB(A, TP("  bleibt        – PlayGo-Ordner ", "  kept         – PlayGo folder "), p_jetzt, " (", TP("Fehler beim Zugriff: ", "access error: "), ausn_text, ")"));   /* Abgleich 1.9 (L3) */
        } ENDE_VERSUCHE;
    }
}
static bool zwischenordner_weg(kern *k, const eintrag *f, ergebnis *erg)
{
    bool v = zwischenordner_weg_in(k, f, erg, "/user/av_contents/content_tmp/", "Aufnahme-Zwischenordner", "capture temp folder");
    if (!v) v = zwischenordner_weg_in(k, f, erg, "/user/temp/share/", "Zwischenordner", "temp folder");
    if (!v) playgo_leer_weg(k, f, erg);   /* NEU 2.0 */
    return v;
}
/* Nur einen wirklich leeren Ordner entfernen (RMD löscht nie Inhalt mit) */
static bool leeren_ordner_entfernen(kern *k, const char *o)   /* Codex-Pruefung 281: true = der leere Ordner blieb (der Aufrufer zaehlt TEILWEISE) */
{
    volatile bool blieb = false;
    VERSUCHE {
        const char *pg = NULL;   /* NEU 1.0.7: auch leere Ordner installierter, nicht gewählter PS4-Spiele bleiben */
        bool ps4 = kern_ps4_geschuetzt(k, o, &pg);
        /* NEU 1.1 (Schritt 4): dieselben Prüfungen wie loeschen() - bis 1.0.10 fehlte hier als einziger Stelle die Prüfung auf eine
         * Verknüpfung im Weg (die Suche klappt Verknüpfungen nie auf, darum kam es nicht vor) */
        if (!ps4 && pruefung_vorab(k, o, false)) {
            dliste *l = s_liste(k->S, o, true);   /* Codex-Pruefung 283: streng - fehlt der Ordner, kommt NULL; ein echter Lesefehler wird unten gemeldet */
            if (l != NULL && l->n == 0) {
                antwort a = s_befehl(k->S, BEF_RMD, o);
                if (a.code < 400) melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   leerer Ordner ", "  would be deleted   empty folder ") : TP("  gelöscht   leerer Ordner ", "  deleted   empty folder "), o));
                else { blieb = true; melde(k, VERB(A, TP("  bleibt   leerer Ordner ", "  stays   empty folder "), o, " (", a.text ? a.text : "?", ")")); }   /* Codex-Pruefung 280 (2): nicht mehr still */
            }
        }
    } FANGE {
        if (ausn_art != AUSN_ABBRUCH) { blieb = true; melde(k, VERB(A, TP("  bleibt   Ordner ", "  stays   folder "), o, TP(" (ließ sich nicht prüfen: ", " (could not be checked: "), ausn_text, ")")); }   /* Codex-Pruefung 283: nicht mehr still */
    } ENDE_VERSUCHE;
    return blieb;
}

/* -------------------------------------------------------------
 * ShadowMount anhalten (Kern.cs)
 * ------------------------------------------------------------- */
#define SM_MOUNTS "/mnt/shadowmnt"
static int abmeldungen(const char *log) { return r_anzahl(log, "\\[SHUTDOWN\\] cleanup complete"); }

/* Sind gerade Spiele eingebunden? 1 = keine, 0 = ja, -1 = nicht feststellbar */
static int keine_spiele_eingebunden(kern *k)
{
    volatile int erg = 1;
    VERSUCHE {
        dliste *l = s_liste(k->S, SM_MOUNTS, true);
        if (l) {
            for (int i = 0; i < l->n && erg == 1; i++) {
                if (!l->e[i].ist_ordner) continue;
                volatile int fehl = 0;
                dliste *volatile u = NULL;
                VERSUCHE { u = s_liste(k->S, VERB(A, SM_MOUNTS "/", l->e[i].name), true); }
                FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehl = 1; } ENDE_VERSUCHE;
                if (fehl) erg = -1;
                else if (u != NULL && u->n > 0) erg = 0;
            }
        }
    } FANGE {
        if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
        erg = -1;
    } ENDE_VERSUCHE;
    return erg;
}
/* NEU 1.4 (Rückmeldung #260, 27.11.2026): ShadowMount lief gar nicht, trotzdem waren Spiele eingebunden - die Meldung "reagiert nicht (evtl.
 * älter als 1.7)" schickte den Nutzer auf die falsche Spur. Läuft ShadowMount sicher nicht (Programmliste, nur auf der PS5 bekannt), hat ein
 * anderes Programm die Spiele eingebunden; liegt Kraken Mount auf der Konsole (sein Ordner), wird es genannt. Nur der Text - geschützt
 * bleibt alles wie bisher. NULL = ShadowMount läuft womöglich doch (bisheriger Text). */
static bool sm_selbst_aus = false;   /* NEU 2.0 (#3200): PS5 Cleanup hat ShadowMount seit seinem Start selbst angehalten */
static const char *eingebunden_ohne_sm(kern *k)
{
    if (!zugriff_prog_laeuft || zugriff_prog_laeuft("shadowmount") != 0) return NULL;
    k->SM_SICHER_AUS = true;   /* NEU 1.4 (#260, 27.11.2026): dann bleibt nur, was gerade eingebunden ist (sm_eintrag_frei) */
    /* NEU 2.0 (Rückmeldung #3200, 27.12.2026): beim zweiten Versuch stand hier "vermutlich Kraken Mount", dabei hatte PS5 Cleanup
     * ShadowMount beim ersten Versuch selbst beendet und eine seiner Einbindungen hing noch */
    if (sm_selbst_aus) return T("PS5 Cleanup hat ShadowMount schon beendet, ein Spiel davon ist aber noch eingebunden.", "ShadowMount was already stopped by PS5 Cleanup, but a game is still mounted.");
    return s_existiert(k->S, "/user/data/krakenmount")
        ? T("ShadowMount läuft nicht – die Spiele hat vermutlich Kraken Mount eingebunden.", "ShadowMount is not running – the games were probably mounted by Kraken Mount.")
        : T("ShadowMount läuft nicht – die Spiele hat ein anderes Programm eingebunden.", "ShadowMount is not running – the games were mounted by another program.");
}
static smzustand unbekannt(kern *k, const char *grund)
{
    k->SM_GRUND = grund;
    melde(k, VERB(A, "  ", grund));
    return SM_UNBEKANNT;
}

static smzustand sm_innen(kern *k)
{
    dliste *ordner = s_liste(k->S, SM_ORDNER, true);
    if (ordner == NULL) {
        int frei = keine_spiele_eingebunden(k);
        if (frei == 1) { melde(k, TP("  ShadowMount ist nicht eingerichtet und es sind keine Spiele eingebunden.", "  ShadowMount is not set up and no games are mounted.")); return SM_LAEUFT_NICHT; }
        const char *fremd = frei == 0 ? eingebunden_ohne_sm(k) : NULL;
        return unbekannt(k, fremd ? fremd : frei == 0 ? T("Es sind Spiele eingebunden, aber ShadowMount ist nicht erreichbar.", "Games are mounted, but ShadowMount cannot be reached.")
                                      : T("Ob Spiele eingebunden sind, ließ sich nicht prüfen.", "Could not check whether games are mounted."));
    }
    /* NEU 1.4 (PS5-Test da_Chris86 25.11.2026 21:40: 8 s "wird vorbereitet", als hinge PS5 Cleanup): läuft ShadowMount sicher nicht (kein
     * Programm dieses Namens, auch kein eben gestartetes namenloses) und ist kein Spiel eingebunden, nicht 8 s auf eine Antwort warten. Ist es
     * nicht sicher feststellbar, bleibt es beim bisherigen Weg mit der Stopp-Datei. */
    if (zugriff_prog_laeuft && zugriff_prog_laeuft("shadowmount") == 0 && keine_spiele_eingebunden(k) == 1) {
        melde(k, TP("  ShadowMount läuft nicht (kein Programm, keine Spiele eingebunden).", "  ShadowMount is not running (no program, no games mounted)."));
        return SM_LAEUFT_NICHT;
    }
    /* nur eine Abmeldung NACH dem Anhalten zählt (alte Zeilen im Protokoll nicht) */
    int vorher = abmeldungen(s_text(k->S, SM_ORDNER "/debug.log"));
    if (!s_schreiben(k->S, SM_ORDNER "/STOP", NULL, 0))
        return unbekannt(k, T("Die Stopp-Datei für ShadowMount ließ sich nicht anlegen.", "Could not create the stop file for ShadowMount."));
    /* Läuft es, holt es sich die STOP-Datei innerhalb von ~3 s selbst ab. */
    bool abgeholt = false;
    double ende = jetzt() + 8;
    while (jetzt() < ende) {
        warte(k, 500);
        if (!s_existiert(k->S, SM_ORDNER "/STOP")) { abgeholt = true; sm_selbst_aus = false; break; }   /* 2.0: es lief also wieder */
    }
    if (!abgeholt) {
        s_befehl(k->S, BEF_DELE, SM_ORDNER "/STOP");      /* niemand hat sie abgeholt */
        int frei = keine_spiele_eingebunden(k);
        if (frei == 1) { melde(k, TP("  ShadowMount läuft nicht (keine Reaktion, keine Spiele eingebunden).", "  ShadowMount is not running (no response, no games mounted).")); return SM_LAEUFT_NICHT; }
        const char *fremd = frei == 0 ? eingebunden_ohne_sm(k) : NULL;
        if (fremd) return unbekannt(k, fremd);
        return unbekannt(k, frei == 0 ? T("ShadowMount reagiert nicht (evtl. älter als 1.7), aber Spiele sind eingebunden.", "ShadowMount does not respond (maybe older than 1.7), but games are mounted.")
                                      : T("ShadowMount reagiert nicht und ob Spiele eingebunden sind, ließ sich nicht prüfen.", "ShadowMount does not respond and it could not be checked whether games are mounted."));
    }
    k->SM_STOP_GESENDET = true;
    /* Bestätigung: Abmeldung im Protokoll oder alle Spiele ausgehängt (falls das Protokoll abgeschaltet ist) */
    ende = jetzt() + 90;
    while (jetzt() < ende) {
        warte(k, 2000);
        bool abgemeldet = abmeldungen(s_text(k->S, SM_ORDNER "/debug.log")) > vorher;
        if (!abgemeldet && keine_spiele_eingebunden(k) == 1) { warte(k, 3000); abgemeldet = keine_spiele_eingebunden(k) == 1; }
        if (abgemeldet) { melde(k, TP("  ShadowMount ist beendet.", "  ShadowMount has stopped.")); k->SM_ANGEHALTEN = true; sm_selbst_aus = true; return SM_ANGEHALTEN_Z; }
    }
    return unbekannt(k, T("ShadowMount hat nach 90 s nicht bestätigt, dass es beendet ist.", "ShadowMount did not confirm it stopped within 90 s."));
}

smzustand kern_shadowmount_anhalten(kern *k)
{
    k->SM_ANGEHALTEN = false; k->SM_STOP_GESENDET = false; k->SM_GRUND = ""; k->SM_SICHER_AUS = false;
    melde(k, TP("Halte ShadowMount an (sonst legt es die Kacheln sofort wieder an) ...", "Stopping ShadowMount (otherwise it recreates the tiles right away) ..."));
    /* NEU 1.1 (Entscheidung da_Chris86 25.10.2026, A9): In der Simulation wird ShadowMount NIE
     * angefasst. Die Simulation nimmt einen erfolgreichen Stopp an und sagt das deutlich. */
    if (k->simulation) {
        melde(k, TP("  SIMULATION: Hier würde ShadowMount angehalten – es wird nichts angehalten.", "  SIMULATION: ShadowMount would be stopped here – nothing is stopped."));
        return SM_ANGEHALTEN_Z;
    }
    if (zugriff_prog_laeuft && zugriff_prog_laeuft("shadowmount") == 1) sm_selbst_aus = false;   /* NEU 2.0 (Prüfung 762 P3-2): läuft es wieder, gilt der alte Merker nicht mehr */
    volatile smzustand z = SM_UNBEKANNT;
    VERSUCHE { z = sm_innen(k); }
    FANGE {
        if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
        z = unbekannt(k, VERB(A, T("ShadowMount-Zustand nicht feststellbar: ", "ShadowMount state unknown: "), ausn_text));
    } ENDE_VERSUCHE;
    return z;
}

/* -------------------------------------------------------------
 * Größen (Ausfuehren.cs)
 * ------------------------------------------------------------- */
/* F-046: mit eigenem Speicher je Nachschauen (bis dahin blieben alle früheren Größen liegen). Gelesen wird PFAD_GROESSE nur unter der Sperre, nie ein Zeiger daraus behalten */
void kern_groessen_zuruecksetzen(kern *k) { k->ZAEHL_T0 = k->ZAEHL_VOR = k->ZAEHL_MAX = 0; k->ZAEHL_WER[0] = 0; arena *neu = arena_neu(); sperren(k); arena *alt = k->ga; k->ga = neu; k->PFAD_GROESSE = mt_neu(false); entsperren(k); arena_frei(alt); }
bool kern_pfad_gezaehlt(kern *k, const char *p) { sperren(k); bool r = mt_hat(&k->PFAD_GROESSE, p); entsperren(k); return r; }
static void groesse_merken(kern *k, const char *p, const groesse *g, bool nur_wenn_neu)
{
    sperren(k);
    if (!nur_wenn_neu || !mt_hat(&k->PFAD_GROESSE, p)) {
        groesse *x = a_hole(k->ga, sizeof *x); *x = *g;
        mt_setze(k->ga, &k->PFAD_GROESSE, p, x);
    }
    entsperren(k);
}
static void plus(groesse *a, const groesse *g) { a->Bytes += g->Bytes; a->Dateien += g->Dateien; a->Ordner += g->Ordner; if (g->Gekappt) a->Gekappt = true; if (g->Lesefehler) a->Lesefehler = true; }

typedef void (*lauf_fn)(void *ctx, long long b, int n);
/* BaumGroesse: Größe eines Pfads (Datei oder Ordner samt Inhalt). Gekappt = nicht ganz durchgezählt. */
/* NEU 1.9 (Ruhemodus-Test .102 21.12.2026): die PS5 hängt beim Einschlafen USB-Laufwerk und erweiterten Speicher aus. Fiel das in das
 * Größenzählen, sah der leere Einhängeort aus wie "Ordner ist leer" - die Liste zeigte alles darauf mit "0 Byte" (693 GB -> 138 GB) und
 * sah trotzdem gültig aus. Jetzt: fehlt ein Eintrag auf so einem Laufwerk und ist das Laufwerk selbst leer bzw. nicht lesbar, gilt der
 * Eintrag als nicht gezählt, und k->LAUFWERK_WEG sagt der Oberfläche, dass sie nach dem Aufwachen noch einmal nachschauen soll. */
static int aussen_ort(const char *p, char *w, size_t wn)   /* ORT_USB_LAUFWERK, ORT_ERW, ORT_M2 (wie plattform_speicher), 0 = intern */
{
    int o = kern_pfad_ort(p);   /* Prüfung 715 P3-1: /mnt/ext1 ist die M.2, /mnt/ext0 der erweiterte Speicher */
    if (o == ORT_INTERN || strncmp(p, "/mnt/", 5)) return 0;
    const char *e = strchr(p + 5, '/'); size_t l = e ? (size_t)(e - p) : strlen(p);
    if (l + 1 > wn) return 0;
    memcpy(w, p, l); w[l] = 0; return o;
}
static bool aussen_weg(sitzung *s, arena *a, kern *k, const char *p)
{
    char w[32]; int o = aussen_ort(p, w, sizeof w);
    if (!o) return false;
    volatile int n = -1;
    LISTE_AUF(s);
    VERSUCHE { dliste *l = s_liste(s, w, true); n = l ? l->n : 0; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) { LISTE_ZU(); WEITERWERFEN(); } n = -1; } ENDE_VERSUCHE;
    LISTE_ZU();
    (void)a;
    if (n > 0) return false;   /* das Laufwerk ist da und hat Inhalt: der Eintrag ist wirklich weg */
    __atomic_store_n(&k->LAUFWERK_WEG, o, __ATOMIC_RELEASE);
    return true;
}
static kern *BG_KERN;   /* der Kern, dessen Größen baum_groesse gerade zählt (für aussen_weg) */
/* NEU 2.1 (F-118, .44 mit 2.987 Sicherungsteilen in einem Ordner, 1.1.2027): für jeden Pfad wurde der ganze Ordner darüber neu gelesen - bei n Dateien in einem
 * Ordner n-mal n Einträge, auf einem USB-Laufwerk viele Minuten ("wird noch gezählt"). Jetzt bleibt die zuletzt gelesene Liste, solange der nächste Pfad im selben
 * Ordner liegt. Nur innerhalb eines Zähllaufs, eigener Speicher; em NULL = wie bisher */
typedef struct { arena *a; const char *el; dliste *l; } elternmerk;
static void eltern_frei(elternmerk *e) { if (!e) return; if (e->a) arena_frei(e->a); memset(e, 0, sizeof *e); }   /* liegt auf dem Heap: sein Inhalt stimmt auch nach einer Ausnahme (Prüfung 810) */
static void eltern_merken(elternmerk *e, const char *el, const dliste *l)   /* Kopie: die gelesene Liste lebt nur bis LISTE_ZU */
{
    eltern_frei(e); e->a = arena_neu(); e->el = a_kopie(e->a, el);
    e->l = a_hole(e->a, sizeof *e->l); e->l->n = l->n; e->l->e = a_hole(e->a, sizeof(datei) * (size_t)(l->n + 1));
    for (int i = 0; i < l->n; i++) { e->l->e[i] = l->e[i]; e->l->e[i].name = a_kopie(e->a, l->e[i].name); }
}
static groesse baum_groesse(sitzung *s, arena *a, const char *p, double deadline, lauf_fn lauf, void *lctx, elternmerk *em)
{
    groesse erg = {0};
    volatile int fall = 0;
    volatile bool gefunden = false, ordner = false; volatile long long dgr = 0;
    {   /* Codex-Prüfung 75: auch die Liste des Ordners darüber nur in eigenem Speicher (sie kann groß sein und wird oft gebraucht) */
        const char *b = h_blatt(a, p), *el = h_eltern(a, p);
        const bool gemerkt = em && em->a && !strcmp(em->el, el);
        if (gemerkt && s->abbruch && s->abbruch(s->abbruch_ctx)) wirf(AUSN_ABBRUCH, "");   /* wie s_liste: Anhalten wirkt auch ohne neues Lesen */
        LISTE_AUF(s);
        dliste *volatile l = gemerkt ? em->l : NULL;
        if (!gemerkt) {
            VERSUCHE { l = s_liste(s, el, true); }               /* streng: nur "gibt es nicht" ist null */
            FANGE { if (ausn_art == AUSN_ABBRUCH) { LISTE_ZU(); WEITERWERFEN(); } fall = ausn_art == AUSN_IO ? 1 : 2; } ENDE_VERSUCHE;
            if (em && fall == 0 && l) eltern_merken(em, el, l);
        }
        if (fall == 0 && l) for (int i = 0; i < l->n; i++) if (strcmp(l->e[i].name, b) == 0) { gefunden = true; ordner = l->e[i].ist_ordner; dgr = S_GR(s, p, &l->e[i]); break; }
        LISTE_ZU();
    }
    if (fall == 1) { if (BG_KERN) aussen_weg(s, a, BG_KERN, p); erg.Gekappt = true; erg.Lesefehler = true; return erg; }   /* Verbindung evtl. aus dem Takt */
    if (fall == 2) { erg.Gekappt = true; return erg; }                            /* saubere Fehlerantwort */
    if (!gefunden) { if (BG_KERN && aussen_weg(s, a, BG_KERN, p)) { erg.Gekappt = true; erg.Lesefehler = true; } return erg; }   /* 1.9: Laufwerk weg - nicht "0 Byte" */
    if (!ordner && dgr < 0) { erg.Gekappt = true; erg.Lesefehler = true; return erg; }   /* NEU 2.1: Größe nicht feststellbar - nie 0 Byte */
    if (!ordner) { erg.Bytes = dgr; erg.Dateien = 1; if (lauf) lauf(lctx, dgr, 1); return erg; }
    erg.Ordner = 1;
    sliste stapel = {0}; sl_add(a, &stapel, p);
    while (stapel.n > 0) {
        if (jetzt() > deadline || erg.Dateien + erg.Ordner > 200000) { erg.Gekappt = true; break; }
        const char *d = stapel.e[--stapel.n];
        LISTE_AUF(s);                                              /* 1.0.7: Ordnerliste in eigenem Speicher */
        dliste *volatile kl = NULL;
        volatile int f2 = 0;
        VERSUCHE { kl = s_liste(s, d, true); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) { LISTE_ZU(); WEITERWERFEN(); } f2 = ausn_art == AUSN_IO ? 1 : 2; } ENDE_VERSUCHE;
        if (f2 == 1) { erg.Gekappt = true; erg.Lesefehler = true; LISTE_ZU(); break; }
        if (f2 == 2 || kl == NULL) {                               /* dieser Ordner nicht lesbar (oder nur im Ordner darüber gelistet): Rest weiterzählen */
            erg.Gekappt = true; LISTE_ZU();                        /* Prüfung 811 P3-1: erst schließen - aussen_weg kann mit "Anhalten" weiterwerfen */
            /* Prüfung 810 P3-2: der Ordner stand in der gemerkten Liste, und jetzt ist das ganze Laufwerk weg - wie beim Lesen des Ordners darüber */
            if (em && BG_KERN && aussen_weg(s, a, BG_KERN, d)) { erg.Lesefehler = true; break; }
            continue;
        }
        long long bb = 0; int n = 0;
        for (int i = 0; i < kl->n; i++) {
            datei *x = &kl->e[i];
            if (x->ist_ordner) { erg.Ordner++; sl_add(a, &stapel, VERB(a, d, "/", x->name)); }
            else if (!x->ist_link) { long long g = S_GR(s, VERB(a, d, "/", x->name), x); if (g < 0) { erg.Gekappt = true; g = 0; } erg.Dateien++; erg.Bytes += g; bb += g; n++; }
            else { erg.Dateien++; n++; }
        }
        LISTE_ZU();
        if (lauf) lauf(lctx, bb, n);
    }
    return erg;
}

/* EintragGroesse: aus den gemerkten Pfad-Größen (NULL = noch nicht alles gezählt) */
groesse *kern_eintrag_groesse(kern *k, const eintrag *f, bool wieGefunden) { return kern_eintrag_groesse_in(k, A, f, wieGefunden); }
/* NEU 1.1: dasselbe mit eigenem Speicher (für die Anzeige aus dem Oberflächen-Faden) */
/* NEU 1.0.8 (Arbeitsplan 4.2): was die Suche gefunden hat, je Speicherort (jeder Pfad nur einmal) - für die Balken der Startseite.
 * false = noch nicht alles gezählt (die Summen sind dann zu klein). */
bool kern_bytes_je_ort(kern *k, long long aus[4])
{
    for (int o = 0; o < 4; o++) aus[o] = 0;
    arena *a = arena_neu();
    mtab gesehen = mt_neu(false);
    bool alle = true;
    sperren(k);
    for (int i = 0; i < k->Funde.n; i++) {
        const eintrag *f = k->Funde.e[i];
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            if (mt_hat(&gesehen, p)) continue;
            mt_setze(a, &gesehen, p, (void *)1);
            groesse *x = mt_hole(&k->PFAD_GROESSE, p);
            if (!x) { alle = false; continue; }
            int o = kern_pfad_ort(p);
            if (o >= 0 && o < 4) aus[o] += x->Bytes;
        }
    }
    entsperren(k);
    arena_frei(a);
    return alle;
}
groesse *kern_eintrag_groesse_in(kern *k, arena *ar, const eintrag *f, bool wieGefunden)
{
    groesse *g = a_hole(ar, sizeof *g);
    const sliste *pf = wieGefunden ? &f->PfadeBasis : &f->Pfade;
    sliste gesehen = {0};
    sperren(k);
    for (int i = 0; i < pf->n; i++) {
        bool doppelt = false; for (int j = 0; j < gesehen.n; j++) if (strcmp(gesehen.e[j], pf->e[i]) == 0) doppelt = true;   /* Distinct() */
        if (doppelt) continue;
        if (!f->Sich) sl_add(ar, &gesehen, pf->e[i]);   /* Prüfung 779 P3-3: Teile der Sicherung nennen bis zu 3000 Dateien, jede nur einmal (sich_konsole) */
        groesse *x = mt_hole(&k->PFAD_GROESSE, pf->e[i]);
        if (!x) { entsperren(k); return NULL; }
        plus(g, x);
    }
    /* NEU 1.8 (Testreihe 12.12.2026, PS5 Center: Liste 114,6 MB, Löschfrage 435,8 MB): der App-Datenspeicher /user/download/<ID> einer
     * ShadowMount-Kachel geht mit der Spieldatei ("Spiel + Kachel", quelle_davor) - also zählt ihn auch die Zeile "Spieldatei". Die Kachel-Zeile
     * ("nur Kachel") nicht: dann bleibt er. Doppelt gezählt wird er nie (gesehen). */
    const char *ad = wieGefunden && f->SmDatei && f->SmKachel ? f->SmKachel->SmAppDaten : NULL;
    if (ad) {
        bool doppelt = false; for (int j = 0; j < gesehen.n; j++) if (strcmp(gesehen.e[j], ad) == 0) doppelt = true;
        if (!doppelt) {
            groesse *x = mt_hole(&k->PFAD_GROESSE, ad);
            if (!x) { entsperren(k); return NULL; }
            plus(g, x);
        }
    }
    entsperren(k);
    return g;
}

/* NEU 1.8 (Prüfung 665 P3-1): wie viel der Größe einer Zeile "Spieldatei" der App-Datenspeicher ist - er liegt immer intern
 * (/user/download/<ID>), auch wenn die Spieldatei auf M.2/USB liegt ("Speicher danach"). 0 = keiner oder noch nicht gezählt. */
long long kern_app_daten_bytes(kern *k, const eintrag *f)
{
    const char *ad = f && f->SmDatei && f->SmKachel ? f->SmKachel->SmAppDaten : NULL;
    if (!ad) return 0;
    for (int i = 0; i < f->PfadeBasis.n; i++) if (strcmp(f->PfadeBasis.e[i], ad) == 0) return 0;   /* steht schon im Ort der Zeile */
    sperren(k); groesse *x = mt_hole(&k->PFAD_GROESSE, ad); long long b = x ? x->Bytes : 0; entsperren(k);
    return b;
}

/* GroessenImHintergrund: über eine eigene "Verbindung" (eigene Sitzung, eigener Speicher)
 * alle Einträge durchzählen, bis alles gezählt ist oder stopp() true liefert. */
/* NEU 1.9 (da_Chris86 21.12.2026 17:09: "Es kann ja nicht sein, dass das alles immer zäher und langsamer wird"): seit die Übersicht auf die
 * Größen wartet, zählt die PS5-Fassung mit mehreren Fäden (je eine eigene Sitzung, eigener Speicher; die Schicht liest parallel mit
 * Lesesperre). Sonst wie bisher: ein Lesefehler oder Anhalten beendet das ganze Zählen, gemerkt wird nur, was vollständig gezählt ist.
 * kern_zaehl_faeden setzt plattform_ps5.c; PC-Tests (Simulation) zählen wie bisher mit einem Faden. */
int kern_zaehl_faeden = 1;
typedef struct {
    kern *k; bool (*stopp)(void *); void *sc; void (*fertig)(void *, eintrag *); void *fc;
    pliste liste; int naechster; bool aus; pthread_mutex_t m;
} gz_teil;
typedef struct { gz_teil *g; int nr; } gz_arg;
static void zaehl_laengste(gz_teil *g, const eintrag *e, double dauer)   /* F-118: welcher Eintrag am längsten dauerte - auch ein unterbrochener (Prüfung 810 P3-1) */
{
    kern *k = g->k;
    pthread_mutex_lock(&g->m);
    if (dauer > k->ZAEHL_MAX) {
        k->ZAEHL_MAX = dauer; snprintf(k->ZAEHL_WER, sizeof k->ZAEHL_WER, "%s", e->Text ? e->Text : "");
        if (e->Text && strlen(e->Text) >= sizeof k->ZAEHL_WER) { size_t q = strlen(k->ZAEHL_WER); while (q && ((unsigned char)k->ZAEHL_WER[q - 1] & 0xC0) == 0x80) q--; if (q) q--; k->ZAEHL_WER[q] = 0; }   /* nie ein halbes Zeichen am Ende */
    }
    pthread_mutex_unlock(&g->m);
}
double kern_zaehl_dauer(kern *k) { return k->ZAEHL_VOR + (k->ZAEHL_T0 > 0 ? jetzt() - k->ZAEHL_T0 : 0); }
static bool gz_stopp(void *c) { gz_teil *g = c; return __atomic_load_n(&g->aus, __ATOMIC_ACQUIRE) || g->stopp(g->sc); }
static void *gz_lauf(void *c)
{
    gz_arg *ga = c; gz_teil *g = ga->g; kern *k = g->k;
    zugriff_bremse_hier = 1;   /* Anhalten (Speicherbremse) wird hier aufgefangen */
    arena *a = arena_neu();
    sitzung *s = sitzung_neu(k->S->z, a);
    s->abbruch = gz_stopp; s->abbruch_ctx = g;
    zugriff_abbruch_fn = gz_stopp; zugriff_abbruch_ctx = g;   /* NEU 1.5 (Codex 607): Abbruch auch mitten im Lesen eines großen Ordners (nur dieser Faden) */
    /* NEU 1.0.6.1 (Absturz auf FW 13.60, 30.10.2026): eigener Speicher je Eintrag, danach sofort frei. Gemerkt wird nur die Summe. */
    arena *volatile t = NULL; elternmerk *const em = calloc(1, sizeof *em); eintrag *volatile dran = NULL; volatile double seit = 0;
    VERSUCHE {
        for (;;) {
            if (gz_stopp(g)) break;
            int i = __atomic_fetch_add(&g->naechster, 1, __ATOMIC_ACQ_REL);
            if (i >= g->liste.n) break;
            eintrag *e = g->liste.e[i];
            __atomic_store_n(&k->ZAEHLT_TEXT, e->Text, __ATOMIC_RELEASE);   /* NEU 1.5: fürs Protokoll, falls das Anhalten dauert */
            pthread_mutex_lock(&g->m); basis_wo_setzen("Größen zählen", "counting sizes", e->Text); pthread_mutex_unlock(&g->m);   /* NEU 1.8 */
            t = arena_neu(); s->a = t; seit = jetzt(); dran = e;
            sliste pfade = sl_kopie(t, &e->PfadeBasis);
            if (e->Quelle[0]) sl_add(t, &pfade, e->Quelle);   /* 1.0.7: auch Jailbreak-Spiel-Abbilder (Bereich 7) */
            if (e->SmAppDaten) sl_add(t, &pfade, e->SmAppDaten);   /* NEU 1.1 (Codex-Prüfung 345): geht bei "Spiel + Kachel" mit - für die Vorschau */
            /* NEU 2.0 (O3): die Merkdatei von ShadowMount steht nur in Pfade (nicht in der Anzeige) - mitzählen, sonst zählt das Löschen nach */
            if (h_hat(&e->Pfade, "/user/data/.kstuff_noautomount") && !h_hat(&e->PfadeBasis, "/user/data/.kstuff_noautomount")) sl_add(t, &pfade, "/user/data/.kstuff_noautomount");
            bool aufhoeren = false;
            for (int j = 0; j < pfade.n && !aufhoeren; j++) {
                bool doppelt = false; for (int m = 0; m < j; m++) if (strcmp(pfade.e[m], pfade.e[j]) == 0) doppelt = true;
                if (doppelt || kern_pfad_gezaehlt(k, pfade.e[j])) continue;
                groesse gr = baum_groesse(s, t, pfade.e[j], jetzt() + 120, NULL, NULL, pfade.n > 3 ? em : NULL);
                if (gr.Lesefehler) { aufhoeren = true; break; }    /* nichts merken, aufhören */
                groesse_merken(k, pfade.e[j], &gr, true);
            }
            s->a = a; s->letzter_fehler = ""; arena_frei(t); t = NULL;
            eltern_frei(em); zaehl_laengste(g, e, jetzt() - seit); dran = NULL;
            if (aufhoeren) { __atomic_store_n(&g->aus, true, __ATOMIC_RELEASE); break; }
            pthread_mutex_lock(&g->m); g->fertig(g->fc, e); pthread_mutex_unlock(&g->m);
        }
    } FANGE { __atomic_store_n(&g->aus, true, __ATOMIC_RELEASE); } ENDE_VERSUCHE;   /* catch: das ganze Zählen endet (wie bisher) */
    zugriff_abbruch_fn = NULL; zugriff_abbruch_ctx = NULL;
    zugriff_bremse_hier = 0;
    s->a = a;
    if (dran) zaehl_laengste(g, dran, jetzt() - seit);   /* mittendrin angehalten */
    if (t) arena_frei(t);
    eltern_frei(em); free(em);
    arena_frei(a);
    return NULL;
}
void kern_groessen_im_hintergrund(kern *k, bool (*stopp)(void *), void *sc, void (*fertig)(void *, eintrag *), void *fc)
{
    BG_KERN = k;
    gz_teil g; memset(&g, 0, sizeof g);
    g.k = k; g.stopp = stopp; g.sc = sc; g.fertig = fertig; g.fc = fc;
    pthread_mutex_init(&g.m, NULL); k->ZAEHL_T0 = jetzt();
    arena *la = arena_neu();
    for (int i = 0; i < k->Funde.n; i++) pl_add(la, &g.liste, k->Funde.e[i]);
    int n = kern_zaehl_faeden < 1 ? 1 : kern_zaehl_faeden > 8 ? 8 : kern_zaehl_faeden;
    if (n > g.liste.n) n = g.liste.n > 0 ? g.liste.n : 1;
    pthread_t th[8]; gz_arg ar[8]; bool laeuft[8] = { false };
    for (int i = 1; i < n; i++) { ar[i].g = &g; ar[i].nr = i; laeuft[i] = basis_faden(&th[i], gz_lauf, &ar[i]) == 0; }
    int vorher_bremse = zugriff_bremse_hier;
    ar[0].g = &g; ar[0].nr = 0; gz_lauf(&ar[0]);   /* dieser Faden zählt mit */
    zugriff_bremse_hier = vorher_bremse;
    for (int i = 1; i < n; i++) if (laeuft[i]) pthread_join(th[i], NULL);
    __atomic_store_n(&k->ZAEHLT_TEXT, (const char *)NULL, __ATOMIC_RELEASE);
    basis_wo_setzen(NULL, NULL, NULL);   /* NEU 1.8 */
    BG_KERN = NULL;   /* Prüfung 715 P3-2: die Regel "Laufwerk weg" gilt nur fürs Hintergrundzählen */
    k->ZAEHL_VOR += jetzt() - k->ZAEHL_T0; k->ZAEHL_T0 = 0;
    pthread_mutex_destroy(&g.m);
    arena_frei(la);
}

typedef struct { kern *k; long long b; int n; double zuletzt; } laufstand;
static void lauf_zaehlen(void *c, long long b, int n)
{
    laufstand *l = c;
    l->b += b; l->n += n;
    if (jetzt() - l->zuletzt > 0.4) { l->zuletzt = jetzt(); if (l->k->GroesseStand) l->k->GroesseStand(l->k->groesse_ctx, l->b, l->n); }
}

/* ErmittleGroessen: Größe aller gewählten Einträge (vor dem Löschen). */
groesse kern_ermittle_groessen(kern *k)
{
    kern_abhaengige_mitnehmen(k);
    groesse sum = {0};
    sliste gesehen = {0};
    double deadline = jetzt() + 60;
    laufstand ls = { k, 0, 0, 0 };
    bool gekappt = false;
    /* (FTP: Verbindung auffrischen / Zeitlimit 4 s - auf der Konsole ohne Wirkung) */
    s_gesund(k->S);
    pliste gw = kern_gewaehlt(k);
    elternmerk *const em = calloc(1, sizeof *em);   /* F-118 */
    for (int i = 0; i < gw.n; i++) {
        eintrag *f = gw.e[i];
        groesse g = {0};
        for (int j = 0; j < f->Pfade.n; j++) {
            const char *p = f->Pfade.e[j];
            bool neu = true; for (int m = 0; m < gesehen.n; m++) if (strcmp(gesehen.e[m], p) == 0) neu = false;   /* HashSet.Add */
            if (!neu) continue;
            sl_add(A, &gesehen, p);
            sperren(k); groesse *xp = mt_hole(&k->PFAD_GROESSE, p); groesse x = xp ? *xp : (groesse){0}; entsperren(k);
            bool da = xp != NULL;
            if (da && x.Gekappt) da = false;                  /* nicht ganz gezählt: nochmal versuchen */
            if (!da) {
                {   /* 1.0.7: Zählen in eigenem Speicher, danach frei (nur die Summe bleibt) */
                    LISTE_AUF(k->S);
                    VERSUCHE { x = baum_groesse(k->S, li_t, p, deadline, lauf_zaehlen, &ls, f->Pfade.n > 3 ? em : NULL); } FANGE { eltern_frei(em); free(em); LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
                    LISTE_ZU();
                }
                if (!x.Lesefehler && !x.Gekappt) groesse_merken(k, p, &x, false);
            }
            else lauf_zaehlen(&ls, x.Bytes, x.Dateien);
            plus(&g, &x);
        }
        eltern_frei(em);
        f->Bytes = g.Bytes; f->Dateien = g.Dateien; f->Ordner = g.Ordner; f->HatGroesse = true;
        if (g.Gekappt) gekappt = true;
        sum.Bytes += g.Bytes; sum.Dateien += g.Dateien; sum.Ordner += g.Ordner;
    }
    free(em);
    sum.Gekappt = gekappt;
    k->GROESSE_GEKAPPT = gekappt;
    return sum;
}

/* Zahlen wie .NET mit "N" und der Kultur de-DE bzw. en-US:
 * 15 gültige Stellen, dann ab 5 aufrunden (weg von null), Tausendertrenner. */
static const char *zahl_n(arena *a, double v, int stellen)
{
    if (v < 0) v = -v;                                   /* kommt hier nicht vor */
    char ex[64]; snprintf(ex, sizeof ex, "%.14e", v);   /* d.dddddddddddddde+XX */
    char ziff[16]; int nz = 0;
    for (char *c = ex; *c && *c != 'e'; c++) if (*c >= '0' && *c <= '9') ziff[nz++] = *c;
    int e10 = atoi(strchr(ex, 'e') + 1);
    /* alle Ziffern mit Komma-Position: "all" = Ganzteil + Nachkommastellen */
    char all[128]; int n = 0, komma;
    if (e10 >= 0) { for (int i = 0; i < nz; i++) all[n++] = ziff[i]; komma = e10 + 1; }
    else { all[n++] = '0'; for (int i = 0; i < -e10 - 1; i++) all[n++] = '0'; for (int i = 0; i < nz; i++) all[n++] = ziff[i]; komma = 1; }
    while (n < komma + stellen + 1) all[n++] = '0';
    /* runden: Ziffer hinter der letzten Nachkommastelle */
    int lae = komma + stellen;
    char r[130]; r[0] = '0'; memcpy(r + 1, all, (size_t)lae);
    if (all[lae] >= '5') { int i = lae; while (i >= 0) { if (r[i] == '9') { r[i] = '0'; i--; } else { r[i]++; break; } } }
    /* führende Nullen im Ganzteil weg (eine bleibt) */
    int anf = 0, g = komma + 1;
    while (g > 1 && r[anf] == '0') { anf++; g--; }
    char tsep = SP_SPRACHE == SP_ENG ? ',' : '.', dsep = SP_SPRACHE == SP_ENG ? '.' : ',';   /* 1.5: Spanisch/Portugiesisch wie Deutsch (1.234,5); 1.7: Französisch/Italienisch ebenso */
    char o[200]; int w = 0;
    for (int i = 0; i < g; i++) { if (i && (g - i) % 3 == 0) o[w++] = tsep; o[w++] = r[anf + i]; }
    if (stellen) { o[w++] = dsep; for (int i = 0; i < stellen; i++) o[w++] = r[anf + g + i]; }
    o[w] = 0;
    return a_kopie(a, o);
}

/* NEU 1.1: {0:N0} für die Oberfläche (z.B. "bisher ... in 12.345 Dateien") */
const char *kern_zahl_n0(arena *a, long long v) { return zahl_n(a, (double)v, 0); }

const char *kern_groesse_text(arena *a, long long bytes)
{
    const double KB = 1024, MB = KB * 1024, GB = MB * 1024, TB = GB * 1024;
    /* NEU 1.0.8 (K4, da_Chris86s Bilder vom 04.11.2026): "2,01 TB" statt "2.062,6 GB" (Texte bis 1.0.6 für die Vergleichstests unverändert) */
    if (bytes >= TB) return VERB(a, zahl_n(a, (double)bytes / TB, (double)bytes / TB < 10 ? 2 : 1), " TB");
    if (bytes >= GB) return VERB(a, zahl_n(a, (double)bytes / GB, 1), " GB");
    if (bytes >= MB) return VERB(a, zahl_n(a, (double)bytes / MB, 1), " MB");
    if (bytes >= KB) return VERB(a, zahl_n(a, (double)bytes / KB, 0), " KB");
    /* 1.9 (Konsolentest 15.12.2026: "0 bytes" auf Russisch, Polnisch, Türkisch, Arabisch …): übersetzt wie alle Texte (Protokoll bleibt de/en) */
    return VERB(a, a_fmt(a, "%lld", bytes), T(" Byte", " bytes"));
}
/* NEU 1.5 (PS5-Test 02.12.2026: "in 1 Dateien und 2 Ordnern"): Einzahl bei genau einer Datei bzw. einem Ordner */
static const char *dateien_ordner(arena *a, groesse g)
{
    return VERB(a, T(" in ", " in "), zahl_n(a, g.Dateien, 0), g.Dateien == 1 ? T(" Datei und ", " file and ") : T(" Dateien und ", " files and "),
                zahl_n(a, g.Ordner, 0), g.Ordner == 1 ? T(" Ordner", " folder") : T(" Ordnern", " folders"));
}
const char *kern_groesse_satz(arena *a, groesse g)
{
    const char *t = VERB(a, g.Gekappt ? T("mindestens", "at least") : T("etwa", "about"), " ", kern_groesse_text(a, g.Bytes),
                         dateien_ordner(a, g));
    if (g.Gekappt) t = VERB(a, t, T(" (große Ordner nicht ganz durchgezählt)", " (large folders not fully counted)"));
    return t;
}
const char *kern_freigeraeumt_text(arena *a, groesse g)
{
    return VERB(a, T("Freigeräumt: ", "Freed: "), g.Gekappt ? T("mindestens ", "at least ") : "", kern_groesse_text(a, g.Bytes),
                dateien_ordner(a, g));
}

/* -------------------------------------------------------------
 * Ausführen (Jailbreak-Tools zuletzt). weiter() wird gefragt, wenn
 * ShadowMount nicht sauber angehalten werden konnte; true = trotzdem löschen.
 * ------------------------------------------------------------- */
/* NEU 1.0.6 (da_Chris86 28.10.2026): Kachel über Sonys Deinstallations-Dienst entfernen - wie das PS5-Menü, damit
 * kein Eintrag im Menü stehen bleibt. 1 = Sony hat sie entfernt (App-Ordner ist weg); 0 = nicht (*grund sagt warum).
 * Sony arbeitet nach dem Auftrag im Hintergrund weiter - darum wird gewartet, bis der App-Ordner weg ist (NEU 1.1: höchstens 5 Minuten, bis 1.0.10 60 s). */
static const char *antwort_grund_text(arena *a, antwort r) { const char *t = r.text ? r.text : ""; return a_kopie(a, strlen(t) > 4 ? t + 4 : t); }
/* NEU 1.0.7 (Codex-Prüfung 69, QR-Rückmeldung): Fehlercodes direkt aus der Antwort der Zugriffsschicht bzw. Sonys nehmen - dort stehen
 * keine Namen und Pfade ("550 Sony 0x80990001", "550 Permission denied"). Der Schritt kommt aus RM_HINWEIS (wer gerade fragt). */
static void rm_zeile_mit(kern *k, const char *t, const char *hinweis);
static const char *antwort_grund_rm(kern *k, arena *a, antwort r) { if (r.art & ANTW_ANDERS) k->ANDERS = true;   /* NEU 2.1, gilt bis zum nächsten Eintrag */
    if (k->RM_ERFASSEN && r.code >= 400) rm_zeile_mit(k, r.text, k->RM_HINWEIS); return antwort_grund_text(a, r); }
#define antwort_grund(a, r) antwort_grund_rm(k, (a), (r))
/* NEU 1.0.7 (QR-Rückmeldung): Schritt "sony" nur während dieses Aufrufs */
/* NEU 1.1 (Schritt 5): *art = was Sonys Antwort sicher sagt (zugriff.h ANTW_...), 0 = nichts davon. Darf NULL sein. */
static int sony_entfernen_innen(kern *k, const char *ordner, const char *id, const char **grund, unsigned *art);
static int sony_entfernen(kern *k, const char *ordner, const char *id, const char **grund, unsigned *art)
{ unsigned x = 0; k->RM_HINWEIS = "sony"; int r = sony_entfernen_innen(k, ordner, id, grund, &x); k->RM_HINWEIS = NULL; if (art) *art = x; return r; }
/* NEU 1.8 (da_Chris86 10.12.2026, #1498 und #1277): ist der Ordner leer (nur er selbst, nichts darin)? false auch, wenn es ihn nicht gibt
 * oder er sich nicht ganz lesen ließ - dann bleibt alles wie bisher */
static bool ordner_leer(kern *k, const char *p)
{
    volatile groesse g = {0};
    volatile bool fehl = false;
    LISTE_AUF(k->S);
    VERSUCHE { g = baum_groesse(k->S, li_t, p, jetzt() + 5, NULL, NULL, NULL); } FANGE { LISTE_ZU(); if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehl = true; } ENDE_VERSUCHE;
    if (!fehl) LISTE_ZU();
    return !fehl && !g.Gekappt && !g.Lesefehler && g.Ordner == 1 && g.Dateien == 0;
}
static int sony_entfernen_innen(kern *k, const char *ordner, const char *id, const char **grund, unsigned *art)
{
    k->SonyAbgelehnt = false; k->SonyLeerStehen = false;
    antwort r = s_befehl(k->S, BEF_UNINSTALL_FRAGE, id);
    *art = r.art;
    if (r.code == 451) { *grund = antwort_grund(A, r); return 3; }   /* NEU 1.0.7: Einbindung unklar - unverändert lassen */
    if (r.code != 200) { *grund = antwort_grund(A, r); return 0; }
    /* NEU 1.8 (#1498, #1277): war der Spielordner schon VOR dem Auftrag leer (Spieldaten fehlen, z. B. von Kraken Mount oder ps4mount
     * eingebunden und gerade nicht eingehängt), trägt Sony die Kachel aus, lässt den leeren Ordner aber stehen - bis 1.7 wartete PS5 Cleanup
     * dann 5 Minuten je Spiel ("Sony löscht noch im Hintergrund") und ließ den Rest stehen (#1498: 18 Spiele, 90 Minuten). Vorher messen:
     * nur ein Ordner, der schon leer war, gilt später als "Sony ist fertig" - bei einem vollen Ordner löscht Sony wirklich noch. */
    bool leer_vorher = ordner_leer(k, ordner);
    r = s_befehl(k->S, BEF_UNINSTALL, ordner);
    *art = r.art;
    /* NEU 1.0.7 (da_Chris86 01.11.2026, Reste ohne Kachel): Sony führt die Kennung nicht im Menü und app.db kennt sie auch nicht -
     * es gibt keine Kachel, die stehen bleiben könnte: 4 = die Dateien darf der Ablauf selbst löschen (bis 1.0.7: 60 s gewartet,
     * dann fälschlich "Sony löscht noch" - und nichts gelöscht) */
    if (r.code == 226) { if (r.art & ANTW_DB_AUSGETRAGEN) k->AUS_KACHELDB++; *grund = antwort_grund(A, r); return 4; }   /* AUS_KACHELDB: NEU 1.3 (Codex-Prüfung 459) */
    if (r.code == 451) { *grund = antwort_grund(A, r); return 3; }
    k->SonyAbgelehnt = r.code == 553;   /* NEU 1.0.10 (Codex-Prüfung 171, 1): nur eine ausdrückliche Ablehnung des ersten Auftrags */
    if (r.code != 200) { *grund = VERB(A, T("Entfernung unvollständig – ", "Removal incomplete – "), antwort_grund(A, r)); return 0; }   /* 01.11.2026: den Grund nennt die Plattform selbst */
    double start = jetzt(), bis = start + (k->SONY_WARTEN_S > 0 ? k->SONY_WARTEN_S : 300);   /* NEU 1.1: bis 5 Minuten (bis 1.0.10: 60 s) */
    /* NEU 1.8 (#1498): Sony hat angenommen (200 = die Kachel ist nicht mehr eingetragen). War der Ordner vorher leer und ist er nach 20 s
     * (im Test nach 1 s) immer noch da und leer, löscht Sony nichts mehr - die Kachel ist weg, den leeren Ordner löscht der Ablauf selbst
     * (danach wie jeder über Sony entfernte Eintrag: die restlichen Pfade mit denselben Schutzprüfungen) */
    double leer_s = k->SONY_WARTEN_S > 0 && k->SONY_WARTEN_S < 30 ? 1 : 20;   /* Prüfung 656 B1: kern_neu setzt 300 - nur kurze Testwerte sind "Test" */
    while (s_existiert(k->S, ordner)) {
        if (leer_vorher && jetzt() - start >= leer_s && ordner_leer(k, ordner)) {
            melde(k, VERB(A, TP("    Sony hat die Kachel ", "    Sony removed the tile "), id, TP(" ausgetragen, den leeren Spielordner aber stehen lassen – nicht länger gewartet",
                                                                                         " but left the empty game folder – no longer waiting")));
            k->SonyLeerStehen = true;
            return 1;
        }
        /* Codex-Prüfung 32: dann NICHT selbst weiterlöschen (Sony arbeitet evtl. noch - Wettlauf) */
        if (jetzt() > bis) { *grund = T("Sony löscht nach 5 Minuten noch im Hintergrund – der Rest bleibt vorerst stehen, später nochmal nachschauen", "Sony is still deleting in the background after 5 minutes – the rest stays for now, scan again later"); return 2; }
        warte(k, 500);
    }
    return 1;
}
/* NEU 1.0.6 (Codex-Prüfung 32): dieselben Schutzprüfungen wie loeschen(), ohne etwas zu verändern und ohne Meldung -
 * vor Sonys Deinstallation (Sony löscht den ganzen App-Ordner, darum muss vorher feststehen, dass loeschen() ihn auch dürfte).
 * NEU 1.1: genau dieselben Funktionen wie loeschen() (pruefung_vorab, pruefung_ort), nicht mehr eine Abschrift. */
static bool schutz_vorab(kern *k, const char *p)
{
    if (!pruefung_vorab(k, p, false)) return false;
    volatile int z = PR_NEIN;
    LISTE_AUF(k->S);
    VERSUCHE { z = pruefung_ort(k, p, false); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return z != PR_NEIN;   /* gibt es nicht, ist eine Verknüpfung (nur sie) oder ohne Geschütztes: dürfte gelöscht werden */
}
/* NEU 1.0.6 (Codex-Prüfung 32/33): Ändert sich ein Ordner noch (Sony löscht gerade)? Kennwert über den ganzen Baum
 * (Dateien, Ordner, Bytes - höchstens 5 s Zählzeit). -1 = nicht feststellbar. */
static long long ordner_kennwert(kern *k, const char *p)
{
    volatile groesse g = {0};
    volatile bool fehl = false;
    {   /* 1.0.7: in eigenem Speicher */
        LISTE_AUF(k->S);
        VERSUCHE { g = baum_groesse(k->S, li_t, p, jetzt() + 5, NULL, NULL, NULL); } FANGE { LISTE_ZU(); if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehl = true; } ENDE_VERSUCHE;
        if (!fehl) LISTE_ZU();
    }
    if (fehl || g.Gekappt) return -1;
    return ((long long)g.Dateien * 1000003LL + g.Ordner) * 1000033LL + g.Bytes;
}
/* NEU 1.0.6 (Codex-Prüfung 33): Ordner, die Sony mit dem Spiel vermutlich mitlöscht (Update, Zusatzinhalte, deren Infos) */
static sliste sony_mit(kern *k, const eintrag *f)
{
    sliste l = {0};
    if (!f->KachelOrdner || !f->KachelId) return l;
    const char *o = f->KachelOrdner, *e = VERB(A, "/app/", f->KachelId);
    size_t lo = strlen(o), le = strlen(e);
    if (lo <= le || strcmp(o + lo - le, e) != 0) return l;
    const char *b = a_kopie_n(A, o, lo - le);               /* "/user" bzw. "/mnt/extN/user" */
    sl_add(A, &l, VERB(A, b, "/patch/", f->KachelId));
    sl_add(A, &l, VERB(A, b, "/addcont/", f->KachelId));
    sl_add(A, &l, VERB(A, "/user/appmeta/addcont/", f->KachelId));
    return l;
}
/* Codex-Prüfung 33: Sony nimmt beim Deinstallieren evtl. Update und Zusatzinhalte mit - auch die müssen gewählt und löschbar sein, und kein Teil des Spiels
 * gesperrt. false = nein (grund, wenn bekannt) */
static bool sony_teile_frei(kern *k, eintrag *f, const char *volatile *grund)
{
    if (f->Gruppe != NULL)
        for (int g = 0; g < k->Funde.n; g++) { eintrag *t = k->Funde.e[g]; if (t != f && t->Gruppe != NULL && h_gleich(t->Gruppe, f->Gruppe) && (t->Gesperrt || !t->Wahl)) {
            *grund = VERB(A, t->Text, t->Gesperrt ? T(" gehört dazu und ist gesperrt", " belongs to it and is locked") : T(" gehört dazu und ist nicht ausgewählt", " belongs to it and is not selected"));   /* NEU 1.5 (#751) */
            return false;
        } }
    sliste mit = sony_mit(k, f);
    for (int j = 0; j < mit.n; j++) {
        volatile bool frei = false;
        g_vorab_grund = NULL;
        VERSUCHE { frei = !s_existiert(k->S, mit.e[j]) || schutz_vorab(k, mit.e[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; g_vorab_grund = VERB(A, mit.e[j], T(" ließ sich nicht prüfen (", " could not be checked ("), ausn_text, ")"); } ENDE_VERSUCHE;
        if (!frei) { if (!*grund) *grund = g_vorab_grund; return false; }
    }
    return true;
}
/* Name für die Liste der Kacheln, die im Menü bleiben: Text ohne Ort und ohne Zusatz in eckigen Klammern */
static const char *geist_name(kern *k, const eintrag *f)
{
    const char *t = f->TextBasis ? f->TextBasis : f->Text;
    const char *v = kern_ort_vorsatz(f->Ort);
    if (v[0] && txt_beginnt(t, v)) t += strlen(v);
    const char *tk = T("Tool-Kachel: ", "Tool tile: ");
    if (txt_beginnt(t, tk)) t += strlen(tk);
    const char *lk = T("Leere Kachel (Schloss): ", "Empty tile (lock icon): ");
    if (txt_beginnt(t, lk)) t += strlen(lk);
    htreffer m = h_mt(A, t, "^([^()]*\\([A-Z]{4}\\d{5}\\))");   /* nur "Name (Kennung)" */
    return m.ok ? m.gr[1] : t;
}
/* Eintrag, dessen Dateien gelöscht sind, dessen Kachel aber im Menü bleibt: genau sagen, was weg ist und was nicht */
/* NEU 1.0.7 (da_Chris86 31.10.2026 23:32: "ohne Geisterkacheln, damit überhaupt kein Datenbank-Neuaufbau notwendig wird"):
 * Eine App mit Kachel wird nur entfernt, wenn Sony die Kachel nachweislich austrägt. Geht das nicht, bleibt sie VOLLSTÄNDIG
 * erhalten (keine Datei gelöscht) - dann bleibt sie startbar und lässt sich später im PS5-Menü oder mit PS5 Cleanup entfernen.
 * Bis 1.0.6 wurden die Dateien trotzdem gelöscht ("Dateien weg, Kachel bleibt") - genau so entstand die Geisterkachel von
 * PS5Upload (PSUP00001, Test 30.10.2026), die einen Datenbank-Neuaufbau nötig machte. */
/* NEU 1.0.10 (da_Chris86 12.11.2026 21:56, TabShifter TBSH00001): Sony hat das Entfernen einer gewählten Kachel abgelehnt. Ist sie eine
 * Homebrew-Kachel, die ein Programm direkt in Sonys Datenbank eingetragen hat (kein Sony-Paket - TabShifter kopiert dafür die Zeilen des
 * Payload Managers), wird sie gezielt aus Sonys Datenbank ausgetragen (zugriff.h "SITE KACHEL-DB": nur ihre eigenen Zeilen, alles oder
 * nichts über app.db und appinfo.db, vorher und nachher geprüft, nicht wenn ihr Programm gerade läuft). Für jede Kachel gleich, ohne Namen.
 * Nur wenn Sony erreichbar ist und entschieden hat (kein Zeitlimit, kein gestörter Dienst - sonst arbeitet Sony vielleicht noch daran).
 * 1 = ausgetragen, 0 = nicht (*grund um den Grund ergänzt). Im Testmodus kommt es nicht dazu (dort lehnt Sony nie ab). */
/* NEU 1.1.1 (Sicherheitsfix 17.11.2026, Rückmeldung #13 FW 13.60: 86 Einträge aus 17 Spielstand-Gruppen ausgetragen, danach scheiterte das
 * Löschen der Dateien an "Weg zum Ziel öffnen" - die Spielstände fehlen seitdem in Sonys Liste, die Dateien sind noch da). Eine Liste oder
 * Datenbank (Spielstand-Liste, Sonys Kachel-Datenbank) wird erst geändert, wenn sich der Weg zu JEDEM Pfad des Eintrags genau so öffnen
 * lässt, wie ihn das Löschen danach öffnet ("SITE ORT?" = 200: ohne Verknüpfung, keine Einbindung, jeder Ordner geprüft, Ziel ansehbar).
 * Sonst bleibt alles unverändert. In der Simulation (502 = Fassung ohne Löschen) ändert sich ohnehin nichts. */
static bool wege_geprueft(kern *k, const char *const *pfade, int n, const char **grund)
{
    for (int j = 0; j < n; j++) {
        volatile antwort r = { 550, "" };
        VERSUCHE { r = s_befehl(k->S, BEF_ORT_FRAGE, pfade[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        if (r.code == 200 || (r.code == 502 && k->simulation)) continue;
        /* NEU 1.6 (Rückmeldung #364, TabShifter: "der Weg zu /user/app/TBSH00001 ließ sich nicht sicher öffnen (No such file or directory)"):
         * ein Pfad, den es nachweislich gar nicht gibt, muss danach auch nicht gelöscht werden - er hält das Austragen nicht auf */
        {   volatile bool da = true;
            VERSUCHE { da = s_existiert(k->S, pfade[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = true; } ENDE_VERSUCHE;
            if (!da) continue; }
        *grund = VERB(A, T("der Weg zu ", "the path to "), pfade[j], T(" ließ sich nicht sicher öffnen (", " could not be opened safely ("), antwort_grund(A, r),
                      T(") – darum nichts ausgetragen", ") – so nothing was removed from the list"));
        return false;
    }
    return true;
}
static int kachel_db_weg(kern *k, const eintrag *f, const char **grund)
{
    if (!f->KachelId || f->Gesperrt || k->simulation) return 0;
    /* Codex-Prüfung 171 (1): nur wenn Sony den ersten Auftrag ausdrücklich abgelehnt hat (553) - hat Sony einen Auftrag angenommen
     * (Kachel noch eingetragen, ein weiterer abgelehnt, Zeitgrenze), arbeitet Sony vielleicht noch daran: dann nichts an der Datenbank */
    if (!k->SonyAbgelehnt) return 0;
    if (!kern_ps4_sony_eingetragen || kern_ps4_sony_eingetragen(f->KachelId) < 0) return 0;
    volatile antwort r = { 502, "" };
    VERSUCHE { r = s_befehl(k->S, BEF_KACHEL_DB_FRAGE, f->KachelId); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 502; } ENDE_VERSUCHE;
    if (r.code == 502) return 0;
    const char *wg = NULL;
    if (r.code == 200 && !wege_geprueft(k, f->Pfade.e, f->Pfade.n, &wg)) { r.code = 550; r.text = wg; }   /* NEU 1.1.1 */
    if (r.code == 200) {
        VERSUCHE { r = s_befehl(k->S, BEF_KACHEL_DB, f->KachelId); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        if (r.code == 200) { k->AUS_KACHELDB++; return 1; }
    }
    *grund = VERB(A, *grund && (*grund)[0] ? *grund : T("Sony hat abgelehnt", "Sony refused"),
                  T(" – aus Sonys Datenbank ließ sie sich auch nicht austragen: ", " – it could not be removed from Sony's database either: "), h_r(A, antwort_grund(A, r), " - nichts geändert$", ""));
    return 0;
}
/* nach dem Austragen aus Sonys Datenbank: liegt das Programm der Kachel noch da (ein Eintrag unter ihr, nicht mit gelöscht), kann es sie beim
 * nächsten Start neu anlegen (TabShifter tut das bei jedem Start) - darauf hinweisen */
static void kachel_db_hinweis(kern *k, const eintrag *f)
{
    for (int i = 0; i < k->Funde.n; i++) {
        const eintrag *g = k->Funde.e[i];
        if (g == f || (g->ToolKachel != f && g->Begleit != f) || g->Wahl || g->Erkannt || g->MitApp == 2) continue;   /* Erkannt: Daten, kein Programm; 1.7: MitApp 2 (Update, Zusatzinhalt, ps4mount-Daten) auch nicht */
        melde(k, VERB(A, TP("    HINWEIS: Das Programm dieser Kachel liegt noch da (", "    NOTE: the program of this tile is still there ("), g->Text,
                      TP(") – startet es wieder, kann es die Kachel neu anlegen. Dann auch das Programm löschen.", ") – if it starts again it may create the tile again. Then delete the program too.")));
        return;
    }
}
/* NEU 1.1 (Schritt 5.3): EIN Weg für den Kachel-Auftrag an Sony samt Auswertung - bis 1.0.10 stand er zweimal da (Kachel ohne App-Ordner,
 * Kachel mit App-Ordner). Ergebnis: SA_WEG = Sony hat die Kachel ausgetragen, oder - nach Sonys ausdrücklicher Ablehnung - sie wurde aus
 * Sonys Datenbank ausgetragen (*db = true, kachel_db_weg); SA_OHNE_KACHEL = keine Kachel im Menü, die Reste löscht der Ablauf selbst;
 * SA_LAEUFT = Sony löscht nach 5 Minuten noch; SA_UNKLAR = Einbindung unklar, nichts anfassen; SA_NEIN = nicht ausgetragen.
 * *grund und *art (zugriff.h ANTW_...) sagen jeweils, was Sony geantwortet hat. Was der Aufrufer daraus macht, entscheidet er selbst. */
enum { SA_NEIN, SA_WEG, SA_OHNE_KACHEL, SA_LAEUFT, SA_UNKLAR };
static bool pfad_gewaehlt(const eintrag *f, const char *p) { for (int i = 0; i < f->Pfade.n; i++) if (!strcmp(f->Pfade.e[i], p)) return true; return false; }   /* NEU 2.1 (F-108) */
static int sony_kachel_auftrag(kern *k, const eintrag *f, const char *ordner, const char **grund, unsigned *art, bool *db)
{
    const char *g = ""; volatile int r = 0; unsigned x = 0;
    *db = false;
    /* NEU 2.1 (F-108, #2402 und #1443): der Nutzer hat genau diesen Spielordner gewählt - dann darf darin noch etwas liegen (plattform_ps5.c) */
    zugriff_sony_ordner_gewaehlt = f->KachelOrdner && pfad_gewaehlt(f, f->KachelOrdner);
    VERSUCHE { r = sony_entfernen(k, ordner, f->KachelId, &g, &x); }
    FANGE { zugriff_sony_ordner_gewaehlt = false; k->RM_HINWEIS = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = 0; g = ausn_text; } ENDE_VERSUCHE;
    zugriff_sony_ordner_gewaehlt = false;
    int e;
    if (r == 1) e = SA_WEG;
    else if (r == 4) e = SA_OHNE_KACHEL;
    else if (r == 2) e = SA_LAEUFT;
    else if (r == 3) e = SA_UNKLAR;
    else if (kachel_db_weg(k, f, &g)) { e = SA_WEG; *db = true; }   /* NEU 1.0.10: nur nach Sonys ausdrücklicher Ablehnung (k->SonyAbgelehnt) */
    else e = SA_NEIN;
    *grund = g; *art = x;
    return e;
}
static bool kachel_bleibt(kern *k, const eintrag *f, const char *grund, unsigned art, mtab *spielBleibt)
{
    if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, spielBleibt, f->Gruppe, (void *)1);   /* Update/Zusatzinhalt bleiben dann auch */
    const char *g = grund && grund[0] ? grund : T("die Kachel ließ sich nicht sicher über Sony austragen", "the tile could not be removed safely via Sony");
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:40, PS5Upload Minion): hat Sony den Auftrag angenommen, kann Sony die App noch im Hintergrund
     * entfernen (die Dateien waren Minuten später weg, die Kachel blieb) - dann stimmt "bleibt vollständig erhalten" nicht */
    bool angenommen = (art & ANTW_ANGENOMMEN) != 0;   /* NEU 1.1 (Schritt 5): aus der Antwort, nicht mehr aus dem Text */
    /* NEU 1.0.10 (PS5-Löschtest da_Chris86 12.11.2026 12:46, TabShifter TBSH00001): Sony lehnte ab (0x80F50005), hatte die App-Ordner aber
     * schon entfernt - die Kachel blieb in Sonys Liste. Dann stimmt "bleibt vollständig erhalten" nicht: nachsehen und ehrlich sagen. */
    /* da_Chris86 14.11.2026 15:51: hat die Plattform vor dem Scheitern schon etwas veraendert (Einbindung geloest, Sonys Liste repariert),
     * ist der Eintrag nicht "unveraendert" - ehrlich TEILWEISE melden, der Grund nennt, was veraendert wurde */
    if (art & ANTW_VERAENDERT) {   /* NEU 1.1 (Schritt 5): aus der Antwort, nicht mehr aus dem Text */
        melde(k, VERB(A, TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), f->Text, "   (", grund, TP(" – die Kachel bleibt)", " – the tile stays)")));
        sl_add(A, &k->GEISTER, geist_name(k, f));   /* NEU 1.1: die Kachel bleibt im Menü - am Ende mit aufführen */
        return true;
    }
    bool ordner_weg = false;
    for (int i = 0; i < f->PfadeBasis.n && !k->simulation; i++) {
        const char *p = f->PfadeBasis.e[i];
        if (txt_beginnt(p, "/user/app/") && !s_existiert(k->S, p)) ordner_weg = true;
    }
    /* NEU 1.1 (Bestandsaufnahme 14.11.2026): die Zeile sagte "TEILWEISE", gezählt und am Ende aufgeführt wurde der Eintrag aber als
     * "unverändert". Jetzt zählt er als TEILWEISE (Rückgabe true) und steht bei den Kacheln, die im Menü bleiben. Der Grund sagt nicht
     * mehr "Sony hat dabei die App-Ordner gelöscht" - war der App-Ordner schon vor dem Auftrag weg, wurde Sony gar nicht beauftragt. */
    if (ordner_weg) {
        melde(k, VERB(A, TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), f->Text, "   (", g,
                      TP(" – die App-Ordner sind nicht mehr da, die Kachel steht aber noch in Sonys Liste: Sie bleibt im Menü, ohne Inhalt."
                        " PS5 Cleanup hat selbst nichts gelöscht; ihre Daten bleiben, damit nichts verloren geht)",
                        " – the app folders are gone, but the tile is still in Sony's list: it stays in the menu, without content."
                        " PS5 Cleanup deleted nothing itself; its data stays so nothing is lost)")));
        sl_add(A, &k->GEISTER, geist_name(k, f));
        return true;
    }
    if (angenommen) k->UNV_ANGEN++;   /* NEU 2.1 (Prüfung 814 P3-2): Sony kann die App noch entfernen - dann sagt das Ende nie "nichts gelöscht, lösche noch einmal" */
    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", g,
                  angenommen ? TP(" – PS5 Cleanup hat selbst nichts gelöscht; Sony kann die App aber noch im Hintergrund entfernen – nach einem Neustart nochmal nachschauen)",
                                 " – PS5 Cleanup deleted nothing itself; Sony may still remove the app in the background – check again after a restart)")
                             : TP(" – die App bleibt vollständig erhalten, es wurde nichts gelöscht)", " – the app stays complete, nothing was deleted)")));
    sl_add(A, &k->UNVERAENDERT, f->Text);
    return false;
}
static void teilweise_melden(kern *k, const eintrag *f, const sliste *geloescht, const char *uebrig, const char *grund)
{
    melde(k, VERB(A, k->simulation ? TP("  würde TEILWEISE entfernt   ", "  would be PARTLY removed   ") : TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), f->Text));
    for (int j = 0; j < geloescht->n; j++)
        melde(k, VERB(A, k->simulation ? TP("      würde gelöscht: ", "      would be deleted: ") : TP("      gelöscht: ", "      deleted: "), geloescht->e[j]));
    melde(k, VERB(A, TP("      übrig: ", "      left: "), uebrig, " – ", grund));
}

/* Betrifft der Eintrag ShadowMount (Kachel, Spiel, M.2/USB, Abbild, ShadowMounts Ordner)? NEU 1.1.1 als eigene Prüfung (vorher in
 * kern_fuehre_loeschung) - gilt für das Anhalten UND dafür, was bei nicht sicher angehaltenem ShadowMount unverändert bleibt. */
static bool sm_betroffen(const eintrag *f)
{
    if (f->Quelle[0] || f->Ort != ORT_INTERN || f->Kachel) return true;   /* 1.0.6: statt Bereich 7 der Ort (M.2, USB, USB-Stick) */
    for (int j = 0; j < f->Pfade.n; j++) if (h_like(f->Pfade.e[j], SM_ORDNER "*") || h_gleich(f->Pfade.e[j], "/user/data")
                                             || h_m(f->Pfade.e[j], "(?i)\\.(" ABBILD_ENDUNGEN ")$")) return true;   /* Codex-Prüfung 28: Spiel-Abbilder */
    return false;
}
/* NEU 1.4 (Rückmeldung #260, da_Chris86 27.11.2026: "es soll löschen"): ShadowMount läuft sicher nicht, die Spiele hat ein anderes Programm
 * (Kraken Mount) eingebunden. Dann bleibt nicht mehr alles, was ShadowMount betrifft, sondern nur, was gerade eingebunden ist: ein Eintrag
 * ist frei, wenn keiner seiner Pfade (und nicht sein Spielordner) Quelle einer Einbindung ist oder einen Einhängepunkt enthält, sein
 * Kachel-Ordner kein Einhängepunkt ist und er kein Spiel-Abbild enthält (ein über ein Laufwerks-Gerät eingebundenes Abbild steht nicht mit
 * seinem Pfad in der Einhängeliste - Abbilder bleiben darum wie bisher). Ist etwas nicht feststellbar: nicht frei (wie bisher). */
/* Codex-Prüfung 561 (2): ein Spiel-Abbild IN einem Ordner des Eintrags (über ein Laufwerks-Gerät eingebunden, steht nicht mit Pfad in der
 * Einhängeliste) - true = Abbild gefunden oder nicht prüfbar. Je Ordner eigener Speicher wie baum_hat_geschuetztes. */
static bool abbild_im_ordner(kern *k, const char *d, int tiefe);
static bool abbild_ebene(kern *k, const char *d, int tiefe)
{
    dliste *volatile l = NULL;
    volatile bool fehl = false;
    const int ausgelassen = k->S->ausgelassen;
    VERSUCHE { l = s_liste(k->S, d, true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehl = true; } ENDE_VERSUCHE;
    if (fehl || l == NULL || k->S->ausgelassen != ausgelassen) return true;
    for (int i = 0; i < l->n; i++) {
        const char *c = VERB(k->S->a, d, "/", l->e[i].name);
        if (h_m(c, "(?i)\\.(" ABBILD_ENDUNGEN ")$")) return true;
        if (l->e[i].ist_ordner && !l->e[i].ist_link && abbild_im_ordner(k, c, tiefe + 1)) return true;
    }
    return false;
}
static bool abbild_im_ordner(kern *k, const char *d, int tiefe)
{
    if (tiefe > 64) return true;
    volatile bool r = true;
    LISTE_AUF(k->S);
    VERSUCHE { r = abbild_ebene(k, d, tiefe); } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return r;
}
static int pfad_ist_ordner(kern *k, const char *p)   /* 1 = echter Ordner, 0 = Datei, Verknüpfung oder fehlt */
{
    volatile int r = 0;
    LISTE_AUF(k->S);
    VERSUCHE {
        dliste *el = s_liste(k->S, h_eltern(A, p), true);
        if (el) { const char *b = h_blatt(A, p); for (int i = 0; i < el->n; i++) if (strcmp(el->e[i].name, b) == 0) { r = (el->e[i].ist_ordner && !el->e[i].ist_link) ? 1 : 0; break; } }
    } FANGE { LISTE_ZU(); WEITERWERFEN(); } ENDE_VERSUCHE;
    LISTE_ZU();
    return r;
}
/* NEU 2.1 (F-134, Prüfung 816 Frage 8): ShadowMount bindet Ordner und Spiel-Abbilder ein. Eine einzelne Datei auf M.2, USB-Laufwerk oder erweitertem Speicher, die kein Abbild ist
 * (Protokoll, ELF, PKG ...), hat damit nichts zu tun - bis 2.0 blieb auch sie stehen, wenn ShadowMount sein Ende nicht bestätigte. Ein Abbild, das ShadowMount gerade packt
 * ("Spiel.exfat.gc-compress.tmp"), zählt als Abbild. Lässt sich etwas nicht feststellen: nein (wie bisher).
 * Prüfung 817 P2-1: eine PKG, aus der Kraken Mount oder TITAN CORE ein Spiel startet (KrakenId), ist keine lose Datei; und was laut Einbindungs-Liste gerade
 * benutzt wird, bleibt auch hier */
static bool sm_nur_einzeldateien(kern *k, const eintrag *f)
{
    if (f->KachelId || f->Kachel || f->KrakenId || f->Quelle[0] || f->Pfade.n == 0) return false;
    for (int j = 0; j < f->Pfade.n; j++) {
        const char *p = f->Pfade.e[j];
        if (!txt_beginnt(p, "/mnt/") || h_m(p, "(?i)\\.(" ABBILD_ENDUNGEN ")(\\.|$)")) return false;
        volatile bool ordner = true;
        VERSUCHE { ordner = pfad_ist_ordner(k, p) == 1; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ordner = true; } ENDE_VERSUCHE;
        if (ordner) return false;
        if (zugriff_quelle_eingebunden) {
            const char *wo = NULL; volatile int r = -1;
            VERSUCHE { r = zugriff_quelle_eingebunden(A, p, &wo); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
            if (r != 0) return false;
        }
    }
    return true;
}
static bool sm_eintrag_frei(kern *k, const eintrag *f)
{
    if (sm_nur_einzeldateien(k, f)) return true;
    if (!k->SM_SICHER_AUS || zugriff_quelle_eingebunden == NULL) return false;
    /* NEU 2.1 (F-129, #3253): bis 2.0 blieb hier alles auf M.2, USB-Laufwerk und erweitertem Speicher stehen, auch ganz normal installierte Spiele, die niemand eingebunden
     * hatte. Es gelten dieselben Prüfungen wie intern: nichts davon eingebunden, kein Spiel-Abbild darin */
    sliste p = {0};
    for (int j = 0; j < f->Pfade.n; j++) sl_add(A, &p, f->Pfade.e[j]);
    if (f->Quelle[0] == '/') sl_add(A, &p, f->Quelle);
    /* Codex-Prüfung 562 (1): Sonys Deinstallation nimmt Update und Zusatzinhalte der Kennung mit - auch sie dürfen nicht eingebunden sein */
    if (f->KachelId) { sl_add(A, &p, VERB(A, "/user/app/", f->KachelId)); sl_add(A, &p, VERB(A, "/user/patch/", f->KachelId)); sl_add(A, &p, VERB(A, "/user/addcont/", f->KachelId)); }
    for (int j = 0; j < p.n; j++) {
        if (h_m(p.e[j], "(?i)\\.(" ABBILD_ENDUNGEN ")$") || h_like(p.e[j], SM_ORDNER "*") || h_gleich(p.e[j], "/user/data")) return false;
        const char *wo = NULL;
        volatile int r = -1;
        VERSUCHE { r = zugriff_quelle_eingebunden(A, p.e[j], &wo); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = -1; } ENDE_VERSUCHE;
        if (r != 0) return false;
        volatile bool abbild = true;   /* Codex-Prüfung 561 (2): Abbilder auch IN den Ordnern des Eintrags */
        VERSUCHE { abbild = pfad_ist_ordner(k, p.e[j]) == 1 && abbild_im_ordner(k, p.e[j], 0); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); abbild = true; } ENDE_VERSUCHE;
        if (abbild) return false;
    }
    if (f->KachelId) {
        if (!zugriff_einbindung) return false;
        const char *fs = NULL, *q = NULL;
        volatile int m = -1;
        VERSUCHE { m = zugriff_einbindung(A, f->KachelId, &fs, &q); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); m = -1; } ENDE_VERSUCHE;
        if (m != 0) return false;
    }
    return true;
}
/* 1.1.1 (Rückmeldung #9: "ShadowMount wurde mitgelöscht", obwohl nichts gelöscht war): bekommt nur noch die Einträge, die dieser Lauf
 * wirklich gelöscht hat (k->GELOESCHT) - nie mehr die Auswahl */
static const char *sm_schlusstext(kern *k, const pliste *gewaehlt)
{
    bool smDatenWeg = false, kachelnWeg = false;
    for (int i = 0; i < gewaehlt->n; i++) {
        eintrag *f = gewaehlt->e[i];
        for (int j = 0; j < f->Pfade.n; j++) if (h_gleich(f->Pfade.e[j], SM_ORDNER) || h_gleich(f->Pfade.e[j], "/user/data")) smDatenWeg = true;
        if (f->Quelle[0]) kachelnWeg = true;
    }
    if (smDatenWeg) return T("ShadowMount wurde mitgelöscht – richte es neu ein, dann erscheinen seine Spiele wieder als Kacheln.", "ShadowMount was deleted too – set it up again and its games will show up as tiles again.");   /* 1.8 (PS5-Test 13.12.2026): nicht nur M.2 */
    if (k->PROG_BEENDET) return T("Programme im Hintergrund wurden beendet – was du davon brauchst, neu laden. Empfohlen: die PS5 neu starten.", "Background programs were closed – load again what you still need. Recommended: restart the PS5.");   /* da_Chris86 14.11.2026 11:00 */
    if (k->SM_ANGEHALTEN) return T("ShadowMount wurde angehalten – zum Weiterspielen einfach neu laden.", "ShadowMount was stopped – just load it again to keep playing.");
    if (kachelnWeg) return T("Die Spiele auf der Platte erscheinen wieder als Kacheln, sobald ShadowMount läuft.", "The games on the SSD/M.2 will show up as tiles again once ShadowMount is running.");
    return "";
}

/* NEU 1.0.7 (da_Chris86 01.11.2026 17:31 "Neuaufbau der Datenbank ist inakzeptabel", 18:11 "alles in einem sauberen Rutsch";
 * PS5-Tests 01.11.2026 17:53-18:24): Bilder/Videos nur über Sonys Löschdienst (wie "Löschen" in der Mediengalerie), Spielstände nur
 * zusammen mit ihrem Eintrag in Sonys Spielstand-Liste. Bis 1.0.6 wurden nur die Dateien gelöscht - Mediengalerie und
 * Spielstand-Liste zeigten danach leere Einträge, bis die Datenbank neu aufgebaut wurde (der Neuaufbau löscht PS4-FPKG-Spiele). */
static void medien_sammeln(kern *k, const char *p, int tiefe, sliste *aus, sliste *fremd)
{
    if (tiefe > 2) { sl_add(A, fremd, p); return; }   /* tiefer legt die PS5 keine Aufnahmen ab (Prüfung 01.11.2026: nicht still übergehen) */
    dliste *l = s_liste(k->S, p, true);
    if (!l) return;
    for (int i = 0; i < l->n; i++) {
        const datei *d = &l->e[i];
        if (!strcmp(d->name, ".") || !strcmp(d->name, "..") || d->ist_link) continue;   /* Verknüpfungen nie an Sony (löscht danach der Ablauf selbst) */
        const char *c = VERB(A, p, "/", d->name);
        if (d->ist_ordner) medien_sammeln(k, c, tiefe + 1, aus, fremd);
        else if (zugriff_medium_pfad(c)) sl_add(A, aus, c);
        else if (!h_m(d->name, "(?i)\\.(meta|dat|ext)$")) sl_add(A, fremd, c);   /* unbekannte Datei - nie selbst löschen; Begleitdateien (1.3: auch .ext) bleiben für den Ablauf */
    }
}
/* true = die Ordner sind weg oder ändern sich nicht mehr (Sony räumt nach dem Löschen noch kurz auf), false = nach "sekunden" noch in Bewegung */
static bool warten_bis_ruhig(kern *k, const sliste *pfade, double sekunden)
{
    double bis = jetzt() + sekunden;
    long long vorher = -2; int gleich = 0;
    for (;;) {
        bool alle = true, unklar = false; long long w = 0;
        for (int j = 0; j < pfade->n; j++) if (s_existiert(k->S, pfade->e[j])) { alle = false; long long kw = ordner_kennwert(k, pfade->e[j]); if (kw < 0) unklar = true; w = w * 131 + kw; }
        if (alle) return true;
        if (!unklar && w == vorher) { if (++gleich >= 2) return true; } else gleich = 0;
        vorher = unklar ? -2 : w;
        if (jetzt() > bis) return false;
        warte(k, 1000);
    }
}
/* Aufnahmen eines Spiels über Sonys Löschdienst. 1 = alle Bilder/Videos von Sony gelöscht (*n Stück; was danach noch da ist -
 * Vorschaubilder ohne Aufnahme, leere Ordner - löscht der Ablauf selbst), 0 = nichts gelöscht, 2 = nur ein Teil. *grund: warum. */
/* NEU 1.0.7 (QR-Rückmeldung): Schritt "med" nur während dieses Aufrufs */
static int medien_ueber_sony_innen(kern *k, const eintrag *f, const char **grund, volatile int *n);
static int medien_ueber_sony(kern *k, const eintrag *f, const char **grund, volatile int *n)
{ k->RM_HINWEIS = "med"; int r = medien_ueber_sony_innen(k, f, grund, n); k->RM_HINWEIS = NULL; return r; }
static int medien_ueber_sony_innen(kern *k, const eintrag *f, const char **grund, volatile int *n)
{
    *n = 0;
    if (!k->MEDIEN) {
        if (k->MEDIEN_GRUND && *k->MEDIEN_GRUND) { *grund = k->MEDIEN_GRUND; return 0; }   /* NEU 1.9: der echte Grund (z. B. App nicht offen) */
        *grund = T("Bilder und Videos löscht PS5 Cleanup nur über Sonys Löschdienst (wie die Mediengalerie) – den gibt es nur in PS5 Cleanup auf der PS5; sonst blieben leere Einträge in der Mediengalerie",
                   "PS5 Cleanup deletes screenshots and videos only via Sony's delete service (like the Media Gallery) – only PS5 Cleanup on the PS5 has it; otherwise empty entries would remain in the Media Gallery");
        return 0;
    }
    /* Prüfung 01.11.2026: vorher dieselben Schutzprüfungen wie beim eigenen Löschen - sonst löschte Sony die Aufnahmen, der Rest bliebe
     * wegen der Schutzprüfung halb stehen */
    for (int j = 0; j < f->Pfade.n; j++) {
        volatile bool frei = false;
        VERSUCHE { frei = schutz_vorab(k, f->Pfade.e[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;
        if (!frei) { *grund = VERB(A, T("die Schutzprüfung lässt das Löschen nicht zu: ", "the protection check does not allow deleting: "), f->Pfade.e[j]); return 0; }
    }
    sliste m = {0}, fremd = {0};
    for (int j = 0; j < f->Pfade.n; j++)
        if (h_m(f->Pfade.e[j], "^/user/av_contents/(photo|video)/") && s_existiert(k->S, f->Pfade.e[j])) {
            /* NEU 2.0 (B5/B10): eine einzelne Aufnahme steht als Datei im Eintrag (Begleitdateien daneben) - direkt an Sony; Ordner wie bisher */
            const char *bl = strrchr(f->Pfade.e[j], '/');
            if (bl && strchr(bl, '.')) { if (zugriff_medium_pfad(f->Pfade.e[j])) sl_add(A, &m, f->Pfade.e[j]); }
            else medien_sammeln(k, f->Pfade.e[j], 0, &m, &fremd);
        }
    if (fremd.n > 0) {
        *grund = VERB(A, T("unbekannte Datei im Aufnahme-Ordner (Sony kann sie nicht zuordnen) – darum bleibt alles: ", "unknown file in the capture folder (Sony cannot assign it) – so everything stays: "), fremd.e[0]);
        return 0;
    }
    for (int i = 0; i < m.n; i++) {                       /* erst alle prüfen, dann löschen */
        antwort r = s_befehl(k->S, BEF_MEDIUM_FRAGE, m.e[i]);
        if (r.code != 200) { *grund = VERB(A, h_blatt(A, m.e[i]), ": ", antwort_grund(A, r)); return 0; }
    }
    /* NEU 1.5 (Rückmeldung #796, 1.4: 313 von 326 Aufnahmen gelöscht, bei einer war Sony nach 30 s noch nicht fertig - die übrigen 12
     * wurden gar nicht mehr versucht): eine langsame (551, Sony hat angenommen) oder abgelehnte Aufnahme hält die übrigen nicht mehr auf.
     * Jede Aufnahme geht einzeln über Sonys Dienst - wie in der Mediengalerie. Die langsamen werden am Schluss noch einmal geprüft. */
    sliste langsam = {0}; const char *volatile g_ab = NULL; const char *volatile g_la = NULL;
    VERSUCHE {   /* Codex 605 (P2): eine Ausnahme nach einem angenommenen Auftrag darf nicht als "nichts gelöscht" enden */
    for (int i = 0; i < m.n; i++) {
        if (!s_existiert(k->S, m.e[i])) continue;
        antwort r = s_befehl(k->S, BEF_MEDIUM, m.e[i]);
        if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "Mediengalerie: %s -> %d %s", m.e[i], r.code, r.text ? r.text : ""));
        if (r.code == 551) { sl_add(A, &langsam, m.e[i]); if (!g_la) g_la = VERB(A, h_blatt(A, m.e[i]), ": ", antwort_grund(A, r)); continue; }   /* Sony evtl. noch dabei */
        if (r.code != 200) { if (!g_ab) g_ab = VERB(A, h_blatt(A, m.e[i]), ": ", antwort_grund(A, r)); continue; }
        (*n)++;
    }
    if (langsam.n > 0) {   /* NEU 1.5 (#796): Sony löscht evtl. noch - bis zu 30 s (Tests: SONY_WARTEN_S) auf die langsamen warten */
        double bis = jetzt() + (k->SONY_WARTEN_S > 0 && k->SONY_WARTEN_S < 30 ? k->SONY_WARTEN_S : 30);
        for (;;) {
            int offen = 0;
            for (int i = 0; i < langsam.n; i++) if (langsam.e[i] && s_existiert(k->S, langsam.e[i])) offen++; else if (langsam.e[i]) { langsam.e[i] = NULL; (*n)++; }
            if (!offen || jetzt() > bis) { if (!offen) g_la = NULL; break; }
            warte(k, 1000);
        }
    }
    } FANGE {
        if (ausn_art == AUSN_ABBRUCH || (!*n && !g_la)) WEITERWERFEN();   /* wie bisher, solange nichts angenommen oder gelöscht ist */
        *grund = g_la ? g_la : T("Lesefehler beim Löschen der Aufnahmen – ein Teil ist schon gelöscht", "read error while deleting the captures – part is already deleted");
        return 2;
    } ENDE_VERSUCHE;
    if (g_ab || g_la) { *grund = g_ab ? g_ab : g_la; return (*n || g_la) ? 2 : 0; }   /* 2: ein Teil gelöscht bzw. Sony evtl. noch dabei */
    /* Selbstprüfung 27.12.2026 (K3): eine einzelne Aufnahme (B5/B10) wartet nur, bis ihre an Sony gegebenen Dateien weg sind - nicht auf Ruhe in
     * allen Pfaden (Begleitdateien, Vorschaubilder löscht danach der Ablauf selbst). Sonst kostete jede Aufnahme >= 2 s, "Alles bereinigen" mit
     * 1.775 Aufnahmen über eine Stunde; 1.9 wartete einmal je Spiel. Ordner-Einträge wie bisher. */
    if (*n && !warten_bis_ruhig(k, f->AufnSpiel ? &m : &f->Pfade, 15)) {
        *grund = T("Sony räumt nach dem Löschen noch auf – der Rest (Ordner, Vorschaubilder) bleibt vorerst, später nochmal nachschauen",
                   "Sony is still tidying up after deleting – the rest (folders, thumbnails) stays for now, scan again later");
        return 2;
    }
    return 1;
}
/* Spielstand: erst die Einträge in Sonys Spielstand-Liste austragen (vorher gesichert), die Dateien löscht danach der Ablauf.
 * 1 = ausgetragen, 0 = nichts geändert (*grund). Vorher müssen alle Pfade löschbar sein - sonst wären die Einträge weg, die Dateien
 * aber nicht löschbar. */
/* NEU 1.0.7 (QR-Rückmeldung): Schritt "ss" nur während dieses Aufrufs */
static int spielstand_austragen_innen(kern *k, const eintrag *f, const char **grund);
/* NEU 1.7: Zahl aus "200 <n> Einträge ausgetragen" / "200 <n> entries removed"; nicht lesbar = 1 (lieber eine Änderung zu viel melden) */
static int spielstand_anzahl(antwort r)
{
    if (!r.text || strncmp(r.text, "200 ", 4) || r.text[4] < '0' || r.text[4] > '9') return 1;
    return atoi(r.text + 4);
}
static int spielstand_austragen(kern *k, const eintrag *f, const char **grund)
{ k->RM_HINWEIS = "ss"; int r = spielstand_austragen_innen(k, f, grund); k->RM_HINWEIS = NULL; return r; }
static int spielstand_austragen_innen(kern *k, const eintrag *f, const char **grund)
{
    if (!k->SPIELSTAENDE) {
        *grund = T("Spielstände löscht PS5 Cleanup nur zusammen mit ihrem Eintrag in Sonys Spielstand-Liste – das geht nur in PS5 Cleanup auf der PS5; sonst blieben leere Einträge in der Spielstand-Liste",
                   "PS5 Cleanup deletes saved data only together with its entry in Sony's saved data list – only PS5 Cleanup on the PS5 can do that; otherwise empty entries would remain in the saved data list");
        return 0;
    }
    const char *o = f->Pfade.n > 0 ? f->Pfade.e[0] : NULL;
    if (!o || !zugriff_spielstand_pfad(o, NULL, NULL, NULL)) { *grund = T("kein Spielstand-Ordner", "not a saved data folder"); return 0; }
    for (int j = 0; j < f->Pfade.n; j++) {
        volatile bool frei = false;
        VERSUCHE { frei = schutz_vorab(k, f->Pfade.e[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;
        if (!frei) { *grund = VERB(A, T("die Schutzprüfung lässt das Löschen nicht zu: ", "the protection check does not allow deleting: "), f->Pfade.e[j]); return 0; }
    }
    if (!wege_geprueft(k, f->Pfade.e, f->Pfade.n, grund)) return 0;   /* NEU 1.1.1: erst der Weg zu allen Dateien, dann die Liste */
    antwort r = s_befehl(k->S, BEF_SPIELSTAND_FRAGE, o);
    if (r.code != 200) { k->SS_OFFEN = (r.art & ANTW_SPIEL_OFFEN) != 0; *grund = antwort_grund(A, r); return 0; }   /* SS_OFFEN: NEU 1.9 (#2018) */
    r = s_befehl(k->S, BEF_SPIELSTAND, o);
    if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "Spielstand-Liste: %s -> %d %s", o, r.code, r.text ? r.text : ""));
    if (r.code != 200) { k->SS_OFFEN = (r.art & ANTW_SPIEL_OFFEN) != 0; *grund = antwort_grund(A, r); return 0; }
    /* NEU 1.7 (Testumgebung U3, 08.12.2026): bei 0 ausgetragenen Einträgen hatte Sony keinen Eintrag - keine Listen-Änderung (die Schlusszeile
     * sagte sonst "1 Spielstand-Gruppe ausgetragen"), und beim Löschen nicht "samt Eintrag" melden */
    if (spielstand_anzahl(r) > 0) k->AUS_SPIELSTAND++; else k->SS_OHNE_EINTRAG = f;
    return 1;
}
/* NEU 1.0.7: Spielstand-Ordner in einem ANDEREN Eintrag (z. B. Jailbreak-Spiel samt Spielstand) - vor dem Löschen seiner Dateien
 * austragen (Sonys Kachel-Auftrag kommt vorher). 1 = ausgetragen, 0 = nicht (*grund) - dann bleiben er und alles danach. */
/* NEU 1.0.7 (QR-Rückmeldung): Schritt "ss" nur während dieses Aufrufs */
static int spielstand_ordner_austragen_innen(kern *k, const char *p, const char **grund);
static int spielstand_ordner_austragen(kern *k, const char *p, const char **grund)
{ k->RM_HINWEIS = "ss"; int r = spielstand_ordner_austragen_innen(k, p, grund); k->RM_HINWEIS = NULL; return r; }
/* NEU 2.0 (28.12.2026, .43): ließ sich das Spiel nicht schließen oder ist das Trophäen-Menü offen, bleiben seine Trophäen ganz (wie der Spielstand) -
 * bis dahin wurden sie dem offenen Spiel unter den Füßen weggelöscht. offen = offene Titel der gewählten Trophäen, konten = Konten, von denen
 * alle PS4-Trophäen zusammen gehen und von denen etwas offen ist: Konto -> Grund (ganz oder gar nicht, Prüfung 765 P2) - einmal je Lauf. NULL = frei */
static bool titel_dabei(kern *k, const eintrag *f, const sliste *offen)
{
    if (!offen->n) return false;
    sliste ids = {0}; kern_titel_sammeln(k, A, f, &ids);
    for (int i = 0; i < ids.n; i++) for (int j = 0; j < offen->n; j++) if (!strcmp(ids.e[i], offen->e[j])) return true;
    return false;
}
static const char *trophaeen_offen(kern *k, const eintrag *f, const sliste *offen, mtab *konten)
{
    const bool buendel = f->Ps4TrKonto && kern_ps4tr_buendel(k, f->Ps4TrKonto);
    if (buendel && mt_hat(konten, f->Ps4TrKonto)) return (const char *)mt_hole(konten, f->Ps4TrKonto);
    if (titel_dabei(k, f, offen))
        return TP("   (das Spiel läuft gerade – erst das Spiel schließen, dann nochmal löschen)", "   (the game is running – close it first, then delete again)");
    if (f->Ps4TrKonto) {
        volatile antwort r = { 200, "" };
        VERSUCHE { r = s_befehl(k->S, BEF_PS4TR_FREI_FRAGE, f->Ps4TrKonto); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 200; } ENDE_VERSUCHE;
        /* nur bei einem klaren "geöffnet" (ANTW_SPIEL_OFFEN) - lässt es sich nicht feststellen, wird wie bisher gelöscht */
        if (r.code == 550 && (r.art & ANTW_SPIEL_OFFEN)) {
            antwort q = { r.code, r.text }; const char *g = VERB(A, "   (", antwort_grund(A, q), ")");
            if (buendel) mt_setze(A, konten, f->Ps4TrKonto, (void *)g);   /* sonst ginge der Rest des Bündels weg, sobald die PS5 die Trophäen einen Eintrag später löst */
            return g;
        }
    }
    return NULL;
}
/* NEU 2.1 (F-116, davor 1.9): Fortschritt von PS4-Spielen. In Sonys Liste der PS4-Spiele müssen genau die Spiele stehen, deren Trophäen auf der PS5 liegen,
 * sonst zeigt sie "Laden nicht möglich" (Befund 15.12.2026). Darum gehen vor dem ersten Löschen alle gewählten Spiele eines Kontos in einem Schritt aus
 * der Liste (bis 2.0 jedes für sich, das letzte gar nicht) - geht das nicht, bleibt ihr Fortschritt unverändert. Was danach doch liegen bleibt (Anhalten,
 * Fehler), kommt am Ende wieder hinein (ps4tr_nachtragen). */
typedef struct { const char *konto; sliste npwr; const char *grund; bool regel, anders, echt; } ps4tr_konto;
static const char *ps4tr_ordner(const eintrag *f) { for (int j = 0; j < f->Pfade.n; j++) if (zugriff_ps4tr_pfad(f->Pfade.e[j], NULL, NULL)) return f->Pfade.e[j]; return NULL; }
static ps4tr_konto *ps4tr_austragen(kern *k, const char *konto, const pliste *gewaehlt, const sliste *offen)
{
    ps4tr_konto *e = a_hole(A, sizeof *e); memset(e, 0, sizeof *e); e->konto = konto; const char *o1 = NULL, *gr = NULL;
    for (int i = 0; i < gewaehlt->n; i++) {
        const eintrag *g = gewaehlt->e[i]; const char *o = g->Ps4TrSpiel && !strcmp(g->Ps4TrKonto, konto) ? ps4tr_ordner(g) : NULL;
        if (!o || titel_dabei(k, g, offen) || !wege_geprueft(k, g->Pfade.e, g->Pfade.n, &gr)) continue;   /* bleibt - den Grund nennt sein eigener Eintrag */
        sl_add(A, &e->npwr, g->Ps4TrSpiel); if (!o1) o1 = o;
    }
    if (!o1) return e;
    if (!k->PS4TR_EINZELN) {
        e->grund = T("das Spiel lässt sich hier nicht aus der Liste deiner PS4-Spiele austragen – einzeln gelöscht könnte die PS5 die Trophäen nicht mehr anzeigen",
                     "the game cannot be removed from the list of your PS4 games here – deleted on its own, the PS5 might no longer show the trophies");
        e->regel = true; return e;
    }
    k->RM_HINWEIS = "ps4tr";
    antwort r = s_befehl(k->S, BEF_PS4TR_FRAGE, o1);
    if (r.code == 200) {
        r = s_befehl(k->S, BEF_PS4TR_ABGLEICH, a_fmt(A, "%s weg %s", konto, sl_join(A, &e->npwr, ",")));
        if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "PS4-Trophäen-Liste: %s, %d Spiele -> %d %s", konto, e->npwr.n, r.code, r.text ? r.text : ""));
    }
    if (r.code != 200) { e->grund = antwort_grund(A, r); e->regel = (r.art & ANTW_REGEL) != 0; e->anders = k->ANDERS; e->echt = rm_echt(k); }
    else if (r.text) k->AUS_PS4TR += atoi(r.text + 4);   /* "200 <geändert> ..." */
    k->RM_HINWEIS = NULL;
    return e;
}
/* nach dem Löschen: von welchen ausgetragenen Spielen liegt der Fortschritt noch da? Sie gehören wieder in die Liste */
static void ps4tr_nachtragen(kern *k, bool geht)
{
    const mtab konten = k->PS4TR_OFFEN; bool hinweis = false; k->PS4TR_OFFEN = mt_neu(true);
    for (int i = 0; i < konten.n; i++) {
        const ps4tr_konto *e = konten.e[i].v; sliste noch = {0};
        if (!e || e->grund) continue;
        for (int q = 0; q < e->npwr.n; q++) {
            volatile bool da = false;
            if (geht) { VERSUCHE { da = s_existiert(k->S, VERB(A, "/user/home/", e->konto, "/trophy/data/", e->npwr.e[q])); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = true; } ENDE_VERSUCHE; }
            if (da) sl_add(A, &noch, e->npwr.e[q]);
        }
        if (geht && (!noch.n || k->simulation)) continue;
        volatile antwort r = { 0, NULL, 0 };
        if (geht) { VERSUCHE { r = s_befehl(k->S, BEF_PS4TR_ABGLEICH, a_fmt(A, "%s stand %s", e->konto, sl_join(A, &noch, ","))); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE; }
        if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "PS4-Trophäen-Liste: %s, %d Spiele wieder hinein -> %d %s", e->konto, noch.n, r.code, r.text ? r.text : ""));
        int ge = 0, of = 1;
        if (r.code == 200 && r.text && sscanf(r.text, "200 %d %d", &ge, &of) == 2 && of == 0) { k->AUS_PS4TR -= k->AUS_PS4TR < noch.n ? k->AUS_PS4TR : noch.n; continue; }
        if (hinweis) continue;   /* einmal sagen, aber jedes Konto versuchen (Prüfung 807 P3-2) */
        hinweis = true;
        melde(k, TP("  Hinweis: Die Liste deiner PS4-Spiele passt noch nicht wieder zu deinen Trophäen. Starte PS5 Cleanup noch einmal – beim Nachschauen kann es sie reparieren.",
                    "  Note: the list of your PS4 games does not match your trophies yet. Start PS5 Cleanup again – when scanning it can repair the list."));
    }
}
static int spielstand_ordner_austragen_innen(kern *k, const char *p, const char **grund)
{
    if (!k->SPIELSTAENDE) {
        *grund = T("der Spielstand lässt sich hier nicht aus Sonys Spielstand-Liste austragen (nur PS5 Cleanup auf der PS5) – sonst bliebe ein leerer Eintrag",
                   "the saved data cannot be removed from Sony's saved data list here (only PS5 Cleanup on the PS5) – otherwise an empty entry would remain");
        return 0;
    }
    const char *pp[1] = { p };
    if (!wege_geprueft(k, pp, 1, grund)) return 0;   /* NEU 1.1.1: erst der Weg zu den Dateien, dann die Liste */
    antwort r = s_befehl(k->S, BEF_SPIELSTAND_FRAGE, p);
    if (r.code != 200) { k->SS_OFFEN = (r.art & ANTW_SPIEL_OFFEN) != 0; *grund = antwort_grund(A, r); return 0; }   /* SS_OFFEN: Prüfung 678 P3-3 */
    r = s_befehl(k->S, BEF_SPIELSTAND, p);
    if (zugriff_diagnose) zugriff_diagnose(a_fmt(A, "Spielstand-Liste: %s -> %d %s", p, r.code, r.text ? r.text : ""));
    if (r.code != 200) { k->SS_OFFEN = (r.art & ANTW_SPIEL_OFFEN) != 0; *grund = antwort_grund(A, r); return 0; }
    if (spielstand_anzahl(r) > 0) k->AUS_SPIELSTAND++;   /* NEU 1.7: 0 ausgetragen ist keine Listen-Änderung */
    return 1;
}

/* NEU 1.0.8 (Arbeitsplan 3.5, aus PLAN Punkt 3): bei einem nur teilweise gelöschten Eintrag zählt das wirklich Gelöschte zum
 * "Freigeräumt" - bis 1.0.7 gar nichts (ein halb gelöschter großer Ordner ergab "Freigeräumt: 0 Byte"). Was noch da ist, wird nachgezählt
 * (höchstens 5 s je Eintrag); ist das nicht sicher möglich (Lesefehler, Zeit um), kommt nichts dazu - lieber zu wenig als zu viel. */
static long long frei_teilweise(kern *k, const eintrag *f, ergebnis *erg)
{
    if (!f->HatGroesse || k->simulation) return 0;
    groesse rest = {0};
    volatile bool sicher = true;
    /* Codex-Prüfung 75: eigener Speicher (wird gleich wieder frei) und höchstens 5 s für den ganzen Eintrag, nicht je Pfad */
    arena *volatile ta = arena_neu();
    const double bis = jetzt() + 5;
    for (int j = 0; j < f->Pfade.n && sicher; j++) {
        const char *p = f->Pfade.e[j];
        if (jetzt() > bis) { sicher = false; break; }
        VERSUCHE { groesse g = baum_groesse(k->S, ta, p, bis, NULL, NULL, NULL); if (g.Gekappt || g.Lesefehler) sicher = false; else plus(&rest, &g); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) { arena_frei(ta); WEITERWERFEN(); } sicher = false; } ENDE_VERSUCHE;
    }
    arena_frei(ta);
    if (!sicher || f->Bytes <= rest.Bytes) return 0;
    erg->Frei.Bytes += f->Bytes - rest.Bytes;
    if (f->Dateien > rest.Dateien) erg->Frei.Dateien += f->Dateien - rest.Dateien;
    if (f->Ordner > rest.Ordner) erg->Frei.Ordner += f->Ordner - rest.Ordner;
    return f->Bytes - rest.Bytes;
}
static bool tool_eintrag(const eintrag *f) { return !f->WichtigEigen && (f->Art == ART_TOOL_DATEN || f->Art == ART_TOOL_DATEN_WICHTIG || f->Art == ART_TOOL_KACHEL); }
/* NEU 1.0.10 (Codex-Prüfungen 126 und 147): das Zurückwechseln nach einem Besitzer-Wechsel ging nicht - nach der Schleife und nach dem
 * Nachlauf (leere Ordner) noch einmal nachsehen. Als Fehler zählt es genau einmal: hat der zuletzt bearbeitete Eintrag seinen Fehler schon
 * gezählt (schon_gezaehlt), nicht nochmal. Ein Fehler verhindert "alles gelöscht" und die Selbstentfernung. */
static void rechte_nachsehen(kern *k, volatile bool *rechte_weg, ergebnis *erg, const pliste *bearbeitet, bool schon_gezaehlt)
{
    if (*rechte_weg || !zugriff_rechte_kaputt) return;
    *rechte_weg = true;
    melde(k, TP("  SICHERHEITSSTOPP: Nach dem Wechsel auf den Benutzer eines Programms bekam PS5 Cleanup seine Rechte nicht zurück – es wird nichts mehr gelöscht. Bitte PS5 Cleanup beenden und neu starten.",
               "  SAFETY STOP: after switching to an app's user, PS5 Cleanup did not get its rights back – nothing more is deleted. Please close PS5 Cleanup and start it again."));
    const eintrag *f = bearbeitet->n > 0 ? bearbeitet->e[bearbeitet->n - 1] : NULL;
    k->RM_SCHRITT[0] = 0; k->RM_CODE[0] = 0; k->RM_HINWEIS = NULL;
    if (schon_gezaehlt) {
        /* Codex-Prüfung 148 (P3): der Fehler des Eintrags ist schon gezählt (z. B. g-loesch) - den Sicherheitsstopp trotzdem in der
         * Rückmeldung zeigen, ohne ihn ein zweites Mal als Fehler zu zählen */
        if (f) { rm_grund(k, "datei", "g-rechte"); char e[48]; const char *ort = f->Ort == ORT_M2 ? "m2" : f->Ort == ORT_ERW ? "ext" : f->Ort == ORT_USB_LAUFWERK ? "usb" : "i";
                 snprintf(e, sizeof e, "datei.%s.%s.g-rechte", rm_art(f), ort); rm_merken(k, e); }
        return;
    }
    erg->Fehler++;
    if (f) rm_fehler_g(k, f, "datei", "g-rechte");
}

/* -------------------------------------------------------------
 * NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): Playden und ps4mount vor dem Löschen beenden, Playden-Spiele austragen
 * ------------------------------------------------------------- */
/* betrifft der Eintrag Playden (Programm, eines seiner Spiele, seine Ordner oder Spielstände)? */
static bool pl_betroffen(const eintrag *f)
{
    if (f->PlSpiel || f->PlSpst || f->PlNurListe) return true;
    if (f->KachelId && h_m(f->KachelId, "^FAKE7(7031|8\\d{3})$")) return true;
    if (f->ToolKachel && f->ToolKachel->KachelId && !strcmp(f->ToolKachel->KachelId, "FAKE77031")) return true;
    for (int j = 0; j < f->Pfade.n; j++)
        if (h_m(f->Pfade.e[j], "^(/user/data/(playden|playden-games|playden-import)|/mnt/(ext|usb)\\d+/(playden|playden-games)|/user/data/homebrew/FAKE7(7031|8\\d{3})|/user/app/FAKE7(7031|8\\d{3}))(/|$)")) return true;
    return false;
}
/* Playden sicher zu? 1 = ja (lief nicht oder hat sich auf seinen eigenen Befehl beendet), 0 = nicht sicher (Grund in k->PL_GRUND) */
static int playden_schliessen(kern *k)
{
    k->PL_GRUND = "";
    melde(k, TP("Prüfe, ob Playden läuft (es muss zu sein, sonst schreibt es seine alte Spieleliste zurück) ...", "Checking whether Playden is running (it must be closed, otherwise it writes back its old game list) ..."));
    volatile antwort r = { 502, "" };
    VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_FRAGE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 502; } ENDE_VERSUCHE;
    /* NEU 2.1 (F-130, #4054): Playden war offen und antwortete nicht eindeutig. Bis 2.0 gab PS5 Cleanup gleich auf, schloss Playden danach selbst (es war gewählt) und ließ
     * trotzdem alles stehen; beim zweiten Versuch ging es. Jetzt: das gewählte laufende Programm zuerst schließen, dann bis zu 20 s nachfragen */
    if (r.code != 200 && r.code != 250 && !k->simulation && !(r.text && !strcmp(r.text, "502 no"))) {
        melde(k, TP("  Playden antwortet nicht eindeutig – frage bis zu 20 s noch einmal nach ...", "  Playden does not answer clearly – asking again for up to 20 s ..."));
        if (k->vor_anhalten) k->vor_anhalten();
        const volatile double bis = jetzt() + 20;
        while (r.code != 200 && r.code != 250 && jetzt() < bis) {
            warte(k, 1000);
            VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_FRAGE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 502; } ENDE_VERSUCHE;
        }
    }
    if (r.code == 250) {
        /* keine Antwort: zu - außer jemand hat Playdens Webseite ausgeschaltet (Playden: app/preferences.cpp, web_access, ab Werk an) */
        volatile bool aus = false;
        VERSUCHE {   /* Codex-Prüfung 163 (5): da, aber nicht lesbar -> nicht sicher */
            const char *pf = "/user/data/playden/user/preferences.conf";
            if (s_existiert(k->S, pf)) { const char *pr = s_text(k->S, pf); aus = !pr || !pr[0] || h_m(pr, "(^|\\n)web_access=0\\r?(\\n|$)"); }
        }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); aus = true; } ENDE_VERSUCHE;
        if (aus) {
            k->PL_GRUND = T("Playdens Webseite ist in seinen Einstellungen ausgeschaltet – so lässt sich nicht sicher erkennen, ob Playden läuft. Bitte Playden schließen und in Playden unter Einstellungen die Webseite (Web access) wieder einschalten, dann nochmal löschen",
                            "Playden's web page is switched off in its settings – so it cannot be told safely whether Playden is running. Please close Playden and switch its web page (Web access) back on in Playden's settings, then delete again");
            melde(k, VERB(A, "  ", k->PL_GRUND));
            return 0;
        }
        melde(k, TP("  Playden ist zu.", "  Playden is closed."));
        return 1;
    }
    if (r.code == 200) {
        if (k->simulation) { melde(k, TP("  SIMULATION: Playden läuft – hier würde PS5 Cleanup es beenden (Playdens eigener Befehl).", "  SIMULATION: Playden is running – PS5 Cleanup would close it here (Playden's own command).")); return 1; }
        melde(k, TP("  Playden läuft – beende es mit Playdens eigenem Befehl und warte, bis es zu ist ...", "  Playden is running – closing it with Playden's own command and waiting until it is closed ..."));
        volatile antwort e = { 551, "" };
        VERSUCHE { e = s_befehl(k->S, BEF_PLAYDEN_ENDE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); e.code = 551; e.text = ausn_text; } ENDE_VERSUCHE;
        if (e.code == 200) { melde(k, TP("  Playden ist beendet.", "  Playden has closed.")); return 1; }
        k->PL_GRUND = VERB(A, T("Playden ließ sich nicht beenden (", "Playden could not be closed ("), antwort_grund(A, e),
                          T(") – bitte Playden selbst schließen und nochmal löschen", ") – please close Playden yourself and delete again"));
        melde(k, VERB(A, "  ", k->PL_GRUND));
        return 0;
    }
    if (k->simulation) { melde(k, TP("  SIMULATION: ob Playden läuft, lässt sich hier nicht prüfen.", "  SIMULATION: whether Playden is running cannot be checked here.")); return 1; }
    k->PL_GRUND = T("ob Playden läuft, ließ sich nicht prüfen – bitte Playden schließen und nochmal löschen", "whether Playden is running could not be checked – please close Playden and delete again");
    melde(k, VERB(A, "  ", k->PL_GRUND));
    return 0;
}
/* NEU 1.0.10: gehört der Eintrag (Kachel, Starter, Spieldateien, Spielstände, nur noch Listeneintrag) zu einem Playden-Spiel, dessen
 * Vorprüfung gescheitert ist? Dann der Grund, sonst NULL. Codex-Prüfung 169 (1) / 170 (1): aufgehobene Spielstände (PlSpst "") gehören
 * JEDEM Spiel, dessen Spielstände-Ordner Playdens Liste nennt - ist eines davon gesperrt, bleiben sie */
static const char *pl_sperre(const kern *k, const eintrag *f)
{
    const char *ids[4] = { f->PlSpiel, f->PlNurListe, (f->PlSpst && f->PlSpst[0]) ? f->PlSpst : NULL, (f->KachelId && h_hat(&k->PL_SPIELE, f->KachelId)) ? f->KachelId : NULL };
    for (int q = 0; q < 4; q++) if (ids[q] && mt_hat(&k->PL_GESPERRT, ids[q])) return mt_hole(&k->PL_GESPERRT, ids[q]);
    if (f->PlSpst) for (int j = 0; j < f->PfadeBasis.n; j++) for (int i = 0; i < k->PL_SPIELE.n && i < k->PL_DATEN.n; i++) {
        const char *d = k->PL_DATEN.e[i], *p = f->PfadeBasis.e[j]; size_t l = strlen(d);
        if (l && !strncmp(p, d, l) && (p[l] == 0 || p[l] == '/' || p[l] == '.') && mt_hat(&k->PL_GESPERRT, k->PL_SPIELE.e[i])) return mt_hole(&k->PL_GESPERRT, k->PL_SPIELE.e[i]);
    }
    return NULL;
}
/* das gewählte Spiel id: sein Eintrag, der es als Ganzes steht (Kachel bzw. "nur noch in Playdens Liste") - NULL = nicht gewählt */
static const eintrag *pl_gewaehlt(const pliste *gewaehlt, const char *id)
{
    for (int g = 0; g < gewaehlt->n; g++) {
        const eintrag *f = gewaehlt->e[g];
        if ((f->PlSpiel && !strcmp(f->PlSpiel, id) && f->KachelId) || (f->PlNurListe && !strcmp(f->PlNurListe, id))) return f;
    }
    return NULL;
}
static const char *pl_arg(kern *k, int i)
{
    return k->PL_SCHLUESSEL.e[i][0] ? VERB(A, k->PL_SPIELE.e[i], ":", k->PL_SCHLUESSEL.e[i]) : k->PL_SPIELE.e[i];
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 20:06, PS5-Test 19:49: Kachel und Spieldateien von Fallout waren weg, das Austragen aus Playdens Liste
 * scheiterte danach - Playden zeigte das Spiel weiter an): VOR dem Löschen für jedes gewählte Playden-Spiel prüfen, ob es sich danach aus
 * Playdens Listen austragen lässt (lesen, Aufbau, eindeutig, keine laufende Arbeit, als Besitzer ersetzbar - zugriff_datei.c
 * "SITE PLAYDEN-PRUEFEN", ändert nichts). Geht das nicht, bleibt ALLES von diesem Spiel unverändert (Kachel, Spieldateien, Spielstände) -
 * es wird keine Deinstallation begonnen, die nicht vollständig werden kann. */
/* NEU 1.3: wird Playdens Installationsliste in diesem Lauf mitgelöscht (sie selbst oder ein Ordner darüber ist gewählt)? */
static bool pl_liste_geht_mit(const pliste *gewaehlt)
{
    static const char *const L = "/user/data/playden/runtime-state/installs.json";   /* wie PL_INSTALLS (zugriff_datei.c) */
    for (int g = 0; g < gewaehlt->n; g++) {
        const eintrag *f = gewaehlt->e[g];
        if (f->Gesperrt) continue;
        const sliste *ls[2] = { &f->Pfade, &f->PfadeBasis };
        for (int w = 0; w < 2; w++) for (int j = 0; j < ls[w]->n; j++) {
            const char *q = ls[w]->e[j]; size_t l = strlen(q);
            if (l && !strncmp(L, q, l) && (L[l] == 0 || L[l] == '/')) return true;
        }
    }
    return false;
}
static void playden_vorpruefen(kern *k, const pliste *gewaehlt)
{
    k->PL_GESPERRT = mt_neu(true);
    /* NEU 1.3 (Rückmeldung #106, 21.11.2026: Playden und seine Spiele in einem Lauf gewählt - ein Spiel, das nicht von Steam kommt, blieb
     * "unverändert", weil nur Playden selbst es aus seiner Liste austragen kann; erst ein zweiter Lauf löschte es): geht Playden selbst mit
     * (seine Kachel ist gewählt), sind seine Listen danach nur noch Reste - wie beim Austragen nach dem Löschen (playden_austragen prüft
     * dasselbe an der Kachel). Dann muss nichts ausgetragen werden, und kein Spiel bleibt deswegen stehen. */
    for (int g = 0; g < gewaehlt->n; g++) {
        const eintrag *f = gewaehlt->e[g];
        /* Playdens eigene Kachel - als Spiel oder (meist) als ShadowMount-Kachel ohne Teil (PS5-Test 22.11.2026: Playden FAKE77031 steht als
         * "ShadowMount-Kachel"); nie die Zeile "Spieldatei" (SmDatei) allein */
        if (f->KachelId && !strcmp(f->KachelId, "FAKE77031") && !f->Gesperrt && !f->SmDatei && (!f->Teil || ist_teil(f, "Spiel")) && pl_liste_geht_mit(gewaehlt)) {
            bool spiele = false; for (int i = 0; i < k->PL_SPIELE.n && !spiele; i++) if (pl_gewaehlt(gewaehlt, k->PL_SPIELE.e[i])) spiele = true;
            if (spiele) melde(k, TP("Playden wird mit gelöscht – seine Spielelisten gehen mit, die gewählten Playden-Spiele müssen nicht daraus ausgetragen werden.",
                                   "Playden is deleted too – its game lists go with it, the selected Playden games do not need to be removed from them."));
            return;
        }
    }
    bool kopf = false;
    for (int i = 0; i < k->PL_SPIELE.n; i++) {
        const char *id = k->PL_SPIELE.e[i];
        const eintrag *kz = pl_gewaehlt(gewaehlt, id);
        if (!kz) continue;
        if (!kopf) { melde(k, TP("Prüfe, ob sich die gewählten Playden-Spiele danach aus Playdens Listen austragen lassen (es wird nichts geändert) ...",
                                "Checking whether the selected Playden games can then be removed from Playden's lists (nothing is changed) ...")); kopf = true; }
        volatile antwort r = { 550, "" };
        VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_PRUEFEN, pl_arg(k, i)); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        const char *name = kern_name(A, kz);
        if (r.code == 200 || r.code == 226) { melde(k, VERB(A, TP("  geprüft   ", "  checked   "), name, TP(" – lässt sich austragen", " – can be removed from the lists"))); continue; }
        const char *grund = VERB(A, T("Playdens Liste ließe sich danach nicht ändern: ", "Playden's list could not be changed afterwards: "), h_r(A, antwort_grund(A, r), " - nichts geändert$", ""),
                                 T(" – darum bleibt das ganze Spiel, wie es ist (keine halbe Deinstallation)", " – so the whole game stays as it is (no half uninstall)"));
        mt_setze(A, &k->PL_GESPERRT, id, (void *)grund);
        melde(k, VERB(A, TP("  nicht möglich   ", "  not possible   "), name, "   (", grund, ")"));
    }
}
/* nach dem Löschen: Playden-Spiele, deren Kachel und Spieldateien jetzt weg sind, aus Playdens Listen austragen - wie Playdens "Uninstall" */
static void playden_austragen(kern *k, const pliste *gewaehlt, ergebnis *erg)
{
    /* ist Playden selbst in diesem Lauf mit weg (seine Kachel), sind seine Listen nur noch Reste - dann nichts austragen */
    volatile bool pl_da = true;
    VERSUCHE { pl_da = s_existiert(k->S, "/user/app/FAKE77031"); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); pl_da = true; } ENDE_VERSUCHE;
    if (!pl_da) return;
    for (int i = 0; i < k->PL_SPIELE.n; i++) {
        const char *id = k->PL_SPIELE.e[i];
        const eintrag *kz = pl_gewaehlt(gewaehlt, id);
        if (!kz) continue;   /* das Spiel war nicht gewählt */
        if (mt_hat(&k->PL_GESPERRT, id)) continue;   /* NEU 1.0.10: vorher geprüft - nicht austragbar, darum blieb alles (steht schon oben) */
        const char *name = kern_name(A, kz);
        volatile bool kachel = true, dateien = true;
        VERSUCHE { kachel = s_existiert(k->S, VERB(A, "/user/app/", id)); dateien = k->PL_ORDNER.e[i][0] && s_existiert(k->S, k->PL_ORDNER.e[i]); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); kachel = true; } ENDE_VERSUCHE;
        /* NEU 2.1 (Prüfung 817 P2-2): den eigenen Ordner eines importierten Spiels will der Nutzer behalten - ausgetragen wird trotzdem, wie bei Playdens eigenem "Remove" */
        if (dateien) for (int q = 0; q < k->Funde.n; q++) { const eintrag *o = k->Funde.e[q]; if (!o->Wahl && kern_pl_eigener_ordner(o) && !strcmp(o->PlSpiel, id)) dateien = false; }   /* Prüfung 821 P3-1: auch auf dem USB-Laufwerk, dessen Ordner nie von selbst mitgeht. Liegt dagegen ein nach Playden geholtes Spiel noch auf einer behaltenen M.2, bleibt der Eintrag */
        /* Codex-Prüfung 169 (2): führt Sony die Kachel noch (z. B. Kachel ohne Dateien, Sony hat abgelehnt), bleibt Playdens Eintrag - sonst
         * stünde eine Kachel im Menü, die Playden nicht mehr kennt */
        /* Codex-Prüfung 170 (2): auf der PS5 muss Sony bestätigen, dass es die Kachel nicht mehr führt - lässt sich das nicht prüfen, wird auch
         * nicht ausgetragen (PC und Testmodus: keine Sony-Abfrage) */
        int sony = (k->simulation || !kern_ps4_sony_eingetragen) ? 0 : kern_ps4_sony_eingetragen(id);
        if (sony != 0 && !kachel && !dateien) {
            const char *wg = sony == 1 ? T("Sony führt die Kachel noch", "Sony still lists the tile") : T("ob Sony die Kachel noch führt, ließ sich nicht prüfen", "whether Sony still lists the tile could not be checked");
            if (kz->PlNurListe) {
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), name, "   (", wg, TP(" – Playden behält das Spiel in seiner Liste, damit nichts halb entfernt ist)", " – Playden keeps the game in its list so nothing is half removed)")));
                sl_add(A, &k->UNVERAENDERT, kz->Text); erg->Unveraendert++;
            } else if (sony != 1) {   /* (lehnt Sony ab, steht "unverändert" schon beim Eintrag oben) */
                melde(k, VERB(A, TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), name, "   (", wg, TP(" – darum nicht aus Playdens Liste ausgetragen. Später PS5 Cleanup nochmal nachschauen lassen: steht nur noch der Eintrag da, wird er angeboten)",
                                                                                                            " – so not removed from Playden's list. Let PS5 Cleanup scan again later: if only the entry is left, it is offered)")));
                erg->Teilweise++; rm_fehler_g(k, kz, "datei", "g-teil");
            }
            continue;
        }
        if (kachel || dateien) {   /* ist noch da: Playden führt es zu Recht weiter (die Zeilen dazu stehen schon oben) */
            if (kz->PlNurListe) { melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), name, TP("   (Kachel oder Spieldateien sind inzwischen wieder da – Playden führt das Spiel zu Recht)", "   (tile or game files are back in the meantime – Playden lists the game rightly)"))); erg->Unveraendert++; }
            continue;
        }
        if (k->simulation) { melde(k, VERB(A, TP("  würde ausgetragen   ", "  would be removed   "), name, TP("   (aus Playdens Spieleliste)", "   (from Playden's game list)"))); continue; }
        volatile antwort r = { 550, "" };
        const char *arg = pl_arg(k, i);
        VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_AUSTRAGEN, arg); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        if (r.code == 226) { if (kz->PlNurListe) melde(k, VERB(A, TP("  erledigt   ", "  done   "), name, TP("   (stand schon in keiner Liste von Playden mehr)", "   (was no longer in any of Playden's lists)"))); continue; }
        if (r.code == 200) {
            /* NEU 1.1 (PS5-Test 16.11.2026 16:17): waren die Spielstände mit gewählt, hebt Playden nichts auf - dann nicht das Gegenteil melden */
            bool spst = false;
            for (int q = 0; q < k->Funde.n && !spst; q++) { const eintrag *g = k->Funde.e[q]; if (g->Wahl && g->PlSpst && !strcmp(g->PlSpst, id)) spst = true; }
            melde(k, VERB(A, TP("  ausgetragen   ", "  removed   "), name, spst ? TP("   (aus Playdens Spieleliste – Playden zeigt es nicht mehr an)", "   (from Playden's game list – Playden no longer shows it)")
                                                                             : TP("   (aus Playdens Spieleliste – Playden zeigt es nicht mehr an; die Spielstände hebt Playden beim nächsten Start auf)",
                                                                                 "   (from Playden's game list – Playden no longer shows it; Playden keeps the saves on its next start)")));
            continue;
        }
        if (kz->PlNurListe && r.code == 550) {   /* Codex-Prüfung 169 (7): nur der Listeneintrag, nichts geändert - unverändert */
            melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), name, "   (", antwort_grund(A, r), ")"));
            sl_add(A, &k->UNVERAENDERT, kz->Text); erg->Unveraendert++;
            continue;
        }
        melde(k, VERB(A, TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), name, "   (", antwort_grund(A, r),
                      TP(" – Playden zeigt das Spiel noch an. Öffne Playden, wähle das Spiel und dann \"Uninstall\" – dann ist es auch dort weg)",
                        " – Playden still shows the game. Open Playden, select the game and then \"Uninstall\" – then it is gone there too)")));
        erg->Teilweise++; rm_fehler_g(k, kz, "datei", "g-teil");
    }
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, Zusatzinhalte): Sony führt installierte Zusatzinhalte in addcont.db. Werden nur ihre Ordner gelöscht,
 * bleibt Sonys Eintrag stehen (auf da_Chris86s PS5 12.11.2026 22:49: zwei Einträge von Red Dead Redemption 2 zu /user/addcont/CUSA08519).
 * Darum wie bei Kacheln: vor dem Löschen eines Zusatzinhalt-Ordners (addcont/<Kennung> bzw. addcont/<Kennung>/<Name>) zuerst über Sony
 * austragen und nachweisen (zugriff.h "SITE ZUSATZ"). Führt Sony nichts dazu (226) oder gibt es den Dienst hier nicht (502, PC): wie bisher.
 * Lehnt Sony ab, bleibt der Eintrag unverändert - sonst bliebe ein Zusatzinhalt ohne Dateien in Sonys Liste.
 * 0 = weiter löschen, 1 = nichts geändert (*grund), 2 = teilweise (ein Teil ist schon über Sony ausgetragen, *grund) */
/* Codex-Prüfung 172 (1): nur der interne Speicher (/user/addcont) - welcher Eintrag in addcont.db zu einer Kopie auf M.2/USB gehört, ist nicht
 * belegt; dort wie bisher nur die Dateien. Ein ganzer Spiel-Ordner wird je Unterordner (Name) beauftragt - nie "alle Zusatzinhalte der
 * Kennung", sonst trüge Sony auch einen nicht gewählten aus. (2): 551 = Sony hat einen Teil schon ausgetragen -> teilweise. */
static int zusatz_sony(kern *k, const eintrag *f, const char **grund, volatile bool *ueber_sony)
{
    int gemacht = 0;
    *ueber_sony = false;
    for (int j = 0; j < f->Pfade.n; j++) {
        htreffer m = h_mt(A, f->Pfade.e[j], "^/user/addcont/([A-Z]{4}[0-9]{5})(?:/([A-Za-z0-9_-]{1,32}))?$");
        if (!m.ok) continue;
        sliste namen = {0};
        if (m.gr[2] && m.gr[2][0]) sl_add(A, &namen, m.gr[2]);
        else {
            volatile bool lesbar = true; sliste n0 = {0};
            /* Codex-Prüfung 173 (1): streng - ein Lesefehler ist ein Fehler, keine leere Liste (sonst gingen die Dateien ohne Sony) */
            VERSUCHE { n0 = s_namen(k->S, f->Pfade.e[j], true); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); lesbar = false; } ENDE_VERSUCHE;
            if (!lesbar) { *grund = T("der Ordner der Zusatzinhalte ließ sich nicht lesen", "the add-on folder could not be read"); return gemacht ? 2 : 1; }
            for (int i = 0; i < n0.n; i++) if (h_m(n0.e[i], "^[A-Za-z0-9_-]{1,32}$")) sl_add(A, &namen, n0.e[i]);
        }
        for (int i = 0; i < namen.n; i++) {
            const char *arg = VERB(A, m.gr[1], "/", namen.e[i]);
            volatile antwort r = { 502, "" };
            VERSUCHE { r = s_befehl(k->S, BEF_ZUSATZ, arg); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
            if (r.code == 502 || r.code == 226) continue;
            if (r.code == 200) { gemacht++; *ueber_sony = true; continue; }
            *grund = VERB(A, T("Sonys Eintrag des Zusatzinhalts ", "Sony's entry of the add-on "), namen.e[i], T(" ließ sich nicht austragen: ", " could not be removed: "), antwort_grund(A, r));
            return (gemacht || r.code == 551) ? 2 : 1;
        }
    }
    return 0;
}
/* NEU 1.1 (da_Chris86 15.11.2026 07:21, Vorbild ps5upload register.c uninstall_patch / storage_cleanup.c): das Update eines Spiels, das bleibt,
 * über Sony entfernen (zugriff.h "SITE UPDATE") - sonst führt Sony das Update weiter, obwohl seine Dateien fehlen. Gibt es den Dienst hier nicht
 * (502, PC/Windows) oder ist das Spiel bei Sony nicht installiert (226, nur ein Rest): wie bisher die Dateien.
 * 0 = weiter löschen, 1 = nichts geändert (*grund), 2 = offen (Sony hat angenommen, ist aber nicht fertig), 3 = ganz über Sony entfernt */
/* NEU 1.1 (Codex-Prüfung 323): liegt dasselbe Spiel oder Update noch an einem anderen Speicherort (intern / M.2 / erweiterter Speicher),
 * kennt Sony nur die Kennung - es ließe sich nicht sicher sagen, welche Kopie Sony entfernt. Dann wie bisher die gewählten Dateien. */
static bool update_zweite_kopie(kern *k, const char *p)
{
    static const char *const ORTE[] = { "/user", USB_ERW "/user", "/mnt/ext1/user", NULL };
    const char *id = strrchr(p, '/') + 1;
    size_t bl = strlen(p) - strlen("/patch/") - strlen(id);
    for (int i = 0; ORTE[i]; i++) {
        if (strlen(ORTE[i]) == bl && !strncmp(p, ORTE[i], bl)) continue;
        if (s_existiert(k->S, VERB(A, ORTE[i], "/app/", id)) || s_existiert(k->S, VERB(A, ORTE[i], "/patch/", id))) return true;
    }
    return false;
}
static int update_sony(kern *k, const eintrag *f, const char **grund)
{
    int weg = 0, n = 0;
    for (int j = 0; j < f->Pfade.n; j++) {
        const char *p = f->Pfade.e[j];
        if (!h_m(p, "^(/mnt/ext\\d+)?/user/patch/[A-Z]{4}\\d{5}$")) continue;
        /* Codex-Prüfung 323: dieselben Schutzprüfungen wie beim eigenen Löschen, vor Sonys Auftrag (Sony entfernt das ganze Update);
         * greifen sie oder gibt es eine zweite Kopie: kein Sony-Auftrag, der Ablauf löscht wie sonst (und hält dabei den Schutz ein) */
        volatile bool frei = false, zweite = true;
        VERSUCHE { frei = schutz_vorab(k, p); zweite = update_zweite_kopie(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;
        if (!frei || zweite) { if (weg) { *grund = T("Sony hat einen Teil des Updates entfernt, der Rest ist nicht eindeutig", "Sony removed part of the update, the rest is not clear"); return 2; } return 0; }
        n++;
        volatile antwort r = { 502, "" };
        VERSUCHE { r = s_befehl(k->S, BEF_UPDATE, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        if (r.code == 502 || r.code == 226) return 0;
        if (r.code == 200) { weg++; continue; }
        *grund = VERB(A, T("Sony hat das Update nicht entfernt: ", "Sony did not remove the update: "), antwort_grund(A, r));
        return (r.code == 551 || weg) ? 2 : 1;
    }
    return (n > 0 && weg == n && n == f->Pfade.n) ? 3 : 0;   /* weitere Pfade (selten): die löscht der Ablauf wie sonst */
}
/* NEU 1.0.10 (da_Chris86 12.11.2026 22:40, ShadowMount): ShadowMount kann Spielquellen auch aus seiner Liste manual.lst einhängen (direkte
 * Pfade zu Spielordnern oder Abbildern; Playden trägt seine Spiele dort ein). Hat dieser Lauf eine solche Quelle gelöscht, bliebe ihre Zeile
 * stehen und ShadowMount suchte sie weiter. Darum danach genau diese Zeilen austragen (zugriff_datei.c "SITE SM-QUELLE-WEG") - nur wenn
 * ShadowMount angehalten war bzw. nicht lief, nur Quellen, die nachweislich weg sind und in einem gelöschten Eintrag lagen. */
static void sm_quellen_austragen(kern *k, const pliste *liste, ergebnis *erg)
{
    volatile const char *t = NULL;
    VERSUCHE { t = s_text(k->S, SM_ORDNER "/manual.lst"); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); t = NULL; } ENDE_VERSUCHE;
    if (!t || !t[0]) return;
    const char *p = (const char *)t;
    while (*p) {
        const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p);
        while (l && (p[l - 1] == '\r' || p[l - 1] == ' ' || p[l - 1] == '\t')) l--;
        while (l > 1 && p[l - 1] == '/') l--;
        const char *zeile = a_kopie_n(A, p, l);
        p = e ? e + 1 : p + strlen(p);
        if (zeile[0] != '/') continue;
        const char *v = txt_beginnt(zeile, "/data/") ? VERB(A, "/user", zeile) : zeile;   /* ShadowMount schreibt /data, PS5 Cleanup sieht /user/data */
        bool weg = false;
        for (int g = 0; g < liste->n && !weg; g++) {
            const eintrag *f = liste->e[g];
            for (int j = 0; j < f->Pfade.n && !weg; j++) { const char *q = f->Pfade.e[j]; size_t lq = strlen(q); if (!strcmp(v, q) || (!strncmp(v, q, lq) && v[lq] == '/')) weg = true; }
        }
        if (!weg) continue;
        volatile bool da = true;
        VERSUCHE { da = s_existiert(k->S, v); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = true; } ENDE_VERSUCHE;
        if (da) continue;
        volatile antwort r = { 550, "" };
        VERSUCHE { r = s_befehl(k->S, BEF_SM_QUELLE_WEG, zeile); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r.code = 550; r.text = ausn_text; } ENDE_VERSUCHE;
        if (r.code == 200) melde(k, VERB(A, TP("  ausgetragen   ", "  removed   "), zeile, TP("   (aus ShadowMounts Liste manual.lst – die Quelle ist gelöscht)", "   (from ShadowMount's list manual.lst – the source is deleted)")));
        else if (r.code != 226) {   /* Codex-Prüfung 172 (5): unvollständig - nicht als Erfolg */
            melde(k, VERB(A, TP("  TEILWEISE   ", "  PARTLY   "), zeile, TP(" steht noch in ShadowMounts Liste manual.lst (", " is still in ShadowMount's list manual.lst ("), antwort_grund(A, r),
                          TP(") – ShadowMount sucht die gelöschte Quelle weiter; in ShadowMount unter manuelle Quellen entfernen", ") – ShadowMount keeps looking for the deleted source; remove it in ShadowMount under manual sources")));
            erg->Teilweise++;
        }
    }
}
/* betrifft der Eintrag Spiele, die ps4mount einhängt (PS4-Spiele, ihre Pakete, ps4mount selbst)? */
static bool p4m_betroffen(const eintrag *f)
{
    if (f->KachelId && h_m(f->KachelId, "^(CUSA\\d{5}|PMNT00001)$")) return true;
    for (int j = 0; j < f->Pfade.n; j++)
        if (h_m(f->Pfade.e[j], "^(/user/(app|patch|addcont)/CUSA\\d{5}|/system_data/ps4mount|/user/data/ps4mount|/user/app/PMNT00001)(/|$)") || h_m(f->Pfade.e[j], "(?i)\\.pkg$")) return true;
    return false;
}
#define P4M_ORDNER "/user/data/ps4mount"
/* NEU 1.3 (PS5-Test da_Chris86 21.11.2026 10:37): PS5-Cooling-Center bringt einen eigenen PS4Mount mit, der auf dieselbe Stopp-Datei hört und
 * beim Beenden "[main] worker stopped" schreibt (dazu "[notify] PS4Mount wurde beendet") - bis 1.3 wartete PS5 Cleanup dann 60 s vergeblich
 * und ließ PS4-Spiele unverändert, obwohl er schon nach einer Sekunde beendet war */
static int p4m_abmeldungen(const char *log) { return log ? r_anzahl(log, "stopped: the games are unmounted") + r_anzahl(log, "\\[main\\] worker stopped") : 0; }
/* NEU 1.0.10 (da_Chris86 12.11.2026 15:19): ps4mount hängt PS4-Spiele über /user/app ein und trägt sie immer wieder ein - wie ShadowMount
 * vorher anhalten. ps4mounts eigener Weg (Quellcode gasb07/ps4mount src/main.c): die Datei /data/ps4mount/stop - es hängt alle Spiele aus
 * und beendet sich ("stopped: the games are unmounted" im Protokoll log.txt); ist ein Spiel offen, weigert es sich ("not stopped").
 * 1 = angehalten oder läuft nicht, 0 = läuft vielleicht noch (k->P4M_GRUND). */
static int ps4mount_anhalten(kern *k)
{
    k->P4M_GRUND = ""; k->P4M_SELBST = false;
    melde(k, TP("Halte ps4mount an (sonst hängt es PS4-Spiele wieder ein) ...", "Stopping ps4mount (otherwise it mounts PS4 games again) ..."));
    if (k->simulation) { melde(k, TP("  SIMULATION: Hier würde ps4mount angehalten – es wird nichts angehalten.", "  SIMULATION: ps4mount would be stopped here – nothing is stopped.")); return 1; }
    volatile int erg = 0;
    volatile bool p4m_selbst = false;   /* NEU 1.8 (#1637): ps4mount weigert sich nur wegen PS5 Cleanup selbst (App) */
    volatile antwort fr = { 502, "" };
    VERSUCHE { fr = s_befehl(k->S, BEF_PS4MOUNT_FRAGE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fr.code = 502; } ENDE_VERSUCHE;
    if (fr.code == 250) { melde(k, TP("  ps4mount läuft nicht.", "  ps4mount is not running.")); return 1; }
    VERSUCHE {
        const char *lg0 = s_text(k->S, P4M_ORDNER "/log.txt");
        int vorher = p4m_abmeldungen(lg0), nein_vorher = lg0 ? r_anzahl(lg0, "not stopped: ") : 0;
        int aus_vorher = lg0 ? r_anzahl(lg0, "stopped: the games are unmounted") : 0;   /* NEU 1.3: nur diese Meldung heißt "ausgehängt" */
        if (!s_schreiben(k->S, P4M_ORDNER "/stop", NULL, 0)) { k->P4M_GRUND = T("die Stopp-Datei für ps4mount ließ sich nicht anlegen", "the stop file for ps4mount could not be created"); }
        else {
            bool abgeholt = false;
            /* NEU 2.1 (F-105, #3473 und #3916, 1.9 und 2.0: zwei große USB-Platten, 53 PS4-Spiele, "reagiert nicht auf die Stopp-Datei"): ps4mount sieht erst nach
             * seinem Durchlauf nach der Datei (Quellcode main: scan_all, dann ac_tasks) - bei großen Laufwerken dauert das länger als 8 s. Läuft es nachweislich
             * (Port 9032 belegt), bis zu 90 s warten und das auch sagen; ist es nicht feststellbar, wie bisher 8 s */
            const double beginn = jetzt(), frist = fr.code == 200 ? 90 : 8; bool gesagt = false;
            while (jetzt() - beginn < frist) {
                warte(k, 500); if (!s_existiert(k->S, P4M_ORDNER "/stop")) { abgeholt = true; break; }
                if (!gesagt && jetzt() - beginn > 8) { gesagt = true; melde(k, TP("  ps4mount ist noch mit seinen Laufwerken beschäftigt – warte bis zu 90 s.", "  ps4mount is still busy with its drives – waiting up to 90 s.")); }
            }
            if (!abgeholt) {
                s_befehl(k->S, BEF_DELE, P4M_ORDNER "/stop");
                /* Codex-Prüfung 163 (3): niemand hat sie abgeholt - nur dann "läuft nicht", wenn das feststeht */
                k->P4M_GRUND = T("ps4mount reagiert nicht auf die Stopp-Datei", "ps4mount does not react to the stop file");
            } else {
                for (double ende = jetzt() + 60; jetzt() < ende && !erg; ) {
                    warte(k, 1000);
                    const char *lg = s_text(k->S, P4M_ORDNER "/log.txt");
                    /* PS5-Test 21.11.2026 13:48: "[main] worker stopped" (PS4Mount im Cooling Center) heißt NICHT ausgehängt - die Einbindungen löst
                     * PS5 Cleanup dann vor Sonys Deinstallation selbst (app/plattform_ps5.c p4m_einbindungen_loesen) */
                    if (p4m_abmeldungen(lg) > vorher) {
                        bool aus = lg && r_anzahl(lg, "stopped: the games are unmounted") > aus_vorher;
                        melde(k, aus ? TP("  ps4mount ist beendet, die Spiele sind ausgehängt.", "  ps4mount has stopped, the games are unmounted.")
                                     : TP("  ps4mount ist beendet – seine Spiele sind noch eingebunden, die Einbindung löst PS5 Cleanup beim Löschen selbst.", "  ps4mount has stopped – its games are still mounted, PS5 Cleanup releases the mounts itself while deleting."));
                        erg = 1;
                    }
                    else if (lg && r_anzahl(lg, "not stopped: ") > nein_vorher) {
                        const char *m = NULL; for (const char *q = strstr(lg, "not stopped: "); q; q = strstr(q + 1, "not stopped: ")) m = q;   /* die letzte */
                        const char *e2 = m ? strchr(m, '\n') : NULL;
                        if (m) {
                            const char *w = a_kopie_n(A, m + 13, e2 ? (size_t)(e2 - m - 13) : strlen(m + 13));
                            /* NEU 1.8 (#871, #1527, #1560, #1637, #1645 - jede App-Fassung mit ps4mount): ps4mount zählt jedes laufende eboot.bin
                             * als offenes Spiel (gasb07/ps4mount src/main.c open_games, unmount_games) - auch PS5 Cleanup selbst als App
                             * (PSCL00001). Aus der App heraus weigert es sich darum immer; "ein offenes Spiel schließen" half nicht. In der
                             * ELF-Fassung hält es jedes Mal an (alle ELF-Rückmeldungen mit ps4mount). */
                            char oid[16] = "";
                            if (h_m(w, "^Close PSCL0000[12] before stopping")) {
                                k->P4M_GRUND = T("ps4mount lässt sich nicht anhalten, solange PS5 Cleanup als App läuft (ps4mount hält die App für ein offenes Spiel)",
                                                 "ps4mount cannot be stopped while PS5 Cleanup runs as an app (ps4mount counts the app as an open game)");
                                p4m_selbst = true;
                            } else if (sscanf(w, "Close %15s before stopping", oid) == 1 && h_m(oid, "^[A-Z]{4}\\d{5}$")) {
                                /* NEU 1.8 (PS5-Test 13.12.2026): ps4mount nennt nur die Kennung ("Close PPSA99000 before stopping PS4Mount") -
                                 * der Nutzer liest den Namen und was er tun kann */
                                const char *onm = oid;
                                for (int i = 0; i < k->Funde.n; i++) { const eintrag *f = k->Funde.e[i]; if (f->KachelId && !strcmp(f->KachelId, oid)) { onm = VERB(A, kern_name(A, f), " (", oid, ")"); break; } }
                                k->P4M_GRUND = VERB(A, T("ps4mount lässt sich nicht anhalten, solange ", "ps4mount cannot be stopped while "), onm, T(" offen ist", " is open"));
                            } else k->P4M_GRUND = VERB(A, T("ps4mount weigert sich: ", "ps4mount refuses: "), w);
                            break;
                        }
                    }
                }
                if (!erg && !k->P4M_GRUND[0]) k->P4M_GRUND = T("ps4mount hat nach 60 s nicht bestätigt, dass es beendet ist", "ps4mount did not confirm it stopped within 60 s");
            }
        }
    } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); erg = 0; k->P4M_GRUND = VERB(A, T("ps4mount-Zustand nicht feststellbar: ", "ps4mount state unknown: "), ausn_text); } ENDE_VERSUCHE;
    k->P4M_SELBST = !erg && p4m_selbst;   /* NEU 1.8 (PS5-Test 12.12.2026): das Ende sagt dann, was zu tun ist (kern_rest_text) */
    if (!erg && p4m_selbst)   /* NEU 1.8 (#1637): was der Nutzer tun kann - ps4mount hat dafür auf seiner Web-Seite (web/index.html, Port 8770) "Stop (before rest mode)"; Prüfung 660 P3-1; Prüfung 661 P3-1: ohne "oder die ELF" - mit installierter App startet die ELF ohne Bild */
        melde(k, VERB(A, "  ", k->P4M_GRUND, TP(" – PS4-Spiele und ihre Pakete bleiben diesmal unverändert. So geht es: PS5 Cleanup schließen, ps4mount auf seiner Web-Seite (Kachel PS4Mount oder Browser, Port 8770) mit „Stop (before rest mode)“ anhalten, PS5 Cleanup wieder öffnen und noch einmal löschen.",
                                                    " – PS4 games and their packages stay unchanged this time. How to do it: close PS5 Cleanup, stop ps4mount on its web page (PS4Mount tile or browser, port 8770) with “Stop (before rest mode)”, open PS5 Cleanup again and delete once more.")));
    else if (!erg) melde(k, VERB(A, "  ", k->P4M_GRUND, TP(" – PS4-Spiele und ihre Pakete bleiben diesmal unverändert (das Spiel schließen, dann noch einmal löschen)",
                                                    " – PS4 games and their packages stay unchanged this time (close the game, then delete again)")));
    return erg;
}
static ergebnis fuehre_loeschung_innen(kern *k, bool (*weiter)(void *), void *wc);
ergebnis kern_fuehre_loeschung(kern *k, bool (*weiter)(void *), void *wc)   /* NEU 1.9 (Prüfung 678 P3-1): merkt Fehler + Teilweise für kern_rest_text */
{ k->LETZT_FT = -1000000; static _Thread_local ergebnis e; k->LAUF_BEHALTEN = k->PL_BEHALTEN | k->NOCHMAL_BEHALTEN; k->LAUF_PAKET_BLEIBT = k->PS5TR_PAKET_BLEIBT; k->PS4TR_OFFEN = mt_neu(true);   /* bei einer Ausnahme bleibt es "nicht fehlerfrei" (Prüfung 679 A-2) - Prüfung 720: nie gleich TEIL_SONY, nie 0 */
  VERSUCHE { e = fuehre_loeschung_innen(k, weiter, wc); }
  FANGE {   /* NEU 2.1 (Prüfung 807 P2-1): endet der Lauf mittendrin (Speicherbremse), kommen die schon ausgetragenen PS4-Spiele wieder in Sonys Liste */
      const ausn_t art = ausn_art; const char *text = a_kopie(A, ausn_text);
      if (k->PS4TR_OFFEN.n) { VERSUCHE { ps4tr_nachtragen(k, true); } FANGE { } ENDE_VERSUCHE; }
      wirf(art, text);
  } ENDE_VERSUCHE;
  k->LETZT_FT = e.Fehler + e.Teilweise; return e; }
/* NEU 2.1 (F-127): Kraken Mounts Notiz zu einem gewählten installierten Spiel geht mit - außer sie ist mit Kraken Mounts Daten selbst schon gewählt */
static void kraken_notizen_mit(kern *k, const pliste *gewaehlt)
{
    for (int i = 0; i < gewaehlt->n; i++) {
        eintrag *f = gewaehlt->e[i];
        for (int j = 0; j < f->KrakenNotiz.n; j++) {
            const char *p = f->KrakenNotiz.e[j]; bool drin = false;
            for (int q = 0; q < gewaehlt->n && !drin; q++) { const eintrag *g = gewaehlt->e[q];
                for (int v = 0; v < g->Pfade.n && !drin; v++) { size_t l = strlen(g->Pfade.e[v]); drin = !strncmp(p, g->Pfade.e[v], l) && (p[l] == 0 || p[l] == '/'); } }
            for (int q = 0; q < k->Funde.n && !drin; q++) { const eintrag *g = k->Funde.e[q];   /* Prüfung 815 P3: gehört sie zu einem gesperrten Eintrag, bleibt sie */
                for (int v = 0; g->Gesperrt && v < g->Pfade.n && !drin; v++) { size_t l = strlen(g->Pfade.e[v]); drin = !strncmp(p, g->Pfade.e[v], l) && (p[l] == 0 || p[l] == '/'); } }
            if (!drin) { sl_add(A, &f->Pfade, p); sl_add(A, &f->PfadeBasis, p); melde(k, VERB(A, TP("Kraken Mounts Notiz zu diesem Spiel geht mit: ", "Kraken Mount's note about this game goes with it: "), p)); }
        }
    }
}
static ergebnis fuehre_loeschung_innen(kern *k, bool (*weiter)(void *), void *wc)
{
    (void)weiter; (void)wc;   /* 1.1.1: keine Rückfrage "Trotzdem löschen" mehr (ShadowMount nicht sicher angehalten) */
    k->AUS_SPIELSTAND = 0; k->AUS_KACHELDB = 0; k->AUS_PS4TR = 0; k->SS_OHNE_EINTRAG = NULL;   /* NEU 1.1.1: Listen-Änderungen dieses Laufs (Abschlussmeldung) */
    ergebnis erg = {0}; erg.SmText = "";
    double zeit_start = jetzt();   /* NEU 1.5 (#783, Codex 605): Gesamtdauer ab Beginn der Löschung */
    /* Merker vom letzten Löschlauf zurücksetzen */
    k->PROG_BEENDET = false;
    kern_geist_hinterlassen(false);   /* NEU 1.0.10 (14.11.2026 14:28): erst nach dem sauberen Beenden der Hilfsprogramme wahr */
    k->SM_ANGEHALTEN = false; k->SM_STOP_GESENDET = false; k->SM_GRUND = ""; k->SM_SICHER_AUS = false;
    /* Abbruch angefordert: gar nicht erst anfangen */
    if (k->abbruch) { erg.Abgebrochen = true; return erg; }
    kern_abhaengige_mitnehmen(k);
    k->LINK_CACHE = mt_neu(false);
    pliste gewaehlt = kern_gewaehlt(k);
    kraken_notizen_mit(k, &gewaehlt);
    erg.Frei.Gekappt = k->GROESSE_GEKAPPT;
    /* Die Liste muss von genau der "Verbindung" stammen, die gerade besteht. */
    if (k->S == NULL || !k->FUNDE_GUELTIG || k->funde_verbindung_nr != k->verbindung_nr) {
        melde(k, TP("FEHLER: Die Liste stammt nicht von der gerade verbundenen PS5 – nichts gelöscht. Bitte neu verbinden.", "ERROR: The list is not from the PS5 currently connected – nothing deleted. Please connect again."));
        erg.Abgebrochen = true; erg.Fehler = 1; return erg;
    }
    /* Erst sicherstellen, dass die Verbindung sauber antwortet. */
    if (!s_gesund(k->S)) {
        melde(k, TP("Verbindung zur PS5 antwortet nicht sauber – verbinde neu ...", "Connection to the PS5 is not responding cleanly – reconnecting ..."));
        bool ok = s_gesund(k->S);                       /* (FTP: VerbindungErneuern - auf der Konsole: nochmal prüfen) */
        if (!ok) {
            melde(k, TP("FEHLER: Keine saubere Verbindung zur PS5 – nichts gelöscht. Bitte neu verbinden.", "ERROR: No clean connection to the PS5 – nothing deleted. Please connect again."));
            erg.Abgebrochen = true; erg.Fehler = 1; return erg;
        }
    }
    sliste smo = kern_sm_suchorte(k);   /* NEU 1.7 (Prüfung 639 P3-3): Suchordner von ShadowMount VOR dem Löschen (config.ini geht evtl. mit) */
    /* NEU 1.0.6: Gibt es Sonys Deinstallations-Dienst (nur PS5-App)? Ohne ihn (PC/Windows) alles wie bisher. */
    k->GEISTER = (sliste){0};
    /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): PS4-Spiele direkt vor dem Löschen neu erfassen (nur lesen) und festhalten, welche
     * gewählt sind - alles andere, was zu einem installierten PS4-Spiel gehört, bleibt (kern_ps4.c). Geht das nicht: im Zweifel nicht löschen. */
    k->PS4_GESCHUETZT = 0; k->PS4_UNKLAR = false; k->UNVERAENDERT = (sliste){0}; k->UNV_SM = 0; k->UNV_FOLGE = 0; k->UNV_P4M = 0; k->P4M_SELBST = false; k->UNV_MED = 0; k->UNV_SSO = 0; k->UNV_ANDERS = 0; k->UNV_STILL = 0; k->UNV_ANGEN = 0; k->TEIL_SONY = 0; k->UNV_ABH = 0;
    {
        VERSUCHE { kern_ps4_erfassen(k); }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); k->PS4 = (pliste){0}; k->PS4_UNKLAR = true; } ENDE_VERSUCHE;
        kern_ps4_weg_setzen(k);
    }
    {
        volatile bool sony = false;
        VERSUCHE { sony = s_befehl(k->S, BEF_UNINSTALL_FRAGE, NULL).code == 200; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sony = false; } ENDE_VERSUCHE;
        k->SONY = sony;
    }
    {   /* NEU 1.0.7 (01.11.2026): Sonys Löschdienst für Bilder/Videos und die Spielstand-Liste (nur PS5 Cleanup auf der PS5) - nur
         * gefragt, wenn solche Einträge gewählt sind (dabei wird der Löschdienst vorbereitet). Ohne sie bleiben solche Einträge. */
        bool med = false, sav = false;
        for (int i = 0; i < gewaehlt.n; i++) {
            eintrag *f = gewaehlt.e[i]; if (f->Art == ART_AUFNAHMEN) med = true; if (f->Art == ART_SPIELSTAND) sav = true;
            for (int j = 0; j < f->Pfade.n && !sav; j++) if (zugriff_spielstand_pfad(f->Pfade.e[j], NULL, NULL, NULL)) sav = true;   /* auch Spielstände in anderen Einträgen */
        }
        volatile bool m = false, s = false;
        k->MEDIEN_GRUND = NULL; k->MEDIEN_OHNE_APP = false;
        if ((med || sav)) {
            VERSUCHE {
                if (med) {   /* NEU 1.9 (Befund 14.12.2026): den Grund behalten - bisher ging er verloren, gezeigt wurde ein allgemeiner Satz */
                    antwort r = s_befehl(k->S, BEF_MEDIUM_FRAGE, NULL); m = r.code == 200;
                    if (!m && r.text && strlen(r.text) > 4 && strcmp(r.text + 4, "no") != 0) k->MEDIEN_GRUND = antwort_grund_text(A, r);
                    k->MEDIEN_OHNE_APP = r.code == 409;   /* NEU 1.9: Hintergrundteil ohne offene App - kein Fehler, der Weg steht am Ende */
                }
                if (sav) s = s_befehl(k->S, BEF_SPIELSTAND_FRAGE, NULL).code == 200;
            } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
        }
        k->MEDIEN = m; k->SPIELSTAENDE = s;
    }
    /* Sobald ShadowMount-Kacheln, -Spiele, -Daten oder die M.2 dran sind: erst anhalten. */
    int smBetroffen = 0;
    for (int i = 0; i < gewaehlt.n; i++) if (sm_betroffen(gewaehlt.e[i])) smBetroffen++;
    /* NEU 1.0.10 (da_Chris86 14.11.2026 11:00): auf der PS5 vor JEDEM echten Löschen ShadowMount und ps4mount geordnet anhalten und danach
     * alles Übrige beenden (nach_anhalten) - bis auf FTP, nanoDNS, Payload Manager, den Jailbreak und PS5 Cleanup. Die Rückfrage
     * "Trotzdem löschen" kommt weiter nur, wenn ShadowMounts Spiele oder Kacheln wirklich betroffen sind. */
    bool immer = k->nach_anhalten != NULL && !k->simulation;
    if (immer && !kern_programme_beenden_noetig(&gewaehlt)) {   /* NEU 1.5 (da_Chris86 03.12.2026) */
        immer = false;
        melde(k, TP("Programme im Hintergrund laufen weiter – gewählt sind nur Spielstände, Trophäen, Bilder oder Videos.",
                    "Background programs keep running – only saved data, trophies, screenshots or videos are selected."));
        if (k->vor_anhalten) k->vor_anhalten();   /* NEU 2.0 (28.12.2026): das Spiel selbst wird geschlossen, wenn sein Spielstand oder seine Trophäen gewählt sind */
        melde(k, "");
    }
    /* NEU 2.0 (Prüfung 762 P3-1): Playden zuerst - es bekommt seinen eigenen Beenden-Befehl, bevor ein gewähltes laufendes Spiel (auch Playden
     * selbst) unten vor ShadowMount geschlossen wird. Vom Zustand von ShadowMount hängt playden_schliessen nicht ab. */
    k->PL_ZU = 1; k->PL_GRUND = ""; k->P4M = 1; k->P4M_GRUND = ""; k->PL_GESPERRT = mt_neu(true);
    {
        bool pl = false;
        for (int i = 0; i < gewaehlt.n; i++) if (pl_betroffen(gewaehlt.e[i])) pl = true;
        if (pl) { k->PL_ZU = playden_schliessen(k); if (k->PL_ZU) playden_vorpruefen(k, &gewaehlt); melde(k, ""); }
    }
    if (smBetroffen > 0) {   /* NEU 1.0.10 (da_Chris86 14.11.2026 12:18): ShadowMount läuft weiter, wenn nichts von ihm gewählt ist - PS5-Spiele gehen danach sofort wieder */
        /* NEU 2.0 (Rückmeldung #3200, God of War Ragnarök): läuft das gewählte Spiel, zuerst schließen - ShadowMount kann seine Einbindung
         * sonst nicht lösen, wenn es sich beendet, und das Spiel blieb stehen (wie seit 1.8 vor ps4mount) */
        if (immer && k->vor_anhalten) k->vor_anhalten();
        smzustand z = kern_shadowmount_anhalten(k);
        erg.SmGestoppt = z != SM_UNBEKANNT;
        if (z == SM_UNBEKANNT && smBetroffen > 0) {
            melde(k, "");
            if (!k->SM_SICHER_AUS) {   /* 1.4 (#260): läuft ShadowMount sicher nicht, steht der Grund schon in der Zeile darüber */
            melde(k, TP(" ShadowMount konnte nicht sicher angehalten werden. Läuft es noch, können", " ShadowMount could not be stopped safely. If it is still running,"));
            melde(k, TP(" eingebundene Spieldaten beim Löschen beschädigt werden.", " mounted game data can be damaged while deleting."));
            }
            /* NEU 1.1.1 (da_Chris86 17.11.2026, Rückmeldung #9: "Trotzdem löschen" gewählt): keine Freigabe per Rückfrage mehr - alles, was
             * ShadowMount betrifft, bleibt in diesem Lauf unverändert (Einträge ohne Bezug zu ShadowMount werden normal gelöscht) */
            if (k->SM_SICHER_AUS && zugriff_quelle_eingebunden)   /* NEU 1.4 (#260) */
                melde(k, TP(" Darum bleibt diesmal nur unverändert, was gerade eingebunden ist (dazu Spiel-Abbilder) – alles andere wird gelöscht.",
                           " So only what is mounted right now stays unchanged this time (plus game images) – everything else is deleted."));
            else
            melde(k, TP(" Darum bleibt diesmal alles unverändert, was ShadowMount betrifft (Spiele, Kacheln, Ordner auf M.2/USB, Abbilder, ShadowMounts Ordner).",
                       " So everything that concerns ShadowMount stays unchanged this time (games, tiles, folders on M.2/USB, images, ShadowMount's folder)."));
            if (k->SM_GRUND && strstr(k->SM_GRUND, "Kraken Mount"))   /* NEU 1.4 (Rückmeldung #260) */
                melde(k, TP(" Empfehlung: die PS5 neu starten, weder Kraken Mount noch ShadowMount laden, dann nochmal löschen.", " Recommended: restart the PS5 without loading Kraken Mount or ShadowMount, then delete again."));
            else if (k->SM_GRUND && (strstr(k->SM_GRUND, "anderes Programm") || strstr(k->SM_GRUND, "another program")
                                     || !strcmp(k->SM_GRUND, T("ShadowMount läuft nicht – die Spiele hat ein anderes Programm eingebunden.", "ShadowMount is not running – the games were mounted by another program."))))   /* 1.5: es/pt */
                melde(k, TP(" Empfehlung: die PS5 neu starten, nur den FTP-Server laden (kein Programm, das Spiele einbindet), dann nochmal löschen.", " Recommended: restart the PS5, load only the FTP server (no program that mounts games), then delete again."));
            else
                melde(k, TP(" Empfehlung: die PS5 neu starten, ShadowMount nicht laden, dann nochmal löschen.", " Recommended: restart the PS5 without loading ShadowMount, then delete again."));
        }
        melde(k, "");
    }
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12-15:27): Playden und ps4mount vor dem Löschen beenden - geht das nicht sicher, bleibt alles,
     * was sie betrifft, diesmal unverändert (kein halber Zustand) */
    {
        bool p4 = false;
        for (int i = 0; i < gewaehlt.n; i++) if (p4m_betroffen(gewaehlt.e[i])) p4 = true;
        if (immer) p4 = true;
        volatile bool p4da = false;
        if (p4) { VERSUCHE { p4da = s_existiert(k->S, P4M_ORDNER); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); p4da = true; } ENDE_VERSUCHE; }
        /* NEU 1.8 (PS5-Test 13.12.2026, Komplett auf FW 13.60: ProsperoStore lief, ps4mount weigerte sich "Close PPSA99000 before stopping",
         * PS5 Cleanup schloss den Store erst danach): ein gewähltes Spiel, das gerade läuft, zuerst schließen - dann ps4mount anhalten */
        if (p4 && p4da && immer && k->vor_anhalten) k->vor_anhalten();
        if (p4 && p4da) { k->P4M = ps4mount_anhalten(k); melde(k, ""); }
    }
    if (immer) {
        int zu = k->nach_anhalten();
        if (zu == NACH_ANHALTEN_ENDE) { erg.Abgebrochen = erg.Spaet = true; return erg; }   /* NEU 2.1 (F-126, Prüfung 814 P3-1): die Oberfläche hat den Grund schon gezeigt - nichts gelöscht */
        k->PROG_BEENDET = zu > 0; melde(k, "");
    }
    if (k->simulation) melde(k, TP("SIMULATION: Prüfe, was gelöscht würde ... (es wird nichts gelöscht)", "SIMULATION: checking what would be deleted ... (nothing is deleted)"));   /* NEU 1.1 */
    else melde(k, TP("Lösche … (große Spiele können etwas dauern)", "Deleting ... (large games can take a while)"));
    mtab spielFehlt = mt_neu(true);
    mtab spielBleibt = mt_neu(true);     /* NEU 1.0.7: Spiele, deren Kachel Sony nicht ausgetragen hat - sie bleiben ganz, samt Update/Zusatzinhalt */
    mtab spielGeschuetzt = mt_neu(true); /* NEU 1.0.8 (Codex-Prüfung 81): Spiele, die der PS4-Schutz beim Löschen stehen ließ - nur für den Nachlauf */
    mtab kachelWeg = mt_neu(true);       /* NEU 1.0.7 (PS5-Test 01.11.2026): Kacheln, die in diesem Lauf wirklich entfernt wurden - für die Daten darunter */
    mtab p4mBleibt = mt_neu(true);       /* NEU 1.8 (Prüfung 663 P2-1): Kacheln, die nur bleiben, weil ps4mount sich wegen der App weigert */
    mtab leerGruppe = mt_neu(true);      /* NEU 1.8 (Prüfung 656 B3): davon die mit leerem Spielordner - Sony hat dort keine Dateien entfernt */
    mtab sonyGruppe = mt_neu(true);      /* NEU 1.0.6: Spiele, die Sony entfernt hat -> ihre Updates/Zusatzinhalte nimmt Sony evtl. mit */
    mtab sonyLaeuft = mt_neu(true);      /* NEU 1.0.6 (Codex-Prüfung 33): Sony nach 60 s nicht fertig -> Teile dieses Spiels nicht selbst anfassen */
    volatile bool verloren = false;
    volatile bool rechte_weg = false;    /* NEU 1.0.9: nach einem Besitzer-Wechsel kam PS5 Cleanup nicht zu seinen Rechten zurück */
    int fehler_vor_letztem = 0;          /* NEU 1.0.10 (Codex-Prüfung 147): erg.Fehler, als der zuletzt bearbeitete Eintrag begann */
    pliste tool_weg = {0};               /* NEU 1.0.8 (3.5): gelöschte Einträge (seit 1.6 alle, vorher nur Tool-Daten) - am Ende: gleich wieder da? */
    pliste bearbeitet = {0};             /* NEU 1.0.8 (Codex-Prüfung 79): Einträge, die an der Reihe waren - nach "Anhalten" räumt der Nachlauf nur bei ihnen auf */
    pliste *geloescht_l = a_hole(A, sizeof *geloescht_l); memset(geloescht_l, 0, sizeof *geloescht_l);
    k->GELOESCHT = geloescht_l;          /* NEU 1.0.10 (Codex-Prüfung 172): im Speicher des Laufs (auch bei Abbruch gültig) */
    kern_abgleich_vorher(k, &gewaehlt);  /* NEU 1.6 (Fundament): Fingerabdruck vor dem ersten Löschen - Vergleich am Ende (kern_abgleich.c) */
    static const int REIHE[KAT_ANZ] = { 1, 2, 3, 4, 5, 6, 7 };   /* 1.0.7: 6 = Apps (Homebrew weiter fast zuletzt), 7 = Jailbreak ganz zuletzt */
    int nr = 0, anzahl = 0;
    for (int i = 0; i < gewaehlt.n; i++) { int kt = ((eintrag *)gewaehlt.e[i])->Kat; for (int r = 0; r < KAT_ANZ; r++) if (kt == REIHE[r]) { anzahl++; break; } }
    const eintrag *zeit_f = NULL; double zeit_t0 = 0;   /* NEU 1.5 (#783): lange Einträge und Gesamtdauer ins Protokoll */
    /* NEU 1.8 (Prüfung 654 B4): Backports, die mit ihrem Spiel gehen, ganz zuletzt (Durchgang KAT_ANZ) - erst wenn das Spiel wirklich weg ist */
    sliste trOffen = {0}; mtab trKonten = mt_neu(true); bool trGeprueft = false;   /* NEU 2.0 (28.12.2026): offene Spiele der gewählten Trophäen */
    mtab ps4Begonnen = mt_neu(true);   /* NEU 1.9 (Prüfung 682 (1)): Konten, von deren PS4-Trophäen in diesem Lauf schon ein Teil an der Reihe war */
    for (int r = 0; r <= KAT_ANZ; r++) {
        for (int i = 0; i < gewaehlt.n; i++) {
            eintrag *f = gewaehlt.e[i];
            /* NEU 1.9: ebenso die Listen der PS4-Trophäen, die mit dem Fortschritt ihres Kontos gehen - erst wenn er wirklich weg ist */
            if (r < KAT_ANZ ? (f->Kat != REIHE[r] || f->BpMit || f->Ps4TrMit) : !(f->BpMit || f->Ps4TrMit)) continue;
            if (zeit_f && jetzt() - zeit_t0 >= 10.0) melde(k, a_fmt(A, TP("Zeit: Eintrag %.0f s – %s", "Time: entry %.0f s – %s"), jetzt() - zeit_t0, zeit_f->Text));   /* NEU 1.5 (#783) */
            zeit_f = f; zeit_t0 = jetzt();
            basis_wo_setzen("Löschen", "deleting", f->Text);   /* NEU 1.8 */
            /* NEU 1.0.8 (Arbeitsplan 3.4): auf Wunsch nach dem laufenden Eintrag anhalten - nur hier, zwischen zwei Einträgen. Ein Eintrag
             * (Sony-Deinstallation, Spielstand-Liste, Dateien) läuft immer ganz zu Ende; alle übrigen bleiben unverändert. Was zu einem schon
             * gelöschten Eintrag gehört und nach ihm käme (Update, Daten einer Tool-Kachel), bleibt als Rest stehen - wie bei einem Fehler. */
            /* NEU 1.9 (Prüfung 682 (1)): einen Teil der PS4-Trophäen eines Kontos, dessen übrige Teile in diesem Lauf schon dran waren, noch
             * fertig machen - halb gelöscht kann die PS5 die Trophäen nicht anzeigen (Befund 15.12.2026). Danach hält der Lauf wie gewohnt an. */
            bool ps4_weiter = f->Ps4TrKonto && !f->Ps4TrListe && mt_hat(&ps4Begonnen, f->Ps4TrKonto);
            if (k->anhalten && !verloren && !ps4_weiter) {
                if (!erg.Angehalten) {
                    erg.Angehalten = true;
                    melde(k, "");
                    melde(k, nr == 0 ? TP("Angehalten auf deinen Wunsch, bevor etwas gelöscht wurde. Diese Einträge bleiben unverändert:",
                                         "Stopped at your request before anything was deleted. These entries stay unchanged:")
                                     : VERB(A, TP("Angehalten auf deinen Wunsch nach Eintrag ", "Stopped at your request after entry "), a_fmt(A, "%d", nr),
                                            TP(" von ", " of "), a_fmt(A, "%d", anzahl), TP(". Diese Einträge bleiben unverändert:", ". These entries stay unchanged:")));
                }
                /* Codex-Prüfung 89: Update/Zusatzinhalt eines Spiels, das Sony schon entfernt hat - Sony nimmt sie mit dem Spiel mit. Sind sie
                 * schon weg, ist das kein "unverändert" (und ihr Platz ist frei geräumt) */
                if (f->Gruppe != NULL && !ist_teil(f, "Spiel") && (mt_hat(&sonyGruppe, f->Gruppe) || mt_hat(&sonyLaeuft, f->Gruppe))) {   /* Codex-Prüfung 93: auch nach 60 s */
                    volatile bool da = false;
                    for (int j = 0; j < f->Pfade.n && !da; j++) { VERSUCHE { da = s_existiert(k->S, f->Pfade.e[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); da = true; } ENDE_VERSUCHE; }
                    if (!da) {
                        melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), f->Text, TP("   (mit dem Spiel über Sony)", "   (with the game via Sony)")));
                        if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                        continue;
                    }
                    erg.Rest++;
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, TP("   (angehalten – Sony entfernt es eventuell noch mit dem Spiel)", "   (stopped – Sony may still remove it with the game)")));
                    continue;
                }
                erg.Rest++;
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, TP("   (angehalten)", "   (stopped)")));
                continue;
            }
            nr++;
            pl_add(A, &bearbeitet, f);   /* Codex-Prüfung 79 */
            /* NEU 2.0 (28.12.2026): vor dem ersten Teil prüfen, ob die Trophäen noch offen sind - ein begonnenes Bündel eines Kontos geht zu Ende */
            const char *trGrund = NULL;
            if (f->Kat == 3 && !k->simulation && !(f->Ps4TrKonto && mt_hat(&ps4Begonnen, f->Ps4TrKonto))) {   /* Testmodus: der echte Lauf würde das Spiel vorher schließen */
                if (!trGeprueft) {
                    trGeprueft = true; sliste ids = {0};
                    for (int q = 0; q < gewaehlt.n; q++) { const eintrag *g = gewaehlt.e[q]; if (g->Kat == 3) kern_titel_sammeln(k, A, g, &ids); }
                    trOffen = kern_titel_offen(k, A, &ids);
                    for (int q = 0; q < gewaehlt.n; q++) {
                        const eintrag *g = gewaehlt.e[q];
                        if (g->Kat == 3 && g->Ps4TrKonto && !mt_hat(&trKonten, g->Ps4TrKonto) && kern_ps4tr_buendel(k, g->Ps4TrKonto) && titel_dabei(k, g, &trOffen))
                            mt_setze(A, &trKonten, g->Ps4TrKonto, (void *)TP("   (das Spiel läuft gerade – erst das Spiel schließen, dann nochmal löschen)", "   (the game is running – close it first, then delete again)"));
                    }
                }
                trGrund = trophaeen_offen(k, f, &trOffen, &trKonten);
            }
            if (!trGrund && f->Ps4TrKonto && !f->Ps4TrListe && kern_ps4tr_buendel(k, f->Ps4TrKonto)) mt_setze(A, &ps4Begonnen, f->Ps4TrKonto, (void *)1);   /* NEU 1.9: nur wenn das Konto ganz geht */
            fehler_vor_letztem = erg.Fehler;
            k->RM_SCHRITT[0] = 0; k->RM_CODE[0] = 0; k->RM_HINWEIS = NULL; k->ANDERS = false;   /* NEU 1.0.7: QR-Rückmeldung - Fehlercode je Eintrag */
            k->FREI_BISHER = erg.Frei.Bytes;   /* NEU 1.0.8 (Codex-Prüfung 76): "Bisher freigeräumt" - nur, was wirklich weg ist */
            if (k->Fortschritt) k->Fortschritt(k->fortschritt_ctx, nr, anzahl, f);
            /* NEU 1.0.9 (private Ordner), aufgenommen 1.0.10: ging das Zurückwechseln nach einem Besitzer-Wechsel nicht, sofort aufhören (zugriff_datei.c) */
            if (!rechte_weg && zugriff_rechte_kaputt) {
                rechte_weg = true;
                melde(k, TP("  SICHERHEITSSTOPP: Nach dem Wechsel auf den Benutzer eines Programms bekam PS5 Cleanup seine Rechte nicht zurück – es wird nichts mehr gelöscht. Bitte PS5 Cleanup beenden und neu starten.",
                           "  SAFETY STOP: after switching to an app's user, PS5 Cleanup did not get its rights back – nothing more is deleted. Please close PS5 Cleanup and start it again."));
            }
            if (verloren) { erg.Fehler++; rm_fehler_g(k, f, "datei", "g-verb"); continue; }
            if (rechte_weg) { erg.Fehler++; rm_fehler_g(k, f, "datei", "g-rechte"); continue; }
            if (trGrund) {   /* NEU 2.0 (28.12.2026): Spiel bzw. Trophäen-Menü noch offen */
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, trGrund));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; continue;
            }
            if (f->BpMit && kern_bp_spiel_noch_da(k, f)) {   /* NEU 1.8 (Prüfung 654 B4): das Spiel ist noch da - sein Backport bleibt */
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, TP("   (das Spiel ist noch da – darum bleibt sein Backport)", "   (the game is still there – so its backport stays)")));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; k->UNV_FOLGE++; continue;
            }
            if (f->Ps4TrMit && kern_ps4tr_fortschritt_da(k, f)) {   /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, Test T4): ohne Liste lädt die Übersicht nicht */
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, f->Ps5TrListe ? TP("   (Trophäen-Fortschritt dafür ist noch da – darum bleibt die Liste)", "   (trophy progress for it is still there – so the list stays)") : TP("   (PS4-Trophäen-Fortschritt des Kontos ist noch da – darum bleibt die Liste)", "   (the account's PS4 trophy progress is still there – so the list stays)")));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; k->UNV_FOLGE++; continue;
            }
            /* NEU 1.9 (16.12.2026): Fortschritt eines PS4-Spiels (sein Konto geht nicht ganz) - erst aus der Spiele-Liste austragen; 2.1 (F-116): beim ersten
             * Spiel eines Kontos gleich alle gewählten zusammen */
            if (f->Ps4TrSpiel && !kern_ps4tr_buendel(k, f->Ps4TrKonto)) {
                if (!mt_hat(&k->PS4TR_OFFEN, f->Ps4TrKonto)) mt_setze(A, &k->PS4TR_OFFEN, f->Ps4TrKonto, ps4tr_austragen(k, f->Ps4TrKonto, &gewaehlt, &trOffen));
                const ps4tr_konto *ak = mt_hole(&k->PS4TR_OFFEN, f->Ps4TrKonto); const char *gr = ak->grund;
                const bool weg = !gr && h_hat(&ak->npwr, f->Ps4TrSpiel);
                if (!weg) {
                    k->RM_HINWEIS = "ps4tr";
                    if (!gr) wege_geprueft(k, f->Pfade.e, f->Pfade.n, &gr); else if (ak->anders) k->ANDERS = true;
                    if (!gr) gr = T("es ließ sich nicht aus der Liste deiner PS4-Spiele austragen", "it could not be removed from the list of your PS4 games");
                    k->RM_HINWEIS = NULL;
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", gr ? gr : "", ")"));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++;
                    if (!anders_bleibt(k, f, "ps4tr")) { rm_grund(k, "ps4tr", "g-nein"); rm_fehler_z(k, f, !ak->regel || ak->echt || rm_echt(k)); }   /* NEU 2.1: bis 2.0 stand die Ablehnung nur im Protokoll; feste Regel = "unverändert", sonst Fehler (Prüfungen 802/803) */
                    continue;
                }
            }
            /* NEU 1.0.7: Update/Zusatzinhalt eines Spiels, das unverändert bleibt (Kachel nicht über Sony ausgetragen) - bleiben auch */
            if (f->Teil != NULL && strcmp(f->Teil, "Spiel") != 0 && f->Gruppe != NULL && mt_hat(&spielBleibt, f->Gruppe)) {
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, TP("   (das Spiel bleibt – darum bleibt auch dieser Teil)", "   (the game stays – so this part stays too)")));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; k->UNV_ABH++; continue;
            }
            /* NEU 1.0.7 (PS5-Test 01.11.2026 20:14: bei 6 Tools waren die Daten weg, die Kachel blieb): Daten unter einer Tool-Kachel,
             * die mit angehakt ist, gehen nur, wenn die Kachel in diesem Lauf wirklich entfernt wurde - sonst bleiben sie mit ihr */
            if (f->ToolKachel && f->ToolKachel->Wahl && f->ToolKachel->KachelId && !mt_hat(&kachelWeg, f->ToolKachel->KachelId)) {
                if (f->PlNurListe) mt_setze(A, &k->PL_GESPERRT, f->PlNurListe, (void *)"");   /* NEU 1.0.10: bleibt - dann auch nicht austragen */
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, TP("   (die Kachel bleibt – darum bleiben auch ihre Daten)", "   (the tile stays – so its data stays too)")));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; k->UNV_ABH++;
                if (mt_hat(&p4mBleibt, f->ToolKachel->KachelId)) k->UNV_P4M++;   /* NEU 1.8 (Prüfung 663 P2-1): bleibt nur wegen ps4mount (App) */
                continue;
            }
            /* Update/DLC eines Spiels, das selbst nicht gelöscht werden konnte: bleiben */
            if (f->Teil != NULL && strcmp(f->Teil, "Spiel") != 0 && f->Gruppe != NULL && mt_hat(&spielFehlt, f->Gruppe)) {
                melde(k, VERB(A, TP("  übersprungen   ", "  skipped   "), f->Text, TP(" (das Spiel selbst konnte nicht gelöscht werden)", " (the game itself could not be deleted)")));
                erg.Fehler++; rm_fehler_g(k, f, "datei", "g-spiel"); continue;
            }
            /* NEU 1.0.10: Playden bzw. ps4mount nicht sicher beendet - dann bleibt, was sie betrifft */
            if (!k->PL_ZU && pl_betroffen(f)) {
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", k->PL_GRUND, ")"));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; continue;
            }
            /* NEU 1.0.10 (20:06): ließ sich das Playden-Spiel vorher nicht als austragbar prüfen (playden_vorpruefen) - dann bleibt alles davon */
            const char *plg = pl_sperre(k, f);
            if (plg) {
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, plg[0] ? VERB(A, "   (", plg, ")") : ""));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; continue;
            }
            /* nur noch der Eintrag in Playdens Listen: hier gibt es keine Datei - ausgetragen wird nach dem Löschen (playden_austragen) */
            if (f->PlNurListe) continue;
            if ((f->PlSpiel || (f->PlSpst && f->PlSpst[0]))) {   /* Codex-Prüfung 163 (4): läuft das Spiel gerade? */
                const char *sid = f->PlSpiel ? f->PlSpiel : f->PlSpst;
                volatile antwort lr = { 502, "" };
                VERSUCHE { lr = s_befehl(k->S, BEF_LAEUFT_FRAGE, sid); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); lr.code = 200; } ENDE_VERSUCHE;
                if (lr.code == 200 || (lr.code == 502 && zugriff_titel_laeuft)) {
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, lr.code == 200 ? TP("   (das Spiel läuft gerade – erst das Spiel schließen, dann nochmal löschen)", "   (the game is running – close it first, then delete again)")
                                                                                     : TP("   (ob das Spiel gerade läuft, ließ sich nicht prüfen – nichts gelöscht)", "   (whether the game is running could not be checked – nothing deleted)")));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; continue;
                }
            }
            if (!k->P4M && p4m_betroffen(f)) {
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", k->P4M_GRUND, ")"));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++;
                if (k->P4M_SELBST) { k->UNV_P4M++; if (f->KachelId) mt_setze(A, &p4mBleibt, f->KachelId, (void *)1); }
                continue;
            }
            /* NEU 1.1.1: ShadowMount nicht sicher angehalten - alles, was ShadowMount betrifft, bleibt unverändert (vor jeder Änderung) */
            const int schutzVorher = g_schutzstopps;   /* NEU 1.4 (#276): Sicherheitsstopps dieses Eintrags */
            const int rechteVorher = g_rechte_stopps;   /* NEU 1.5.1 (#843) */
            volatile bool smFrei = !k->simulation && smBetroffen > 0 && !erg.SmGestoppt && sm_eintrag_frei(k, f);   /* NEU 1.4 (#260) */
            if (!k->simulation && smBetroffen > 0 && !erg.SmGestoppt && sm_betroffen(f) && !smFrei) {
                if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielBleibt, f->Gruppe, (void *)1);   /* bleibt das Spiel, bleiben Update/Zusatzinhalt auch */
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, k->SM_SICHER_AUS ? TP("   (könnte gerade eingebunden sein – nichts gelöscht)", "   (could be mounted right now – nothing deleted)")
                                                                                         : TP("   (ShadowMount ließ sich nicht sicher anhalten – nichts gelöscht)", "   (ShadowMount could not be stopped safely – nothing deleted)")));   /* 1.4: Grund bei #260 */
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; k->UNV_SM++; rm_kein_fehler(k, f, "sm", "g-smstopp");   /* 2.1: am Ende steht "Das ist kein Fehler" */
                continue;
            }
            /* Codex-Prüfung 202 (1): der PS4-Schutz kommt VOR Sonys Austragen der Zusatzinhalte (zusatz_sony) - sonst wären die
             * Zusatzinhalte eines nicht gewählten, inzwischen wieder installierten Spiels schon weg, bevor der Schutz greift */
            /* NEU 1.0.7: PS4-Schutz - vor dem eigentlichen Löschen jeden Pfad (und den App-Ordner der Kachel) erneut prüfen */
            {
                const char *pg = NULL;
                for (int j = 0; j < f->Pfade.n && !pg; j++) { const char *g; if (kern_ps4_geschuetzt(k, f->Pfade.e[j], &g)) pg = g; }
                if (!pg && f->KachelOrdner) { const char *g; if (kern_ps4_geschuetzt(k, f->KachelOrdner, &g)) pg = g; }
                if (!pg && f->KachelId && h_m(f->KachelId, "^CUSA\\d{5}$")) { const char *g; if (kern_ps4_geschuetzt(k, VERB(A, "/user/app/", f->KachelId), &g)) pg = g; }
                if (pg) {
                    melde(k, VERB(A, TP("  geschützt   ", "  protected   "), f->Text, "   (", pg, ")"));
                    k->PS4_GESCHUETZT++; erg.Geschuetzt++;
                    if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielGeschuetzt, f->Gruppe, (void *)1);   /* Codex-Prüfung 81 */
                    continue;
                }
            }
            volatile bool zusatzSony = false;   /* NEU 1.0.10 (22:40): Sony hat Zusatzinhalt(e) dieses Eintrags ausgetragen (samt Dateien) */
            /* NEU 1.0.10 (22:40): Zusatzinhalt-Ordner ohne Spiel, das Sony gerade mit entfernt - erst Sonys Eintrag (zusatz_sony) */
            /* NEU 1.8 (Prüfung 656 B3): beim leeren Spielordner (#1498) hat Sony nichts mitgenommen - Zusatzinhalte dann wie sonst erst aus Sonys Liste */
            if (!k->simulation && !f->KachelId && !(f->Gruppe && ((mt_hat(&sonyGruppe, f->Gruppe) && !mt_hat(&leerGruppe, f->Gruppe)) || mt_hat(&sonyLaeuft, f->Gruppe)))) {
                const char *zg = "";
                int zs = zusatz_sony(k, f, &zg, &zusatzSony);
                if (zs == 1) {
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", zg, TP(" – die Dateien bleiben, damit kein Zusatzinhalt ohne Dateien in Sonys Liste steht)", " – the files stay so no add-on without files is left in Sony's list)")));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; continue;
                }
                if (zs == 2) {
                    melde(k, VERB(A, TP("  TEILWEISE entfernt   ", "  PARTLY removed   "), f->Text, "   (", zg, ")"));
                    erg.Teilweise++; rm_fehler_g(k, f, "datei", "g-teil"); continue;
                }
            }
            /* NEU 1.1 (da_Chris86 15.11.2026): Update eines Spiels, das nicht über Sony mit entfernt wird - über Sony (update_sony) */
            if (!k->simulation && k->SONY && ist_teil(f, "Update") && !(f->Gruppe && (mt_hat(&sonyGruppe, f->Gruppe) || mt_hat(&sonyLaeuft, f->Gruppe)))) {
                const char *ug = "";
                int us = update_sony(k, f, &ug);
                if (us == 3) {
                    rm_ok(k, f, "sony");
                    melde(k, VERB(A, TP("  gelöscht   ", "  deleted   "), f->Text, TP("   (Update über Sony entfernt)", "   (update removed via Sony)")));
                    if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                    pl_add(A, &tool_weg, f);   /* Codex 612 (P2): auch hier nachprüfen */ 
                    continue;
                }
                if (us == 1) {
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", ug, TP(" – die Dateien bleiben, damit Sony kein Update ohne Dateien führt)", " – the files stay so Sony does not list an update without files)")));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; rm_fehler_g(k, f, "sony", "g-nein"); continue;
                }
                if (us == 2) {
                    sliste nichts = {0};
                    teilweise_melden(k, f, &nichts, sl_join(A, &f->Pfade, ", "), ug);
                    erg.Teilweise++; rm_fehler_g(k, f, "sony", "g-laeuft"); k->TEIL_SONY++; continue;
                }
            }
            volatile bool ok = true;
            k->WAR_SCHON_WEG = 0;
            /* NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 4): hängt im Systemordner der Kachel eine Einbindung, die nicht
             * nachweislich zu einer unterstützten Anwendung gehört - der ganze Eintrag bleibt unverändert (kern_geister.c) */
            if (f->KachelId && zugriff_einbindung) {
                const char *fs = NULL, *q = NULL, *g = "";
                volatile int m = -1;
                VERSUCHE { m = zugriff_einbindung(A, f->KachelId, &fs, &q); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); m = -1; } ENDE_VERSUCHE;
                const char *eq = (f->Quelle && f->Quelle[0] && f->Quelle[0] != '?') ? f->Quelle : NULL;   /* NEU 1.0.7: Spielordner der Kachel */
                /* NEU 1.3 (20.11.2026, Rückmeldung #70): Spiel im Kraken-Aufbau - sein Zwischenspeicher steht im Eintrag (kern_suche.c
                 * kraken_cache_ordner, nur mit gültigem Stempel) und ist die Quelle seiner Einbindung */
                if (!eq) for (int j = 0; j < f->PfadeBasis.n && !eq; j++)
                    if (h_m(f->PfadeBasis.e[j], VERB(A, "(?-i)^/user/data/[^/]+/caches/", f->KachelId, "$"))) eq = f->PfadeBasis.e[j];
                int regel = kern_geist_regel(f->KachelId, m, fs, q, eq, &g);
                if (regel == GEIST_UNVERAENDERT) {
                    if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielBleibt, f->Gruppe, (void *)1);   /* 01.11.2026 (Prüfung): bleibt das Spiel, bleiben Update/Zusatzinhalt auch */
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", g, (m == 1 && q) ? VERB(A, " – ", fs ? fs : "?", " ", q) : "", ")"));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; if (rm_echt(k)) rm_fehler(k, f);
                    continue;
                }
                if (regel == GEIST_PS5UPLOAD || regel == GEIST_EIGENES_SPIEL || regel == GEIST_HINTERLASSEN) melde(k, VERB(A, "  ", f->Text, ": ", g));
            }
            /* NEU 1.0.7 (da_Chris86 01.11.2026): Bilder/Videos nur über Sonys Löschdienst, Spielstände nur samt Eintrag in der
             * Spielstand-Liste - geht das nicht, bleibt der Eintrag unverändert (keine leeren Einträge, kein Datenbank-Neuaufbau) */
            volatile int sauber = 0;   /* 1 = Aufnahmen über Sony gelöscht, 2 = Spielstand-Einträge ausgetragen, 3 = Aufnahmen-Eintrag ohne Aufnahme (nur Reste) */
            if (!f->Gesperrt && (f->Art == ART_AUFNAHMEN || f->Art == ART_SPIELSTAND)) {
                const char *volatile sg = ""; volatile int sr = 0, sn = 0;
                VERSUCHE {
                    const char *g2 = "";
                    k->SS_OFFEN = false;   /* NEU 1.9 (#2018) */
                    sr = f->Art == ART_AUFNAHMEN ? medien_ueber_sony(k, f, &g2, &sn) : spielstand_austragen(k, f, &g2);
                    sg = g2;
                } FANGE { k->RM_HINWEIS = NULL; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sr = sn > 0 ? 2 : 0; sg = ausn_text; } ENDE_VERSUCHE;   /* Prüfung 01.11.: schon gelöschte Aufnahmen = TEILWEISE */
                if (sr == 0) {
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", sg, TP(" – nichts gelöscht)", " – nothing deleted)")));
                    /* NEU 1.9 (15.12.2026): bekannte Nicht-Fehler mit eigener Kennung - die Rückmeldeseite zählt sie dann von selbst als "kein Fehler"
                     * (g-appzu: Bilder/Videos, App nicht offen; g-spoffen: Spielstand, sein Spiel war offen) */
                    const bool medApp = f->Art == ART_AUFNAHMEN && !k->MEDIEN && k->MEDIEN_OHNE_APP, ssOffen = f->Art == ART_SPIELSTAND && k->SS_OFFEN;
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++;
                    /* Konsolentest 15.12.2026: beim Spielstand stand schon "g-550" aus Sonys Antwort fest (je Eintrag zählt der erste Code) -
                     * die Kennung des bekannten Nicht-Fehlers geht vor */
                    if (f->Art == ART_SPIELSTAND && !ssOffen && anders_bleibt(k, f, "ss")) continue;   /* NEU 2.1 (E-0101-02) */
                    if (medApp || ssOffen) rm_kein_fehler(k, f, medApp ? "med" : "ss", medApp ? "g-appzu" : "g-spoffen");
                    else rm_fehler_g(k, f, f->Art == ART_AUFNAHMEN ? "med" : "ss", "g-nein");
                    if (medApp) k->UNV_MED++;   /* NEU 1.9 */
                    if (ssOffen) k->UNV_SSO++;   /* NEU 1.9 (#2018) */
                    continue;
                }
                if (sr == 2) {
                    sliste nichts = {0};
                    teilweise_melden(k, f, &nichts, sl_join(A, &f->Pfade, ", "), VERB(A, a_fmt(A, TP("Sony hat %d Aufnahme(n) gelöscht – ", "Sony deleted %d capture(s) – "), (int)sn), sg));
                    frei_teilweise(k, f, &erg);   /* NEU 1.0.8 (3.5): die gelöschten Aufnahmen zählen zum Freigeräumt */
                    erg.Teilweise++; rm_fehler_g(k, f, "med", "g-teil");
                    continue;
                }
                sauber = f->Art == ART_AUFNAHMEN ? (sn > 0 ? 1 : 3) : 2;
            }
            /* NEU 1.0.6 (da_Chris86 28.10.2026): Kachel über Sony. Bei "Spiel + Kachel" (ShadowMount) steht die Spieldatei vorne
             * in den Pfaden, wird seit 1.0.7 aber ZULETZT gelöscht - erst die Kachel über Sony (da_Chris86 01.11.2026, siehe unten).
             * Bei "nur Kachel" bleibt die Spieldatei. Lehnt Sony ab: Dateien wie bisher löschen - der Eintrag gilt dann
             * nicht als ganz entfernt (die Kachel bleibt im Menü). */
            volatile bool sonyOffen = k->SONY && f->KachelId && f->KachelOrdner && !f->Gesperrt;
            volatile bool leerSony = false;   /* NEU 1.8 (Prüfung 656 B3) */
            volatile bool sonyWeg = false, sonyTeil = false, mitSony = false, sonyHaengt = false, sonyUnveraendert = false, resteOhneKachel = false, resteDb = false;
            volatile bool dbWeg = false;   /* NEU 1.0.10: Sony lehnte ab, die Kachel wurde aus Sonys Datenbank ausgetragen (kachel_db_weg) */
            const char *volatile resteGrund = "";   /* NEU 1.8 (da_Chris86 10.12.2026): Sonys/der Plattform Text zu resteDb - nennt, seit wann die Reste liegen */
            const char *volatile sonyGrund = ""; volatile unsigned sonyArt = 0;   /* sonyArt: NEU 1.1 (Schritt 5), zu sonyGrund aus Sonys Antwort */
            const char *volatile sonyKz = "g-teil";   /* NEU 1.0.10: Grund-Kürzel zu sonyTeil (Rückmeldung) */
            const char *volatile schutzGrund = NULL;   /* NEU 1.5 (#751): welcher Pfad/Teil die Schutzprüfung vor Sony nicht bestand */
            sliste geloescht = {0};
            /* Codex-Prüfung 32: bei unsicherem ShadowMount-Stopp nie Sony für ShadowMount-/Tool-Kacheln (auch tote/unklare) */
            if (sonyOffen && (f->Quelle[0] || f->Kachel) && smBetroffen > 0 && !erg.SmGestoppt && !k->simulation && !smFrei) {   /* 1.4: smFrei (#260) */
                sonyOffen = false; sonyTeil = true; sonyKz = "g-smstopp";
                sonyGrund = k->SM_SICHER_AUS ? T("könnte gerade eingebunden sein, darum nicht über Sony", "could be mounted right now, so not via Sony")   /* 1.4 (#260) */
                                             : T("ShadowMount war nicht sicher angehalten, darum nicht über Sony", "ShadowMount was not stopped safely, so not via Sony");
            }
            /* NEU 2.1 (F-106, #2323 und #2959): der App-Ordner war beim Nachschauen noch da und ist jetzt weg (ShadowMount räumt seine Ordner beim Anhalten selbst
             * ab). Bis 2.0 blieb die Kachel dann leer im Menü stehen ("TEILWEISE entfernt"). Jetzt gilt sie als Kachel ohne Dateien und geht denselben Weg wie
             * diese: erst über Sony, sonst gezielt aus Sonys Datenbank */
            if (sonyOffen && !k->simulation) {
                volatile bool ordner_da = true;
                VERSUCHE {
                    ordner_da = s_existiert(k->S, f->KachelOrdner);
                    /* Prüfung 819 P2-1: der Ordner darüber (/mnt/ext1/user/app) muss noch da sein. Fehlt er auch, ist das Laufwerk abgezogen oder noch nicht wieder da: die Spieldateien
                     * liegen dann noch darauf, und "gelöscht" wäre falsch - wie bis 2.0 bleibt alles */
                    const int sl = txt_letzter(f->KachelOrdner, '/');
                    if (!ordner_da && (sl <= 0 || !s_existiert(k->S, a_kopie_n(A, f->KachelOrdner, (size_t)sl)))) ordner_da = true;
                } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ordner_da = true; } ENDE_VERSUCHE;
                const char *sg = NULL;   /* Prüfung 805 Nr. 1: nimmt Sony dabei ein nicht gewähltes oder gesperrtes Update bzw. Zusatzinhalte mit, bleibt es bei "schon weg" unten */
                if (!ordner_da && sony_teile_frei(k, f, &sg)) {
                    melde(k, VERB(A, TP("  App-Ordner inzwischen weg – die Kachel geht wie eine ohne Dateien: ", "  app folder is gone by now – the tile is handled like one without files: "), f->KachelId));
                    f->KachelOrdner = NULL; sonyOffen = false;
                }
            }
            /* NEU 1.0.6 (da_Chris86 29.10.2026 21:25): Kachel ohne App-Ordner (leere Kachel/Schloss, Kachel-Bilder ohne App) zuerst
             * über Sony mit der geprüften Kennung austragen - der Dienst prüft danach selbst, ob der Menüeintrag weg ist
             * (plattform_ps5.c). Lehnt Sony ab oder antwortet nicht: "Entfernung unvollständig", die Dateien werden wie
             * bisher gelöscht, der Eintrag gilt NICHT als ganz entfernt. */
            if (k->SONY && f->KachelId && !f->KachelOrdner && !f->Gesperrt) {
                const char *g = ""; unsigned art = 0; bool db = false;
                int sa = sony_kachel_auftrag(k, f, VERB(A, "/user/app/", f->KachelId), &g, &art, &db);   /* NEU 1.1 (Schritt 5.3): gemeinsamer Weg */
                if (sa == SA_UNKLAR) {   /* NEU 1.0.7: Einbindung unklar - nichts anfassen */
                    if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielBleibt, f->Gruppe, (void *)1);   /* 01.11.2026 (Prüfung): bleibt das Spiel, bleiben Update/Zusatzinhalt auch */
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", g, ")"));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; if (rm_echt(k)) rm_fehler(k, f);
                    continue;
                }
                if (sa == SA_WEG) { sonyWeg = true; mitSony = true; if (db) dbWeg = true; }   /* db: NEU 1.0.10 */
                else if (sa == SA_OHNE_KACHEL) { resteOhneKachel = true; resteDb = (art & ANTW_DB_AUSGETRAGEN) != 0; resteGrund = g; }   /* NEU 1.0.7: keine Kachel im Menü - die Reste löscht der Ablauf selbst; resteDb: NEU 1.3 */
                /* SA_NEIN und SA_LAEUFT (ohne App-Ordner wartet Sony auf nichts - wie bis 1.0.10): die Kachel bleibt */
                else {
                    bool teil = kachel_bleibt(k, f, g, art, &spielBleibt); if (teil) erg.Teilweise++; else erg.Unveraendert++;
                    if (teil || !anders_bleibt(k, f, "sony")) rm_fehler_g(k, f, "sony", "g-nein");   /* NEU 2.1 (E-0101-02) */
                    continue; }
            }
            if (sonyOffen && !s_existiert(k->S, f->KachelOrdner)) {   /* App-Ordner schon weg (Codex-Prüfung 33): Kachel bleibt evtl. im Menü */
                sonyOffen = false; sonyTeil = true; sonyKz = "g-ohneapp";
                sonyGrund = T("der App-Ordner war schon weg – Sony konnte die Kachel nicht austragen", "the app folder was already gone – Sony could not remove the tile");
            }
            /* Codex-Prüfung 33: Sony nimmt evtl. Update/Zusatzinhalte mit - auch die müssen löschbar sein, und kein Teil des Spiels gesperrt */
            if (sonyOffen && !sony_teile_frei(k, f, &schutzGrund)) sonyOffen = false;
            /* Codex-Prüfung 34: wegen Update/Zusatzinhalt nicht über Sony - dann bleibt die Kachel im Menü (TEILWEISE + Hinweis) */
            if (!sonyOffen && !sonyTeil && k->SONY && f->KachelId && f->KachelOrdner && !f->Gesperrt && s_existiert(k->S, f->KachelOrdner)) {
                bool eigen_frei = true;
                for (int j = 0; j < f->Pfade.n && eigen_frei; j++) if (!(f->Quelle[0] && strcmp(f->Pfade.e[j], f->Quelle) == 0)) {
                    volatile bool fr = false;
                    g_vorab_grund = NULL;
                    VERSUCHE { fr = schutz_vorab(k, f->Pfade.e[j]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fr = false; g_vorab_grund = VERB(A, f->Pfade.e[j], T(" ließ sich nicht prüfen (", " could not be checked ("), ausn_text, ")"); } ENDE_VERSUCHE;
                    if (!fr) { eigen_frei = false; if (!schutzGrund) schutzGrund = g_vorab_grund; }   /* NEU 1.5 (#751) */
                }
                if (eigen_frei) {   /* (sonst meldet das eigene Löschen den Sicherheitsstopp als Fehler) */
                    sonyTeil = true; sonyKz = "g-gesperrt";
                    sonyGrund = T("ein Update oder Zusatzinhalt ist gesperrt oder geschützt – darum nicht über Sony", "an update or add-on is locked or protected – so not via Sony");
                    if (schutzGrund) sonyGrund = VERB(A, sonyGrund, ": ", schutzGrund);   /* NEU 1.5 (#751, Codex-Prüfung 599 P3): welcher Teil */
                }
            }
            /* Codex-Prüfung 32: Sony löscht den ganzen App-Ordner - vorher dieselben Schutzprüfungen wie beim eigenen Löschen.
             * Schlägt eine fehl: nicht über Sony; das eigene Löschen meldet dann den Sicherheitsstopp wie bisher. */
            for (int j = 0; j < f->Pfade.n && sonyOffen; j++) {
                const char *p = f->Pfade.e[j];
                volatile bool frei = false;
                g_vorab_grund = NULL;
                VERSUCHE { frei = schutz_vorab(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; g_vorab_grund = VERB(A, p, T(" ließ sich nicht prüfen (", " could not be checked ("), ausn_text, ")"); } ENDE_VERSUCHE;
                if (!frei) { sonyOffen = false; if (!schutzGrund) schutzGrund = g_vorab_grund; }   /* NEU 1.5 (#751) */
            }
            if (f->Gruppe != NULL && !ist_teil(f, "Spiel") && mt_hat(&sonyLaeuft, f->Gruppe)) {
                sliste nichts = {0};
                teilweise_melden(k, f, &nichts, sl_join(A, &f->Pfade, ", "), TP("Sony löscht das Spiel noch im Hintergrund – später nochmal nachschauen", "Sony is still deleting the game in the background – scan again later"));
                erg.Teilweise++; rm_fehler_g(k, f, "sony", "g-laeuft"); k->TEIL_SONY++;
                continue;
            }
            /* Update/Zusatzinhalt eines Spiels, das Sony gerade entfernt: warten, bis die Ordner weg sind oder sich nicht mehr
             * ändern (Codex-Prüfung 32: sonst Wettlauf mit Sonys Hintergrund-Löschen), höchstens 30 s - dann den Rest selbst */
            if (f->Gruppe != NULL && !ist_teil(f, "Spiel") && mt_hat(&sonyGruppe, f->Gruppe)) {
                mitSony = true;
                bool ruhig = warten_bis_ruhig(k, &f->Pfade, 30);   /* NEU 1.1 (Schritt 4): bis 1.0.10 stand hier eine Abschrift der Warteschleife */
                if (!ruhig) {   /* Sony arbeitet offenbar noch - nicht selbst anfassen (kein Wettlauf) */
                    sliste nichts = {0};
                    teilweise_melden(k, f, &nichts, sl_join(A, &f->Pfade, ", "), TP("Sony löscht das Spiel noch im Hintergrund – später nochmal nachschauen", "Sony is still deleting the game in the background – scan again later"));
                    erg.Teilweise++; rm_fehler_g(k, f, "sony", "g-laeuft"); k->TEIL_SONY++;
                    continue;
                }
            }
            /* NEU 1.1 (Codex-Prüfung 328): Startordner ohne Kachel - direkt vor dem Löschen live bei Sony nachfragen (Menü und app.db). Die
             * Titel-Liste der Suche kann unvollständig gelesen oder inzwischen überholt sein (App neu installiert). Führt Sony die Kennung
             * oder ist das nicht prüfbar: nichts löschen - die Kachel bräuchte ihren Startordner. */
            if (!k->simulation && f->StartRest && f->Pfade.n == 1) {
                const char *id = strrchr(f->Pfade.e[0], '/') + 1;
                volatile antwort q = { 550, "" };
                VERSUCHE { q = s_befehl(k->S, BEF_EINGETRAGEN_FRAGE, id); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); q.code = 550; q.text = ausn_text; } ENDE_VERSUCHE;
                if (q.code != 226) {
                    const char *g = q.code == 200 ? T("Sony führt die App wieder – ihr Startordner bleibt", "Sony lists the app again – its start folder stays")
                                                  : VERB(A, T("ob Sony die App noch führt, ließ sich nicht prüfen – nichts gelöscht: ", "could not check whether Sony still lists the app – nothing deleted: "), antwort_grund(A, q));
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", g, ")"));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; rm_fehler_g(k, f, "sony", "g-nein"); continue;
                }
            }
            /* NEU 1.0.7: leere Einhängeordner in /system_ex - vorher /system_ex für diese Sitzung beschreibbar machen (PS5: nur einmal
             * pro Einschalten; zurückgestellt wird am Ende). Geht das nicht, bleibt der Eintrag mit Grund stehen. */
            if (!k->simulation && f->Pfade.n > 0 && txt_beginnt(f->Pfade.e[0], "/system_ex/")) {
                sysex_bereit(k);
                if (k->SYSEX < 0 && f->NurLeer && anzahl > 1) {   /* F-144: nur leere Ordner - Zeile mit Grund, kein Fehler. Sind sie das Einzige, was gewählt war (Prüfung 827 Nr. 1), steht wie bisher da, warum sie bleiben - sonst hieße es "alles gelöscht" */
                    melde(k, VERB(A, TP("  bleibt      – leerer Einhängeordner ", "  stays      – empty mount folder "), sl_join(A, &f->Pfade, ", "), " (", k->SYSEX_GRUND ? k->SYSEX_GRUND : "?", ")"));
                    continue;
                }
                if (k->SYSEX < 0) {
                    sliste nichts = {0};
                    teilweise_melden(k, f, &nichts, sl_join(A, &f->Pfade, ", "), k->SYSEX_GRUND);
                    erg.Teilweise++; rm_fehler_g(k, f, "sysex", "g-sysex");
                    continue;
                }
            }
            /* NEU 1.0.7 (da_Chris86 31.10.2026 23:32): Eintrag mit Kachel im Menü, der nicht über Sony gehen kann (ShadowMount nicht
             * sicher angehalten, App-Ordner schon weg, Update/Zusatzinhalt gesperrt, Geschütztes im App-Ordner ...) - nichts löschen.
             * Bis 1.0.6 wurden die Dateien trotzdem gelöscht und die Kachel blieb als Geisterkachel. */
            if (k->SONY && f->KachelId && !f->Gesperrt && !sonyOffen && !sonyWeg && !resteOhneKachel) {
                /* NEU 1.1 (Bestandsaufnahme 14.11.2026): Rückgabe auswerten wie an den anderen Stellen - meldet die Zeile TEILWEISE, zählt sie auch so */
                const char *sg = T("die Schutzprüfung lässt Sonys Deinstallation hier nicht zu", "the protection check does not allow Sony's uninstall here");
                if (schutzGrund) sg = VERB(A, sg, ": ", schutzGrund);   /* NEU 1.5 (#751): mit Pfad und Grund */
                if (kachel_bleibt(k, f, sonyGrund[0] ? sonyGrund : sg, sonyArt, &spielBleibt))
                    erg.Teilweise++;
                else erg.Unveraendert++;
                if (rm_echt(k)) rm_fehler(k, f);
                continue;
            }
            volatile bool sonyNein = false;
            sliste leerRest = {0};   /* NEU 1.5 (Punkt 25) */
            volatile bool restDatei = false;   /* NEU 2.1 (F-128) */
            sliste unlesbarRest = {0}; volatile int unlesbarWeg = 0;   /* NEU 2.0 (#3005): Ordner, die die PS5 nicht lesen kann; so viel ging daneben weg */
            volatile bool spielstandBleibt = false; const char *volatile spielstandGrund = "";   /* NEU 1.0.7: Spielstand in diesem Eintrag ließ sich nicht austragen */   /* NEU 1.0.7: Sony hat die Kachel nicht (nachweislich) ausgetragen - ab da nichts mehr löschen */
            /* NEU 1.0.7 (da_Chris86 01.11.2026): bei "Spiel + Kachel" (ShadowMount) erst die Kachel über Sony, die Spieldatei ZULETZT.
             * Lehnt Sony ab, wird so gar nichts gelöscht (bis 1.0.6: Spieldatei schon weg, Kachel blieb als Geisterkachel). Scheitert
             * danach das Löschen der Spieldatei, ist die Kachel weg und das Spiel noch da - ShadowMount legt die Kachel beim nächsten
             * Start wieder an (keine Geisterkachel). Über Sony geht es nur, wenn ShadowMount angehalten ist (siehe oben). */
            sliste reihe = f->Pfade;
            if (k->SONY && f->Quelle[0]) {   /* ohne Sonys Dienst (PC, Windows) bleibt die alte Reihenfolge */
                sliste r = {0}; int nq = 0;
                for (int j = 0; j < f->Pfade.n; j++) { if (strcmp(f->Pfade.e[j], f->Quelle) == 0) nq++; else sl_add(A, &r, f->Pfade.e[j]); }
                for (int j = 0; j < nq; j++) sl_add(A, &r, f->Quelle);
                reihe = r;
            }
            {   /* NEU 1.5 (Codex-Prüfung 598, P2, Rückmeldung #744): ist der Ordner einer App in Teilpfade zerlegt (eingeblendetes folder-source,
                 * kern_suche.c ohne_eingeblendete_ordner), kommt sce_sys zuletzt - davor erkennt der Besitzer-Weg den App-Ordner an
                 * sce_sys/param.json (wie zugriff_datei.c baum_loeschen). Eine Spieldatei, die oben ans Ende kam, bleibt ganz hinten. */
                sliste r = {0}, s = {0}, q = {0};
                for (int j = 0; j < reihe.n; j++) {
                    const char *p = reihe.e[j], *b = strrchr(p, '/');
                    if (k->SONY && f->Quelle[0] && strcmp(p, f->Quelle) == 0) sl_add(A, &q, p);
                    else if ((b && strcmp(b + 1, "sce_sys") == 0) || strstr(p, "/sce_sys/")) sl_add(A, &s, p);   /* Codex-Prüfung 599 P2: auch Teile darin (sce_sys/param.json einzeln) */
                    else sl_add(A, &r, p);
                }
                if (s.n > 0) { for (int j = 0; j < s.n; j++) sl_add(A, &r, s.e[j]); for (int j = 0; j < q.n; j++) sl_add(A, &r, q.e[j]); reihe = r; }
            }
            for (int j = 0; j < reihe.n; j++) {
                const char *p = reihe.e[j];
                if (sonyOffen && !(f->Quelle[0] && strcmp(p, f->Quelle) == 0)) {
                    sonyOffen = false;
                    const char *g = ""; unsigned art = 0; bool db = false;
                    int sa = sony_kachel_auftrag(k, f, f->KachelOrdner, &g, &art, &db);   /* NEU 1.1 (Schritt 5.3): gemeinsamer Weg */
                    if (sa == SA_WEG) { sonyWeg = true; if (db) dbWeg = true; leerSony = k->SonyLeerStehen; }   /* db: NEU 1.0.10 - aus Sonys Datenbank, dann die Dateien wie sonst */
                    else if (sa == SA_OHNE_KACHEL) {   /* NEU 1.0.7: keine Kachel im Menü - die Reste löscht der Ablauf selbst; resteDb: NEU 1.3 */
                        resteOhneKachel = true; resteDb = (art & ANTW_DB_AUSGETRAGEN) != 0; resteGrund = g;
                        /* NEU 1.5 (Codex-Prüfung 602, P2): seit 1.5 hängen Zusatzinhalte (/user/addcont/<ID>) auch an ShadowMount-Kacheln. Löscht der
                         * Ablauf sie hier selbst, erst aus Sonys Liste austragen (zusatz_sony, wie bei einem Zusatzinhalt ohne Spiel) - sonst bliebe
                         * ein Zusatzinhalt ohne Dateien in Sonys Liste. Lehnt Sony ab: der ganze Eintrag bleibt; teilweise: teilweise. */
                        if (!k->simulation) {
                            const char *zg = ""; volatile bool zsw = false;
                            int zs = zusatz_sony(k, f, &zg, &zsw);
                            /* Codex-Prüfung 603 (4): hat Sony die Kachel schon aus der Datenbank ausgetragen (resteDb), ist das teilweise, nicht unverändert */
                            if (zs == 1) { if (resteDb) sonyHaengt = true; else sonyUnveraendert = true; sonyGrund = VERB(A, zg, TP(" – die Dateien bleiben, damit kein Zusatzinhalt ohne Dateien in Sonys Liste steht", " – the files stay so no add-on without files is left in Sony's list")); break; }
                            if (zs == 2) { sonyHaengt = true; sonyGrund = zg; break; }
                        }
                    }
                    else if (sa == SA_LAEUFT) { sonyHaengt = true; sonyGrund = g; break; }   /* nicht selbst weiterlöschen */
                    else if (sa == SA_UNKLAR) { sonyUnveraendert = true; sonyGrund = g; break; }   /* NEU 1.0.7: Einbindung unklar - Rest unverändert */
                    else { sonyNein = true; sonyGrund = g; sonyArt = art; break; }
                }
                /* NEU 1.0.7 (da_Chris86 01.11.2026): Spielstand-Ordner in einem anderen Eintrag (z. B. Jailbreak-Spiel samt Spielstand) -
                 * erst aus Sonys Spielstand-Liste austragen (nach Sonys Kachel-Auftrag), sonst bliebe ein leerer Eintrag. Geht das nicht,
                 * bleiben der Spielstand und alles danach. */
                if (f->Art != ART_SPIELSTAND && zugriff_spielstand_pfad(p, NULL, NULL, NULL) && s_existiert(k->S, p)) {
                    const char *volatile sg2 = ""; volatile int sr2 = 0;
                    k->SS_OFFEN = false;   /* Prüfung 678 P3-3 */
                    VERSUCHE { const char *g2 = ""; sr2 = spielstand_ordner_austragen(k, p, &g2); sg2 = g2; }
                    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sr2 = 0; sg2 = ausn_text; } ENDE_VERSUCHE;
                    if (!sr2) { spielstandBleibt = true; spielstandGrund = sg2; break; }
                }
                volatile bool leerWeg = true;   /* NEU 1.5 (Punkt 25): leere Ordner einzeln - einer, der bleibt, hält die anderen nicht auf */
                VERSUCHE {
                    if (f->NurLeer) leerWeg = leeren_ordner_loeschen(k, p);
                    else if (!loeschen(k, p)) {
                        if (g_unlesbar_rest) { sl_add(A, &unlesbarRest, g_unlesbar_rest); unlesbarWeg += g_unlesbar_weg; if (g_rest_datei) restDatei = true; }   /* NEU 2.0 (#3005): sonst alles weg - weiter */
                        else ok = false;
                    }
                } FANGE {
                    if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN();
                    ok = false;
                    melde(k, VERB(A, "    (", p, " : ", ausn_text, ")"));
                    /* Steht die Verbindung noch? Kurz nachfragen. */
                    VERSUCHE { if (s_befehl(k->S, BEF_NOOP, NULL).code != 200) verloren = true; } FANGE { verloren = true; } ENDE_VERSUCHE;
                } ENDE_VERSUCHE;
                if (ok && f->NurLeer && !leerWeg) { sl_add(A, &leerRest, p); continue; }
                if (ok && !f->NurLeer && g_unlesbar_rest) { g_unlesbar_rest = NULL; continue; }   /* NEU 2.0 (#3005) */
                /* Der Rest des Eintrags nur, wenn das Vorherige wirklich weg ist */
                if (!ok) break;
                sl_add(A, &geloescht, p);
            }
            /* NEU 1.5 (Arbeitsplan Punkt 25, #482 "empty ShadowMount mount folders (16) could not be deleted completely"): bis 1.4 hörte der
             * Eintrag beim ersten hängenden Ordner auf. Jetzt: alle versucht; ist mindestens einer weg, zählt es als TEILWEISE mit dem Rest
             * und Grund im Protokoll. Bleiben alle, ist es wie bisher ein Fehler. */
            if (ok && f->NurLeer && leerRest.n > 0) {
                if (geloescht.n == 0) ok = false;
                else {
                    teilweise_melden(k, f, &geloescht, sl_join(A, &leerRest, ", "),
                                     a_fmt(A, TP("%d von %d leeren Ordnern entfernt, der Rest ließ sich nicht entfernen (Grund steht darüber)", "%d of %d empty folders removed, the rest could not be removed (reason above)"),
                                           geloescht.n, geloescht.n + leerRest.n));
                    erg.Teilweise++; rm_fehler_g(k, f, "datei", "g-leer");
                    continue;
                }
            }
            if (ok && unlesbarRest.n > 0 && !spielstandBleibt && !sonyNein && !sonyHaengt && !sonyUnveraendert && !sonyTeil) {   /* NEU 2.0 (#3005) */
                const char *ug = restDatei ? TP("die PS5 lehnt das Löschen davon ab (Grund steht darüber) – alles andere ist gelöscht", "the PS5 refuses to delete it (reason above) – everything else is deleted")
                               : TP("die PS5 kann diesen Ordner selbst nicht lesen (vermutlich beschädigt), darum lässt er sich nicht entfernen – alles andere ist gelöscht",
                                    "the PS5 itself cannot read this folder (probably damaged), so it cannot be removed – everything else is deleted");
                if (geloescht.n == 0 && unlesbarWeg == 0 && !sonyWeg && !dbWeg && !resteDb) {   /* es war nur noch er übrig */
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", sl_join(A, &unlesbarRest, ", "),
                                  restDatei ? TP(" – die PS5 lehnt das Löschen davon ab; alles andere ist schon weg)", " – the PS5 refuses to delete it; everything else is already gone)")
                                  : TP(" – die PS5 kann diesen Ordner selbst nicht lesen; alles andere ist schon weg)", " – the PS5 itself cannot read this folder; everything else is already gone)")));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; rm_fehler_g(k, f, "datei", "g-teil");
                    continue;
                }
                teilweise_melden(k, f, &geloescht, sl_join(A, &unlesbarRest, ", "), ug);
                /* Prüfung 756: genau nachzählen; geht das wegen des unlesbaren Ordners nicht, die Größe von vorher (er zählte da auch nicht mit) */
                if (frei_teilweise(k, f, &erg) == 0 && f->HatGroesse && !k->simulation) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; }
                if (sonyWeg && f->KachelId) mt_setze(A, &kachelWeg, f->KachelId, (void *)1);
                erg.Teilweise++; rm_fehler_g(k, f, "datei", "g-teil");
                continue;
            }
            if (ok && spielstandBleibt) {   /* NEU 1.0.7: Spielstand ließ sich nicht austragen - er und der Rest bleiben */
                if (geloescht.n == 0 && !sonyWeg && !resteDb && unlesbarWeg == 0) {   /* resteDb (Prüfung 757 B2): Sony hat schon ausgetragen - dann teilweise, nicht "nichts gelöscht" */
                    if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielBleibt, f->Gruppe, (void *)1);
                    melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", spielstandGrund, TP(" – nichts gelöscht)", " – nothing deleted)")));
                    sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++;
                    if (k->SS_OFFEN) { rm_kein_fehler(k, f, "ss", "g-spoffen"); k->UNV_SSO++; }   /* Prüfung 678 P3-3: Spiel offen */
                    else if (!anders_bleibt(k, f, "ss")) rm_fehler_g(k, f, "ss", "g-nein");
                    continue;
                }
                sliste rest = {0};
                for (int j = 0; j < f->Pfade.n; j++) if (!sl_enthaelt(&geloescht, f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
                teilweise_melden(k, f, &geloescht, sl_join(A, &rest, ", "), VERB(A, TP("der Spielstand bleibt: ", "the saved data stays: "), spielstandGrund));
                erg.Teilweise++; rm_fehler_g(k, f, "ss", "g-nein");
                continue;
            }
            if (ok && sonyNein) {                       /* NEU 1.0.7: Sony hat die Kachel nicht ausgetragen */
                if (geloescht.n == 0) {
                    bool teil = kachel_bleibt(k, f, sonyGrund, sonyArt, &spielBleibt); if (teil) erg.Teilweise++; else erg.Unveraendert++;
                    if (teil || !anders_bleibt(k, f, "sony")) rm_fehler_g(k, f, "sony", "g-nein");   /* NEU 2.1 (E-0101-02) */
                    continue; }
                /* Absicherung - kommt seit 1.0.7 nicht mehr vor: Sony wird vor der ersten Datei beauftragt, die Spieldatei geht zuletzt */
                sliste rest = {0};
                for (int j = 0; j < f->Pfade.n; j++) if (!sl_enthaelt(&geloescht, f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
                teilweise_melden(k, f, &geloescht, sl_join(A, &rest, ", "), VERB(A, sonyGrund, TP(" – die Kachel und ihre Dateien bleiben", " – the tile and its files stay")));
                erg.Teilweise++; rm_fehler_g(k, f, "sony", "g-nein");
                sl_add(A, &k->GEISTER, geist_name(k, f));
                continue;
            }
            if (ok && sonyUnveraendert) {               /* NEU 1.0.7: Sony-Teil meldet unklare Einbindung - der Rest bleibt */
                if (ist_teil(f, "Spiel") && f->Gruppe) mt_setze(A, &spielBleibt, f->Gruppe, (void *)1);   /* 01.11.2026 (Prüfung): bleibt das Spiel, bleiben Update/Zusatzinhalt auch */
                sliste rest = {0};
                for (int j = 0; j < f->Pfade.n; j++) if (!sl_enthaelt(&geloescht, f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
                melde(k, VERB(A, TP("  unverändert   ", "  unchanged   "), f->Text, "   (", sonyGrund, ")"));
                if (geloescht.n) melde(k, VERB(A, TP("    schon gelöscht: ", "    already deleted: "), sl_join(A, &geloescht, ", ")));
                sl_add(A, &k->UNVERAENDERT, f->Text); erg.Unveraendert++; rm_fehler_g(k, f, "sony", "g-mount");
                continue;
            }
            if (ok && sonyHaengt) {                     /* NEU 1.0.6: Sony arbeitet noch - der Rest bleibt vorerst */
                if (f->Gruppe != NULL) mt_setze(A, &sonyLaeuft, f->Gruppe, (void *)1);
                sliste rest = {0};
                for (int j = 0; j < f->Pfade.n; j++) if (!sl_enthaelt(&geloescht, f->Pfade.e[j])) sl_add(A, &rest, f->Pfade.e[j]);
                teilweise_melden(k, f, &geloescht, sl_join(A, &rest, ", "), sonyGrund);
                erg.Teilweise++; rm_fehler_g(k, f, "sony", "g-laeuft"); k->TEIL_SONY++;
                continue;
            }
            if (ok && sonyTeil) {                       /* NEU 1.0.6: Dateien weg, Kachel bleibt */
                teilweise_melden(k, f, &geloescht, VERB(A, TP("der Eintrag im PS5-Menü (Kachel)", "the entry in the PS5 menu (tile)"), unlesbarRest.n ? ", " : "", unlesbarRest.n ? sl_join(A, &unlesbarRest, ", ") : ""), sonyGrund);
                erg.Teilweise++; rm_fehler_g(k, f, "sony", sonyKz);
                sl_add(A, &k->GEISTER, geist_name(k, f));
                if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                continue;
            }
            if (ok && f->AufnSpiel && !k->simulation) aufn_leere_ordner(k, f, &erg);   /* NEU 2.0 (B5/B10) */
            if (ok && sauber) {   /* NEU 1.0.7: Aufnahmen über Sonys Löschdienst / Spielstand samt Eintrag in der Spielstand-Liste */
                rm_ok(k, f, sauber == 1 ? "med" : sauber == 3 ? "reste" : "ss");   /* NEU 1.0.10 */
                melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), f->Text,
                              sauber == 1 ? TP("   (über Sonys Löschdienst – kein leerer Eintrag in der Mediengalerie)", "   (via Sony's delete service – no empty entry in the Media Gallery)")
                            : sauber == 3 ? TP("   (keine Aufnahme mehr darin – nur Reste)", "   (no capture left in it – leftovers only)")
                            : f == k->SS_OHNE_EINTRAG ? TP("   (Sony kannte diesen Spielstand nicht – es gab keinen Eintrag in der Spielstand-Liste)", "   (Sony did not know this saved data – there was no entry in the saved data list)")
                                          : TP("   (samt Eintrag in der Spielstand-Liste – kein leerer Eintrag)", "   (including its entry in the saved data list – no empty entry)")));
                if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                pl_add(A, &tool_weg, f);   /* Codex 612 (P2): auch hier nachprüfen */ 
                continue;
            }
            if (ok && resteOhneKachel) {   /* NEU 1.0.7 (da_Chris86 01.11.2026): nicht im PS5-Menü - die Reste direkt gelöscht */
                rm_ok(k, f, "reste");   /* NEU 1.0.10 (z. B. der Tekken-7-Weg) */
                if (f->KachelId) mt_setze(A, &kachelWeg, f->KachelId, (void *)1);
                melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), f->Text,
                              /* NEU 1.8 (da_Chris86 10.12.2026, #1443): nennt die Plattform, seit wann die Reste liegen ("Rest eines Spiels, dessen
                               * Dateien am ... gelöscht wurden"), steht ihr Text da - der Nutzer sieht, dass die Reste nicht von PS5 Cleanup stammen */
                              resteDb ? (txt_beginnt(resteGrund, TP("Rest eines Spiels, dessen", "leftover of a game whose")) || txt_beginnt(resteGrund, TP("Sony führt dieses Spiel nicht mehr", "Sony no longer lists this game")) ? VERB(A, "   (", resteGrund, ")")
                                         : TP("   (Rest eines an Sony vorbei gelöschten Spiels – aus Sonys Datenbank ausgetragen)", "   (leftover of a game deleted outside Sony – removed from Sony's database)"))
                                      : TP("   (war nicht im PS5-Menü eingetragen – Reste ohne Kachel)", "   (was not listed in the PS5 menu – leftovers without a tile)")));
                if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                if (sm_einhaengeordner_weg(k, f, &geloescht, true)) erg.Teilweise++;   /* Codex-Prüfung 54 */
                if (zwischenordner_weg(k, f, &erg)) verloren = true;   /* NEU 1.0.9 */
                pl_add(A, &tool_weg, f);   /* Codex 612 (P2): auch hier nachprüfen */ 
                continue;
            }
            if (ok && (sonyWeg || (mitSony && k->WAR_SCHON_WEG >= f->Pfade.n))) {   /* NEU 1.0.6: über Sony entfernt */
                rm_ok(k, f, "sony");   /* NEU 1.0.10 */
                if (f->KachelId) mt_setze(A, &kachelWeg, f->KachelId, (void *)1);
                if (sonyWeg && !dbWeg && f->Gruppe != NULL) mt_setze(A, &sonyGruppe, f->Gruppe, (void *)1);
                if (sonyWeg && !dbWeg && leerSony && f->Gruppe != NULL) mt_setze(A, &leerGruppe, f->Gruppe, (void *)1);   /* NEU 1.8 (Prüfung 656 B3) */
                /* 1.9 (da_Chris86 20.12.2026 19:08): bei einem ShadowMount-Spiel, dessen Spieldatei bleibt, las sich "gelöscht USB-Laufwerk – ..." so, als
                 * wäre auf dem USB-Laufwerk etwas gelöscht worden - weg ist nur die Kachel (sie liegt intern) */
                const char *zeile = f->Text;
                if (sonyWeg && !dbWeg && f->Quelle[0] && txt_endet(f->Text, kern_sm_ohne())) {
                    const int o = kern_pfad_ort(f->Quelle); const char *v = kern_ort_vorsatz(o), *b = f->TextBasis ? f->TextBasis : "";
                    if (v[0] && !strncmp(b, v, strlen(v))) b += strlen(v);
                    zeile = VERB(A, TP("Kachel von ", "tile of "), b, o == ORT_USB_LAUFWERK ? TP(" – das Spiel bleibt auf dem USB-Laufwerk", " – the game stays on the USB drive")
                                                                  : o == ORT_ERW ? TP(" – das Spiel bleibt auf dem erweiterten Speicher", " – the game stays on the extended storage")
                                                                  : o == ORT_M2 ? TP(" – das Spiel bleibt auf der M.2-SSD", " – the game stays on the M.2 SSD") : TP(" – das Spiel bleibt", " – the game stays"));
                }
                melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), zeile,
                              dbWeg ? TP("   (Sony lehnte ab – die Kachel wurde gezielt aus Sonys Datenbank ausgetragen; steht sie noch im Menü, die PS5 neu starten)",
                                        "   (Sony refused – the tile was removed from Sony's database in a targeted way; if it is still in the menu, restart the PS5)")
                                    : sonyWeg ? TP("   (Kachel über Sony entfernt)", "   (tile removed via Sony)") : TP("   (mit dem Spiel über Sony)", "   (with the game via Sony)")));
                if (dbWeg) kachel_db_hinweis(k, f);
                if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
                if (sm_einhaengeordner_weg(k, f, &geloescht, sonyWeg)) erg.Teilweise++;   /* NEU 03.11.2026 (17:50: auch "nur Kachel") */
                if (zwischenordner_weg(k, f, &erg)) verloren = true;   /* NEU 1.0.9 */
                pl_add(A, &tool_weg, f);   /* Codex 612 (P2): auch hier nachprüfen */ 
                continue;
            }
            if (ok && k->WAR_SCHON_WEG >= f->Pfade.n) { rm_ok(k, f, "weg"); if (f->KachelId) mt_setze(A, &kachelWeg, f->KachelId, (void *)1); if (zusatzSony && f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }   /* 2.0 (#2859: 26,1 GB gewählt, 596,9 MB freigeräumt - Sony hatte den Zusatzinhalt entfernt, er fehlte im Freigeräumt) */
                                                     melde(k, zusatzSony ? VERB(A, TP("  gelöscht   ", "  deleted   "), f->Text, TP("   (über Sony – auch aus Sonys Zusatzinhalt-Liste)", "   (via Sony – also from Sony's add-on list)"))
                                                                                                                                                                       : VERB(A, TP("  war schon weg   ", "  already gone   "), f->Text)); if (zwischenordner_weg(k, f, &erg)) verloren = true; continue; }   /* 1.0.9: zwischenordner_weg */
            if (ok) {
                rm_ok(k, f, "datei");   /* NEU 1.0.10 */
                melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), f->Text));
                /* 1.5 (Codex-Prüfung 595 (P2)): auch ein Payload im Ordner des Payload Managers - der läuft jetzt weiter und könnte ihn mit einem
                 * schon laufenden Download gleich wieder anlegen; dann ehrlich TEILWEISE statt "alles gelöscht" */
                pl_add(A, &tool_weg, f);   /* NEU 1.0.8 (3.5) - NEU 1.6 (Fundament, Codex 610 C): JEDER gelöschte Eintrag wird nachgeprüft, nicht nur Tool-Daten und Payloads */
                if (f->KachelId) mt_setze(A, &kachelWeg, f->KachelId, (void *)1);
                if (sm_einhaengeordner_weg(k, f, &geloescht, false)) erg.Teilweise++;   /* NEU 03.11.2026 */
                if (zwischenordner_weg(k, f, &erg)) verloren = true;   /* NEU 1.0.9 */
                if (f->HatGroesse) { erg.Frei.Bytes += f->Bytes; erg.Frei.Dateien += f->Dateien; erg.Frei.Ordner += f->Ordner; }
            } else {
                melde(k, VERB(A, TP("  FEHLER      ", "  ERROR      "), f->Text, TP(" (konnte nicht ganz gelöscht werden)", " (could not be deleted completely)"))); erg.Fehler++; rm_fehler_g(k, f, "datei", "g-loesch");
                /* NEU 1.0.8 (Arbeitsplan 3.5): was davon doch gelöscht ist, zählt zum Freigeräumt; bei einem Tool der Hinweis, dass es laufen könnte */
                long long teil = frei_teilweise(k, f, &erg);
                if (teil > 0) melde(k, VERB(A, TP("    davon gelöscht: ", "    of which deleted: "), kern_groesse_text(A, teil)));
                if (tool_eintrag(f) && !zugriff_rechte_kaputt && g_schutzstopps == schutzVorher && g_rechte_stopps == rechteVorher) melde(k, TP("    Läuft dieses Tool gerade? Dann zuerst beenden – am einfachsten die PS5 neu starten und das Tool nicht laden – und danach nochmal löschen.",
                                                "    Is this tool running right now? Then stop it first – easiest: restart the PS5 without loading the tool – and delete again afterwards."));
                if (sauber == 2) melde(k, TP("    (die Einträge in der Spielstand-Liste sind schon ausgetragen – die übrigen Dateien zeigt die PS5 nirgends an)",
                                            "    (the entries in the saved data list are already removed – the PS5 does not show the remaining files anywhere)"));
                if (ist_teil(f, "Spiel")) mt_setze(A, &spielFehlt, f->Gruppe, (void *)1);
            }
        }
    }
    ps4tr_nachtragen(k, !verloren && !rechte_weg);   /* NEU 2.1 (F-116) */
    /* NEU 1.9 (Prüfung 682 (1)): ist von den PS4-Trophäen eines Kontos nach diesem Lauf nur ein Teil weg (ein Teil scheiterte), sagen, was zu tun ist */
    for (int i = 0; i < ps4Begonnen.n; i++)
        if (kern_ps4tr_rest(k, ps4Begonnen.e[i].k)) {
            melde(k, TP("  Hinweis: Die PS4-Trophäen eines Kontos sind nur zum Teil gelöscht. Starte PS5 Cleanup noch einmal und lösche den Rest – sonst kann die PS5 die Trophäen nicht anzeigen.",
                        "  Note: the PS4 trophies of an account are only partly deleted. Start PS5 Cleanup again and delete the rest – otherwise the PS5 cannot show the trophies."));
            break;
        }
    if (zeit_f && jetzt() - zeit_t0 >= 10.0) melde(k, a_fmt(A, TP("Zeit: Eintrag %.0f s – %s", "Time: entry %.0f s – %s"), jetzt() - zeit_t0, zeit_f->Text));   /* NEU 1.5 (#783) */
    if (jetzt() - zeit_start >= 10.0) melde(k, a_fmt(A, TP("Zeit: Löschen %.0f s", "Time: deleting %.0f s"), jetzt() - zeit_start));
    /* NEU 1.0.8 (Arbeitsplan 3.5, Hinweis "Tool läuft gerade"): ist ein gelöschter Daten-Ordner eines Tools kurz darauf wieder da, läuft das
     * Tool vermutlich und legt ihn neu an - dann sagen, was zu tun ist (nur ein Hinweis, nichts wird nochmal gelöscht) */
    /* NEU 1.0.9: beim letzten Eintrag passiert - 1.0.10 (Codex-Prüfungen 126/147): als Fehler, aber nur einmal */
    rechte_nachsehen(k, &rechte_weg, &erg, &bearbeitet, erg.Fehler > fehler_vor_letztem);
    if (!verloren && !rechte_weg && tool_weg.n > 0 && !k->simulation) {
        warte(k, 1500);
        /* Codex 612 (P2): erster Blick für alle; was wieder da ist, bekommt EINEN zweiten Blick 2 s später (Sony entfernt manches verzögert) -
         * gemeldet wird nur, was dann noch da ist. Ließ sich ein Eintrag nicht prüfen: ehrlich TEILWEISE statt still "alles gelöscht". */
        char *wd = a_hole(A, (size_t)tool_weg.n), *up = a_hole(A, (size_t)tool_weg.n); bool einer = false;
        const char **wp = a_hole(A, (size_t)tool_weg.n * sizeof *wp);   /* NEU 2.1 (#3646, #3970): der Pfad, der wieder da ist - ohne ihn war nicht zu sehen, was */
        for (int blick = 0; blick < 2; blick++) {
            if (blick == 1) { if (!einer) break; warte(k, 2000); }
            for (int i = 0; i < tool_weg.n; i++) {
                if (blick == 1 && !wd[i]) continue;
                eintrag *f = tool_weg.e[i];
                volatile bool w = false, u = false;
                for (int j = 0; j < f->Pfade.n && !w; j++) {
                    VERSUCHE { w = s_existiert(k->S, f->Pfade.e[j]); if (w) wp[i] = f->Pfade.e[j]; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); u = true; } ENDE_VERSUCHE;
                }
                wd[i] = w; up[i] = blick == 0 ? u : (up[i] || u);
                if (w) einer = true;
            }
        }
        for (int i = 0; i < tool_weg.n; i++) {
            eintrag *f = tool_weg.e[i];
            bool wieder = wd[i];
            if (!wieder && up[i]) {
                melde(k, VERB(A, TP("  TEILWEISE   ", "  PARTLY   "), f->Text,
                              TP(" – ob es weg geblieben ist, ließ sich danach nicht mehr prüfen (Lesefehler). Bitte nochmal nachschauen.",
                                " – whether it stayed gone could not be checked afterwards (read error). Please scan again.")));
                erg.Teilweise++;
            }
            /* NEU 1.1 (Bestandsaufnahme 14.11.2026): bisher nur ein Hinweis - oben stand dann "alles Ausgewählte ist gelöscht", obwohl der
             * Ordner wieder da ist. Jetzt TEILWEISE (gezählt); gelöscht wird weiterhin nichts nochmal. */
            if (wieder && !f->WichtigEigen && (f->Art == ART_TOOL_DATEN || f->Art == ART_TOOL_DATEN_WICHTIG || pldm_payload(f))) {
                melde(k, VERB(A, TP("  TEILWEISE   ", "  PARTLY   "), f->Text,
                              TP(" ist gleich wieder da – das Tool läuft vermutlich gerade und legt seinen Ordner neu an. Beende es (am einfachsten: PS5 neu starten und das Tool nicht laden) und lösche dann nochmal.",
                                " is back right away – the tool is probably running and recreates its folder. Stop it (easiest: restart the PS5 without loading the tool) and delete again.")));
                erg.Teilweise++;
            } else if (wieder) {   /* NEU 1.6 (Fundament): allgemein - nachweisbar statt "alles gelöscht" */
                melde(k, VERB(A, TP("  TEILWEISE   ", "  PARTLY   "), f->Text,
                              TP(" ist nach dem Löschen gleich wieder da – ein laufendes Programm oder das System hat es neu angelegt. Gelöscht wird nichts nochmal.",
                                " is back right after deleting – a running program or the system created it again. Nothing is deleted again.")));
                erg.Teilweise++;
            }
            if (wieder && wp[i]) melde(k, a_fmt(A, TP("    wieder da: %s", "    back again: %s"), wp[i]));
        }
    }
    if (verloren)
        melde(k, TP("FEHLER: Die Verbindung zur PS5 ist abgerissen – der Rest wurde nicht gelöscht. Bitte neu verbinden.", "ERROR: The connection to the PS5 dropped – the rest was not deleted. Please connect again."));
    else if (!rechte_weg) {   /* 1.0.9: nach dem Sicherheitsstopp auch keine leeren Ordner mehr */
        /* Codex-Prüfung 79: nach "Anhalten" nur für Einträge, die an der Reihe waren - die übrigen bleiben ganz unverändert, auch ein
         * leerer Ordner ihres Spiels (z. B. /user/addcont/<Spiel>). Ohne Anhalten wie bisher alle gewählten. */
        const pliste *nachlauf = erg.Angehalten ? &bearbeitet : &gewaehlt;
        /* Ordner, die nur wegen ShadowMount-Spielen einzeln gelistet waren und
         * jetzt leer sind, auch entfernen (innerste zuerst). */
        for (int i = k->AUFGEKLAPPT.n - 1; i >= 0; i--) {
            const char *o = k->AUFGEKLAPPT.e[i];
            const char *oz = VERB(A, o, "/");
            bool betroffen = false;
            for (int g = 0; g < nachlauf->n && !betroffen; g++) { eintrag *f = nachlauf->e[g]; for (int j = 0; j < f->Pfade.n; j++) if (txt_beginnt(f->Pfade.e[j], oz)) { betroffen = true; break; } }
            if (betroffen && leeren_ordner_entfernen(k, o)) erg.Teilweise++;
        }
        /* Ordner von Spielen, deren Teile gelöscht wurden und die jetzt leer sind */
        for (int g = 0; g < k->LEER_DANACH.n; g++) {
            const char *gr = k->LEER_DANACH.e[g].k;
            bool dabei = false;
            for (int i = 0; i < nachlauf->n; i++) { eintrag *f = nachlauf->e[i]; if (f->Gruppe != NULL && h_gleich(f->Gruppe, gr)) { dabei = true; break; } }
            if (!dabei) continue;
            /* Codex-Prüfungen 80/81: das Spiel bleibt (Sony hat abgelehnt, unklare Einbindung, PS4-Schutz) oder ließ sich nicht löschen -
             * dann bleiben auch seine Ordner */
            if (mt_hat(&spielBleibt, gr) || mt_hat(&spielFehlt, gr) || mt_hat(&spielGeschuetzt, gr)) continue;
            sliste *os = k->LEER_DANACH.e[g].v;
            for (int i = 0; i < os->n; i++) if (leeren_ordner_entfernen(k, os->e[i])) erg.Teilweise++;
        }
        /* NEU 1.0.10 (PS5-Test 13.11.2026 12:25, Playden ganz gelöscht - /mnt/ext1/playden blieb leer zurück): ein Eintrag im Ordner eines
         * bekannten Programms auf M.2/USB (z. B. /mnt/ext1/playden/games) - die Ordner darüber bis einschließlich des Programm-Ordners gehen
         * mit, wenn sie danach leer sind (innerste zuerst, nur leer: RMD - sonst bleiben sie) */
        /* smo (oben, vor dem Löschen gelesen): Suchordner von ShadowMount - SpielQuellen sind Spieldateien, nicht die Suchordner */
        for (int g = 0; g < nachlauf->n; g++) {
            eintrag *f = nachlauf->e[g];
            for (int j = 0; j < f->Pfade.n; j++) {
                htreffer m = h_mt(A, f->Pfade.e[j], "^(/mnt/(?:ext|usb)\\d+/([^/]+))/.+$");
                /* NEU 1.7 (PS5-Test 08.12.2026: nach /mnt/ext1/testprog_99792/NPXS40087 blieb /mnt/ext1/testprog_99792 leer zurück und stand beim
                 * nächsten Nachschauen als "leerer Ordner" da): auch ein unbekannter Ordner direkt auf M.2/USB - das Nachschauen klappt ihn auf,
                 * sind alle seine Teile gelöscht, geht er leer mit. Nie Sonys Bereiche auf der M.2 und nie die Suchordner von ShadowMount. */
                bool oben_frei = m.ok && !h_m(m.gr[1], "^/mnt/ext\\d+/(user|system|sce_)") && !h_m(m.gr[2], "(?i)^(homebrew|backports|prosperostore)$")
                                 && !sl_enthaelt(&k->SpielQuellen, m.gr[1]);
                for (int s = 0; oben_frei && s < smo.n; s++)   /* ein Suchordner von ShadowMount (oder ein Ordner darüber) bleibt, auch leer */
                    if (txt_gleich(smo.e[s], m.gr[1]) || (txt_beginnt(smo.e[s], m.gr[1]) && smo.e[s][strlen(m.gr[1])] == '/')) oben_frei = false;
                if (!m.ok || !(kern_ordner_bekannt(m.gr[2]) || oben_frei)) continue;
                size_t lw = strlen(m.gr[1]);
                const char *o = f->Pfade.e[j];
                for (int tiefe = 0; tiefe < 64; tiefe++) {
                    const char *sl = strrchr(o, '/');
                    if (!sl || (size_t)(sl - o) < lw) break;
                    o = a_kopie_n(A, o, (size_t)(sl - o));
                    /* Prüfung 639 (P3-2): auch hier (bekannte Programme wie etaHEN) bleibt ein Suchordner von ShadowMount (etaHEN/games) samt den
                     * Ordnern darüber stehen, auch leer */
                    bool such = false; size_t lo = strlen(o);
                    for (int s = 0; s < smo.n && !such; s++) if (txt_gleich(smo.e[s], o) || (txt_beginnt(smo.e[s], o) && smo.e[s][lo] == '/')) such = true;
                    if (such) break;
                    if (leeren_ordner_entfernen(k, o)) erg.Teilweise++;
                    if (strlen(o) == lw) break;
                }
            }
        }
        /* NEU 1.0.10 (PS5-Test da_Chris86 14.11.2026 00:14: ps4mount und danach die PS4-Spiele gelöscht - /system_data/ps4mount blieb leer zurück
         * und kam erst beim nächsten Start als Rest): wurde in diesem Lauf etwas von ps4mount gelöscht (das Tool, sein Ordner oder seine
         * Daten je Spiel) und ist ps4mount danach nicht mehr da (keine Kachel, kein /user/data/ps4mount), geht sein Gerüst gleich mit -
         * nur leere Ordner (RMD), erst die vier Unterordner (seit 1.3 mit addcont), dann der Ordner. Sonst bleibt /system_data unangetastet. */
        {
            bool p4 = false; const char *p4pfad = NULL;
            for (int g = 0; g < nachlauf->n && !p4; g++) {
                eintrag *f = nachlauf->e[g];
                for (int j = 0; j < f->Pfade.n; j++) if (h_m(f->Pfade.e[j], "^(/system_data/ps4mount/|/user/data/ps4mount(/|$)|/user/app/PMNT00001(/|$))")) { p4 = true; p4pfad = f->Pfade.e[j]; break; }
            }
            /* Codex-Prüfung 219: nur wenn dieser Pfad jetzt wirklich weg ist (nachlauf enthält auch Einträge, die geschützt blieben) und
             * ps4mount nirgends mehr installiert ist - auch nicht auf M.2 oder erweitertem Speicher, keine Infos mehr bei Sony */
            volatile bool weg = false;
            if (p4) { VERSUCHE { weg = !s_existiert(k->S, p4pfad) && !s_existiert(k->S, "/user/data/ps4mount") && !s_existiert(k->S, "/user/app/PMNT00001")
                        && !s_existiert(k->S, "/mnt/ext0/user/app/PMNT00001") && !s_existiert(k->S, "/mnt/ext1/user/app/PMNT00001")
                        && !s_existiert(k->S, "/user/appmeta/PMNT00001") && !s_existiert(k->S, "/system_data/priv/appmeta/PMNT00001"); } FANGE { weg = false; } ENDE_VERSUCHE; }
            if (weg) {
                /* NEU 1.3 (PS5-Test da_Chris86 22.11.2026 08:24 und 09:29, "Alles bereinigen" mit Red Dead Redemption 2 samt Zusatzinhalt):
                 * /system_data/ps4mount/addcont fehlte in der Liste - er blieb leer stehen und mit ihm /system_data/ps4mount */
                static const char *const GERUEST[] = { "/system_data/ps4mount/app", "/system_data/ps4mount/patch", "/system_data/ps4mount/stage",
                                                       "/system_data/ps4mount/addcont", "/system_data/ps4mount" };
                for (int i = 0; i < 5; i++) if (leeren_ordner_entfernen(k, GERUEST[i])) erg.Teilweise++;
            }
        }
    }
    /* NEU 1.0.10 (22:40): gelöschte Spielquellen aus ShadowMounts Liste manual.lst - nur wenn ShadowMount angehalten war bzw. nicht lief */
    if (!verloren && !rechte_weg && !k->simulation && erg.SmGestoppt)
        sm_quellen_austragen(k, geloescht_l, &erg);   /* Codex-Prüfung 172 (4): nur Einträge, die dieser Lauf wirklich gelöscht hat */
    /* NEU 1.0.10 (da_Chris86 12.11.2026 15:12): gelöschte Playden-Spiele aus Playdens Listen austragen - nur wenn Playden sicher zu war */
    if (!verloren && !rechte_weg && k->PL_ZU && k->PL_SPIELE.n > 0) {
        playden_austragen(k, erg.Angehalten ? &bearbeitet : &gewaehlt, &erg);
        volatile antwort r = { 502, "" };
        if (!k->simulation) { VERSUCHE { r = s_befehl(k->S, BEF_PLAYDEN_FRAGE, NULL); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE; }
        if (r.code == 200) melde(k, TP("  HINWEIS     Playden wurde während des Löschens wieder gestartet – bitte Playden schließen und PS5 Cleanup nochmal nachschauen lassen.",
                                      "  NOTE        Playden was started again while deleting – please close Playden and let PS5 Cleanup scan again."));
    }
    /* NEU 1.0.10 (Codex-Prüfung 147): auch der Nachlauf (Tool wieder da?, leere Ordner) kann als Besitzer lesen - danach nochmal */
    rechte_nachsehen(k, &rechte_weg, &erg, &bearbeitet, false);
    kern_privat_nachher(k, erg.Angehalten ? &bearbeitet : &gewaehlt);   /* NEU 1.0.9: was als Benutzer eines Programms gelöscht wurde */
    erg.SmText = sm_schlusstext(k, geloescht_l);   /* 1.1.1: nur was wirklich gelöscht wurde (vorher die Auswahl bzw. nach "Anhalten" das Bearbeitete) */
    erg.Verloren = verloren;
    kern_abgleich_nachher(k, &gewaehlt, verloren);   /* NEU 1.6 (Fundament): "sonst nichts verändert" ins Protokoll */
    k->GELOESCHT = NULL;
    return erg;
}

/* NEU 28.10.2026 (da_Chris86): PS5 Cleanup entfernt sich ganz zum Schluss selbst (Programmdateien, eigene Daten, eigene Kachel).
 * Das Programm läuft dann schon im Arbeitsspeicher. Alle übrigen Schutzregeln gelten unverändert (loeschen()). */
/* NEU 1.0.6 (Codex-Prüfung 28): eigene Dateien auf "behaltener" M.2/USB-Speicher und auf USB-Sticks bleiben -
 * intern immer, M.2/USB nur, wenn sie mit geleert wurden. */
static bool selbst_weg_erlaubt(const char *p, bool m2, bool usb)
{
    int o = kern_pfad_ort(p);
    return o == ORT_INTERN || (o == ORT_M2 && m2) || (o == ORT_ERW && usb);
}
bool kern_selbst_da(kern *k, bool m2, bool usb)
{
    if (!k->SCHUTZ.aktiv) return false;
    for (int i = 0; i < k->SCHUTZ.eigene.n; i++) if (selbst_weg_erlaubt(k->SCHUTZ.eigene.e[i], m2, usb) && s_existiert(k->S, k->SCHUTZ.eigene.e[i])) return true;
    return false;
}
/* NEU 1.0.6 (da_Chris86 29.10.2026 22:58): jeder Schritt der Selbstentfernung mit Grund ins Diagnoseprotokoll (PS5: Kernel-
 * Protokoll) - auch übersprungene. Das liegt außerhalb der zu löschenden Daten. */
static void sdiag(kern *k, const char *t) { if (zugriff_diagnose) zugriff_diagnose(VERB(A, "Selbstentfernung: ", t)); }
/* eigene Kachel über Sony austragen (wie bisher); r==2: Sony löscht noch - die Kachel-Ordner nicht selbst anfassen */
/* Rückgabe wie sony_entfernen: 1 = über Sony entfernt, 0 = nicht (Kachel bleibt im Menü, GEISTER), 2 = Sony löscht noch */
static int kachel_ueber_sony(kern *k, const char *p, const char *id, sliste *nicht_anfassen, int *fehler)
{
    const char *volatile g = "";
    volatile int r = 0;
    VERSUCHE { const char *gg = ""; r = sony_entfernen(k, p, id, &gg, NULL); g = gg; }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); r = 0; g = ausn_text; } ENDE_VERSUCHE;
    sdiag(k, a_fmt(A, "Kachel %s über Sony -> %d %s", id, (int)r, g ? g : ""));
    if (r == 2) {                                 /* Sony arbeitet noch - diese Dateien nicht selbst anfassen */
        melde(k, VERB(A, "  PS5 Cleanup: ", g));
        (*fehler)++;                              /* Codex-Prüfung 33: dann nicht "ganz entfernt" melden */
        sl_add(A, nicht_anfassen, p); sl_add(A, nicht_anfassen, VERB(A, "/user/appmeta/", id)); sl_add(A, nicht_anfassen, VERB(A, SYS_META "/", id));
        return 2;
    }
    if (r) melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), TP("PS5 Cleanup: Kachel ", "PS5 Cleanup: tile "), id, TP("   (über Sony)", "   (via Sony)")));
    else {   /* NEU 1.0.7: keine eigene Geisterkachel - Dateien der Kachel bleiben */
        melde(k, VERB(A, TP("  BLEIBT      PS5 Cleanup: Kachel – Sony hat sie nicht entfernt (", "  KEPT        PS5 Cleanup: tile – Sony did not remove it ("), g,
                      TP(") – die Kachel bleibt samt Dateien, PS5 Cleanup bleibt startbar", ") – the tile stays with its files, PS5 Cleanup stays startable")));
        (*fehler)++;
        sl_add(A, nicht_anfassen, p); sl_add(A, nicht_anfassen, VERB(A, "/user/appmeta/", id)); sl_add(A, nicht_anfassen, VERB(A, SYS_META "/", id));
    }
    return r;
}
/* eine eigene Datei/einen eigenen Ordner löschen (wie bisher) - mit Grund ins Diagnoseprotokoll */
static void eigenes_loeschen(kern *k, const char *p, int *fehler)
{
    const char *volatile jbDrin = NULL;
    VERSUCHE { jbDrin = baum_jb(k, p, 0); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); jbDrin = NULL; } ENDE_VERSUCHE;
    if (jbDrin) {
        (*fehler)++;
        melde(k, VERB(A, TP("  BLEIBT      PS5 Cleanup: ", "  KEPT        PS5 Cleanup: "), p, TP(" – darin liegt ein Jailbreak-Einstieg (", " – it contains a jailbreak entry ("), jbDrin, ")"));
        return;
    }
    /* 28.10.2026 (PS5-Test Simulation): in der Simulation "würde gelöscht" wie bei allen anderen Einträgen */
    if (loeschen(k, p)) melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), TP("PS5 Cleanup: ", "PS5 Cleanup: "), p));
    else { (*fehler)++; melde(k, VERB(A, TP("  FEHLER      ", "  ERROR      "), TP("PS5 Cleanup: ", "PS5 Cleanup: "), p)); }
}
/* bisheriger Weg (PC-Simulation, kein Hintergrundteil erreichbar): die Oberfläche entfernt den Startordner selbst */
static void startordner_selbst(kern *k, int *fehler)
{
    if (!zugriff_startordner_entfernen) { sdiag(k, "Startordner: übersprungen - auf diesem Gerät nicht eingebaut"); return; }
    if (!k->SONY) { sdiag(k, "Startordner: übersprungen - ohne Sonys Dienst (kein PS5-Lauf)"); return; }
    /* da_Chris86 30.10.2026 00:26: zum Startordner keinen Hinweis auf dem Bildschirm - nur im Diagnoseprotokoll */
    if (*fehler) { sdiag(k, a_fmt(A, "Startordner: bleibt - vorher %d Fehler/BLEIBT (siehe Zeilen davor)", *fehler)); return; }
    const char *t = NULL;
    int r = zugriff_startordner_entfernen(A, k->simulation, &t);
    sdiag(k, a_fmt(A, "Startordner durch die Oberfläche -> %d %s", r, t ? t : ""));
    /* r: 1 entfernt, 0 nicht da, -1 Fehler/fremd, -2 /system_ex in dieser Sitzung nicht mehr beschreibbar (PS5: nur einmal pro
     * Einschalten, Tests 30.10.2026) - in allen Fällen ohne Bildschirmhinweis; ein Fehler am eigenen Startordner zählt nicht */
    sdiag(k, r == 1 ? (k->simulation ? "Startordner: würde gelöscht" : "Startordner: gelöscht") : r == 0 ? "Startordner: war nicht da"
                    : r == -2 ? "Startordner: bleibt - /system_ex ist in dieser Sitzung nicht mehr beschreibbar" : "Startordner: bleibt - Fehler (siehe Zeile davor)");
}
/* NEU 03.11.2026 (da_Chris86 17:50/17:51, PS5-Test: nach der vollständigen Bereinigung lagen in /data/PS5-Cleanup-Protokolle noch die
 * Protokolle früherer Läufe): bei der vollständigen Bereinigung gehen die alten Protokolle von PS5 Cleanup auf der internen SSD mit - nie
 * die auf dem USB-Laufwerk, nie das Protokoll dieses Laufs. Nur Dateien mit dem eigenen Namen (ps5cleanup_protokoll_JJJJ-MM-TT_hhmmss.txt),
 * keine Verknüpfungen; der Ordner nur, wenn er danach leer ist. Im ersten Fenster steht es als eigene Zeile. */
/* Codex-Prüfung 65: die App schreibt nach /data/..., die Suche sieht /user/data/... - beides ist derselbe Ort */
static bool gleiches_protokoll(const char *a, const char *p)
{
    if (!a || !a[0]) return false;
    if (!strncmp(a, "/data/", 6)) return !strncmp(p, "/user", 5) && !strcmp(a, p + 5);
    return !strcmp(a, p);
}
bool kern_altes_protokoll(kern *k, const char *p)
{
    if (!p || !h_m(p, "(?-i)^(/user/data|/mnt/ext1)/PS5-Cleanup-(Protokolle|Logs)/ps5cleanup_(protokoll|log)_\\d{4}-\\d{2}-\\d{2}_\\d{6}\\.txt$")) return false;
    return !gleiches_protokoll(k->PROTOKOLL_JETZT, p) && !gleiches_protokoll(k->EIGENES_PROTOKOLL, p);   /* beide offenen Protokolle bleiben */
}
/* 1.4 (da_Chris86 25.11.2026): einheitlich "PS5-Cleanup-Logs" / ps5cleanup_log_…; die Namen bis 1.3 werden weiter erkannt und mit aufgeräumt */
static const char *const PROT_ORDNER[4] = { "/user/data/PS5-Cleanup-Logs", "/mnt/ext1/PS5-Cleanup-Logs", "/user/data/PS5-Cleanup-Protokolle", "/mnt/ext1/PS5-Cleanup-Protokolle" };
static sliste alte_protokolle_liste(kern *k)
{
    sliste l = {0};
    for (int o = 0; o < 4; o++) {   /* 1.4: auch die Ausweich-Stelle auf der M.2 (interne SSD voll) - wie beim Entfernen (start/selbstweg.c) */
        const char *ord = PROT_ORDNER[o];
        dliste *volatile dl = NULL;
        VERSUCHE { dl = s_liste(k->S, ord, false); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); dl = NULL; } ENDE_VERSUCHE;
        for (int i = 0; dl && i < dl->n; i++) {
            if (dl->e[i].ist_ordner || dl->e[i].ist_link) continue;
            const char *p = VERB(A, ord, "/", dl->e[i].name);
            if (kern_altes_protokoll(k, p)) sl_add(A, &l, p);
        }
    }
    return l;
}
int kern_alte_protokolle(kern *k) { return alte_protokolle_liste(k).n; }
sliste kern_alte_protokolle_pfade(kern *k) { return alte_protokolle_liste(k); }
int kern_alte_protokolle_weg(kern *k, bool m2)
{
    sliste alle = alte_protokolle_liste(k), l = {0};
    /* Prüfung 653 B1: die auf der M.2 stehen als M.2-Einträge in der Liste - bei "M.2 behalten" bleiben sie */
    for (int i = 0; i < alle.n; i++) if (m2 || strncmp(alle.e[i], "/mnt/ext1/", 10)) sl_add(A, &l, alle.e[i]);
    if (l.n == 0) return 0;
    volatile int weg = 0, fehler = 0;   /* Codex-Prüfung 65: in VERSUCHE verändert */
    k->PROTOKOLLE_FREI = true;
    VERSUCHE {
        for (int i = 0; i < l.n; i++) { if (k->simulation) weg++; else if (loeschen(k, l.e[i]) && !s_existiert(k->S, l.e[i])) weg++; else fehler++; }
        if (!k->simulation && fehler == 0) for (int oi = 0; oi < 4; oi++) {   /* leeren Ordner mit weg - nur dort, wo eben Protokolle lagen */
            const char *o = PROT_ORDNER[oi]; size_t ol = strlen(o); bool hier = false;
            for (int i = 0; i < l.n && !hier; i++) hier = !strncmp(l.e[i], o, ol) && l.e[i][ol] == '/';
            if (!hier) continue;
            dliste *r = s_liste(k->S, o, false); if (r && r->n == 0) leeren_ordner_loeschen(k, o);
        }
    } FANGE { k->PROTOKOLLE_FREI = false; if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); fehler++; } ENDE_VERSUCHE;
    k->PROTOKOLLE_FREI = false;
    if (weg > 0) melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "),
                             TP("alte Protokolle von PS5 Cleanup auf der Konsole (", "old PS5 Cleanup logs on the console ("), a_fmt(A, "%d", weg), ")"));
    if (fehler > 0) melde(k, VERB(A, TP("  BLEIBT      alte Protokolle von PS5 Cleanup auf der Konsole: ", "  KEPT        old PS5 Cleanup logs on the console: "), a_fmt(A, "%d", fehler)));
    return fehler;
}
static int selbst_entfernen_innen(kern *k, bool m2, bool usb)
{
    k->SELBST_UEBERGEBEN = false;
    if (!k->SCHUTZ.aktiv) { sdiag(k, "übersprungen - Selbstschutz ist aus"); return 0; }
    /* NEU 1.4 (Codex-Prüfung 530): "PS5 Cleanup deinstallieren" kommt ohne vorherigen Löschlauf hierher - dann ist Sonys
     * Deinstallations-Dienst noch nicht abgefragt (sonst in kern_fuehre_loeschung). Nur fragen, nichts beauftragen. */
    if (!k->SONY) {
        volatile bool sony = false;
        VERSUCHE { sony = s_befehl(k->S, BEF_UNINSTALL_FRAGE, NULL).code == 200; }
        FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); sony = false; } ENDE_VERSUCHE;
        k->SONY = sony;
    }
    int fehler = 0;
    /* Codex 612 (P2): ließ sich die eigene Kachel beim Nachschauen nicht lesen, bleibt sie stehen - das ist ein Fehler, kein Erfolg */
    if (k->SCHUTZ.kachel_unklar) {
        melde(k, TP("FEHLER: Die Kachel von PS5 Cleanup (/user/app/PSCL00001) ließ sich nicht prüfen – sie bleibt. Bitte PS5 Cleanup neu starten und nochmal deinstallieren.",
                    "ERROR: PS5 Cleanup's tile (/user/app/PSCL00001) could not be checked – it stays. Please restart PS5 Cleanup and uninstall again."));
        sdiag(k, "eigene Kachel beim Nachschauen nicht lesbar - bleibt (Fehler)");
        fehler++;
    }
    k->LINK_CACHE = mt_neu(false);                 /* frisch: nach dem Löschlauf hat sich viel geändert */
    k->SCHUTZ.frei = true;
    k->SELBST_DIAG = true;                         /* ab hier jede Meldung auch ins Diagnoseprotokoll */
    /* NEU 1.0.6 (da_Chris86 29.10.2026 23:08): Kachel und Startordner entfernt der Hintergrundteil von ps5cleanup.elf, nachdem
     * sich die Oberfläche beendet hat (die Oberfläche läuft selbst aus dem Startordner). Ohne ihn: wie bisher. */
    bool uebergabe = zugriff_selbst_uebergeben && k->SONY && !k->simulation;
    /* NEU 1.5 (PS5-Test 03.12.2026, Simulation der vollständigen Bereinigung): die Simulation übergibt nichts, zeigt aber, was der
     * Hintergrundteil beim echten Löschen täte - sonst meldete sie die eigene App fälschlich als "bleibt" (1 Fehler) */
    bool uebergabe_sim = k->SONY && k->simulation;   /* die Simulations-Fassung hat keinen Zugriff zum Übergeben (plattform_ps5.c), zeigt aber die echte */
    sdiag(k, a_fmt(A, "Beginn - Sonys Dienst %s, Übergabe an den Hintergrundteil %s, M.2 mitgeleert %s, USB mitgeleert %s, %d eigene Pfade",
                   k->SONY ? "ja" : "nein", uebergabe ? "ja" : (!zugriff_selbst_uebergeben ? "nicht eingebaut" : (k->simulation ? "nein (Simulation)" : "nein (ohne Sonys Dienst)")),
                   m2 ? "ja" : "nein", usb ? "ja" : "nein", k->SCHUTZ.eigene.n));
    /* 1. eigene Kachel: dieselben Prüfungen wie bisher (Codex-Prüfung 32/33/37). da_Chris86 28.10.2026: über Sony, damit
     *    keine Geisterkachel bleibt. Mit Hintergrundteil: hier nur prüfen, Sony beauftragt er nach dem Ende der Oberfläche. */
    sliste nicht_anfassen = {0};
    const char *kachel_p = NULL, *kachel_id = NULL;
    const char *app_p = NULL;                      /* NEU 1.4 (Codex-Prüfung 529): App-Ordner dem Hintergrundteil überlassen */
    bool kachel_geist = false;                     /* eigene Kachel bleibt im Menü (nicht über Sony möglich) - Review 30.10.2026 */
    bool app_sim_gemeldet = false;                 /* NEU 1.5: Simulation - "App würde entfernt" schon gemeldet */
    for (int i = 0; i < k->SCHUTZ.eigene.n && k->SONY; i++) {
        const char *p = k->SCHUTZ.eigene.e[i];
        htreffer m = h_mt(A, p, "^/user/app/([A-Z]{4}\\d{5})$");
        if (!m.ok) continue;
        if (!selbst_weg_erlaubt(p, m2, usb)) { sdiag(k, VERB(A, "Kachel ", p, " - übersprungen: Ort wird nicht mitgeleert")); continue; }
        if (!s_existiert(k->S, p)) { sdiag(k, VERB(A, "Kachel ", p, " - nicht vorhanden")); continue; }
        volatile bool frei = false;
        VERSUCHE { frei = schutz_vorab(k, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); frei = false; } ENDE_VERSUCHE;   /* Codex-Prüfung 33 */
        const char *volatile jbS = NULL;   /* Codex-Prüfung 37: liegt darin etwas von einem Jailbreak-Einstieg - nie über Sony */
        VERSUCHE { jbS = baum_jb(k, p, 0); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); jbS = NULL; } ENDE_VERSUCHE;
        if (jbS) { sl_add(A, &nicht_anfassen, p); fehler++;
            melde(k, VERB(A, TP("  BLEIBT      PS5 Cleanup: ", "  KEPT        PS5 Cleanup: "), p, TP(" – darin liegt ein Jailbreak-Einstieg (", " – it contains a jailbreak entry ("), jbS, ")"));
            continue; }
        const char *g = "";
        if (s_existiert(k->S, VERB(A, M2 "/user/app/", m.gr[1])) || s_existiert(k->S, VERB(A, USB_ERW "/user/app/", m.gr[1])))
            g = T("es gibt noch eine Kopie auf der M.2 oder dem erweiterten Speicher", "there is another copy on the M.2 or the extended storage");
        else if (!frei)
            g = T("die Schutzprüfung hat etwas gefunden – nicht über Sony", "the protection check found something – not via Sony");
        if (g[0]) {
            kachel_geist = true;
            {   /* NEU 1.0.7: keine eigene Geisterkachel - Kachel samt Dateien bleibt, PS5 Cleanup bleibt startbar */
                melde(k, VERB(A, TP("  BLEIBT      PS5 Cleanup: Kachel – ", "  KEPT        PS5 Cleanup: tile – "), g, TP(" – die Kachel bleibt samt Dateien, PS5 Cleanup bleibt startbar", " – the tile stays with its files, PS5 Cleanup stays startable")));
                sl_add(A, &nicht_anfassen, p); sl_add(A, &nicht_anfassen, VERB(A, "/user/appmeta/", m.gr[1])); sl_add(A, &nicht_anfassen, VERB(A, SYS_META "/", m.gr[1]));
                fehler++;
                continue;
            }
            melde(k, VERB(A, TP("  PS5 Cleanup: Sony hat die eigene Kachel nicht entfernt – ", "  PS5 Cleanup: Sony did not remove its own tile – "), g, TP(". Die Dateien werden gelöscht, die Kachel bleibt im Menü.", ". The files are deleted, the tile stays in the menu.")));
            sl_add(A, &k->GEISTER, "PS5 Cleanup");
            continue;
        }
        /* NEU 1.4 (Codex-Prüfung 529): die Kachel unserer App (Ordner /user/data/homebrew/PSCL00001 da) entfernt nur der Hintergrundteil
         * zusammen mit dem App-Ordner - ohne ihn bliebe der Ordner und ShadowMount trüge die Kachel gleich wieder ein */
        if (!uebergabe && !strcmp(m.gr[1], "PSCL00001") && s_existiert(k->S, "/user/data/homebrew/PSCL00001")) {
            if (uebergabe_sim) melde(k, TP("  würde gelöscht   PS5 Cleanup: App und ihre Kachel – das macht beim echten Löschen der Hintergrundteil der ELF nach dem Beenden (sein Ergebnis kommt als Benachrichtigung; die Simulation kann es nicht vorab prüfen)",
                                           "  would be deleted   PS5 Cleanup: app and its tile – when really deleting, the background part of the ELF does this after quitting (its result comes as a notification; the simulation cannot check it in advance)"));
            else {
                melde(k, TP("  BLEIBT      PS5 Cleanup: App und ihre Kachel – die entfernt nur der Hintergrundteil der ELF",
                           "  KEPT        PS5 Cleanup: app and its tile – only the background part of the ELF removes them"));
                fehler++;
            }
            sl_add(A, &nicht_anfassen, p); sl_add(A, &nicht_anfassen, "/user/appmeta/PSCL00001"); sl_add(A, &nicht_anfassen, SYS_META "/PSCL00001");
            app_sim_gemeldet = uebergabe_sim;
            continue;
        }
        kachel_p = p; kachel_id = m.gr[1];
        if (uebergabe) {
            sl_add(A, &nicht_anfassen, p); sl_add(A, &nicht_anfassen, VERB(A, "/user/appmeta/", kachel_id)); sl_add(A, &nicht_anfassen, VERB(A, SYS_META "/", kachel_id));
            sdiag(k, VERB(A, "Kachel ", kachel_id, " - Prüfung bestanden, Sonys Deinstallation übernimmt der Hintergrundteil"));
        } else kachel_ueber_sony(k, p, kachel_id, &nicht_anfassen, &fehler);
    }
    /* 2. übrige eigene Dateien (Programmkopien, eigene Daten) - wie bisher */
    for (int i = 0; i < k->SCHUTZ.eigene.n; i++) {
        const char *p = k->SCHUTZ.eigene.e[i];
        if (!selbst_weg_erlaubt(p, m2, usb)) { sdiag(k, VERB(A, p, " - übersprungen: liegt auf ", kern_ort_name(kern_pfad_ort(p)), " - wird nicht mitgeleert")); continue; }
        /* NEU 1.4: die App mit eigener Kachel (/data/homebrew/PSCL00001) entfernt der Hintergrundteil der ELF samt Kachel - sonst trüge
         * ShadowMount/kstuff sie gleich wieder ein. Ohne Hintergrundteil bleibt sie (wird gemeldet). */
        if (h_m(p, "^/user/data/homebrew/PSCL00001(/|$)")) {
            sdiag(k, VERB(A, p, uebergabe ? " - übersprungen: die App entfernt der Hintergrundteil (mit der Kachel)"
                              : uebergabe_sim ? " - Simulation: die App entfernte beim echten Löschen der Hintergrundteil (mit der Kachel)"
                                              : " - bleibt: die App entfernt nur der Hintergrundteil der ELF"));
            if (uebergabe) app_p = p;
            else if (uebergabe_sim) {   /* NEU 1.5: einmal sichtbar melden (die Kachel-Zeile oben kann fehlen, z. B. Kachel schon weg) */
                /* Codex-Prüfung 592 (P2): ob es beim echten Löschen klappt (Hintergrundteil erreichbar, keine Verknüpfung in der App), kann
                 * die Simulation nicht prüfen - darum steht es so da, kein Fehler und kein falsches "bleibt" */
                if (!app_sim_gemeldet) melde(k, VERB(A, TP("  würde gelöscht   PS5 Cleanup: App ", "  would be deleted   PS5 Cleanup: app "), p,
                                                     TP(" – das macht beim echten Löschen der Hintergrundteil der ELF nach dem Beenden (sein Ergebnis kommt als Benachrichtigung; die Simulation kann es nicht vorab prüfen)",
                                                        " – when really deleting, the background part of the ELF does this after quitting (its result comes as a notification; the simulation cannot check it in advance)")));
                app_sim_gemeldet = true;
            }
            else fehler++;
            continue;
        }
        if (sl_enthaelt(&nicht_anfassen, p)) { sdiag(k, VERB(A, p, uebergabe && kachel_p ? " - übersprungen: übernimmt der Hintergrundteil (Sony)" : " - übersprungen: Kachel bleibt (nicht über Sony ausgetragen), Sony arbeitet noch oder Jailbreak-Einstieg darin")); continue; }
        if (!s_existiert(k->S, p)) { sdiag(k, VERB(A, p, " - nicht (mehr) vorhanden")); continue; }
        /* Codex-Prüfung 36 (da_Chris86 29.10.2026: Jailbreak-Einstiege nur auf ausdrücklichen Wunsch): liegt in diesem Ordner noch
         * etwas von einem Jailbreak-Einstieg, bleibt der Ordner (eigenes_loeschen) */
        eigenes_loeschen(k, p, &fehler);
        /* NEU 1.0.10 (PS5-Test 13.11.2026 22:16, Rest /user/data/pldmgr/payloads/repo/ps5cleanup@f1120c64): lag die eigene Kopie in einem
         * Unterordner, blieben die leeren Ordner darüber stehen - sie gehen mit, solange sie leer sind (nur RMD), bis unter /user/data */
        if (h_m(p, "^/user/data/[^/]+/")) {
            const char *volatile q = h_eltern(A, p);
            for (int st = 0; st < 8 && h_m(q, "^/user/data/[^/]+"); st++) {
                volatile bool weg = false;
                VERSUCHE {
                    dliste *lq = s_existiert(k->S, q) ? s_liste(k->S, q, false) : NULL;
                    if (lq && lq->n == 0 && kern_erlaubt(k, q) && kern_ohne_verknuepfung(k, q) && s_befehl(k->S, BEF_RMD, q).code < 400 && !s_existiert(k->S, q)) weg = true;
                } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); weg = false; } ENDE_VERSUCHE;
                if (!weg) break;
                melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   leerer Ordner ", "  would be deleted   empty folder ") : TP("  gelöscht   leerer Ordner ", "  deleted   empty folder "), q));   /* Codex-Prüfung 213 */
                q = h_eltern(A, q);
            }
        }
    }
    /* 2b. NEU 1.0.7 (da_Chris86 31.10.2026 16:51): Beim Start einer App legt die PS5 selbst leere Arbeitsordner mit ihrer Kennung an
     *     (belegt an PSCL00002: unser Code schreibt dort nie hin, die Ordner entstehen trotzdem). Die eigenen gehen mit - nur wenn
     *     sie leer sind; ein Fehler hier hält die Selbstentfernung nicht auf (nur Diagnose). */
    if (k->SONY)
        for (int j = 0; j < 3; j++) {   /* 1.0.9: auch content_tmp/PSCL00001 (die Suche bietet beide eigenen nicht mehr an, kern_suche.c) */
            static const char *const EIGENE_ARBEIT[3] = { "/user/temp/share/PSCL00002", "/user/av_contents/content_tmp/PSCL00002", "/user/av_contents/content_tmp/PSCL00001" };
            const char *p = EIGENE_ARBEIT[j];
            if (!s_existiert(k->S, p)) { sdiag(k, VERB(A, p, " - nicht vorhanden")); continue; }
            dliste *l = s_liste(k->S, p, false);
            if (!l || l->n > 0) { sdiag(k, VERB(A, p, " - bleibt: nicht leer")); continue; }
            /* Codex-Prüfung 127 (P1): nur RMD - ist der Ordner inzwischen nicht mehr leer, bleibt er (loeschen() hätte ihn samt Inhalt entfernt) */
            bool ok = kern_erlaubt(k, p) && kern_ohne_verknuepfung(k, p) && s_befehl(k->S, BEF_RMD, p).code < 400 && !s_existiert(k->S, p);
            if (ok) melde(k, VERB(A, k->simulation ? TP("  würde gelöscht   ", "  would be deleted   ") : TP("  gelöscht   ", "  deleted   "), TP("PS5 Cleanup: ", "PS5 Cleanup: "), p));
            sdiag(k, VERB(A, p, ok ? " - entfernt" : " - bleibt: ließ sich nicht entfernen"));
        }
    /* NEU 1.0.10 (Codex-Prüfung 148, P2): eigene Kopien können in privaten Ordnern bekannter Programme liegen (Besitzer-Wechsel) - ging
     * dabei das Zurückwechseln nicht, ist das ein Fehler: keine Übergabe, PS5 Cleanup bleibt startbar */
    if (zugriff_rechte_kaputt) {
        fehler++;
        melde(k, TP("  SICHERHEITSSTOPP: Nach dem Wechsel auf den Benutzer eines Programms bekam PS5 Cleanup seine Rechte nicht zurück – PS5 Cleanup entfernt sich nicht weiter. Bitte beenden und neu starten.",
                   "  SAFETY STOP: after switching to an app's user, PS5 Cleanup did not get its rights back – it does not remove itself any further. Please close it and start it again."));
        sdiag(k, "Rechte nach einem Besitzer-Wechsel nicht zurück - Übergabe nicht ausgelöst");
    }
    /* 3. Kachel + eigener Startordner /system_ex/app/PSCL00002 (Freigabe da_Chris86 29.10.2026 21:23) - nur, wenn PS5 Cleanup
     *    sonst ganz entfernt ist (sonst bleibt es startbar, um es nochmal zu versuchen). */
    if (uebergabe) {
        if (fehler) {
            if (kachel_p) melde(k, TP("  BLEIBT      PS5 Cleanup: Kachel – es sind Fehler aufgetreten (siehe oben), PS5 Cleanup bleibt startbar",
                                     "  KEPT        PS5 Cleanup: tile – errors occurred (see above), PS5 Cleanup stays startable"));
            sdiag(k, a_fmt(A, "Übergabe nicht ausgelöst - vorher %d Fehler/BLEIBT (siehe Zeilen davor)", fehler));
        } else if (kachel_geist) {
            /* Review 30.10.2026: bleibt die eigene Kachel im Menü, wird nichts übergeben - sonst käme "wurde entfernt" */
            sdiag(k, "Übergabe nicht ausgelöst - die eigene Kachel bleibt im Menü (siehe oben); Startordner bleibt");
        } else {
            const char *t = NULL;
            int r = zugriff_selbst_uebergeben(A, kachel_p != NULL, true, k->SELBST_M2_BLEIBT, &t);
            sdiag(k, a_fmt(A, "Übergabe an den Hintergrundteil (Kachel %s, Startordner ja) -> %d %s", kachel_p ? "ja" : "nein", r, t ? t : ""));
            if (r == 1) {
                k->SELBST_UEBERGEBEN = true;
                melde(k, kachel_p ? TP("  PS5 Cleanup: Die Kachel wird entfernt, sobald PS5 Cleanup beendet ist – danach kommt eine Benachrichtigung.",
                                      "  PS5 Cleanup: the tile is removed as soon as PS5 Cleanup has quit – a notification follows.")
                                  : TP("  PS5 Cleanup: Der Abschluss folgt, sobald PS5 Cleanup beendet ist – danach kommt eine Benachrichtigung.",
                                      "  PS5 Cleanup: the last step follows as soon as PS5 Cleanup has quit – a notification follows."));
            } else if (r == 0) {
                /* nur, wenn der Hintergrundteil gar nicht erreichbar ist (keine Verbindung): die Oberfläche macht es selbst */
                melde(k, VERB(A, TP("  PS5 Cleanup: Hintergrundteil nicht erreichbar (", "  PS5 Cleanup: background part not reachable ("), t && t[0] ? t : "?",
                              TP(") – die Kachel wird jetzt direkt entfernt.", ") – the tile is removed directly now.")));
                if (!app_p) app_p = "/user/data/homebrew/PSCL00001";   /* Codex-Prüfung 530: auch ohne unsere Markierung (dann nicht in "eigene") */
                bool app_bleibt = s_existiert(k->S, app_p);
                if (app_bleibt) {   /* Codex-Prüfung 529 (P2): den App-Ordner hätte nur der Hintergrundteil entfernt - kein Erfolg, ihre Kachel bleibt auch */
                    fehler++;
                    melde(k, VERB(A, TP("  BLEIBT      PS5 Cleanup: App ", "  KEPT        PS5 Cleanup: app "), app_p, TP(" und ihre Kachel – die entfernt nur der Hintergrundteil der ELF", " and its tile – only the background part of the ELF removes them")));
                }
                if (kachel_p && !(app_bleibt && kachel_id && !strcmp(kachel_id, "PSCL00001"))) {
                    sliste reste = {0};
                    int kr = kachel_ueber_sony(k, kachel_p, kachel_id, &reste, &fehler);
                    const char *rp[2] = { VERB(A, "/user/appmeta/", kachel_id), VERB(A, SYS_META "/", kachel_id) };
                    for (int j = 0; j < 2; j++) {
                        if (sl_enthaelt(&reste, rp[j])) { sdiag(k, VERB(A, rp[j], kr == 0 ? " - bleibt: die Kachel ist nicht ausgetragen" : " - übersprungen: Sony arbeitet noch")); continue; }
                        if (!s_existiert(k->S, rp[j])) { sdiag(k, VERB(A, rp[j], " - nicht (mehr) vorhanden")); continue; }
                        eigenes_loeschen(k, rp[j], &fehler);
                    }
                }
                startordner_selbst(k, &fehler);
            } else {
                /* Review 30.10.2026: erreichbar, aber nicht bestätigt (z. B. Zeitüberschreitung, Simulations-Hintergrundteil) - dann
                 * NICHT selbst weitermachen (sonst liefe die Entfernung evtl. doppelt); PS5 Cleanup bleibt startbar */
                fehler++;
                melde(k, VERB(A, TP("  FEHLER      PS5 Cleanup: Der Hintergrundteil hat den Auftrag nicht bestätigt (", "  ERROR      PS5 Cleanup: the background part did not confirm the job ("),
                              t && t[0] ? t : "?", TP(") – die Kachel bleibt, PS5 Cleanup bleibt startbar.", ") – the tile stays, PS5 Cleanup stays startable.")));
            }
        }
    } else startordner_selbst(k, &fehler);
    sdiag(k, a_fmt(A, "Ende - %d Fehler/BLEIBT%s", fehler, k->SELBST_UEBERGEBEN ? ", Kachel und Startordner an den Hintergrundteil übergeben" : ""));
    k->SELBST_DIAG = false;
    k->SCHUTZ.frei = false;
    return fehler;
}
/* Prüfung 732 B2: wirft die Selbstentfernung mittendrin, blieben Selbstschutz aus und Diagnose an - für den Rest der Sitzung */
int kern_selbst_entfernen(kern *k, bool m2, bool usb)
{
    int f = 0;
    VERSUCHE { f = selbst_entfernen_innen(k, m2, usb); }
    FANGE { k->SELBST_DIAG = false; k->SCHUTZ.frei = false; WEITERWERFEN(); }
    ENDE_VERSUCHE;
    return f;
}
