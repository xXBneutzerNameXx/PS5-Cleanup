/* PS5 Cleanup - Spielstand-Einträge aus Sonys Spielstand-Liste (savedata.db) austragen
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt) (SQLite selbst: gemeinfrei, db/sqlite/sqlite3.c)
 *
 * Auftrag da_Chris86 01.11.2026: Spielstände ohne leeren Eintrag in der Spielstand-Liste löschen, ohne Datenbank-Neuaufbau
 * (17:31 "Neuaufbau der Datenbank ist inakzeptabel", 18:09 "wenn wir einmalig die Datenbank anrühren müssen für die Safe Games,
 * dann ist es ja okay", 18:27 "wir machen alles").
 * PS5-Test 01.11.2026 18:16 und 18:24 (PS5 Pro, FW 12.00, Test-ELF start/archiv/test_spielstand.c und test_spielstand2.c): Eintrag in
 * savedata.db gelöscht, danach die Dateien -> der Spielstand verschwand aus der Liste, beim letzten Spielstand eines Spiels die
 * ganze Gruppe; kein Neustart, kein Neuaufbau. Sonys eigene Löschfunktion (sceSaveDataDelete) lehnte im Test ab.
 * Öffentlicher Weg wie MacheteSVG (src/core/save_manager.cpp, sqlite_adapter.hpp): Zeile in savedata.db löschen, busy_timeout 3 s.
 *
 * Nur in der echten Fassung eingebaut (app/bauen.sh, Fassung release). Dieser Programmteil bringt eine EIGENE SQLite-Kopie MIT
 * Dateizugriff mit - alle SQLite-Funktionen sind hier "static" (nur in dieser Datei sichtbar, der Bau prüft das). Die übrige
 * Datenbank-Prüfung (db/) bleibt ohne Dateizugriff.
 *
 * Ablauf (alles oder nichts):
 *  1. savedata.db öffnen - nur eine vorhandene Datei, nichts anlegen
 *  2. BEGIN IMMEDIATE - ab jetzt kann niemand sonst in die Liste schreiben (Sonys Dienst wartet, höchstens 3 s, sonst Abbruch)
 *  3. PRAGMA quick_check muss "ok" sein, die Tabelle savedata muss da sein
 *  4. Einträge des Titels zählen - keine: nichts ändern
 *  5. DELETE FROM savedata WHERE title_id = ? - es müssen genau so viele Zeilen sein wie gezählt, sonst ROLLBACK
 *  6. COMMIT (klappt das nicht, ROLLBACK - die Liste bleibt wie sie war)
 * Bis 02.11.2026 stand vor Schritt 5 eine Sicherung der Liste auf dem USB-Stick. Entfernt auf Wunsch von da_Chris86 (02.11.2026
 * 15:44: "Wir speichern auf dem USB-Laufwerk nur das Protokoll") - die Prüfungen 1-4 und das "alles oder nichts" bleiben.
 * SQLite legt dabei kurz savedata.db-journal an (nötig für "alles oder nichts") und entfernt es nach dem COMMIT wieder.
 */
#include <stdbool.h>
#include <stddef.h>
/* NEU 1.3 (Meldung #30, 18.11.2026): Gründe in der Sprache der Oberfläche (SP_EN aus kern/basis.c). Schwach gebunden: fehlt der Kern
 * (Einzeltest), bleibt es deutsch. */
extern bool SP_EN __attribute__((weak));
#ifdef KZ_TESTSCHALTER
#include <stdlib.h>   /* nur im PC-Test gebaut (lauf_sauber.sh): getenv für KZ_VORPRUEFUNG_AUS */
#endif
static const char *SD(const char *de, const char *en) { return (&SP_EN != NULL && SP_EN) ? en : de; }
#define SQLITE_API static
#define SQLITE_EXTERN
#define SQLITE_THREADSAFE 0
#define SQLITE_OMIT_LOAD_EXTENSION 1
#define SQLITE_OMIT_WAL 1
#define SQLITE_OMIT_SHARED_CACHE 1
#define SQLITE_OMIT_DEPRECATED 1
#define SQLITE_DEFAULT_MEMSTATUS 0
#define SQLITE_TEMP_STORE 3
#define SQLITE_MAX_MMAP_SIZE 0
#define SQLITE_DQS 0
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-const-variable"
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif
#include "../db/sqlite/sqlite3.c"
/* NEU 2.1 (F-099, Prüfung 802 P3-2): 1 = seit dem Beginn des Austragens ging an irgendeiner Stelle das Lesen nicht (Arbeitsspeicher, Laufwerk, unterbrochen).
 * Zwei Folgen: Es ist nie "anders als bekannt" (spielstand_db_anders), und es wird nichts geändert - SQLite beendet bei so einem Fehler den ganzen
 * Schreibvorgang von selbst, danach wäre jedes weitere Löschen sofort endgültig und ließe sich nicht mehr zurücknehmen. Die vier Aufrufe unten laufen
 * deshalb in dieser Datei alle hier durch. */
static _Thread_local int sd_lese;   /* 0 oder der erste SQLite-Code */
static int sd_rc(int rc)
{
    switch (rc & 0xff) { case SQLITE_NOMEM: case SQLITE_IOERR: case SQLITE_BUSY: case SQLITE_LOCKED: case SQLITE_INTERRUPT: case SQLITE_FULL: case SQLITE_CANTOPEN: case SQLITE_PROTOCOL: if (!sd_lese) sd_lese = rc; }
    return rc;
}
static char *sd_txt(char *t) { if (!t && !sd_lese) sd_lese = SQLITE_NOMEM; return t; }
#define sqlite3_step(s) sd_rc(sqlite3_step(s))
#define sqlite3_finalize(s) sd_rc(sqlite3_finalize(s))
#define sqlite3_prepare_v2(h, q, n, s, r) sd_rc(sqlite3_prepare_v2(h, q, n, s, r))
#define sqlite3_bind_text(s, i, t, n, f) sd_rc(sqlite3_bind_text(s, i, t, n, f))   /* Prüfung 803: ein ungebundener Wert zählt sonst still 0 */
#define sqlite3_mprintf(...) sd_txt(sqlite3_mprintf(__VA_ARGS__))
/* der wahre Grund (Prüfung 803): sonst stand z. B. "ist beschädigt" da, obwohl nur der Speicher fehlte */
static void sd_unlesbar(char *grund, size_t gl)
{
    const int c = sd_lese & 0xff;
    if (c == SQLITE_BUSY || c == SQLITE_LOCKED) snprintf(grund, gl, "%s", SD("Sonys Datenbank ist gerade belegt - nichts geändert", "Sony's database is busy right now - nothing changed"));
    else snprintf(grund, gl, SD("Sonys Datenbank ließ sich gerade nicht vollständig lesen oder schreiben (Arbeitsspeicher oder Laufwerk, SQLite-Code %d) - nichts geändert",
                                "Sony's database could not be read or written completely right now (memory or drive, SQLite code %d) - nothing changed"), sd_lese);
}
#include "../db/db_unbenutzt.h"

#include "spielstand_db.h"
/* NEU 2.1 (E-0101-02): 1 = der letzte Aufruf in diesem Faden hat abgelehnt, weil Sonys Datenbank anders ist, als die PS5 sie selbst anlegt
 * (Kennung an einer fremden Stelle, unbekannter Aufbau oder Auslöser, beschädigt) - nicht, weil gerade etwas nicht ging */
static _Thread_local int sd_anders;
int spielstand_db_anders(void) { return sd_anders && !sd_lese; }
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

/* NEU 2.1 (F-107, #3674; da_Chris86 1.1.2027: Abweichungen in Sonys Listen sollen das Löschen nicht verhindern): unbenutzte Seiten ("Page 90: never used") heißen nur,
 * dass die Datei größer ist als nötig - jede Zeile stimmt, und SQLite ändert so eine Datei ohne Weiteres (am PC geprüft). Bis hierher las Cleanup sie nur und ließ die
 * Kachel stehen. Jetzt wird die Zahl vor der Änderung gemerkt; danach darf sie nicht größer sein und nichts anderes dabeistehen, sonst wird zurückgenommen.
 * -1 = in diesem Aufruf noch nicht geprüft */
static _Thread_local long sd_unb_app = -1, sd_unb_ai = -1;
static int sd_seiten_ok(long *vor, long jetzt) { if (*vor < 0) { *vor = jetzt; return 1; } return jetzt <= *vor; }
/* PRAGMA quick_check: 1 = genau eine Zeile "ok", oder nur unbenutzte Seiten und danach nicht mehr als vorher */
static int sd_heil(sqlite3 *h, const char *name, char *grund, size_t gl)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h, "PRAGMA quick_check(100000)", -1, &st, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Prüfung nicht möglich (%s)", "check not possible (%s)"), sqlite3_errmsg(h)); return 0; }
    int zeilen = 0, ok = 0, leer = 0, rc; long seiten = 0;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        const char *z = (const char *)sqlite3_column_text(st, 0); int u = db_nur_unbenutzt(z);
        if (++zeilen == 1 && z && !strcmp(z, "ok")) ok = 1;
        if (u > 0) { leer++; seiten += u; if (!strncmp(z, "*** in database ai ", 19)) name = "appinfo.db"; }   /* geprüft wird auch die dazu geöffnete Datei - die richtige nennen */
    }
    sqlite3_finalize(st);
    if (rc == SQLITE_DONE && !zeilen && !sd_lese) sd_lese = SQLITE_NOMEM;   /* NEU 2.1 (Prüfung 803): gar keine Zeile liefert quick_check nur, wenn ihm für die Meldung der Speicher fehlt */
    if (rc == SQLITE_DONE && zeilen > 0 && leer == zeilen) { if (sd_seiten_ok(&sd_unb_app, seiten)) return 1;
        sd_anders = 1; snprintf(grund, gl, SD("%s hätte danach mehr unbenutzte Seiten (quick_check) - zurückgenommen, nichts geändert", "%s would have more unused pages afterwards (quick_check) - rolled back, nothing changed"), name); return 0; }   /* NEU 2.1 (F-088, #3674): nicht beschädigt, aber ändern wir nie */
    if (rc != SQLITE_DONE || zeilen != 1 || !ok) { sd_anders = rc == SQLITE_DONE; snprintf(grund, gl, SD("%s ist beschädigt (quick_check) - nichts geändert", "%s is damaged (quick_check) - nothing changed"), name); return 0; }
    (void)sd_seiten_ok(&sd_unb_app, 0);
    return 1;
}

