/* PS5 Cleanup - Spielstand-Einträge aus Sonys Spielstand-Liste (savedata.db) austragen
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (SQLite selbst: gemeinfrei, db/sqlite/sqlite3.c)
 *
 * Auftrag da_Chris86 01.11.2026: Spielstände ohne leeren Eintrag in der Spielstand-Liste löschen, ohne Datenbank-Neuaufbau
 * (17:31 "Neuaufbau der Datenbank ist inakzeptabel", 18:09 "wenn wir einmalig die Datenbank anrühren müssen für die Safe Games,
 * dann ist es ja okay", 18:27 "wir machen alles").
 * PS5-Test 01.11.2026 18:16 und 18:24 (PS5 Pro, FW 12.00, Test-ELF start/test_spielstand.c und test_spielstand2.c): Eintrag in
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

#include "spielstand_db.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

/* PRAGMA quick_check: 1 = genau eine Zeile "ok" */
static int sd_heil(sqlite3 *h, const char *name, char *grund, size_t gl)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h, "PRAGMA quick_check", -1, &st, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Prüfung nicht möglich (%s)", "check not possible (%s)"), sqlite3_errmsg(h)); return 0; }
    int zeilen = 0, ok = 0, rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        const char *z = (const char *)sqlite3_column_text(st, 0);
        if (++zeilen == 1 && z && !strcmp(z, "ok")) ok = 1;
    }
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE || zeilen != 1 || !ok) { snprintf(grund, gl, SD("%s ist beschädigt (quick_check) - nichts geändert", "%s is damaged (quick_check) - nothing changed"), name); return 0; }
    return 1;
}