int spielstand_db_austragen(const char *db, const char *titel, int *zeilen, char *grund, size_t gl)
{
    *zeilen = 0; sd_anders = 0; sd_lese = 0; sd_unb_app = sd_unb_ai = -1;
    if (gl) grund[0] = 0;
    if (!db || !titel || !titel[0]) { snprintf(grund, gl, "%s", SD("Aufruf unvollständig - nichts geändert", "incomplete call - nothing changed")); return -1; }
    struct stat st;
    if (stat(db, &st) != 0 || !S_ISREG(st.st_mode)) { snprintf(grund, gl, SD("Spielstand-Liste %s nicht gefunden", "saved data list %s not found"), db); return -1; }
    sqlite3 *h = NULL;
    if (sqlite3_open_v2(db, &h, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Spielstand-Liste nicht zu öffnen (%s)", "saved data list cannot be opened (%s)"), h ? sqlite3_errmsg(h) : SD("kein Speicher", "out of memory"));
        sqlite3_close(h); return -1;
    }
    sqlite3_busy_timeout(h, 3000);   /* wie MacheteSVG (PRAGMA busy_timeout=3000) */
    if (sqlite3_exec(h, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Spielstand-Liste ist gerade belegt (%s) - nichts geändert", "saved data list is busy right now (%s) - nothing changed"), sqlite3_errmsg(h));
        sqlite3_close(h); return -1;
    }
    int erg = -1, n = -1;
    sqlite3_stmt *s = NULL;
    if (!sd_heil(h, "Spielstand-Liste", grund, gl)) goto zurueck;
    if (sqlite3_prepare_v2(h, "SELECT count(*) FROM savedata WHERE title_id = ?1", -1, &s, NULL) != SQLITE_OK) {
        sd_anders = 1; snprintf(grund, gl, SD("Spielstand-Liste hat nicht den erwarteten Aufbau (%s) - nichts geändert", "saved data list does not have the expected layout (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck;
    }
    sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
    sqlite3_finalize(s); s = NULL;
    if (sd_lese) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (Prüfung 803): sonst zählte eine gestörte Abfrage 0, und "nichts auszutragen" wäre falsch */
    if (n < 0) { snprintf(grund, gl, SD("Einträge ließen sich nicht zählen (%s) - nichts geändert", "entries could not be counted (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    if (n > 0) {
        int tc_vor = sqlite3_total_changes(h);   /* Codex-Prüfung 206 (1): zählt auch, was Trigger ändern */
        long long ges_vor = -1, ges_nach = -1;   /* Codex-Prüfung 204 (1): ändert das Austragen mehr als die gezählten Zeilen (z. B. über einen Trigger), wird zurückgenommen */
        if (sqlite3_prepare_v2(h, "SELECT count(*) FROM savedata", -1, &s, NULL) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) ges_vor = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s); s = NULL;
        if (sd_lese || ges_vor < 0 || sqlite3_get_autocommit(h)) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (F-099) */
        if (sqlite3_prepare_v2(h, "DELETE FROM savedata WHERE title_id = ?1", -1, &s, NULL) != SQLITE_OK) {
            snprintf(grund, gl, SD("Austragen nicht möglich (%s) - nichts geändert", "removing the entry not possible (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck;
        }
        sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
        int rc = sqlite3_step(s);
        sqlite3_finalize(s); s = NULL;
        if (rc != SQLITE_DONE || sqlite3_changes(h) != n) {
            snprintf(grund, gl, SD("Austragen unvollständig (%d von %d, %s) - zurückgenommen, nichts geändert", "removing incomplete (%d of %d, %s) - rolled back, nothing changed"), sqlite3_changes(h), n, sqlite3_errmsg(h)); goto zurueck;
        }
        if (sqlite3_prepare_v2(h, "SELECT count(*) FROM savedata", -1, &s, NULL) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) ges_nach = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s); s = NULL;
        if (ges_vor < 0 || ges_nach != ges_vor - n || sqlite3_total_changes(h) - tc_vor != n) {
            sd_anders = 1; snprintf(grund, gl, "%s", SD("Beim Austragen hätten sich auch andere Einträge der Spielstand-Liste geändert - zurückgenommen, nichts geändert", "removing would also have changed other entries of the saved data list - rolled back, nothing changed")); goto zurueck;
        }
    }
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Spielstand-Liste ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "saved data list could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck;
    }
    erg = 0; *zeilen = n;
    goto ende;
zurueck:
    if (erg != 0 && sd_lese) sd_unlesbar(grund, gl);   /* NEU 2.1 (Prüfung 803) */
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
ende:
    sqlite3_close(h);
    return erg;
}

/* NEU 1.0.7 (da_Chris86 01.11.2026 22:03 "löschen, wenn normale Sony- oder Kachellöschungen nicht funktionieren"; PS5-Test
 * start/archiv/test_rdr2b.c 22:08): kaputte Zusatzinhalt-Angaben eines Titels in Sonys App-Datenbank (appinfo.db) reparieren.
 * Befund Red Dead Redemption 2 (CUSA08519, umgebauter Patch): SERVICE_ID_ADDCONT_ADD_1..7 = "\r\n  " - Sonys Deinstallation brach daran
 * ab (0x80B21B02, leere Kennung beim Austragen der Zusatzinhalte), im PS5-Menü stürzte ShellCore ab. Gültig ist eine Kennung wie
 * EP1004-CUSA15490_00 oder 0/leer (= unbenutzt, so bei L.A. Noire). Repariert wird nur, was keins von beidem ist: Wert 0.
 * Ablauf: 1. nur lesen und zählen (keine Sperre) - nichts kaputt: fertig, nichts geändert, nichts gesichert (der Normalfall).
 *         2. sonst wie spielstand_db_austragen: BEGIN IMMEDIATE, quick_check, neu zählen, UPDATE (genau so viele Zeilen wie
 *            gezählt, sonst ROLLBACK), COMMIT. Ohne Sicherung (da_Chris86 02.11.2026 15:44 - bis dahin vorher eine auf dem Stick).
 * 0 = ok (*zeilen = so viele Werte repariert, 0 = nichts zu tun), -1 = kaputt, aber nichts geändert, -2 = Prüfung nicht möglich. */
/* Codex-Prüfung 47 (1): nur Leerzeichen = unbenutzter Platzhalter (PS5-Test 03.11.2026, GTA Definitive Editions: 19 Leerzeichen) - nicht ändern */
#define AZ_KAPUTT "titleId = ?1 AND key GLOB 'SERVICE_ID_ADDCONT_ADD_[0-9]*' AND NOT (val IS NULL OR val = 0 OR val = '' OR val = '0' OR " \
                  "(typeof(val) = 'text' AND trim(val, ' ') = '') OR " \
                  "(length(val) = 19 AND val GLOB '[A-Z][A-Z][0-9][0-9][0-9][0-9]-[A-Z][A-Z][A-Z][A-Z][0-9][0-9][0-9][0-9][0-9]_[0-9][0-9]'))"
static int az_zaehlen(sqlite3 *h, const char *titel)
{
    sqlite3_stmt *s = NULL; int n = -1;
    if (sqlite3_prepare_v2(h, "SELECT count(*) FROM tbl_appinfo WHERE " AZ_KAPUTT, -1, &s, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
    sqlite3_finalize(s);
    return n;
}
int appinfo_zusatz_reparieren(const char *db, const char *titel, int *zeilen, char *grund, size_t gl)
{
    *zeilen = 0; sd_lese = 0; sd_unb_app = sd_unb_ai = -1;
    if (gl) grund[0] = 0;
    if (!db || !titel || !titel[0]) { snprintf(grund, gl, "%s", SD("Aufruf unvollständig", "incomplete call")); return -2; }
    struct stat st;
    if (stat(db, &st) != 0 || !S_ISREG(st.st_mode)) { snprintf(grund, gl, SD("App-Datenbank %s nicht gefunden", "app database %s not found"), db); return -2; }
    sqlite3 *h = NULL;
    if (sqlite3_open_v2(db, &h, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("App-Datenbank nicht zu öffnen (%s)", "app database cannot be opened (%s)"), h ? sqlite3_errmsg(h) : SD("kein Speicher", "out of memory"));
        sqlite3_close(h); return -2;
    }
    sqlite3_busy_timeout(h, 3000);
    int n = az_zaehlen(h, titel);
    if (sd_lese) { n = -1; sd_unlesbar(grund, gl); }   /* NEU 2.1 (Prüfung 803) */
    else if (n < 0) snprintf(grund, gl, SD("Zusatzinhalt-Angaben ließen sich nicht lesen (%s)", "add-on information could not be read (%s)"), sqlite3_errmsg(h));
    sqlite3_close(h); h = NULL;
    if (n < 0) return -2;
    if (n == 0) return 0;
    if (sqlite3_open_v2(db, &h, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("App-Datenbank nicht zum Ändern zu öffnen (%s)", "app database cannot be opened for changing (%s)"), h ? sqlite3_errmsg(h) : SD("kein Speicher", "out of memory"));
        sqlite3_close(h); return -1;
    }
    sqlite3_busy_timeout(h, 3000);
    if (sqlite3_exec(h, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("App-Datenbank ist gerade belegt (%s) - nichts geändert", "app database is in use right now (%s) - nothing changed"), sqlite3_errmsg(h));
        sqlite3_close(h); return -1;
    }
    int erg = -1, n2 = -1;
    sqlite3_stmt *s = NULL;
    if (!sd_heil(h, "App-Datenbank", grund, gl)) goto zurueck;
    n2 = az_zaehlen(h, titel);
    if (sd_lese) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (Prüfung 803) */
    if (n2 < 0) { snprintf(grund, gl, SD("Zusatzinhalt-Angaben ließen sich nicht zählen (%s) - nichts geändert", "add-on information could not be counted (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    if (n2 > 0) {
        if (sqlite3_prepare_v2(h, "UPDATE tbl_appinfo SET val = 0 WHERE " AZ_KAPUTT, -1, &s, NULL) != SQLITE_OK) {
            snprintf(grund, gl, SD("Reparatur nicht möglich (%s) - nichts geändert", "repair not possible (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck;
        }
        sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
        int rc = sqlite3_step(s);
        sqlite3_finalize(s); s = NULL;
        if (rc != SQLITE_DONE || sqlite3_changes(h) != n2) {
            snprintf(grund, gl, SD("Reparatur unvollständig (%d von %d, %s) - zurückgenommen, nichts geändert", "repair incomplete (%d of %d, %s) - rolled back, nothing changed"), sqlite3_changes(h), n2, sqlite3_errmsg(h)); goto zurueck;
        }
    }
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("App-Datenbank ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "app database could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck;
    }
    erg = 0; *zeilen = n2;
    goto ende;
zurueck:
    if (erg != 0 && sd_lese) sd_unlesbar(grund, gl);   /* NEU 2.1 (Prüfung 803) */
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
ende:
    sqlite3_close(h);
    return erg;
}

/* =====================================================================================================================
 * NEU 1.0.10 (da_Chris86 12.11.2026 21:40, TabShifter TBSH00001): Kachel, die ein Programm direkt in Sonys Datenbanken eingetragen hat
 * (ohne Sonys Installation) und von der nachweislich keine Datei mehr da ist, gezielt aus app.db und appinfo.db austragen.
 * Grundlage: TabShifter (github xvvulcanvx/PS5-TabShifter main.c install_tabshifter_launcher) kopiert die Zeilen einer anderen App in
 * tbl_contentinfo, tbl_iconinfo_<Benutzer>, tbl_concepticoninfo_<Benutzer> und appinfo.db tbl_appinfo und ändert die Kennung; Sony lehnt
 * das Entfernen ab (PS5-Test 12.11.2026 12:46, 0x80F50005). Die Deinstallation der Gemeinschaft (PR #21) löscht dieselben Stellen
 * ungeprüft (Rückgabewerte nicht ausgewertet, zwei getrennte Schreibvorgänge). Hier stattdessen - für jede Kennung gleich, ohne Namen:
 *  1. app.db öffnen, appinfo.db dazu (ATTACH) - beide in EINEM Schreibvorgang: alles oder nichts über beide Dateien
 *  2. BEGIN IMMEDIATE (Sonys Dienste warten, höchstens 3 s, sonst nichts geändert), quick_check beider Dateien
 *  3. Bedingungen: genau eine Zeile in tbl_contentinfo, uninstallable = 1, keine Systemkennung, KEIN Sony-Paket (contentId leer - so
 *     stehen auf da_Chris86s PS5 genau die Homebrew-Kacheln mit Webseite auf 127.0.0.1 da; Spiele, Apps und PKG-Homebrew haben eine
 *     contentId und gehen nur über Sony), die Spielgruppe (localConceptId) gehört keinem anderen Titel, kein Auslöser (Trigger), der beim
 *     Löschen etwas anderes ändert
 *  4. jede Zeile in JEDER Tabelle beider Dateien, in der die Kennung vorkommt, muss zu den bekannten Stellen gehören - sonst nichts
 *  5. zählen, löschen (genau so viele Zeilen wie gezählt), danach: die Kennung steht nirgends mehr, quick_check, Fremdschlüssel-Prüfung
 *     nicht schlechter als vorher - dann COMMIT, sonst ROLLBACK
 * nur_pruefen: alles bis auf das Löschen (am Ende ROLLBACK). Dateien werden hier nicht angefasst. *verweis (darf NULL sein): Adresse der
 * Kachel (pprDeeplinkUri) - der Aufrufer prüft damit, ob das Programm gerade läuft.
 * 0 = ausgetragen bzw. (nur_pruefen) austragbar, *zeilen = Anzahl Zeilen; -1 = nichts geändert (*grund); -2 = Prüfung nicht möglich. */
typedef struct { const char *schema, *tabelle, *wo; int art; long long n; int frei; int angaben; int modus; const char *setze; } kz_stelle;   /* modus (NEU 2.1): 0 Zeilen
                                                                                                    * löschen, 1 auf den Zustand der Bibliothek setzen (setze), 2 bleiben unangetastet */   /* frei: Bit 1 tabelle, Bit 2 wo mit sqlite3_mprintf (NEU 1.9);
                                                                                                    * angaben: Zeilen ohne die Kennung (Angaben einer verwaisten Spielgruppe, NEU 1.9) */   /* art 0: ?1 = Kennung, 1: ?1 = Spielgruppe, 2: beides */
static int kz_spalte_da(sqlite3 *h, const char *schema, const char *tab, const char *sp)
{
    char *q = sqlite3_mprintf("SELECT count(*) FROM pragma_table_info(%Q, %Q) WHERE name = %Q", tab, schema, sp);
    sqlite3_stmt *s = NULL; int n = -1;
    if (q && sqlite3_prepare_v2(h, q, -1, &s, NULL) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
    sqlite3_finalize(s); sqlite3_free(q);
    return n;
}
static long long kz_zahl(sqlite3 *h, const char *sql, const char *a1, const char *a2)
{
    sqlite3_stmt *s = NULL; long long n = -1;
    if (sqlite3_prepare_v2(h, sql, -1, &s, NULL) != SQLITE_OK) return -1;
    if (a1) sqlite3_bind_text(s, 1, a1, -1, SQLITE_TRANSIENT);
    if (a2) sqlite3_bind_text(s, 2, a2, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int64(s, 0);
    sqlite3_finalize(s);
    return n;
}
/* in wie vielen Zeilen der Tabelle kommt die Kennung irgendwo vor (jede Spalte als Text)? -1 = Fehler */
static long long kz_vorkommen(sqlite3 *h, const char *schema, const char *tab, const char *titel)
{
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, %Q)", tab, schema);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return -1; }
    sqlite3_free(q);
    char *bed = NULL;
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        char *t = sqlite3_mprintf("%s%sinstr(CAST(\"%w\" AS TEXT), ?1) > 0", bed ? bed : "", bed ? " OR " : "", sp);
        sqlite3_free(bed); bed = t;
        if (!bed) break;
    }
    sqlite3_finalize(s);
    if (!bed) return 0;
    char *z = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE %s", schema, tab, bed);
    sqlite3_free(bed);
    long long n = z ? kz_zahl(h, z, titel, NULL) : -1;
    sqlite3_free(z);
    return n;
}
/* NEU 2.1 (F-082): wie kz_vorkommen, aber nur in den Zeilen einer bekannten Stelle. Bei einem Spiel mit Sonys Konzeptnummer (cid:scp:...) nennen nur wenige
 * Angaben der Spielgruppe die Kennung (.43/.44: 2 bis 4 von 28 bis 113) - bis 2.0 wurde mit allen verglichen, und jede echte tote Kachel eines PS5-Spiels blieb
 * als "unbekannte Stelle" stehen. */
static long long kz_vorkommen_in(sqlite3 *h, const kz_stelle *st, const char *titel, const char *lc)
{
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, %Q)", st->tabelle, st->schema), *bed = NULL;
    sqlite3_stmt *s = NULL; long long n = -1;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return -1; }
    sqlite3_free(q);
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0); if (!sp) continue;
        char *t = sqlite3_mprintf("%s%scoalesce(instr(CAST(\"%w\" AS TEXT), ?3), 0) > 0", bed ? bed : "", bed ? " OR " : "", sp);
        sqlite3_free(bed); bed = t; if (!bed) break;
    }
    sqlite3_finalize(s); s = NULL;
    q = bed ? sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE (%s) AND (%s)", st->schema, st->tabelle, st->wo, bed) : NULL;
    sqlite3_free(bed);
    if (q && sqlite3_prepare_v2(h, q, -1, &s, NULL) == SQLITE_OK) {
        sqlite3_bind_text(s, 1, st->art == 1 ? lc : titel, -1, SQLITE_TRANSIENT);
        if (st->art == 2) sqlite3_bind_text(s, 2, lc, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 3, titel, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int64(s, 0);
    }
    sqlite3_finalize(s); sqlite3_free(q);
    return n;
}
/* NEU 2.1 (F-081/F-082, doku/SONY_DATENBANKEN.md): Kennt das Konto den Titel (gekauft oder gespielt), löscht Sony beim Deinstallieren seine Zeile nicht, es leert nur
 * die Angaben dieser Konsole - so stehen alle 566 Einträge der Bibliothek (und 430 ihrer Spielgruppen) auf der .44. Genau das macht Cleanup jetzt auch; bis 2.0
 * verschwand der Eintrag der Bibliothek mit. merkmal: die Spalten aus Sonys Katalog, an denen man es erkennt; "0", wenn es sie nicht gibt (ältere Firmware). */
static char *kz_bib_merkmal(sqlite3 *h, const char *t, int gruppe)
{
    static const char *const SP[2][2] = { { "utmTitleName", "entSkuId" }, { "ucmConceptName", NULL } };
    char *m = NULL;
    for (int i = 0; i < 2 && SP[gruppe][i]; i++) if (kz_spalte_da(h, "main", t, SP[gruppe][i]) == 1) {
        char *x = sqlite3_mprintf("%s%scoalesce(CAST(\"%w\" AS TEXT), '') <> ''", m ? m : "", m ? " OR " : "", SP[gruppe][i]); sqlite3_free(m); m = x; if (!m) return NULL; }
    if (!m) return sqlite3_mprintf("0");
    char *k = sqlite3_mprintf("(%s)", m); sqlite3_free(m); return k;
}
static char *kz_bib_setze(sqlite3 *h, const char *t, int gruppe)   /* nur Spalten, die es gibt; NULL = kein Speicher oder nichts zu setzen */
{
    static const char *const I[][2] = { { "lastAccessTime", "NULL" }, { "lastAccessIndex", "0" }, { "lastPlayedIndex", "NULL" }, { "lastPlayedDateOnConsole", "NULL" }, { "playedTimeOnConsole", "NULL" },
        { "installedDate", "NULL" }, { "installStatus", "0" }, { "deeplinkUri", "NULL" }, { "lastLaunchMethod", "0" }, { "emsPushedFlag", "NULL" }, { "dispLocation", "coalesce(dispLocation, 0) & ~128" },
        { "recentActivityDatePlayedOrInstalled", "lastPlayedDate" }, { NULL, NULL } };
    static const char *const G[][2] = { { "lastAccessIndex", "NULL" }, { "lastPlayedDateOnConsole", "NULL" }, { "promoteTime", "NULL" }, { "deeplinkUri", "NULL" }, { "metaDataPath", "NULL" },
        { "icon0Info", "NULL" }, { "pic0Info", "NULL" }, { "snd0Info", "NULL" }, { NULL, NULL } };
    const char *const (*L)[2] = gruppe ? G : I; char *m = NULL;
    for (int i = 0; L[i][0]; i++) {
        if (kz_spalte_da(h, "main", t, L[i][0]) != 1 || (!strcmp(L[i][1], "lastPlayedDate") && kz_spalte_da(h, "main", t, "lastPlayedDate") != 1)) continue;
        char *x = sqlite3_mprintf("%s%s\"%w\" = %s", m ? m : "", m ? ", " : "", L[i][0], L[i][1]); sqlite3_free(m); m = x; if (!m) return NULL;
    }
    return m;
}
/* NEU 1.8 (#1443/#1277/#1098, da_Chris86 10.12.2026: "es wohnen 3 Leute drin und 2 sind ausgezogen, dann müssten wir halt rausfinden,
 * welche 2 ausgezogen sind"): Zeilen, die einem ANDEREN Titel gehören und die Kennung nur als Verweis nennen. Bis 1.7 blockierte jede
 * solche Zeile das Austragen ("unbekannte Stelle") - auch wenn dort nur ein Kaufvermerk stand. Belegt:
 *  - tbl_iconinfo_<Benutzer>, Spalten entSkuId / entRelatedTitles1..: Sonys Kaufdaten des anderen Titels. #1443: die Zeile von Spider-Man
 *    Remastered (PPSA01468) nennt Miles Morales (PPSA01417) in entRelatedTitles - Ultimate Edition; die Zeile der PS4-Fassung (CUSA17776)
 *    nennt in entSkuId das Produkt EP9000-PPSA01417_00-... ("PS4 & PS5", laut PlayStation Store). Die Zeile gehört dem anderen Titel und
 *    enthält dessen Kaufdaten (G1) - sie bleibt unangetastet, der Vermerk darf stehen bleiben (er hängt am Kauf, nicht an der Installation:
 *    in #1443 nennen sich zwei nicht installierte Titel gegenseitig).
 *  - tbl_info_<Benutzer>, Schlüssel init_order_list: Sonys Liste der ersten Kachel-Reihenfolge. Sony selbst lässt darin Titel stehen, die
 *    nicht mehr installiert sind (Sicherung von da_Chris86s PS5 08.12.2026: PPSA01325 in der Liste, nicht in tbl_contentinfo).
 *  - NEU 1.8 (#1585, da_Chris86 11.12.2026): tbl_addon_<Benutzer>, Spalten entitlementId / titleId: Sonys Zusatzinhalt-Einträge des Kontos.
 *    Belegt auf da_Chris86s PS5 (12.00, 11.12.2026): RDR2 mit zwei DLCs über ps4mount eingebunden - Sony schreibt dafür KEINE Zeile in
 *    diese Tabelle; leer ist sie auch nach Installationen. Die Zeilen in #1585 (NieR Replicant/Automata) sind also Kaufdaten des Kontos (G1),
 *    keine Installationsreste - sie bleiben unangetastet und blockieren das Austragen nicht mehr (wie Kaufvermerke anderer Titel).
 *  - NEU 2.0 (#2910, da_Chris86 24.12.2026: "genau für solche Fälle soll doch PS5 Cleanup da sein"): main.tbl_contentinfo, Spalte
 *    AppInfoJson, und ai.tbl_appinfo, Spalte val: Sonys Kopie der Paket-Angaben (param.json) eines ANDEREN, installierten Titels. Sie
 *    nennen fremde Kennungen z. B. als SAVE_DATA_TRANSFER_TITLE_ID_LIST(_PS4) (Spielstände übernehmen von ...), SERVICE_ID_ADDCONT_ADD_n
 *    (Zusatzinhalte), INSTALL_DIR_SAVEDATA - belegt an den Sicherungen von da_Chris86s PS5 (app.db/appinfo.db, 8 Titel). Das sind feste
 *    Angaben aus dem Paket des anderen Spiels, sie hängen nicht an der Installation des genannten Titels. #2910: Harry Potter: Quidditch
 *    Champions (PPSA05834, Ordner leer) blieb als tote Kachel, weil die Zeile von PPSA01593 die Kennung in AppInfoJson nannte. Die Zeile
 *    des anderen Titels bleibt unangetastet. Nicht gezählt (bleibt "unbekannte Stelle"): die Angabe enthält einen Pfad zur Kennung
 *    ("/<Kennung>", z. B. _org_path) - dann liegt der andere Titel womöglich in deren Ordner.
 *  - NEU 2.0 (28.12.2026, beim Nachgehen von #3322 gefunden): tbl_info_<Benutzer>, Schlüssel hidden_item_<Kennung>, Wert = dieselbe
 *    Kennung: "in der Bibliothek ausgeblendet", eine Einstellung des Kontos. Belegt an der Sicherung der .44 (14.42): 110 solche Zeilen,
 *    keine einzige für einen installierten Titel. Sie hängt nicht an der Installation und bleibt unangetastet.
 * Gezählt wird nur eine Zeile, in der die Kennung in KEINER anderen Spalte steht (Ausnahme hidden_item_: Schlüssel und Wert genau so).
 * Alles andere bleibt "unbekannte Stelle" und blockiert.
 * Rückgabe: Zahl solcher Zeilen, 0 = keine oder Tabelle anderer Art, -1 = Fehler. Nur lesen. */
static long long kz_fremdverweise(sqlite3 *h, const char *schema, const char *tab, const char *titel)
{
    const char *besitz = NULL;
    int art = 0;
    if (!strncmp(tab, "tbl_iconinfo_", 13)) { art = 1; besitz = "CAST(\"titleId\" AS TEXT) <> ?1"; }
    else if (!strncmp(tab, "tbl_info_", 9)) { art = 2; besitz = "CAST(\"key\" AS TEXT) = 'init_order_list'"; }
    else if (!strncmp(tab, "tbl_addon_", 10)) { art = 3; besitz = "1"; }   /* NEU 1.8 (#1585): Zusatzinhalt-Kaufdaten des Kontos */
    else if (!strcmp(schema, "main") && !strcmp(tab, "tbl_contentinfo")) {   /* NEU 2.0 (#2910): Paket-Angaben eines anderen Titels */
        art = 4; besitz = "CAST(\"titleId\" AS TEXT) <> ?1 AND coalesce(instr(CAST(\"AppInfoJson\" AS TEXT), '/' || ?1), 0) = 0"; }
    else if (!strcmp(schema, "ai") && !strcmp(tab, "tbl_appinfo")) {   /* NEU 2.0 (#2910): dieselben Angaben in appinfo.db */
        art = 5; besitz = "CAST(\"titleId\" AS TEXT) <> ?1 AND coalesce(instr(CAST(\"val\" AS TEXT), '/' || ?1), 0) = 0"; }
    else return 0;
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, %Q)", tab, schema);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return -1; }
    sqlite3_free(q);
    char *ref = NULL, *rest = NULL; int besitz_da = 0, fehler = 0;
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        if ((art == 1 && !strcmp(sp, "titleId")) || (art == 2 && !strcmp(sp, "key")) || (art == 3 && !strcmp(sp, "entitlementId"))
            || ((art == 4 || art == 5) && !strcmp(sp, "titleId"))) besitz_da = 1;
        int verweis = art == 1 ? (!strcmp(sp, "entSkuId") || !strncmp(sp, "entRelatedTitles", 16))
                    : art == 2 ? !strcmp(sp, "value") : art == 3 ? (!strcmp(sp, "entitlementId") || !strcmp(sp, "titleId"))
                    : art == 4 ? !strcmp(sp, "AppInfoJson") : !strcmp(sp, "val");
        char **ziel = verweis ? &ref : &rest;
        char *t = sqlite3_mprintf("%s%scoalesce(instr(CAST(\"%w\" AS TEXT), ?1), 0) > 0", *ziel ? *ziel : "", *ziel ? " OR " : "", sp);
        sqlite3_free(*ziel); *ziel = t;
        if (!t) { fehler = 1; break; }
    }
    sqlite3_finalize(s);
    long long n = 0;
    if (!fehler && besitz_da && ref) {
        char *z = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE %s AND (%s) AND NOT (%s)", schema, tab, besitz, ref, rest ? rest : "0");
        n = z ? kz_zahl(h, z, titel, NULL) : -1;
        sqlite3_free(z);
        if (n >= 0 && art == 2) {   /* NEU 2.0: ausgeblendet in der Bibliothek - Schlüssel und Wert nennen genau diese Kennung */
            z = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE CAST(\"key\" AS TEXT) = 'hidden_item_' || ?1 AND CAST(\"value\" AS TEXT) = ?1", schema, tab);
            long long v = z ? kz_zahl(h, z, titel, NULL) : -1;
            sqlite3_free(z);
            n = v < 0 ? -1 : n + v;
        }
    } else if (fehler) n = -1;
    sqlite3_free(ref); sqlite3_free(rest);
    return n;
}
/* NEU 1.7 (#1277/#1098, da_Chris86 08.12.2026: "jetzt weißt du nicht den Fehler, woher es wirklich liegt"): für das Protokoll, wenn die
 * Kennung an einer unbekannten Stelle steht - in welchen Spalten, und gehört eine dieser Zeilen einem ANDEREN Titel? Dann teilt sich
 * die Kennung etwas mit einem anderen Spiel, und blind löschen würde dessen Kachel beschädigen. Nur lesen, ändert nichts. */
static char *kz_konzept_waise(sqlite3 *h, const char *t);   /* weiter unten (NEU 1.9) */
static void kz_stelle_erklaeren(sqlite3 *h, const char *schema, const char *tab, const char *titel, char *aus, size_t al)
{
    if (!al) return;
    aus[0] = 0; size_t l = 0;
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, %Q)", tab, schema);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return; }
    sqlite3_free(q);
    char tcol[64] = ""; char *bed = NULL;
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        if (!tcol[0] && (!strcmp(sp, "titleId") || !strcmp(sp, "primaryTitleId"))) snprintf(tcol, sizeof tcol, "%s", sp);
        char *z = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE instr(CAST(\"%w\" AS TEXT), ?1) > 0", schema, tab, sp);
        long long n = z ? kz_zahl(h, z, titel, NULL) : -1;
        sqlite3_free(z);
        if (n > 0 && l + 1 < al) l += (size_t)snprintf(aus + l, al - l, "%s%s %lld", l ? ", " : SD("Spalten: ", "columns: "), sp, n);
        char *t = sqlite3_mprintf("%s%sinstr(CAST(\"%w\" AS TEXT), ?1) > 0", bed ? bed : "", bed ? " OR " : "", sp);
        sqlite3_free(bed); bed = t;
    }
    sqlite3_finalize(s);
    if (bed && !strncmp(tab, "tbl_info_", 9) && kz_spalte_da(h, schema, tab, "key") == 1 && l + 1 < al) {   /* NEU 2.0 (#3322): unter welchem Schlüssel? Ohne ihn war die Ursache aus der Meldung nicht zu klären */
        char *z = sqlite3_mprintf("SELECT CAST(\"key\" AS TEXT) FROM \"%w\".\"%w\" WHERE %s ORDER BY 1 LIMIT 4", schema, tab, bed);
        sqlite3_stmt *u = NULL;
        if (z && sqlite3_prepare_v2(h, z, -1, &u, NULL) == SQLITE_OK) {
            sqlite3_bind_text(u, 1, titel, -1, SQLITE_TRANSIENT);
            int k = 0;
            while (sqlite3_step(u) == SQLITE_ROW && l + 1 < al) {
                const char *o = (const char *)sqlite3_column_text(u, 0);
                char name[49]; int m = 0;   /* nur Namenszeichen, gekürzt - der Schlüssel kommt aus Sonys Datei ins Protokoll */
                for (int i = 0; o && o[i] && m < (int)sizeof name - 1; i++)
                    name[m++] = (o[i] >= 'a' && o[i] <= 'z') || (o[i] >= 'A' && o[i] <= 'Z') || (o[i] >= '0' && o[i] <= '9') || o[i] == '_' || o[i] == '-' ? o[i] : '?';
                name[m] = 0;
                l += (size_t)snprintf(aus + l, al - l, "%s%s", k++ ? ", " : SD("; Schlüssel: ", "; key: "), name);
            }
        }
        sqlite3_finalize(u); sqlite3_free(z);
    }
    if (tcol[0] && bed && l + 1 < al) {   /* Zeilen mit der Kennung, die einem anderen Titel gehören */
        char *z = sqlite3_mprintf("SELECT DISTINCT CAST(\"%w\" AS TEXT) FROM \"%w\".\"%w\" WHERE CAST(\"%w\" AS TEXT) <> ?1 AND (%s) LIMIT 5",
                                  tcol, schema, tab, tcol, bed);
        sqlite3_stmt *u = NULL;
        if (z && sqlite3_prepare_v2(h, z, -1, &u, NULL) == SQLITE_OK) {
            sqlite3_bind_text(u, 1, titel, -1, SQLITE_TRANSIENT);
            int k = 0;
            while (sqlite3_step(u) == SQLITE_ROW && l + 1 < al) {
                const char *o = (const char *)sqlite3_column_text(u, 0);
                if (!o) continue;
                /* NEU 1.8 (#1443, "welche 2 ausgezogen sind"): steht der andere Titel noch in Sonys Titel-Liste? */
                long long da = kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1", o, NULL);
                long long ka = -1;   /* NEU 1.9 (#2181): steht der andere Titel noch als Kachel (tbl_iconinfo desselben Benutzers)? */
                if (da == 0 && !strncmp(tab, "tbl_concepticoninfo_", 20)) {
                    char *ki = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"tbl_iconinfo_%w\" WHERE titleId = ?1", schema, tab + 20);
                    ka = ki ? kz_zahl(h, ki, o, NULL) : -1;
                    sqlite3_free(ki);
                }
                long long gt = -1;   /* NEU 1.9 (Prüfung 687): benutzt noch ein anderer Titel (Titel-Liste oder Kachel eines Benutzers) diese Spielgruppe? */
                if (da == 0 && ka <= 0 && !strncmp(tab, "tbl_concepticoninfo_", 20)) {
                    char *gq = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" k WHERE CAST(k.primaryTitleId AS TEXT) = ?1 AND k.localConceptId IS NOT NULL AND"
                                               " (k.localConceptId IN (SELECT c.localConceptId FROM main.tbl_contentinfo c WHERE c.titleId <> ?2)"
                                               " OR k.localConceptId IN (SELECT i.localConceptId FROM \"%w\".\"tbl_iconinfo_%w\" i WHERE i.titleId <> ?2))", schema, tab, schema, tab + 20);
                    gt = gq ? kz_zahl(h, gq, o, titel) : -1;
                    sqlite3_free(gq);
                }
                long long wg = -1;   /* NEU 1.9 (Prüfung 687/688): greift die Regel für verwaiste Spielgruppen nicht - warum? (0: noch eingetragen, -3: Aufbau anders) */
                if (da == 0 && ka <= 0 && gt <= 0 && !strncmp(tab, "tbl_concepticoninfo_", 20) && !strcmp(schema, "main")) {
                    char *w = kz_konzept_waise(h, tab);
                    if (!w) wg = -3;
                    else { char *wq = sqlite3_mprintf("SELECT count(*) FROM main.\"%w\" WHERE CAST(primaryTitleId AS TEXT) = ?2 AND %s", tab, w);
                           wg = wq ? kz_zahl(h, wq, titel, o) : -1; sqlite3_free(wq); sqlite3_free(w); }
                }
                l += (size_t)snprintf(aus + l, al - l, "%s%s%s%s%s%s", k++ ? ", " : SD("; gehört auch zu: ", "; also belongs to: "), o,
                                      da > 0 ? SD(" (in Sonys Titel-Liste)", " (in Sony's title list)") : da == 0 ? SD(" (nicht in Sonys Titel-Liste)", " (not in Sony's title list)") : "",
                                      ka > 0 ? SD(", noch als Kachel eingetragen", ", still registered as a tile") : "",
                                      gt > 0 ? SD(", seine Spielgruppe benutzt noch ein anderer Titel", ", its game group is still used by another title") : "",
                                      wg == 0 ? SD(", Titel oder Spielgruppe noch bei einem Benutzer eingetragen (oder die Kennung nicht nur im Bild)",
                                                   ", title or game group still registered for a user (or the ID not only in the picture)")
                                      : wg == -3 ? SD(", Regel für verwaiste Spielgruppen hier nicht anwendbar (Aufbau anders)", ", rule for orphaned game groups not applicable (different layout)") : "");
            }
        }
        sqlite3_finalize(u); sqlite3_free(z);
    }
    sqlite3_free(bed);
}
/* PRAGMA ai.quick_check: 1 = genau eine Zeile "ok" (wie sd_heil, für die dazu geöffnete appinfo.db) */
static int kz_heil_ai(sqlite3 *h, char *grund, size_t gl)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h, "PRAGMA ai.quick_check(100000)", -1, &st, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Prüfung von appinfo.db nicht möglich (%s) - nichts geändert", "check of appinfo.db not possible (%s) - nothing changed"), sqlite3_errmsg(h)); return 0; }
    int zeilen = 0, ok = 0, leer = 0, rc; long seiten = 0;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) { const char *z = (const char *)sqlite3_column_text(st, 0); int u = db_nur_unbenutzt(z); if (++zeilen == 1 && z && !strcmp(z, "ok")) ok = 1; if (u > 0) { leer++; seiten += u; } }
    sqlite3_finalize(st);
    if (rc == SQLITE_DONE && !zeilen && !sd_lese) sd_lese = SQLITE_NOMEM;   /* NEU 2.1 (Prüfung 803): gar keine Zeile liefert quick_check nur, wenn ihm für die Meldung der Speicher fehlt */
    if (rc == SQLITE_DONE && zeilen > 0 && leer == zeilen) { if (sd_seiten_ok(&sd_unb_ai, seiten)) return 1;
        sd_anders = 1; snprintf(grund, gl, "%s", SD("appinfo.db hätte danach mehr unbenutzte Seiten (quick_check) - zurückgenommen, nichts geändert", "appinfo.db would have more unused pages afterwards (quick_check) - rolled back, nothing changed")); return 0; }   /* NEU 2.1 (F-088/F-107) */
    if (rc != SQLITE_DONE || zeilen != 1 || !ok) { sd_anders = rc == SQLITE_DONE; snprintf(grund, gl, "%s", SD("appinfo.db ist beschädigt (quick_check) - nichts geändert", "appinfo.db is damaged (quick_check) - nothing changed")); return 0; }
    (void)sd_seiten_ok(&sd_unb_ai, 0);
    return 1;
}
/* NEU 1.9 (#2181, da_Chris86 17.12.2026 "Versuche es zu lösen"): Zeile der Spielgruppe (tbl_concepticoninfo_<Benutzer>), die eine
 * ANDERE Fassung desselben Spiels als Haupttitel nennt und die Kennung nur in ihren Bild-Angaben führt. #2181: Tennis World Tour 2 - die
 * PS4-Fassung CUSA23445 war nur noch ein Eintrag in app.db, die Zeile der Spielgruppe nannte als Haupttitel die PS5-Fassung PPSA02019
 * (nicht installiert, nicht in Sonys Titel-Liste) und als Bild ucmIcon0Info die Datei der PS4-Fassung. Bis 1.8 blockierte das ("unbekannte
 * Stelle"). Belegt an den Sicherungen von da_Chris86s PS5 (08.-11.12.2026): Sony führt eine solche Zeile nur für installierte Titel - jede
 * der 19 Zeilen gehört einem Titel aus tbl_contentinfo mit derselben Spielgruppe. Eine Zeile, deren Haupttitel weder in Sonys Titel-Liste
 * noch als Kachel (tbl_iconinfo_<Benutzer>) steht und deren Spielgruppe kein anderer Titel benutzt, hängt also nur noch an der Kennung,
 * die hier ausgetragen wird - sie geht mit, samt den Angaben ihrer Spielgruppe (tbl_conceptmetadata, ai.tbl_conceptinfo - auf da_Chris86s
 * PS5 hat jede Spielgruppen-Zeile dort ihre Angaben). Prüfung 686: Kennung NUR in den Bild-Spalten (P3-3), die Spielgruppe auch von keiner
 * Kachel eines anderen Titels benutzt (P3-1), das Protokoll nennt es (P3-4). Alle anderen Bedingungen (Zählen, Netz, Prüfungen danach)
 * gelten unverändert. Gibt die Bedingung zurück (mit ?1 = Kennung); NULL = Aufbau anders (keine Bild-Spalte, keine Kachel-Tabelle dieses
 * Benutzers): dann wie bisher nur die eigenen Zeilen. */
static int kz_name_ok(const char *t);   /* weiter unten */
/* NEU 1.9 (Prüfung 688): Bedingung "die Kennung (?1) steht in irgendeiner Spalte der Zeile" für die Tabelle t (Spalten mit Alias k.) */
static char *kz_irgendwo(sqlite3 *h, const char *t)
{
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, 'main')", t), *bed = NULL;
    sqlite3_stmt *s = NULL; int fehler = 0;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return NULL; }
    sqlite3_free(q);
    while (!fehler && sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        char *x = sqlite3_mprintf("%s%scoalesce(instr(CAST(k.\"%w\" AS TEXT), ?1), 0) > 0", bed ? bed : "", bed ? " OR " : "", sp);
        sqlite3_free(bed); bed = x;
        if (!x) fehler = 1;
    }
    sqlite3_finalize(s);
    if (fehler) { sqlite3_free(bed); return NULL; }
    return bed;
}
static char *kz_konzept_waise(sqlite3 *h, const char *t)
{
    static const char *const BILD[] = { "ucmIcon0Info", "icon0Info", "ucmPic0Info", "pic0Info", NULL };
    char *bild = NULL, *sonst = NULL, *quer = NULL; int fehler = 0, kacheln = 0;
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, 'main')", t);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return NULL; }
    sqlite3_free(q);
    while (!fehler && sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        int ist_bild = 0;
        for (int i = 0; BILD[i]; i++) if (!strcmp(sp, BILD[i])) ist_bild = 1;
        char **z = ist_bild ? &bild : &sonst;   /* Prüfung 686 P3-3: die Kennung NUR im Bild - in keiner anderen Spalte */
        char *x = sqlite3_mprintf("%s%scoalesce(instr(CAST(\"%w\" AS TEXT), ?1), 0) > 0", *z ? *z : "", *z ? " OR " : "", sp);
        sqlite3_free(*z); *z = x;
        if (!x) fehler = 1;
    }
    sqlite3_finalize(s); s = NULL;
    /* Prüfung 687 (P2): die Angaben einer Spielgruppe (tbl_conceptmetadata, ai.tbl_conceptinfo) gelten für ALLE Benutzer - also darf
     * KEIN Benutzer den Haupttitel als Kachel oder Spielgruppen-Zeile führen und keiner die Spielgruppe benutzen (außer mit der Kennung
     * selbst, die hier ausgetragen wird). Jede Kachel-Tabelle braucht dafür titleId und localConceptId - sonst wie bisher (NULL). */
    if (!fehler && bild && sonst && sqlite3_prepare_v2(h, "SELECT name FROM main.sqlite_master WHERE type = 'table' AND (name GLOB 'tbl_iconinfo_*'"
                                                          " OR name GLOB 'tbl_concepticoninfo_*' OR name GLOB 'tbl_playlist_*') ORDER BY name", -1, &s, NULL) == SQLITE_OK) {
        while (!fehler && sqlite3_step(s) == SQLITE_ROW) {
            const char *n = (const char *)sqlite3_column_text(s, 0);
            if (!n || !kz_name_ok(n)) { fehler = 1; break; }
            char *x = NULL;
            if (!strncmp(n, "tbl_iconinfo_", 13)) {
                if (kz_spalte_da(h, "main", n, "titleId") != 1 || kz_spalte_da(h, "main", n, "localConceptId") != 1) { fehler = 1; break; }
                kacheln++;
                x = sqlite3_mprintf("%s AND CAST(primaryTitleId AS TEXT) NOT IN (SELECT CAST(i.titleId AS TEXT) FROM main.\"%w\" i WHERE i.titleId IS NOT NULL)"
                                    " AND (localConceptId IS NULL OR CAST(localConceptId AS TEXT) NOT IN (SELECT CAST(i.localConceptId AS TEXT) FROM main.\"%w\" i"
                                    " WHERE i.titleId <> ?1 AND i.localConceptId IS NOT NULL))", quer ? quer : "", n, n);
            } else if (!strncmp(n, "tbl_concepticoninfo_", 20) && strcmp(n, t)) {   /* Spielgruppen-Zeilen der anderen Benutzer */
                if (kz_spalte_da(h, "main", n, "primaryTitleId") != 1 || kz_spalte_da(h, "main", n, "localConceptId") != 1) { fehler = 1; break; }
                /* Prüfung 688 (P2): eine Zeile, die die Kennung selbst trägt, ist keine fremde Benutzung - sie geht in diesem Lauf mit (eigene oder
                 * ebenfalls verwaiste Zeile), sonst bremst Schritt 4 ("unbekannte Stelle") */
                char *ir = kz_irgendwo(h, n);
                if (!ir) { fehler = 1; break; }
                x = sqlite3_mprintf("%s AND CAST(primaryTitleId AS TEXT) NOT IN (SELECT CAST(k.primaryTitleId AS TEXT) FROM main.\"%w\" k WHERE k.primaryTitleId IS NOT NULL AND NOT (%s))"
                                    " AND (localConceptId IS NULL OR CAST(localConceptId AS TEXT) NOT IN (SELECT CAST(k.localConceptId AS TEXT) FROM main.\"%w\" k"
                                    " WHERE k.localConceptId IS NOT NULL AND NOT (%s)))", quer ? quer : "", n, ir, n, ir);
                sqlite3_free(ir);
            } else if (!strncmp(n, "tbl_playlist_", 13)) {   /* Prüfung 688: Wiedergabelisten (echter Aufbau: titleId, localConceptId) */
                int ti = kz_spalte_da(h, "main", n, "titleId") == 1, lo = kz_spalte_da(h, "main", n, "localConceptId") == 1;
                if (!lo) {   /* Prüfung 689 P3-1: ohne Spalte localConceptId ist nicht prüfbar, ob ein anderer Titel die Spielgruppe benutzt -
                              * leer darf sie bleiben, mit Zeilen ist die Regel aus (wie bei einer Kachel-Tabelle anderen Aufbaus) */
                    char *cq = sqlite3_mprintf("SELECT count(*) FROM main.\"%w\"", n);
                    long long cn = cq ? kz_zahl(h, cq, NULL, NULL) : -1;
                    sqlite3_free(cq);
                    if (cn != 0) { fehler = 1; break; }
                    continue;
                }
                x = sqlite3_mprintf("%s", quer ? quer : "");
                if (x && ti) { char *y = sqlite3_mprintf("%s AND CAST(primaryTitleId AS TEXT) NOT IN (SELECT CAST(i.titleId AS TEXT) FROM main.\"%w\" i WHERE i.titleId IS NOT NULL)", x, n);
                               sqlite3_free(x); x = y; }
                if (x && lo) { char *y = sqlite3_mprintf("%s AND (localConceptId IS NULL OR CAST(localConceptId AS TEXT) NOT IN (SELECT CAST(i.localConceptId AS TEXT)"
                                                         " FROM main.\"%w\" i WHERE i.localConceptId IS NOT NULL%s))", x, n, ti ? " AND (i.titleId IS NULL OR i.titleId <> ?1)" : "");
                               sqlite3_free(x); x = y; }
            } else continue;
            sqlite3_free(quer); quer = x;
            if (!quer) fehler = 1;
        }
        sqlite3_finalize(s);
    } else fehler = 1;
    char *wo = NULL;
    if (!fehler && kacheln > 0 && quer)
        wo = sqlite3_mprintf("(CAST(primaryTitleId AS TEXT) <> ?1"
                             " AND CAST(primaryTitleId AS TEXT) NOT IN (SELECT CAST(c.titleId AS TEXT) FROM main.tbl_contentinfo c WHERE c.titleId IS NOT NULL)"
                             " AND (localConceptId IS NULL OR CAST(localConceptId AS TEXT) NOT IN (SELECT CAST(c.localConceptId AS TEXT) FROM main.tbl_contentinfo c"
                             " WHERE c.titleId <> ?1 AND c.localConceptId IS NOT NULL))%s"
                             " AND (%s) AND NOT (%s))", quer, bild, sonst);
    sqlite3_free(quer); sqlite3_free(bild); sqlite3_free(sonst);
    return wo;
}
static int kz_name_ok(const char *t)   /* Tabellennamen, die hier zusammengesetzt werden: nur Buchstaben, Ziffern, _ */
{
    if (!t || !t[0]) return 0;
    for (const char *p = t; *p; p++) if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) return 0;
    return 1;
}
/* NEU 1.3 (da_Chris86 21.11.2026, Meldung #87: "Protokoll 87 muss lösbar sein für den User", ohne Sicherung): rest = 1 für die Reste eines
 * Spiels, dessen Dateien an Sony vorbei gelöscht wurden (Sony führt die Kennung nicht mehr im Menü, im Spielordner liegt nichts mehr - das
 * prüft der Aufrufer). Dann gelten die Bedingungen für eine Kachel ohne Sony-Paket nicht (genau eine Zeile in tbl_contentinfo, uninstallable,
 * contentId leer): die Kennung darf in tbl_contentinfo höchstens einmal stehen, die Spielgruppe darf keinem anderen Titel gehören. Alles
 * andere bleibt gleich: nur bekannte Stellen, kein Auslöser, beide Dateien heil, danach nirgends mehr, alles oder nichts. */