int spielstand_db_austragen(const char *db, const char *titel, int *zeilen, char *grund, size_t gl)
{
    *zeilen = 0;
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
        snprintf(grund, gl, SD("Spielstand-Liste hat nicht den erwarteten Aufbau (%s) - nichts geändert", "saved data list does not have the expected layout (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck;
    }
    sqlite3_bind_text(s, 1, titel, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
    sqlite3_finalize(s); s = NULL;
    if (n < 0) { snprintf(grund, gl, SD("Einträge ließen sich nicht zählen (%s) - nichts geändert", "entries could not be counted (%s) - nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    if (n > 0) {
        int tc_vor = sqlite3_total_changes(h);   /* Codex-Prüfung 206 (1): zählt auch, was Trigger ändern */
        long long ges_vor = -1, ges_nach = -1;   /* Codex-Prüfung 204 (1): ändert das Austragen mehr als die gezählten Zeilen (z. B. über einen Trigger), wird zurückgenommen */
        if (sqlite3_prepare_v2(h, "SELECT count(*) FROM savedata", -1, &s, NULL) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) ges_vor = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s); s = NULL;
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
            snprintf(grund, gl, "%s", SD("Beim Austragen hätten sich auch andere Einträge der Spielstand-Liste geändert - zurückgenommen, nichts geändert", "removing would also have changed other entries of the saved data list - rolled back, nothing changed")); goto zurueck;
        }
    }
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Spielstand-Liste ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "saved data list could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck;
    }
    erg = 0; *zeilen = n;
    goto ende;
zurueck:
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
ende:
    sqlite3_close(h);
    return erg;
}

/* NEU 1.0.7 (da_Chris86 01.11.2026 22:03 "löschen, wenn normale Sony- oder Kachellöschungen nicht funktionieren"; PS5-Test
 * start/test_rdr2b.c 22:08): kaputte Zusatzinhalt-Angaben eines Titels in Sonys App-Datenbank (appinfo.db) reparieren.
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
    *zeilen = 0;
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
    if (n < 0) snprintf(grund, gl, SD("Zusatzinhalt-Angaben ließen sich nicht lesen (%s)", "add-on information could not be read (%s)"), sqlite3_errmsg(h));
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
typedef struct { const char *schema, *tabelle, *wo; int art; long long n; int frei; } kz_stelle;   /* frei: tabelle mit sqlite3_mprintf */   /* art 0: ?1 = Kennung, 1: ?1 = Spielgruppe, 2: beides */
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
 * Gezählt wird nur eine Zeile, in der die Kennung in KEINER anderen Spalte steht. Alles andere bleibt "unbekannte Stelle" und blockiert.
 * Rückgabe: Zahl solcher Zeilen, 0 = keine oder Tabelle anderer Art, -1 = Fehler. Nur lesen. */
static long long kz_fremdverweise(sqlite3 *h, const char *schema, const char *tab, const char *titel)
{
    const char *besitz = NULL;
    int art = 0;
    if (!strncmp(tab, "tbl_iconinfo_", 13)) { art = 1; besitz = "CAST(\"titleId\" AS TEXT) <> ?1"; }
    else if (!strncmp(tab, "tbl_info_", 9)) { art = 2; besitz = "CAST(\"key\" AS TEXT) = 'init_order_list'"; }
    else if (!strncmp(tab, "tbl_addon_", 10)) { art = 3; besitz = "1"; }   /* NEU 1.8 (#1585): Zusatzinhalt-Kaufdaten des Kontos */
    else return 0;
    char *q = sqlite3_mprintf("SELECT name FROM pragma_table_info(%Q, %Q)", tab, schema);
    sqlite3_stmt *s = NULL;
    if (!q || sqlite3_prepare_v2(h, q, -1, &s, NULL) != SQLITE_OK) { sqlite3_free(q); return -1; }
    sqlite3_free(q);
    char *ref = NULL, *rest = NULL; int besitz_da = 0, fehler = 0;
    while (sqlite3_step(s) == SQLITE_ROW) {
        const char *sp = (const char *)sqlite3_column_text(s, 0);
        if (!sp) continue;
        if ((art == 1 && !strcmp(sp, "titleId")) || (art == 2 && !strcmp(sp, "key")) || (art == 3 && !strcmp(sp, "entitlementId"))) besitz_da = 1;
        int verweis = art == 1 ? (!strcmp(sp, "entSkuId") || !strncmp(sp, "entRelatedTitles", 16))
                    : art == 2 ? !strcmp(sp, "value") : (!strcmp(sp, "entitlementId") || !strcmp(sp, "titleId"));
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
    } else if (fehler) n = -1;
    sqlite3_free(ref); sqlite3_free(rest);
    return n;
}
/* NEU 1.7 (#1277/#1098, da_Chris86 08.12.2026: "jetzt weißt du nicht den Fehler, woher es wirklich liegt"): für das Protokoll, wenn die
 * Kennung an einer unbekannten Stelle steht - in welchen Spalten, und gehört eine dieser Zeilen einem ANDEREN Titel? Dann teilt sich
 * die Kennung etwas mit einem anderen Spiel, und blind löschen würde dessen Kachel beschädigen. Nur lesen, ändert nichts. */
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
                l += (size_t)snprintf(aus + l, al - l, "%s%s%s", k++ ? ", " : SD("; gehört auch zu: ", "; also belongs to: "), o,
                                      da > 0 ? SD(" (in Sonys Titel-Liste)", " (in Sony's title list)") : da == 0 ? SD(" (nicht in Sonys Titel-Liste)", " (not in Sony's title list)") : "");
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
    if (sqlite3_prepare_v2(h, "PRAGMA ai.quick_check", -1, &st, NULL) != SQLITE_OK) { snprintf(grund, gl, SD("Prüfung von appinfo.db nicht möglich (%s) - nichts geändert", "check of appinfo.db not possible (%s) - nothing changed"), sqlite3_errmsg(h)); return 0; }
    int zeilen = 0, ok = 0, rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) { const char *z = (const char *)sqlite3_column_text(st, 0); if (++zeilen == 1 && z && !strcmp(z, "ok")) ok = 1; }
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE || zeilen != 1 || !ok) { snprintf(grund, gl, "%s", SD("appinfo.db ist beschädigt (quick_check) - nichts geändert", "appinfo.db is damaged (quick_check) - nothing changed")); return 0; }
    return 1;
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
static int kz_austragen(const char *ordner, const char *titel, int nur_pruefen, int rest, int *zeilen, char *grund, size_t gl, char *verweis, size_t vl)
{
    *zeilen = 0;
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
    kz_stelle stellen[64]; int ns = 0;
    char *lc = NULL;
    long long fk_vor = -1;
    if (!sd_heil(h, "app.db", grund, gl)) goto zurueck;
    if (!kz_heil_ai(h, grund, gl)) goto zurueck;
    /* 3. Bedingungen */
    if (kz_spalte_da(h, "main", "tbl_contentinfo", "titleId") != 1 || kz_spalte_da(h, "main", "tbl_contentinfo", "uninstallable") != 1
        || kz_spalte_da(h, "main", "tbl_contentinfo", "localConceptId") != 1 || kz_spalte_da(h, "ai", "tbl_appinfo", "titleId") != 1) {
        snprintf(grund, gl, "%s", SD("Aufbau der Datenbank unbekannt - nichts geändert", "database layout unknown - nothing changed")); goto zurueck; }
    if (rest == 1) {
        long long nc = kz_zahl(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId = ?1", titel, NULL);
        if (nc < 0 || nc > 1) { snprintf(grund, gl, SD("%s steht mehrfach in Sonys Titel-Liste (oder sie ist nicht lesbar) - nichts geändert", "%s is listed more than once in Sony's title list (or it is not readable) - nothing changed"), titel); goto zurueck; }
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
    if (rest == 1 && lc && !lc[0]) { sqlite3_free(lc); lc = NULL; }   /* rest: ohne Spielgruppe nur die Zeilen mit der Kennung selbst (eine leere Gruppe passt auf andere) */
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
        while (ok && sqlite3_step(s) == SQLITE_ROW && ns < 60) {
            const char *t = (const char *)sqlite3_column_text(s, 0);
            if (!kz_name_ok(t)) { ok = 0; break; }
            const char *wo = NULL; int art = 0;
            if (!strncmp(t, "tbl_iconinfo_", 13)) { if (kz_spalte_da(h, "main", t, "titleId") != 1) ok = 0; else wo = "titleId = ?1"; }
            else if (!strncmp(t, "tbl_concepticoninfo_", 20)) { if (kz_spalte_da(h, "main", t, "primaryTitleId") != 1 || kz_spalte_da(h, "main", t, "localConceptId") != 1) ok = 0;
                                                                else { wo = "primaryTitleId = ?1 OR localConceptId = ?2"; art = 2; } }
            else if (!strncmp(t, "tbl_group_", 10)) { if (kz_spalte_da(h, "main", t, "itemId") == 1) wo = "itemId = ?1"; }
            else if (!strncmp(t, "tbl_info_", 9)) { if (kz_spalte_da(h, "main", t, "key") == 1) wo = "key = 'nsx_content_flag_' || ?1"; }
            if (ok && wo) stellen[ns++] = (kz_stelle){ "main", sqlite3_mprintf("%s", t), wo, art, 0, 1 };
        }
        sqlite3_finalize(s);
        if (!ok) { snprintf(grund, gl, "%s", SD("Aufbau einer Benutzertabelle unbekannt - nichts geändert", "layout of a user table unknown - nothing changed")); goto zurueck; }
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
            snprintf(grund, gl, SD("Sonys Datenbank hat einen Auslöser auf %s (%s), der beim Löschen feuern kann - Auswirkung unklar, nichts geändert",
                                   "Sony's database has a trigger on %s (%s) that may fire on delete - effect unclear, nothing changed"), tb, tn);
            gefunden = 1;
        }
        sqlite3_finalize(s);
        if (gefunden) goto zurueck;
    }
    /* zählen */
    long long summe = 0;
    for (int i = 0; i < ns; i++) {
        char *q = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\" WHERE %s", stellen[i].schema, stellen[i].tabelle, stellen[i].wo);
        stellen[i].n = q ? kz_zahl(h, q, stellen[i].art == 1 ? lc : titel, stellen[i].art == 2 ? lc : NULL) : -1;
        sqlite3_free(q);
        if (stellen[i].n < 0) { snprintf(grund, gl, SD("%s ließ sich nicht zählen (%s) - nichts geändert", "%s could not be counted (%s) - nothing changed"), stellen[i].tabelle, sqlite3_errmsg(h)); goto zurueck; }
        summe += stellen[i].n;
    }
    /* 4. jede Zeile mit der Kennung muss zu einer bekannten Stelle gehören - oder (NEU 1.8) einem anderen Titel, der sie nur als
     *    Kaufvermerk nennt (kz_fremdverweise); diese Zeilen bleiben unangetastet */
    long long fremd = 0;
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
            long long bekannt = -1;
            for (int i = 0; i < ns; i++) if (!strcmp(stellen[i].schema, schema) && !strcmp(stellen[i].tabelle, t)) bekannt = stellen[i].n;
            long long fr = kz_fremdverweise(h, schema, t, titel);   /* NEU 1.8 (#1443): Kaufvermerke anderer Titel - bleiben, blockieren nicht */
            if (fr < 0) { snprintf(grund, gl, SD("%s nicht lesbar - nichts geändert", "%s not readable - nothing changed"), t); ok = 0; break; }
            fremd += fr;
            if ((bekannt < 0 ? 0 : bekannt) + fr != v) {   /* NEU 1.7 (#1277/#1098): Spalte und anderer Titel dazu - so zeigt schon die erste Meldung die Ursache */
                char erkl[500]; kz_stelle_erklaeren(h, schema, t, titel, erkl, sizeof erkl);
                snprintf(grund, gl, SD("%s steht auch an einer unbekannten Stelle (%s.%s: %lld Zeilen%s%s) - nichts geändert", "%s is also in an unknown place (%s.%s: %lld rows%s%s) - nothing changed"),
                         titel, schema, t, v, erkl[0] ? "; " : "", erkl);
                ok = 0; }
        }
        sqlite3_finalize(s);
        if (!ok) goto zurueck;
    }
    if (summe == 0) { snprintf(grund, gl, SD("%s steht in keiner Tabelle - nichts geändert", "%s is in no table - nothing changed"), titel); goto zurueck; }
    if (nur_pruefen) { erg = 0; *zeilen = (int)summe;   /* NEU 1.3: mit den Stellen - fürs Protokoll (Meldung #87: woher kommen die Reste?) */
        size_t l = (size_t)snprintf(grund, gl, SD("austragbar: %lld Zeilen -", "removable: %lld rows -"), summe);
        for (int i = 0; i < ns && l < gl; i++) if (stellen[i].n) l += (size_t)snprintf(grund + l, gl - l, " %s.%s %lld", stellen[i].schema, stellen[i].tabelle, stellen[i].n);
        if (fremd && l < gl) snprintf(grund + l, gl - l, SD("; Vermerke anderer Titel bleiben unangetastet: %lld", "; notes of other titles stay untouched: %lld"), fremd);
        goto zurueck; }
    /* NEU 1.7 (Prüfung 646 B1): Netz - wie viele Zeilen ändert das Austragen wirklich? sqlite3_total_changes zählt laut SQLite auch
     * Änderungen durch Auslöser und Fremdschlüssel-Aktionen (sqlite3_changes nicht). Muss genau summe sein, sonst zurücknehmen. */
    sqlite3_int64 tc_vor = sqlite3_total_changes64(h);
    /* 5. löschen */
    for (int i = 0; i < ns; i++) {
        if (stellen[i].n == 0) continue;
        char *q = sqlite3_mprintf("DELETE FROM \"%w\".\"%w\" WHERE %s", stellen[i].schema, stellen[i].tabelle, stellen[i].wo);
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
            snprintf(grund, gl, SD("beim Austragen änderten sich %lld statt %lld Zeilen (Auslöser oder Verweis in Sonys Datenbank) - zurückgenommen, nichts geändert",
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
        while (ok && sqlite3_step(s) == SQLITE_ROW) { const char *t = (const char *)sqlite3_column_text(s, 0); if (t && kz_vorkommen(h, schema, t, titel) != kz_fremdverweise(h, schema, t, titel)) ok = 0; }   /* NEU 1.8: nur noch die unangetasteten Kaufvermerke anderer Titel */
        sqlite3_finalize(s);
        if (!ok) { snprintf(grund, gl, SD("nach dem Austragen steht %s noch in Sonys Datenbank - zurückgenommen, nichts geändert", "after removing, %s is still in Sony's database - rolled back, nothing changed"), titel); goto zurueck; }
    }
    if (!sd_heil(h, "app.db", grund, gl)) goto zurueck;
    if (!kz_heil_ai(h, grund, gl)) goto zurueck;
    {   /* Codex-Prüfung 204 (2): ließen sich die Verweise vorher prüfen und nachher nicht mehr, wird ebenfalls zurückgenommen */
        long long fk_nach = kz_zahl(h, "SELECT (SELECT count(*) FROM pragma_foreign_key_check(NULL,'main')) + (SELECT count(*) FROM pragma_foreign_key_check(NULL,'ai'))", NULL, NULL);
        if (fk_nach > fk_vor || (fk_vor >= 0 && fk_nach < 0)) {
            snprintf(grund, gl, "%s", SD("Verweise zwischen Tabellen wären danach kaputt - zurückgenommen, nichts geändert", "references between tables would be broken afterwards - rolled back, nothing changed")); goto zurueck; }
    }
    if (sqlite3_exec(h, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        snprintf(grund, gl, SD("Sonys Datenbank ließ sich nicht abschließen (%s) - zurückgenommen, nichts geändert", "Sony's database could not be committed (%s) - rolled back, nothing changed"), sqlite3_errmsg(h)); goto zurueck; }
    erg = 0; *zeilen = (int)summe;
    {   size_t l = (size_t)snprintf(grund, gl, "%s", SD("ausgetragen:", "removed:"));
        for (int i = 0; i < ns && l < gl; i++) if (stellen[i].n) l += (size_t)snprintf(grund + l, gl - l, " %s.%s %lld", stellen[i].schema, stellen[i].tabelle, stellen[i].n);
        if (fremd && l < gl) snprintf(grund + l, gl - l, SD("; Vermerke anderer Titel bleiben unangetastet: %lld", "; notes of other titles stay untouched: %lld"), fremd); }
    goto ende;
zurueck:
    sqlite3_exec(h, "ROLLBACK", NULL, NULL, NULL);
ende:
    for (int i = 0; i < ns; i++) if (stellen[i].frei) sqlite3_free((void *)stellen[i].tabelle);
    sqlite3_free(lc);
    sqlite3_close(h);
    return erg;
}