/* NEU 1.7 (#1290/#1098; Prüfung 646 B1): Ist ein Auslöser an einer eigenen Tabelle SICHER kein Lösch-Auslöser? Nur dann wird nicht
 * gebremst - im Zweifel bremsen. Gelesen werden ganze Wörter (Buchstaben, Ziffern, _), Kommentare (/ * … * / und -- … Zeilenende)
 * fallen weg, Anführungszeichen und Klammern trennen, Groß/Klein egal. Das Ereignis ist das erste DELETE/INSERT/UPDATE, dem ON folgt
 * (bei UPDATE auch OF) - vor dem ersten Wort BEGIN (ein Name wie trg_begin_x ist EIN Wort, nicht BEGIN).
 * 1 = sicher INSERT oder UPDATE (feuert beim Austragen nicht); 0 = DELETE oder nicht sicher erkannt. Das Netz nach dem Löschen
 * (sqlite3_total_changes, zählt laut SQLite auch Änderungen durch Auslöser und Fremdschlüssel) fängt, was hier doch durchrutscht. */
static int kz_ausloeser_harmlos(const char *sql)
{
    if (!sql) return 0;
    char w[64][16]; int nw = 0;
    const char *p = sql;
    while (*p && nw < 64) {
        if (p[0] == '/' && p[1] == '*') { const char *e = strstr(p + 2, "*/"); if (!e) break; p = e + 2; continue; }
        if (p[0] == '-' && p[1] == '-') { while (*p && *p != '\n') p++; continue; }
        char c = *p;
        /* Prüfung 647 B1: Name oder Text in Anführungszeichen ("…", `…`, […], '…') ist EIN Wort - sein Inhalt zählt nie als
         * Schlüsselwort (sonst machte ein Name wie "x-update on-y" einen Lösch-Auslöser "harmlos") */
        if (c == '"' || c == '`' || c == '[' || c == '\'') {
            char ende = c == '[' ? ']' : c;
            p++;
            while (*p && *p != ende) p++;
            if (*p) p++;
            snprintf(w[nw++], sizeof w[0], "%s", "?");
            continue;
        }
        /* wie SQLite: $ und Bytes ab 0x80 gehören zum Namen (insert$on ist EIN Name, kein INSERT ON) */
        int wz = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '$' || (unsigned char)c >= 0x80;
        if (!wz) { p++; continue; }
        char t[16]; int k = 0;
        while (*p) {
            char d = *p;
            if (!((d >= 'A' && d <= 'Z') || (d >= 'a' && d <= 'z') || (d >= '0' && d <= '9') || d == '_' || d == '$' || (unsigned char)d >= 0x80)) break;
            if (k < 15) t[k++] = (d >= 'a' && d <= 'z') ? (char)(d - 32) : d;
            p++;
        }
        t[k] = 0;
        if (!strcmp(t, "BEGIN")) break;   /* der Rumpf beginnt */
        snprintf(w[nw++], sizeof w[0], "%s", t);
    }
    for (int i = 0; i + 1 < nw; i++) {
        if (!strcmp(w[i], "DELETE") && !strcmp(w[i + 1], "ON")) return 0;
        if (!strcmp(w[i], "INSERT") && !strcmp(w[i + 1], "ON")) return 1;
        if (!strcmp(w[i], "UPDATE") && (!strcmp(w[i + 1], "ON") || !strcmp(w[i + 1], "OF"))) return 1;
    }
    return 0;   /* nicht sicher erkannt: bremsen */
}
/* NEU 2.1 (Prüfung 797 P3-1): die Zeilen der Bibliothek werden nicht gelöscht, sondern geändert - feuert dabei ein Auslöser? SQLite sagt es selbst: im
 * Ablaufplan der Änderung steht er als Unterprogramm, einer für andere Spalten nicht (kstuff legt auf fast jeder Konsole "after update of appDrmType" an,
 * diese Spalte ändern wir nie). 1 = ja oder unklar (name: welcher), 0 = nein oder hier nichts zu ändern. */
static int kz_feuert(sqlite3 *h, const kz_stelle *st, const char *titel, const char *lc, char *name, size_t nl)
{
    snprintf(name, nl, "?");
    char *q = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE %s", st->schema, st->tabelle, st->wo);
    long long n = q ? kz_zahl(h, q, st->art == 1 ? lc : titel, st->art == 2 ? lc : NULL) : -1;
    sqlite3_free(q);
    if (n == 0) return 0;
    q = sqlite3_mprintf("EXPLAIN UPDATE \"%w\".\"%w\" SET %s WHERE %s", st->schema, st->tabelle, st->setze, st->wo);
    sqlite3_stmt *s = NULL; int ja = 1, rc;
    if (q && sqlite3_prepare_v2(h, q, -1, &s, NULL) == SQLITE_OK) {
        ja = 0;
        while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
            const char *op = (const char *)sqlite3_column_text(s, 1); if (op && !strcmp(op, "Program")) ja = 1;
            const char *p4 = (const char *)sqlite3_column_text(s, 5); if (p4 && !strncmp(p4, "-- TRIGGER ", 11)) snprintf(name, nl, "%s", p4 + 11);
        }
        if (rc != SQLITE_DONE) ja = 1;
    }
    sqlite3_finalize(s); sqlite3_free(q);
    return ja;
}
/* NEU 2.1 (Prüfung 797 P3-2): Rest ohne Zeile in Sonys Titel-Liste - seine Spielgruppe steht noch in der Kachel. Nur wenn alle Konten dieselbe nennen und kein
 * installierter Titel sie benutzt - weder laut Titel-Liste noch laut Kachel (Prüfung 798 P3-1); sonst NULL (dann bleibt die Gruppe, wie sie ist). Ergebnis mit
 * sqlite3_free freigeben. */
static char *kz_gruppe_der_kachel(sqlite3 *h, const char *titel)
{
    char *lc = NULL; int gut = 1; sqlite3_stmt *t = NULL;
    if (sqlite3_prepare_v2(h, "SELECT name FROM main.sqlite_master WHERE type = 'table' AND name GLOB 'tbl_iconinfo_*' ORDER BY name", -1, &t, NULL) != SQLITE_OK) return NULL;
    while (gut && sqlite3_step(t) == SQLITE_ROW) {
        const char *tab = (const char *)sqlite3_column_text(t, 0);
        if (!kz_name_ok(tab) || kz_spalte_da(h, "main", tab, "titleId") != 1 || kz_spalte_da(h, "main", tab, "localConceptId") != 1) continue;
        char *q = sqlite3_mprintf("SELECT CAST(localConceptId AS TEXT) FROM main.\"%w\" WHERE titleId = ?1", tab); sqlite3_stmt *s = NULL;
        if (q && sqlite3_prepare_v2(h, q, -1, &s, NULL) == SQLITE_OK) {
            sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
            while (gut && sqlite3_step(s) == SQLITE_ROW) {
                const char *g = (const char *)sqlite3_column_text(s, 0); if (!g || !g[0]) continue;
                if (!lc) { lc = sqlite3_mprintf("%s", g); if (!lc) gut = 0; } else if (strcmp(lc, g)) gut = 0;
            }
        } else gut = 0;
        sqlite3_finalize(s); sqlite3_free(q);
    }
    sqlite3_finalize(t);
    if (gut && lc && kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE localConceptId = ?1 AND titleId <> ?2", lc, titel) != 0) gut = 0;
    t = NULL;
    if (gut && lc && sqlite3_prepare_v2(h, "SELECT name FROM main.sqlite_master WHERE type = 'table' AND name GLOB 'tbl_iconinfo_*' ORDER BY name", -1, &t, NULL) == SQLITE_OK) {
        while (gut && sqlite3_step(t) == SQLITE_ROW) {
            const char *tab = (const char *)sqlite3_column_text(t, 0);
            if (!kz_name_ok(tab) || kz_spalte_da(h, "main", tab, "titleId") != 1 || kz_spalte_da(h, "main", tab, "localConceptId") != 1) { gut = 0; break; }
            int st = kz_spalte_da(h, "main", tab, "installStatus") == 1 && kz_spalte_da(h, "main", tab, "dispLocation") == 1;   /* ohne die Spalten: jede andere Kachel zählt */
            char *q = sqlite3_mprintf("SELECT count(*) FROM main.\"%w\" WHERE localConceptId = ?1 AND titleId <> ?2%s", tab, st ? " AND (coalesce(installStatus, 0) <> 0 OR (coalesce(dispLocation, 0) & 128) <> 0)" : "");
            if (!q || kz_zahl(h, q, lc, titel) != 0) gut = 0;
            sqlite3_free(q);
        }
        sqlite3_finalize(t);
    } else if (lc) gut = 0;
    if (!gut) { sqlite3_free(lc); lc = NULL; }
    return lc;
}
static int kz_austragen(const char *ordner, const char *titel, int nur_pruefen, int rest, int *zeilen, char *grund, size_t gl, char *verweis, size_t vl);
/* NEU 1.7 (PS5-Härtetest 08.12.2026, Testkachel K8 "halb eingetragen": Sony lehnte ab, eine Paket-Kennung verhinderte das Austragen - die
 * Kachel blieb für immer stehen): nur_pruefen | 2 = die Kachel hat nachweislich an keinem Ort mehr Dateien (plattform_ps5.c rest_kein_spiel).
 * Dann zählt die Paket-Kennung nicht - startbar ist so eine Kachel ohnehin nicht mehr, die Lizenz hängt am Konto, nicht an dieser Zeile -,
 * dafür muss Sony bestätigen, dass sie nicht auf einem erweiterten Speicher liegt (wie beim Rest-Austragen). Alles andere bleibt gleich streng. */
int kachel_db_austragen(const char *ordner, const char *titel, int nur_pruefen, int *zeilen, char *grund, size_t gl, char *verweis, size_t vl)
{
    return kz_austragen(ordner, titel, nur_pruefen & 1, (nur_pruefen & 2) ? 2 : 0, zeilen, grund, gl, verweis, vl);
}
int kachel_db_rest_austragen(const char *ordner, const char *titel, int nur_pruefen, int *zeilen, char *grund, size_t gl)
{
    return kz_austragen(ordner, titel, nur_pruefen, 1, zeilen, grund, gl, NULL, 0);
}
/* NEU 2.1 (F-082): so viele Zeilen der bekannten Stellen dieser Tabelle nennen die Kennung (bleibt: nur Stellen, die danach noch da sind); -1 = Fehler */
static long long kz_bekannt(sqlite3 *h, const kz_stelle *st, int ns, const char *schema, const char *tab, const char *titel, const char *lc, int bleibt)
{
    long long n = 0;
    for (int i = 0; i < ns; i++) {
        if (st[i].angaben || strcmp(st[i].schema, schema) || strcmp(st[i].tabelle, tab) || (bleibt && !st[i].modus)) continue;
        long long x = kz_vorkommen_in(h, &st[i], titel, lc); if (x < 0) return -1; n += x;
    }
    return n;
}
/* NEU 2.1 (F-104): Tabellen, in denen Sony Kacheln, Spielgruppen und Pakete führt. Nennt dort eine Zeile, die Cleanup nicht kennt, den Titel, gehört sie einem
 * ANDEREN Titel (dessen Kachel, Bild oder Ordner) - dann wird weiter nichts geändert. Alle übrigen Tabellen (Wiedergabelisten, Einstellungen, Kaufdaten ...)
 * sind Vermerke: seit 1.5 blockierte das 14 Rückmeldungen (#1098 bis #3870), jedes Mal war es eine andere Stelle und jedes Mal harmlos; Sony lässt sie beim
 * Deinstallieren selbst stehen. Sie bleiben, wie sie sind, und stehen im Protokoll - eine tote Kachel hängt daran nicht mehr fest. */
static int kz_kacheltabelle(const char *schema, const char *t)
{
    return strcmp(schema, "main") || !strcmp(t, "tbl_contentinfo") || !strcmp(t, "tbl_conceptmetadata") || !strncmp(t, "tbl_iconinfo_", 13)
           || !strncmp(t, "tbl_concepticoninfo_", 20) || !strncmp(t, "tbl_group_", 10);
}
static int kz_austragen(const char *ordner, const char *titel, int nur_pruefen, int rest, int *zeilen, char *grund, size_t gl, char *verweis, size_t vl)
{
    *zeilen = 0; sd_anders = 0; sd_lese = 0; sd_unb_app = sd_unb_ai = -1;
    if (gl) grund[0] = 0;
    if (verweis && vl) verweis[0] = 0;
    if (!ordner || !titel || strlen(titel) != 9) { snprintf(grund, gl, "%s", SD("Aufruf unvollständig - nichts geändert", "incomplete call - nothing changed")); return -2; }
    for (int i = 0; i < 9; i++) if (i < 4 ? !(titel[i] >= 'A' && titel[i] <= 'Z') : !(titel[i] >= '0' && titel[i] <= '9')) { snprintf(grund, gl, "%s", SD("keine Titel-Kennung - nichts geändert", "not a title ID - nothing changed")); return -2; }
    if (!strncmp(titel, "NPXS", 4)) { snprintf(grund, gl, "%s", SD("Systemkennung - nichts geändert", "system ID - nothing changed")); return -1; }
    char pa[600], pi[600];
    snprintf(pa, sizeof pa, "%s/app.db", ordner); snprintf(pi, sizeof pi, "%s/appinfo.db", ordner);
    struct stat st;
    if (stat(pa, &st) != 0 || !S_ISREG(st.st_mode) || stat(pi, &st) != 0 || !S_ISREG(st.st_mode)) { snprintf(grund, gl, "%s", SD("app.db oder appinfo.db nicht gefunden - nichts geändert", "app.db or appinfo.db not found - nothing changed")); return -2; }
    sqlite3 *h = NULL;
    if (sqlite3_open_v2(pa, &h, nur_pruefen ? SQLITE_OPEN_READONLY : SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("app.db nicht zu öffnen (%s)", "app.db cannot be opened (%s)"), h ? sqlite3_errmsg(h) : SD("kein Speicher", "out of memory")); sqlite3_close(h); return -2; }
    sqlite3_busy_timeout(h, 3000);
    {   sqlite3_stmt *s = NULL;
        int ok = sqlite3_prepare_v2(h, "ATTACH DATABASE ?1 AS ai", -1, &s, NULL) == SQLITE_OK;
        if (ok) { sqlite3_bind_text(s, 1, pi, -1, SQLITE_TRANSIENT); ok = sqlite3_step(s) == SQLITE_DONE; }
        sqlite3_finalize(s);
        if (!ok) { snprintf(grund, gl, SD("appinfo.db nicht dazu zu öffnen (%s)", "appinfo.db cannot be attached (%s)"), sqlite3_errmsg(h)); sqlite3_close(h); return -2; }
    }
    if (sqlite3_exec(h, nur_pruefen ? "BEGIN" : "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Sonys Datenbank ist gerade belegt (%s) - nichts geändert", "Sony's database is busy right now (%s) - nothing changed"), sqlite3_errmsg(h)); sqlite3_close(h); return -1; }
    int erg = -1;
    kz_stelle stellen[200]; int ns = 0;   /* 2.1: bis 11 Stellen je Konto, 16 Konten */
    char *waise[16] = { 0 }, *waise_tab[16] = { 0 }; int nw = 0; long long waisen = 0;   /* Prüfung 689 P3-2: bis 16 Benutzer (so viele kennt die PS5) */   /* NEU 1.9 (#2181): verwaiste Spielgruppen-Zeilen je Tabelle */
    char *lc = NULL;
    long long fk_vor = -1;
    if (!sd_heil(h, "app.db", grund, gl)) goto zurueck;
    if (!kz_heil_ai(h, grund, gl)) goto zurueck;
    /* 3. Bedingungen */
    if (kz_spalte_da(h, "main", "tbl_contentinfo", "titleId") != 1 || kz_spalte_da(h, "main", "tbl_contentinfo", "uninstallable") != 1
        || kz_spalte_da(h, "main", "tbl_contentinfo", "localConceptId") != 1 || kz_spalte_da(h, "ai", "tbl_appinfo", "titleId") != 1) {
        sd_anders = 1; snprintf(grund, gl, "%s", SD("Aufbau der Datenbank unbekannt - nichts geändert", "database layout unknown - nothing changed")); goto zurueck; }
    if (rest == 1) {
        long long nc = kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1", titel, NULL);
        if (nc < 0 || nc > 1) { sd_anders = nc > 1; snprintf(grund, gl, SD("%s steht mehrfach in Sonys Titel-Liste (oder sie ist nicht lesbar) - nichts geändert", "%s is listed more than once in Sony's title list (or it is not readable) - nothing changed"), titel); goto zurueck; }
        /* NEU 1.3 (Claude 21.11.2026): liegt das Spiel laut Sony auf einem erweiterten Speicher (USB/M.2), kann dieser gerade nur nicht
         * eingesteckt sein - dann sind die Ordner dort "weg", das Spiel aber nicht. Austragen nur, wenn Sony keinen Ort außerhalb von /user/ nennt. */
        if (kz_zahl(h, "SELECT count(*) FROM ai.tbl_appinfo WHERE titleId = ?1 AND ("
                       "(key IN ('_org_path', '_metadata_path') AND val IS NOT NULL AND CAST(val AS TEXT) NOT GLOB '/user/*')"
                       " OR (key IN ('_hdd_location', '_external_hdd_app_status') AND val IS NOT NULL AND CAST(val AS TEXT) NOT IN ('0', '')))", titel, NULL) != 0) {
            snprintf(grund, gl, SD("%s liegt laut Sony auf einem erweiterten Speicher (vielleicht gerade nicht eingesteckt) - nichts geändert", "%s is on extended storage according to Sony (maybe not plugged in right now) - nothing changed"), titel); goto zurueck; }
    } else {
        if (kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1", titel, NULL) != 1) {
            snprintf(grund, gl, SD("%s steht nicht genau einmal in Sonys Titel-Liste - nichts geändert", "%s is not listed exactly once in Sony's title list - nothing changed"), titel); goto zurueck; }
        if (kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1 AND uninstallable = 1", titel, NULL) != 1) {
            snprintf(grund, gl, SD("%s ist laut Sony nicht deinstallierbar - nichts geändert", "%s cannot be uninstalled according to Sony - nothing changed"), titel); goto zurueck; }
        /* NEU 1.7 (K8): ohne Dateien (rest 2) zählt die Paket-Kennung nicht - dafür nicht auf erweitertem Speicher (wie oben beim Rest) */
        if (rest == 2 && kz_zahl(h, "SELECT count(*) FROM ai.tbl_appinfo WHERE titleId = ?1 AND ("
                       "(key IN ('_org_path', '_metadata_path') AND val IS NOT NULL AND CAST(val AS TEXT) NOT GLOB '/user/*')"
                       " OR (key IN ('_hdd_location', '_external_hdd_app_status') AND val IS NOT NULL AND CAST(val AS TEXT) NOT IN ('0', '')))", titel, NULL) != 0) {
            snprintf(grund, gl, SD("%s liegt laut Sony auf einem erweiterten Speicher (vielleicht gerade nicht eingesteckt) - nichts geändert", "%s is on extended storage according to Sony (maybe not plugged in right now) - nothing changed"), titel); goto zurueck; }
        if (rest != 2 && (kz_spalte_da(h, "main", "tbl_contentinfo", "contentId") != 1
            || kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1 AND (contentId IS NULL OR CAST(contentId AS TEXT) = '')", titel, NULL) != 1)) {
            snprintf(grund, gl, SD("%s hat in Sonys Titel-Liste eine Paket-Kennung (contentId, auch bei Fake-Paketen) - so einen Eintrag nimmt nur Sonys Deinstallation heraus, nichts geändert", "%s has a package ID in Sony's title list (contentId, fake packages too) - only Sony's uninstall removes such an entry, nothing changed"), titel); goto zurueck; }
    }
    if (verweis && vl && kz_spalte_da(h, "main", "tbl_contentinfo", "pprDeeplinkUri") == 1) {
        sqlite3_stmt *s = NULL;
        if (sqlite3_prepare_v2(h, "SELECT CAST(pprDeeplinkUri AS TEXT) FROM main.tbl_contentinfo WHERE titleId = ?1", -1, &s, NULL) == SQLITE_OK) {
            sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
            if (sqlite3_step(s) == SQLITE_ROW && sqlite3_column_text(s, 0)) snprintf(verweis, vl, "%s", (const char *)sqlite3_column_text(s, 0));
        }
        sqlite3_finalize(s);
    }
    {   sqlite3_stmt *s = NULL;
        if (sqlite3_prepare_v2(h, "SELECT CAST(localConceptId AS TEXT) FROM main.tbl_contentinfo WHERE titleId = ?1", -1, &s, NULL) == SQLITE_OK) {
            sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
            if (sqlite3_step(s) == SQLITE_ROW && sqlite3_column_text(s, 0)) lc = sqlite3_mprintf("%s", (const char *)sqlite3_column_text(s, 0));
        }
        sqlite3_finalize(s);
    }
    if (rest == 1 && (!lc || !lc[0])) { sqlite3_free(lc); lc = kz_gruppe_der_kachel(h, titel); }   /* rest: ohne Spielgruppe nur die Zeilen mit der Kennung selbst (eine leere Gruppe passt auf andere); NEU 2.1: aus der Kachel, wenn die Titel-Liste sie nicht nennt */
    if ((rest != 1 && (!lc || !lc[0])) || (lc && kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE localConceptId = ?1 AND titleId <> ?2", lc, titel) != 0)) {
        snprintf(grund, gl, SD("die Spielgruppe von %s gehört auch anderen Titeln (oder fehlt) - nichts geändert", "the game group of %s also belongs to other titles (or is missing) - nothing changed"), titel); goto zurueck; }
    fk_vor = kz_zahl(h, "SELECT (SELECT count(*) FROM pragma_foreign_key_check(NULL,'main')) + (SELECT count(*) FROM pragma_foreign_key_check(NULL,'ai'))", NULL, NULL);
    if (fk_vor < 0) {   /* Codex-Prüfung 206 (2): ohne Verweis-Prüfung vorher gibt es nachher keinen Vergleich */
        snprintf(grund, gl, "%s", SD("Verweise zwischen Tabellen ließen sich nicht prüfen - nichts geändert", "references between tables could not be checked - nothing changed")); goto zurueck; }
    /* bekannte Stellen: wo eine Kachel steht (Sony bzw. so wie TabShifter sie anlegt und PR #21 sie entfernt) */
    stellen[ns++] = (kz_stelle){ "main", "tbl_contentinfo", "titleId = ?1", 0, 0, 0 };
    if (kz_spalte_da(h, "main", "tbl_conceptmetadata", "localConceptId") == 1) stellen[ns++] = (kz_stelle){ "main", "tbl_conceptmetadata", "localConceptId = ?1", 1, 0, 0 };
    stellen[ns++] = (kz_stelle){ "ai", "tbl_appinfo", "titleId = ?1", 0, 0, 0 };
    if (kz_spalte_da(h, "ai", "tbl_conceptinfo", "local_concept_id") == 1) stellen[ns++] = (kz_stelle){ "ai", "tbl_conceptinfo", "local_concept_id = ?1", 1, 0, 0 };
    {   sqlite3_stmt *s = NULL;
        if (sqlite3_prepare_v2(h, "SELECT name FROM main.sqlite_master WHERE type = 'table' AND (name GLOB 'tbl_iconinfo_*' OR name GLOB 'tbl_concepticoninfo_*'"
                                  " OR name GLOB 'tbl_group_*' OR name GLOB 'tbl_info_*') ORDER BY name", -1, &s, NULL) != SQLITE_OK) {
            snprintf(grund, gl, SD("Tabellen nicht lesbar (%s) - nichts geändert", "tables not readable (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
        int ok = 1;
        while (ok && sqlite3_step(s) == SQLITE_ROW && ns < 190) {
            const char *t = (const char *)sqlite3_column_text(s, 0);
            if (!kz_name_ok(t)) { ok = 0; break; }
            const char *wo = NULL; int art = 0, frei = 1;
            if (!strncmp(t, "tbl_iconinfo_", 13)) {
                char *m = kz_spalte_da(h, "main", t, "titleId") == 1 ? kz_bib_merkmal(h, t, 0) : NULL, *setze = m && strcmp(m, "0") ? kz_bib_setze(h, t, 0) : NULL;   /* NEU 2.1: was das Konto kennt, bleibt in der Bibliothek */
                if (!m || (strcmp(m, "0") && !setze)) ok = 0;
                else { if (setze) stellen[ns++] = (kz_stelle){ "main", sqlite3_mprintf("%s", t), sqlite3_mprintf("titleId = ?1 AND %s", m), 0, 0, 7, 0, 1, setze };
                       wo = sqlite3_mprintf("titleId = ?1 AND NOT %s", m); frei = 3; if (!wo) ok = 0; }
                sqlite3_free(m);
            }
            else if (!strncmp(t, "tbl_concepticoninfo_", 20)) { if (kz_spalte_da(h, "main", t, "primaryTitleId") != 1 || kz_spalte_da(h, "main", t, "localConceptId") != 1) ok = 0;
                                                                else { char *m = kz_bib_merkmal(h, t, 1), *setze = m && strcmp(m, "0") ? kz_bib_setze(h, t, 1) : NULL;   /* NEU 2.1 */
                                                                       if (!m || (strcmp(m, "0") && !setze)) { sqlite3_free(m); ok = 0; break; }
                                                                       if (setze) {   /* die eigene Gruppe auf den Zustand der Bibliothek; Gruppen anderer Titel aus der Bibliothek, die die Kennung nur nennen, bleiben */
                                                                           stellen[ns++] = (kz_stelle){ "main", sqlite3_mprintf("%s", t), sqlite3_mprintf("localConceptId = ?2 AND %s", m), 2, 0, 7, 0, 1, setze };
                                                                           stellen[ns++] = (kz_stelle){ "main", sqlite3_mprintf("%s", t), sqlite3_mprintf("(?2 IS NULL OR localConceptId <> ?2) AND %s", m), 2, 0, 3, 0, 2, NULL }; }
                                                                       char *ws0 = nw < 16 ? kz_konzept_waise(h, t) : NULL;   /* NEU 1.9 (#2181) */
                                                                       char *ws = ws0 ? sqlite3_mprintf("((%s) AND NOT %s)", ws0, m) : NULL; if (ws0 && !ws) ok = 0; sqlite3_free(ws0);
                                                                       char *eig = sqlite3_mprintf("(primaryTitleId = ?1 OR localConceptId = ?2) AND NOT %s", m); sqlite3_free(m);
                                                                       if (!eig) { sqlite3_free(ws); ok = 0; break; }
                                                                       char *kw = ws ? sqlite3_mprintf("(%s) OR %s", eig, ws) : NULL;
                                                                       char *tn = kw ? sqlite3_mprintf("%s", t) : NULL;
                                                                       if (kw && tn) { wo = kw; waise[nw] = ws; waise_tab[nw] = tn; nw++; sqlite3_free(eig); }
                                                                       else { sqlite3_free(ws); sqlite3_free(kw); sqlite3_free(tn); if (ws) ok = 0;   /* kein Speicher: nichts ändern */
                                                                              wo = eig; }
                                                                       frei = 3;
                                                                       art = 2; } }
            else if (!strncmp(t, "tbl_group_", 10)) { if (kz_spalte_da(h, "main", t, "itemId") == 1) wo = "itemId = ?1"; }
            else if (!strncmp(t, "tbl_info_", 9)) { if (kz_spalte_da(h, "main", t, "key") == 1) wo = "key = 'nsx_content_flag_' || ?1"; }
            if (ok && wo) stellen[ns++] = (kz_stelle){ "main", sqlite3_mprintf("%s", t), wo, art, 0, frei };   /* frei: 1 tabelle, 2 wo (NEU 1.9) */
            else if (frei & 2) sqlite3_free((void *)wo);
        }
        sqlite3_finalize(s);
        if (sd_lese) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (F-099): eine Stelle ohne Namen oder Bedingung ließ PS5 Cleanup gleich danach abstürzen */
        if (!ok) { sd_anders = 1; snprintf(grund, gl, "%s", SD("Aufbau einer Benutzertabelle unbekannt - nichts geändert", "layout of a user table unknown - nothing changed")); goto zurueck; }
    }
    if (nw > 0) {   /* NEU 1.9 (#2181, Prüfung 686 P3-2): die Angaben einer verwaisten Spielgruppe gehen mit - gelöscht werden sie vor ihrer
                     * Spielgruppen-Zeile (Reihenfolge in stellen), die Unterabfrage sieht die Zeile beim Zählen und beim Löschen gleich */
        char *sub = NULL;
        for (int w = 0; w < nw; w++) {
            char *x = sqlite3_mprintf("%s%sSELECT localConceptId FROM main.\"%w\" WHERE localConceptId IS NOT NULL AND %s", sub ? sub : "", sub ? " UNION " : "", waise_tab[w], waise[w]);
            sqlite3_free(sub); sub = x;
            if (!sub) break;
        }
        int ok2 = sub != NULL;
        /* eigene Stellen, VOR alle anderen gestellt (gelöscht wird in dieser Reihenfolge - die Spielgruppen-Zeile steht beim Löschen ihrer
         * Angaben noch da); ohne die Angaben der eigenen Spielgruppe (?2), die zählt schon die bisherige Stelle */
        kz_stelle neu[2]; int nn = 0;
        for (int i = 0; ok2 && i < ns && nn < 2; i++) {
            const char *sp = !strcmp(stellen[i].schema, "main") && !strcmp(stellen[i].tabelle, "tbl_conceptmetadata") ? "localConceptId"
                           : !strcmp(stellen[i].schema, "ai") && !strcmp(stellen[i].tabelle, "tbl_conceptinfo") ? "local_concept_id" : NULL;
            if (!sp) continue;
            char *x = sqlite3_mprintf("\"%w\" IN (%s) AND (?2 IS NULL OR \"%w\" <> ?2)", sp, sub, sp);
            if (!x) { ok2 = 0; break; }
            neu[nn++] = (kz_stelle){ stellen[i].schema, stellen[i].tabelle, x, 2, 0, 2, 1 };
        }
        if (ok2 && nn && ns + nn <= 200) { memmove(stellen + nn, stellen, sizeof stellen[0] * (size_t)ns); memcpy(stellen, neu, sizeof neu[0] * (size_t)nn); ns += nn; }
        else { for (int j = 0; j < nn; j++) sqlite3_free((void *)neu[j].wo); if (nn) ok2 = 0; }
        sqlite3_free(sub);
        if (!ok2) { snprintf(grund, gl, "%s", SD("kein Speicher - nichts geändert", "out of memory - nothing changed")); goto zurueck; }
    }
    if (rest != 0) {   /* Prüfung 652 B4: auch rest 2 (K8, Titel mit Sony-Paket). NEU 1.3: das Gruppen-Bild, das die Kennung nennt, darf nicht zu einer Gruppe gehören, die ein anderer Titel noch benutzt */
        for (int i = 0; i < ns; i++) {
            if (strncmp(stellen[i].tabelle, "tbl_concepticoninfo_", 20)) continue;
            char *q = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE primaryTitleId = ?1 AND localConceptId IN (SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId <> ?1)",
                                      stellen[i].schema, stellen[i].tabelle);
            long long n = q ? kz_zahl(h, q, titel, NULL) : -1;
            sqlite3_free(q);
            if (n != 0) { snprintf(grund, gl, SD("die Spielgruppe von %s gehört auch anderen Titeln (oder ist nicht prüfbar) - nichts geändert", "the game group of %s also belongs to other titles (or cannot be checked) - nothing changed"), titel); goto zurueck; }
        }
    }
    /* NEU 1.7 (#1290/#1098): nur bremsen, wenn ein Lösch-Auslöser an genau den Tabellen hängt, aus denen wir austragen - nicht
     * bei irgendeinem Auslöser irgendwo (z. B. die DRM-Auslöser auf tbl_iconinfo feuern bei INSERT/UPDATE, nie beim Löschen) */
    for (int sc = 0; sc < 2; sc++) {
        const char *schema = sc ? "ai" : "main";
        char *q = sqlite3_mprintf("SELECT name, tbl_name, sql FROM \"%w\".sqlite_master WHERE type = 'trigger'", schema);
        sqlite3_stmt *s = NULL;
        if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q);
            snprintf(grund, gl, "%s", SD("Auslöser nicht lesbar - nichts geändert", "triggers not readable - nothing changed")); goto zurueck; }
        sqlite3_free(q);
        int gefunden = 0;
        while (!gefunden && sqlite3_step(s) == SQLITE_ROW) {
            const char *tn = (const char *)sqlite3_column_text(s, 0), *tb = (const char *)sqlite3_column_text(s, 1), *sq = (const char *)sqlite3_column_text(s, 2);
            if (!tn || !tb) continue;
            int unsere = 0;
            /* Prüfung 646 B1: SQLite legt den Tabellennamen so ab, wie er im CREATE TRIGGER steht - Groß/Klein egal vergleichen */
            for (int i = 0; i < ns; i++) if (!strcmp(stellen[i].schema, schema) && !sqlite3_stricmp(stellen[i].tabelle, tb)) unsere = 1;
            if (!unsere || kz_ausloeser_harmlos(sq)) continue;
#ifdef KZ_TESTSCHALTER
            if (getenv("KZ_VORPRUEFUNG_AUS")) continue;   /* nur im PC-Test gebaut: Vorprüfung aus, damit das Netz selbst prüfbar ist (Prüfung 647 B2) */
#endif
            sd_anders = 1; snprintf(grund, gl, SD("Sonys Datenbank hat einen Auslöser auf %s (%s), der beim Löschen feuern kann - Auswirkung unklar, nichts geändert",
                                   "Sony's database has a trigger on %s (%s) that may fire on delete - effect unclear, nothing changed"), tb, tn);
            gefunden = 1;
        }
        sqlite3_finalize(s);
        if (gefunden) goto zurueck;
    }
    for (int i = 0; i < ns; i++) {   /* NEU 2.1 (Prüfung 797 P3-1) */
        char aus[160];
        if (stellen[i].modus != 1 || !kz_feuert(h, &stellen[i], titel, lc, aus, sizeof aus)) continue;
#ifdef KZ_TESTSCHALTER
        if (getenv("KZ_VORPRUEFUNG_AUS")) continue;
#endif
        sd_anders = 1; snprintf(grund, gl, SD("Sonys Datenbank hat einen Auslöser auf %s (%s), der beim Zurücksetzen feuern kann - Auswirkung unklar, nichts geändert",
                               "Sony's database has a trigger on %s (%s) that may fire on reset - effect unclear, nothing changed"), stellen[i].tabelle, aus);
        goto zurueck;
    }
    /* zählen */
    long long summe = 0, bib = 0;   /* bib (NEU 2.1): davon Einträge der Bibliothek, die nur zurückgesetzt werden */
    for (int i = 0; i < ns; i++) {
        char *q = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE %s", stellen[i].schema, stellen[i].tabelle, stellen[i].wo);
        stellen[i].n = q ? kz_zahl(h, q, stellen[i].art == 1 ? lc : titel, stellen[i].art == 2 ? lc : NULL) : -1;
        sqlite3_free(q);
        if (stellen[i].n < 0) { snprintf(grund, gl, SD("%s ließ sich nicht zählen (%s) - nichts geändert", "%s could not be counted (%s) - nothing changed"), stellen[i].tabelle, sqlite3_errmsg(h)); goto zurueck; }
        if (stellen[i].modus == 2) { stellen[i].n = 0; continue; }   /* bleibt unangetastet */
        summe += stellen[i].n; if (stellen[i].modus == 1) bib += stellen[i].n;
    }
    for (int w = 0; w < nw; w++) {   /* NEU 1.9 (#2181, Prüfung 686 P3-4): fürs Protokoll */
        char *q = sqlite3_mprintf("SELECT count(*) FROM main.\"%w\" WHERE %s", waise_tab[w], waise[w]);
        long long n = q ? kz_zahl(h, q, titel, NULL) : -1;
        sqlite3_free(q);
        if (n < 0) { snprintf(grund, gl, SD("%s ließ sich nicht zählen (%s) - nichts geändert", "%s could not be counted (%s) - nothing changed"), waise_tab[w], sqlite3_errmsg(h)); goto zurueck; }
        waisen += n;
    }
    /* 4. jede Zeile mit der Kennung muss zu einer bekannten Stelle gehören - oder (NEU 1.8) einem anderen Titel, der sie nur als
     *    Kaufvermerk nennt (kz_fremdverweise); diese Zeilen bleiben unangetastet */
    long long fremd = 0, neben = 0; char neben_wo[260] = ""; size_t nwl = 0;   /* neben (F-104): Vermerke in anderen Tabellen - bleiben, fürs Protokoll */
    for (int sc = 0; sc < 2; sc++) {
        const char *schema = sc ? "ai" : "main";
        char *q = sqlite3_mprintf("SELECT name FROM \"%w\".sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%%'", schema);
        sqlite3_stmt *s = NULL;
        if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); snprintf(grund, gl, "%s", SD("Tabellen nicht lesbar - nichts geändert", "tables not readable - nothing changed")); goto zurueck; }
        sqlite3_free(q);
        int ok = 1;
        while (ok && sqlite3_step(s) == SQLITE_ROW) {
            const char *t = (const char *)sqlite3_column_text(s, 0);
            if (!t) continue;
            long long v = kz_vorkommen(h, schema, t, titel);
            if (v < 0) { snprintf(grund, gl, SD("%s nicht lesbar - nichts geändert", "%s not readable - nothing changed"), t); ok = 0; break; }
            if (v == 0) continue;
            long long bekannt = kz_bekannt(h, stellen, ns, schema, t, titel, lc, 0);   /* NEU 2.1 (F-082): nur die Zeilen, die die Kennung wirklich nennen */
            if (bekannt < 0) { snprintf(grund, gl, SD("%s nicht lesbar - nichts geändert", "%s not readable - nothing changed"), t); ok = 0; break; }
            long long fr = kz_fremdverweise(h, schema, t, titel);   /* NEU 1.8 (#1443): Kaufvermerke anderer Titel - bleiben, blockieren nicht */
            if (fr < 0) { snprintf(grund, gl, SD("%s nicht lesbar - nichts geändert", "%s not readable - nothing changed"), t); ok = 0; break; }
            fremd += fr;
            if (rest && v > bekannt + fr && !kz_kacheltabelle(schema, t)) {   /* NEU 2.1 (F-104) */
                char erkl[200]; kz_stelle_erklaeren(h, schema, t, titel, erkl, sizeof erkl); neben += v - bekannt - fr;
                if (nwl < sizeof neben_wo) nwl += (size_t)snprintf(neben_wo + nwl, sizeof neben_wo - nwl, "%s%s.%s %lld%s%s", nwl ? ", " : "", schema, t, v - bekannt - fr, erkl[0] ? "; " : "", erkl);
                continue; }
            if (bekannt + fr != v) {   /* NEU 1.7 (#1277/#1098): Spalte und anderer Titel dazu - so zeigt schon die erste Meldung die Ursache */
                char erkl[500]; kz_stelle_erklaeren(h, schema, t, titel, erkl, sizeof erkl);
                sd_anders = 1; snprintf(grund, gl, SD("%s steht auch an einer unbekannten Stelle (%s.%s: %lld Zeilen%s%s) - nichts geändert", "%s is also in an unknown place (%s.%s: %lld rows%s%s) - nothing changed"),
                         titel, schema, t, v, erkl[0] ? "; " : "", erkl);
                ok = 0; }
        }
        sqlite3_finalize(s);
        if (!ok) goto zurueck;
    }
    if (sd_lese || sqlite3_get_autocommit(h)) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (F-099): ab hier wird geändert */
    if (summe == 0) { snprintf(grund, gl, SD("%s steht in keiner Tabelle - nichts geändert", "%s is in no table - nothing changed"), titel); goto zurueck; }
    if (nur_pruefen) { erg = 0; *zeilen = (int)summe;   /* NEU 1.3: mit den Stellen - fürs Protokoll (Meldung #87: woher kommen die Reste?) */
        size_t l = (size_t)snprintf(grund, gl, SD("austragbar: %lld Zeilen -", "removable: %lld rows -"), summe);
        for (int i = 0; i < ns && l < gl; i++) if (stellen[i].n) l += (size_t)snprintf(grund + l, gl - l, " %s.%s %lld", stellen[i].schema, stellen[i].tabelle, stellen[i].n);
        if (fremd && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; Vermerke anderer Titel bleiben unangetastet: %lld", "; notes of other titles stay untouched: %lld"), fremd);
        if ((sd_unb_app > 0 || sd_unb_ai > 0) && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; unbenutzte Seiten schon vorher: %ld", "; unused pages already there: %ld"), sd_unb_app > 0 ? sd_unb_app : sd_unb_ai);
        if (neben && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; weitere Vermerke bleiben unangetastet: %lld (%s)", "; further notes stay untouched: %lld (%s)"), neben, neben_wo);
        if (bib && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; davon %lld nur zurückgesetzt - der Titel bleibt in der Bibliothek", "; of which %lld only reset - the title stays in the library"), bib);
        if (waisen && l < gl) snprintf(grund + l, gl - l, SD("; davon Spielgruppe einer nicht installierten anderen Fassung: %lld (samt Angaben)", "; of which game group of a version that is not installed: %lld (with its details)"), waisen);
        goto zurueck; }
    /* NEU 1.7 (Prüfung 646 B1): Netz - wie viele Zeilen ändert das Austragen wirklich? sqlite3_total_changes zählt laut SQLite auch
     * Änderungen durch Auslöser und Fremdschlüssel-Aktionen (sqlite3_changes nicht). Muss genau summe sein, sonst zurücknehmen. */
    sqlite3_int64 tc_vor = sqlite3_total_changes64(h);
    /* 5. löschen */
    for (int i = 0; i < ns; i++) {
        if (stellen[i].n == 0) continue;
        char *q = stellen[i].modus == 1 ? sqlite3_mprintf("UPDATE \"%w\".\"%w\" SET %s WHERE %s", stellen[i].schema, stellen[i].tabelle, stellen[i].setze, stellen[i].wo)
                                        : sqlite3_mprintf("DELETE FROM \"%w\".\"%w\" WHERE %s", stellen[i].schema, stellen[i].tabelle, stellen[i].wo);
        sqlite3_stmt *s = NULL;
        int ok = q && sqlite3_prepare_v2(h, q, -1, &s, NULL) == SQLITE_OK;
        sqlite3_free(q);
        if (ok) { sqlite3_bind_text(s, 1, stellen[i].art == 1 ? lc : titel, -1, SQLITE_TRANSIENT); if (stellen[i].art == 2) sqlite3_bind_text(s, 2, lc, -1, SQLITE_TRANSIENT);
                  ok = sqlite3_step(s) == SQLITE_DONE && sqlite3_changes(h) == stellen[i].n; }
        sqlite3_finalize(s);
        if (!ok) { snprintf(grund, gl, SD("Austragen aus %s unvollständig (%s) - zurückgenommen, nichts geändert", "removing from %s incomplete (%s) - rolled back, nothing changed"), stellen[i].tabelle, sqlite3_errmsg(h)); goto zurueck; }
    }
    {   sqlite3_int64 tc = sqlite3_total_changes64(h) - tc_vor;
        if (tc != (sqlite3_int64)summe) {
            sd_anders = 1; snprintf(grund, gl, SD("beim Austragen änderten sich %lld statt %lld Zeilen (Auslöser oder Verweis in Sonys Datenbank) - zurückgenommen, nichts geändert",
                                   "removing changed %lld instead of %lld rows (trigger or reference in Sony's database) - rolled back, nothing changed"),
                     (long long)tc, (long long)summe);
            goto zurueck; }
    }
    /* danach: nirgends mehr, heil, Fremdschlüssel nicht schlechter */
    for (int sc = 0; sc < 2; sc++) {
        const char *schema = sc ? "ai" : "main";
        char *q = sqlite3_mprintf("SELECT name FROM \"%w\".sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%%'", schema);
        sqlite3_stmt *s = NULL; int ok = 1;
        if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) ok = 0;
        sqlite3_free(q);
        while (ok && sqlite3_step(s) == SQLITE_ROW) { const char *t = (const char *)sqlite3_column_text(s, 0); if (t) { long long fr = kz_fremdverweise(h, schema, t, titel), bl = kz_bekannt(h, stellen, ns, schema, t, titel, lc, 1);
            if (fr < 0 || bl < 0 || (rest && !kz_kacheltabelle(schema, t) ? kz_vorkommen(h, schema, t, titel) < fr + bl : kz_vorkommen(h, schema, t, titel) != fr + bl)) ok = 0; } }   /* NEU 1.8: nur noch die unangetasteten Kaufvermerke anderer Titel; NEU 2.1: und die Einträge der Bibliothek */
        sqlite3_finalize(s);
        if (!ok) { sd_anders = 1; snprintf(grund, gl, SD("nach dem Austragen steht %s noch in Sonys Datenbank - zurückgenommen, nichts geändert", "after removing, %s is still in Sony's database - rolled back, nothing changed"), titel); goto zurueck; }
    }
    if (!sd_heil(h, "app.db", grund, gl)) goto zurueck;
    if (!kz_heil_ai(h, grund, gl)) goto zurueck;
    {   /* Codex-Prüfung 204 (2): ließen sich die Verweise vorher prüfen und nachher nicht mehr, wird ebenfalls zurückgenommen */
        long long fk_nach = kz_zahl(h, "SELECT (SELECT count(*) FROM pragma_foreign_key_check(NULL,'main')) + (SELECT count(*) FROM pragma_foreign_key_check(NULL,'ai'))", NULL, NULL);
        if (fk_nach > fk_vor || (fk_vor >= 0 && fk_nach < 0)) {
            sd_anders = 1; snprintf(grund, gl, "%s", SD("Verweise zwischen Tabellen wären danach kaputt - zurückgenommen, nichts geändert", "references between tables would be broken afterwards - rolled back, nothing changed")); goto zurueck; }
    }
    if (sd_lese) { sd_unlesbar(grund, gl); goto zurueck; }   /* NEU 2.1 (F-099): das Nachprüfen war nicht vollständig */
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Sonys Datenbank ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "Sony's database could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    erg = 0; *zeilen = (int)summe;
    {   size_t l = (size_t)snprintf(grund, gl, "%s", SD("ausgetragen:", "removed:"));
        for (int i = 0; i < ns && l < gl; i++) if (stellen[i].n) l += (size_t)snprintf(grund + l, gl - l, " %s.%s %lld", stellen[i].schema, stellen[i].tabelle, stellen[i].n);
        if (fremd && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; Vermerke anderer Titel bleiben unangetastet: %lld", "; notes of other titles stay untouched: %lld"), fremd);
        if ((sd_unb_app > 0 || sd_unb_ai > 0) && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; unbenutzte Seiten schon vorher: %ld", "; unused pages already there: %ld"), sd_unb_app > 0 ? sd_unb_app : sd_unb_ai);
        if (neben && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; weitere Vermerke bleiben unangetastet: %lld (%s)", "; further notes stay untouched: %lld (%s)"), neben, neben_wo);
        if (bib && l < gl) l += (size_t)snprintf(grund + l, gl - l, SD("; davon %lld nur zurückgesetzt - der Titel bleibt in der Bibliothek", "; of which %lld only reset - the title stays in the library"), bib);
        if (waisen && l < gl) snprintf(grund + l, gl - l, SD("; davon Spielgruppe einer nicht installierten anderen Fassung: %lld (samt Angaben)", "; of which game group of a version that is not installed: %lld (with its details)"), waisen); }
    goto ende;
zurueck:
    if (erg != 0 && sd_lese) sd_unlesbar(grund, gl);   /* NEU 2.1 (Prüfung 803) */
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
ende:
    for (int i = 0; i < ns; i++) { if (stellen[i].frei & 1) sqlite3_free((void *)stellen[i].tabelle); if (stellen[i].frei & 2) sqlite3_free((void *)stellen[i].wo); if (stellen[i].frei & 4) sqlite3_free((void *)stellen[i].setze); }
    for (int w = 0; w < nw; w++) { sqlite3_free(waise[w]); sqlite3_free(waise_tab[w]); }
    sqlite3_free(lc);
    sqlite3_close(h);
    return erg;
}

/* ---- NEU 1.9 (16.12.2026, Sichern und Wiederherstellen, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md): Zeilen aus Sonys Listen
 * sichern und wieder eintragen. Erprobt auf der Testkonsole .102 am 15.12.2026 (Claude Arbeit/_lauf/sichern: ss_zurueck.py,
 * med_zurueck.py): Spielstände = Zeilen der Tabelle savedata (Spalte title_id) in /system_data/savedata[_prospero]/<Konto>/db/user/
 * savedata.db; Aufnahmen = ihre Zeile in tbl_PhotoVideo (Spalte content_path) + ihre Zeilen in tbl_ExtraData (mrid) in
 * /system_data/priv/mms/av_content.db, danach tbl_UpdateSquence.sequence + 1 (sonst sah die Mediengalerie die Aufnahme erst später).
 * Beide Wege danach im Spiel bzw. in der Mediengalerie bestätigt, auch nach einem Neustart.
 * art: "spielstand", "aufnahme" oder "aufnahme@<Kennung des Kontos, 8 Hex>" (NEU 2.0, sdb_konto_platz). Eingetragen wird NUR mit INSERT in genau diese Tabellen (sqlite3_set_authorizer) - die gesicherten
 * Zeilen kommen von einem Laufwerk und könnten verändert sein. Wie beim Austragen: BEGIN IMMEDIATE, quick_check vorher und nachher,
 * Zeilen zählen, bei jeder Abweichung ROLLBACK. */

typedef struct { const char *tab[3]; int n; } sdb_erlaubt;
static int sdb_art(const char *art, sdb_erlaubt *e)
{
    memset(e, 0, sizeof *e);
    if (art && !strcmp(art, "spielstand")) { e->tab[0] = "savedata"; e->n = 1; return 1; }
    if (art && !strncmp(art, "aufnahme", 8) && (!art[8] || (art[8] == '@' && strlen(art + 9) == 8 && strspn(art + 9, "0123456789abcdef") == 8))) { e->tab[0] = "tbl_PhotoVideo"; e->tab[1] = "tbl_ExtraData"; e->n = 2; return 2; }
    return 0;
}
static int sdb_tabelle_ok(const sdb_erlaubt *e, const char *t) { for (int i = 0; i < e->n; i++) if (t && !strcmp(t, e->tab[i])) return 1; return 0; }

/* direkt nur INSERT in die erlaubten Tabellen; aus Sonys eigenen Auslösern (Aufnahmen-Liste, gelesen 16.12.2026 an einer Kopie der .102)
 * nur, was sie beim Einfügen einer Aufnahme tun: trggr_insert_photovideo zählt tbl_UpdateSquence.sequence hoch (dadurch sieht die
 * Mediengalerie die Aufnahme), trggr_insert_photovideo_application trägt die Kennung in tbl_ApplicationId ein. Lesen überall. */
static int sdb_waechter(void *c, int code, const char *a1, const char *a2, const char *db, const char *ausloeser)
{
    const sdb_erlaubt *e = c; (void)db;
    if (code == SQLITE_SELECT || code == SQLITE_READ || code == SQLITE_FUNCTION) return SQLITE_OK;
    if (ausloeser) {
        if (code == SQLITE_UPDATE && !strcmp(ausloeser, "trggr_insert_photovideo") && a1 && !strcmp(a1, "tbl_UpdateSquence") && a2 && !strcmp(a2, "sequence")) return SQLITE_OK;
        if (code == SQLITE_INSERT && !strcmp(ausloeser, "trggr_insert_photovideo_application") && a1 && !strcmp(a1, "tbl_ApplicationId")) return SQLITE_OK;
        return SQLITE_DENY;
    }
    if (code == SQLITE_INSERT && sdb_tabelle_ok(e, a1)) return SQLITE_OK;
    return SQLITE_DENY;
}

/* einen Wert als SQL-Text anhängen (wie %Q bzw. X'..' für Daten) */
static int sdb_wert(sqlite3_str *s, sqlite3_stmt *st, int i)
{
    switch (sqlite3_column_type(st, i)) {
    case SQLITE_NULL: sqlite3_str_appendall(s, "NULL"); break;
    case SQLITE_INTEGER: sqlite3_str_appendf(s, "%lld", (long long)sqlite3_column_int64(st, i)); break;
    case SQLITE_FLOAT: sqlite3_str_appendf(s, "%!.17g", sqlite3_column_double(st, i)); break;
    case SQLITE_BLOB: {
        const unsigned char *b = sqlite3_column_blob(st, i); int n = sqlite3_column_bytes(st, i);
        sqlite3_str_appendall(s, "X'");
        for (int k = 0; k < n; k++) sqlite3_str_appendf(s, "%02X", b[k]);
        sqlite3_str_appendall(s, "'");
        break; }
    default: {
        /* Text mit Null-Bytes (z. B. tbl_PhotoVideo.attributes, an einer Kopie der .102 gesehen): %Q würde am ersten Null-Byte abschneiden */
        const unsigned char *t = sqlite3_column_text(st, i); int n = sqlite3_column_bytes(st, i);
        if (t && (int)strlen((const char *)t) != n) {
            sqlite3_str_appendall(s, "CAST(X'");
            for (int k = 0; k < n; k++) sqlite3_str_appendf(s, "%02X", t[k]);
            sqlite3_str_appendall(s, "' AS TEXT)");
        } else sqlite3_str_appendf(s, "%Q", (const char *)t);
        break; }
    }
    return 1;
}
/* alle Zeilen einer Abfrage als INSERT-Anweisungen anhängen; Rückgabe: Anzahl, -1 = Fehler */
static int sdb_als_insert(sqlite3 *h, sqlite3_str *aus, const char *tab, const char *abfrage, const char *wert)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h, abfrage, -1, &st, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_text(st, 1, wert, -1, SQLITE_TRANSIENT);
    int n = 0, rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        int sp = sqlite3_column_count(st);
        sqlite3_str_appendf(aus, "INSERT INTO %s (", tab);
        for (int i = 0; i < sp; i++) sqlite3_str_appendf(aus, "%s\"%w\"", i ? "," : "", sqlite3_column_name(st, i));
        sqlite3_str_appendall(aus, ") VALUES (");
        for (int i = 0; i < sp; i++) { if (i) sqlite3_str_appendall(aus, ","); sdb_wert(aus, st, i); }
        sqlite3_str_appendall(aus, ");\n");
        n++;
    }
    sqlite3_finalize(st);
    return rc == SQLITE_DONE ? n : -1;
}

/* Zeilen eines Eintrags auslesen (nur lesen). *sql: mit malloc, vom Aufrufer freizugeben. 0 = ok (*zeilen = so viele, 0 = keine), -1 = Fehler */
int sicherung_db_zeilen(const char *db, const char *art, const char *schluessel, char **sql, int *zeilen, char *grund, size_t gl)
{
    *sql = NULL; *zeilen = 0; sd_lese = 0; if (gl) grund[0] = 0;
    sdb_erlaubt e; int a = sdb_art(art, &e);
    if (!a || !db || !schluessel || !schluessel[0]) { snprintf(grund, gl, "%s", SD("Aufruf unvollständig", "incomplete call")); return -1; }
    sqlite3 *h = NULL;
    if (sqlite3_open_v2(db, &h, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Liste nicht zu öffnen (%s)", "list cannot be opened (%s)"), h ? sqlite3_errmsg(h) : "-"); sqlite3_close(h); return -1; }
    sqlite3_busy_timeout(h, 3000);
    sqlite3_str *aus = sqlite3_str_new(h);
    int n = -1;
    if (a == 1) n = sdb_als_insert(h, aus, "savedata", "SELECT * FROM savedata WHERE title_id = ?1", schluessel);
    else {
        n = sdb_als_insert(h, aus, "tbl_PhotoVideo", "SELECT * FROM tbl_PhotoVideo WHERE content_path = ?1", schluessel);
        if (n == 1) {
            int m = sdb_als_insert(h, aus, "tbl_ExtraData", "SELECT * FROM tbl_ExtraData WHERE mrid IN (SELECT mrid FROM tbl_PhotoVideo WHERE content_path = ?1)", schluessel);
            n = m < 0 ? -1 : n + m;
        } else if (n > 1) n = -2;
    }
    if (n >= 0) sd_rc(sqlite3_str_errcode(aus));   /* NEU 2.1 (Prüfung 803): fehlte beim Anhängen der Speicher, war der Text leer und die Sicherung galt trotzdem als vollständig */
    char *t = sqlite3_str_finish(aus);
    if (sd_lese) { sd_unlesbar(grund, gl); sqlite3_free(t); sqlite3_close(h); return -1; }
    if (n < 0) {
        snprintf(grund, gl, n == -2 ? SD("Aufnahme steht mehrfach in der Liste", "recording is listed more than once") : SD("Liste hat nicht den erwarteten Aufbau (%s)", "list does not have the expected layout (%s)"), sqlite3_errmsg(h));
        sqlite3_free(t); sqlite3_close(h); return -1;
    }
    *sql = malloc(t ? strlen(t) + 1 : 1);
    if (*sql) strcpy(*sql, t ? t : "");
    sqlite3_free(t); sqlite3_close(h);
    if (!*sql) { snprintf(grund, gl, "%s", SD("kein Speicher", "out of memory")); return -1; }
    *zeilen = n;
    return 0;
}

static long long sdb_zahl(sqlite3 *h, const char *abfrage, const char *wert)
{
    sqlite3_stmt *st = NULL; long long n = -1;
    if (sqlite3_prepare_v2(h, abfrage, -1, &st, NULL) != SQLITE_OK) return -1;
    if (wert) sqlite3_bind_text(st, 1, wert, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return n;
}

/* NEU 2.0 (28.12.2026, da_Chris86: "Die Bilder und Videos gehören nicht zu dem Account"): Sonys Zeile nennt das Konto einer Aufnahme nur als
 * Platz (account1..account20 = position_of_account in tbl_Account, account_id = Kennung wie /user/home/<8 Hex>). Hat sich die Reihenfolge der
 * Konten seit dem Sichern geändert, gehörte die zurückgeholte Aufnahme dem falschen Konto. Deshalb auf den heutigen Platz des Kontos umtragen.
 * Nur wenn die Zeile genau ein Konto nennt; Listen ohne diese Spalten (andere Firmware) bleiben, wie sie sind. Kennt Sonys Liste das Konto
 * nicht oder ist etwas nicht lesbar: -1 (Prüfung 763 P2-1: auch wenn der alte Platz frei ist - Sony vergibt freie Plätze neu, an der .44
 * hat Zeile 16 den Platz 2). Der Wert der Spalte wandert mit (an der .44 kommt neben 1 auch 3 vor). Eigener Wächter nur für diese Änderung,
 * danach nachgelesen. Läuft in der Transaktion von sicherung_db_eintragen. */
static int sdb_waechter_platz(void *c, int code, const char *a1, const char *a2, const char *db, const char *ausloeser)
{
    (void)c; (void)db;
    if (code == SQLITE_SELECT || code == SQLITE_READ || code == SQLITE_FUNCTION) return SQLITE_OK;
    if (code != SQLITE_UPDATE || !a1 || !a2) return SQLITE_DENY;
    if (ausloeser) return !strcmp(ausloeser, "trggr_update_photovideo") && !strcmp(a1, "tbl_UpdateSquence") && !strcmp(a2, "sequence") ? SQLITE_OK : SQLITE_DENY;
    return !strcmp(a1, "tbl_PhotoVideo") && !strncmp(a2, "account", 7) ? SQLITE_OK : SQLITE_DENY;
}
/* Plätze der Aufnahme: Anzahl, *platz und *wert des letzten; -1 = nicht lesbar, -2 = Liste ohne diese Spalten */
static int sdb_plaetze(sqlite3 *h, const char *schluessel, int *platz, long long *wert)
{
    sqlite3_stmt *st = NULL; int n = 0;
    if (sqlite3_prepare_v2(h, "SELECT account1,account2,account3,account4,account5,account6,account7,account8,account9,account10,account11,account12,"
                              "account13,account14,account15,account16,account17,account18,account19,account20 FROM tbl_PhotoVideo WHERE content_path = ?1", -1, &st, NULL) != SQLITE_OK)
        return strstr(sqlite3_errmsg(h), "no such column") ? -2 : -1;
    sqlite3_bind_text(st, 1, schluessel, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) for (int i = 0; i < 20; i++) if (sqlite3_column_int64(st, i) != 0) { *platz = i + 1; *wert = sqlite3_column_int64(st, i); n++; }
    sqlite3_finalize(st);
    return rc == SQLITE_ROW ? n : -1;
}
static int sdb_konto_platz(sqlite3 *h, const char *schluessel, const char *konto, char *grund, size_t gl)
{
    sqlite3_stmt *st = NULL; int alt = 0, jetzt = 0; long long wert = 0, w2 = 0, neu = 0; char k[24], b[200];
    int n = sdb_plaetze(h, schluessel, &alt, &wert);
    if (n == -2 || n == 0 || n > 1) return 0;
    snprintf(k, sizeof k, "%lld", strtoll(konto, NULL, 16));
    int rc = n < 0 ? SQLITE_ERROR : sqlite3_prepare_v2(h, "SELECT position_of_account FROM tbl_Account WHERE account_id = CAST(?1 AS INTEGER)", -1, &st, NULL);
    if (rc == SQLITE_OK) {
        sqlite3_bind_text(st, 1, k, -1, SQLITE_TRANSIENT);
        rc = sqlite3_step(st);
        if (rc == SQLITE_ROW) neu = sqlite3_column_int64(st, 0);
        sqlite3_finalize(st);
    }
    if (rc != SQLITE_ROW && rc != SQLITE_DONE) {
        snprintf(grund, gl, SD("Konto der Aufnahme nicht feststellbar (%s) - nichts geändert", "account of the capture cannot be determined (%s) - nothing changed"), sqlite3_errmsg(h)); return -1; }
    if (neu == alt) return 0;
    if (neu < 1 || neu > 20) {
        snprintf(grund, gl, "%s", SD("Sonys Aufnahmen-Liste kennt das Konto dieser Aufnahme nicht - nichts geändert", "Sony's capture list does not know the account of this capture - nothing changed")); return -1; }
    snprintf(b, sizeof b, "UPDATE tbl_PhotoVideo SET account%d = account%d, account%d = 0 WHERE content_path = ?1", (int)neu, alt, alt);
    sqlite3_set_authorizer(h, sdb_waechter_platz, NULL); st = NULL;
    int ok = sqlite3_prepare_v2(h, b, -1, &st, NULL) == SQLITE_OK && sqlite3_bind_text(st, 1, schluessel, -1, SQLITE_TRANSIENT) == SQLITE_OK
             && sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(h) == 1;
    if (!ok) snprintf(grund, gl, SD("Konto der Aufnahme ließ sich nicht eintragen (%s) - nichts geändert", "account of the capture could not be added (%s) - nothing changed"), sqlite3_errmsg(h));
    sqlite3_finalize(st); sqlite3_set_authorizer(h, NULL, NULL);
    if (ok && (sdb_plaetze(h, schluessel, &jetzt, &w2) != 1 || jetzt != (int)neu || w2 != wert)) {
        ok = 0; snprintf(grund, gl, "%s", SD("Konto der Aufnahme steht nach dem Eintragen nicht richtig - nichts geändert", "account of the capture is not correct after adding - nothing changed")); }
    return ok ? 0 : -1;
}

/* gesicherte Zeilen wieder eintragen. Steht der Eintrag schon in der Liste (Spielstand: title_id, Aufnahme: content_path), wird nichts
 * geändert (*zeilen = 0) - die vorhandene Zeile beschreibt ihn bereits. 0 = ok, -1 = nichts geändert (grund) */
int sicherung_db_eintragen(const char *db, const char *art, const char *schluessel, const char *sql, int *zeilen, char *grund, size_t gl)
{
    *zeilen = 0; sd_lese = 0; sd_unb_app = sd_unb_ai = -1; if (gl) grund[0] = 0;
    sdb_erlaubt e; int a = sdb_art(art, &e);
    if (!a || !db || !schluessel || !schluessel[0] || !sql) { snprintf(grund, gl, "%s", SD("Aufruf unvollständig - nichts geändert", "incomplete call - nothing changed")); return -1; }
    struct stat sst;
    if (stat(db, &sst) != 0 || !S_ISREG(sst.st_mode)) { snprintf(grund, gl, SD("Liste %s nicht gefunden", "list %s not found"), db); return -1; }
    sqlite3 *h = NULL;
    if (sqlite3_open_v2(db, &h, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Liste nicht zu öffnen (%s)", "list cannot be opened (%s)"), h ? sqlite3_errmsg(h) : "-"); sqlite3_close(h); return -1; }
    sqlite3_busy_timeout(h, 3000);
    if (sqlite3_exec(h, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Liste ist gerade belegt (%s) - nichts geändert", "list is busy right now (%s) - nothing changed"), sqlite3_errmsg(h)); sqlite3_close(h); return -1; }
    int erg = -1;
    const char *zaehl = a == 1 ? "SELECT count(*) FROM savedata WHERE title_id = ?1" : "SELECT count(*) FROM tbl_PhotoVideo WHERE content_path = ?1";
    const char *ges = a == 1 ? "SELECT count(*) FROM savedata" : "SELECT count(*) FROM tbl_PhotoVideo";
    if (!sd_heil(h, SD("Liste", "list"), grund, gl)) goto zurueck;
    long long schon = sdb_zahl(h, zaehl, schluessel), vor = sdb_zahl(h, ges, NULL);
    if (schon < 0 || vor < 0) { snprintf(grund, gl, SD("Liste hat nicht den erwarteten Aufbau (%s) - nichts geändert", "list does not have the expected layout (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    if (schon > 0) {   /* steht schon drin - nichts zu tun */
        int gesichert = 0; for (const char *q = sql; a == 1 && (q = strstr(q, "INSERT INTO savedata ")); q++) gesichert++;
        if (a == 1 && gesichert > schon)   /* NEU 1.9 (Prüfung 719 P2-4): ehrlich sagen, dass Zeilen fehlen - ergänzt wird bewusst nicht */
            snprintf(grund, gl, SD("Sonys Spielstand-Liste führt das Spiel schon mit %lld von %d gesicherten Spielständen - die übrigen sind nicht eingetragen",
                                   "Sony's saved data list already lists the game with %lld of %d saved slots - the others are not added"), schon, gesichert);
        erg = 0; goto zurueck; }
    long long seq_vor = a == 2 ? sdb_zahl(h, "SELECT sequence FROM tbl_UpdateSquence WHERE type = 1", NULL) : 0;
    if (seq_vor < 0) { snprintf(grund, gl, SD("Liste hat nicht den erwarteten Aufbau (%s) - nichts geändert", "list does not have the expected layout (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    sqlite3_set_authorizer(h, sdb_waechter, &e);
    int tc = sqlite3_total_changes(h), anweisungen = 0, eigene = 0;
    const char *rest = sql;
    while (rest && *rest) {
        sqlite3_stmt *st = NULL; const char *weiter = NULL;
        if (sqlite3_prepare_v2(h, rest, -1, &st, &weiter) != SQLITE_OK) { snprintf(grund, gl, SD("gesicherte Zeilen abgelehnt (%s) - nichts geändert", "saved rows rejected (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
        if (!st) break;   /* nur noch Leerraum */
        const char *t = sqlite3_sql(st);
        while (*t && (unsigned char)*t <= 32) t++;   /* Text der Anweisung beginnt mit dem Leerraum nach dem vorigen ; */
        int ist_insert = !strncmp(t, "INSERT INTO ", 12);
        int ist_eigen = !strncmp(t, a == 1 ? "INSERT INTO savedata " : "INSERT INTO tbl_PhotoVideo ", a == 1 ? 21 : 27);   /* vor finalize: t gehört zu st */
        int rc = sqlite3_step(st);
        int ch = sqlite3_changes(h);
        if (!ist_insert || rc != SQLITE_DONE || ch != 1) {
            snprintf(grund, gl, SD("gesicherte Zeile ließ sich nicht eintragen (%s, %d/%d) - zurückgenommen, nichts geändert", "saved row could not be added (%s, %d/%d) - rolled back, nothing changed"), sqlite3_errmsg(h), rc, ch);
            sqlite3_finalize(st); goto zurueck; }
        sqlite3_finalize(st);
        anweisungen++;
        if (ist_eigen) eigene++;
        rest = weiter;
    }
    sqlite3_set_authorizer(h, NULL, NULL);
    if (a == 2 && art[8] == '@' && sdb_konto_platz(h, schluessel, art + 9, grund, gl) != 0) goto zurueck;
    long long nach = sdb_zahl(h, ges, NULL), jetzt = sdb_zahl(h, zaehl, schluessel);
    long long extra = a == 2 ? sdb_zahl(h, "SELECT count(*) FROM tbl_ExtraData WHERE mrid IN (SELECT mrid FROM tbl_PhotoVideo WHERE content_path = ?1)", schluessel) : 0;
    long long seq_nach = a == 2 ? sdb_zahl(h, "SELECT sequence FROM tbl_UpdateSquence WHERE type = 1", NULL) : 0;
    bool falsch = anweisungen == 0 || eigene < 1 || jetzt != eigene || nach != vor + eigene;
    if (a == 1 && sqlite3_total_changes(h) - tc != anweisungen) falsch = true;   /* Spielstand-Liste: keine Auslöser - genau unsere Zeilen */
    if (a == 2 && (eigene != 1 || extra != anweisungen - 1 || seq_nach <= seq_vor)) falsch = true;   /* Aufnahme: eine Zeile, ihre Zusatzdaten, Zähler hoch */
    if (falsch) {
        snprintf(grund, gl, "%s", SD("gesicherte Zeilen passen nicht zum Eintrag - zurückgenommen, nichts geändert", "saved rows do not match the entry - rolled back, nothing changed")); goto zurueck; }
    if (!sd_heil(h, SD("Liste", "list"), grund, gl)) goto zurueck;
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Liste ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "list could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    *zeilen = anweisungen; sqlite3_close(h);
    return 0;
zurueck:
    if (erg != 0 && sd_lese) sd_unlesbar(grund, gl);   /* NEU 2.1 (Prüfung 803) */
    sqlite3_set_authorizer(h, NULL, NULL);
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
    sqlite3_close(h);
    return erg;
}
